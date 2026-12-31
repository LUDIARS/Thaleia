// Domain: evaluation
#pragma once
// 実装コストの軸。日数や金額は出さず、変更する面積 (関数、ファイル、入ってくるつながり)
// だけを点にする
#include "evaluators/project_facts.h"
#include "evaluators/targets.h"
#include "initiative/types.h"

#include <cstddef>
#include <span>
#include <string>
#include <vector>

namespace thaleia::evaluators {

struct DomainSurface {
    std::string domain;
    std::size_t files = 0;
    std::size_t functions = 0;
    std::size_t fan_in = 0;
    bool is_new = false; // 検出ドメインに無く、新しく作る
};
[[nodiscard]] double surface_size(const DomainSurface& surface);

// 新しいドメインは、既存の中央値の 1.5 倍で見積もる
struct SurfaceTotal {
    double existing = 0;
    double from_new = 0;
    std::size_t new_domains = 0;
    [[nodiscard]] double total() const { return existing + from_new; }
};
[[nodiscard]] SurfaceTotal summarize_surface(std::span<const DomainSurface> surfaces,
                                             double median);
// 面積は裾が長いので対数で写す。0 なら 100 点、3000 以上なら 0 点
[[nodiscard]] double surface_to_score(double total);

[[nodiscard]] initiative::AxisResult score_cost(std::span<const DomainSurface> surfaces,
                                                double median, initiative::MissingList missing);

[[nodiscard]] double median_surface(const ProjectFacts& facts);
[[nodiscard]] initiative::AxisResult evaluate_cost(const ProjectFacts& facts,
                                                   const TargetResolution& resolution);

} // namespace thaleia::evaluators
