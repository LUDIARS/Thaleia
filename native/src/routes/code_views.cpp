// Domain: http-api
#include "routes/code_views.h"

#include "links/worklist.h"
#include "routes/reply.h"
#include "trace/trace.h"
#include "unified/unified.h"

#include <portus/util.hpp>

#include <optional>
#include <string>
#include <utility>

namespace thaleia::routes {
namespace {

using portus::Json;
using portus::RequestContext;

Answer problem(int status, std::string_view error, std::string_view hint = {}) {
    return {.status = status, .body = error_json(error, hint)};
}
Answer anatomia_unset() {
    return problem(kUnavailable, "anatomia_unconfigured", "ANATOMIA_BASE_URL を設定してください");
}
Answer upstream_failed() { return problem(kBadGateway, "upstream_failed"); }

Answer domain_trace(const Services& services, const RequestContext& request) {
    const std::string project = query_text(request, "project");
    const std::string domain = query_text(request, "domain");
    if (project.empty() || domain.empty())
        return problem(kBadRequest, "project と domain クエリは必須です");
    if (!services.upstreams.anatomia) return anatomia_unset();
    const auto facts = trace::load_code_facts(*services.upstreams.anatomia, project);
    if (!facts) return upstream_failed();
    return {
        .status = kOk,
        .body = trace::trace_domain(domain, *facts, query_max(request, trace::kMaxFunctions)).json};
}

Answer spec_trace(const Services& services, const RequestContext& request) {
    const trace::SpecRequest wanted{.praeforma_project = query_text(request, "pfProject"),
                                    .anatomia_project = query_text(request, "anatomiaProject"),
                                    .spec_code = query_text(request, "spec"),
                                    .max_functions = query_max(request, trace::kMaxFunctions)};
    if (wanted.praeforma_project.empty() || wanted.anatomia_project.empty() ||
        wanted.spec_code.empty())
        return problem(kBadRequest, "pfProject / anatomiaProject / spec クエリは必須です");
    if (!services.praeforma || !services.upstreams.anatomia)
        return problem(kUnavailable, "upstream_unconfigured",
                       "PRAEFORMA_BASE_URL と ANATOMIA_BASE_URL を設定してください");
    const auto traced =
        trace::run_spec_trace(*services.praeforma, *services.upstreams.anatomia, wanted);
    if (!traced) return upstream_failed();
    if (!*traced) {
        Answer answer = problem(kNotFound, "spec_not_found");
        answer.body.set("spec", wanted.spec_code);
        return answer;
    }
    return {.status = kOk, .body = **traced};
}

Answer link_worklist(const Services& services, const RequestContext& request) {
    const std::string project = query_text(request, "project");
    if (project.empty()) return problem(kBadRequest, "project クエリは必須です");
    if (!services.upstreams.anatomia) return anatomia_unset();
    const double threshold = query_number(request, "threshold");
    const bool is_threshold = threshold >= 0 && threshold <= 1; // NaN なら偽
    auto list =
        links::worklist(*services.upstreams.anatomia, project,
                        {.confidence_threshold =
                             is_threshold ? threshold : services.config.link_confidence_threshold,
                         .max_items = query_max(request, links::kMaxWorklistItems)});
    if (!list) return upstream_failed();
    return {.status = kOk, .body = *std::move(list)};
}

portus::RouteDef route(const char* path, const Services& services,
                       Answer (*answer)(const Services&, const RequestContext&)) {
    return {"GET", path, [&services, answer](RequestContext& request) {
                const Answer made = answer(services, request);
                return json_reply(made.body, made.status);
            }};
}

} // namespace

Answer unified_answer(const Services& services, const RequestContext& request) {
    const char* const key = request.query_first("anatomiaProject") ? "anatomiaProject" : "project";
    unified::ViewRequest wanted{.label = query_text(request, "label"),
                                .anatomia_project = query_text(request, key),
                                .praeforma_project = std::nullopt};
    const std::string praeforma = query_text(request, "pfProject");
    if (!praeforma.empty()) wanted.praeforma_project = praeforma;
    if (wanted.label.empty())
        wanted.label = praeforma.empty() ? wanted.anatomia_project : praeforma;
    if (wanted.anatomia_project.empty())
        return problem(kBadRequest, "anatomiaProject query is required");
    if (!services.upstreams.anatomia)
        return problem(kUnavailable, "anatomia_unconfigured", "Set ANATOMIA_BASE_URL");
    auto view = unified::run_view(*services.upstreams.anatomia, services.praeforma, wanted,
                                  portus::iso_time(portus::now_ms()));
    if (!view) return upstream_failed();
    return {.status = kOk, .body = *std::move(view)};
}

std::vector<portus::RouteDef> code_view_routes(const Services& services) {
    return {route("/api/trace", services, domain_trace),
            route("/api/trace/spec", services, spec_trace),
            route("/api/links/worklist", services, link_worklist),
            route("/api/unified", services, unified_answer)};
}

} // namespace thaleia::routes
