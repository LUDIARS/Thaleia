// Domain: http-api
#include "routes/reply.h"

#include <portus/text.hpp>

#include <cmath>
#include <limits>

namespace thaleia::routes {

using portus::Json;
using portus::Reply;

Reply json_reply(const Json& data, int status) {
    return {status, data.dump(), {{"content-type", "application/json"}}};
}

Json error_json(std::string_view error, std::string_view hint) {
    Json json = Json::object({{"error", error}});
    if (!hint.empty()) json.set("hint", hint);
    return json;
}

Reply text_reply(int status, std::string_view text) {
    return {status, std::string(text), {{"content-type", "text/plain; charset=UTF-8"}}};
}

Reply internal_error_reply() { return text_reply(kInternalError, "Internal Server Error"); }

Reply page_reply(const portus::markup::Html& page, int status) {
    constexpr const char* kPolicy =
        "default-src 'none'; style-src 'self'; script-src 'self'; connect-src 'self'; "
        "form-action 'self'; base-uri 'none'; frame-ancestors 'none'";
    return {status,
            page.str(),
            {{"content-type", "text/html; charset=UTF-8"},
             {"content-security-policy", kPolicy},
             {"x-content-type-options", "nosniff"},
             {"cache-control", "no-cache"}}};
}

std::string query_text(const portus::RequestContext& request, std::string_view key) {
    return std::string(portus::ecma_trim(request.query_first(key).value_or("")));
}

double query_number(const portus::RequestContext& request, std::string_view key) {
    constexpr double kNotNumber = std::numeric_limits<double>::quiet_NaN();
    const std::optional<std::string> value = request.query_first(key);
    return value ? portus::js_number(*value).value_or(kNotNumber) : kNotNumber;
}

double query_max(const portus::RequestContext& request, double fallback) {
    const double max = query_number(request, "max");
    return std::isfinite(max) && max > 0 ? max : fallback;
}

} // namespace thaleia::routes
