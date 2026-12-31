// Domain: http-api
#pragma once
// Node 版 (Hono) と同じ見出しの応答
#include <portus/http.hpp>
#include <portus/json.hpp>
#include <portus/markup.hpp>

#include <string>
#include <string_view>

namespace thaleia::routes {

inline constexpr int kOk = 200;
inline constexpr int kCreated = 201;
inline constexpr int kBadRequest = 400;
inline constexpr int kForbidden = 403;
inline constexpr int kNotFound = 404;
inline constexpr int kTooLarge = 413;
inline constexpr int kInternalError = 500;
inline constexpr int kBadGateway = 502;
inline constexpr int kUnavailable = 503;

[[nodiscard]] portus::Reply json_reply(const portus::Json& data, int status = kOk);
// {"error":…,"hint":…}。hint が空なら出さない
[[nodiscard]] portus::Json error_json(std::string_view error, std::string_view hint = {});
[[nodiscard]] portus::Reply text_reply(int status, std::string_view text);
[[nodiscard]] portus::Reply internal_error_reply(); // Hono の既定の 500
[[nodiscard]] portus::Reply page_reply(const portus::markup::Html& page, int status = kOk);

// 問い合わせの最初の値を、前後の空白を除いて返す。無ければ空
[[nodiscard]] std::string query_text(const portus::RequestContext& request, std::string_view key);
// Number(値)。無いか、数でなければ NaN
[[nodiscard]] double query_number(const portus::RequestContext& request, std::string_view key);
// max の値。正の数でなければ fallback
[[nodiscard]] double query_max(const portus::RequestContext& request, double fallback);

} // namespace thaleia::routes
