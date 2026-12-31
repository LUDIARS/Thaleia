// Domain: ux-surface
#include "screens/charts.h"
#include "screens/detail_screen.h"
#include "screens/embedded.h"
#include "screens/list_screen.h"
#include "screens/unified_screen.h"

#include <lapilli/test/check.hpp>

#include <portus/json.hpp>

#include <string>
#include <string_view>

namespace {

using namespace thaleia;
using portus::Json;

const std::string bad = "<img src=x onerror=alert(1)>\"'&";

bool has(const portus::markup::Html& page, std::string_view text) {
    return page.str().find(text) != std::string::npos;
}

Json evaluation() {
    return Json::parse(
        R"json({"total":61.3,"confidence":0.4,"verdict":"conditional","kind":"new-content",
      "axes":[{"axis":"ux","score":70,"confidence":1,"evidence":[
        {"source":"genius","label":"カード","detail":"D","url":"http://ge/?card=1"},
        {"source":"genius","label":"だめ","url":"javascript:alert(1)"}],
        "missing":[{"code":"c1","reason":"取れない"}]},
        {"axis":"cost","score":30,"confidence":0.5,"evidence":[],"missing":[]}],
      "discussion":{"personas":[{"personaId":"p1","displayName":"慎重な人","traits":["慎重"],
        "feasibility":-0.5,"experienceValue":0.5,"quadrant":"II","internal":80,"threshold":60,
        "pass":true,"utterances":[{"id":"u","content":"発言","agree":true,"score":1}]}],
        "quadrantCounts":{"I":0,"II":1,"III":0,"IV":0}},
      "banality":{"banality":0.2,"penalty":4,"matches":[],"method":"token-overlap","missing":[]},
      "reasons":["理由"],"conditions":["条件"]})json");
}

} // namespace

LAPILLI_TEST("一覧: 施策ごとにカードを出し、未設定の上流を知らせる") {
    runtime::Config config;
    config.anatomia_url = "http://an";
    const Json rows =
        Json::parse(R"([{"id":"garden-1","title":"庭","kind":"improvement","project":"p",
      "latest":{"verdict":"go","total":80.25,"confidence":0.5},
      "history":[{"total":10},{"total":80}]},{"id":"b","title":"無","latest":null,"history":[]}])");
    const auto page = screens::list_screen(config, rows.items());
    LAPILLI_CHECK(has(page, R"(href="/initiatives/garden-1")"));
    LAPILLI_CHECK(has(page, "未評価"));
    LAPILLI_CHECK(has(page, "<svg"));
    LAPILLI_CHECK(has(page, "Discutere / Augur / Genius / Ludus"));
    config.discutere_url = config.augur_bin = config.genius_url = config.ludus_dir = "x";
    LAPILLI_CHECK(screens::upstream_notice(config).str().empty());
}

LAPILLI_TEST("詳細: 評価の中身を出し、http でないリンクは文字だけにする") {
    const Json initiative = Json::parse(R"({"id":"garden-1","title":"庭","kind":"new-content"})");
    const Json made = evaluation();
    const Json diff;
    const auto page =
        screens::detail_screen({}, {.initiative = initiative, .evaluation = made, .diff = diff});
    for (const char* text :
         {"61.3", "判定は保留", R"(href="http://ge/?card=1")", "だめ", "取れない", "慎重な人",
          "発言", R"(data-persona="0")", R"(id="persona-0")", "条件",
          R"(data-url="/api/initiatives/garden-1/evaluate")"})
        LAPILLI_CHECK_EQ(has(page, text) ? "" : std::string(text), std::string());
    LAPILLI_CHECK(!has(page, "javascript:"));
    const auto unevaluated =
        screens::detail_screen({}, {.initiative = initiative, .evaluation = diff, .diff = diff});
    LAPILLI_CHECK(has(unevaluated, "まだ評価されていません"));
}

LAPILLI_TEST("どの画面でも、保存された文字をタグとして出さない") {
    const Json initiative = Json::object({{"id", bad}, {"title", bad}, {"kind", bad}});
    std::string stored = evaluation().dump();
    for (const std::string_view part : {"カード", "慎重な人", "発言", "取れない", "理由", "条件"})
        stored.replace(stored.find(part), part.size(), "<img src=x>");
    const Json made = Json::parse(stored);
    const Json diff;
    const auto detail =
        screens::detail_screen({}, {.initiative = initiative, .evaluation = made, .diff = diff});
    const auto list = screens::list_screen({}, {initiative});
    const screens::UnifiedQuery query{
        .anatomia_project = bad, .praeforma_project = bad, .label = bad};
    const Json view = Json::object(
        {{"mode", bad},
         {"warnings", Json::array({bad})},
         {"domains",
          Json::array({Json::object(
              {{"domain", bad},
               {"status", bad},
               {"functions", Json::array({Json::object({{"name", bad}, {"path", bad}})})}})})},
         {"specs", Json::array({Json::object({{"source", bad}, {"title", bad}, {"code", bad}})})}});
    for (const auto& page : {detail, list, screens::unified_result(query, view),
                             screens::unified_error(query, bad), screens::unified_start(query)})
        LAPILLI_CHECK(!has(page, "<img"));
}

LAPILLI_TEST("手で直して形の崩れた評価でも、画面を出す") {
    const Json initiative = Json::parse(R"({"id":"a"})");
    const Json diff;
    for (const char* text : {R"([])", R"({"axes":3,"discussion":[],"degrade":1,"banality":"x"})",
                             R"({"axes":[null,{"evidence":[null,1],"missing":{}}],"total":"x",
                                 "discussion":{"personas":[null,{"traits":1}]},"reasons":[{}]})"}) {
        const Json made = Json::parse(text);
        LAPILLI_CHECK(!screens::detail_screen(
                           {}, {.initiative = initiative, .evaluation = made, .diff = diff})
                           .str()
                           .empty());
        LAPILLI_CHECK(!screens::list_screen({}, {made, Json()}).str().empty());
        LAPILLI_CHECK(!screens::unified_result({}, made).str().empty());
    }
    LAPILLI_CHECK(screens::sparkline(Json::parse(R"([{"total":1}])")).str().empty());
}

LAPILLI_TEST("画面のファイルは実行ファイルに入っている") {
    LAPILLI_CHECK(screens::style_css.find("--") != std::string_view::npos);
    LAPILLI_CHECK(!screens::unified_css.empty());
    LAPILLI_CHECK(screens::app_js.find("addEventListener") != std::string_view::npos);
}
