// Node の fail-fast 応答後も、起動済みの fetch を元の比較に帰属させる。
import { AsyncLocalStorage } from 'node:async_hooks';
import { Server } from 'node:http';

const comparisons = new AsyncLocalStorage();
const servers = new Set();
process.on('message', (message) => {
  if (message?.parityShutdown !== true) return;
  for (const server of servers) server.close();
  // 受付を止め、開始済みの非同期処理と違反通知が尽きるまで子を生かす。
  process.once('beforeExit', () => {
    process.send({ parityStopped: true }, (error) => {
      if (error) throw error;
      process.disconnect();
    });
  });
  process.channel.unref();
});
const emit = Server.prototype.emit;
Server.prototype.emit = function (event, ...args) {
  if (event === 'listening') servers.add(this);
  const id = event === 'request' && args[0].headers['x-thaleia-parity-id'];
  if (!id) return emit.call(this, event, ...args);

  const scope = { id, pending: new Set(), sealed: false };
  args[1].once('finish', async () => {
    while (scope.pending.size > 0) await Promise.allSettled(scope.pending);
    scope.sealed = true;
    process.send({ parityDone: id });
  });
  return comparisons.run(scope, () => emit.call(this, event, ...args));
};

const fetch = globalThis.fetch;
globalThis.fetch = (input, init) => {
  const scope = comparisons.getStore();
  if (!scope) return fetch(input, init);

  if (scope.sealed) {
    process.send({ parityLateFetch: scope.id });
    throw new Error(`比較 ${scope.id} の終了後に fetch が開始された`);
  }
  const headers = new Headers(init?.headers ?? (input instanceof Request ? input.headers : undefined));
  headers.set('x-thaleia-parity-id', scope.id);
  const request = fetch(input, { ...init, headers });
  scope.pending.add(request);
  const settled = () => scope.pending.delete(request);
  request.then(settled, settled);
  return request;
};
