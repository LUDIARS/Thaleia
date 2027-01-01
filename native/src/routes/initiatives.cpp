// Domain: http-api
#include "routes/initiatives.h"

#include "aggregate/verdict.h"
#include "evaluators/pipeline.h"
#include "routes/reply.h"

#include <portus/text.hpp>
#include <portus/util.hpp>
#include <portus/web/text/coerce.hpp>

#include <cstddef>
#include <exception>
#include <optional>
#include <string_view>
#include <utility>

namespace thaleia::routes {
namespace {

using initiative::InitiativeId;
using portus::Json;
using portus::Reply;
using portus::RequestContext;

constexpr std::size_t kMaxJsonDepth = 512;

Json config_json(const runtime::Config& config) {
    return Json::object({{"anatomia", config.anatomia_url.has_value()},
                         {"discutere", config.discutere_url.has_value()},
                         {"augur", config.augur_bin.has_value()},
                         {"genius", config.genius_url.has_value()},
                         {"ludus", config.ludus_dir.has_value()},
                         {"praeforma", config.praeforma_url.has_value()},
                         {"weights", initiative::weights_json(config.weights)},
                         {"deferThreshold", config.defer_threshold},
                         {"confidenceHoldThreshold", aggregate::kConfidenceHoldThreshold}});
}

std::string trimmed_string(const Json& value) {
    return std::string(portus::ecma_trim(value.as_string()));
}

std::optional<std::string> optional_text(const Json& value) {
    if (!portus::web::js::truthy(value)) return std::nullopt;
    return portus::web::js::to_string(value);
}

Reply not_found_reply(const std::string& id) {
    Json body = error_json("initiative_not_found");
    body.set("id", id);
    return json_reply(body, kNotFound);
}

Reply create(Services& services, const RequestContext& request) {
    Json body;
    try {
        body = Json::parse(portus::utf8_decode_lossy(request.body), kMaxJsonDepth);
    } catch (const portus::JsonError&) {
        return json_reply(error_json("invalid_json", "JSON 本文を送ってください"), kBadRequest);
    }
    const auto parsed = parse_input(body);
    if (const auto* problem = std::get_if<InputProblem>(&parsed))
        return json_reply(error_json("invalid_input", problem->hint), kBadRequest);
    const auto created = services.store.create(std::get<initiative::InitiativeInput>(parsed),
                                               portus::iso_time(portus::now_ms()));
    return created ? json_reply(*created, kCreated) : internal_error_reply();
}

Reply list(const Services& services) {
    auto summaries = services.store.summaries();
    if (!summaries) return internal_error_reply();
    return json_reply(Json::object({{"items", *std::move(summaries)}}));
}

// 保存した施策。番号として読めないものは、無いのと同じ
support::Expected<Json> find_initiative(const Services& services,
                                        const std::optional<InitiativeId>& id) {
    return id ? services.store.find(*id) : Json();
}

Reply show(const Services& services, const std::string& id_text) {
    const std::optional<InitiativeId> id = InitiativeId::parse(id_text);
    const auto found = find_initiative(services, id);
    if (!found) return internal_error_reply();
    if (found->is_null()) return not_found_reply(id_text);
    const auto runs = services.store.evaluations(*id);
    if (!runs) return internal_error_reply();
    const Json latest = runs->empty() ? Json() : runs->front();
    const Json previous = runs->size() < 2 ? Json() : (*runs)[1];
    return json_reply(Json::object({{"initiative", *found},
                                    {"evaluation", latest},
                                    {"diff", initiative::evaluation_diff(previous, latest)},
                                    {"history", initiative::recent_points(*runs, true)}}));
}

Reply evaluate(Services& services, const RequestContext& request, const std::string& id_text) {
    const std::optional<InitiativeId> id = InitiativeId::parse(id_text);
    const auto found = find_initiative(services, id);
    if (!found) return internal_error_reply();
    if (found->is_null()) return not_found_reply(id_text);
    const auto runs = services.store.evaluations(*id);
    if (!runs) return internal_error_reply();
    Json evaluation;
    try {
        const initiative::InitiativeInput input = initiative::input_from(*found);
        evaluation = initiative::evaluation_json(
            evaluators::evaluate({.config = services.config,
                                  .upstreams = services.upstreams,
                                  .data_dir = services.data_dir,
                                  .initiative = input},
                                 id->text(), portus::iso_time(portus::now_ms())));
    } catch (const std::exception& error) { // 上流の失敗は欠損になるので、ここへ来るのは不具合だけ
        request.log.error(std::string("evaluation failed: ") + error.what());
        return json_reply(error_json("evaluation_failed"), kInternalError);
    }
    if (!services.store.save_evaluation(*id, evaluation)) return internal_error_reply();
    const Json diff =
        initiative::evaluation_diff(runs->empty() ? Json() : runs->front(), evaluation);
    return json_reply(Json::object({{"evaluation", std::move(evaluation)}, {"diff", diff}}));
}

std::string id_of(const RequestContext& request) { return request.params.at("id").as_string(); }

} // namespace

std::variant<initiative::InitiativeInput, InputProblem> parse_input(const Json& body) {
    if (!body.is_object() && !body.is_array()) return InputProblem{"本文は JSON オブジェクトです"};
    initiative::InitiativeInput input;
    input.title = trimmed_string(body.at("title"));
    if (input.title.empty()) return InputProblem{"title は必須です"};
    const auto kind = initiative::kind_from(body.at("kind").as_string());
    if (!kind) return InputProblem{"kind は new-content か improvement です"};
    input.kind = *kind;
    input.project = trimmed_string(body.at("project"));
    if (input.project.empty()) return InputProblem{"project (Anatomia の project id) は必須です"};
    input.body = body.at("body").as_string();
    if (portus::ecma_trim(input.body).empty()) return InputProblem{"body (企画本文) は必須です"};
    input.gap_id = optional_text(body.at("discutere").at("gapId"));
    input.game_id = optional_text(body.at("ludus").at("gameId"));
    const std::string repo = trimmed_string(body.at("repoPath"));
    if (!repo.empty()) input.repo_path = repo;
    return input;
}

std::vector<portus::RouteDef> initiative_routes(Services& services) {
    std::vector<portus::RouteDef> routes;
    routes.emplace_back("GET", "/api/config", [&services](RequestContext&) {
        return json_reply(config_json(services.config));
    });
    routes.emplace_back("GET", "/api/initiatives",
                        [&services](RequestContext&) { return list(services); });
    routes
        .emplace_back("POST", "/api/initiatives",
                      [&services](RequestContext& request) { return create(services, request); })
        .without_body_merge();
    routes.emplace_back("GET", "/api/initiatives/{id}", [&services](RequestContext& request) {
        return show(services, id_of(request));
    });
    routes
        .emplace_back("POST", "/api/initiatives/{id}/evaluate",
                      [&services](RequestContext& request) {
                          return evaluate(services, request, id_of(request));
                      })
        .without_body_merge();
    return routes;
}

} // namespace thaleia::routes
