// Domain: external-clients
#pragma once
// Genius (持ち主の判断カード)。過去に似た施策をどう裁いたかを引く
#include "clients/http_access.h"

#include <string>
#include <string_view>
#include <vector>

namespace thaleia::clients {

struct GeniusCard {
    std::string id;
    std::string situation;
    std::string judgment;
    std::string rationale;
};

// Thread-safety: thread-safe (状態を持たない)
class GeniusClient {
public:
    GeniusClient(std::string_view base_url, Transport transport);

    // text に近い方から 8 枚まで
    [[nodiscard]] support::Expected<std::vector<GeniusCard>> query(const std::string& text) const;

private:
    std::string base_;
    Transport transport_;
};

} // namespace thaleia::clients
