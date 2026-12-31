// Domain: evaluation
#include "helpers/fixtures.h"
#include "initiative/store.h"
#include "initiative/types.h"

#include <lapilli/fs.hpp>
#include <lapilli/test/check.hpp>

#include <cstddef>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace thaleia;
using namespace thaleia::initiative;
using portus::Json;

const std::string now = "2026-09-03T02:33:20.000Z";

InitiativeInput idea() {
    return {
        .title = "日本語の施策", .kind = Kind::NewContent, .project = "project", .body = "本文"};
}

InitiativeId id_of(const Json& initiative) {
    return *InitiativeId::parse(initiative.at("id").as_string());
}

Json evaluation(const std::string& at, double total, const std::string& gap = {}) {
    Json made =
        Json::object({{"evaluatedAt", at},
                      {"total", total},
                      {"verdict", "conditional"},
                      {"confidence", 1},
                      {"axes", Json::array({Json::object({{"axis", "ux"}, {"score", total}})})}});
    if (!gap.empty()) made.set("discussion", Json::object({{"gapId", gap}}));
    return made;
}

} // namespace

LAPILLI_TEST("番号は題名と時刻と乱数から作り、同じ題名でも重ならない") {
    const InitiativeId id = InitiativeId::make(" Daily  Garden! ", now, "0123-4567-89ab-cdef");
    LAPILLI_CHECK_EQ(id.text(), std::string("daily-garden-20260903t023320000z-0123456789ab"));
    LAPILLI_CHECK(InitiativeId::make("日本語", now, "0").text().starts_with("default-"));
    const tests::TemporaryFolder folder;
    InitiativeStore store(folder.path());
    const auto first = store.create(idea(), now);
    const auto second = store.create(idea(), now);
    LAPILLI_CHECK(first->at("id") != second->at("id"));
    LAPILLI_CHECK(*store.find(id_of(*first)) == *first);
    LAPILLI_CHECK(*store.find(id_of(*second)) == *second);
}

LAPILLI_TEST("番号に使えない文字は、読む前に断る") {
    for (const char* text : {"", "../outside", "a/b", "UPPER", "-a", "a b", "あ", "a.json"})
        LAPILLI_CHECK(!InitiativeId::parse(text));
    LAPILLI_CHECK(!InitiativeId::parse(std::string(129, 'a')));
    LAPILLI_CHECK(InitiativeId::parse(std::string(128, 'a')).has_value());
}

LAPILLI_TEST("壊れたファイルを、無いことにしない") {
    const tests::TemporaryFolder folder;
    lapilli::fs::write_file_atomic(folder.path() / "initiatives" / "broken.json", "{broken");
    const InitiativeStore store(folder.path());
    LAPILLI_CHECK_EQ(store.find(*InitiativeId::parse("broken")).error().name,
                     std::string("SyntaxError"));
    LAPILLI_CHECK(!store.summaries().has_value());
    LAPILLI_CHECK(store.find(*InitiativeId::parse("missing"))->is_null());
}

LAPILLI_TEST("評価を足すと更新時刻が変わり、起票した議論の番号が施策に残る") {
    const tests::TemporaryFolder folder;
    InitiativeStore store(folder.path());
    const Json created = *store.create(idea(), now);
    const InitiativeId id = id_of(created);
    LAPILLI_CHECK(store.save_evaluation(id, evaluation("2026-09-03T03:00:00.000Z", 40, " gap-1 "))
                      .has_value());
    LAPILLI_CHECK(
        store.save_evaluation(id, evaluation("2026-09-03T04:00:00.000Z", 60, "gap-2")).has_value());
    const Json saved = *store.find(id);
    LAPILLI_CHECK_EQ(saved.at("updatedAt").as_string(), std::string("2026-09-03T04:00:00.000Z"));
    LAPILLI_CHECK_EQ(saved.at("discutere").at("gapId").as_string(), std::string("gap-1"));
    const Json::Array runs = *store.evaluations(id);
    LAPILLI_CHECK_EQ(runs.size(), std::size_t{2});
    LAPILLI_CHECK_EQ(runs.front().at("total").as_number(), 60.0); // 新しい順
    const Json::Array list = *store.summaries();
    LAPILLI_CHECK_EQ(list.front().at("latest").at("total").as_number(), 60.0);
    LAPILLI_CHECK_EQ(list.front().at("history").items().front().at("total").as_number(), 40.0);
}

LAPILLI_TEST("同じ施策の評価が重なって終わっても、どれも残る") {
    const tests::TemporaryFolder folder;
    InitiativeStore store(folder.path());
    const InitiativeId id = id_of(*store.create(idea(), now));
    constexpr int kRuns = 8;
    std::vector<std::thread> threads;
    for (int i = 0; i < kRuns; ++i)
        threads.emplace_back([&, i] { (void)store.save_evaluation(id, evaluation(now, i)); });
    for (std::thread& thread : threads) thread.join();
    LAPILLI_CHECK_EQ(store.evaluations(id)->size(), std::size_t{kRuns});
    LAPILLI_CHECK(!store.find(id)->is_null());
}

LAPILLI_TEST("推移は新しい方から 20 回分を、古い順に") {
    Json::Array runs;
    for (int i = 0; i < 25; ++i) runs.push_back(evaluation(now, 25 - i));
    const Json::Array points = recent_points(runs, false);
    LAPILLI_CHECK_EQ(points.size(), std::size_t{20});
    LAPILLI_CHECK_EQ(points.front().at("total").as_number(), 6.0);
    LAPILLI_CHECK_EQ(points.back().at("total").as_number(), 25.0);
    LAPILLI_CHECK(points.back().find("confidence") == nullptr);
}

LAPILLI_TEST("前回との差。初回は差を null にする") {
    const Json latest = evaluation(now, 60.4);
    LAPILLI_CHECK(evaluation_diff(Json(), Json()).is_null());
    LAPILLI_CHECK_EQ(
        evaluation_diff(Json(), latest).dump(),
        std::string(
            R"({"previousAt":null,"totalDelta":null,"verdictChanged":false,"axisDeltas":[]})"));
    const Json diff = evaluation_diff(evaluation(now, 50.1), latest);
    LAPILLI_CHECK_EQ(diff.at("totalDelta").as_number(), 10.3);
    LAPILLI_CHECK_EQ(diff.at("axisDeltas").items().size(), kAxes.size());
    LAPILLI_CHECK_EQ(diff.at("axisDeltas").items()[1].at("delta").as_number(), 0.0);
}
