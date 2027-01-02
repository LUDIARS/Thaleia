# 目新しさと危なさ (`initiative-risk`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

新しく作る物は目新しさを、直す物は壊す危なさを見ます。出ない方は、その施策では見ていません。

開く所: `#initiative-risk`

受け取る値 (`#initiative-risk?名前=値`): `id`

必須パーツ:

- `banality-view`: ほかに似た物が無いかを確かめます。
- `degrade-view`: 今ある物を壊す前に、先に片づける事を知ります。

## 読む

### `initiatives.get`

施策 1 件と、いちばん新しい採点、前回との差。段は `read`。使うパーツ: `banality-view`、`degrade-view`、`initiative-head`

今の口: `GET /api/initiatives/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 文字、128 文字まで | 必須 | `{$props.id}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `evaluation.banality` | 組 (空あり) | 無い時がある |
| `evaluation.banality.banality` | 数 | 無い時がある |
| `evaluation.banality.matches` | 並び | 無い時がある |
| `evaluation.banality.matches[].pattern` | 文字 | 無い時がある |
| `evaluation.banality.matches[].similarity` | 数 | 無い時がある |
| `evaluation.banality.matches[].source` | `ludus` `discutere` | 無い時がある |
| `evaluation.banality.method` | `token-overlap` | 無い時がある |
| `evaluation.banality.missing` | 並び | 無い時がある |
| `evaluation.banality.missing[].reason` | 文字 | 無い時がある |
| `evaluation.banality.penalty` | 数 | 無い時がある |
| `evaluation.degrade` | 組 (空あり) | 無い時がある |
| `evaluation.degrade.breakdown.fanIn` | 数 | 無い時がある |
| `evaluation.degrade.breakdown.hotspot` | 数 | 無い時がある |
| `evaluation.degrade.breakdown.layerMismatch` | 数 | 無い時がある |
| `evaluation.degrade.breakdown.regressionCoverage` | 数 | 無い時がある |
| `evaluation.degrade.missing` | 並び | 無い時がある |
| `evaluation.degrade.missing[].reason` | 文字 | 無い時がある |
| `evaluation.degrade.repayFirst[].detail` | 文字 | 無い時がある |
| `evaluation.degrade.repayFirst[].kind` | `test` `refactoring` | 無い時がある |
| `evaluation.degrade.repayFirst[].label` | 文字 | 無い時がある |
| `evaluation.degrade.requiredChecks` | 文字の並び | 無い時がある |
| `evaluation.degrade.risk` | 数 | 無い時がある |
| `initiative.id` | 文字 | 必ず |
| `initiative.kind` | `new-content` `improvement` | 必ず |
| `initiative.project` | 文字 | 必ず |
| `initiative.repoPath` | 文字 (空あり) | 必ず |
| `initiative.title` | 文字 | 必ず |

1 件も無い時: 「ありません。」

断り:

- `initiative_not_found`: この施策は見つかりません。一覧から選び直してください。
- `origin_forbidden`: Thaleia の画面から開いてください。

history は新しい 20 回分を、古い順に返す。

## 移る先

`#initiative`、`#initiative-discussion`、`#initiative-evidence`、`#initiative-risk`、`#initiatives`
