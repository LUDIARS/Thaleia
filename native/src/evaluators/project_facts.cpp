// Domain: evaluation
#include "evaluators/project_facts.h"

#include "evaluators/axis.h"
#include "support/expected.h"
#include "support/run_together.h"

#include <algorithm>
#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace thaleia::evaluators {
namespace {

using TextSet = std::unordered_set<std::string_view>;

TextSet anchors_of(const ProjectFacts& facts, const std::string& domain) {
    const std::vector<std::string>& anchors = facts.implementors.of(domain);
    return TextSet(anchors.begin(), anchors.end());
}

const std::vector<clients::GraphEdge>& fan_in_edges(const ProjectFacts& facts) {
    if (!facts.entrypoint_edges.empty() || !facts.graph) return facts.entrypoint_edges;
    return facts.graph->edges;
}

// 取れた値を置く。取れなければ欠損に足す
template <class To, class From>
void settle(To& to, support::Expected<From>& answer, std::string_view code,
            initiative::MissingList& missing) {
    if (answer) {
        to = *std::move(answer);
    } else {
        missing.push_back(missing_from(code, answer.error()));
    }
}

} // namespace

ProjectFacts load_project_facts(const std::optional<clients::AnatomiaClient>& anatomia,
                                const std::string& project) {
    ProjectFacts facts;
    if (!anatomia) {
        facts.missing.push_back(unconfigured("anatomia", "ANATOMIA_BASE_URL"));
        return facts;
    }
    auto [domains, implementors, graph, edges, hotspots, business, program, links] =
        support::run_together([&] { return anatomia->domain_names(project); },
                              [&] { return anatomia->implementors(project); },
                              [&] { return anatomia->graph(project); },
                              [&] { return anatomia->entrypoint_edges(project); },
                              [&] { return anatomia->hotspots(project); },
                              [&] { return anatomia->business_domains(project); },
                              [&] { return anatomia->program_domain_view(project); },
                              [&] { return anatomia->spec_links(project); });
    initiative::MissingList& missing = facts.missing;
    settle(facts.domains, domains, "anatomia_domains_unavailable", missing);
    settle(facts.implementors, implementors, "anatomia_domain_view_unavailable", missing);
    settle(facts.graph, graph, "anatomia_graph_unavailable", missing);
    settle(facts.entrypoint_edges, edges, "anatomia_entrypoint_graph_unavailable", missing);
    settle(facts.hotspots, hotspots, "anatomia_hotspots_unavailable", missing);
    settle(facts.business_domains, business, "anatomia_business_domain_view_unavailable", missing);
    settle(facts.program_view, program, "anatomia_program_domain_view_unavailable", missing);
    settle(facts.spec_links, links, "anatomia_spec_links_unavailable", missing);
    return facts;
}

DomainSize domain_size(const ProjectFacts& facts, const std::string& domain) {
    const TextSet anchors = anchors_of(facts, domain);
    DomainSize size;
    if (!facts.graph || anchors.empty()) return size;
    TextSet files;
    for (const clients::GraphNode& node : facts.graph->nodes) {
        if (!anchors.contains(node.id)) continue;
        ++size.functions;
        if (!node.path.empty()) files.insert(node.path);
    }
    size.files = files.size();
    return size;
}

std::size_t domain_fan_in(const ProjectFacts& facts, const std::string& domain) {
    const TextSet anchors = anchors_of(facts, domain);
    if (anchors.empty()) return 0;
    return static_cast<std::size_t>(
        std::ranges::count_if(fan_in_edges(facts), [&](const clients::GraphEdge& edge) {
            return anchors.contains(edge.to) && !anchors.contains(edge.from);
        }));
}

std::size_t fan_in_reference(const ProjectFacts& facts) {
    constexpr std::size_t kTopShare = 10; // 上位 1/10
    std::unordered_map<std::string_view, std::size_t> counts;
    for (const clients::GraphEdge& edge : fan_in_edges(facts)) ++counts[edge.to];
    if (counts.empty()) return 0;
    std::vector<std::size_t> sorted;
    sorted.reserve(counts.size());
    for (const auto& [to, count] : counts) sorted.push_back(count);
    std::ranges::sort(sorted, std::greater{});
    return sorted[std::max<std::size_t>(sorted.size() / kTopShare, 1) - 1];
}

initiative::MissingList missing_for(const ProjectFacts& facts,
                                    std::initializer_list<std::string_view> codes) {
    initiative::MissingList picked;
    for (const initiative::Missing& missing : facts.missing) {
        if (missing.code == "anatomia_unconfigured" ||
            std::ranges::find(codes, missing.code) != codes.end())
            picked.push_back(missing);
    }
    return picked;
}

} // namespace thaleia::evaluators
