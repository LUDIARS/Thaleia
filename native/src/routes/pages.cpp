// Domain: http-api
#include "routes/pages.h"

#include "routes/code_views.h"
#include "routes/reply.h"
#include "screens/detail_screen.h"
#include "screens/embedded.h"
#include "screens/list_screen.h"
#include "screens/unified_screen.h"

#include <optional>
#include <string>
#include <string_view>

namespace thaleia::routes {
namespace {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

Reply list_page(const Services& services) {
    const auto summaries = services.store.summaries();
    if (!summaries) return internal_error_reply();
    return page_reply(screens::list_screen(services.config, *summaries));
}

Reply detail_page(const Services& services, const std::string& id_text) {
    const auto id = initiative::InitiativeId::parse(id_text);
    if (!id) return page_reply(screens::missing_screen(), kNotFound);
    const auto found = services.store.find(*id);
    if (!found) return internal_error_reply();
    if (found->is_null()) return page_reply(screens::missing_screen(), kNotFound);
    const auto runs = services.store.evaluations(*id);
    if (!runs) return internal_error_reply();
    const Json latest = runs->empty() ? Json() : runs->front();
    const Json previous = runs->size() < 2 ? Json() : (*runs)[1];
    const Json diff = initiative::evaluation_diff(previous, latest);
    return page_reply(screens::detail_screen(
        services.config, {.initiative = *found, .evaluation = latest, .diff = diff}));
}

Reply unified_page(const Services& services, const RequestContext& request) {
    const screens::UnifiedQuery query{.anatomia_project = query_text(request, "anatomiaProject"),
                                      .praeforma_project = query_text(request, "pfProject"),
                                      .label = query_text(request, "label")};
    if (query.anatomia_project.empty()) return page_reply(screens::unified_start(query));
    const Answer answer = unified_answer(services, request);
    if (answer.status == kOk) return page_reply(screens::unified_result(query, answer.body));
    return page_reply(screens::unified_error(query, answer.body.at("error").as_string() + " " +
                                                        answer.body.at("hint").as_string()),
                      answer.status);
}

portus::RouteDef asset(const char* path, std::string_view body, const char* type) {
    return {"GET", path, [body, type](RequestContext&) {
                return Reply(kOk, std::string(body),
                             {{"content-type", type},
                              {"cache-control", "no-cache"},
                              {"x-content-type-options", "nosniff"}});
            }};
}

} // namespace

std::vector<portus::RouteDef> page_routes(const Services& services) {
    constexpr const char* kCss = "text/css; charset=utf-8";
    return {{"GET", "/", [&services](RequestContext&) { return list_page(services); }},
            {"GET", "/initiatives/{id}",
             [&services](RequestContext& request) {
                 return detail_page(services, request.params.at("id").as_string());
             }},
            {"GET", "/unified",
             [&services](RequestContext& request) { return unified_page(services, request); }},
            asset("/assets/style.css", screens::style_css, kCss),
            asset("/assets/unified.css", screens::unified_css, kCss),
            asset("/assets/app.js", screens::app_js, "text/javascript; charset=utf-8")};
}

} // namespace thaleia::routes
