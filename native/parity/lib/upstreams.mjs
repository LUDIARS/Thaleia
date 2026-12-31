// 上流 (Anatomia、Discutere、Genius、Praeforma) の身代わり。1 つのサーバーが全部の口を持ち、届いた要求を覚える
import { once } from 'node:events';
import { createServer } from 'node:http';
import { text } from 'node:stream/consumers';

const KEPT_HEADERS = ['accept', 'content-type', 'authorization', 'x-user-id', 'x-user-role'];

export async function startUpstreams() {
  let world = {};
  const received = [];
  const server = createServer(async (request, response) => {
    const body = await text(request);
    const headers = Object.fromEntries(KEPT_HEADERS.filter((name) => request.headers[name]).map((name) => [name, request.headers[name]]));
    received.push({ call: `${request.method} ${request.url}`, headers, body });
    const answer = world[`${request.method} ${request.url}`] ?? { status: 404 };
    response.writeHead(answer.status ?? 200, { 'content-type': 'application/json' });
    response.end(answer.raw ?? JSON.stringify(answer));
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  return {
    base: `http://127.0.0.1:${server.address().port}`,
    use: (next) => { world = next; },
    /** 前に読んだあとに届いた要求。並べて投げるので、順は問わない。 */
    take: () => received.splice(0),
    stop: () => { server.closeAllConnections(); server.close(); },
  };
}
