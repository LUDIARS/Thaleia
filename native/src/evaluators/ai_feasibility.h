// Domain: evaluation
#pragma once
// AI 実装可否の軸。AI に任せて一度で通るかを、仕様の具体性、足場、過去の判断の 3 つで測る
#include "evaluators/context.h"
#include "evaluators/project_facts.h"
#include "evaluators/targets.h"
#include "initiative/types.h"

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace thaleia::evaluators {

// LLM の判定。どれも 0〜1
struct Specificity {
    double acceptance = 0;  // 受け入れ条件
    double screen_flow = 0; // 画面遷移
    double data_fields = 0; // データ項目
};

// 近い過去の判断 (Genius の判断カード)
struct PriorJudgment {
    std::string situation;
    std::string judgment;
    bool is_negative = false; // 見送りや却下。当たれば減点する
    portus::Json url;
};

struct FeasibilityInput {
    std::optional<Specificity> specificity;
    std::optional<double> spec_link_density; // 触る関数のうち、仕様の節と結び付いた割合
    std::optional<double> test_quota_fill;
    std::vector<PriorJudgment> priors;
    std::vector<std::string> split_plan; // 任せるときの分け方
    initiative::MissingList missing;
};
[[nodiscard]] initiative::AxisResult score_ai_feasibility(FeasibilityInput input);

// 片方しか取れなければ、取れた方だけで出す
[[nodiscard]] double scaffolding_signal(std::optional<double> spec_link_density,
                                        std::optional<double> test_quota_fill);
// 見送りでない判断の割合。1 枚も無ければ中立の 0.5
[[nodiscard]] double priors_signal(std::span<const PriorJudgment> priors);
[[nodiscard]] bool is_negative_judgment(std::string_view text);

// つながりは関数ごとのことも、ファイルごとのこともあるので、両方で数える
[[nodiscard]] std::optional<double> spec_link_density(const ProjectFacts& facts,
                                                      std::span<const DomainTarget> targets);

[[nodiscard]] initiative::AxisResult evaluate_ai_feasibility(const Context& context,
                                                             const ProjectFacts& facts,
                                                             const TargetResolution& resolution);

} // namespace thaleia::evaluators
