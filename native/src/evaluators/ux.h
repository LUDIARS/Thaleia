// Domain: evaluation
#pragma once
// UX の軸。観点ごとの採点と「意図された体験」の抽出は LLM、重みと減点はここで決まった通りに行う
#include "evaluators/context.h"
#include "initiative/types.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace thaleia::evaluators {

// どれも 0〜100
struct UxRubric {
    double flow_consistency = 0; // 導線の一貫性
    double learning_cost = 0;    // 学習コスト (低いほど高得点)
    double existing_fit = 0;     // 既存 UX との整合
    double intent_clarity = 0;   // 体験の意図が言葉になっているか
};
[[nodiscard]] double weighted_rubric(const UxRubric& scores);

// 体験の制約と企画の食い違い
struct ExperienceConflict {
    std::string constraint;
    std::string detail;
};

struct UxInput {
    std::optional<UxRubric> scores; // 取れなければ中立の点
    std::optional<std::string> intended_affect;
    std::size_t known_surfaces = 0; // 参照した既存の画面とシーンの数
    std::vector<ExperienceConflict> conflicts;
    initiative::MissingList missing;
};
[[nodiscard]] initiative::AxisResult score_ux(UxInput input);

struct UxOutcome {
    initiative::AxisResult axis;
    std::optional<std::string> intended_affect; // 議論を起票するときの説明に使う
};
[[nodiscard]] UxOutcome evaluate_ux(const Context& context);

} // namespace thaleia::evaluators
