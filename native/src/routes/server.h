// Domain: http-api
#pragma once
// HTTP の入口。経路の表と、ほかのサイトからの要求の断り方を決める
//   待ち受けは同じ端末だけ。Origin の付いた要求は、このサービス自身の画面からだけ受ける
#include "routes/services.h"

#include <portus/http.hpp>
#include <portus/log.hpp>

namespace thaleia::routes {

[[nodiscard]] portus::HttpServerOptions http_options(Services& services, const portus::Logger& log);

} // namespace thaleia::routes
