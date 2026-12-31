// Domain: traceability-links
#include "unified/unified.h"

#include "support/collation.h"
#include "support/run_each.h"
#include "support/run_together.h"
#include "text/normalize.h"

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <span>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace thaleia::unified {
namespace {

using clients::GraphNode;
using clients::SpecLink;
using portus::Json;
using support::compare_names;
using support::Expected;
using text::normalize_name;

using NodeList = std::vector<const GraphNode*>;
using LinkList = std::vector<const SpecLink*>;
using NameSet = std::unordered_set<std::string_view>;

std::string clause_key(const SpecLink& link) {
    return link.clause_file + "|" + link.clause_heading;
}

// 左から順に比べ、最初に違ったところで決める
bool comes_first(std::initializer_list<std::pair<std::string_view, std::string_view>> pairs) {
    for (const auto& [a, b] : pairs) {
        const auto order = compare_names(a, b);
        if (order != 0) return order < 0;
    }
    return false;
}

void sort_functions(NodeList& functions) {
    std::ranges::stable_sort(functions, [](const GraphNode* a, const GraphNode* b) {
        return comes_first({{a->name, b->name}, {a->path, b->path}, {a->id, b->id}});
    });
}

void sort_names(std::vector<std::string_view>& names) {
    std::ranges::stable_sort(
        names, [](std::string_view a, std::string_view b) { return compare_names(a, b) < 0; });
}

Json function_json(const GraphNode& node) {
    return Json::object({{"id", node.id}, {"name", node.name}, {"path", node.path}});
}

Json texts_json(const std::vector<std::string_view>& texts) {
    return Json::Array(texts.begin(), texts.end());
}

// ドメイン 1 つ分の、実装と仕様の節
struct DomainCode {
    NodeList functions;
    LinkList links;
};

// 入力の中の関係を、何度も引けるように並べ直したもの。入力より長く使わない
class CodeIndex {
public:
    explicit CodeIndex(const trace::CodeFacts& code) {
        for (const GraphNode& node : code.graph.nodes) {
            const auto [place, is_new] = node_by_id_.try_emplace(node.id, &node);
            if (is_new) {
                node_ids_.push_back(node.id);
            } else {
                place->second = &node; // 同じ番号は後のもの
            }
        }
        for (const std::string_view id : node_ids_)
            nodes_by_path_[node_by_id_.at(id)->path].push_back(node_by_id_.at(id));
        for (const SpecLink& link : code.links) links_by_from_[link.from].push_back(&link);
        for (const auto& domain : code.implementors.domains()) add_domain(domain);
    }

    [[nodiscard]] const GraphNode* node(std::string_view id) const {
        const auto found = node_by_id_.find(id);
        return found == node_by_id_.end() ? nullptr : found->second;
    }
    [[nodiscard]] const NodeList& nodes_in(std::string_view path) const {
        return found_or_empty(nodes_by_path_, path);
    }
    [[nodiscard]] const DomainCode& domain(std::string_view name) const {
        return found_or_empty(code_by_domain_, name);
    }
    [[nodiscard]] const std::vector<std::string_view>& domains_of(std::string_view node_id) const {
        return found_or_empty(domains_by_node_, node_id);
    }

private:
    template <class T>
    using ByName = std::unordered_map<std::string_view, T>;

    template <class T>
    static const T& found_or_empty(const ByName<T>& map, std::string_view key) {
        static const T none{};
        const auto found = map.find(key);
        return found == map.end() ? none : found->second;
    }

    // 関数に付いたつながりと、そのファイルに付いたつながり。同じ節は先のもの
    [[nodiscard]] LinkList links_of(const GraphNode& node) const {
        LinkList links;
        std::unordered_set<std::string> seen;
        const auto add = [&](const LinkList& more) {
            for (const SpecLink* link : more)
                if (seen.insert(clause_key(*link)).second) links.push_back(link);
        };
        add(found_or_empty(links_by_from_, node.id));
        if (!node.path.empty()) add(found_or_empty(links_by_from_, node.path));
        return links;
    }

    void add_domain(const clients::Implementors::Domain& domain) {
        DomainCode& code = code_by_domain_[domain.name];
        std::unordered_map<std::string, std::size_t> place_by_clause;
        for (const std::string& anchor : domain.anchors) {
            const GraphNode* found = node(anchor);
            if (found == nullptr) continue;
            code.functions.push_back(found);
            domains_by_node_[found->id].push_back(domain.name);
            for (const SpecLink* link : links_of(*found)) {
                const auto [place, is_new] =
                    place_by_clause.try_emplace(clause_key(*link), code.links.size());
                if (is_new) {
                    code.links.push_back(link);
                } else {
                    code.links[place->second] = link; // 同じ節は後の関数のもの
                }
            }
        }
        sort_functions(code.functions);
        std::ranges::stable_sort(code.links, [](const SpecLink* a, const SpecLink* b) {
            if (a->confidence != b->confidence) return a->confidence > b->confidence;
            return comes_first(
                {{a->clause_file, b->clause_file}, {a->clause_heading, b->clause_heading}});
        });
    }

    std::vector<std::string_view> node_ids_; // 届いた順
    ByName<const GraphNode*> node_by_id_;
    ByName<NodeList> nodes_by_path_;
    ByName<LinkList> links_by_from_;
    ByName<DomainCode> code_by_domain_;
    ByName<std::vector<std::string_view>> domains_by_node_;
};

// 並べ替えと集計に使う、仕様 1 件
struct SpecEntry {
    std::string source;
    std::string sort_text;
    NodeList functions = {};
    Json json = {};
};

std::vector<std::string_view> unique_names(std::span<const std::string> names) {
    std::unordered_set<std::string> seen;
    std::vector<std::string_view> unique;
    for (const std::string& name : names)
        if (seen.insert(normalize_name(name)).second) unique.push_back(name);
    return unique;
}

void add_presence(Json& json, const clients::SpecRow& spec) {
    if (spec.status) json.set("status", *spec.status);
    if (spec.priority) json.set("priority", *spec.priority);
}

SpecEntry praeforma_entry(const TargetedSpec& targeted, const ViewInput& input,
                          const CodeIndex& index) {
    const clients::SpecRow& spec = targeted.spec;
    SpecEntry entry{.source = "praeforma", .sort_text = spec.code};
    NameSet seen;
    std::unordered_set<std::string> wanted;
    for (const std::string& domain : targeted.domains) wanted.insert(normalize_name(domain));
    for (const auto& domain : input.code.implementors.domains()) {
        if (!wanted.contains(normalize_name(domain.name))) continue;
        for (const GraphNode* node : index.domain(domain.name).functions)
            if (seen.insert(node->id).second) entry.functions.push_back(node);
    }
    sort_functions(entry.functions);

    std::vector<std::string> linked;
    for (const std::string& domain : targeted.domains)
        if (!index.domain(domain).functions.empty()) linked.push_back(domain);
    Json::Array functions;
    for (const GraphNode* node : entry.functions) functions.push_back(function_json(*node));
    entry.json = Json::object({{"key", "pf:" + spec.id},
                               {"source", entry.source},
                               {"code", spec.code},
                               {"title", spec.title},
                               {"clauseFile", Json()}});
    add_presence(entry.json, spec);
    entry.json.set("targetDomains", texts_json(unique_names(targeted.domains)));
    entry.json.set("linkedDomains", texts_json(unique_names(linked)));
    entry.json.set("linkedFunctions", std::move(functions));
    entry.json.set("implemented", !entry.functions.empty());
    return entry;
}

// コードから読み取った、仕様の節 1 つ
SpecEntry clause_entry(const std::string& key, const LinkList& links, const CodeIndex& index) {
    const SpecLink& first = *links.front();
    SpecEntry entry{.source = "anatomia-link", .sort_text = first.clause_heading};
    NameSet seen;
    NameSet seen_domains;
    std::vector<std::string_view> domains;
    const auto add = [&](const GraphNode* node) {
        if (!seen.insert(node->id).second) return;
        entry.functions.push_back(node);
        for (const std::string_view domain : index.domains_of(node->id))
            if (seen_domains.insert(domain).second) domains.push_back(domain);
    };
    for (const SpecLink* link : links) {
        if (const GraphNode* node = index.node(link->from)) add(node);
        for (const GraphNode* node : index.nodes_in(link->from)) add(node);
    }
    sort_functions(entry.functions);
    sort_names(domains);
    Json::Array functions;
    for (const GraphNode* node : entry.functions) {
        Json function = function_json(*node);
        function.set("domain", "");
        functions.push_back(std::move(function));
    }
    entry.json = Json::object({{"key", "an:" + key},
                               {"source", entry.source},
                               {"code", Json()},
                               {"title", first.clause_heading},
                               {"clauseFile", first.clause_file},
                               {"targetDomains", Json::array()},
                               {"linkedDomains", texts_json(domains)},
                               {"linkedFunctions", std::move(functions)},
                               {"implemented", !entry.functions.empty()}});
    return entry;
}

std::vector<SpecEntry> spec_entries(const ViewInput& input, const CodeIndex& index) {
    std::vector<SpecEntry> entries;
    for (const TargetedSpec& spec : input.specs)
        entries.push_back(praeforma_entry(spec, input, index));
    std::vector<std::pair<std::string, LinkList>> clauses; // 届いた順
    std::unordered_map<std::string, std::size_t> place_by_key;
    for (const SpecLink& link : input.code.links) {
        std::string key = clause_key(link);
        const auto [place, is_new] = place_by_key.try_emplace(key, clauses.size());
        if (is_new) clauses.emplace_back(std::move(key), LinkList());
        clauses[place->second].second.push_back(&link);
    }
    for (const auto& [key, links] : clauses) entries.push_back(clause_entry(key, links, index));
    std::ranges::stable_sort(entries, [](const SpecEntry& a, const SpecEntry& b) {
        return comes_first({{a.source, b.source}, {a.sort_text, b.sort_text}});
    });
    return entries;
}

// 一覧に出すドメイン 1 つ。code_name は Anatomia 側の名前
struct DomainName {
    std::string name;
    std::optional<std::string> code_name;
    bool in_specs = false;
};

std::vector<DomainName> domain_names(const ViewInput& input) {
    std::vector<DomainName> names;
    std::unordered_map<std::string, std::size_t> place_by_key;
    const auto add_code = [&](const std::string& name) {
        const auto [place, is_new] = place_by_key.try_emplace(normalize_name(name), names.size());
        if (is_new) names.push_back({.name = name, .code_name = name});
        names[place->second].name = name; // 見出しは後の名前、中身を引くのは先の名前
    };
    // 同じ名前がもう一度来ても、見出しは変えない (Node 版は名前の集合を回す)
    std::unordered_set<std::string> seen;
    for (const std::string& name : input.detected_domains)
        if (seen.insert(name).second) add_code(name);
    for (const auto& domain : input.code.implementors.domains())
        if (seen.insert(domain.name).second) add_code(domain.name);
    for (const clients::SpecDomain& domain : input.spec_domains) {
        const auto [place, is_new] =
            place_by_key.try_emplace(normalize_name(domain.name), names.size());
        if (is_new) names.push_back({.name = domain.name, .code_name = std::nullopt});
        names[place->second].in_specs = true;
    }
    std::ranges::stable_sort(names, [](const DomainName& a, const DomainName& b) {
        return compare_names(a.name, b.name) < 0;
    });
    return names;
}

std::string_view status_of(const DomainName& domain, bool has_functions, bool has_praeforma) {
    if (domain.in_specs) return has_functions ? "covered" : "spec-only";
    return has_praeforma ? "code-only" : "anatomia-only";
}

std::string_view source_of(const DomainName& domain) {
    if (!domain.in_specs) return "anatomia";
    return domain.code_name ? "both" : "praeforma";
}

Json domain_json(const DomainName& domain, const ViewInput& input, const CodeIndex& index) {
    const DomainCode& code = index.domain(domain.code_name ? *domain.code_name : domain.name);
    Json::Array functions;
    for (const GraphNode* node : code.functions) functions.push_back(function_json(*node));
    Json::Array links;
    for (const SpecLink* link : code.links)
        links.push_back(Json::object({{"clauseHeading", link->clause_heading},
                                      {"clauseFile", link->clause_file},
                                      {"confidence", link->confidence},
                                      {"ratified", link->is_ratified}}));
    Json::Array specs;
    const std::string key = normalize_name(domain.name);
    for (const TargetedSpec& targeted : input.specs) {
        for (const std::string& target : targeted.domains) {
            if (normalize_name(target) != key) continue;
            Json spec = Json::object({{"key", "pf:" + targeted.spec.id},
                                      {"code", targeted.spec.code},
                                      {"title", targeted.spec.title}});
            add_presence(spec, targeted.spec);
            specs.push_back(std::move(spec));
        }
    }
    const std::size_t count = functions.size();
    return Json::object(
        {{"domain", domain.name},
         {"source", source_of(domain)},
         {"implementorCount", count},
         {"functions", std::move(functions)},
         {"specLinks", std::move(links)},
         {"praeformaSpecs", std::move(specs)},
         {"status", status_of(domain, count > 0, input.praeforma_project.has_value())}});
}

Json summary_json(const Json::Array& domains, const std::vector<SpecEntry>& specs) {
    const auto with_status = [&](std::string_view status) {
        return std::ranges::count_if(
            domains, [&](const Json& domain) { return domain.at("status").as_string() == status; });
    };
    NameSet functions;
    std::size_t clauses = 0;
    for (const SpecEntry& spec : specs) {
        if (spec.source == "anatomia-link") ++clauses;
        for (const GraphNode* node : spec.functions) functions.insert(node->id);
    }
    return Json::object({{"domains", domains.size()},
                         {"specs", specs.size()},
                         {"praeformaSpecs", specs.size() - clauses},
                         {"anatomiaSpecClauses", clauses},
                         {"coveredDomains", with_status("covered")},
                         {"specOnlyDomains", with_status("spec-only")},
                         {"codeOnlyDomains", with_status("code-only")},
                         {"linkedFunctions", functions.size()}});
}

// Praeforma のドメインと仕様を input に入れる
Expected<bool> add_praeforma(const clients::PraeformaClient& praeforma, const std::string& project,
                             ViewInput& input) {
    constexpr std::size_t kMaxThreads = 8;
    auto domains = praeforma.domains(project);
    if (!domains) return support::Unexpected(domains.error());
    const auto specs = praeforma.specs(project);
    if (!specs) return support::Unexpected(specs.error());
    const auto targets = support::run_each(specs->size(), kMaxThreads, [&](std::size_t place) {
        return praeforma.spec_targets(project, (*specs)[place].id);
    });
    for (std::size_t i = 0; i < specs->size(); ++i) {
        if (!targets[i]) return support::Unexpected(targets[i].error());
        input.specs.push_back(
            {.spec = (*specs)[i], .domains = trace::target_domain_names(*targets[i], *domains)});
    }
    input.spec_domains = *std::move(domains);
    return true;
}

} // namespace

Json build_view(const ViewInput& input) {
    const CodeIndex index(input.code);
    Json::Array domains;
    for (const DomainName& domain : domain_names(input))
        domains.push_back(domain_json(domain, input, index));
    std::vector<SpecEntry> entries = spec_entries(input, index);
    Json summary = summary_json(domains, entries);
    Json::Array specs;
    for (SpecEntry& entry : entries) specs.push_back(std::move(entry.json));
    const bool is_integrated = input.praeforma_project && !input.specs.empty();
    return Json::object(
        {{"project", input.label},
         {"pfProject", input.praeforma_project ? Json(*input.praeforma_project) : Json()},
         {"anatomiaProject", input.anatomia_project},
         {"generatedAt", input.now},
         {"mode", is_integrated ? "integrated" : "anatomia-only"},
         {"warnings", Json::Array(input.warnings.begin(), input.warnings.end())},
         {"domains", std::move(domains)},
         {"specs", std::move(specs)},
         {"summary", std::move(summary)}});
}

Expected<Json> run_view(const clients::AnatomiaClient& anatomia,
                        const std::optional<clients::PraeformaClient>& praeforma,
                        const ViewRequest& request, std::string now) {
    ViewInput input{.label = request.label,
                    .anatomia_project = request.anatomia_project,
                    .praeforma_project = request.praeforma_project,
                    .now = std::move(now)};
    auto [detected, code] = support::run_together(
        [&] { return anatomia.domain_names(request.anatomia_project); },
        [&] { return trace::load_code_facts(anatomia, request.anatomia_project); });
    if (!detected) return support::Unexpected(detected.error());
    if (!code) return support::Unexpected(code.error());
    input.detected_domains = *std::move(detected);
    input.code = *std::move(code);
    if (request.praeforma_project && !praeforma) {
        input.warnings.emplace_back("praeforma_unconfigured");
    } else if (request.praeforma_project) {
        const Expected<bool> added = add_praeforma(*praeforma, *request.praeforma_project, input);
        if (!added) return support::Unexpected(added.error());
    }
    return build_view(input);
}

} // namespace thaleia::unified
