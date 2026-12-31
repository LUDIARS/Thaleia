// Domain: external-clients
#include "clients/praeforma.h"

#include "support/json_shape.h"

#include <portus/util.hpp>

#include <utility>

namespace thaleia::clients {
namespace {

using portus::Json;
using support::Expected;
using support::ShapeReader;
using support::text_or;

constexpr const char* kBrokenShape = "TypeError";

std::optional<Json> field(const Json& row, std::string_view key) {
    const Json* value = row.find(key);
    return value == nullptr ? std::nullopt : std::optional(*value);
}

} // namespace

PraeformaClient::PraeformaClient(std::string_view base_url, const std::optional<std::string>& token,
                                 Transport transport)
    : base_(base_of(base_url)),
      headers_{{"accept", "application/json"}},
      transport_(std::move(transport)) {
    if (token && !token->empty()) headers_.emplace_back("authorization", "Bearer " + *token);
}

Expected<Json> PraeformaClient::get(const std::string& project, const std::string& path) const {
    return fetch_json(
        transport_,
        {.url = base_ + "/api/projects/" + portus::percent_encode_component(project) + path,
         .headers = headers_},
        "Error");
}

Expected<std::vector<SpecDomain>> PraeformaClient::domains(const std::string& project) const {
    const Expected<Json> data = get(project, "/domains");
    if (!data) return support::Unexpected(data.error());
    if (!data->at("items").is_array()) return support::failure(kBrokenShape);
    ShapeReader shape;
    std::vector<SpecDomain> domains;
    for (const Json& row : data->at("items").items())
        domains.push_back(
            {.id = text_or(shape.member(row, "id")), .name = text_or(row.at("name"))});
    if (shape.is_broken()) return support::failure(kBrokenShape);
    return domains;
}

Expected<std::vector<SpecRow>> PraeformaClient::specs(const std::string& project) const {
    // 省くと 50 件で切られる
    const Expected<Json> data = get(project, "/specs?limit=500");
    if (!data) return support::Unexpected(data.error());
    if (!data->at("items").is_array()) return support::failure(kBrokenShape);
    ShapeReader shape;
    std::vector<SpecRow> specs;
    for (const Json& row : data->at("items").items()) {
        specs.push_back({.id = text_or(shape.member(row, "id")),
                         .code = text_or(row.at("code")),
                         .title = text_or(row.at("title")),
                         .status = field(row, "status"),
                         .priority = field(row, "priority")});
    }
    if (shape.is_broken()) return support::failure(kBrokenShape);
    return specs;
}

Expected<std::vector<SpecTarget>> PraeformaClient::spec_targets(const std::string& project,
                                                                const std::string& spec_id) const {
    const Expected<Json> data = get(project, "/specs/" + portus::percent_encode_component(spec_id));
    if (!data) return support::Unexpected(data.error());
    ShapeReader shape;
    std::vector<SpecTarget> targets;
    for (const Json& row : shape.items(shape.member(*data, "targets")))
        targets.push_back(
            {.kind = text_or(shape.member(row, "kind")), .ref_id = text_or(row.at("refId"))});
    if (shape.is_broken()) return support::failure(kBrokenShape);
    return targets;
}

} // namespace thaleia::clients
