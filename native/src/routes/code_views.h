// Domain: http-api
#pragma once
// コードと仕様のつながりを読む口 (/api/trace、/api/trace/spec、/api/links/worklist、/api/unified)
#include "routes/services.h"

#include <portus/http.hpp>
#include <portus/json.hpp>

#include <vector>

namespace thaleia::routes {

[[nodiscard]] std::vector<portus::RouteDef> code_view_routes(const Services& services);

// 状態と本文。失敗の本文は error_json の形
struct Answer {
    int status = 0;
    portus::Json body;
};
// 統合ビュー。API と画面が同じ答えを使う
[[nodiscard]] Answer unified_answer(const Services& services,
                                    const portus::RequestContext& request);

} // namespace thaleia::routes
