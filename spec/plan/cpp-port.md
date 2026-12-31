# C++ への移植

## 目的

Thaleia を Node / TypeScript から C++23 へ移す。採点、保存、API、画面で見えるものは変えない。

## 決めたこと

- 置き場所は `native/`、実行ファイルは `thaleia-server`。`src/` の Node 版は、C++ 版が本番で動くまで消さない。
- フォルダの名前は `src/` とそろえ、`spec/domains/` の範囲がそのまま当たるようにする。
- HTTP、JSON、HTML、ログは Portus、子プロセスと LLM の呼び出しは Lapilli、守りは Lorica を使う。同じものをここに作らない。
- `data/` のファイル、環境変数、ポート、API の経路と状態と JSON (項目の並びも) は変えない。
- 画面の HTML は C++ が作る。ブラウザ側は手書きの小さな JS だけ。
- 作業用の枝は `feat/cpp-native`。

## 段

| 段 | 中身 |
|---|---|
| P0 | ビルド、CI、共通の部品、起動の設定 |
| P1 | 採点の計算、上流、LLM、保存、評価の流れ |
| P2 | API と画面 |
| P3 | Node 版との見比べ、Chrome での操作 |
| P4 | 本番の切り替え、Node 版の削除 (どちらも持ち主の返事をもらってから) |

## 確かめ方

- 単体テスト (`ctest`)。Linux は clang 19 と GCC 13、ASan + UBSan、TSan。Windows は MSVC。
- `native/parity/run.mjs` が 2 つの版を並べて動かし、作り話の上流と LLM の答えを同じように渡して、応答、保存したファイル、上流と LLM への問いを比べる。
- `native/browser/run.mjs` が、登録、評価、内訳、統合ビューを Chrome で操作する。

## Node 版と変えたところ

画面:

- 一覧 (`/`) と詳細 (`/initiatives/{id}`) を別のアドレスにし、開き直せるようにする。統合ビューの条件もアドレスに載せる。
- CSS と JS は `/assets/*` で返し、画面には Content-Security-Policy を付ける。

採点:

- 長い本文を切る境目が絵文字に当たるときは、その絵文字を落とす (Node 版は半分を送る)。
- 欠損の並びは毎回同じにする (Node 版は、上流が答えた順)。
- 漢字の名前は文字コードの順に並べる (Node 版は、動かす PC の言語で変わる)。
- 使っていない上流のビュー (Anatomia の `modules`) は取りに行かない。Praeforma の仕様の対象は、一度に 8 件ずつ取る (Node 版は一度に全部)。
- Augur の計画の契約 (実行時の観察) は移さず、単体テストで確かめる。

LLM と Augur:

- モデルは役の名前か `claude-` で始まる ID だけを受ける。ほかは評価の欠損になる。
- `claude` には API の鍵を渡さず、契約のログインだけを使う。答えは 8 MiB まで。
- `AUGUR_BIN` が `.mjs`、`.js`、`.cjs` なら `node` で、ほかはそのまま起動する。

HTTP:

- `THALEIA_PORT` が読めなければ起動しない (Node 版は既定に戻す)。
- `THALEIA_DATA_DIR` が無いときの置き場所は、起動したフォルダの `data/` (Node 版はリポの `data/`)。
- 要求の本文は 8 MiB まで (413)、長さの無い本文は 411、別の名前で来た要求は 421 で断る。
- 上流の転送 (3xx) には従わない。上流の答えは 256 MiB まで、JSON の入れ子は 512 段まで。
- 止めるときは、評価の途中の上流と LLM を打ち切る。
