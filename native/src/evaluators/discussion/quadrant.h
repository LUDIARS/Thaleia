// Domain: discussion-matrix
#pragma once
// 四象限。横が実現性、縦が体験価値で、どちらも -1〜+1。境目の 0 は「高い」に入れる
#include "initiative/types.h"

#include <span>

namespace thaleia::evaluators {

[[nodiscard]] double clamp_axis(double value); // 小数 3 桁。数でなければ 0
[[nodiscard]] initiative::Quadrant quadrant_of(double feasibility, double experience_value);
[[nodiscard]] initiative::QuadrantCounts count_quadrants(
    std::span<const initiative::PersonaEvaluation> personas);
// 象限 I が半分を超えるか
[[nodiscard]] bool has_majority(const initiative::QuadrantCounts& counts);

} // namespace thaleia::evaluators
