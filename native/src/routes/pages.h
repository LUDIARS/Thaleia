// Domain: http-api
#pragma once
// 画面 (/、/initiatives/{id}、/unified) と、その CSS と JS
#include "routes/services.h"

#include <portus/http.hpp>

#include <vector>

namespace thaleia::routes {

[[nodiscard]] std::vector<portus::RouteDef> page_routes(const Services& services);

} // namespace thaleia::routes
