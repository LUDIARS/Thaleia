// Domain: external-clients
#pragma once
// Praeforma (人の書いた仕様)。仕様からの追跡と統合ビューで使う
#include "clients/http_access.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace thaleia::clients {

struct SpecDomain {
    std::string id;
    std::string name;
};
struct SpecRow {
    std::string id;
    std::string code;
    std::string title;
    std::optional<portus::Json> status; // 無い項目は、応答にも出さない
    std::optional<portus::Json> priority;
};
struct SpecTarget {
    std::string kind;
    std::string ref_id;
};

// Thread-safety: thread-safe (状態を持たない)
class PraeformaClient {
public:
    PraeformaClient(std::string_view base_url, const std::optional<std::string>& token,
                    Transport transport);

    [[nodiscard]] support::Expected<std::vector<SpecDomain>> domains(
        const std::string& project) const;
    [[nodiscard]] support::Expected<std::vector<SpecRow>> specs(const std::string& project) const;
    [[nodiscard]] support::Expected<std::vector<SpecTarget>> spec_targets(
        const std::string& project, const std::string& spec_id) const;

private:
    [[nodiscard]] support::Expected<portus::Json> get(const std::string& project,
                                                      const std::string& path) const;

    std::string base_;
    portus::HeaderList headers_;
    Transport transport_;
};

} // namespace thaleia::clients
