// Domain: evaluation
#include "aggregate/verdict.h"

#include "evaluators/discussion/quadrant.h"
#include "support/number.h"

#include <algorithm>

namespace thaleia::aggregate {

using initiative::AxisResult;
using initiative::Missing;
using initiative::Verdict;

double total_score(std::span<const AxisResult> axes, const runtime::AxisWeights& weights,
                   double banality_penalty) {
    constexpr double kFull = 100;
    double total = 0;
    for (const AxisResult& axis : axes) total += axis.score * weight_of(weights, axis.axis);
    return support::round_to_tenth(std::clamp(total - banality_penalty, 0.0, kFull));
}

double confidence(std::span<const AxisResult> axes, bool has_rule_missing) {
    constexpr double kRuleMissing = 0.5;
    if (axes.empty()) return 0;
    double product = 1;
    for (const AxisResult& axis : axes) product *= std::clamp(axis.confidence, 0.0, 1.0);
    if (has_rule_missing) product *= kRuleMissing;
    return support::round_to_thousandth(product);
}

Verdict decide_verdict(double total, bool is_deferred,
                       const std::optional<initiative::QuadrantCounts>& quadrants) {
    constexpr double kGo = 70;
    constexpr double kConditional = 50;
    if (is_deferred) return Verdict::Defer;
    if (total >= kGo && quadrants && evaluators::has_majority(*quadrants)) return Verdict::Go;
    return total >= kConditional ? Verdict::Conditional : Verdict::NoGo;
}

std::vector<std::string> conditions(std::span<const AxisResult> axes,
                                    std::span<const std::string> reasons,
                                    std::span<const Missing> rule_missing) {
    std::vector<std::string> list;
    for (const AxisResult& axis : axes)
        for (const Missing& missing : axis.missing)
            list.push_back(std::string(axis_name(axis.axis)) +
                           " 軸の欠損を埋める: " + missing.reason);
    for (const Missing& missing : rule_missing)
        list.push_back("種別ルールの欠損を埋める: " + missing.reason);
    list.insert(list.end(), reasons.begin(), reasons.end());
    return list;
}

} // namespace thaleia::aggregate
