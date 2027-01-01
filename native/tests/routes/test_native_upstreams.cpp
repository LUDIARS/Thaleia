// Domain: http-api
#include "helpers/fixtures.h"

#include <lapilli/process.hpp>
#include <lapilli/test/check.hpp>

#include <fcntl.h>
#include <portus/http.hpp>
#include <portus/net.hpp>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

namespace {

using namespace std::chrono_literals;
using portus::Json;
namespace fs = std::filesystem;
namespace process = lapilli::process;

const std::string kProject = "/api/projects/synthetic/";
const std::string kGraph = "/api/graph?project=synthetic";
const std::string kTrace = "/api/trace?project=synthetic&domain=Planting";
const std::string kRepo = "/synthetic/repo";
const std::string kInput =
    R"({"title":"Native smoke","kind":"improvement","project":"synthetic","body":"Synthetic fixture only","repoPath":"/synthetic/repo"})";

const std::map<std::string, std::string> kAnatomia = {
    {kProject + "domains", R"([{"domain":"Planting","implementorCount":1}])"},
    {kProject + "domain-view", R"({"views":[{"domain":"Planting","implementors":["f1"]}]})"},
    {kProject + "entrypoint-graph", R"({"graphEdges":[]})"},
    {kProject + "hotspots", "[]"},
    {kProject + "business-domain-view", R"({"domains":[]})"},
    {kProject + "program-domain-view", R"({"layers":[],"proposals":[]})"},
    {kProject + "spec-links", "[]"},
    {kProject + "scenes", R"({"merged":[{"name":"Synthetic scene"}]})"},
    {kProject + "screens", R"({"screens":[{"name":"Synthetic screen"}]})"},
    {kGraph,
     R"({"nodes":[{"id":"f1","name":"plant","kind":"function","sourceRange":{"filePath":"/synthetic/repo/plant.cpp"}}],"edges":[]})"},
};

std::string localhost(int port) { return "http://127.0.0.1:" + std::to_string(port); }

class Anatomia {
public:
    explicit Anatomia(bool fail) : server_(loop_.loop(), options(fail)) {
        loop_.loop().dispatch_sync([&] { port_ = server_.listen(0, "127.0.0.1"); });
    }
    ~Anatomia() { server_.close(); }

    std::string url() const { return localhost(port_); }

    void check_calls(const std::set<std::string>& expected) {
        std::scoped_lock lock(guard_);
        std::multiset<std::string> paths;
        for (const auto& [path, accept] : calls_) {
            LAPILLI_CHECK_EQ(accept, std::string("application/json"));
            paths.insert(path);
        }
        LAPILLI_CHECK_EQ(paths, (std::multiset<std::string>{expected.begin(), expected.end()}));
        calls_.clear();
    }

private:
    portus::HttpServerOptions options(bool fail) {
        portus::HttpServerOptions opts;
        opts.routes.emplace_back("GET", "/{rest:*}", [this, fail](portus::RequestContext& request) {
            const std::scoped_lock lock(guard_);
            calls_.emplace_back(request.target, request.headers.get("accept"));
            const auto found = kAnatomia.find(request.target);
            return portus::json(found == kAnatomia.end() ? Json() : Json::parse(found->second),
                                fail                       ? 503
                                : found == kAnatomia.end() ? 404
                                                           : 200);
        });
        return opts;
    }

    std::mutex guard_;
    std::vector<std::pair<std::string, std::string>> calls_;
    portus::LoopThread loop_;
    portus::HttpServer server_;
    int port_ = 0;
};

void check_elf(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::array<char, 4> magic{};
    file.read(magic.data(), static_cast<std::streamsize>(magic.size()));
    LAPILLI_CHECK(file && (magic == std::array<char, 4>{'\x7f', 'E', 'L', 'F'}));
}

process::Spec command(const fs::path& folder, const std::string& mode,
                      const std::string& upstream) {
    const auto bin = folder / "bin";
    fs::create_directory(bin);
    fs::create_directory(folder / "tools");
    LAPILLI_CHECK(fs::is_empty(bin));
    for (const char* name : {"node", "nodejs", "bun", "deno"})
        LAPILLI_CHECK(!process::find_executable(name, bin.string()));
    const auto server = fs::canonical(THALEIA_TEST_SERVER);
    const auto tool = fs::canonical(THALEIA_TEST_TOOL);
    check_elf(server);
    check_elf(tool);
    process::Spec spec;
    spec.argv = {server.string()};
    spec.cwd = folder;
    spec.env_mode = process::EnvMode::replace;
    spec.env = {{"PATH", bin.string()},
                {"HOME", folder.string()},
                {"THALEIA_PORT", "0"},
                {"THALEIA_DATA_DIR", (folder / "data").string()},
                {"LOG_FORMAT", "json"},
                {"AUGUR_BIN", tool.string()},
                {"THALEIA_CLAUDE_BIN", tool.string()},
                {"THALEIA_CLAUDE_MODEL", "claude-demo"},
                {"THALEIA_TEST_TOOL_LOG", (folder / "tools").string()},
                {"THALEIA_TEST_TOOL_MODE", mode}};
    // CTest のサニタイザー設定を実サーバーと、その子の偽 CLI にも適用する。
    for (const char* name : {"ASAN_OPTIONS", "LSAN_OPTIONS", "UBSAN_OPTIONS"})
        if (const char* value = std::getenv(name)) spec.env.emplace_back(name, value);
    if (!upstream.empty()) spec.env.emplace_back("ANATOMIA_BASE_URL", upstream);
    spec.timeout = 10s;
    return spec;
}

void check_spawn(int error) {
    if (error != 0) throw std::system_error(error, std::generic_category(), "spawn test server");
}

class Child {
public:
    explicit Child(const process::Spec& spec) : log_(*spec.cwd / "server.log") {
        posix_spawn_file_actions_t actions;
        check_spawn(posix_spawn_file_actions_init(&actions));
        try {
            check_spawn(posix_spawn_file_actions_addchdir_np(&actions, spec.cwd->c_str()));
            check_spawn(posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, log_.c_str(),
                                                         O_WRONLY | O_CREAT | O_TRUNC, 0600));
            check_spawn(posix_spawn_file_actions_adddup2(&actions, STDOUT_FILENO, STDERR_FILENO));
            std::vector<std::string> environment;
            for (const auto& [name, value] : spec.env) environment.push_back(name + "=" + value);
            std::vector<char*> env;
            for (auto& item : environment) env.push_back(item.data());
            env.push_back(nullptr);
            auto binary = spec.argv.front();
            std::array<char*, 2> argv{binary.data(), nullptr};
            check_spawn(
                posix_spawn(&pid_, binary.c_str(), &actions, nullptr, argv.data(), env.data()));
        } catch (...) {
            (void)posix_spawn_file_actions_destroy(&actions);
            throw;
        }
        (void)posix_spawn_file_actions_destroy(&actions);
    }

    ~Child() {
        if (pid_ > 0) {
            (void)kill(pid_, SIGKILL);
            while (waitpid(pid_, nullptr, 0) < 0 && errno == EINTR) {}
        }
    }
    Child(const Child&) = delete;
    Child& operator=(const Child&) = delete;

    std::string url() {
        const std::string prefix = "listening on http://localhost:";
        const auto deadline = std::chrono::steady_clock::now() + 8s;
        while (std::chrono::steady_clock::now() < deadline) {
            std::ifstream file(log_);
            std::string line;
            while (std::getline(file, line)) {
                const auto at = line.find(prefix);
                if (at == std::string::npos) continue;
                const auto value = at + prefix.size();
                if (line.find('"', value) == std::string::npos) break;
                return localhost(std::stoi(line.substr(value)));
            }
            const int status = poll_exit();
            if (pid_ == 0)
                throw std::runtime_error("Thaleia quit during startup, wait status " +
                                         std::to_string(status));
            std::this_thread::sleep_for(20ms);
        }
        throw std::runtime_error("Thaleia startup timed out");
    }

    void stop() {
        LAPILLI_CHECK_EQ(kill(pid_, SIGTERM), 0);
        const auto deadline = std::chrono::steady_clock::now() + 15s;
        while (std::chrono::steady_clock::now() < deadline) {
            const int status = poll_exit();
            if (pid_ == 0) {
                LAPILLI_CHECK(WIFEXITED(status));
                LAPILLI_CHECK_EQ(WEXITSTATUS(status), 0);
                return;
            }
            std::this_thread::sleep_for(20ms);
        }
        throw std::runtime_error("Thaleia shutdown timed out");
    }

private:
    int poll_exit() {
        int status = 0;
        const auto result = waitpid(pid_, &status, WNOHANG);
        if (result == pid_) pid_ = 0;
        if (result < 0 && errno != EINTR) {
            if (errno == ECHILD) pid_ = 0;
            throw std::system_error(errno, std::generic_category(), "wait for test server");
        }
        return status;
    }

    fs::path log_;
    pid_t pid_ = -1;
};

Json http(const std::string& base, const std::string& path, int status,
          const std::string& method = "GET", const std::string& body = {}) {
    portus::FetchRequest req;
    req.method = method;
    req.body = body;
    req.headers.emplace_back("content-type", "application/json");
    req.timeout_ms = 15000;
    auto result = portus::fetch(base + path, req);
    if (result.status != status)
        throw std::runtime_error(method + " " + path + ": expected " + std::to_string(status) +
                                 ", got " + std::to_string(result.status) + " " + result.body);
    return Json::parse(result.body);
}

void check_tools(const fs::path& dir, bool fail) {
    const std::map<std::string, int> expected = {
        {"review-plan-ui", 1}, {"review-plan-entrypoint", 1},
        {"tests", 2},          {"ux", 7},
        {"domains", 7},        {"specificity", 7}};
    std::map<std::string, std::vector<long long>> starts;
    for (const auto& file : fs::directory_iterator(dir)) {
        std::ifstream input(file.path() / "call");
        std::string name;
        int status = -1;
        long long started = 0;
        LAPILLI_CHECK(static_cast<bool>(input >> name >> status >> started));
        LAPILLI_CHECK(input.get() == '\n');
        LAPILLI_CHECK(expected.contains(name));
        LAPILLI_CHECK_EQ(status, fail ? expected.at(name) : 0);
        starts[name].push_back(started);
        std::string prompt;
        std::string line;
        while (std::getline(input, line)) prompt += line + '\n';
        if (name.starts_with("review-plan-")) {
            const auto plan = Json::parse(prompt);
            LAPILLI_CHECK_EQ(plan.at("version").as_number(), 1.0);
            LAPILLI_CHECK_EQ(plan.at("repository").as_string(), kRepo);
            LAPILLI_CHECK(plan.at("changeProfile").at("runtimeSurfaces") ==
                          Json::array({name.substr(std::string("review-plan-").size())}));
        }
        if (name == "ux" && !fail) {
            LAPILLI_CHECK(prompt.contains("synthetic-stage: synthetic constraint"));
            LAPILLI_CHECK(prompt.contains("Synthetic screen"));
        }
    }
    LAPILLI_CHECK_EQ(starts.size(), expected.size());
    for (const auto& [name, _] : expected)
        LAPILLI_CHECK_EQ(starts.at(name).size(), name == "tests" ? 2u : 1u);
    const auto time = [&](const std::string& name) { return starts.at(name).front(); };
    LAPILLI_CHECK(time("review-plan-ui") < time("ux"));
    LAPILLI_CHECK(time("ux") < time("domains"));
    LAPILLI_CHECK(time("domains") < time("review-plan-entrypoint"));
    LAPILLI_CHECK(time("domains") < time("specificity"));
    // 2 系統は並行して動く。各系統で先に必要な呼び出しだけの順序を確かめる。
    auto& tests = starts.at("tests");
    std::ranges::sort(tests);
    const auto plan = time("review-plan-entrypoint");
    const auto specificity = time("specificity");
    const auto [first, last] = std::minmax(plan, specificity);
    LAPILLI_CHECK(first < tests[0] && last < tests[1]);
}

void check_regression_coverage(const Json& degrade, double coverage) {
    const auto& actual = degrade.at("breakdown").at("regressionCoverage");
    LAPILLI_CHECK(actual.is_number());
    LAPILLI_CHECK_EQ(actual.as_number(), coverage);
}

void check_augur_test_evidence(const Json& axis, const std::vector<std::string>& expected) {
    std::vector<std::string> actual;
    for (const auto& entry : axis.at("evidence").items()) {
        const auto label = entry.at("label").as_string();
        if (entry.at("source").as_string() == "augur" && label.starts_with("テスト登録の充足率 "))
            actual.push_back(label);
    }
    LAPILLI_CHECK_EQ(actual, expected);
}

enum class UpstreamCase { one_active_test, two_active_tests, failed };

void scenario(UpstreamCase upstream_case) {
    const bool fail = upstream_case == UpstreamCase::failed;
    const bool full = upstream_case == UpstreamCase::two_active_tests;
    const thaleia::tests::TemporaryFolder folder;
    Anatomia anatomia(fail);
    const auto spec = command(folder.path(),
                              fail   ? "fail"
                              : full ? "full-coverage"
                                     : "ok",
                              anatomia.url());
    Child child(spec);
    const auto base = child.url();
    LAPILLI_CHECK(http(base, "/health", 200).at("anatomia").as_bool());
    const auto item = http(base, "/api/initiatives", 201, "POST", kInput);
    http(base, "/api/initiatives", 400, "POST", "{");
    http(base, "/api/initiatives/missing", 404);
    const auto id = item.at("id").as_string();
    const auto path = "/api/initiatives/" + id;
    const auto evaluation = http(base, path + "/evaluate", 200, "POST").at("evaluation");

    std::set<std::string> endpoints;
    for (const auto& [endpoint, _] : kAnatomia) endpoints.insert(endpoint);
    anatomia.check_calls(endpoints);
    LAPILLI_CHECK_EQ(evaluation.at("total").as_number(), fail ? 50.0 : full ? 68.6 : 66.6);
    LAPILLI_CHECK_EQ(evaluation.at("axes").items().size(), 5u);
    std::set<std::string> missing;
    bool saw_ai_feasibility = false;
    for (const auto& axis : evaluation.at("axes").items()) {
        if (axis.at("axis").as_string() == "ai-feasibility") {
            LAPILLI_CHECK(!saw_ai_feasibility);
            saw_ai_feasibility = true;
            const auto errors = axis.at("missing").items();
            if (fail) {
                check_augur_test_evidence(axis, {});
                // 結果利用の根拠が無い API 応答を、成功時の検査が拒否する。
                LAPILLI_CHECK_THROWS_AS(
                    check_augur_test_evidence(axis, {"テスト登録の充足率 100%"}),
                    lapilli::test::Failure);
            } else {
                check_augur_test_evidence(
                    axis, {full ? "テスト登録の充足率 100%" : "テスト登録の充足率 50%"});
            }
            LAPILLI_CHECK_EQ(std::ranges::any_of(errors,
                                                 [](const auto& entry) {
                                                     return entry.at("code").as_string() ==
                                                            "augur_tests_unavailable";
                                                 }),
                             fail);
        }
        for (const auto& entry : axis.at("missing").items()) {
            LAPILLI_CHECK(!entry.at("reason").as_string().empty());
            missing.insert(entry.at("code").as_string());
        }
    }
    std::set<std::string> expected{"discutere_unconfigured", "genius_unconfigured"};
    if (fail) {
        expected.merge(std::set<std::string>{
            "anatomia_business_domain_view_unavailable", "anatomia_domain_view_unavailable",
            "anatomia_domains_unavailable", "anatomia_entrypoint_graph_unavailable",
            "anatomia_graph_unavailable", "anatomia_hotspots_unavailable",
            "anatomia_program_domain_view_unavailable", "anatomia_scenes_unavailable",
            "anatomia_screens_unavailable", "anatomia_spec_links_unavailable",
            "augur_review_plan_unavailable", "augur_tests_unavailable", "cost_no_target_domain",
            "domain_no_target_domain", "llm_domain_extraction_failed", "llm_specificity_failed",
            "llm_ux_rubric_failed"});
    }
    LAPILLI_CHECK(saw_ai_feasibility);
    LAPILLI_CHECK_EQ(missing, expected);
    const auto degrade = evaluation.at("degrade");
    LAPILLI_CHECK(degrade.at("requiredChecks") ==
                  (fail ? Json::array() : Json::array({"synthetic-stage"})));
    if (fail) {
        // 実際の取得失敗で返った既定値が、2 件の成功時の検査を通らないことも確かめる。
        check_regression_coverage(degrade, 0.5);
        LAPILLI_CHECK_THROWS_AS(check_regression_coverage(degrade, 1.0), lapilli::test::Failure);
        const auto errors = degrade.at("missing").items();
        for (const char* expected_code :
             {"augur_review_plan_unavailable", "augur_tests_unavailable"}) {
            LAPILLI_CHECK(std::ranges::any_of(errors, [&](const auto& entry) {
                return entry.at("code").as_string() == expected_code;
            }));
        }
    } else {
        check_regression_coverage(degrade, full ? 1.0 : 0.5);
    }
    LAPILLI_CHECK(http(base, path, 200).at("evaluation") == evaluation);
    std::size_t saved_count = 0;
    for (const auto& file :
         fs::directory_iterator(folder.path() / "data" / "initiatives" / id / "evaluations")) {
        if (file.path().extension() != ".json") continue;
        std::ifstream saved(file.path(), std::ios::binary);
        std::ostringstream bytes;
        bytes << saved.rdbuf();
        LAPILLI_CHECK(Json::parse(bytes.str()) == evaluation);
        ++saved_count;
    }
    LAPILLI_CHECK_EQ(saved_count, 1u);
    const auto trace = http(base, kTrace, fail ? 502 : 200);
    if (fail) {
        LAPILLI_CHECK_EQ(trace.at("error").as_string(), std::string("upstream_failed"));
    } else {
        LAPILLI_CHECK(trace.at("matched").as_bool());
        const auto& functions = trace.at("functions").items();
        LAPILLI_CHECK_EQ(functions.size(), 1u);
        LAPILLI_CHECK_EQ(functions.front().at("id").as_string(), std::string("f1"));
    }
    LAPILLI_CHECK(!http(base, "/api/trace", 400).at("error").as_string().empty());
    anatomia.check_calls({kGraph, kProject + "domain-view", kProject + "spec-links"});
    child.stop();
    check_tools(folder.path() / "tools", fail);
}

} // namespace

LAPILLI_TEST("ネイティブ CLI と Anatomia で評価して保存する") {
    scenario(UpstreamCase::one_active_test);
}

LAPILLI_TEST("Augur の有効テスト 2 件を両方の充足率へ反映する") {
    scenario(UpstreamCase::two_active_tests);
}

LAPILLI_TEST("上流の失敗を伝え、既定の充足率と根拠欠落を成功時の検査で拒否する") {
    scenario(UpstreamCase::failed);
}

LAPILLI_TEST("未設定とサーバーの終了コードを確かめる") {
    const thaleia::tests::TemporaryFolder folder;
    const auto spec = command(folder.path(), "absent", "");
    auto invalid_argument = spec;
    invalid_argument.argv.emplace_back("--invalid");
    LAPILLI_CHECK_EQ(process::run(invalid_argument).exit_code, 2);
    auto invalid_port = spec;
    for (auto& [key, value] : invalid_port.env)
        if (key == "THALEIA_PORT") value = "invalid";
    LAPILLI_CHECK_EQ(process::run(invalid_port).exit_code, 1);
    Child child(spec);
    const auto base = child.url();
    LAPILLI_CHECK(!http(base, "/health", 200).at("anatomia").as_bool());
    LAPILLI_CHECK_EQ(http(base, kTrace, 503).at("error").as_string(),
                     std::string("anatomia_unconfigured"));
    child.stop();
    LAPILLI_CHECK(fs::is_empty(folder.path() / "tools"));
}
