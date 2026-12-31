// Domain: external-clients
#include "clients/anatomia.h"
#include "clients/augur.h"
#include "clients/discutere.h"
#include "clients/genius.h"
#include "clients/http_access.h"
#include "clients/ludus.h"
#include "clients/praeforma.h"
#include "helpers/fixtures.h"

#include <lapilli/fs.hpp>
#include <lapilli/test/check.hpp>

#include <portus/json.hpp>

#include <atomic>
#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace thaleia;
using namespace thaleia::clients;
using portus::Json;

const support::CancelFlag kNeverCancelled = std::make_shared<std::atomic<bool>>(false);

} // namespace

LAPILLI_TEST("Anatomia の入口からの到達は graphEdges から読む") {
    tests::FakeUpstream upstream;
    upstream.answer("GET http://an/api/projects/p%201/entrypoint-graph",
                    R"({"graphNodes":[],"graphEdges":[{"from":"from","to":"to"}]})");
    const AnatomiaClient client("http://an/", upstream.transport());
    const auto edges = client.entrypoint_edges("p 1");
    LAPILLI_CHECK_EQ(edges->size(), std::size_t{1});
    LAPILLI_CHECK_EQ(edges->front().to, std::string("to"));
}

LAPILLI_TEST("上流の失敗は、断られた、JSON でない、形が違う、を見分ける") {
    tests::FakeUpstream upstream;
    const AnatomiaClient client("http://an", upstream.transport());
    LAPILLI_CHECK_EQ(client.graph("p").error().name, std::string("AnatomiaUnavailableError"));
    upstream.answer("GET http://an/api/graph?project=p", "{");
    LAPILLI_CHECK_EQ(client.graph("p").error().name, std::string("SyntaxError"));
    upstream.answer("GET http://an/api/graph?project=p", R"({"nodes":[null]})");
    LAPILLI_CHECK_EQ(client.graph("p").error().name, std::string("TypeError"));
}

LAPILLI_TEST("つながらない宛先と、読めない宛先は TypeError") {
    const Transport transport = network(kNeverCancelled);
    LAPILLI_CHECK_EQ(transport({.url = "http://127.0.0.1:1/"}).error().name,
                     std::string("TypeError"));
    LAPILLI_CHECK_EQ(transport({.url = "これは URL ではない"}).error().name,
                     std::string("TypeError"));
}

LAPILLI_TEST("Praeforma の仕様は、50 件で切られないように上限を付けて取る") {
    tests::FakeUpstream upstream;
    Json items = Json::array();
    for (int i = 0; i < 51; ++i)
        items.push_back(Json::object({{"id", "s" + std::to_string(i)}, {"code", "C"}}));
    upstream.answer("GET http://pf/api/projects/p1/specs?limit=500",
                    Json::object({{"items", std::move(items)}}).dump());
    const PraeformaClient client("http://pf", "token", upstream.transport());
    LAPILLI_CHECK_EQ(client.specs("p1")->size(), std::size_t{51});
    LAPILLI_CHECK(upstream.calls().front().headers.back() ==
                  std::pair(std::string("authorization"), std::string("Bearer token")));
}

LAPILLI_TEST("議論の番号が返らなければ、起票できなかったことにする") {
    tests::FakeUpstream upstream;
    upstream.answer("POST http://di/api/admin/gaps", R"({"gapId":""})");
    const DiscutereClient client("http://di", std::nullopt, upstream.transport());
    const auto created =
        client.create_gap({.title = "題", .description = "文", .game_id = std::nullopt});
    LAPILLI_CHECK_EQ(created.error().name, std::string("DiscutereUnavailableError"));
    LAPILLI_CHECK_EQ(upstream.calls().front().body,
                     std::string(R"({"title":"題","description":"文"})"));
}

LAPILLI_TEST("Augur には契約の版を付け、走らせる検査だけを受け取る") {
    std::vector<std::string> asked;
    const AugurClient client([&](const std::vector<std::string>& arguments,
                                 const std::string& input) -> support::Expected<std::string> {
        asked = arguments;
        LAPILLI_CHECK_EQ(Json::parse(input).at("version").as_number(), 1.0);
        return std::string(
            R"({"stages":[{"id":"unit","run":true,"reason":"r"},{"id":"e2e","run":false}]})");
    });
    const auto stages = client.required_stages("/repo", "題", {.runtime_surface = "ui"});
    LAPILLI_CHECK(asked == std::vector<std::string>({"review-plan", "--json"}));
    LAPILLI_CHECK_EQ(stages->size(), std::size_t{1});
    LAPILLI_CHECK_EQ(stages->front().id, std::string("unit"));
}

LAPILLI_TEST("Augur が起動できないか、JSON でない物を返せば失敗") {
    const AugurClient missing(augur_command("thaleia-no-such-augur", kNeverCancelled));
    LAPILLI_CHECK_EQ(missing.tests("/repo").error().name, std::string("AugurUnavailableError"));
    const AugurClient chatty([](const auto&, const auto&) -> support::Expected<std::string> {
        return std::string("x");
    });
    LAPILLI_CHECK_EQ(chatty.tests("/repo").error().name, std::string("AugurUnavailableError"));
}

LAPILLI_TEST("Genius には仕事の判断を 8 枚まで頼む") {
    tests::FakeUpstream upstream;
    upstream.answer("POST http://ge/api/clone/query",
                    R"({"cards":[{"id":"c","judgment":"進める"}]})");
    const GeniusClient client("http://ge", upstream.transport());
    LAPILLI_CHECK_EQ(client.query("題")->front().judgment, std::string("進める"));
    LAPILLI_CHECK_EQ(upstream.calls().front().body,
                     std::string(R"({"text":"題","domain":"work","k":8})"));
}

LAPILLI_TEST("Ludus の辞書は、最初の表より前の簡単な項目だけを読む") {
    const LudusPattern entry = parse_lexicon_entry(
        "# 説明\r\n"
        "id = \"dodge\"\r\n"
        "name_ja = '回避'\n"
        "tags = [\"a\", 'b', c, \"\"]\n"
        "summary = \"閉じない\n"
        "[more]\nid = \"other\"\n",
        "features/move/dodge.toml");
    LAPILLI_CHECK_EQ(entry.id, std::string("dodge"));
    LAPILLI_CHECK_EQ(entry.name, std::string("回避"));
    LAPILLI_CHECK(entry.tags == std::vector<std::string>({"a", "b"}));
    LAPILLI_CHECK_EQ(entry.summary, std::string());
    LAPILLI_CHECK_EQ(entry.category, std::string("features"));
    LAPILLI_CHECK_EQ(parse_lexicon_entry("", "terms/x/roll.toml").name, std::string("roll"));
}

LAPILLI_TEST("Ludus の辞書が無いか空なら失敗。日本語のフォルダでも読める") {
    const tests::TemporaryFolder folder;
    LAPILLI_CHECK_EQ(load_lexicon(folder.path()).error().name,
                     std::string("LudusUnavailableError"));
    const auto root = folder.path() / lapilli::fs::from_utf8("辞書");
    lapilli::fs::write_file_atomic(
        root / "spec/data/game-lexicon/terms" / lapilli::fs::from_utf8("庭.toml"),
        "name_en = \"Garden\"\n");
    const auto lexicon = load_lexicon(root);
    LAPILLI_CHECK_EQ(lexicon->patterns.front().id, std::string("庭"));
    LAPILLI_CHECK_EQ(lexicon->patterns.front().name, std::string("Garden"));
}
