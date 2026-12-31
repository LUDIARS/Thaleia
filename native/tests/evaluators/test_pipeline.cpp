// Domain: evaluation
#include "evaluators/pipeline.h"
#include "helpers/fixtures.h"

#include <lapilli/test/check.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace {

using namespace thaleia;

} // namespace

LAPILLI_TEST("上流が 1 つも無くても、欠損だらけの結果を最後まで出す") {
    const tests::TemporaryFolder folder;
    const runtime::Config config;
    evaluators::Upstreams upstreams;
    upstreams.ask = [](const std::string&) { return support::failure("LlmError"); };
    const initiative::InitiativeInput idea{
        .title = "庭", .kind = initiative::Kind::NewContent, .project = "p", .body = "文"};
    const initiative::Evaluation made = evaluators::evaluate(
        {.config = config, .upstreams = upstreams, .data_dir = folder.path(), .initiative = idea},
        "id", "2026-09-03T00:00:00.000Z");
    LAPILLI_CHECK_EQ(made.axes.size(), initiative::kAxes.size());
    LAPILLI_CHECK_EQ(made.total, 50.0);
    LAPILLI_CHECK(made.verdict == initiative::Verdict::Conditional);
    LAPILLI_CHECK(made.banality && !made.degrade && !made.discussion);
    LAPILLI_CHECK(made.confidence < 0.1);
    LAPILLI_CHECK(!made.conditions.empty());
}

LAPILLI_TEST("動いていないテストしか無い改善は、どの軸が良くても見送る") {
    const tests::TemporaryFolder folder;
    const runtime::Config config;
    tests::FakeUpstream upstream;
    upstream.answer("GET http://an/api/projects/p/domains", R"({"domains":[{"name":"A"}]})");
    evaluators::Upstreams upstreams;
    upstreams.anatomia.emplace("http://an", upstream.transport());
    upstreams.ask = [](const std::string&) -> support::Expected<std::string> {
        return std::string(R"({"domains":["A"]})");
    };
    upstreams.augur.emplace([](const std::vector<std::string>& arguments,
                               const std::string&) -> support::Expected<std::string> {
        if (arguments.front() == "tests")
            return std::string(
                R"([{"id":"t","name":"old","kind":"unit","status":"archived","domains":{"business":["A"],"program":[]}}])");
        return std::string(R"({"stages":[{"id":"spec_requirements","run":true,"reason":"full"}]})");
    });
    const initiative::InitiativeInput idea{.title = "改善",
                                           .kind = initiative::Kind::Improvement,
                                           .project = "p",
                                           .body = "文",
                                           .repo_path = "/repo"};
    const initiative::Evaluation made = evaluators::evaluate(
        {.config = config, .upstreams = upstreams, .data_dir = folder.path(), .initiative = idea},
        "id", "2026-09-03T00:00:00.000Z");
    LAPILLI_CHECK_EQ(made.degrade->risk, 1.0);
    LAPILLI_CHECK(made.degrade->repay_first.front().label.find("1 件も登録されていない") !=
                  std::string::npos);
    LAPILLI_CHECK(made.verdict == initiative::Verdict::Defer);
    LAPILLI_CHECK(made.conditions.empty() && !made.banality);
}
