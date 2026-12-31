// Domain: evaluation
#pragma once
// ドメインの軸。触るドメインが業務とプログラムの二層でそろっているか、整理の宿題がたまっていないかを見る。
// 改善の施策では、同じ材料からデグレードの危険度も出す
#include "evaluators/context.h"
#include "evaluators/degrade_risk.h"
#include "evaluators/project_facts.h"
#include "evaluators/targets.h"
#include "initiative/types.h"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace thaleia::evaluators {

struct LayerStatus {
    std::string domain;
    bool in_business = false; // 業務ドメインとして宣言されている
    bool in_program = false;  // プログラムドメインとして検出されている
    bool is_linked = false;   // 二層がこの組で直接結び付いている
    double misfit_count = 0;
    std::vector<OpenProposal> open_proposals; // 終わっていない整理の提案
    [[nodiscard]] bool is_mismatched() const { return !in_business || !in_program || !is_linked; }
};

struct ConsistencySummary {
    std::size_t total = 0;
    std::size_t mismatched = 0;
    std::size_t open_proposals = 0;
    double mismatch_ratio = 0; // 0〜1
};
[[nodiscard]] ConsistencySummary summarize_consistency(std::span<const LayerStatus> statuses);

[[nodiscard]] initiative::AxisResult score_domain(std::span<const LayerStatus> statuses,
                                                  initiative::MissingList missing);

[[nodiscard]] std::vector<LayerStatus> layer_statuses(const ProjectFacts& facts,
                                                      std::span<const DomainTarget> targets);

struct DomainOutcome {
    initiative::AxisResult axis;
    std::optional<initiative::DegradeRisk> degrade; // 改善の施策だけ
};
[[nodiscard]] DomainOutcome evaluate_domain(const Context& context, const ProjectFacts& facts,
                                            const TargetResolution& resolution);

} // namespace thaleia::evaluators
