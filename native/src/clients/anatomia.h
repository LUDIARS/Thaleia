// Domain: external-clients
#pragma once
// Anatomia (コード解析) から、評価と追跡に使う分だけを取り出す。解析は Thaleia では持たない
#include "clients/http_access.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace thaleia::clients {

struct GraphNode {
    std::string id; // 関数などの錨の番号
    std::string name;
    std::string path; // 宣言のあるファイル。分からなければ空
};
struct GraphEdge {
    std::string from;
    std::string to;
};
struct Graph {
    std::vector<GraphNode> nodes;
    std::vector<GraphEdge> edges;
};

struct Hotspot {
    std::string id;
    std::string path;
};

// コードと仕様の節のつながり
struct SpecLink {
    std::string from; // 錨の番号か、ファイルの絶対パス
    std::string from_name;
    std::string clause_heading;
    std::string clause_file;
    double confidence = 0;
    bool is_ratified = false;
};

// ドメイン名 → 実装の錨。届いた順を保つ
class Implementors {
public:
    struct Domain {
        std::string name;
        std::vector<std::string> anchors;
    };
    void set(std::string name, std::vector<std::string> anchors); // 同じ名前は置き換え
    [[nodiscard]] const std::vector<std::string>& of(const std::string& name) const;
    [[nodiscard]] const std::vector<Domain>& domains() const { return domains_; }

private:
    std::vector<Domain> domains_;
    std::unordered_map<std::string, std::size_t> index_;
};

struct BusinessDomain {
    std::string id;
    std::string name;
    std::vector<std::string> program_domains; // 結び付いたプログラムドメインの番号
};
struct ProgramDomain {
    std::string id;
    double misfit_count = 0;
    std::vector<std::string> business_domains;
};
// 整理の提案
struct Proposal {
    std::string id;
    std::string rule;
    std::string action;
    std::vector<std::string> targets;
    bool is_done = false;
};
struct ProgramDomainView {
    std::vector<ProgramDomain> domains;
    std::vector<Proposal> proposals;
};

// Thread-safety: thread-safe (状態を持たない)
class AnatomiaClient {
public:
    AnatomiaClient(std::string_view base_url, Transport transport);

    template <class T>
    using Answer = support::Expected<T>;
    [[nodiscard]] Answer<std::vector<std::string>> domain_names(const std::string& project) const;
    [[nodiscard]] Answer<std::vector<std::string>> screen_names(const std::string& project) const;
    [[nodiscard]] Answer<std::vector<std::string>> scene_names(const std::string& project) const;
    [[nodiscard]] Answer<std::vector<SpecLink>> spec_links(const std::string& project) const;
    [[nodiscard]] Answer<Graph> graph(const std::string& project) const;
    [[nodiscard]] Answer<Implementors> implementors(const std::string& project) const;
    [[nodiscard]] Answer<std::vector<Hotspot>> hotspots(const std::string& project) const;
    // 入口からの到達のつながりだけ
    [[nodiscard]] Answer<std::vector<GraphEdge>> entrypoint_edges(const std::string& project) const;
    [[nodiscard]] Answer<std::vector<BusinessDomain>> business_domains(
        const std::string& project) const;
    [[nodiscard]] Answer<ProgramDomainView> program_domain_view(const std::string& project) const;

private:
    [[nodiscard]] support::Expected<portus::Json> get(const std::string& path) const;
    [[nodiscard]] support::Expected<portus::Json> get_view(const std::string& project,
                                                           std::string_view view) const;

    std::string base_;
    Transport transport_;
};

} // namespace thaleia::clients
