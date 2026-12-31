// Domain: service-runtime
#include "runtime/config.h"

#include <portus/text.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <string_view>

namespace thaleia::runtime {
namespace {

using support::EnvironmentLookup;

// 順に見て、最初に値の入っているもの。空白だけの値は未設定と同じ
std::optional<std::string> first_set(const EnvironmentLookup& lookup,
                                     std::initializer_list<const char*> names) {
    for (const char* name : names) {
        const std::optional<std::string> raw = lookup(name);
        const std::string_view value = raw ? portus::ecma_trim(*raw) : std::string_view();
        if (!value.empty()) return std::string(value);
    }
    return std::nullopt;
}

// 未設定、空、数でない値は nullopt
std::optional<double> number_set(const EnvironmentLookup& lookup, const char* name) {
    const std::optional<std::string> raw = lookup(name);
    if (!raw || raw->empty()) return std::nullopt;
    const std::optional<double> value = portus::js_number(*raw);
    return value && std::isfinite(*value) ? value : std::nullopt;
}

double unit_interval(const EnvironmentLookup& lookup, const char* name, double fallback) {
    const double value = number_set(lookup, name).value_or(fallback);
    return value >= 0 && value <= 1 ? value : fallback;
}

double positive(const EnvironmentLookup& lookup, const char* name, double fallback) {
    const double value = number_set(lookup, name).value_or(fallback);
    return value > 0 ? value : fallback;
}

double weight(const EnvironmentLookup& lookup, const char* name, double fallback) {
    const double value = number_set(lookup, name).value_or(fallback);
    return value >= 0 ? value : fallback;
}

// 比だけを設定させ、合計は 1 にそろえる
AxisWeights read_weights(const EnvironmentLookup& lookup) {
    const AxisWeights usual;
    AxisWeights read{
        .ux = weight(lookup, "THALEIA_WEIGHT_UX", usual.ux),
        .cost = weight(lookup, "THALEIA_WEIGHT_COST", usual.cost),
        .ai_feasibility = weight(lookup, "THALEIA_WEIGHT_AI_FEASIBILITY", usual.ai_feasibility),
        .domain = weight(lookup, "THALEIA_WEIGHT_DOMAIN", usual.domain),
        .discussion = weight(lookup, "THALEIA_WEIGHT_DISCUSSION", usual.discussion)};
    const double sum = read.ux + read.cost + read.ai_feasibility + read.domain + read.discussion;
    if (sum <= 0) return usual;
    for (double* each :
         {&read.ux, &read.cost, &read.ai_feasibility, &read.domain, &read.discussion})
        *each /= sum;
    return read;
}

} // namespace

support::Expected<Config> read_config(const EnvironmentLookup& lookup) {
    constexpr double kMaxPort = 65535;
    // Lapilli に渡す待ち時間の上限 (Node 版の setTimeout が数えられる上限と同じ)
    constexpr double kMaxTimeoutMs = 2'147'483'647;
    Config config;
    if (const std::optional<std::string> raw = lookup("THALEIA_PORT")) {
        const double port = portus::js_number(*raw).value_or(-1);
        if (port < 0 || port > kMaxPort || port != std::floor(port))
            return support::failure("THALEIA_PORT");
        config.port = static_cast<int>(port);
    }
    config.data_dir = first_set(lookup, {"THALEIA_DATA_DIR"});
    config.anatomia_url =
        first_set(lookup, {"ANATOMIA_BASE_URL", "ANATOMIA_API_URL", "ANATOMIA_URL"});
    config.discutere_url = first_set(lookup, {"DISCUTERE_BASE_URL", "DISCUTERE_URL"});
    config.discutere_user_id = first_set(lookup, {"DISCUTERE_ADMIN_USER_ID"});
    config.genius_url = first_set(lookup, {"GENIUS_BASE_URL", "GENIUS_URL"});
    config.augur_bin = first_set(lookup, {"AUGUR_BIN"});
    config.ludus_dir = first_set(lookup, {"LUDUS_REPO_DIR"});
    config.praeforma_url =
        first_set(lookup, {"PRAEFORMA_BASE_URL", "PRAEFORMA_API_URL", "PRAEFORMA_URL"});
    config.praeforma_token = lookup("PRAEFORMA_TOKEN");
    // この 3 つは、サービス自身が画面も出すので、専用の URL が無ければ API と同じ場所を使う
    config.anatomia_web_url = first_set(lookup, {"ANATOMIA_WEB_URL"});
    if (!config.anatomia_web_url) config.anatomia_web_url = config.anatomia_url;
    config.discutere_web_url = first_set(lookup, {"DISCUTERE_WEB_URL"});
    if (!config.discutere_web_url) config.discutere_web_url = config.discutere_url;
    config.genius_web_url = first_set(lookup, {"GENIUS_WEB_URL"});
    if (!config.genius_web_url) config.genius_web_url = config.genius_url;
    config.claude_command = lookup("THALEIA_CLAUDE_BIN").value_or(config.claude_command);
    config.claude_model = lookup("THALEIA_CLAUDE_MODEL").value_or(config.claude_model);
    config.claude_timeout = std::chrono::milliseconds(static_cast<std::int64_t>(
        std::min(positive(lookup, "THALEIA_CLAUDE_TIMEOUT_MS",
                          static_cast<double>(config.claude_timeout.count())),
                 kMaxTimeoutMs)));
    config.weights = read_weights(lookup);
    config.defer_threshold =
        unit_interval(lookup, "THALEIA_DEFER_THRESHOLD", config.defer_threshold);
    config.banality_k = positive(lookup, "THALEIA_BANALITY_K", config.banality_k);
    config.link_confidence_threshold = unit_interval(lookup, "THALEIA_LINK_CONFIDENCE_THRESHOLD",
                                                     config.link_confidence_threshold);
    return config;
}

} // namespace thaleia::runtime
