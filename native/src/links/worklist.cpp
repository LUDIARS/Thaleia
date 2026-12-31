// Domain: traceability-links
#include "links/worklist.h"

#include "support/collation.h"
#include "support/run_together.h"
#include "support/taken.h"

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace thaleia::links {
namespace {

using clients::GraphNode;
using clients::SpecLink;
using portus::Json;

// 並べる順。確からしさは JSON の数なので、必ず有限
bool comes_first(const SpecLink* a, const SpecLink* b) {
    if (a->is_ratified != b->is_ratified) return !a->is_ratified;
    if (a->confidence != b->confidence) return a->confidence < b->confidence;
    return support::compare_names(a->clause_heading, b->clause_heading) < 0;
}

Json item_json(const SpecLink& link, const GraphNode* node, bool is_low) {
    Json reasons = Json::array();
    if (!link.is_ratified) reasons.push_back("unratified");
    if (is_low) reasons.push_back("low-confidence");
    return Json::object({{"from", link.from},
                         {"fromName", link.from_name},
                         {"resolvedName", node == nullptr ? Json() : Json(node->name)},
                         {"resolvedPath", node == nullptr ? Json() : Json(node->path)},
                         {"clauseHeading", link.clause_heading},
                         {"clauseFile", link.clause_file},
                         {"confidence", link.confidence},
                         {"ratified", link.is_ratified},
                         {"reasons", std::move(reasons)}});
}

} // namespace

Json build_worklist(std::span<const SpecLink> links, const clients::Graph& graph,
                    const WorklistOptions& options) {
    std::unordered_map<std::string_view, const GraphNode*> nodes;
    for (const GraphNode& node : graph.nodes) nodes[node.id] = &node;

    const auto is_low = [&](const SpecLink& link) {
        return link.confidence < options.confidence_threshold;
    };
    std::vector<const SpecLink*> flagged;
    std::size_t unratified = 0;
    std::size_t low = 0;
    for (const SpecLink& link : links) {
        if (!link.is_ratified) ++unratified;
        if (is_low(link)) ++low;
        if (!link.is_ratified || is_low(link)) flagged.push_back(&link);
    }
    std::ranges::stable_sort(flagged, comes_first);

    const std::size_t shown = support::taken(flagged.size(), options.max_items);
    Json::Array items;
    for (const SpecLink* link : std::span(flagged).first(shown)) {
        const auto node = nodes.find(link->from);
        items.push_back(
            item_json(*link, node == nodes.end() ? nullptr : node->second, is_low(*link)));
    }
    return Json::object(
        {{"threshold", options.confidence_threshold},
         {"items", std::move(items)},
         {"summary",
          Json::object({{"totalLinks", links.size()},
                        {"flagged", flagged.size()},
                        {"unratified", unratified},
                        {"lowConfidence", low},
                        {"shown", shown},
                        {"truncated", support::is_cut(flagged.size(), options.max_items)}})}});
}

support::Expected<Json> worklist(const clients::AnatomiaClient& anatomia,
                                 const std::string& project, const WorklistOptions& options) {
    const auto [links, graph] = support::run_together([&] { return anatomia.spec_links(project); },
                                                      [&] { return anatomia.graph(project); });
    if (!links) return support::Unexpected(links.error());
    if (!graph) return support::Unexpected(graph.error());
    return build_worklist(*links, *graph, options);
}

} // namespace thaleia::links
