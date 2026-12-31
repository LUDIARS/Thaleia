// Domain: external-clients
#pragma once
// 上流への 1 往復。止まった上流のために、評価を待たせ続けない
#include "support/cancel_flag.h"
#include "support/expected.h"

#include <portus/http_message.hpp>
#include <portus/json.hpp>

#include <functional>
#include <string>
#include <string_view>

namespace thaleia::clients {

struct HttpCall {
    std::string method = "GET";
    std::string url;
    portus::HeaderList headers = {{"accept", "application/json"}};
    std::string body = {};
};
struct HttpAnswer {
    int status = 0;
    std::string body;
    [[nodiscard]] bool ok() const { return status >= 200 && status < 300; }
};
// 失敗の名前は、つながらないときが TypeError、時間切れが TimeoutError (Node の fetch と同じ)。
// テストでは差し替える
using Transport = std::function<support::Expected<HttpAnswer>(const HttpCall&)>;

// 本物の通信。1 往復 15 秒まで。転送 (3xx) には従わない
[[nodiscard]] Transport network(support::CancelFlag cancel);

// 送って、2xx の JSON を受け取る。2xx でないときの失敗は refusal の名前にする
[[nodiscard]] support::Expected<portus::Json> fetch_json(const Transport& transport,
                                                         const HttpCall& call,
                                                         std::string_view refusal);

// 終わりの / を 1 つ落とす
[[nodiscard]] std::string base_of(std::string_view url);

} // namespace thaleia::clients
