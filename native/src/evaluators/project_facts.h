// Domain: evaluation
#pragma once
// Anatomia から評価 1 回に 1 度だけ取る事実。コスト、ドメイン、AI 実装可否の軸が一緒に使う
#include "clients/anatomia.h"
#include "initiative/types.h"

#include <cstddef>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace thaleia::evaluators {

// 取れなかったものは空か nullopt で、理由が missing にある
struct ProjectFacts {
    std::vector<std::string> domains;
    clients::Implementors implementors;
    std::optional<clients::Graph> graph;
    std::vector<clients::GraphEdge> entrypoint_edges;
    std::vector<clients::Hotspot> hotspots;
    std::vector<clients::BusinessDomain> business_domains;
    clients::ProgramDomainView program_view;
    std::optional<std::vector<clients::SpecLink>> spec_links;
    initiative::MissingList missing;
};

[[nodiscard]] ProjectFacts load_project_facts(
    const std::optional<clients::AnatomiaClient>& anatomia, const std::string& project);

struct DomainSize {
    std::size_t files = 0;
    std::size_t functions = 0;
};
[[nodiscard]] DomainSize domain_size(const ProjectFacts& facts, const std::string& domain);

// ドメインの外から中の実装へ入るつながりの数。入口からの到達が取れていればそれを、無ければグラフを数える
[[nodiscard]] std::size_t domain_fan_in(const ProjectFacts& facts, const std::string& domain);
// プロジェクト全体の、入ってくる数の上位 10% に当たる値
[[nodiscard]] std::size_t fan_in_reference(const ProjectFacts& facts);

// その軸が使うビューの欠損だけを取り出す
[[nodiscard]] initiative::MissingList missing_for(const ProjectFacts& facts,
                                                  std::initializer_list<std::string_view> codes);

} // namespace thaleia::evaluators
