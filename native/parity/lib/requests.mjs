// 両方の版に同じ順で流す要求。{new} と {old} は、登録した施策の番号に置き換わる
const json = { 'content-type': 'application/json' };
const post = (value, headers = json) => ({ method: 'POST', path: '/api/initiatives', headers, body: typeof value === 'string' ? value : JSON.stringify(value) });
const get = (path, headers = {}) => ({ path, headers });

const body = '# 毎日の庭\n\n種まき と 収穫 をくり返し、庭 を のぞく楽しみを足す。\n\n- 受け入れ条件: 1 分で終わる\n- planting と auction の price を使う\n';
export const NEW_CONTENT = { title: ' 毎日の庭 Daily Garden!! ', kind: 'new-content', project: ' 庭 1 ', body: body + '🌱 ' + '長い説明 '.repeat(5000) };
export const IMPROVEMENT = { title: '収穫を直す', kind: 'improvement', project: '庭 1', body, repoPath: ' /garden repo ', discutere: { gapId: ' gap-1 ' }, ludus: { gameId: 'g2' }, extra: 1 };

export const ENTRANCE = [
  get('/health'), { method: 'HEAD', path: '/health' }, get('/health/'), get('/api/config'), get('/none'), get('/api/initiatives'),
  { method: 'DELETE', path: '/api/initiatives' }, { method: 'POST', path: '/none', body: '{}' },
  { method: 'OPTIONS', path: '/api/initiatives' }, { method: 'OPTIONS', path: '/none', headers: { origin: 'http://localhost:PORT', 'access-control-request-method': 'POST' } },
  ...['http://localhost:PORT', 'http://127.0.0.1:PORT', 'http://[::1]:PORT', 'http://localhost', 'https://example.com', 'null'].flatMap((origin) => [
    get('/health', { origin }), get('/none', { origin }), { method: 'OPTIONS', path: '/api/config', headers: { origin } },
    { ...post(NEW_CONTENT, { ...json, origin }), path: '/api/none' },
  ]),
];

export const BAD_INPUT = [
  post('{'), post(''), post('null'), post('3'), post('"text"'), post([]), post({}), post({ title: '  ' }), post({ title: 1 }),
  post({ title: 'a' }), post({ title: 'a', kind: 'other' }), post({ title: 'a', kind: 'improvement' }), post({ title: 'a', kind: 'improvement', project: ' ' }),
  post({ title: 'a', kind: 'improvement', project: 'p' }), post({ title: 'a', kind: 'improvement', project: 'p', body: ' \n' }),
  get('/api/initiatives/none'), get('/api/initiatives/..%2Fsecret'), get('/api/initiatives/UPPER'), get(`/api/initiatives/${encodeURIComponent('庭')}`),
  { method: 'POST', path: '/api/initiatives/none/evaluate' },
];

const project = `project=${encodeURIComponent('庭 1')}`;
const anatomiaProject = `anatomiaProject=${encodeURIComponent('庭 1')}`;
export const CODE_VIEWS = [
  '/api/trace', `/api/trace?${project}`, '/api/trace?domain=planting', '/api/trace?project=none&domain=planting',
  ...['planting', 'HARVEST', '天気', 'save-data', '空のドメイン', '市場'].map((domain) => `/api/trace?${project}&domain=${encodeURIComponent(domain)}`),
  ...['1', '0', '-1', '2.5', 'x', '', '0x3', '1e1'].map((max) => `/api/trace?${project}&domain=save%20data&max=${max}`),
  `/api/trace?${project}&domain=%20harvest%20&project=other`,
  '/api/trace/spec', `/api/trace/spec?pfProject=pf&${anatomiaProject}`,
  ...['GD-10', 'GD-2', 'gd-2', 'none'].map((spec) => `/api/trace/spec?pfProject=pf&${anatomiaProject}&spec=${spec}`),
  `/api/trace/spec?pfProject=pf&${anatomiaProject}&spec=GD-10&max=1`, `/api/trace/spec?pfProject=gone&${anatomiaProject}&spec=GD-10`,
  '/api/links/worklist', `/api/links/worklist?${project}`,
  ...['0', '1', '0.5', '', '2', '-0.1', 'x'].map((threshold) => `/api/links/worklist?${project}&threshold=${threshold}&max=4`),
  `/api/links/worklist?${project}&threshold=0.7&max=2.9`, '/api/links/worklist?project=none',
  '/api/unified', '/api/unified?anatomiaProject=&project=x', '/api/unified?anatomiaProject=none', `/api/unified?${anatomiaProject}`, `/api/unified?${project}`,
  `/api/unified?${anatomiaProject}&pfProject=pf`, `/api/unified?${anatomiaProject}&pfProject=pf&label=%20${encodeURIComponent('見出し')}`,
  `/api/unified?${anatomiaProject}&pfProject=gone`,
].map((path) => get(path));
