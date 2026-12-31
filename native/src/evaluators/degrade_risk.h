// Domain: evaluation
#pragma once
// 改善の施策がデグレードを起こす危険度
//   入ってくるつながり × ホットスポット × (1 − 回帰テストの充足) × 二層の食い違い
// 掛け算なので 1 つでも安全なら下がる。ただし、全部の検査を求められているのに回帰テストが 0 件なら
// 1 にする
#include "initiative/types.h"

#include <optional>
#include <string>
#include <vector>

namespace thaleia::evaluators {

struct OpenProposal {
    std::string rule;
    std::string action;
};
struct DomainProposal {
    std::string domain;
    OpenProposal proposal;
};

struct DegradeInput {
    double max_fan_in = 0;       // 触るドメインの中の最大
    double fan_in_reference = 0; // 全体の上位 10% に当たる値。0 なら基準なし
    double hotspot_hits = 0;
    double hotspot_total = 0;
    std::optional<double> regression_coverage; // 0〜1。不明なら nullopt
    double layer_mismatch_ratio = 0;           // 0〜1
    std::vector<std::string> required_checks;  // Augur が求めた検査
    double registered_tests = 0;
    std::vector<DomainProposal> open_proposals; // 先に返済するもの
    initiative::MissingList missing;
};
[[nodiscard]] initiative::DegradeRisk assess_degrade_risk(DegradeInput input);

// どちらも、分からないときは 0 にせず下限の 0.2 にする (分からないことを安全と読まない)
[[nodiscard]] double normalize_fan_in(double max_fan_in, double reference);
[[nodiscard]] double normalize_hotspot(double hits, double total);

} // namespace thaleia::evaluators
