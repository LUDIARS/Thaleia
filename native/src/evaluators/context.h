// Domain: evaluation
#pragma once
// 評価 1 回が使う上流と設定
#include "clients/anatomia.h"
#include "clients/augur.h"
#include "clients/discutere.h"
#include "clients/genius.h"
#include "initiative/types.h"
#include "llm/claude.h"
#include "runtime/config.h"

#include <filesystem>
#include <optional>

namespace thaleia::evaluators {

// 未設定の上流は nullopt。その上流を使う軸が欠損にする
struct Upstreams {
    std::optional<clients::AnatomiaClient> anatomia;
    std::optional<clients::DiscutereClient> discutere;
    std::optional<clients::AugurClient> augur;
    std::optional<clients::GeniusClient> genius;
    std::optional<std::filesystem::path> ludus_dir;
    llm::Ask ask;
};

// 評価の間、参照先が生きていること
struct Context {
    const runtime::Config& config;
    const Upstreams& upstreams;
    const std::filesystem::path& data_dir; // ペルソナの線の上書きを読む
    const initiative::InitiativeInput& initiative;
};

} // namespace thaleia::evaluators
