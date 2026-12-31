// Domain: risk-rules
#include "rules/banality.h"

#include "clients/ludus.h"
#include "evaluators/axis.h"
#include "support/number.h"
#include "text/normalize.h"

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

namespace thaleia::rules {
namespace {

using evaluators::Context;
using initiative::MissingList;
using initiative::PatternMatch;

void add_ludus(const Context& context, std::vector<KnownPattern>& patterns, MissingList& missing) {
    if (!context.upstreams.ludus_dir) {
        missing.push_back(evaluators::unconfigured("ludus", "LUDUS_REPO_DIR"));
        return;
    }
    const auto lexicon = clients::load_lexicon(*context.upstreams.ludus_dir);
    if (!lexicon) {
        missing.push_back(evaluators::missing_from("ludus_lexicon_unavailable", lexicon.error()));
        return;
    }
    for (const clients::LudusPattern& entry : lexicon->patterns) {
        std::string text = entry.id + " " + entry.name + " " + entry.summary;
        for (const auto* words : {&entry.tags, &entry.genres})
            for (const std::string& word : *words) text += " " + word;
        patterns.push_back({.source = "ludus",
                            .name = entry.name + " (" + entry.category + ")",
                            .text = std::move(text)});
    }
    if (lexicon->unreadable > 0) {
        missing.push_back({.code = "ludus_lexicon_entry_unreadable",
                           .reason = "Ludus lexicon の " + std::to_string(lexicon->unreadable) +
                                     " 件を読み取れなかった"});
    }
}

void add_discutere(const Context& context, std::vector<KnownPattern>& patterns,
                   MissingList& missing) {
    if (!context.upstreams.discutere) {
        missing.push_back(evaluators::unconfigured("discutere", "DISCUTERE_BASE_URL"));
        return;
    }
    const auto games = context.upstreams.discutere->game_patterns();
    if (!games) {
        missing.push_back(
            evaluators::missing_from("discutere_patterns_unavailable", games.error()));
        return;
    }
    // ゲームを指定した施策は、そのゲームだけと比べる。見つからなければ全部と比べる
    const auto is_chosen = [&](const clients::GamePatterns& game) {
        return game.game_id == context.initiative.game_id;
    };
    const bool has_choice = context.initiative.game_id && std::ranges::any_of(*games, is_chosen);
    for (const clients::GamePatterns& game : *games) {
        if (has_choice && !is_chosen(game)) continue;
        const auto add = [&](const std::vector<clients::NamedPattern>& named, const char* group) {
            for (const clients::NamedPattern& pattern : named)
                patterns.push_back({.source = "discutere",
                                    .name = pattern.name + " (" + group + "/" + game.title + ")",
                                    .text = pattern.name + " " + pattern.description});
        };
        add(game.mechanics, "mechanics");
        add(game.aesthetics, "aesthetics");
    }
}

} // namespace

initiative::BanalityResult assess_banality(std::string_view text,
                                           std::span<const KnownPattern> patterns, double penalty_k,
                                           MissingList missing) {
    constexpr double kMatchThreshold = 0.35; // これ未満は当たったとみなさない
    constexpr double kFullCount = 5;
    constexpr std::size_t kMaxShown = 10;
    initiative::BanalityResult made{.missing = std::move(missing)};
    if (patterns.empty()) {
        made.missing.push_back(
            {.code = "banality_no_reference_patterns",
             .reason = "参照できる既存パターンが 1 件も無いため凡庸性を判定できない"});
        return made;
    }
    const text::TokenSet words = text::token_set(text);
    for (const KnownPattern& pattern : patterns) {
        const double similarity = support::round_to_thousandth(
            text::overlap_coefficient(text::token_set(pattern.text), words));
        if (similarity >= kMatchThreshold)
            made.matches.push_back(
                {.source = pattern.source, .pattern = pattern.name, .similarity = similarity});
    }
    if (made.matches.empty()) return made;
    std::ranges::stable_sort(made.matches, [](const PatternMatch& a, const PatternMatch& b) {
        return a.similarity > b.similarity;
    });
    const double breadth = std::min(1.0, static_cast<double>(made.matches.size()) / kFullCount);
    made.banality = support::round_to_thousandth(made.matches.front().similarity * breadth);
    made.penalty = support::round_to_tenth(made.banality * penalty_k);
    if (made.matches.size() > kMaxShown) made.matches.resize(kMaxShown);
    return made;
}

initiative::BanalityResult evaluate_banality(const Context& context) {
    std::vector<KnownPattern> patterns;
    MissingList missing;
    add_ludus(context, patterns, missing);
    add_discutere(context, patterns, missing);
    const initiative::InitiativeInput& initiative = context.initiative;
    return assess_banality(initiative.title + "\n" + initiative.body, patterns,
                           context.config.banality_k, std::move(missing));
}

} // namespace thaleia::rules
