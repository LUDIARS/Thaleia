// Domain: traceability-links
#include "trace/trace.h"

#include <lapilli/test/check.hpp>

#include <portus/json.hpp>

#include <cstddef>
#include <string>
#include <vector>

namespace {

using namespace thaleia;
using portus::Json;
using trace::kMaxFunctions;

trace::CodeFacts game() {
    trace::CodeFacts facts;
    facts.graph.nodes = {{.id = "f1", .name = "tick", .path = "/sm/tick.ts"},
                         {.id = "f2", .name = "transition", .path = "/sm/state.ts"},
                         {.id = "f3", .name = "reset", .path = "/sm/state.ts"},
                         {.id = "g1", .name = "render", .path = "/ui/render.ts"}};
    facts.implementors.set("state-machine", {"f1", "f2", "f3", "ghost"});
    facts.implementors.set("ui", {"g1"});
    facts.links = {{.from = "f1",
                    .from_name = "tick",
                    .clause_heading = "Tick",
                    .clause_file = "/spec/sm.md",
                    .confidence = 0.9,
                    .is_ratified = true},
                   {.from = "/sm/state.ts",
                    .from_name = "state.ts",
                    .clause_heading = "状態遷移",
                    .clause_file = "/spec/sm.md",
                    .confidence = 0.7}};
    return facts;
}

std::string function_ids(const trace::DomainTrace& traced) {
    std::string line;
    for (const Json& function : traced.json.at("functions").items())
        line += function.at("id").as_string() + " ";
    return line;
}

} // namespace

LAPILLI_TEST("ドメインの関数に、関数とファイルに付いた仕様の節を結ぶ") {
    const trace::DomainTrace traced = trace::trace_domain("State_Machine", game(), kMaxFunctions);
    LAPILLI_CHECK(traced.is_matched);
    LAPILLI_CHECK_EQ(function_ids(traced),
                     std::string("f3 f1 f2 ")); // 名前の順。グラフに無い錨は出さない
    LAPILLI_CHECK_EQ(traced.linked, std::size_t{3});
    const Json& reset = traced.json.at("functions").items().front();
    LAPILLI_CHECK_EQ(reset.at("specLinks").items().front().at("clauseHeading").as_string(),
                     std::string("状態遷移"));
}

LAPILLI_TEST("検出ドメインに無ければ空。結び付いた関数を先に出し、上限で切る") {
    trace::CodeFacts facts = game();
    const trace::DomainTrace unknown = trace::trace_domain("unknown", facts, kMaxFunctions);
    LAPILLI_CHECK(!unknown.is_matched);
    LAPILLI_CHECK_EQ(unknown.functions, std::size_t{0});
    facts.links.pop_back();
    const trace::DomainTrace cut = trace::trace_domain("state-machine", facts, 1);
    LAPILLI_CHECK_EQ(function_ids(cut), std::string("f1 "));
    LAPILLI_CHECK_EQ(cut.json.at("summary").dump(),
                     std::string(R"({"functionCount":1,"linkedFunctions":1,"truncated":true,)"
                                 R"("totalImplementors":3})"));
}

LAPILLI_TEST("仕様 1 件は、対象のドメインを表記ゆれでまとめて集める") {
    const Json made = trace::trace_spec({.code = "SPEC-1",
                                         .title = "ループ",
                                         .domains = {"state-machine", "State_Machine", "ui", "x"}},
                                        game(), kMaxFunctions);
    LAPILLI_CHECK_EQ(made.at("targetDomains").dump(), std::string(R"(["state-machine","ui","x"])"));
    LAPILLI_CHECK_EQ(made.at("summary").dump(),
                     std::string(R"({"domainCount":3,"matchedDomains":2,"functionCount":4,)"
                                 R"("linkedFunctions":3})"));
}

LAPILLI_TEST("仕様の対象のうち、番号の分かるドメインだけを名前にする") {
    const std::vector<clients::SpecTarget> targets{{.kind = "domain", .ref_id = "d1"},
                                                   {.kind = "scene", .ref_id = "d1"},
                                                   {.kind = "domain", .ref_id = "missing"}};
    const std::vector<clients::SpecDomain> domains{{.id = "d1", .name = "Player"}};
    LAPILLI_CHECK(trace::target_domain_names(targets, domains) ==
                  std::vector<std::string>{"Player"});
}
