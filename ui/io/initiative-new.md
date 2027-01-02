# 施策を登録する (`initiative-new`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#initiative-new`、メニューにある

必須パーツ:

- `initiative-form`: 採点する企画を入れます。

## 行う

### `initiatives.create`

施策を登録する。採点はまだしない。段は `write`。使うパーツ: `initiative-form`

今の口: `POST /api/initiatives`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `title` | 文字 | 必須 | 入力欄「題名」 |
| `kind` | `new-content` `improvement` | 必須 | 入力欄「種類」 |
| `project` | 文字 | 必須 | 入力欄「Anatomia のプロジェクト ID」 |
| `body` | 文字 | 必須 | 入力欄「企画の本文」 |
| `repoPath` | 文字 | 任意 | 入力欄「リポジトリの場所」 |
| `gapId` | 文字 | 任意 | 入力欄「Discutere の議論の番号」 |
| `gameId` | 文字 | 任意 | 入力欄「比べるゲームの番号」 |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `id` | 文字 | 必ず |

断り:

- `invalid_json`: 送った中身を読めませんでした。もう一度送ってください。
- `invalid_input`: 題名、種類、プロジェクト、本文は、どれも要ります。
- `payload_too_large`: 本文が長すぎます。8 MB までにしてください。
- `origin_forbidden`: Thaleia の画面から開いてください。

今の口は、議論の番号を `discutere.gapId`、ゲームの番号を `ludus.gameId` の中で受ける。画面の口では平らに受けて、中で入れ直す。

## 移る先

`#initiative`、`#initiatives`
