// Domain: traceability-links
#include "links/deeplink.h"

#include <portus/util.hpp>
#include <portus/web/net/web_url.hpp>

namespace thaleia::links {
namespace {

using portus::Json;

Json opened(const std::optional<std::string>& web_url, const char* page, const std::string& id) {
    if (!web_url || id.empty()) return {};
    const auto parsed = portus::web::net::parse_web_url(*web_url);
    if (!parsed || !portus::web::net::is_http(*parsed)) return {};
    if (!parsed->username.empty() || !parsed->password.empty()) return {};
    std::string base = *web_url;
    while (base.ends_with('/')) base.pop_back();
    return base + page + portus::percent_encode_component(id);
}

} // namespace

Json discutere_gap_url(const std::optional<std::string>& web_url, const std::string& gap_id) {
    return opened(web_url, "/api/admin/consensus?gap=", gap_id);
}

Json genius_card_url(const std::optional<std::string>& web_url, const std::string& card_id) {
    return opened(web_url, "/?card=", card_id);
}

} // namespace thaleia::links
