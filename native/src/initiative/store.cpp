// Domain: evaluation
#include "initiative/store.h"

#include "store/json_file.h"

#include <lapilli/fs.hpp>

#include <portus/id.hpp>
#include <portus/text.hpp>

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <utility>

namespace thaleia::initiative {
namespace {

using portus::Json;
using support::Expected;

// 有る項目だけを写す (Node 版は、無い項目を応答に出さない)
Json picked(const Json& from, std::initializer_list<const char*> keys) {
    Json made = Json::object();
    for (const char* key : keys)
        if (const Json* value = from.find(key)) made.set(key, *value);
    return made;
}

Json object_with(const char* key, const std::optional<std::string>& value) {
    return value ? Json::object({{key, *value}}) : Json();
}

std::string trimmed_gap(const Json& owner) {
    return std::string(portus::ecma_trim(owner.at("gapId").as_string()));
}

} // namespace

InitiativeStore::InitiativeStore(const std::filesystem::path& data_dir)
    : root_(data_dir / "initiatives") {}

std::filesystem::path InitiativeStore::file_of(const InitiativeId& id) const {
    return root_ / lapilli::fs::from_utf8(id.text() + ".json");
}

std::filesystem::path InitiativeStore::evaluations_of(const InitiativeId& id) const {
    return root_ / lapilli::fs::from_utf8(id.text()) / "evaluations";
}

Expected<Json> InitiativeStore::create(const InitiativeInput& input, const std::string& now) {
    const InitiativeId id = InitiativeId::make(input.title, now, portus::uuidv4());
    Json initiative = Json::object({{"title", input.title},
                                    {"kind", kind_name(input.kind)},
                                    {"project", input.project},
                                    {"body", input.body},
                                    {"discutere", object_with("gapId", input.gap_id)},
                                    {"ludus", object_with("gameId", input.game_id)},
                                    {"repoPath", input.repo_path ? Json(*input.repo_path) : Json()},
                                    {"id", id.text()},
                                    {"createdAt", now},
                                    {"updatedAt", now}});
    const Expected<bool> written = store::write_json(file_of(id), initiative);
    if (!written) return support::Unexpected(written.error());
    return initiative;
}

Expected<Json> InitiativeStore::find(const InitiativeId& id) const {
    return store::read_json(file_of(id));
}

Expected<Json::Array> InitiativeStore::evaluations(const InitiativeId& id) const {
    const auto files = store::list_json_files(evaluations_of(id));
    if (!files) return support::Unexpected(files.error());
    Json::Array evaluations;
    for (const std::filesystem::path& file : *files) {
        Expected<Json> evaluation = store::read_json(file);
        if (!evaluation) return support::Unexpected(evaluation.error());
        if (!evaluation->is_null()) evaluations.push_back(*std::move(evaluation));
    }
    return evaluations;
}

Expected<Json::Array> InitiativeStore::summaries() const {
    const auto files = store::list_json_files(root_);
    if (!files) return support::Unexpected(files.error());
    Json::Array list;
    for (const std::filesystem::path& file : *files) {
        const Expected<Json> initiative = store::read_json(file);
        if (!initiative) return support::Unexpected(initiative.error());
        const auto id = InitiativeId::parse(initiative->at("id").as_string());
        if (!id) continue;
        const Expected<Json::Array> runs = evaluations(*id);
        if (!runs) return support::Unexpected(runs.error());
        Json summary = picked(*initiative, {"id", "title", "kind", "project", "updatedAt"});
        summary.set("latest", runs->empty() ? Json()
                                            : picked(runs->front(), {"evaluatedAt", "total",
                                                                     "verdict", "confidence"}));
        summary.set("history", recent_points(*runs, false));
        list.push_back(std::move(summary));
    }
    // 時刻はどれも同じ形なので、文字列の順が時刻の順になる
    std::ranges::stable_sort(list, [](const Json& a, const Json& b) {
        return a.at("updatedAt").as_string() > b.at("updatedAt").as_string();
    });
    return list;
}

Expected<bool> InitiativeStore::save_evaluation(const InitiativeId& id, const Json& evaluation) {
    constexpr std::size_t kSuffix = 12;
    const std::string& evaluated_at = evaluation.at("evaluatedAt").as_string();
    std::string unique = portus::uuidv4();
    std::erase(unique, '-');
    const std::string name =
        store::stamp_for_file(evaluated_at) + "-" + unique.substr(0, kSuffix) + ".json";
    const Expected<bool> added = store::write_json(evaluations_of(id) / name, evaluation);
    if (!added) return added;

    const std::scoped_lock lock(writing_);
    Expected<Json> found = find(id);
    if (!found) return support::Unexpected(found.error());
    if (found->is_null()) return true;
    Json initiative = *std::move(found);
    // 起票した議論を施策へ戻し、次の評価で同じ議論を続ける
    const std::string gap = trimmed_gap(evaluation.at("discussion"));
    if (!gap.empty() && trimmed_gap(initiative.at("discutere")).empty())
        initiative.set("discutere", Json::object({{"gapId", gap}}));
    initiative.set("updatedAt", evaluated_at);
    return store::write_json(file_of(id), initiative);
}

Json::Array recent_points(const Json::Array& evaluations, bool with_confidence) {
    constexpr std::size_t kMaxPoints = 20;
    Json::Array points;
    for (const Json& run : evaluations) {
        if (points.size() == kMaxPoints) break;
        points.push_back(with_confidence
                             ? picked(run, {"evaluatedAt", "total", "verdict", "confidence"})
                             : picked(run, {"evaluatedAt", "total", "verdict"}));
    }
    std::ranges::reverse(points);
    return points;
}

} // namespace thaleia::initiative
