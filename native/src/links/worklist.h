// Domain: traceability-links
#pragma once
// 人の確認が要る、コードと仕様のつながりの一覧 (/api/links/worklist)
//   未批准か、確からしさが線より低いものを集める
#include "clients/anatomia.h"
#include "support/expected.h"

#include <portus/json.hpp>

#include <span>
#include <string>

namespace thaleia::links {

inline constexpr double kMaxWorklistItems = 300;

struct WorklistOptions {
    double confidence_threshold = 0; // 0〜1
    double max_items = kMaxWorklistItems;
};
// 未批准を先に、次に確からしさの低い順。graph で名前と場所を補う
[[nodiscard]] portus::Json build_worklist(std::span<const clients::SpecLink> links,
                                          const clients::Graph& graph,
                                          const WorklistOptions& options);

// つながりとグラフを Anatomia から取って組む
[[nodiscard]] support::Expected<portus::Json> worklist(const clients::AnatomiaClient& anatomia,
                                                       const std::string& project,
                                                       const WorklistOptions& options);

} // namespace thaleia::links
