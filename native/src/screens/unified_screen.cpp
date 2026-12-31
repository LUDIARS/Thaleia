// Domain: ux-surface
#include "screens/unified_screen.h"

#include "screens/page.h"

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

namespace thaleia::screens {
namespace {

using portus::Json;
using portus::markup::html;
using portus::markup::Html;

Html framed(const UnifiedQuery& query, const Html& out) {
    return page(
        {.title = "Thaleia Unified View",
         .heading = "Thaleia Unified View",
         .lead = {},
         .style = "/assets/unified.css"},
        html(
            R"(<form action="/unified"><div><label for="an">Anatomia project</label>)"
            R"(<input id="an" name="anatomiaProject" required placeholder="project id" value="{}"></div>)"
            R"(<div><label for="pf">Praeforma project</label>)"
            R"(<input id="pf" name="pfProject" placeholder="optional" value="{}"></div>)"
            R"(<div><label for="label">Label</label>)"
            R"(<input id="label" name="label" placeholder="optional" value="{}"></div>)"
            R"(<button>Load</button></form><div id="out">{}</div>)",
            query.anatomia_project, query.praeforma_project, query.label, out));
}

Html none() { return html(R"(<span class="muted">none</span>)"); }

std::string code_or_title(const Json& spec) {
    std::string code = shown_text(spec.at("code"));
    return code.empty() ? shown_text(spec.at("title")) : code;
}

// 先頭の limit 件を、コードの字体で並べる
Html code_list(const Json& items, const char* key, std::size_t limit) {
    Html list;
    for (std::size_t i = 0; i < std::min(items.items().size(), limit); ++i)
        list += html("{}<code>{}</code>", i == 0 ? "" : " ", shown_text(items.items()[i].at(key)));
    return list.empty() ? none() : list;
}

std::string_view status_label(std::string_view status) {
    if (status == "spec-only") return "spec only";
    if (status == "code-only") return "code only";
    return status == "anatomia-only" ? "Anatomia only" : status;
}

Html domain_row(const Json& domain) {
    constexpr std::size_t kMaxClauses = 4;
    std::string specs;
    for (const Json& spec : domain.at("praeformaSpecs").items())
        specs += (specs.empty() ? "" : ", ") + code_or_title(spec);
    const std::string& status = domain.at("status").as_string();
    return html(
        R"(<tr><td>{}</td><td><span class="pill {}">{}</span></td><td>{}</td><td>{}</td><td>{}</td></tr>)",
        shown_text(domain.at("domain")), status, status_label(status),
        shown_text(domain.at("implementorCount")), specs.empty() ? none() : html("{}", specs),
        code_list(domain.at("specLinks"), "clauseHeading", kMaxClauses));
}

Html spec_row(const Json& spec) {
    constexpr std::size_t kMaxFunctions = 5;
    std::vector<std::string> seen;
    std::string domains;
    for (const char* key : {"targetDomains", "linkedDomains"}) {
        for (const Json& domain : spec.at(key).items()) {
            if (std::ranges::find(seen, domain.as_string()) != seen.end()) continue;
            domains += (seen.empty() ? "" : ", ") + domain.as_string();
            seen.push_back(domain.as_string());
        }
    }
    const Html implemented = spec.at("implemented").as_bool()
                                 ? html(R"(<span class="pill covered">yes</span>)")
                                 : html(R"(<span class="pill spec-only">no</span>)");
    return html("<tr><td>{}</td><td>{}</td><td>{}</td><td>{}</td><td>{}</td><td>{}</td></tr>",
                shown_text(spec.at("source")), code_or_title(spec), shown_text(spec.at("title")),
                domains.empty() ? none() : html("{}", domains),
                code_list(spec.at("linkedFunctions"), "name", kMaxFunctions), implemented);
}

Html metrics(const Json& summary) {
    Html list;
    for (const auto& [label, key] :
         {std::pair("domains", "domains"), std::pair("specs", "specs"),
          std::pair("Pf specs", "praeformaSpecs"), std::pair("An clauses", "anatomiaSpecClauses"),
          std::pair("covered", "coveredDomains"), std::pair("spec only", "specOnlyDomains"),
          std::pair("code only", "codeOnlyDomains")})
        list += html(R"(<div class="metric"><span>{}</span><b>{}</b></div>)", label,
                     shown_text(summary.at(key)));
    return html(R"(<div class="summary">{}</div>)", list);
}

} // namespace

Html unified_start(const UnifiedQuery& query) {
    return framed(
        query, html(R"(<div class="empty">Anatomia project を入力して読み込んでください。</div>)"));
}

Html unified_error(const UnifiedQuery& query, std::string_view message) {
    return framed(query, html(R"(<div class="error" role="alert">{}</div>)", message));
}

Html unified_result(const UnifiedQuery& query, const Json& view) {
    Html warnings;
    for (const Json& warning : view.at("warnings").items())
        warnings += html(R"( / <span class="warn">{}</span>)", shown_text(warning));
    Html domains;
    for (const Json& domain : view.at("domains").items()) domains += domain_row(domain);
    Html specs;
    for (const Json& spec : view.at("specs").items()) specs += spec_row(spec);
    return framed(
        query,
        html(
            R"(<div class="muted">mode: <b>{}</b> / generated: {}{}</div>{}<section><h2>Domains</h2>)"
            R"(<table><thead><tr><th>Domain</th><th>Status</th><th>Functions</th><th>Praeforma specs</th>)"
            R"(<th>Anatomia spec clauses</th></tr></thead><tbody>{}</tbody></table></section>)"
            R"(<section><h2>Specs</h2><table><thead><tr><th>Source</th><th>Code / Clause</th><th>Title</th>)"
            R"(<th>Domains</th><th>Functions</th><th>Implemented</th></tr></thead><tbody>{}</tbody></table></section>)",
            shown_text(view.at("mode")), shown_text(view.at("generatedAt")), warnings,
            metrics(view.at("summary")), domains, specs));
}

} // namespace thaleia::screens
