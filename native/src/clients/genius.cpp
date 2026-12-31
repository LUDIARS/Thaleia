// Domain: external-clients
#include "clients/genius.h"

#include "support/json_shape.h"

#include <utility>

namespace thaleia::clients {

using portus::Json;
using support::Expected;
using support::text_or;

GeniusClient::GeniusClient(std::string_view base_url, Transport transport)
    : base_(base_of(base_url)), transport_(std::move(transport)) {}

Expected<std::vector<GeniusCard>> GeniusClient::query(const std::string& text) const {
    constexpr int kCards = 8;
    // 施策の評価は業務の判断なので、domain は work に決める
    const HttpCall call{
        .method = "POST",
        .url = base_ + "/api/clone/query",
        .headers = {{"content-type", "application/json"}, {"accept", "application/json"}},
        .body = Json::object({{"text", text}, {"domain", "work"}, {"k", kCards}}).dump()};
    const Expected<Json> data = fetch_json(transport_, call, "GeniusUnavailableError");
    if (!data) return support::Unexpected(data.error());
    support::ShapeReader shape;
    std::vector<GeniusCard> cards;
    for (const Json& row : shape.items(shape.member(*data, "cards"))) {
        cards.push_back({.id = text_or(shape.member(row, "id")),
                         .situation = text_or(row.at("situation")),
                         .judgment = text_or(row.at("judgment")),
                         .rationale = text_or(row.at("rationale"))});
    }
    if (shape.is_broken()) return support::failure("TypeError");
    return cards;
}

} // namespace thaleia::clients
