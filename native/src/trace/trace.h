// Domain: traceability-links
#pragma once
// ドメインを実装する関数と、それぞれに結び付いた仕様の節 (/api/trace、/api/trace/spec)
#include "clients/anatomia.h"
#include "clients/praeforma.h"
#include "support/expected.h"

#include <portus/json.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace thaleia::trace {

inline constexpr double kMaxFunctions = 200;

// Anatomia から取った、追跡に使う材料
struct CodeFacts {
    clients::Implementors implementors;
    clients::Graph graph;
    std::vector<clients::SpecLink> links;
};
[[nodiscard]] support::Expected<CodeFacts> load_code_facts(const clients::AnatomiaClient& anatomia,
                                                           const std::string& project);

// 1 つのドメインの結果。検出ドメインに無ければ matched が false で、関数は空
struct DomainTrace {
    portus::Json json;
    bool is_matched = false;
    std::size_t functions = 0; // 返した数
    std::size_t linked = 0;    // そのうち仕様と結び付いた数
};
[[nodiscard]] DomainTrace trace_domain(const std::string& domain, const CodeFacts& facts,
                                       double max_functions);

struct SpecTarget {
    std::string code;
    std::string title;
    std::vector<std::string> domains; // 仕様が対象にしたドメインの名前
};
[[nodiscard]] portus::Json trace_spec(const SpecTarget& spec, const CodeFacts& facts,
                                      double max_functions);

// 仕様の対象の番号を、ドメインの名前にする。番号の分からないものは落とす
[[nodiscard]] std::vector<std::string> target_domain_names(
    std::span<const clients::SpecTarget> targets, std::span<const clients::SpecDomain> domains);

struct SpecRequest {
    std::string praeforma_project;
    std::string anatomia_project;
    std::string spec_code;
    double max_functions = kMaxFunctions;
};
// Praeforma に無い仕様なら nullopt
[[nodiscard]] support::Expected<std::optional<portus::Json>> run_spec_trace(
    const clients::PraeformaClient& praeforma, const clients::AnatomiaClient& anatomia,
    const SpecRequest& request);

} // namespace thaleia::trace
