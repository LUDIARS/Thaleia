# 根拠 (`initiative-evidence`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#initiative-evidence`

受け取る値 (`#initiative-evidence?名前=値`): `id`

必須パーツ:

- `evidence-list`: 点の元になった事と、読めなかった物を確かめます。

## 読む

### `initiatives.get`

施策 1 件と、いちばん新しい採点、前回との差。段は `read`。使うパーツ: `evidence-list`、`initiative-head`

今の口: `GET /api/initiatives/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 文字、128 文字まで | 必須 | `{$props.id}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `evaluation` | 組 (空あり) | 必ず |
| `evaluation.axes[].axis` | `ux` `cost` `ai-feasibility` `domain` `discussion` | 無い時がある |
| `evaluation.axes[].evidence[].detail` | 文字 | 無い時がある |
| `evaluation.axes[].evidence[].label` | 文字 | 無い時がある |
| `evaluation.axes[].evidence[].source` | `anatomia` `discutere` `augur` `genius` `llm` `thaleia` | 無い時がある |
| `evaluation.axes[].evidence[].url` | 文字 (空あり) | 無い時がある |
| `evaluation.axes[].missing` | 並び | 無い時がある |
| `evaluation.axes[].missing[].reason` | 文字 | 無い時がある |
| `evaluation.banality.missing` | 並び | 無い時がある |
| `evaluation.banality.missing[].reason` | 文字 | 無い時がある |
| `evaluation.degrade.missing` | 並び | 無い時がある |
| `evaluation.degrade.missing[].reason` | 文字 | 無い時がある |
| `initiative.id` | 文字 | 必ず |
| `initiative.kind` | `new-content` `improvement` | 必ず |
| `initiative.project` | 文字 | 必ず |
| `initiative.repoPath` | 文字 (空あり) | 必ず |
| `initiative.title` | 文字 | 必ず |

1 件も無い時: 「根拠はありません。」

断り:

- `initiative_not_found`: この施策は見つかりません。一覧から選び直してください。
- `origin_forbidden`: Thaleia の画面から開いてください。

history は新しい 20 回分を、古い順に返す。

## 移る先

`#initiative`、`#initiative-discussion`、`#initiative-evidence`、`#initiative-risk`、`#initiatives`
