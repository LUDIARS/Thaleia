// Domain: service-runtime
#pragma once
// 起動の設定。上流は未設定でも起動する。評価のときに、その上流を使う軸を欠損にする
#include "support/environment.h"
#include "support/expected.h"

#include <chrono>
#include <optional>
#include <string>

namespace thaleia::runtime {

// 総合点の重み。合計は 1
struct AxisWeights {
    double ux = 0.25;
    double cost = 0.15;
    double ai_feasibility = 0.2;
    double domain = 0.15;
    double discussion = 0.25;
};

struct Config {
    int port = 8890;
    std::optional<std::string> data_dir; // 無ければ、作業フォルダの data/
    // 上流。未設定は nullopt
    std::optional<std::string> anatomia_url;
    std::optional<std::string> discutere_url;
    std::optional<std::string> discutere_user_id; // 無ければ、同じ端末からの管理者として扱われる
    std::optional<std::string> genius_url;
    std::optional<std::string> augur_bin;
    std::optional<std::string> ludus_dir;
    std::optional<std::string> praeforma_url;
    std::optional<std::string> praeforma_token;
    // 根拠から開く先。無ければリンクを出さない
    std::optional<std::string> anatomia_web_url;
    std::optional<std::string> discutere_web_url;
    std::optional<std::string> genius_web_url;
    // LLM (claude -p)
    std::string claude_command = "claude";
    std::string claude_model = "sonnet"; // 役の名前か、モデル ID
    std::chrono::milliseconds claude_timeout{120'000};
    // 採点
    AxisWeights weights;
    double defer_threshold = 0.7;           // 見送りにする危険度
    double banality_k = 20;                 // 凡庸度 1.0 のとき総合から引く点
    double link_confidence_threshold = 0.7; // これ未満の spec-link は要レビュー
};

// 失敗するのはポートが読めないときだけ (Failure の名前は環境変数の名前)
[[nodiscard]] support::Expected<Config> read_config(const support::EnvironmentLookup& lookup);

} // namespace thaleia::runtime
