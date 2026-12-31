// Domain: service-runtime
#include "runtime/config.h"

#include <lapilli/test/check.hpp>

#include <chrono>
#include <cmath>
#include <map>
#include <optional>
#include <string>
#include <utility>

namespace {

using namespace thaleia;

support::Expected<runtime::Config> config_from(std::map<std::string, std::string> variables) {
    return runtime::read_config(
        [variables = std::move(variables)](const char* name) -> std::optional<std::string> {
            const auto found = variables.find(name);
            return found == variables.end() ? std::nullopt : std::optional(found->second);
        });
}

} // namespace

LAPILLI_TEST("何も設定しなければ既定値で、上流と置き場所は未設定") {
    const auto config = config_from({});
    LAPILLI_CHECK(config.has_value());
    LAPILLI_CHECK_EQ(config->port, 8890);
    LAPILLI_CHECK(!config->data_dir && !config->anatomia_url && !config->genius_web_url);
    LAPILLI_CHECK_EQ(config->claude_model, std::string("sonnet"));
    LAPILLI_CHECK(config->claude_timeout == std::chrono::minutes(2));
    LAPILLI_CHECK_EQ(config->defer_threshold, 0.7);
}

LAPILLI_TEST("空白だけの値は未設定と同じ。画面の場所は API の場所を引き継ぐ") {
    const auto config = config_from({{"THALEIA_DATA_DIR", "   "},
                                     {"ANATOMIA_BASE_URL", " "},
                                     {"ANATOMIA_URL", "http://an"},
                                     {"GENIUS_URL", "http://ge"},
                                     {"GENIUS_WEB_URL", "http://web"}});
    LAPILLI_CHECK(!config->data_dir);
    LAPILLI_CHECK_EQ(*config->anatomia_url, std::string("http://an"));
    LAPILLI_CHECK_EQ(*config->anatomia_web_url, std::string("http://an"));
    LAPILLI_CHECK_EQ(*config->genius_web_url, std::string("http://web"));
}

LAPILLI_TEST("重みは 1 つでも変えると、合計が 1 になるようにそろえる") {
    const auto config = config_from({{"THALEIA_WEIGHT_UX", "1.25"}, {"THALEIA_WEIGHT_COST", "-1"}});
    const runtime::AxisWeights& weights = config->weights;
    LAPILLI_CHECK(std::abs(weights.ux - 0.625) < 1e-9);
    LAPILLI_CHECK(std::abs(weights.cost - 0.075) < 1e-9);
    const auto zero = config_from({{"THALEIA_WEIGHT_UX", "0"},
                                   {"THALEIA_WEIGHT_COST", "0"},
                                   {"THALEIA_WEIGHT_AI_FEASIBILITY", "0"},
                                   {"THALEIA_WEIGHT_DOMAIN", "0"},
                                   {"THALEIA_WEIGHT_DISCUSSION", "0"}});
    LAPILLI_CHECK_EQ(zero->weights.ux, 0.25);
}

LAPILLI_TEST("範囲の外や数でない値は既定に戻す") {
    const auto config = config_from({{"THALEIA_DEFER_THRESHOLD", "1.5"},
                                     {"THALEIA_BANALITY_K", "0"},
                                     {"THALEIA_LINK_CONFIDENCE_THRESHOLD", "x"},
                                     {"THALEIA_CLAUDE_TIMEOUT_MS", "1e99"}});
    LAPILLI_CHECK_EQ(config->defer_threshold, 0.7);
    LAPILLI_CHECK_EQ(config->banality_k, 20.0);
    LAPILLI_CHECK_EQ(config->link_confidence_threshold, 0.7);
    LAPILLI_CHECK(config->claude_timeout == std::chrono::milliseconds(2'147'483'647));
}

LAPILLI_TEST("ポートが読めなければ起動しない") {
    for (const char* port : {"abc", "-1", "65536", "80.5"}) {
        const auto config = config_from({{"THALEIA_PORT", port}});
        LAPILLI_CHECK(!config.has_value());
        LAPILLI_CHECK_EQ(config.error().name, std::string("THALEIA_PORT"));
    }
    LAPILLI_CHECK_EQ(config_from({{"THALEIA_PORT", "0"}})->port, 0);
}
