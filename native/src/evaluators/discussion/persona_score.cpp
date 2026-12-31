// Domain: discussion-matrix
#include "evaluators/discussion/persona_score.h"

#include "evaluators/axis.h"
#include "evaluators/discussion/quadrant.h"
#include "support/number.h"

#include <portus/web/text/lower_case.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string_view>
#include <utility>

namespace thaleia::evaluators {
namespace {

using initiative::PersonaEvaluation;

constexpr double kFull = 100;

bool contains_any(std::string_view text, std::span<const std::string_view> words) {
    return std::ranges::any_of(words, [&](std::string_view word) { return text.contains(word); });
}

// 議論の中の最大値。1 つでも数でなければ、全員を 0 にする (Node 版の Math.max と同じ)
double largest(std::span<const PersonaInput> inputs, double PersonaInput::* score) {
    double most = 0;
    for (const PersonaInput& input : inputs) {
        if (std::isnan(input.*score)) return std::numeric_limits<double>::quiet_NaN();
        most = std::max(most, input.*score);
    }
    return most;
}

double share_of(double value, double most) {
    return std::isfinite(value) && value > 0 && most > 0 ? clamp_unit(value / most) : 0;
}

PersonaEvaluation evaluate(PersonaInput input, double most_opinion, double most_consensus) {
    constexpr double kOpinionWeight = 0.4;
    constexpr double kConsensusWeight = 0.4;
    constexpr double kTraitWeight = 0.2;
    const double opinion = share_of(input.opinion_score, most_opinion);
    const double consensus = share_of(input.consensus_score, most_consensus);
    const double trait_fit = clamp_unit(input.trait_fit);
    const double internal = kFull * ((kOpinionWeight * opinion) + (kConsensusWeight * consensus) +
                                     (kTraitWeight * trait_fit));
    const double threshold = input.threshold_override.value_or(threshold_from_traits(input.traits));
    return {.persona_id = std::move(input.persona_id),
            .display_name = std::move(input.display_name),
            .traits = std::move(input.traits),
            .feasibility = clamp_axis(input.feasibility),
            .experience_value = clamp_axis(input.experience_value),
            .quadrant = quadrant_of(input.feasibility, input.experience_value),
            .opinion = opinion,
            .consensus = consensus,
            .trait_fit = trait_fit,
            .internal = support::round_to_tenth(internal),
            .threshold = support::round_to_tenth(threshold),
            .is_pass = internal >= threshold,
            .utterances = std::move(input.utterances)};
}

// 内部スコアの上位 1/3 のうち、象限 IV にいる人
std::vector<std::string> top_opponents(std::span<const PersonaEvaluation> personas) {
    constexpr double kTopShare = 1.0 / 3.0;
    std::vector<const PersonaEvaluation*> sorted;
    for (const PersonaEvaluation& persona : personas) sorted.push_back(&persona);
    std::ranges::stable_sort(sorted, [](const PersonaEvaluation* a, const PersonaEvaluation* b) {
        return a->internal > b->internal;
    });
    const auto top =
        static_cast<std::size_t>(std::ceil(static_cast<double>(sorted.size()) * kTopShare));
    std::vector<std::string> names;
    for (const PersonaEvaluation* persona : std::span(sorted).first(top))
        if (persona->quadrant == initiative::Quadrant::IV) names.push_back(persona->display_name);
    return names;
}

} // namespace

double threshold_from_traits(std::span<const std::string> traits) {
    constexpr double kBase = 55;
    constexpr double kStep = 5;
    constexpr double kLowest = 35;
    constexpr double kHighest = 80;
    constexpr std::array<std::string_view, 7> kCautious{
        "慎重", "保守", "リスク", "批判", "careful", "conservative", "critical"};
    constexpr std::array<std::string_view, 7> kAdventurous{
        "新規", "挑戦", "実験", "好奇", "novelty", "experimental", "curious"};
    double threshold = kBase;
    for (const std::string& trait : traits) {
        const std::string lower = portus::web::js::to_lower_case(trait);
        if (contains_any(lower, kCautious)) threshold += kStep;
        if (contains_any(lower, kAdventurous)) threshold -= kStep;
    }
    return std::clamp(threshold, kLowest, kHighest);
}

DiscussionScore score_personas(std::vector<PersonaInput> inputs) {
    constexpr double kMajorityBonus = 5;
    constexpr double kOpponentPenalty = 8;
    const double most_opinion = largest(inputs, &PersonaInput::opinion_score);
    const double most_consensus = largest(inputs, &PersonaInput::consensus_score);
    DiscussionScore made;
    double total = 0;
    double passed = 0;
    for (PersonaInput& input : inputs) {
        made.personas.push_back(evaluate(std::move(input), most_opinion, most_consensus));
        const PersonaEvaluation& persona = made.personas.back();
        total += persona.internal;
        if (persona.is_pass) passed += persona.internal;
    }
    made.quadrant_counts = count_quadrants(made.personas);
    // 全員が 0 なら誰の支持も測れていない。象限だけを見た加点と減点はしない
    if (total <= 0) return made;
    if (has_majority(made.quadrant_counts)) made.majority_bonus = kMajorityBonus;
    made.top_opponents = top_opponents(made.personas);
    made.top_opponent_penalty = static_cast<double>(made.top_opponents.size()) * kOpponentPenalty;
    const double base = passed / total * kFull;
    made.score = support::round_to_tenth(
        std::clamp(base + made.majority_bonus - made.top_opponent_penalty, 0.0, kFull));
    return made;
}

} // namespace thaleia::evaluators
