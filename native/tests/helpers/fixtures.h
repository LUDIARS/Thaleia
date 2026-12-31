// Domain: native-foundation
#pragma once
// どのテストでも使う、使い捨てのフォルダと、上流の身代わり
#include "clients/http_access.h"

#include <portus/id.hpp>
#include <portus/json.hpp>

#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace thaleia::tests {

class TemporaryFolder {
public:
    TemporaryFolder()
        : path_(std::filesystem::temp_directory_path() / ("thaleia-test-" + portus::uuidv4())) {
        std::filesystem::create_directories(path_);
    }
    ~TemporaryFolder() {
        std::error_code ignored;
        std::filesystem::remove_all(path_, ignored);
    }
    TemporaryFolder(const TemporaryFolder&) = delete;
    TemporaryFolder& operator=(const TemporaryFolder&) = delete;
    [[nodiscard]] const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
};

// "GET http://up/x" のような呼び方ごとに、決めた答えを返す。決めていないものは 404
// Thread-safety: thread-safe
class FakeUpstream {
public:
    void answer(const std::string& call, std::string body, int status = 200) {
        state_->answers[call] = {.status = status, .body = std::move(body)};
    }
    // 評価は並べて呼ぶので、記録は守る
    [[nodiscard]] clients::Transport transport() const {
        return [state = state_](
                   const clients::HttpCall& call) -> support::Expected<clients::HttpAnswer> {
            const std::scoped_lock lock(state->guard);
            state->calls.push_back(call);
            const auto found = state->answers.find(call.method + " " + call.url);
            if (found == state->answers.end())
                return clients::HttpAnswer{.status = 404, .body = {}};
            return found->second;
        };
    }
    [[nodiscard]] std::vector<clients::HttpCall> calls() const {
        const std::scoped_lock lock(state_->guard);
        return state_->calls;
    }

private:
    struct State {
        std::mutex guard;
        std::map<std::string, clients::HttpAnswer> answers;
        std::vector<clients::HttpCall> calls;
    };
    std::shared_ptr<State> state_ = std::make_shared<State>();
};

} // namespace thaleia::tests
