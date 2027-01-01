// 上流が返す、作り話のデータ。名前も中身も、実在のプロジェクトとは関係ない
const node = (id, name, filePath) => ({ id, name, kind: 'function', sourceRange: filePath ? { filePath } : undefined });
const edge = (from, to) => ({ from, to, kind: 'calls' });
const link = (from, clauseHeading, confidence, ratified, clauseFile = 'spec/庭.md') =>
  ({ from, fromName: `名前 ${from}`, clauseHeading, clauseFile, confidence, ratified });

const functions = [
  node('a1', '種をまく', '/garden/src/planting.cpp'), node('a2', '水をやる', '/garden/src/planting.cpp'),
  node('a3', 'harvestCrop', '/garden/src/harvest.cpp'), node('a4', 'Harvest bonus', '/garden/src/harvest.cpp'),
  node('a5', '天気を決める', '/garden/src/weather.cpp'), node('a6', 'ひだまり', undefined),
  node('a7', 'ヒダマリ', '/garden/src/weather.cpp'), node('a8', 'save_file', '/garden/src/save.cpp'),
  ...Array.from({ length: 24 }, (_, index) => node(`b${index}`, `helper_${index % 7}`, `/garden/src/tool${index % 5}.cpp`)),
];

export const anatomia = {
  domains: [
    { domain: 'Planting', implementorCount: 2 }, { domain: 'harvest', implementorCount: 2 }, { name: '天気' },
    { domain: 'save-data' }, { domain: '' }, { domain: 'PLANTING' },
  ],
  'domain-view': {
    views: [
      { domain: 'Planting', implementors: ['a1', 'a2', 'missing-anchor'] },
      { domain: 'harvest', implementors: ['a3', 'a4', 'a1'] },
      { domain: '天気', implementors: ['a5', 'a6', 'a7'] },
      { domain: 'Save Data', implementors: ['a8', ...Array.from({ length: 12 }, (_, index) => `b${index}`)] },
      { domain: '空のドメイン' },
    ],
  },
  graph: {
    nodes: functions,
    edges: [
      edge('b1', 'a1'), edge('b2', 'a1'), edge('b3', 'a3'), edge('a1', 'a2'), edge('a5', 'a8'), edge('b4', 'a8'),
      ...Array.from({ length: 23 }, (_, index) => edge(`b${index}`, `b${index + 1}`)),
    ],
  },
  hotspots: { hotspots: [{ id: 'a3', path: '/garden/src/harvest.cpp' }, { anchorId: 'x', file: '/garden/src/planting.cpp' }, { name: 'other' }, { id: 'b9' }] },
  'entrypoint-graph': { entries: [], graphNodes: [], graphEdges: [edge('b1', 'a1'), edge('b2', 'a3'), edge('b3', 'a3'), edge('b4', 'a4'), edge('b5', 'b6')] },
  'business-domain-view': {
    domains: [
      { id: 'biz-planting', name: 'Planting', status: 'implemented', programDomains: [{ programDomainId: 'planting', weight: 1 }] },
      { id: 'biz-harvest', name: 'Harvest', status: 'implemented', programDomains: [] },
      { id: '天気', status: 'spec-only' },
    ],
  },
  'program-domain-view': {
    modularity: 0.5,
    layers: [
      { layer: 'core', domains: [{ id: 'planting', misfitCount: 0 }, { id: 'harvest', misfitCount: 3, businessDomains: [{ businessDomainId: 'other' }] }] },
      { layer: 'edge', domains: [{ id: 'save-data', misfitCount: 1 }] },
    ],
    proposals: [
      { proposalId: 'p1', rule: 'split', action: '収穫を 2 つに分ける', targets: [{ domainId: 'harvest' }, { moduleId: 'save-data' }] },
      { proposalId: 'p2', rule: 'merge', action: '重複をまとめる', targets: [{ domainId: 'Harvest' }], task: { status: 'open' } },
      { proposalId: 'p3', rule: 'done', action: '済んだもの', targets: [{ domainId: 'harvest' }], task: { status: 'done' } },
      { proposalId: 'p4', rule: 'move', action: '移す', targets: [{ id: 'harvest' }, {}, { file: 'harvest' }] },
    ],
  },
  'spec-links': [
    link('a1', '種まきの条件', 0.9, true), link('/garden/src/planting.cpp', '水やり', 0.4, false),
    link('/garden/src/planting.cpp', '種まきの条件', 0.6, true), link('a3', '収穫', 0.7, true), link('a3', '収穫', 0.2, false, 'spec/annex.md'),
    link('a5', '天気', 0.7, false), link('a5', '「晴れ」のとき', 0.7, false), link('nowhere', 'どこにも無い節', 0.95, false),
    link('a8', '保存', 0.3, true), link('', '空の錨', 0.5, true),
  ],
  scenes: { merged: [{ id: 'scene-1', name: '庭' }, { id: 'title' }, { name: '市場' }] },
  screens: { screens: [{ name: '庭' }, { name: '設定' }, {}] },
  modules: { modules: [] },
};

const utterance = (id, content, agree, score) => ({ id, content, agree, score, postedAt: 1, reasoning: null });
export const personas = [
  { personaId: 'mika', displayName: 'ミカ', traits: ['好奇心', 'Curious'], opinionScore: 12, consensusScore: 4, utterances: [utterance('u1', '毎日のぞきたくなる庭 🌱', true, 0.8), utterance('u2', '<b>待ち時間</b> & "長さ"', null, null)] },
  { personaId: 'ren.k', displayName: 'レン', traits: ['慎重'], opinionScore: 6, consensusScore: 6, utterances: [utterance('u3', 'セーブが増えると壊れやすい', false, 0.25)] },
  { personaId: 'saki', displayName: 'サキ', traits: [], opinionScore: 9, consensusScore: 0, utterances: [] },
  { personaId: 'no name', traits: ['リスク重視', '保守的'], opinionScore: 11, consensusScore: 5, utterances: [utterance('u4', '長い話。'.repeat(150), true, 1)] },
];
const games = [
  { id: 'g1', title: '畑の一日', mechanics: [{ name: '種まき', description: '種をまいて育てる' }, { name: 'クエスト', description: null }], aesthetics: [{ name: '癒し', description: '庭 を ながめる 時間' }] },
  { id: 'g2', title: 'Market Rush', mechanics: [{ name: 'auction', description: 'bid market price timer' }, { name: '' }], aesthetics: [] },
];

export const praeforma = {
  domains: { items: [{ id: 'd1', name: 'planting' }, { id: 'd2', name: '市場' }, { id: 'd3', name: 'Save Data' }] },
  specs: { items: [{ id: 's1', code: 'GD-10', title: '種まき', status: 'approved', priority: 'high' }, { id: 's2', code: 'GD-2', title: '市場のせり' }, { id: 's3', code: '', title: '名前の無い仕様' }] },
  targets: {
    s1: [{ kind: 'domain', refId: 'd1' }, { kind: 'layout', refId: 'l1' }, { kind: 'domain', refId: 'd3' }, { kind: 'domain', refId: 'gone' }],
    s2: [{ kind: 'domain', refId: 'd2' }], s3: [],
  },
};

export const cards = [
  { id: 'card 1', situation: '毎日の報酬を足す話', judgment: '見送り。続かない', rationale: '前に試した', score: 0.9 },
  { id: 'card-2', situation: '庭を広げる話', judgment: '進める', rationale: '手応えがある', score: 0.8 },
  { id: 'card-3', situation: '通知を足す話', judgment: '進める', rationale: 'Reject したのは別の案', score: 0.7 },
];

/** 上流の答えの表。値はそのまま JSON で返す。{ status } や { raw } なら、その状態や生の本文を返す。 */
export function garden(overrides = {}) {
  const views = Object.fromEntries(Object.entries(anatomia)
    .filter(([view]) => view !== 'graph')
    .map(([view, answer]) => [`GET /api/projects/${encodeURIComponent('庭 1')}/${view}`, answer]));
  return {
    ...views,
    [`GET /api/graph?project=${encodeURIComponent('庭 1')}`]: anatomia.graph,
    'GET /api/admin/consensus/gap-1/personas': { gapId: 'gap-1', personas },
    'GET /api/admin/consensus/gap%20new/personas': { gapId: 'gap new', personas: personas.slice(0, 2) },
    'POST /api/admin/gaps': { gapId: 'gap new', sessionId: 'session' },
    'GET /learning/data?layer=games&limit=40&detailLimit=24': { games },
    'POST /api/clone/query': { cards, tookMs: 1 },
    'GET /api/projects/pf/domains': praeforma.domains,
    'GET /api/projects/pf/specs?limit=500': praeforma.specs,
    ...Object.fromEntries(Object.entries(praeforma.targets).map(([id, targets]) => [`GET /api/projects/pf/specs/${id}`, { id, targets }])),
    ...overrides,
  };
}

/** claude と augur が返す答え。文字列は標準出力、数は終了の番号。 */
export function answers(overrides = {}) {
  const json = (value) => `考えました。\n\`\`\`json\n${JSON.stringify(value, null, 1)}\n\`\`\`\nおわり`;
  return {
    ux: json({ flowConsistency: 82, learningCost: 70.5, existingFit: '64', intentClarity: 91, intendedAffect: '毎日少しだけ庭をのぞく楽しみ', conflicts: [{ constraint: '応答 20 ms', detail: '開くたびに全部を読み直す' }, { detail: '名前が無い' }] }),
    domains: '{"domains": ["planting", "Save_Data", " 市場 ", "PLANTING", "", "harvest"]}',
    specificity: json({ acceptance: 0.8, screenFlow: 0.35, dataFields: 1.4, splitPlan: ['種まきの画面と保存', '市場とテスト', 3] }),
    personas: json({ personas: [
      { personaId: 'mika', feasibility: 0.6, experienceValue: 0.9, traitFit: 0.9 }, { personaId: 'ren.k', feasibility: -0.4, experienceValue: -0.1234567, traitFit: 0.2 },
      { personaId: 'saki', feasibility: 0.2, experienceValue: 0, traitFit: 2 }, { personaId: 'no name', feasibility: -1.5, experienceValue: -0.6, traitFit: 0.4 }, { personaId: 'stranger', feasibility: 1, experienceValue: 1, traitFit: 1 },
    ] }),
    'tests list': JSON.stringify([
      { id: 't1', status: 'active', domains: { business: ['Planting'], program: [] } }, { id: 't2', status: 'active', domains: { program: ['save data', 'x'] } },
      { id: 't3', status: 'disabled', domains: { business: ['harvest'] } }, { id: 't4', status: 'active' },
    ]),
    'review-plan': JSON.stringify({ stages: [{ id: 'unit', run: true, reason: '単体テスト' }, { id: 'e2e', run: false, reason: '不要' }, { id: 'latency', run: true, reason: '応答 20 ms' }], testCases: [] }),
    ...overrides,
  };
}
