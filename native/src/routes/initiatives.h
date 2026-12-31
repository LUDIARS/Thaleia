// Domain: http-api
#pragma once
// 施策の登録、取得、評価 (/api/initiatives) と、画面が読む設定 (/api/config)
#include "initiative/types.h"
#include "routes/services.h"

#include <portus/http.hpp>
#include <portus/json.hpp>

#include <string>
#include <variant>
#include <vector>

namespace thaleia::routes {

[[nodiscard]] std::vector<portus::RouteDef> initiative_routes(Services& services);

// 登録の入力を確かめる。足りないものは埋めずに、直し方の文を返す
struct InputProblem {
    std::string hint;
};
[[nodiscard]] std::variant<initiative::InitiativeInput, InputProblem> parse_input(
    const portus::Json& body);

} // namespace thaleia::routes
