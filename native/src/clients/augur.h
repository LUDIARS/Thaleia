// Domain: external-clients
#pragma once
// Augur (テスト計画) は常駐しないので、コマンドを起こして標準出力の JSON を読む
//   tests list --repo <path> --json     登録済みのテスト
//   review-plan --json (標準入力に要求)  この変更に要る検査
#include "support/cancel_flag.h"
#include "support/expected.h"

#include <functional>
#include <string>
#include <vector>

namespace thaleia::clients {

struct AugurTest {
    bool is_active = false;
    std::vector<std::string> domains; // 業務とプログラムの両方
};
// 走らせると決まった検査
struct RequiredStage {
    std::string id;
    std::string reason;
};
struct ChangeProfile {
    double changed_files = 1;
    std::string runtime_surface; // ui / entrypoint
};

// 引数と標準入力を渡して、標準出力を受け取る。テストでは差し替える
using AugurRunner = std::function<support::Expected<std::string>(
    const std::vector<std::string>& arguments, const std::string& input)>;
// bin が .mjs / .cjs / .js なら node で、それ以外はそのまま起こす。1 回 60 秒まで
[[nodiscard]] AugurRunner augur_command(std::string bin, support::CancelFlag cancel);

// Thread-safety: thread-safe (状態を持たない)
class AugurClient {
public:
    explicit AugurClient(AugurRunner run);

    [[nodiscard]] support::Expected<std::vector<AugurTest>> tests(
        const std::string& repo_path) const;
    [[nodiscard]] support::Expected<std::vector<RequiredStage>> required_stages(
        const std::string& repo_path, const std::string& title, const ChangeProfile& change) const;

private:
    AugurRunner run_;
};

} // namespace thaleia::clients
