// Domain: evaluation
#include "evaluators/degrade_risk.h"

#include "evaluators/axis.h"
#include "support/number.h"

#include <algorithm>
#include <array>
#include <string_view>
#include <utility>

namespace thaleia::evaluators {
namespace {

constexpr double kFloor = 0.2;
constexpr double kHalf = 0.5;

// これを求められていれば、全部の検査が要る変更とみなす
bool demands_full_safety(const std::vector<std::string>& checks) {
    constexpr std::array<std::string_view, 3> kFullStages{
        "spec_requirements", "anatomia_domain_review", "reviewer_autofix"};
    return std::ranges::any_of(checks, [&](const std::string& check) {
        return std::ranges::find(kFullStages, check) != kFullStages.end();
    });
}

std::string joined(const std::vector<std::string>& texts) {
    std::string line;
    for (const std::string& text : texts) line += (&text == texts.data() ? "" : ", ") + text;
    return line;
}

double at_least_floor(double value, double full) {
    return value <= 0 || full <= 0 ? kFloor : std::max(kFloor, clamp_unit(value / full));
}

} // namespace

double normalize_fan_in(double max_fan_in, double reference) {
    return at_least_floor(max_fan_in, reference);
}

double normalize_hotspot(double hits, double total) { return at_least_floor(hits, total); }

initiative::DegradeRisk assess_degrade_risk(DegradeInput input) {
    constexpr double kPercent = 100;
    const double coverage =
        input.regression_coverage ? clamp_unit(*input.regression_coverage) : kHalf;
    initiative::DegradeRisk made{
        .fan_in = normalize_fan_in(input.max_fan_in, input.fan_in_reference),
        .hotspot = normalize_hotspot(input.hotspot_hits, input.hotspot_total),
        .regression_coverage = coverage,
        .layer_mismatch = std::max(kFloor, clamp_unit(input.layer_mismatch_ratio)),
        .required_checks = std::move(input.required_checks),
        .repay_first = {},
        .missing = std::move(input.missing)};
    made.risk = clamp_unit(made.fan_in * made.hotspot * (1 - coverage) * made.layer_mismatch);

    if (demands_full_safety(made.required_checks) && input.registered_tests == 0) {
        made.risk = 1;
        made.repay_first.push_back(
            {.kind = "test",
             .label = "回帰テストが 1 件も登録されていない",
             .detail = "Augur が要求した検査: " + joined(made.required_checks)});
    } else if (coverage < kHalf) {
        made.repay_first.push_back(
            {.kind = "test",
             .label =
                 "回帰テストの充足率が低い (" + support::rounded_text(coverage * kPercent) + "%)",
             .detail = "登録済み " + support::number_text(input.registered_tests) + " 件"});
    }
    for (DomainProposal& open : input.open_proposals) {
        made.repay_first.push_back({.kind = "refactoring",
                                    .label = open.domain + ": " + open.proposal.rule,
                                    .detail = std::move(open.proposal.action)});
    }
    return made;
}

} // namespace thaleia::evaluators
