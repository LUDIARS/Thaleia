// Domain: http-api
#include "helpers/fixtures.h"
#include "routes/server.h"
#include "routes/services.h"

#include <lapilli/fs.hpp>
#include <lapilli/test/check.hpp>

#include <portus/event_loop.hpp>
#include <portus/json.hpp>
#include <portus/log.hpp>
#include <portus/net.hpp>

#include <cstddef>
#include <string>
#include <utility>

namespace {

using namespace thaleia;
using portus::Json;

const std::string idea =
    R"({"title":" 庭 ","kind":"new-content","project":"p","body":"文","repoPath":" "})";

// 空いているポートで、本物の HTTP の口を動かす。Origin の判定は 8890 番のときのもの
class RunningService {
public:
    RunningService()
        : services_{.config = {},
                    .data_dir = folder_.path(),
                    .upstreams = {},
                    .praeforma = std::nullopt},
          http_(loop_.loop(), routes::http_options(services_, portus::Logger())) {
        services_.upstreams.ask = [](const std::string&) { return support::failure("LlmError"); };
        loop_.loop().dispatch_sync([&] { port_ = http_.listen(0); });
    }
    ~RunningService() { http_.close(); }
    RunningService(const RunningService&) = delete;
    RunningService& operator=(const RunningService&) = delete;

    [[nodiscard]] portus::FetchResponse send(const std::string& method, const std::string& path,
                                             const std::string& body = {},
                                             const std::string& origin = {}) const {
        portus::FetchRequest request;
        request.method = method;
        request.body = body;
        if (!origin.empty()) request.headers.emplace_back("origin", origin);
        return portus::fetch("http://127.0.0.1:" + std::to_string(port_) + path, request);
    }
    [[nodiscard]] const std::filesystem::path& folder() const { return folder_.path(); }

private:
    tests::TemporaryFolder folder_;
    routes::Services services_;
    portus::LoopThread loop_;
    portus::HttpServer http_;
    int port_ = 0;
};

std::string created_id(const RunningService& service) {
    return Json::parse(service.send("POST", "/api/initiatives", idea).body).at("id").as_string();
}

} // namespace

LAPILLI_TEST("登録して、評価して、一覧と画面で見る") {
    const RunningService service;
    LAPILLI_CHECK_EQ(service.send("POST", "/api/initiatives", idea).status, 201);
    const std::string id = created_id(service);
    const std::string path = "/api/initiatives/" + id;
    LAPILLI_CHECK(Json::parse(service.send("GET", path).body).at("evaluation").is_null());
    const auto evaluated = service.send("POST", path + "/evaluate");
    LAPILLI_CHECK_EQ(evaluated.status, 200);
    LAPILLI_CHECK_EQ(Json::parse(evaluated.body).at("evaluation").at("total").as_number(), 50.0);
    const Json shown = Json::parse(service.send("GET", path).body);
    LAPILLI_CHECK_EQ(shown.at("initiative").at("title").as_string(), std::string("庭"));
    LAPILLI_CHECK_EQ(shown.at("history").items().size(), std::size_t{1});
    const Json items = Json::parse(service.send("GET", "/api/initiatives").body).at("items");
    LAPILLI_CHECK_EQ(items.items().size(), std::size_t{2});
    LAPILLI_CHECK_EQ(items.items().front().at("id").as_string(), id);
    const auto page = service.send("GET", "/initiatives/" + id);
    LAPILLI_CHECK(page.body.find("庭") != std::string::npos);
    LAPILLI_CHECK(!page.headers.get("content-security-policy").empty());
}

LAPILLI_TEST("足りない入力は、直し方を付けて 400 にする") {
    const RunningService service;
    const auto refused = [&](const char* body) {
        const auto response = service.send("POST", "/api/initiatives", body);
        LAPILLI_CHECK_EQ(response.status, 400);
        return Json::parse(response.body).at("hint").as_string();
    };
    LAPILLI_CHECK_EQ(refused("{"), std::string("JSON 本文を送ってください"));
    LAPILLI_CHECK_EQ(refused("3"), std::string("本文は JSON オブジェクトです"));
    LAPILLI_CHECK_EQ(refused(R"({"title":" "})"), std::string("title は必須です"));
    LAPILLI_CHECK_EQ(refused(R"({"title":"a","kind":"x"})"),
                     std::string("kind は new-content か improvement です"));
    LAPILLI_CHECK_EQ(refused(R"({"title":"a","kind":"improvement","project":"p","body":" "})"),
                     std::string("body (企画本文) は必須です"));
}

LAPILLI_TEST("無い施策は 404、壊れたファイルは 500") {
    const RunningService service;
    LAPILLI_CHECK_EQ(service.send("GET", "/api/initiatives/none").body,
                     std::string(R"({"error":"initiative_not_found","id":"none"})"));
    for (const char* path :
         {"/api/initiatives/..%2Fx", "/initiatives/none", "/initiatives/A%20", "/x"})
        LAPILLI_CHECK_EQ(service.send("GET", path).status, 404);
    lapilli::fs::write_file_atomic(service.folder() / "initiatives" / "broken.json", "{");
    for (const char* path :
         {"/api/initiatives/broken", "/initiatives/broken", "/api/initiatives", "/"})
        LAPILLI_CHECK_EQ(service.send("GET", path).status, 500);
}

LAPILLI_TEST("ほかのサイトの画面から来た要求は断る") {
    const RunningService service;
    LAPILLI_CHECK_EQ(service.send("GET", "/health", {}, "http://localhost:8890").status, 200);
    for (const char* origin : {"http://evil.example", "http://localhost:1", "null"}) {
        LAPILLI_CHECK_EQ(service.send("GET", "/health", {}, origin).status, 403);
        LAPILLI_CHECK_EQ(service.send("POST", "/api/initiatives", idea, origin).status, 403);
        LAPILLI_CHECK_EQ(service.send("GET", "/x", {}, origin).status, 403);
    }
    LAPILLI_CHECK_EQ(Json::parse(service.send("GET", "/api/initiatives").body).dump(),
                     std::string(R"({"items":[]})"));
}

LAPILLI_TEST("大きすぎる本文は 413") {
    const RunningService service;
    const std::string big((std::size_t{8} * 1024 * 1024) + 1, ' ');
    LAPILLI_CHECK_EQ(service.send("POST", "/api/initiatives", big).status, 413);
}

LAPILLI_TEST("上流が未設定なら、つながりの口は設定のしかたを返す") {
    const RunningService service;
    for (const char* path : {"/api/trace?project=p&domain=d", "/api/links/worklist?project=p",
                             "/api/trace/spec?pfProject=a&anatomiaProject=b&spec=c",
                             "/api/unified?anatomiaProject=p"}) {
        const auto response = service.send("GET", path);
        LAPILLI_CHECK_EQ(response.status, 503);
        LAPILLI_CHECK(response.body.find("ANATOMIA_BASE_URL") != std::string::npos);
    }
    LAPILLI_CHECK_EQ(service.send("GET", "/api/trace?project=p").status, 400);
    LAPILLI_CHECK_EQ(service.send("GET", "/unified").status, 200);
    LAPILLI_CHECK_EQ(service.send("GET", "/unified?anatomiaProject=p").status, 503);
}
