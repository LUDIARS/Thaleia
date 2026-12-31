// 施策の登録、評価の実行、ペルソナの内訳の開け閉め。画面の中身はサーバーが組み立てる
const byId = (id) => document.getElementById(id);
const failure = (reason) => `失敗: ${reason}`;

async function post(url, body) {
  const options = { method: 'POST' };
  if (body) {
    options.headers = { 'content-type': 'application/json' };
    options.body = JSON.stringify(body);
  }
  const response = await fetch(url, options);
  const answer = await response.json();
  if (!response.ok) throw answer.hint || answer.error || response.status;
  return answer;
}

// いまの一覧をサーバーから取り直して、入れ替える
async function refreshCards() {
  const page = await (await fetch('/')).text();
  byId('cards').replaceWith(new DOMParser().parseFromString(page, 'text/html').getElementById('cards'));
}

byId('create')?.addEventListener('submit', async (event) => {
  event.preventDefault();
  const form = event.target;
  const message = byId('createMsg');
  const text = (name) => form.elements[name].value.trim();
  message.textContent = '登録中…';
  try {
    await post('/api/initiatives', {
      title: text('title'),
      kind: text('kind'),
      project: text('project'),
      body: form.elements.body.value,
      repoPath: text('repoPath') || undefined,
      discutere: text('gapId') ? { gapId: text('gapId') } : undefined,
      ludus: text('gameId') ? { gameId: text('gameId') } : undefined,
    });
    message.textContent = '登録しました。';
    form.elements.title.value = '';
    form.elements.body.value = '';
    await refreshCards();
  } catch (error) {
    message.textContent = failure(error);
  }
});

byId('evaluate')?.addEventListener('click', async (event) => {
  const message = byId('evalMsg');
  message.textContent = '評価中… (LLM と上流を呼ぶので時間がかかります)';
  try {
    await post(event.target.dataset.url);
    location.reload();
  } catch (error) {
    message.textContent = failure(error);
  }
});

for (const opener of document.querySelectorAll('[data-persona]')) {
  opener.addEventListener('click', (event) => {
    event.preventDefault();
    byId('personaHint').hidden = true;
    for (const detail of document.querySelectorAll('.persona'))
      detail.hidden = detail.id !== `persona-${opener.dataset.persona}`;
  });
}
