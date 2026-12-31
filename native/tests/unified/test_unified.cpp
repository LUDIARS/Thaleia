// Domain: traceability-links
#include "helpers/fixtures.h"
#include "unified/unified.h"

#include <lapilli/test/check.hpp>

#include <portus/json.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <utility>

namespace {

using namespace thaleia;
using portus::Json;

unified::ViewInput game() {
    unified::ViewInput input{.label = "game",
                             .anatomia_project = "game",
                             .praeforma_project = std::nullopt,
                             .detected_domains = {"player", "enemy"},
                             .now = "2026-01-01T00:00:00.000Z"};
    input.code.graph.nodes = {{.id = "move", .name = "movePlayer", .path = "/src/player.ts"},
                              {.id = "spawn", .name = "spawnEnemy", .path = "/src/enemy.ts"}};
    input.code.implementors.set("player", {"move"});
    input.code.implementors.set("enemy", {"spawn"});
    input.code.links = {{.from = "move",
                         .from_name = "movePlayer",
                         .clause_heading = "Player movement",
                         .clause_file = "/spec/player.md",
                         .confidence = 0.91,
                         .is_ratified = true},
                        {.from = "/src/enemy.ts",
                         .from_name = "enemy file",
                         .clause_heading = "Enemy spawn",
                         .clause_file = "/spec/enemy.md",
                         .confidence = 0.66}};
    return input;
}

const Json& row(const Json& rows, const char* key, const std::string& value) {
    static const Json none;
    for (const Json& each : rows.items())
        if (each.at(key).as_string() == value) return each;
    return none;
}

} // namespace

LAPILLI_TEST("Anatomia だけの一覧") {
    const Json view = unified::build_view(game());
    LAPILLI_CHECK_EQ(view.at("mode").as_string(), std::string("anatomia-only"));
    LAPILLI_CHECK(view.at("pfProject").is_null());
    const Json& player = row(view.at("domains"), "domain", "player");
    LAPILLI_CHECK_EQ(player.at("status").as_string(), std::string("anatomia-only"));
    LAPILLI_CHECK_EQ(player.at("implementorCount").as_number(), 1.0);
    LAPILLI_CHECK_EQ(view.at("summary").at("anatomiaSpecClauses").as_number(), 2.0);
    LAPILLI_CHECK_EQ(view.at("summary").at("linkedFunctions").as_number(), 2.0);
}

LAPILLI_TEST("Praeforma の仕様と並べると、仕様だけのものと、コードだけのものが分かる") {
    unified::ViewInput input = game();
    input.praeforma_project = "pf";
    input.spec_domains = {{.id = "d1", .name = "Player"}, {.id = "d2", .name = "Inventory"}};
    input.specs = {{.spec = {.id = "s1",
                             .code = "SPEC-1",
                             .title = "Player can move",
                             .status = Json("draft"),
                             .priority = std::nullopt},
                    .domains = {"Player"}},
                   {.spec = {.id = "s2",
                             .code = "SPEC-2",
                             .title = "Inventory exists",
                             .status = std::nullopt,
                             .priority = std::nullopt},
                    .domains = {"Inventory"}}};
    const Json view = unified::build_view(input);
    LAPILLI_CHECK_EQ(view.at("mode").as_string(), std::string("integrated"));
    const auto state = [&](const char* name) {
        const Json& domain = row(view.at("domains"), "domain", name);
        return domain.at("source").as_string() + " " + domain.at("status").as_string();
    };
    LAPILLI_CHECK_EQ(state("player"), std::string("both covered"));
    LAPILLI_CHECK_EQ(state("Inventory"), std::string("praeforma spec-only"));
    LAPILLI_CHECK_EQ(state("enemy"), std::string("anatomia code-only"));
    const Json& moved = row(view.at("specs"), "code", "SPEC-1");
    LAPILLI_CHECK(moved.at("implemented").as_bool());
    LAPILLI_CHECK_EQ(moved.at("status").as_string(), std::string("draft"));
    const Json& missing = row(view.at("specs"), "code", "SPEC-2");
    LAPILLI_CHECK(!missing.at("implemented").as_bool() && missing.find("status") == nullptr);
}

LAPILLI_TEST("Praeforma が未設定なら、注意を付けて Anatomia だけで作る") {
    tests::FakeUpstream upstream;
    upstream.answer("GET http://an/api/graph?project=p", "{}");
    for (const char* view : {"domains", "domain-view", "spec-links"})
        upstream.answer(std::string("GET http://an/api/projects/p/") + view, "{}");
    const clients::AnatomiaClient anatomia("http://an", upstream.transport());
    const unified::ViewRequest request{
        .label = "p", .anatomia_project = "p", .praeforma_project = "pf"};
    const auto view = unified::run_view(anatomia, std::nullopt, request, "now");
    LAPILLI_CHECK(view.has_value());
    LAPILLI_CHECK_EQ(view->at("warnings").dump(), std::string(R"(["praeforma_unconfigured"])"));
}
