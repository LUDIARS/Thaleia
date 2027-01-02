# 施策 (`initiatives`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

企画を入れると、5 つの軸の点と、進めてよいかの判定が出ます。

開く所: `#initiatives`、メニューにある

必須パーツ:

- `initiative-list`: どの施策が進めてよいかを見比べます。
- `upstream-notice`: 点が低い訳が、つながっていないサービスにあるかを見分けます。

## 読む

### `config.get`

つながっている外のサービス。段は `read`。使うパーツ: `upstream-notice`

今の口: `GET /api/config`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `anatomia` | 真偽 | 必ず |
| `augur` | 真偽 | 必ず |
| `discutere` | 真偽 | 必ず |
| `genius` | 真偽 | 必ず |
| `ludus` | 真偽 | 必ず |

断り:

- `origin_forbidden`: Thaleia の画面から開いてください。

### `initiatives.list`

施策の一覧。新しく変わった物から。段は `read`。使うパーツ: `initiative-list`

今の口: `GET /api/initiatives`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].history` | 並び | 必ず |
| `items[].history[]` | 組 | 必ず |
| `items[].id` | 文字 | 必ず |
| `items[].kind` | `new-content` `improvement` | 必ず |
| `items[].latest` | 組 (空あり) | 必ず |
| `items[].latest.confidence` | 数 | 無い時がある |
| `items[].latest.evaluatedAt` | ISO 8601 の時刻 | 無い時がある |
| `items[].latest.total` | 数 | 無い時がある |
| `items[].latest.verdict` | `go` `conditional` `defer` `no-go` | 無い時がある |
| `items[].project` | 文字 | 必ず |
| `items[].title` | 文字 | 必ず |

1 件も無い時: 「まだ施策がありません。」

断り:

- `origin_forbidden`: Thaleia の画面から開いてください。

history は新しい 20 回分を、古い順に返す。

## 移る先

`#initiative`、`#initiative-new`
