// Domain: native-foundation
#pragma once
// サービスを止めるときに立つ印。通信と子プロセスの待ちが、これを見て打ち切る
#include <atomic>
#include <memory>

namespace thaleia::support {

using CancelFlag = std::shared_ptr<const std::atomic<bool>>;

} // namespace thaleia::support
