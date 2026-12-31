// Domain: discussion-matrix
#include "evaluators/discussion/engine.h"
#include "evaluators/discussion/persona_score.h"
#include "evaluators/discussion/quadrant.h"
#include "helpers/fixtures.h"

#include <lapilli/fs.hpp>
#include <lapilli/test/check.hpp>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace thaleia;
using namespace thaleia::evaluators;

PersonaInput persona(const std::string& id, double opinion, double direction) {
    return {.persona_id = id,
            .display_name = id,
            .traits = {},
            .opinion_score = opinion,
            .trait_fit = 0.5,
            .feasibility = direction,
            .experience_value = direction,
            .threshold_override = std::nullopt,
            .utterances = {}};
}

// 議論の番号が決まっている施策を、決めた LLM の答えで評価する
class DiscussionTrial {
public:
    DiscussionTrial() {
        initiative_.title = "企画";
        initiative_.body = "本文";
        initiative_.gap_id = "gap-1";
    }
    DiscussionTrial& with_personas(const std::string& rows) {
        upstream_.answer("GET http://di/api/admin/consensus/gap-1/personas",
                         R"({"personas":[)" + rows + "]}");
        return *this;
    }
    [[nodiscard]] DiscussionOutcome run(const std::string& answer) const {
        Upstreams upstreams;
        upstreams.discutere.emplace("http://di", std::nullopt, upstream_.transport());
        upstreams.ask = [answer](const std::string&) -> support::Expected<std::string> {
            return answer;
        };
        return evaluate_discussion({.config = config_,
                                    .upstreams = upstreams,
                                    .data_dir = folder_.path(),
                                    .initiative = initiative_},
                                   std::nullopt);
    }
    initiative::InitiativeInput& initiative() { return initiative_; }
    tests::FakeUpstream& upstream() { return upstream_; }
    [[nodiscard]] const std::filesystem::path& folder() const { return folder_.path(); }

private:
    tests::TemporaryFolder folder_;
    tests::FakeUpstream upstream_;
    runtime::Config config_;
    initiative::InitiativeInput initiative_;
};

bool has_code(const DiscussionOutcome& outcome, std::string_view code) {
    return std::ranges::any_of(outcome.axis.missing,
                               [&](const auto& each) { return each.code == code; });
}

const std::string row_a = R"({"personaId":"a","opinionScore":10,"consensusScore":10})";
const std::string row_b = R"({"personaId":"b","opinionScore":10,"consensusScore":10})";
const std::string maps_a =
    R"({"personas":[{"personaId":"a","feasibility":1,"experienceValue":1,"traitFit":1}]})";

} // namespace

LAPILLI_TEST("四象限: 境目の 0 は高い方に入れ、数でなければ 0 とみなす") {
    using enum initiative::Quadrant;
    LAPILLI_CHECK(quadrant_of(0.8, 0.9) == I);
    LAPILLI_CHECK(quadrant_of(-0.4, 0.7) == II);
    LAPILLI_CHECK(quadrant_of(0.6, -0.2) == III);
    LAPILLI_CHECK(quadrant_of(-0.9, -0.9) == IV);
    LAPILLI_CHECK(quadrant_of(0, 0) == I);
    LAPILLI_CHECK_EQ(clamp_axis(5), 1.0);
    LAPILLI_CHECK_EQ(clamp_axis(std::numeric_limits<double>::quiet_NaN()), 0.0);
    LAPILLI_CHECK(has_majority({.i = 2, .iv = 1}));
    LAPILLI_CHECK(!has_majority({.i = 2, .ii = 1, .iv = 1}));
    LAPILLI_CHECK(!has_majority({}));
}

LAPILLI_TEST("合格の線は traits で 35 から 80 まで動く") {
    const auto line = [](std::size_t count, const char* trait) {
        return threshold_from_traits(std::vector<std::string>(count, trait));
    };
    const double base = line(0, "");
    LAPILLI_CHECK_EQ(line(1, "慎重"), base + 5);
    LAPILLI_CHECK_EQ(line(1, "新規性重視"), base - 5);
    LAPILLI_CHECK_EQ(line(20, "慎重"), 80.0);
    LAPILLI_CHECK_EQ(line(20, "挑戦"), 35.0);
}

LAPILLI_TEST("内部スコアは議論の中の最大で割り、1 人ずつ合否を出す") {
    PersonaInput top = persona("top", 10, 0.5);
    top.consensus_score = 10;
    top.trait_fit = 1;
    PersonaInput low = persona("low", 0, 0.5);
    low.trait_fit = 0;
    const DiscussionScore made = score_personas({top, low});
    LAPILLI_CHECK_EQ(made.personas[0].internal, 100.0);
    LAPILLI_CHECK(made.personas[0].is_pass && !made.personas[1].is_pass);
    LAPILLI_CHECK_EQ(made.personas[1].internal, 0.0);
    top.threshold_override = 100;
    top.trait_fit = 0;
    LAPILLI_CHECK(!score_personas({top}).personas[0].is_pass);
    LAPILLI_CHECK_EQ(score_personas({low}).score, 0.0);
}

LAPILLI_TEST("象限 I が過半なら足し、上位の人が象限 IV にいれば引く") {
    const DiscussionScore agreed =
        score_personas({persona("a", 5, 1), persona("b", 5, 1), persona("c", 5, -1)});
    LAPILLI_CHECK_EQ(agreed.quadrant_counts.i, 2);
    LAPILLI_CHECK(agreed.majority_bonus > 0);
    const DiscussionScore opposed =
        score_personas({persona("boss", 10, -1), persona("a", 1, 1), persona("b", 1, 1)});
    LAPILLI_CHECK(opposed.top_opponents == std::vector<std::string>{"boss"});
    LAPILLI_CHECK(opposed.top_opponent_penalty > 0);
    // 上位 3 分の 1 に入らない人の反対では引かない
    LAPILLI_CHECK(score_personas({persona("a", 9, 1), persona("b", 5, -1), persona("c", 1, -1)})
                      .top_opponents.empty());
}

LAPILLI_TEST("LLM が誰も写せなければ、票を作らない") {
    DiscussionTrial trial;
    const DiscussionOutcome made = trial.with_personas(row_a).run(R"({"personas":[]})");
    const initiative::QuadrantCounts& counts = made.detail->quadrant_counts;
    LAPILLI_CHECK(counts.i + counts.ii + counts.iii + counts.iv == 0);
    LAPILLI_CHECK(!made.is_fully_mapped && made.detail->majority_bonus == 0);
    LAPILLI_CHECK(has_code(made, "llm_persona_mapping_incomplete"));
}

LAPILLI_TEST("一部の人しか写せなければ、過半の加点をしない") {
    DiscussionTrial trial;
    const DiscussionOutcome made = trial.with_personas(row_a + "," + row_b).run(maps_a);
    LAPILLI_CHECK_EQ(made.detail->quadrant_counts.i, 1);
    LAPILLI_CHECK(!made.is_fully_mapped && made.detail->majority_bonus == 0);
}

LAPILLI_TEST("線の上書きのファイルが壊れていれば、初めの線で続けて欠損に書く") {
    DiscussionTrial trial;
    trial.with_personas(row_a);
    lapilli::fs::write_file_atomic(trial.folder() / "personas" / "a.json", "{ broken");
    const DiscussionOutcome broken = trial.run(maps_a);
    LAPILLI_CHECK(has_code(broken, "persona_threshold_override_unreadable"));
    LAPILLI_CHECK_EQ(broken.detail->personas.front().threshold, threshold_from_traits({}));
    LAPILLI_CHECK(broken.is_fully_mapped);
    lapilli::fs::write_file_atomic(trial.folder() / "personas" / "a.json", R"({"threshold":90})");
    LAPILLI_CHECK_EQ(trial.run(maps_a).detail->personas.front().threshold, 90.0);
}

LAPILLI_TEST("議論が無ければ起票し、発言が無くてもその番号を残す") {
    DiscussionTrial trial;
    trial.initiative().gap_id = std::nullopt;
    trial.upstream().answer("POST http://di/api/admin/gaps", R"({"gapId":"gap-1"})");
    trial.with_personas("");
    LAPILLI_CHECK_EQ(trial.run("{}").detail->gap_id, std::string("gap-1"));
    // 番号を渡せば、もう起票しない
    const auto creations = [&] {
        return std::ranges::count(trial.upstream().calls(), std::string("POST"),
                                  &clients::HttpCall::method);
    };
    LAPILLI_CHECK_EQ(creations(), 1);
    trial.initiative().gap_id = "gap-1";
    (void)trial.run("{}");
    LAPILLI_CHECK_EQ(creations(), 1);
}
