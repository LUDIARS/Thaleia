// Domain: evaluation
#pragma once
// 5 つの軸を総合点、確からしさ、判定にまとめる
//   総合点 = Σ (重み × 点) − 凡庸さの減点
//   見送りの決まりに当たる → defer / 70 点以上で象限 I が過半 → go / 50 点以上 → conditional /
//   ほかは no-go
#include "initiative/types.h"
#include "runtime/config.h"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace thaleia::aggregate {

// これ未満の評価は、画面で「判定は保留」と出す
inline constexpr double kConfidenceHoldThreshold = 0.5;

[[nodiscard]] double total_score(std::span<const initiative::AxisResult> axes,
                                 const runtime::AxisWeights& weights, double banality_penalty);

// 軸の確からしさの積。種別の決まり (凡庸さ、危険度) に欠損があれば、さらに半分にする
[[nodiscard]] double confidence(std::span<const initiative::AxisResult> axes,
                                bool has_rule_missing);

// quadrants は、全員の方向が分かった議論の内訳。無ければ go にはしない
[[nodiscard]] initiative::Verdict decide_verdict(
    double total, bool is_deferred, const std::optional<initiative::QuadrantCounts>& quadrants);

// conditional に付ける条件。取れなかった上流と、減点の理由
[[nodiscard]] std::vector<std::string> conditions(
    std::span<const initiative::AxisResult> axes, std::span<const std::string> reasons,
    std::span<const initiative::Missing> rule_missing);

} // namespace thaleia::aggregate
