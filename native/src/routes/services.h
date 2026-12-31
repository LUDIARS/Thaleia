// Domain: http-api
#pragma once
// 経路が使うもの。サーバーより長く生きること
#include "clients/praeforma.h"
#include "evaluators/context.h"
#include "initiative/store.h"
#include "runtime/config.h"

#include <filesystem>
#include <optional>

namespace thaleia::routes {

struct Services {
    runtime::Config config;
    std::filesystem::path data_dir;
    evaluators::Upstreams upstreams;
    std::optional<clients::PraeformaClient> praeforma; // 統合ビューと、仕様からの追跡だけが使う
    initiative::InitiativeStore store{data_dir};
};

} // namespace thaleia::routes
