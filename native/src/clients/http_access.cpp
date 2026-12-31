// Domain: external-clients
#include "clients/http_access.h"

#include <portus/net.hpp>
#include <portus/text.hpp>

#include <cstddef>
#include <exception>
#include <utility>

namespace thaleia::clients {
namespace {

// コードグラフの全量が大きくなるので、広めに取る
constexpr std::size_t kMaxAnswerBytes = std::size_t{256} * 1024 * 1024;
constexpr std::size_t kMaxDepth = 512;
constexpr int kTimeoutMs = 15'000;

} // namespace

Transport network(support::CancelFlag cancel) {
    return [cancel = std::move(cancel)](const HttpCall& call) -> support::Expected<HttpAnswer> {
        portus::FetchRequest request;
        request.method = call.method;
        request.headers = call.headers;
        request.body = call.body;
        request.timeout_ms = kTimeoutMs;
        request.max_response_bytes = kMaxAnswerBytes;
        request.cancel = cancel;
        try {
            portus::FetchResponse response = portus::fetch(call.url, request);
            return HttpAnswer{.status = response.status, .body = std::move(response.body)};
        } catch (const portus::FetchError& error) {
            return support::failure(std::string_view(error.what()) == "timeout" ? "TimeoutError"
                                                                                : "TypeError");
        } catch (const std::exception&) { // URL として読めない、など
            return support::failure("TypeError");
        }
    };
}

support::Expected<portus::Json> fetch_json(const Transport& transport, const HttpCall& call,
                                           std::string_view refusal) {
    const support::Expected<HttpAnswer> answer = transport(call);
    if (!answer) return support::Unexpected(answer.error());
    if (!answer->ok()) return support::failure(refusal);
    try {
        return portus::Json::parse(portus::utf8_decode_lossy(answer->body), kMaxDepth);
    } catch (const portus::JsonError&) {
        return support::failure("SyntaxError");
    }
}

std::string base_of(std::string_view url) {
    if (url.ends_with('/')) url.remove_suffix(1);
    return std::string(url);
}

} // namespace thaleia::clients
