// Domain: discussion-matrix
#pragma once
// ペルソナの内部スコアと、1 人ずつの合否。合議で丸めない
//   内部スコア = 100 × (0.4 × 意見 + 0.4 × 合意 + 0.2 × 相性)、合格 = 内部スコア >= その人の線
#include "initiative/types.h"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace thaleia::evaluators {

struct PersonaInput {
    std::string persona_id;
    std::string display_name;
    std::vector<std::string> traits;
    double opinion_score = 0; // Discutere の合計。この議論の中の最大値で割って使う
    double consensus_score = 0;
    double trait_fit = 0;                     // 施策の種別との相性 0〜1
    double feasibility = 0;                   // -1〜+1
    double experience_value = 0;              // -1〜+1
    std::optional<double> threshold_override; // data/personas/<id>.json の線 0〜100
    std::vector<initiative::Utterance> utterances;
};

struct DiscussionScore {
    std::vector<initiative::PersonaEvaluation> personas;
    initiative::QuadrantCounts quadrant_counts;
    double majority_bonus = 0;       // 象限 I が過半のときの加点
    double top_opponent_penalty = 0; // 内部スコアの上位が象限 IV にいるときの減点
    std::vector<std::string> top_opponents;
    double score = 0; // 加点と減点のあと、0〜100
};
[[nodiscard]] DiscussionScore score_personas(std::vector<PersonaInput> inputs);

// 線の初期値。慎重な traits は上げ、新しさを重んじる traits は下げる
[[nodiscard]] double threshold_from_traits(std::span<const std::string> traits);

} // namespace thaleia::evaluators
