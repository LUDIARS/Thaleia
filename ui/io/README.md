# シーンごとの IN/OUT

<!-- node ui/tools/build.mjs が作る。手で直さない -->

シーンが、どの操作に何を渡し、答えのどの欄を使うか。宣言と操作の形から作る。同じ名前の `.json` は機械が読む物、`.md` は人が読む物で、中身は同じ。

| シーン | 題 | 読む | 行う | まだ口が無い物 |
|---|---|---|---|---|
| [`initiative`](initiative.md) | 判定と点 | 3 | 1 | 1 |
| [`initiative-discussion`](initiative-discussion.md) | 議論 | 1 | 0 |  |
| [`initiative-evidence`](initiative-evidence.md) | 根拠 | 1 | 0 |  |
| [`initiative-new`](initiative-new.md) | 施策を登録する | 0 | 1 |  |
| [`initiative-risk`](initiative-risk.md) | 目新しさと危なさ | 1 | 0 |  |
| [`initiatives`](initiatives.md) | 施策 | 2 | 0 |  |
| [`unified`](unified.md) | 仕様とコードの見比べ | 1 | 0 |  |
