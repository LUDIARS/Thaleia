// 名前の並び順の見本を、Node 版が使う localeCompare (ICU) で作り直す
//   node native/tools/generate_collation_golden.mjs
import { writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

const parts = [
  '', 'a', 'A', 'b', 'B', 'z', 'Z', '0', '9', '10', '2', '_', '-', ' ', '.', '/', ':', '(', ')', '#', '&', '+', '~', "'", '"', '!', '?', '@', '$', '%', '*', '<', '=', '>', '[', ']', '{', '}', '|', '^', '`', ',', ';', '\\',
  'ａ', 'Ａ', '１', 'あ', 'ア', 'ｱ', 'ぁ', 'ァ', 'い', 'が', 'か', 'カ', 'ガ', 'ぱ', 'は', 'ば', 'ん', 'ン', 'ー', '・', '「', '」', '、', '。', '々', '一', '丁', '庭', '水', '種', '龍', '〜', '（', '）', '　',
];
const words = [
  'Tick ループ', '状態遷移', '収穫', '収穫 2', 'harvestCrop', 'Harvest bonus', 'harvest-bonus', 'harvest_bonus', 'HarvestBonus', 'movePlayer', 'spawnEnemy', 'operator()', 'operator==', '~Widget',
  'spec/feature/links.md', 'spec/feature/links-2.md', 'spec\\feature\\links.md', '1. 目的', '10. 目的', '2. 目的', '§4.2 コスト', 'コスト', 'こすと', 'コード', 'コウド', 'データ', 'デエタ', 'ひだまり', 'ヒダマリ', 'ﾋﾀﾞﾏﾘ', 'ヴ', 'う゛',
];
// 番号を付けて混ぜる (並べ替える前の順が偏らないように、決まった式で散らす)
const names = [...new Set([...parts.flatMap((a) => [a, `a${a}`, `${a}b`, `庭${a}x`]), ...words])]
  .map((name, index) => ({ name, key: (index * 7919) % 10007 })).sort((a, b) => a.key - b.key).map(({ name }) => name);
const groups = [];
for (const name of [...names].sort((a, b) => a.localeCompare(b, 'en') || (a < b ? -1 : 1))) {
  const last = groups.at(-1);
  if (last && last[0].localeCompare(name, 'en') === 0) last.push(name);
  else groups.push([name]);
}
// 1 行が、見分けの付かない組。上の行ほど前に来る
writeFileSync(fileURLToPath(new URL('../tests/support/golden/collation.json', import.meta.url)), `[\n${groups.map((group) => JSON.stringify(group)).join(',\n')}\n]\n`);
