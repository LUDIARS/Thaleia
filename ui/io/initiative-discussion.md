# 議論 (`initiative-discussion`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#initiative-discussion`

受け取る値 (`#initiative-discussion?名前=値`): `id`

必須パーツ:

- `persona-map`: 賛成と反対が、どちらに寄っているかを見ます。
- `persona-list`: だれが何を言って反対したかを読みます。

## 読む

### `initiatives.get`

施策 1 件と、いちばん新しい採点、前回との差。段は `read`。使うパーツ: `initiative-head`、`persona-list`、`persona-map`

今の口: `GET /api/initiatives/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 文字、128 文字まで | 必須 | `{$props.id}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `evaluation.discussion` | 組 (空あり) | 無い時がある |
| `evaluation.discussion.gapId` | 文字 | 無い時がある |
| `evaluation.discussion.personas` | 並び | 無い時がある |
| `evaluation.discussion.personas[].breakdown.consensus` | 数 | 無い時がある |
| `evaluation.discussion.personas[].breakdown.opinion` | 数 | 無い時がある |
| `evaluation.discussion.personas[].breakdown.traitFit` | 数 | 無い時がある |
| `evaluation.discussion.personas[].displayName` | 文字 | 無い時がある |
| `evaluation.discussion.personas[].experienceValue` | 数 | 無い時がある |
| `evaluation.discussion.personas[].feasibility` | 数 | 無い時がある |
| `evaluation.discussion.personas[].internal` | 数 | 無い時がある |
| `evaluation.discussion.personas[].pass` | 真偽 | 無い時がある |
| `evaluation.discussion.personas[].personaId` | 文字 | 無い時がある |
| `evaluation.discussion.personas[].quadrant` | `I` `II` `III` `IV` | 無い時がある |
| `evaluation.discussion.personas[].threshold` | 数 | 無い時がある |
| `evaluation.discussion.personas[].traits` | 文字の並び | 無い時がある |
| `evaluation.discussion.personas[].utterances[].agree` | 真偽 (空あり) | 無い時がある |
| `evaluation.discussion.personas[].utterances[].content` | 文字 | 無い時がある |
| `evaluation.discussion.personas[].utterances[].id` | 文字 | 無い時がある |
| `evaluation.discussion.personas[].utterances[].score` | 数 (空あり) | 無い時がある |
| `evaluation.discussion.quadrantCounts.I` | 整数 | 無い時がある |
| `evaluation.discussion.quadrantCounts.II` | 整数 | 無い時がある |
| `evaluation.discussion.quadrantCounts.III` | 整数 | 無い時がある |
| `evaluation.discussion.quadrantCounts.IV` | 整数 | 無い時がある |
| `initiative.id` | 文字 | 必ず |
| `initiative.kind` | `new-content` `improvement` | 必ず |
| `initiative.project` | 文字 | 必ず |
| `initiative.repoPath` | 文字 (空あり) | 必ず |
| `initiative.title` | 文字 | 必ず |

1 件も無い時: 「議論した人がいません。」、「発言はありません。」

断り:

- `initiative_not_found`: この施策は見つかりません。一覧から選び直してください。
- `origin_forbidden`: Thaleia の画面から開いてください。

history は新しい 20 回分を、古い順に返す。

## 移る先

`#initiative`、`#initiative-discussion`、`#initiative-evidence`、`#initiative-risk`、`#initiatives`
