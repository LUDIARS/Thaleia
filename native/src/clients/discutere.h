// Domain: external-clients
#pragma once
// Discutere (ペルソナの議論) の集計、起票、既存のゲームのパターン
#include "clients/http_access.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace thaleia::clients {

struct DiscussedUtterance {
    std::string id;
    std::string content;
    std::optional<bool> agree;
    std::optional<double> score;
};
// ペルソナ 1 人の議論の集計
struct PersonaConsensus {
    std::string persona_id;
    std::string display_name;
    std::vector<std::string> traits;
    std::vector<DiscussedUtterance> utterances;
    double opinion_score = 0; // どちらも合計なので、1 つの議論の中でしか比べられない
    double consensus_score = 0;
};

struct NewGap {
    std::string title;
    std::string description;
    std::optional<std::string> game_id;
};

struct NamedPattern {
    std::string name;
    std::string description;
};
struct GamePatterns {
    std::string game_id;
    std::string title;
    std::vector<NamedPattern> mechanics;
    std::vector<NamedPattern> aesthetics;
};

// Thread-safety: thread-safe (状態を持たない)
class DiscutereClient {
public:
    DiscutereClient(std::string_view base_url, std::optional<std::string> user_id,
                    Transport transport);

    // まだ発言が無ければ空
    [[nodiscard]] support::Expected<std::vector<PersonaConsensus>> persona_consensus(
        const std::string& gap_id) const;
    // 議論を起票して、その番号を返す
    [[nodiscard]] support::Expected<std::string> create_gap(const NewGap& gap) const;
    [[nodiscard]] support::Expected<std::vector<GamePatterns>> game_patterns() const;

private:
    [[nodiscard]] HttpCall call(const std::string& path) const;

    std::string base_;
    std::optional<std::string> user_id_;
    Transport transport_;
};

} // namespace thaleia::clients
