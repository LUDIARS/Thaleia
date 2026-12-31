// Domain: evaluation
#pragma once
// 施策と評価の形。どの上流も知らない
#include "runtime/config.h"

#include <portus/json.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace thaleia::initiative {

enum class Kind : std::uint8_t { NewContent, Improvement };
[[nodiscard]] std::string_view kind_name(Kind kind); // "new-content" / "improvement"
[[nodiscard]] std::optional<Kind> kind_from(std::string_view name);

enum class Axis : std::uint8_t { Ux, Cost, AiFeasibility, Domain, Discussion };
// 集計と表示の順
inline constexpr std::array kAxes{Axis::Ux, Axis::Cost, Axis::AiFeasibility, Axis::Domain,
                                  Axis::Discussion};
[[nodiscard]] std::string_view axis_name(Axis axis);
[[nodiscard]] double weight_of(const runtime::AxisWeights& weights, Axis axis);

// Defer は見送り。改善のデグレード危険度が閾値を超えたとき
enum class Verdict : std::uint8_t { Go, Conditional, Defer, NoGo };
[[nodiscard]] std::string_view verdict_name(Verdict verdict);

// 施策の番号。URL とファイル名にそのまま使えるもの (小文字の英数字と -) だけを持てる
class InitiativeId {
public:
    [[nodiscard]] static std::optional<InitiativeId> parse(std::string_view text);
    // 読める名前 + 時刻 + 乱数 (同じ題名でも重ならない)
    [[nodiscard]] static InitiativeId make(std::string_view title, std::string_view now,
                                           std::string_view uuid);
    [[nodiscard]] const std::string& text() const { return text_; }

private:
    explicit InitiativeId(std::string text) : text_(std::move(text)) {}
    std::string text_;
};

// POST /api/initiatives の入力
struct InitiativeInput {
    std::string title;
    Kind kind = Kind::NewContent;
    std::string project;                       // Anatomia のプロジェクト
    std::string body;                          // 企画の本文 (Markdown)
    std::optional<std::string> gap_id = {};    // Discutere の議論。無ければ評価のときに起票する
    std::optional<std::string> game_id = {};   // 凡庸性で見るゲーム
    std::optional<std::string> repo_path = {}; // Augur に渡すリポの場所
};
// 保存した JSON から、評価に使う項目を読む
[[nodiscard]] InitiativeInput input_from(const portus::Json& initiative);

struct Evidence {
    std::string source; // anatomia / discutere / augur / genius / llm / thaleia
    std::string label;
    std::optional<std::string> detail;
    std::optional<portus::Json> url = {}; // 上流の画面。開く先が未設定なら null
};
using EvidenceList = std::vector<Evidence>;

// 取れなかった上流。確からしさを下げる
struct Missing {
    std::string code;
    std::string reason;
};
using MissingList = std::vector<Missing>;

struct AxisResult {
    Axis axis = Axis::Ux;
    double score = 0;      // 0〜100
    double confidence = 0; // 0〜1
    EvidenceList evidence;
    MissingList missing;
};

// I 推進 / II 条件付き / III 再考 / IV 却下
enum class Quadrant : std::uint8_t { I, II, III, IV };
[[nodiscard]] std::string_view quadrant_name(Quadrant quadrant);

struct QuadrantCounts {
    int i = 0;
    int ii = 0;
    int iii = 0;
    int iv = 0;
};

struct Utterance {
    std::string id;
    std::string content;
    std::optional<bool> agree;
    std::optional<double> score;
};

struct PersonaEvaluation {
    std::string persona_id;
    std::string display_name;
    std::vector<std::string> traits;
    double feasibility = 0;      // 実現性 -1〜+1
    double experience_value = 0; // 体験価値 -1〜+1
    Quadrant quadrant = Quadrant::I;
    double opinion = 0; // 内部スコアの内訳。どれも 0〜1
    double consensus = 0;
    double trait_fit = 0;
    double internal = 0;  // 0〜100
    double threshold = 0; // この人の合格の線
    bool is_pass = false;
    std::vector<Utterance> utterances;
};

struct DiscussionDetail {
    std::string gap_id;
    std::vector<PersonaEvaluation> personas = {};
    QuadrantCounts quadrant_counts = {};
    double majority_bonus = 0;
    double top_opponent_penalty = 0;
    std::vector<std::string> top_opponents = {};
};

struct PatternMatch {
    std::string source; // ludus / discutere
    std::string pattern;
    double similarity = 0;
};

struct BanalityResult {
    double banality = 0; // 0〜1
    double penalty = 0;  // 総合から引く点
    std::vector<PatternMatch> matches = {};
    MissingList missing;
};

struct RepayItem {
    std::string kind; // test / refactoring
    std::string label;
    std::string detail;
};

struct DegradeRisk {
    double risk = 0; // 0〜1
    double fan_in = 0;
    double hotspot = 0;
    double regression_coverage = 0;
    double layer_mismatch = 0;
    std::vector<std::string> required_checks;
    std::vector<RepayItem> repay_first;
    MissingList missing;
};

// 評価 1 回分
struct Evaluation {
    std::string initiative_id;
    std::string title;
    Kind kind = Kind::NewContent;
    std::string project;
    std::string evaluated_at;
    std::vector<AxisResult> axes;
    std::optional<DiscussionDetail> discussion;
    std::optional<BanalityResult> banality;
    std::optional<DegradeRisk> degrade;
    double total = 0;
    Verdict verdict = Verdict::NoGo;
    double confidence = 0;
    std::vector<std::string> reasons;
    std::vector<std::string> conditions;
    runtime::AxisWeights weights;
};

// 保存と応答の JSON。項目の並びも Node 版と同じ
[[nodiscard]] portus::Json weights_json(const runtime::AxisWeights& weights);
[[nodiscard]] portus::Json evaluation_json(const Evaluation& evaluation);

// 前回との差。previous と latest は保存した評価の JSON で、無ければ null
[[nodiscard]] portus::Json evaluation_diff(const portus::Json& previous,
                                           const portus::Json& latest);

} // namespace thaleia::initiative
