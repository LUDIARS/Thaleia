# 判定と点 (`initiative`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#initiative`

受け取る値 (`#initiative?名前=値`): `id`

必須パーツ:

- `initiative-verdict`: 進めてよいかと、その確からしさを見ます。
- `initiative-evaluate`: 企画を採点し、直した後にもう一度採点します。
- `axis-list`: どの軸が弱いかを見ます。
- `reason-list`: 何を直せば進められるかを知ります。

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

### `initiatives.get`

施策 1 件と、いちばん新しい採点、前回との差。段は `read`。使うパーツ: `axis-list`、`initiative-evaluate`、`initiative-head`、`initiative-verdict`、`reason-list`

今の口: `GET /api/initiatives/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 文字、128 文字まで | 必須 | `{$props.id}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `diff.axisDeltas[].axis` | `ux` `cost` `ai-feasibility` `domain` `discussion` | 無い時がある |
| `diff.axisDeltas[].delta` | 数 | 無い時がある |
| `diff.totalDelta` | 数 (空あり) | 無い時がある |
| `evaluation` | 組 (空あり) | 必ず |
| `evaluation.axes` | 並び | 無い時がある |
| `evaluation.axes[].axis` | `ux` `cost` `ai-feasibility` `domain` `discussion` | 無い時がある |
| `evaluation.axes[].confidence` | 数 | 無い時がある |
| `evaluation.axes[].missing` | 並び | 無い時がある |
| `evaluation.axes[].score` | 数 | 無い時がある |
| `evaluation.conditions` | 文字の並び | 無い時がある |
| `evaluation.confidence` | 数 | 無い時がある |
| `evaluation.evaluatedAt` | ISO 8601 の時刻 | 無い時がある |
| `evaluation.reasons` | 文字の並び | 無い時がある |
| `evaluation.total` | 数 | 無い時がある |
| `evaluation.verdict` | `go` `conditional` `defer` `no-go` | 無い時がある |
| `initiative.discutere.gapId` | 文字 | 無い時がある |
| `initiative.id` | 文字 | 必ず |
| `initiative.kind` | `new-content` `improvement` | 必ず |
| `initiative.project` | 文字 | 必ず |
| `initiative.repoPath` | 文字 (空あり) | 必ず |
| `initiative.title` | 文字 | 必ず |

1 件も無い時: 「前回の採点はありません。」

断り:

- `initiative_not_found`: この施策は見つかりません。一覧から選び直してください。
- `origin_forbidden`: Thaleia の画面から開いてください。

history は新しい 20 回分を、古い順に返す。

### `initiatives.hold`

確からしさが足りず、判定を保留と扱うかどうか。段は `read`。使うパーツ: `initiative-verdict`

**Thaleia (C++) に、まだ口が無い。** 今は HTML でだけ返す (`native/src/screens/detail_screen.cpp` の heading_panel が、確からしさと 0.5 を比べている)。宣言には大小の比べが無いので、結果の欄が要る。`initiatives.get` の答えに足してもよい。 想定する口: `GET /api/initiatives/{id}/hold`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 文字、128 文字まで | 必須 | `{$props.id}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `held` | 真偽 | 必ず |
| `limit` | 数 | 必ず |

断り:

- `initiative_not_found`: この施策は見つかりません。一覧から選び直してください。
- `origin_forbidden`: Thaleia の画面から開いてください。

## 行う

### `initiatives.evaluate`

施策を採点する。AI と外のサービスに聞くので数分かかる。段は `human`。行う前に確かめる。使うパーツ: `initiative-evaluate`

今の口: `POST /api/initiatives/{id}/evaluate`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 文字、128 文字まで | 必須 | `{$props.id}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `evaluation.total` | 数 | 必ず |

断り:

- `initiative_not_found`: この施策は見つかりません。一覧から選び直してください。
- `evaluation_failed`: 採点の途中で失敗しました。少し待ってから、もう一度押してください。
- `origin_forbidden`: Thaleia の画面から開いてください。

議論の番号が無い施策では、Discutere に新しい議論を作り、その番号を施策に残す (`native/src/evaluators/discussion/engine.cpp`)。AI の使用量も減るので、人が押す操作にした。

## 移る先

`#initiative`、`#initiative-discussion`、`#initiative-evidence`、`#initiative-risk`、`#initiatives`
