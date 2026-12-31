// Domain: evaluation
#include "evaluators/pipeline.h"

#include "aggregate/verdict.h"
#include "evaluators/ai_feasibility.h"
#include "evaluators/cost.h"
#include "evaluators/discussion/engine.h"
#include "evaluators/domain.h"
#include "evaluators/project_facts.h"
#include "evaluators/targets.h"
#include "evaluators/ux.h"
#include "rules/banality.h"
#include "rules/defer.h"
#include "support/number.h"
#include "support/run_together.h"

#include <optional>
#include <utility>
#include <vector>

namespace thaleia::evaluators {
namespace {

using initiative::Evaluation;

std::optional<initiative::BanalityResult> banality_of(const Context& context) {
    if (context.initiative.kind != initiative::Kind::NewContent) return std::nullopt;
    return rules::evaluate_banality(context);
}

initiative::MissingList rule_missing(const Evaluation& evaluation) {
    if (evaluation.banality) return evaluation.banality->missing;
    if (evaluation.degrade) return evaluation.degrade->missing;
    return {};
}

// 見送りの理由の後ろに、減点の理由を人が読む形で足す
void add_reasons(Evaluation& evaluation) {
    constexpr double kLowScore = 50;
    std::vector<std::string>& reasons = evaluation.reasons;
    if (evaluation.banality && evaluation.banality->penalty > 0) {
        reasons.push_back("凡庸性ペナルティ −" +
                          support::number_text(evaluation.banality->penalty) +
                          " 点 (既存パターンとの重なりが大きい)");
    }
    if (evaluation.discussion && evaluation.discussion->top_opponent_penalty > 0) {
        std::string names;
        for (const std::string& name : evaluation.discussion->top_opponents)
            names += (names.empty() ? "" : ", ") + name;
        reasons.push_back("内部スコア上位のペルソナが反対 (−" +
                          support::number_text(evaluation.discussion->top_opponent_penalty) +
                          " 点): " + names);
    }
    for (const initiative::AxisResult& axis : evaluation.axes) {
        if (axis.score < kLowScore)
            reasons.push_back(std::string(axis_name(axis.axis)) + " 軸が " +
                              support::number_text(axis.score) + " 点 (50 点未満)");
    }
}

} // namespace

Evaluation evaluate(const Context& context, std::string initiative_id, std::string now) {
    const initiative::InitiativeInput& initiative = context.initiative;
    auto [ux, facts] = support::run_together(
        [&] { return evaluate_ux(context); },
        [&] { return load_project_facts(context.upstreams.anatomia, initiative.project); });
    const TargetResolution resolution =
        resolve_targets(context.upstreams.ask, initiative, facts.domains);
    auto [feasibility, domain, discussion, banality] =
        support::run_together([&] { return evaluate_ai_feasibility(context, facts, resolution); },
                              [&] { return evaluate_domain(context, facts, resolution); },
                              [&] { return evaluate_discussion(context, ux.intended_affect); },
                              [&] { return banality_of(context); });

    Evaluation made{.initiative_id = std::move(initiative_id),
                    .title = initiative.title,
                    .kind = initiative.kind,
                    .project = initiative.project,
                    .evaluated_at = std::move(now),
                    .axes = {},
                    .discussion = std::move(discussion.detail),
                    .banality = std::move(banality),
                    .degrade = std::move(domain.degrade),
                    .reasons = {},
                    .conditions = {},
                    .weights = context.config.weights};
    made.axes.push_back(std::move(ux.axis));
    made.axes.push_back(evaluate_cost(facts, resolution));
    made.axes.push_back(std::move(feasibility));
    made.axes.push_back(std::move(domain.axis));
    made.axes.push_back(std::move(discussion.axis));

    made.total =
        aggregate::total_score(made.axes, made.weights, made.banality ? made.banality->penalty : 0);
    made.reasons = rules::defer_reasons(made.degrade, context.config.defer_threshold);
    made.verdict = aggregate::decide_verdict(made.total, !made.reasons.empty(),
                                             discussion.is_fully_mapped && made.discussion
                                                 ? std::optional(made.discussion->quadrant_counts)
                                                 : std::nullopt);
    add_reasons(made);
    const initiative::MissingList missing = rule_missing(made);
    made.confidence = aggregate::confidence(made.axes, !missing.empty());
    if (made.verdict == initiative::Verdict::Conditional)
        made.conditions = aggregate::conditions(made.axes, made.reasons, missing);
    return made;
}

} // namespace thaleia::evaluators
