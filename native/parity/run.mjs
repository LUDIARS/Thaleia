// Node 版と C++ 版を並べて動かし、応答、保存したファイル、上流への要求、LLM と Augur への問いを比べる。
// 違いがあれば 1 で終わる
//   node native/parity/run.mjs --native <thaleia-server>      (Node 24 以上。先に npm ci)
import assert from 'node:assert/strict';
import { appendFileSync, cpSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, resolve } from 'node:path';
import { parseArgs } from 'node:util';
import { filesIn, send, settled, sortedMissing, Tally } from './lib/compare.mjs';
import { repoDir, startNative, startNode } from './lib/editions.mjs';
import { BAD_INPUT, CODE_VIEWS, ENTRANCE, IMPROVEMENT, NEW_CONTENT } from './lib/requests.mjs';
import { startUpstreams } from './lib/upstreams.mjs';
import { answers, garden, personas } from './lib/world.mjs';

const { values: args } = parseArgs({ options: { native: { type: 'string' }, 'node-args': { type: 'string' }, 'upstream-log': { type: 'string' } } });
assert(args.native, '--native <thaleia-server> が要ります');

// 応答・上流・道具の 273 × 3 件、保存比較 2 件、既存データの読込 3 件。
const expectedComparisons = 824;
const expectedJsonResponses = 254;
const tally = new Tally();
const responseTally = new Tally();
const work = mkdtempSync(join(tmpdir(), 'thaleia-parity-'));
const fakes = join(repoDir, 'native', 'parity', 'fakes');
const nativeUpstreams = await startUpstreams('native');
const nodeUpstreams = await startUpstreams('node');
const tidy = (edition, content) => settled(content, edition, edition.upstreams.base);
let comparisonId = 0;
const lateFetches = [];

/** 同じ設定で 2 つの版を起こし、body に渡す。 */
async function withEditions(name, environment, body) {
  const editions = [];
  const answersFile = join(work, name, 'answers.json');
  const begin = async (kind, startEdition) => {
    const folder = join(work, name, kind);
    mkdirSync(join(folder, 'data'), { recursive: true });
    const logFile = join(folder, 'tool.log');
    writeFileSync(logFile, '');
    const upstreams = kind === 'node' ? nodeUpstreams : nativeUpstreams;
    const settings = Object.fromEntries(Object.entries(environment).map(([key, value]) =>
      [key, typeof value === 'string' && value.startsWith(nativeUpstreams.base)
        ? upstreams.base + value.slice(nativeUpstreams.base.length) : value]));
    const edition = await startEdition(join(folder, 'data'), { ...settings, PARITY_ANSWERS: answersFile, PARITY_LOG: logFile });
    editions.push(Object.assign(edition, { kind, upstreams, logFile, ids: {} }));
  };
  try {
    await begin('node', (data, extra) => startNode(data, extra, args['node-args']?.split(' ')));
    await begin('native', (data, extra) => startNative(resolve(args.native), data, extra));
    const [node, native] = editions;
    const session = {
      node, native,
      world(world, toolAnswers) {
        nodeUpstreams.use(world);
        nativeUpstreams.use(world);
        writeFileSync(answersFile, JSON.stringify(toolAnswers));
      },
      /** 両方に送り、応答と、そのために上流と道具へ出した問いを比べる。 */
      async same(title, request, { isOrderFree = false } = {}) {
        const id = String(++comparisonId);
        const label = `${name}: ${title} (${request.method ?? 'GET'} ${request.path})`;
        const seen = [];
        for (const edition of editions) {
          const path = request.path.replace(/\{(\w+)\}/, (_, id) => edition.ids[id]);
          const { answer, calls } = await edition.upstreams.capture(id, async () => {
            if (!edition.waitForUpstreams) return send(edition, { ...request, path });
            const headers = { ...request.headers, 'x-thaleia-parity-id': id };
            const [response] = await Promise.all([
              send(edition, { ...request, path, headers }),
              edition.waitForUpstreams(id),
            ]);
            return response;
          });
          if (args['upstream-log']) {
            appendFileSync(args['upstream-log'], JSON.stringify({ id, label, edition: edition.kind, calls }) + '\n');
          }
          const body = tidy(edition, answer.body);
          const isJson = answer.headers['content-type'] === 'application/json' && body !== '';
          const parsed = isJson ? JSON.parse(body) : body;
          const comparedBody = isOrderFree ? sortedMissing(parsed) : parsed;
          seen.push({
            raw: answer,
            compared: { status: answer.status, headers: JSON.parse(tidy(edition, JSON.stringify(answer.headers))), body: comparedBody },
            // キー順を比べる。欠損と条件の順が不定な場面では、既存の配列正規化だけを適用する。
            responseText: isJson ? (isOrderFree ? JSON.stringify(comparedBody) : body) : undefined,
            // 使わないビュー (modules) は、C++ 版では取りに行かない
            upstream: calls.filter(({ call }) => !call.endsWith('/modules')).map((each) => JSON.stringify(each)).sort(),
            tools: readFileSync(edition.logFile, 'utf8').split('\n').sort(),
          });
          writeFileSync(edition.logFile, '');
        }
        const [ofNode, ofNative] = seen;
        for (const part of ['compared', 'upstream', 'tools']) tally.check(`${label} の ${part}`, ofNative[part], ofNode[part]);
        if (ofNative.responseText !== undefined || ofNode.responseText !== undefined) {
          responseTally.check(`${label} の JSON 応答文字列`, ofNative.responseText, ofNode.responseText);
        }
        return seen.map(({ raw }) => raw);
      },
      async register(id, input) {
        const made = await session.same(`登録 ${id}`, { method: 'POST', path: '/api/initiatives', headers: { 'content-type': 'application/json' }, body: JSON.stringify(input) });
        made.forEach(({ body }, index) => { editions[index].ids[id] = JSON.parse(body).id; });
      },
      evaluate: (title, id, options) => session.same(title, { method: 'POST', path: `/api/initiatives/{${id}}/evaluate` }, options),
      sameFiles(title) {
        const [ofNode, ofNative] = editions.map((edition) => filesIn(edition.dataDir)
          .map(({ name: file, content }) => `${tidy(edition, file)}\n${tidy(edition, content)}`).sort());
        tally.check(`${name}: ${title}`, ofNative, ofNode);
      },
    };
    await body(session);
  } finally {
    try {
      await Promise.all(editions.map((edition) => edition.stop()));
    } finally {
      for (const edition of editions) {
        for (const id of edition.upstreamViolations ?? []) lateFetches.push({ scenario: name, id });
      }
    }
  }
}

const everything = {
  ANATOMIA_BASE_URL: `${nativeUpstreams.base}/`, DISCUTERE_BASE_URL: nativeUpstreams.base, DISCUTERE_ADMIN_USER_ID: 'admin 1', GENIUS_URL: nativeUpstreams.base,
  PRAEFORMA_BASE_URL: nativeUpstreams.base, PRAEFORMA_TOKEN: 'dummy', AUGUR_BIN: join(fakes, 'tool.mjs'), LUDUS_REPO_DIR: join(fakes, 'ludus'),
  THALEIA_CLAUDE_BIN: join(fakes, 'tool.mjs'), THALEIA_CLAUDE_MODEL: 'claude-demo',
};

try {
  await withEditions('everything', everything, async (session) => {
    session.world(garden(), answers());
    for (const request of [...ENTRANCE, ...BAD_INPUT, ...CODE_VIEWS]) await session.same('入口', request);
    await session.register('new', NEW_CONTENT);
    await session.register('old', IMPROVEMENT);
    await session.same('評価の前', { path: '/api/initiatives/{new}' });
    await session.evaluate('起票して評価', 'new');
    await session.evaluate('改善の評価', 'old');
    // 人が書くペルソナの線。壊れたものは欠損になる
    for (const { dataDir } of [session.node, session.native]) {
      mkdirSync(join(dataDir, 'personas'));
      writeFileSync(join(dataDir, 'personas', 'mika.json'), '{"threshold": 95}');
      writeFileSync(join(dataDir, 'personas', 'ren.k.json'), '{');
      writeFileSync(join(dataDir, 'personas', 'saki.json'), '{"threshold": null}');
    }
    session.world(garden(), answers({ domains: '[]', ux: '{"flowConsistency": "たくさん", "conflicts": "なし"}', personas: '{"personas": [{"personaId":"mika","feasibility":1,"experienceValue":1,"traitFit":1}, null]}' }));
    await session.evaluate('LLM の答えが崩れている', 'new');
    await session.evaluate('LLM の答えが崩れている', 'old');
    session.world(garden(), answers({ ux: 'JSON はありません', domains: 1, specificity: '{"acceptance": [1, 2]}', personas: '{"personas": 3}', 'tests list': 1, 'review-plan': 'x' }));
    await session.evaluate('LLM と Augur が答えない', 'new');
    await session.evaluate('LLM と Augur が答えない', 'old');
    // 危険度が線を超えると見送りになる
    session.world(garden(), answers({ domains: '{"domains":["harvest"]}', 'tests list': '[]', 'review-plan': JSON.stringify({ stages: [{ id: 'spec_requirements', run: true, reason: '全部の検査' }] }) }));
    await session.evaluate('見送り', 'old');
    session.world(garden({ 'GET /api/admin/consensus/gap-1/personas': { personas: personas.slice(0, 1) } }), answers());
    await session.evaluate('1 人だけの議論', 'old');
    session.world(garden({ 'GET /api/admin/consensus/gap-1/personas': { personas: [] }, 'GET /learning/data?layer=games&limit=40&detailLimit=24': { games: [] } }), answers());
    await session.evaluate('発言がまだ無い', 'old');
    await session.evaluate('比べるゲームが無い', 'new');
    for (const id of ['new', 'old']) await session.same('評価の後', { path: `/api/initiatives/{${id}}` });
    await session.same('一覧', { path: '/api/initiatives' });
    session.sameFiles('保存したファイル');

    // Node 版が書いたデータを、C++ 版がそのまま読める
    const copied = join(work, 'copied');
    cpSync(session.node.dataDir, copied, { recursive: true });
    const reader = await startNative(resolve(args.native), copied, {});
    try {
      for (const path of ['/api/initiatives', ...Object.values(session.node.ids).map((id) => `/api/initiatives/${id}`)]) {
        const [native, node] = await Promise.all([send(reader, { path }), send(session.node, { path })]);
        tally.check(`Node 版のデータを読む: ${path}`, native, node);
      }
    } finally {
      await reader.stop();
    }
  });

  await withEditions('nothing', { THALEIA_CLAUDE_BIN: join(work, 'no-such-claude'), THALEIA_WEIGHT_UX: '3', THALEIA_WEIGHT_COST: 'x', THALEIA_DEFER_THRESHOLD: '0' }, async (session) => {
    session.world({}, answers());
    for (const request of [...ENTRANCE.slice(0, 6), ...CODE_VIEWS]) await session.same('未設定', request);
    await session.register('new', NEW_CONTENT);
    await session.register('old', { ...IMPROVEMENT, repoPath: undefined });
    await session.evaluate('何も無い', 'new');
    await session.evaluate('何も無い', 'old');
    session.sameFiles('保存したファイル');
  });

  await withEditions('refusing', { ...everything, LUDUS_REPO_DIR: join(work, 'no-such-ludus'), AUGUR_BIN: join(work, 'no-such-augur.mjs'), THALEIA_DEFER_THRESHOLD: '0.01', ANATOMIA_WEB_URL: 'javascript:alert(1)', GENIUS_WEB_URL: 'http://user:pass@localhost/', DISCUTERE_WEB_URL: 'https://discutere.example/base//' }, async (session) => {
    const isOrderFree = true;
    session.world({}, answers());
    for (const request of CODE_VIEWS) await session.same('断られる', request);
    await session.register('new', { ...NEW_CONTENT, discutere: { gapId: 'gap-1' } });
    await session.register('old', IMPROVEMENT);
    for (const id of ['new', 'old']) await session.evaluate('全部の上流が 404', id, { isOrderFree });
    const broken = Object.fromEntries(Object.keys(garden()).map((call, index) => [call, [{ raw: '{' }, { raw: 'null' }, { raw: '{"views":3,"nodes":[null],"domains":"x","personas":[null],"games":[{}],"cards":[null],"items":null}' }, { status: 500 }][index % 4]]));
    session.world(broken, answers());
    for (const request of CODE_VIEWS) await session.same('上流の答えが崩れている', request);
    for (const id of ['new', 'old']) await session.evaluate('上流の答えが崩れている', id, { isOrderFree });
    session.world(garden({ 'GET /api/projects/pf/specs/s2': { status: 500 } }), answers());
    await session.evaluate('Ludus と Augur だけが無い', 'old');
    await session.evaluate('Ludus と Augur だけが無い', 'new');
    await session.same('仕様の 1 つが読めない', CODE_VIEWS.find(({ path }) => path.endsWith('pfProject=pf')));
  });
} finally {
  nodeUpstreams.stop();
  nativeUpstreams.stop();
  rmSync(work, { recursive: true, force: true });
}
console.log(`${tally.compared} 件を比べて、違いは ${tally.failures} 件`);
console.log(`JSON 応答文字列 ${responseTally.compared} 件を比べて、違いは ${responseTally.failures} 件`);
if (tally.compared !== expectedComparisons) {
  console.error(`FAIL 既存比較件数: 期待 ${expectedComparisons} 件、実行 ${tally.compared} 件`);
}
if (responseTally.compared !== expectedJsonResponses) {
  console.error(`FAIL JSON 応答比較件数: 期待 ${expectedJsonResponses} 件、実行 ${responseTally.compared} 件`);
}
const matched = tally.compared === expectedComparisons && responseTally.compared === expectedJsonResponses;
const unexpected = [...nodeUpstreams.unexpected, ...nativeUpstreams.unexpected];
if (unexpected.length > 0) console.error('FAIL 比較に帰属できない上流要求', unexpected);
for (const { scenario, id } of lateFetches) console.error(`FAIL ${scenario}: 比較 ${id} の完了後に上流 fetch が開始された`);
process.exitCode = lateFetches.length === 0 && matched && tally.failures === 0 && responseTally.failures === 0 && unexpected.length === 0 ? 0 : 1;
