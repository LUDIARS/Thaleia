# 仕様とコードの見比べ (`unified`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

コードから見つけたドメインと仕様を、1 つの表で見比べます。

開く所: `#unified`、メニューにある

受け取る値 (`#unified?名前=値`): `anatomia`、`praeforma`、`label`

必須パーツ:

- `unified-pick`: 見比べるプロジェクトを決めます。
- `unified-domains`: 仕様だけの所と、コードだけの所を見つけます。
- `unified-specs`: まだ実装の無い仕様を見つけます。

## 読む

### `unified.get`

ドメインごとに、仕様とコードを並べた表。段は `read`。使うパーツ: `unified-domains`、`unified-specs`、`unified-summary`

今の口: `GET /api/unified`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `anatomiaProject` | 文字 | 必須 | `{$props.anatomia}` |
| `pfProject` | 文字 | 任意 | `{$props.praeforma}` |
| `label` | 文字 | 任意 | `{$props.label}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `domains[].domain` | 文字 | 必ず |
| `domains[].implementorCount` | 整数 | 必ず |
| `domains[].praeformaSpecs` | 並び | 必ず |
| `domains[].praeformaSpecs[].code` | 文字 | 必ず |
| `domains[].praeformaSpecs[].key` | 文字 | 必ず |
| `domains[].praeformaSpecs[].title` | 文字 | 必ず |
| `domains[].specLinks` | 並び | 必ず |
| `domains[].specLinks[].clauseFile` | 文字 | 必ず |
| `domains[].specLinks[].clauseHeading` | 文字 | 必ず |
| `domains[].status` | `covered` `spec-only` `code-only` `anatomia-only` | 必ず |
| `generatedAt` | ISO 8601 の時刻 | 必ず |
| `mode` | `integrated` `anatomia-only` | 必ず |
| `project` | 文字 | 必ず |
| `specs[].code` | 文字 (空あり) | 必ず |
| `specs[].implemented` | 真偽 | 必ず |
| `specs[].key` | 文字 | 必ず |
| `specs[].linkedDomains` | 文字の並び | 必ず |
| `specs[].linkedFunctions` | 並び | 必ず |
| `specs[].linkedFunctions[].id` | 文字 | 必ず |
| `specs[].linkedFunctions[].name` | 文字 | 必ず |
| `specs[].linkedFunctions[].path` | 文字 | 必ず |
| `specs[].source` | `praeforma` `anatomia-link` | 必ず |
| `specs[].targetDomains` | 文字の並び | 必ず |
| `specs[].title` | 文字 | 必ず |
| `summary.anatomiaSpecClauses` | 整数 | 必ず |
| `summary.codeOnlyDomains` | 整数 | 必ず |
| `summary.coveredDomains` | 整数 | 必ず |
| `summary.domains` | 整数 | 必ず |
| `summary.praeformaSpecs` | 整数 | 必ず |
| `summary.specOnlyDomains` | 整数 | 必ず |
| `summary.specs` | 整数 | 必ず |
| `warnings` | `praeforma_unconfigured`の並び | 必ず |

1 件も無い時: 「ドメインはありません。」、「仕様はありません。」

断り:

- `anatomiaProject query is required`: Anatomia のプロジェクト ID を入れてください。
- `anatomia_unconfigured`: Anatomia につながっていません。管理している人に知らせてください。
- `upstream_failed`: Anatomia か Praeforma から読めませんでした。プロジェクトの ID を確かめてください。
- `origin_forbidden`: Thaleia の画面から開いてください。

上流の 2 つのサービスに、その場で聞く。大きいプロジェクトでは時間がかかる。

## 移る先

`#unified`
