// Domain: external-clients
#include "clients/discutere.h"

#include "support/json_shape.h"

#include <portus/util.hpp>
#include <portus/web/text/coerce.hpp>

#include <utility>

namespace thaleia::clients {
namespace {

using portus::Json;
using support::Expected;
using support::ShapeReader;
using support::text_or;

constexpr const char* kUnavailable = "DiscutereUnavailableError";
constexpr const char* kBrokenShape = "TypeError";

DiscussedUtterance utterance_of(ShapeReader& shape, const Json& row) {
    const Json& agree = shape.member(row, "agree");
    const Json& score = row.at("score");
    return {.id = text_or(row.at("id")),
            .content = text_or(row.at("content")),
            .agree = agree.is_bool() ? std::optional(agree.as_bool()) : std::nullopt,
            .score = score.is_number() ? std::optional(score.as_number()) : std::nullopt};
}

PersonaConsensus persona_of(ShapeReader& shape, const Json& row) {
    PersonaConsensus persona{
        .persona_id = text_or(shape.member(row, "personaId")),
        .display_name = text_or(support::first_present(row.at("displayName"), row.at("personaId"))),
        .traits = {},
        .utterances = {},
        .opinion_score = support::number_or_zero(row.at("opinionScore")),
        .consensus_score = support::number_or_zero(row.at("consensusScore"))};
    for (const Json& trait : row.at("traits").items())
        persona.traits.push_back(portus::web::js::to_string(trait));
    for (const Json& utterance : shape.items(row.at("utterances")))
        persona.utterances.push_back(utterance_of(shape, utterance));
    return persona;
}

std::vector<NamedPattern> patterns_of(ShapeReader& shape, const Json& rows) {
    std::vector<NamedPattern> patterns;
    for (const Json& row : rows.items()) {
        std::string name = text_or(shape.member(row, "name"));
        if (!name.empty())
            patterns.push_back(
                {.name = std::move(name), .description = row.at("description").as_string()});
    }
    return patterns;
}

} // namespace

DiscutereClient::DiscutereClient(std::string_view base_url, std::optional<std::string> user_id,
                                 Transport transport)
    : base_(base_of(base_url)), user_id_(std::move(user_id)), transport_(std::move(transport)) {}

HttpCall DiscutereClient::call(const std::string& path) const {
    HttpCall made{.url = base_ + path};
    if (user_id_) {
        made.headers.emplace_back("x-user-id", *user_id_);
        made.headers.emplace_back("x-user-role", "admin");
    }
    return made;
}

Expected<std::vector<PersonaConsensus>> DiscutereClient::persona_consensus(
    const std::string& gap_id) const {
    const Expected<Json> data = fetch_json(
        transport_,
        call("/api/admin/consensus/" + portus::percent_encode_component(gap_id) + "/personas"),
        kUnavailable);
    if (!data) return support::Unexpected(data.error());
    ShapeReader shape;
    std::vector<PersonaConsensus> personas;
    for (const Json& row : shape.items(shape.member(*data, "personas")))
        personas.push_back(persona_of(shape, row));
    if (shape.is_broken()) return support::failure(kBrokenShape);
    return personas;
}

Expected<std::string> DiscutereClient::create_gap(const NewGap& gap) const {
    Json body = Json::object({{"title", gap.title}, {"description", gap.description}});
    if (gap.game_id) body.set("gameId", *gap.game_id);
    HttpCall request = call("/api/admin/gaps");
    request.method = "POST";
    request.headers.emplace_back("content-type", "application/json");
    request.body = body.dump();
    const Expected<Json> data = fetch_json(transport_, request, kUnavailable);
    if (!data) return support::Unexpected(data.error());
    if (data->is_null()) return support::failure(kBrokenShape);
    if (!portus::web::js::truthy(data->at("gapId"))) return support::failure(kUnavailable);
    return portus::web::js::to_string(data->at("gapId"));
}

Expected<std::vector<GamePatterns>> DiscutereClient::game_patterns() const {
    // mechanics と aesthetics を読める口は、これしか無い
    const Expected<Json> data = fetch_json(
        transport_, call("/learning/data?layer=games&limit=40&detailLimit=24"), kUnavailable);
    if (!data) return support::Unexpected(data.error());
    ShapeReader shape;
    std::vector<GamePatterns> games;
    for (const Json& row : shape.items(shape.member(*data, "games"))) {
        games.push_back({.game_id = text_or(shape.member(row, "id")),
                         .title = text_or(row.at("title")),
                         .mechanics = patterns_of(shape, row.at("mechanics")),
                         .aesthetics = patterns_of(shape, row.at("aesthetics"))});
    }
    if (shape.is_broken()) return support::failure(kBrokenShape);
    return games;
}

} // namespace thaleia::clients
