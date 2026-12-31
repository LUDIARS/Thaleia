// Domain: external-clients
#include "clients/anatomia.h"

#include "support/json_shape.h"

#include <portus/util.hpp>
#include <portus/web/text/coerce.hpp>

#include <utility>

namespace thaleia::clients {
namespace {

using portus::Json;
using support::Expected;
using support::first_present;
using support::ShapeReader;
using support::text_or;

constexpr const char* kBrokenShape = "TypeError";

template <class T>
Expected<T> checked(T value, const ShapeReader& shape) {
    if (shape.is_broken()) return support::failure(kBrokenShape);
    return value;
}

// 配列でなければ空 (Array.isArray で分けている所)
const Json::Array& loose_items(const Json& value) { return value.items(); }

std::vector<std::string> ids_of(ShapeReader& shape, const Json& references, const char* key) {
    std::vector<std::string> ids;
    for (const Json& reference : loose_items(references))
        ids.push_back(text_or(shape.member(reference, key)));
    return ids;
}

std::vector<GraphEdge> edges_of(ShapeReader& shape, const Json& rows) {
    std::vector<GraphEdge> edges;
    edges.reserve(rows.items().size());
    for (const Json& row : shape.items(rows))
        edges.push_back({.from = text_or(shape.member(row, "from")), .to = text_or(row.at("to"))});
    return edges;
}

Proposal proposal_of(ShapeReader& shape, const Json& row) {
    Proposal proposal{.id = text_or(shape.member(row, "proposalId")),
                      .rule = text_or(row.at("rule")),
                      .action = text_or(row.at("action")),
                      .targets = {},
                      .is_done = row.at("task").at("status").as_string() == "done"};
    for (const Json& target : loose_items(row.at("targets"))) {
        std::string name = text_or(
            first_present(first_present(shape.member(target, "domainId"), target.at("moduleId")),
                          first_present(target.at("id"), target.at("file"))));
        if (!name.empty()) proposal.targets.push_back(std::move(name));
    }
    return proposal;
}

} // namespace

void Implementors::set(std::string name, std::vector<std::string> anchors) {
    const auto [place, is_new] = index_.try_emplace(name, domains_.size());
    if (is_new) {
        domains_.push_back({.name = std::move(name), .anchors = std::move(anchors)});
    } else {
        domains_[place->second].anchors = std::move(anchors);
    }
}

const std::vector<std::string>& Implementors::of(const std::string& name) const {
    static const std::vector<std::string> none;
    const auto place = index_.find(name);
    return place == index_.end() ? none : domains_[place->second].anchors;
}

AnatomiaClient::AnatomiaClient(std::string_view base_url, Transport transport)
    : base_(base_of(base_url)), transport_(std::move(transport)) {}

Expected<Json> AnatomiaClient::get(const std::string& path) const {
    return fetch_json(transport_, {.url = base_ + path}, "AnatomiaUnavailableError");
}

Expected<Json> AnatomiaClient::get_view(const std::string& project, std::string_view view) const {
    return get("/api/projects/" + portus::percent_encode_component(project) + "/" +
               std::string(view));
}

Expected<std::vector<std::string>> AnatomiaClient::domain_names(const std::string& project) const {
    const Expected<Json> data = get_view(project, "domains");
    if (!data) return support::Unexpected(data.error());
    ShapeReader shape;
    std::vector<std::string> names;
    for (const Json& row : loose_items(*data)) {
        std::string name = text_or(first_present(shape.member(row, "domain"), row.at("name")));
        if (!name.empty()) names.push_back(std::move(name));
    }
    return checked(std::move(names), shape);
}

Expected<std::vector<std::string>> AnatomiaClient::screen_names(const std::string& project) const {
    const Expected<Json> data = get_view(project, "screens");
    if (!data) return support::Unexpected(data.error());
    ShapeReader shape;
    std::vector<std::string> names;
    for (const Json& row : shape.items(shape.member(*data, "screens"))) {
        std::string name = text_or(shape.member(row, "name"));
        if (!name.empty()) names.push_back(std::move(name));
    }
    return checked(std::move(names), shape);
}

Expected<std::vector<std::string>> AnatomiaClient::scene_names(const std::string& project) const {
    const Expected<Json> data = get_view(project, "scenes");
    if (!data) return support::Unexpected(data.error());
    ShapeReader shape;
    std::vector<std::string> names;
    for (const Json& row : shape.items(shape.member(*data, "merged"))) {
        std::string name = text_or(first_present(shape.member(row, "name"), row.at("id")));
        if (!name.empty()) names.push_back(std::move(name));
    }
    return checked(std::move(names), shape);
}

Expected<std::vector<SpecLink>> AnatomiaClient::spec_links(const std::string& project) const {
    const Expected<Json> data = get_view(project, "spec-links");
    if (!data) return support::Unexpected(data.error());
    ShapeReader shape;
    std::vector<SpecLink> links;
    links.reserve(data->items().size());
    for (const Json& row : loose_items(*data)) {
        links.push_back({.from = text_or(shape.member(row, "from")),
                         .from_name = text_or(row.at("fromName")),
                         .clause_heading = text_or(row.at("clauseHeading")),
                         .clause_file = text_or(row.at("clauseFile")),
                         .confidence = row.at("confidence").as_number(),
                         .is_ratified = portus::web::js::truthy(row.at("ratified"))});
    }
    return checked(std::move(links), shape);
}

Expected<Graph> AnatomiaClient::graph(const std::string& project) const {
    const Expected<Json> data =
        get("/api/graph?project=" + portus::percent_encode_component(project));
    if (!data) return support::Unexpected(data.error());
    ShapeReader shape;
    Graph graph;
    const Json& nodes = shape.member(*data, "nodes");
    graph.nodes.reserve(nodes.items().size());
    for (const Json& node : shape.items(nodes)) {
        graph.nodes.push_back({.id = text_or(shape.member(node, "id")),
                               .name = text_or(node.at("name")),
                               .path = text_or(node.at("sourceRange").at("filePath"))});
    }
    graph.edges = edges_of(shape, data->at("edges"));
    return checked(std::move(graph), shape);
}

Expected<Implementors> AnatomiaClient::implementors(const std::string& project) const {
    const Expected<Json> data = get_view(project, "domain-view");
    if (!data) return support::Unexpected(data.error());
    ShapeReader shape;
    Implementors implementors;
    for (const Json& view : shape.items(shape.member(*data, "views"))) {
        std::vector<std::string> anchors;
        for (const Json& anchor : loose_items(shape.member(view, "implementors")))
            anchors.push_back(text_or(anchor));
        implementors.set(text_or(view.at("domain")), std::move(anchors));
    }
    return checked(std::move(implementors), shape);
}

Expected<std::vector<Hotspot>> AnatomiaClient::hotspots(const std::string& project) const {
    const Expected<Json> data = get_view(project, "hotspots");
    if (!data) return support::Unexpected(data.error());
    ShapeReader shape;
    std::vector<Hotspot> hotspots;
    const Json& rows = data->is_array() ? *data : shape.member(*data, "hotspots");
    for (const Json& row : loose_items(rows)) {
        const Json& id = first_present(first_present(shape.member(row, "id"), row.at("anchorId")),
                                       row.at("name"));
        hotspots.push_back(
            {.id = text_or(id), .path = text_or(first_present(row.at("path"), row.at("file")))});
    }
    return checked(std::move(hotspots), shape);
}

Expected<std::vector<GraphEdge>> AnatomiaClient::entrypoint_edges(
    const std::string& project) const {
    const Expected<Json> data = get_view(project, "entrypoint-graph");
    if (!data) return support::Unexpected(data.error());
    ShapeReader shape;
    return checked(edges_of(shape, shape.member(*data, "graphEdges")), shape);
}

Expected<std::vector<BusinessDomain>> AnatomiaClient::business_domains(
    const std::string& project) const {
    const Expected<Json> data = get_view(project, "business-domain-view");
    if (!data) return support::Unexpected(data.error());
    ShapeReader shape;
    std::vector<BusinessDomain> domains;
    for (const Json& row : shape.items(shape.member(*data, "domains"))) {
        domains.push_back(
            {.id = text_or(shape.member(row, "id")),
             .name = text_or(first_present(row.at("name"), row.at("id"))),
             .program_domains = ids_of(shape, row.at("programDomains"), "programDomainId")});
    }
    return checked(std::move(domains), shape);
}

Expected<ProgramDomainView> AnatomiaClient::program_domain_view(const std::string& project) const {
    const Expected<Json> data = get_view(project, "program-domain-view");
    if (!data) return support::Unexpected(data.error());
    ShapeReader shape;
    ProgramDomainView view;
    for (const Json& layer : shape.items(shape.member(*data, "layers"))) {
        for (const Json& row : shape.items(shape.member(layer, "domains"))) {
            view.domains.push_back(
                {.id = text_or(shape.member(row, "id")),
                 .misfit_count = row.at("misfitCount").as_number(),
                 .business_domains = ids_of(shape, row.at("businessDomains"), "businessDomainId")});
        }
    }
    for (const Json& row : shape.items(data->at("proposals")))
        view.proposals.push_back(proposal_of(shape, row));
    return checked(std::move(view), shape);
}

} // namespace thaleia::clients
