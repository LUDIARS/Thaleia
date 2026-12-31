// Domain: traceability-links
#pragma once
// 人の書いた仕様 (Praeforma) と、コードから読み取った仕様のつながり (Anatomia) を並べた一覧
//   /api/unified と、画面 /unified が使う
#include "clients/anatomia.h"
#include "clients/praeforma.h"
#include "support/expected.h"
#include "trace/trace.h"

#include <portus/json.hpp>

#include <optional>
#include <string>
#include <vector>

namespace thaleia::unified {

struct TargetedSpec {
    clients::SpecRow spec;
    std::vector<std::string> domains; // 仕様が対象にしたドメインの名前
};

struct ViewInput {
    std::string label; // 見出しに出す名前
    std::string anatomia_project;
    std::optional<std::string> praeforma_project;
    std::vector<std::string> detected_domains = {}; // Anatomia の検出ドメイン
    trace::CodeFacts code = {};
    std::vector<clients::SpecDomain> spec_domains = {};
    std::vector<TargetedSpec> specs = {};
    std::vector<std::string> warnings = {};
    std::string now;
};
[[nodiscard]] portus::Json build_view(const ViewInput& input);

struct ViewRequest {
    std::string label;
    std::string anatomia_project;
    std::optional<std::string> praeforma_project;
};
// praeforma が無いのに Praeforma のプロジェクトを指定されたら、注意を付けて Anatomia だけで作る
[[nodiscard]] support::Expected<portus::Json> run_view(
    const clients::AnatomiaClient& anatomia,
    const std::optional<clients::PraeformaClient>& praeforma, const ViewRequest& request,
    std::string now);

} // namespace thaleia::unified
