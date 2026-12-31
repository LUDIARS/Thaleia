// Domain: traceability-links
#include "links/deeplink.h"
#include "links/worklist.h"

#include <lapilli/test/check.hpp>

#include <portus/json.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace thaleia;
using clients::SpecLink;
using portus::Json;

SpecLink link(const std::string& from, double confidence, bool is_ratified) {
    return {.from = from,
            .from_name = from,
            .clause_heading = "節",
            .clause_file = "/s.md",
            .confidence = confidence,
            .is_ratified = is_ratified};
}

const std::vector<SpecLink> four_links{link("f1", 0.95, true), link("f2", 0.92, false),
                                       link("f3", 0.4, true), link("f4", 0.2, false)};

std::string names(const Json& worklist) {
    std::string line;
    for (const Json& item : worklist.at("items").items())
        line += item.at("fromName").as_string() + " ";
    return line;
}

} // namespace

LAPILLI_TEST("上流の画面へのリンク") {
    LAPILLI_CHECK_EQ(links::genius_card_url("http://ge//", "カード 1").as_string(),
                     std::string("http://ge/?card=%E3%82%AB%E3%83%BC%E3%83%89%201"));
    LAPILLI_CHECK_EQ(links::discutere_gap_url("https://di", "g").as_string(),
                     std::string("https://di/api/admin/consensus?gap=g"));
}

LAPILLI_TEST("開いてはいけないアドレスは、リンクにしない") {
    for (const char* url : {"javascript:alert(1)", "https://user:secret@example.test", "x"})
        LAPILLI_CHECK(links::genius_card_url(url, "c").is_null());
    LAPILLI_CHECK(links::genius_card_url(std::nullopt, "c").is_null());
    LAPILLI_CHECK(links::genius_card_url("http://ge", "").is_null());
}

LAPILLI_TEST("確認の要るつながりを、未批准、確からしさの低い順に並べる") {
    const clients::Graph graph{.nodes = {{.id = "f4", .name = "tick", .path = "/tick.ts"}},
                               .edges = {}};
    const Json made = links::build_worklist(four_links, graph, {.confidence_threshold = 0.7});
    LAPILLI_CHECK_EQ(names(made), std::string("f4 f2 f3 "));
    LAPILLI_CHECK_EQ(made.at("summary").dump(),
                     std::string(R"({"totalLinks":4,"flagged":3,"unratified":2,"lowConfidence":2,)"
                                 R"("shown":3,"truncated":false})"));
    const Json& first = made.at("items").items().front();
    LAPILLI_CHECK_EQ(first.at("reasons").dump(), std::string(R"(["unratified","low-confidence"])"));
    LAPILLI_CHECK_EQ(first.at("resolvedPath").as_string(), std::string("/tick.ts"));
    LAPILLI_CHECK(made.at("items").items()[1].at("resolvedName").is_null());
    LAPILLI_CHECK_EQ(names(links::build_worklist(four_links, graph, {.confidence_threshold = 0.3})),
                     std::string("f4 f2 "));
}

LAPILLI_TEST("一覧は上限で切り、切ったことを書く") {
    const std::vector<SpecLink> many(303, link("x", 0.1, false));
    const Json made = links::build_worklist(many, {}, {.confidence_threshold = 0.7});
    LAPILLI_CHECK_EQ(made.at("items").items().size(), std::size_t{300});
    LAPILLI_CHECK(made.at("summary").at("truncated").as_bool());
    LAPILLI_CHECK_EQ(made.at("summary").at("flagged").as_number(), 303.0);
}
