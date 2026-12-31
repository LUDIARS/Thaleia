// Domain: risk-rules
#include "rules/defer.h"

#include "support/number.h"

namespace thaleia::rules {
namespace {

std::string two_digits(double value) { return support::fixed_text(value, 2); }

} // namespace

std::vector<std::string> defer_reasons(const std::optional<initiative::DegradeRisk>& degrade,
                                       double threshold) {
    std::vector<std::string> reasons;
    if (!degrade || degrade->risk < threshold) return reasons;
    reasons.push_back("デグレード危険度 " + two_digits(degrade->risk) + " が見送り閾値 " +
                      two_digits(threshold) + " を超えた");
    reasons.push_back("内訳: fan-in " + two_digits(degrade->fan_in) + " × hotspot " +
                      two_digits(degrade->hotspot) + " × (1 − 回帰テスト充足 " +
                      two_digits(degrade->regression_coverage) + ") × 二層不整合 " +
                      two_digits(degrade->layer_mismatch));
    for (const initiative::RepayItem& item : degrade->repay_first)
        reasons.push_back("先に返済: " + item.label +
                          (item.detail.empty() ? "" : " (" + item.detail + ")"));
    return reasons;
}

} // namespace thaleia::rules
