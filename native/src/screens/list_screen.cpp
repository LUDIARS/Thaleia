// Domain: ux-surface
#include "screens/list_screen.h"

#include "screens/charts.h"
#include "screens/page.h"

#include <string>
#include <utility>

namespace thaleia::screens {
namespace {

using portus::Json;
using portus::markup::html;
using portus::markup::Html;

Html card(const Json& summary) {
    const Json& latest = summary.at("latest");
    const Html verdict = latest.is_null() ? html(R"(<span class="muted">未評価</span>)")
                                          : verdict_tag(latest.at("verdict"));
    const std::string total = latest.is_null()
                                  ? std::string()
                                  : "総合 " + shown_tenth(latest.at("total")) + " / confidence " +
                                        shown_percent(latest.at("confidence"));
    return html(R"(<a class="card" href="/initiatives/{}"><b>{}</b><div class="meta">{} / {}</div>)"
                R"(<div class="meta">{} {}</div>{}</a>)",
                shown_text(summary.at("id")), shown_text(summary.at("title")),
                shown_text(summary.at("kind")), shown_text(summary.at("project")), verdict, total,
                sparkline(summary.at("history")));
}

Html create_form() {
    return html(
        R"form(<h3>新しい施策を登録</h3><form id="create" class="panel"><div class="row form-row">)form"
        R"form(<input name="title" aria-label="タイトル" placeholder="タイトル"><select name="kind" aria-label="種別">)form"
        R"form(<option value="new-content">new-content (新規制作)</option>)form"
        R"form(<option value="improvement">improvement (改善・改修)</option></select>)form"
        R"form(<input name="project" aria-label="Anatomia project id" placeholder="Anatomia project id">)form"
        R"form(<input name="repoPath" aria-label="リポジトリのパス" placeholder="リポジトリのパス (任意 / Augur 用)">)form"
        R"form(<input name="gapId" aria-label="Discutere gapId" placeholder="Discutere gapId (任意)">)form"
        R"form(<input name="gameId" aria-label="Ludus gameId" placeholder="Ludus gameId (任意)"></div>)form"
        R"form(<textarea name="body" aria-label="企画本文" placeholder="企画本文 (Markdown)"></textarea>)form"
        R"form(<div class="row after"><button>登録する</button>)form"
        R"form(<span id="createMsg" class="muted" role="status"></span></div></form>)form");
}

} // namespace

Html upstream_notice(const runtime::Config& config) {
    std::string missing;
    for (const auto& [name, is_set] : {std::pair("Anatomia", config.anatomia_url.has_value()),
                                       std::pair("Discutere", config.discutere_url.has_value()),
                                       std::pair("Augur", config.augur_bin.has_value()),
                                       std::pair("Genius", config.genius_url.has_value()),
                                       std::pair("Ludus", config.ludus_dir.has_value())}) {
        if (!is_set) missing += (missing.empty() ? "" : " / ") + std::string(name);
    }
    if (missing.empty()) return {};
    return html(
        R"(<div class="notice warn">未設定の上流: {}。 該当する軸は 0 点にせず missing として )"
        R"(confidence を下げます。</div>)",
        missing);
}

Html list_screen(const runtime::Config& config, const Json::Array& summaries) {
    Html cards;
    for (const Json& summary : summaries) cards += card(summary);
    if (summaries.empty()) cards = html(R"(<div class="muted">まだ施策がありません。</div>)");
    return initiative_page(
        html(R"({}<section><h2>施策</h2><div id="cards" class="cards">{}</div>{}</section>)",
             upstream_notice(config), cards, create_form()));
}

} // namespace thaleia::screens
