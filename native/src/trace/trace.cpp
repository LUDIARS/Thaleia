// Domain: traceability-links
#include "trace/trace.h"

#include "support/collation.h"
#include "support/run_together.h"
#include "support/taken.h"
#include "text/normalize.h"

#include <algorithm>
#include <set>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace thaleia::trace {
namespace {

using clients::GraphNode;
using clients::SpecLink;
using portus::Json;
using support::compare_names;
using support::Expected;
using text::normalize_name;

using LinksByFrom = std::unordered_map<std::string_view, std::vector<const SpecLink*>>;

struct TracedFunction {
    const GraphNode* node;
    std::vector<const SpecLink*> links;
};

// 関数に直接付いたつながりと、そのファイルに付いたつながり。同じ節は 1 つにし、確からしい順に
std::vector<const SpecLink*> links_of(const LinksByFrom& by_from, const GraphNode& node) {
    std::vector<const SpecLink*> links;
    std::set<std::pair<std::string_view, std::string_view>> seen;
    const auto add = [&](const std::string& from) {
        const auto found = by_from.find(from);
        if (found == by_from.end()) return;
        for (const SpecLink* link : found->second)
            if (seen.emplace(link->clause_heading, link->clause_file).second) links.push_back(link);
    };
    add(node.id);
    if (!node.path.empty()) add(node.path);
    std::ranges::stable_sort(
        links, [](const SpecLink* a, const SpecLink* b) { return a->confidence > b->confidence; });
    return links;
}

bool comes_first(const TracedFunction& a, const TracedFunction& b) {
    if (a.links.size() != b.links.size()) return a.links.size() > b.links.size();
    const auto by_name = compare_names(a.node->name, b.node->name);
    return by_name != 0 ? by_name < 0 : compare_names(a.node->id, b.node->id) < 0;
}

Json function_json(const TracedFunction& function) {
    Json::Array links;
    for (const SpecLink* link : function.links)
        links.push_back(Json::object({{"clauseHeading", link->clause_heading},
                                      {"clauseFile", link->clause_file},
                                      {"confidence", link->confidence},
                                      {"ratified", link->is_ratified}}));
    return Json::object({{"id", function.node->id},
                         {"name", function.node->name},
                         {"path", function.node->path},
                         {"specLinks", std::move(links)}});
}

const std::vector<std::string>* anchors_of(const clients::Implementors& implementors,
                                           const std::string& domain) {
    const std::string wanted = normalize_name(domain);
    for (const auto& each : implementors.domains())
        if (normalize_name(each.name) == wanted) return &each.anchors;
    return nullptr;
}

DomainTrace packed(const std::string& domain, bool is_matched,
                   std::span<const TracedFunction> functions, double max_functions) {
    const std::size_t shown = support::taken(functions.size(), max_functions);
    DomainTrace made{.json = {}, .is_matched = is_matched, .functions = shown};
    Json::Array list;
    for (const TracedFunction& function : functions.first(shown)) {
        if (!function.links.empty()) ++made.linked;
        list.push_back(function_json(function));
    }
    made.json = Json::object(
        {{"domain", domain},
         {"matched", is_matched},
         {"functions", std::move(list)},
         {"summary", Json::object({{"functionCount", shown},
                                   {"linkedFunctions", made.linked},
                                   {"truncated", support::is_cut(functions.size(), max_functions)},
                                   {"totalImplementors", functions.size()}})}});
    return made;
}

} // namespace

Expected<CodeFacts> load_code_facts(const clients::AnatomiaClient& anatomia,
                                    const std::string& project) {
    auto [implementors, graph, links] = support::run_together(
        [&] { return anatomia.implementors(project); }, [&] { return anatomia.graph(project); },
        [&] { return anatomia.spec_links(project); });
    if (!implementors) return support::Unexpected(implementors.error());
    if (!graph) return support::Unexpected(graph.error());
    if (!links) return support::Unexpected(links.error());
    return CodeFacts{.implementors = *std::move(implementors),
                     .graph = *std::move(graph),
                     .links = *std::move(links)};
}

DomainTrace trace_domain(const std::string& domain, const CodeFacts& facts, double max_functions) {
    const std::vector<std::string>* anchors = anchors_of(facts.implementors, domain);
    if (anchors == nullptr) return packed(domain, false, {}, max_functions);

    std::unordered_map<std::string_view, const GraphNode*> nodes;
    for (const GraphNode& node : facts.graph.nodes) nodes[node.id] = &node;
    LinksByFrom by_from;
    for (const SpecLink& link : facts.links) by_from[link.from].push_back(&link);

    std::vector<TracedFunction> functions;
    for (const std::string& anchor : *anchors) {
        const auto node = nodes.find(anchor);
        if (node == nodes.end()) continue; // 古い解析の錨など、グラフに無いもの
        functions.push_back({.node = node->second, .links = links_of(by_from, *node->second)});
    }
    std::ranges::stable_sort(functions, comes_first);
    return packed(domain, true, functions, max_functions);
}

Json trace_spec(const SpecTarget& spec, const CodeFacts& facts, double max_functions) {
    std::unordered_set<std::string> seen;
    Json::Array names;
    Json::Array domains;
    std::size_t matched = 0;
    std::size_t functions = 0;
    std::size_t linked = 0;
    for (const std::string& domain : spec.domains) {
        if (!seen.insert(normalize_name(domain)).second) continue;
        DomainTrace traced = trace_domain(domain, facts, max_functions);
        if (traced.is_matched) ++matched;
        functions += traced.functions;
        linked += traced.linked;
        names.emplace_back(domain);
        domains.push_back(std::move(traced.json));
    }
    const std::size_t count = names.size();
    return Json::object({{"specCode", spec.code},
                         {"specTitle", spec.title},
                         {"targetDomains", std::move(names)},
                         {"domains", std::move(domains)},
                         {"summary", Json::object({{"domainCount", count},
                                                   {"matchedDomains", matched},
                                                   {"functionCount", functions},
                                                   {"linkedFunctions", linked}})}});
}

std::vector<std::string> target_domain_names(std::span<const clients::SpecTarget> targets,
                                             std::span<const clients::SpecDomain> domains) {
    std::unordered_map<std::string_view, const std::string*> name_by_id;
    for (const clients::SpecDomain& domain : domains) name_by_id[domain.id] = &domain.name;
    std::vector<std::string> names;
    for (const clients::SpecTarget& target : targets) {
        if (target.kind != "domain") continue;
        const auto name = name_by_id.find(target.ref_id);
        if (name != name_by_id.end() && !name->second->empty()) names.push_back(*name->second);
    }
    return names;
}

Expected<std::optional<Json>> run_spec_trace(const clients::PraeformaClient& praeforma,
                                             const clients::AnatomiaClient& anatomia,
                                             const SpecRequest& request) {
    const auto specs = praeforma.specs(request.praeforma_project);
    if (!specs) return support::Unexpected(specs.error());
    const auto spec = std::ranges::find(*specs, request.spec_code, &clients::SpecRow::code);
    if (spec == specs->end()) return std::optional<Json>();

    const auto [targets, domains] = support::run_together(
        [&] { return praeforma.spec_targets(request.praeforma_project, spec->id); },
        [&] { return praeforma.domains(request.praeforma_project); });
    if (!targets) return support::Unexpected(targets.error());
    if (!domains) return support::Unexpected(domains.error());
    const Expected<CodeFacts> facts = load_code_facts(anatomia, request.anatomia_project);
    if (!facts) return support::Unexpected(facts.error());
    return std::optional(trace_spec({.code = spec->code,
                                     .title = spec->title,
                                     .domains = target_domain_names(*targets, *domains)},
                                    *facts, request.max_functions));
}

} // namespace thaleia::trace
