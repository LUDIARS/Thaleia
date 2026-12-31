// 本物の Chrome で、C++ 版の画面をひととおり操作する。失敗すれば 1 で終わる。npm の部品は要らない。
//   node native/browser/run.mjs --native <thaleia-server> --chrome <Chrome>      (Node 24 以上)
import assert from 'node:assert/strict';
import { mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, resolve } from 'node:path';
import { parseArgs } from 'node:util';
import { repoDir, startNative } from '../parity/lib/editions.mjs';
import { startUpstreams } from '../parity/lib/upstreams.mjs';
import { answers, garden } from '../parity/lib/world.mjs';
import { openPage } from './chrome.mjs';
import { runScenario } from './scenario.mjs';

const { values: args } = parseArgs({ options: { native: { type: 'string' }, chrome: { type: 'string' } } });
assert(args.native && args.chrome, '--native <thaleia-server> と --chrome <Chrome> が要ります');

const work = mkdtempSync(join(tmpdir(), 'thaleia-browser-'));
const fakes = join(repoDir, 'native', 'parity', 'fakes');
writeFileSync(join(work, 'answers.json'), JSON.stringify(answers()));
const upstreams = await startUpstreams();
upstreams.use(garden());
let edition;
let page;
try {
  // Genius だけ未設定にして、お知らせも見る
  edition = await startNative(resolve(args.native), join(work, 'data'), {
    ANATOMIA_BASE_URL: upstreams.base, DISCUTERE_BASE_URL: upstreams.base, PRAEFORMA_BASE_URL: upstreams.base,
    LUDUS_REPO_DIR: join(fakes, 'ludus'), AUGUR_BIN: join(fakes, 'tool.mjs'), THALEIA_CLAUDE_BIN: join(fakes, 'tool.mjs'), THALEIA_CLAUDE_MODEL: 'claude-demo',
    PARITY_ANSWERS: join(work, 'answers.json'), PARITY_LOG: join(work, 'tool.log'),
  });
  page = await openPage(args.chrome, edition.base, { width: 1280, height: 900 });
  await runScenario(page, edition.base);
  console.log('画面の操作は、ひととおり通った');
} finally {
  await page?.close();
  await edition?.stop();
  upstreams.stop();
  rmSync(work, { recursive: true, force: true });
}
