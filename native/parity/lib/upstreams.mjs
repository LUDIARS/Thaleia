// 上流 (Anatomia、Discutere、Genius、Praeforma) の身代わり。1 つのサーバーが全部の口を持ち、届いた要求を覚える
import assert from 'node:assert/strict';
import { once } from 'node:events';
import { createServer } from 'node:http';
import { text } from 'node:stream/consumers';

const KEPT_HEADERS = ['accept', 'content-type', 'authorization', 'x-user-id', 'x-user-role'];

/** mode: Node は明示 ID、C++ は全上流の合流後に応答するため専用ポート上で直列。 */
export async function startUpstreams(mode) {
  let world = {};
  let scope;
  const unexpected = [];
  const server = createServer(async (request, response) => {
    const owner = scope;
    const call = `${request.method} ${request.url}`;
    const tagged = request.headers['x-thaleia-parity-id'];
    if (mode && (!owner || (mode === 'node' ? tagged !== owner.id : tagged !== undefined))) {
      unexpected.push({ call, tagged, active: owner?.id });
      response.writeHead(500).end();
      return;
    }
    const answer = world[call] ?? { status: 404 };
    const body = await text(request);
    const headers = Object.fromEntries(KEPT_HEADERS.filter((name) => request.headers[name]).map((name) => [name, request.headers[name]]));
    owner?.calls.push({ call, headers, body });
    response.writeHead(answer.status ?? 200, { 'content-type': 'application/json' });
    response.end(answer.raw ?? JSON.stringify(answer));
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  return {
    base: `http://127.0.0.1:${server.address().port}`,
    use: (next) => { world = next; },
    async capture(id, run) {
      assert(!scope, '同じ上流で比較を重ねない');
      const owner = { id, calls: [] };
      scope = owner;
      try {
        return { answer: await run(), calls: owner.calls };
      } finally {
        scope = undefined;
      }
    },
    unexpected,
    stop: () => { server.closeAllConnections(); server.close(); },
  };
}
