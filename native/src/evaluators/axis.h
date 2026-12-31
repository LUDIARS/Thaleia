// Domain: evaluation
#pragma once
// 軸の結果を組み立てる共通の計算。上流が取れない軸は 0 点にせず、欠損を足して確からしさを下げる
#include "initiative/types.h"
#include "support/concepts.h"

#include <cstddef>
#include <string>
#include <string_view>

namespace thaleia::evaluators {

[[nodiscard]] double clamp_score(double value); // 0〜100、小数 1 桁。数でなければ 0
[[nodiscard]] double clamp_unit(double value);  // 0〜1、小数 3 桁。数でなければ 0

// 使う入力のうち、取れた割合。何も取れなくても 0.05 は残す
[[nodiscard]] double confidence_from_coverage(std::size_t signals, std::size_t missing);

// 入力が取れないときの、加点でも減点でもない点
inline constexpr double kNeutralScore = 50;

struct AxisDraft {
    initiative::Axis axis;
    double score;
    std::size_t signals; // その軸が使う入力の数
    initiative::EvidenceList evidence;
    initiative::MissingList missing;
};
[[nodiscard]] initiative::AxisResult make_axis_result(AxisDraft draft);

// 評価の結果はファイルに残り、HTTP でも返る。失敗は種類の名前だけを書く
[[nodiscard]] initiative::Missing missing_from(std::string_view code,
                                               const support::Failure& failure);
[[nodiscard]] initiative::Missing unconfigured(std::string_view service, std::string_view variable);

void append(initiative::MissingList& to, const initiative::MissingList& more);

} // namespace thaleia::evaluators
