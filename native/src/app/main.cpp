// Domain: service-runtime
// thaleia-server: Thaleia の C++ 版。リポの直下を作業フォルダにして起動する。設定は環境変数だけ
#include "llm/claude.h"
#include "routes/server.h"
#include "routes/services.h"
#include "runtime/config.h"
#include "support/environment.h"

#include <lapilli/fs.hpp>

#include <portus/event_loop.hpp>
#include <portus/log.hpp>
#include <portus/stop_signal.hpp>

#include <atomic>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace {

using namespace thaleia;

evaluators::Upstreams upstreams_of(const runtime::Config& config,
                                   const clients::Transport& transport,
                                   const support::CancelFlag& cancel) {
    evaluators::Upstreams upstreams;
    if (config.anatomia_url) upstreams.anatomia.emplace(*config.anatomia_url, transport);
    if (config.discutere_url)
        upstreams.discutere.emplace(*config.discutere_url, config.discutere_user_id, transport);
    if (config.augur_bin)
        upstreams.augur.emplace(clients::augur_command(*config.augur_bin, cancel));
    if (config.genius_url) upstreams.genius.emplace(*config.genius_url, transport);
    if (config.ludus_dir) upstreams.ludus_dir = lapilli::fs::from_utf8(*config.ludus_dir);
    upstreams.ask = llm::ask_claude({.command = config.claude_command,
                                     .model = config.claude_model,
                                     .timeout = config.claude_timeout},
                                    cancel);
    return upstreams;
}

routes::Services services_of(runtime::Config config, const support::CancelFlag& cancel) {
    const clients::Transport transport = clients::network(cancel);
    evaluators::Upstreams upstreams = upstreams_of(config, transport, cancel);
    std::optional<clients::PraeformaClient> praeforma;
    if (config.praeforma_url)
        praeforma.emplace(*config.praeforma_url, config.praeforma_token, transport);
    std::filesystem::path data_dir =
        config.data_dir ? lapilli::fs::from_utf8(*config.data_dir) : std::filesystem::path("data");
    return {.config = std::move(config),
            .data_dir = std::filesystem::absolute(data_dir),
            .upstreams = std::move(upstreams),
            .praeforma = std::move(praeforma)};
}

int serve(const portus::Logger& log) {
    constexpr int kDrainTimeoutMs = 5000;
    auto config = runtime::read_config(support::read_environment);
    if (!config) {
        log.error(config.error().name + " の値を読めません");
        return 1;
    }
    const auto is_stopping = std::make_shared<std::atomic<bool>>(false);
    routes::Services services = services_of(*std::move(config), is_stopping);

    portus::EventLoop loop;
    portus::HttpServer http(loop, routes::http_options(services, log));
    const portus::StopSignal stop(loop, [&](portus::StopReason reason) {
        log.info(std::string("stopping (") + portus::stop_reason_name(reason) + ")");
        *is_stopping = true; // 評価の途中の上流と LLM を打ち切る
        http.drain(kDrainTimeoutMs, [&] { loop.stop(); });
    });
    const int port = http.listen(services.config.port, "127.0.0.1");
    const evaluators::Upstreams& upstreams = services.upstreams;
    log.info("listening on http://localhost:" + std::to_string(port),
             portus::Json::object({{"anatomia", upstreams.anatomia.has_value()},
                                   {"discutere", upstreams.discutere.has_value()},
                                   {"augur", upstreams.augur.has_value()},
                                   {"genius", upstreams.genius.has_value()},
                                   {"ludus", upstreams.ludus_dir.has_value()},
                                   {"praeforma", services.praeforma.has_value()}}));
    loop.run();
    http.close();
    return 0;
}

} // namespace

int main(int argc, char** /*argv*/) {
    portus::Logger log = portus::logger_from_env("thaleia");
    portus::install_terminate_handler(log);
    if (argc > 1) {
        (void)std::fputs("usage: thaleia-server (設定は環境変数。native/README.md)\n", stderr);
        return 2;
    }
    int code = 1;
    try {
        code = serve(log);
    } catch (const std::exception& error) {
        log.error(std::string("failed: ") + error.what());
    }
    log.flush();
    return code;
}
