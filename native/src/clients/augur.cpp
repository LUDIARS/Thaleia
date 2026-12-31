// Domain: external-clients
#include "clients/augur.h"

#include "support/json_shape.h"

#include <lapilli/process.hpp>

#include <portus/json.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>
#include <portus/web/text/coerce.hpp>

#include <chrono>
#include <cstddef>
#include <string_view>
#include <utility>

namespace thaleia::clients {
namespace {

using portus::Json;
using support::Expected;
using support::ShapeReader;
using support::text_or;

constexpr const char* kUnavailable = "AugurUnavailableError";
constexpr const char* kBrokenShape = "TypeError";

bool is_script(std::string_view bin) {
    const std::string lower = portus::to_lower(bin);
    return lower.ends_with(".mjs") || lower.ends_with(".cjs") || lower.ends_with(".js");
}

Expected<Json> parse(const Expected<std::string>& output) {
    constexpr std::size_t kMaxDepth = 512;
    if (!output) return support::Unexpected(output.error());
    try {
        return Json::parse(*output, kMaxDepth);
    } catch (const portus::JsonError&) {
        return support::failure(kUnavailable);
    }
}

} // namespace

AugurRunner augur_command(std::string bin, support::CancelFlag cancel) {
    return [bin = std::move(bin), cancel = std::move(cancel)](
               const std::vector<std::string>& arguments,
               const std::string& input) -> Expected<std::string> {
        lapilli::process::Spec spec;
        if (is_script(bin)) spec.argv.emplace_back("node");
        spec.argv.push_back(bin);
        spec.argv.insert(spec.argv.end(), arguments.begin(), arguments.end());
        spec.stdin_data = input;
        spec.timeout = std::chrono::minutes(1);
        spec.stderr_tail_only = true; // 手元のパスを含みうるので、読んでも使わない
        const lapilli::process::Result result = lapilli::process::run(spec, cancel.get());
        if (!result.ok()) return support::failure(kUnavailable);
        return portus::utf8_decode_lossy(result.out, false);
    };
}

AugurClient::AugurClient(AugurRunner run) : run_(std::move(run)) {}

Expected<std::vector<AugurTest>> AugurClient::tests(const std::string& repo_path) const {
    const Expected<Json> rows =
        parse(run_({"tests", "list", "--repo", repo_path, "--json"}, std::string()));
    if (!rows) return support::Unexpected(rows.error());
    ShapeReader shape;
    std::vector<AugurTest> tests;
    for (const Json& row : rows->items()) {
        AugurTest test{.is_active = text_or(shape.member(row, "status")) == "active",
                       .domains = {}};
        for (const char* layer : {"business", "program"})
            for (const Json& domain : row.at("domains").at(layer).items())
                test.domains.push_back(portus::web::js::to_string(domain));
        tests.push_back(std::move(test));
    }
    if (shape.is_broken()) return support::failure(kBrokenShape);
    return tests;
}

Expected<std::vector<RequiredStage>> AugurClient::required_stages(
    const std::string& repo_path, const std::string& title, const ChangeProfile& change) const {
    constexpr int kContractVersion = 1;
    // まだ PR が無いので候補は空で渡し、「この変更なら必ず要る検査」だけを受け取る
    const Json request =
        Json::object({{"version", kContractVersion},
                      {"repository", repo_path},
                      {"pullRequest", Json::object({{"number", 0}, {"title", title}})},
                      {"changeProfile",
                       Json::object({{"kinds", Json::array({"code"})},
                                     {"changedFiles", change.changed_files},
                                     {"changedLines", 1},
                                     {"docsOnly", false},
                                     {"touchesSpec", true},
                                     {"runtimeSurfaces", Json::array({change.runtime_surface})}})},
                      {"stages", Json::array()},
                      {"testCases", Json::array()},
                      {"stageIds", Json::array()}});
    const Expected<Json> plan = parse(run_({"review-plan", "--json"}, request.dump()));
    if (!plan) return support::Unexpected(plan.error());
    ShapeReader shape;
    std::vector<RequiredStage> stages;
    for (const Json& row : shape.member(*plan, "stages").items()) {
        if (portus::web::js::truthy(shape.member(row, "run")))
            stages.push_back({.id = text_or(row.at("id")), .reason = text_or(row.at("reason"))});
    }
    if (shape.is_broken()) return support::failure(kBrokenShape);
    return stages;
}

} // namespace thaleia::clients
