// Domain: evaluation
#pragma once
// 施策と評価の保存
//   data/initiatives/<id>.json                      施策
//   data/initiatives/<id>/evaluations/<時刻>-….json  評価 1 回分
#include "initiative/types.h"
#include "support/expected.h"

#include <portus/json.hpp>

#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

namespace thaleia::initiative {

// Thread-safety: thread-safe。施策のファイルの読み書きは、このサービスの中では 1 つずつ行う。
// 返すのは保存した JSON そのまま (手で足した項目も残る)
class InitiativeStore {
public:
    explicit InitiativeStore(const std::filesystem::path& data_dir);

    [[nodiscard]] support::Expected<portus::Json> create(const InitiativeInput& input,
                                                         const std::string& now);
    // 無ければ null
    [[nodiscard]] support::Expected<portus::Json> find(const InitiativeId& id) const;
    // 一覧の画面と API に出す要約を、更新の新しい順に
    [[nodiscard]] support::Expected<portus::Json::Array> summaries() const;
    // 評価を新しい順に全部
    [[nodiscard]] support::Expected<portus::Json::Array> evaluations(const InitiativeId& id) const;
    // 評価を足し、施策の更新時刻と、起票した議論の番号を書き戻す
    [[nodiscard]] support::Expected<bool> save_evaluation(const InitiativeId& id,
                                                          const portus::Json& evaluation);

private:
    [[nodiscard]] std::filesystem::path file_of(const InitiativeId& id) const;
    [[nodiscard]] std::filesystem::path evaluations_of(const InitiativeId& id) const;

    std::filesystem::path root_;
    std::mutex writing_; // 施策を読んで書き戻す間
};

// 評価の推移 (古い順に、新しい方から 20 回まで)
[[nodiscard]] portus::Json::Array recent_points(const portus::Json::Array& evaluations,
                                                bool with_confidence);

} // namespace thaleia::initiative
