// Domain: http-api
#include "routes/server.h"

#include "routes/code_views.h"
#include "routes/initiatives.h"
#include "routes/pages.h"
#include "routes/reply.h"

#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <utility>

namespace thaleia::routes {
namespace {

using portus::Headers;
using portus::Json;
using portus::Reply;
using portus::RequestContext;
using portus::RequestHead;

Json health_json(const Services& services) {
    const runtime::Config& config = services.config;
    return Json::object({{"ok", true},
                         {"service", "thaleia"},
                         {"port", config.port},
                         {"anatomia", config.anatomia_url.has_value()},
                         {"discutere", config.discutere_url.has_value()},
                         {"augur", config.augur_bin.has_value()},
                         {"genius", config.genius_url.has_value()},
                         {"ludus", config.ludus_dir.has_value()},
                         {"praeforma", config.praeforma_url.has_value()},
                         // 場所そのものは、利用者の名前などを含みうるので出さない
                         {"dataDirSource", config.data_dir ? "configured" : "default"}});
}

// ブラウザが付ける Origin の判定
class OriginGate {
public:
    explicit OriginGate(int port) : port_(":" + std::to_string(port)) {}

    // Origin が無いか、このサービス自身なら真
    [[nodiscard]] bool admits(const Headers& headers) const {
        const std::string origin = headers.get("origin");
        return origin.empty() || is_own(origin);
    }
    // 受けた要求への応答に付ける見出し
    [[nodiscard]] Reply marked(Reply reply, const Headers& headers) const {
        const std::string origin = headers.get("origin");
        if (is_own(origin)) reply.headers.emplace_back("access-control-allow-origin", origin);
        reply.headers.emplace_back("vary", "Origin");
        return reply;
    }

private:
    [[nodiscard]] bool is_own(const std::string& origin) const {
        return origin == "http://localhost" + port_ || origin == "http://127.0.0.1" + port_ ||
               origin == "http://[::1]" + port_;
    }
    std::string port_;
};

Reply forbidden_reply() { return json_reply(error_json("origin_forbidden"), kForbidden); }

// 表に無い要求。OPTIONS はどのパスでも、ブラウザの下調べとして答える
Reply unmatched(const OriginGate& gate, const RequestHead& head) {
    constexpr int kNoContent = 204;
    if (!gate.admits(head.headers)) return forbidden_reply();
    if (head.method != "OPTIONS")
        return gate.marked(text_reply(kNotFound, "404 Not Found"), head.headers);
    Reply reply(kNoContent, "",
                {{"content-type", "text/plain; charset=UTF-8"},
                 {"access-control-allow-methods", "GET,POST,OPTIONS"},
                 {"access-control-allow-headers", "content-type,authorization"}});
    reply = gate.marked(std::move(reply), head.headers);
    reply.headers.back().second = "Origin, Access-Control-Request-Headers";
    return reply;
}

} // namespace

portus::HttpServerOptions http_options(Services& services, const portus::Logger& log) {
    // 評価は LLM を待って数分かかるので、その間もほかの要求に答えられる数にする
    constexpr std::size_t kWorkerThreads = 16;
    constexpr std::size_t kMaxBodyBytes = std::size_t{8} * 1024 * 1024;
    const OriginGate gate(services.config.port);

    portus::HttpServerOptions http;
    http.log = log;
    http.worker_threads = kWorkerThreads;
    http.max_body_bytes = kMaxBodyBytes;
    http.routing.strict_paths = true;
    http.routing.head_uses_get = true;
    http.allowed_hosts = {"localhost", "127.0.0.1", "[::1]"};
    http.admit = [gate](RequestContext& request) {
        return gate.admits(request.headers) ? std::nullopt : std::optional(forbidden_reply());
    };
    http.middlewares.emplace_back([gate](RequestContext& request, const portus::Next& next) {
        return gate.marked(next(), request.headers);
    });
    http.not_found = [gate](const RequestHead& head) { return unmatched(gate, head); };
    http.internal_error = [gate](const RequestHead& head) {
        return gate.marked(internal_error_reply(), head.headers);
    };
    http.body_too_large = [gate](const RequestHead& head) {
        return gate.marked(json_reply(error_json("payload_too_large"), kTooLarge), head.headers);
    };
    http.routes.emplace_back("GET", "/health", [&services](RequestContext&) {
        return json_reply(health_json(services));
    });
    for (std::vector<portus::RouteDef> group :
         {initiative_routes(services), code_view_routes(services), page_routes(services)})
        http.routes.insert(http.routes.end(), std::make_move_iterator(group.begin()),
                           std::make_move_iterator(group.end()));
    return http;
}

} // namespace thaleia::routes
