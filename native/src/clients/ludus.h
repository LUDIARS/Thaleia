// Domain: external-clients
#pragma once
// Ludus のゲーム辞書。Web サービスではないので、リポの spec/data/game-lexicon/**/*.toml を直接読む
#include "support/expected.h"

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace thaleia::clients {

struct LudusPattern {
    std::string id;
    std::string name; // name_ja、無ければ name_en、無ければ id
    std::string summary;
    std::vector<std::string> tags;
    std::vector<std::string> genres;
    std::string category; // features / genres / presets / terms
};
struct LudusLexicon {
    std::vector<LudusPattern> patterns;
    std::size_t unreadable = 0; // 読めなかったファイルの数
};

[[nodiscard]] support::Expected<LudusLexicon> load_lexicon(const std::filesystem::path& repo_dir);

// 最初の [table] より前の、key = "文字列" と key = ["a", "b"] だけを読む。relative は辞書の中のパス
[[nodiscard]] LudusPattern parse_lexicon_entry(std::string_view text, std::string_view relative);

} // namespace thaleia::clients
