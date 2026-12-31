// Domain: evaluation
#include "evaluators/axis.h"

#include "support/number.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace thaleia::evaluators {

double clamp_score(double value) {
    constexpr double kFull = 100;
    return std::isfinite(value) ? std::clamp(support::round_to_tenth(value), 0.0, kFull) : 0;
}

double clamp_unit(double value) {
    return std::isfinite(value) ? std::clamp(support::round_to_thousandth(value), 0.0, 1.0) : 0;
}

double confidence_from_coverage(std::size_t signals, std::size_t missing) {
    constexpr double kLeast = 0.05;
    if (missing >= signals) return kLeast;
    const double covered = static_cast<double>(signals - missing) / static_cast<double>(signals);
    return clamp_unit(std::max(kLeast, covered));
}

initiative::AxisResult make_axis_result(AxisDraft draft) {
    return {.axis = draft.axis,
            .score = clamp_score(draft.score),
            .confidence = confidence_from_coverage(draft.signals, draft.missing.size()),
            .evidence = std::move(draft.evidence),
            .missing = std::move(draft.missing)};
}

initiative::Missing missing_from(std::string_view code, const support::Failure& failure) {
    return {.code = std::string(code),
            .reason = std::string(code) + " の取得に失敗した (" + failure.name + ")"};
}

initiative::Missing unconfigured(std::string_view service, std::string_view variable) {
    const std::string name(service);
    return {.code = name + "_unconfigured",
            .reason = name + " が未設定のため参照できない (" + std::string(variable) +
                      " を設定してください)"};
}

void append(initiative::MissingList& to, const initiative::MissingList& more) {
    to.insert(to.end(), more.begin(), more.end());
}

} // namespace thaleia::evaluators
