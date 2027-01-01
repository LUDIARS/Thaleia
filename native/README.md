# Thaleia の C++ 版

Node 版 (`src/`) を置き換えるための実装。決まりと、Node 版との違いは [spec/plan/cpp-port.md](../spec/plan/cpp-port.md)。
本番は Node 版のまま。切り替えと Node 版の削除は、持ち主の返事をもらってから行う。

```sh
git submodule update --init lib/portus lib/lapilli lib/lorica
cd native
cmake --preset verify && cmake --build --preset verify && ctest --preset verify
cd .. && native/build/verify/src/thaleia-server
```

- 要るもの: CMake 3.24 以上、Ninja、OpenSSL 3、C++23 のコンパイラ (clang 19、GCC 13、MSVC)。
- preset: `ninja-dev`、`verify` (警告はエラー)、`asan-ubsan`、`tsan`。
- 設定は Node 版と同じ環境変数。`THALEIA_DATA_DIR` が無ければ、起動したフォルダの `data/` を使う。
- 書き方は AIFormat の `cpp/RULE_CODE_CPP.md`。`.clang-format`、`.clang-tidy`、`cmake/LudiarsCxxBaseline.cmake` はその写しなので、ここでは直さない。

| 場所 | 中身 |
|---|---|
| `src/support/` | 失敗の型、環境変数、並べて動かす仕事、JavaScript と同じ数の書き方と名前の並び順 |
| `src/text/` | 名前の表記ゆれと、語の重なり |
| `src/runtime/` | 起動の設定 |
| `src/store/`、`src/initiative/` | JSON のファイル、施策と評価の形と保存 |
| `src/clients/` | 上流 6 つ。通信とコマンドは差し替えられる |
| `src/llm/` | `claude` への問いと、答えの JSON の取り出し |
| `src/evaluators/`、`src/rules/`、`src/aggregate/` | 5 つの軸、種別ごとの決まり、判定 |
| `src/links/`、`src/trace/`、`src/unified/` | コードと仕様のつながり |
| `src/screens/` | 画面の HTML。`web/` の CSS と JS は実行ファイルに含める |
| `src/routes/`、`src/app/` | HTTP の経路と、`main()` |
| `tests/` | 単体テスト |
| `tools/` | 名前の並び順の見本 (`tests/support/golden/`) の作り直し |
| `parity/` | Node 版と並べて動かし、応答、保存したファイル、上流と LLM への問いを比べる (`node parity/run.mjs --native <thaleia-server>`。先にリポの直下で `npm ci`) |
| `browser/` | 本物の Chrome で画面を操作する (`node browser/run.mjs --native <thaleia-server> --chrome <Chrome>`) |
