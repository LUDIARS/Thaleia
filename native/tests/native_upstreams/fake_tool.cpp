// Domain: external-clients
#include <unistd.h>

#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>

using namespace std::string_view_literals;

// NOLINTNEXTLINE(cpp-rules-C3.2): 実サーバーが起動する CLI の相手役 (§C3.2)
int main(int argc, char** argv) {
    const auto started = std::chrono::steady_clock::now().time_since_epoch().count();
    const char* log_dir = std::getenv("THALEIA_TEST_TOOL_LOG");
    const char* mode = std::getenv("THALEIA_TEST_TOOL_MODE");
    if (!log_dir) return 90;
    const auto record = std::filesystem::path{log_dir} / std::to_string(getpid());
    if (!std::filesystem::create_directory(record)) return 94;
    if (!mode || argc < 2) return 90;

    std::string input;
    std::array<char, 4096> buffer;
    while (const auto size = std::fread(buffer.data(), 1, buffer.size(), stdin)) {
        input.append(buffer.data(), size);
        if (input.size() > 1024 * 1024) return 92;
    }
    if (std::ferror(stdin)) return 92;
    std::string_view name;
    std::string_view response;
    int failure_code = 0;
    if (argc == 6 && argv[1] == "tests"sv && argv[2] == "list"sv && argv[3] == "--repo"sv &&
        argv[4] == "/synthetic/repo"sv && argv[5] == "--json"sv) {
        if (!input.empty()) return 92;
        name = "tests";
        response =
            mode == "full-coverage"sv
                ? R"([{"id":"synthetic","status":"active","domains":{"business":["Planting"],"program":[]}},{"id":"synthetic-2","status":"active","domains":{"business":["Planting"],"program":[]}}])"
                : R"([{"id":"synthetic","status":"active","domains":{"business":["Planting"],"program":[]}}])";
        failure_code = 2;
    } else if (argc == 3 && argv[1] == "review-plan"sv && argv[2] == "--json"sv) {
        if (input.contains(R"("runtimeSurfaces":["ui"])")) {
            name = "review-plan-ui";
        } else if (input.contains(R"("runtimeSurfaces":["entrypoint"])")) {
            name = "review-plan-entrypoint";
        }
        response =
            R"({"stages":[{"id":"synthetic-stage","run":true,"reason":"synthetic constraint"}],"testCases":[]})";
        failure_code = 1;
    } else if (argc == 4 && argv[1] == "-p"sv && argv[2] == "--model"sv &&
               argv[3] == "claude-demo"sv) {
        failure_code = 7;
        if (input.contains("UX レビュアー")) {
            name = "ux";
            response =
                R"({"flowConsistency":82,"learningCost":70,"existingFit":64,"intentClarity":91,"intendedAffect":"synthetic","conflicts":[]})";
        } else if (input.contains("ドメイン分割を読む")) {
            name = "domains";
            response = R"({"domains":["Planting"]})";
        } else if (input.contains("実装委託の受け手")) {
            name = "specificity";
            response =
                R"({"acceptance":0.8,"screenFlow":0.6,"dataFields":0.7,"splitPlan":["synthetic"]})";
        }
    }
    if (name.empty()) return 93;
    const int code = mode == "fail"sv ? failure_code : 0;
    std::ofstream log{record / "call"};
    log << name << ' ' << code << ' ' << started << '\n' << input;
    log.close();
    if (!log) return 94;
    if (code != 0) return code;
    std::cout << response << '\n';
}
