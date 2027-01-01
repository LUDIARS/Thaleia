// 見比べのために、Node 版と C++ 版を、それぞれ空いているポートと別のデータの置き場所で動かす
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { on, once } from 'node:events';
import { createServer } from 'node:net';
import { dirname, join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { fileURLToPath } from 'node:url';

export const repoDir = join(dirname(fileURLToPath(import.meta.url)), '..', '..', '..');

async function freePort() {
  const server = createServer().listen(0, '127.0.0.1');
  await once(server, 'listening');
  const { port } = server.address();
  server.close();
  await once(server, 'close');
  return port;
}

/** 環境は要るものだけを渡す (手元の設定が結果に混ざらないように)。 */
function environment(port, dataDir, extra) {
  const kept = ['PATH', 'HOME', 'USERPROFILE', 'SystemRoot', 'TEMP', 'TMP', 'TMPDIR', 'LANG', 'LC_ALL'];
  return {
    ...Object.fromEntries(kept.filter((name) => process.env[name]).map((name) => [name, process.env[name]])),
    THALEIA_PORT: String(port), THALEIA_DATA_DIR: dataDir, VESTIGIUM_LOGS_DIR: join(dataDir, '..', 'logs'), ...extra,
  };
}

async function start(name, command, args, dataDir, extra, { trackUpstreams = false } = {}) {
  const port = await freePort();
  const stdio = ['ignore', 'pipe', 'pipe'];
  if (trackUpstreams) stdio.push('ipc');
  const child = spawn(command, args, { cwd: repoDir, env: environment(port, dataDir, extra), stdio });
  const upstreamViolations = [];
  let stopped = false;
  const closed = trackUpstreams && new Promise((resolve) => child.once('close', (code) => resolve(code)));
  if (trackUpstreams) {
    child.on('message', (message) => {
      if (message?.parityLateFetch !== undefined) upstreamViolations.push(message.parityLateFetch);
      if (message?.parityStopped === true) stopped = true;
    });
  }
  let output = '';
  for (const stream of [child.stdout, child.stderr]) stream.on('data', (chunk) => { output += chunk; });
  const base = `http://127.0.0.1:${port}`;
  for (let attempt = 0; ; attempt += 1) {
    if (await fetch(`${base}/health`).then((response) => response.ok, () => false)) break;
    assert(attempt < 100 && child.exitCode === null, `${name} が起動しない:\n${output}`);
    await sleep(100);
  }
  return {
    name, base, port, dataDir,
    output: () => output,
    ...(trackUpstreams && {
      upstreamViolations,
      async waitForUpstreams(id) {
        for await (const [message] of on(child, 'message', { signal: AbortSignal.timeout(25_000) })) {
          if (message?.parityDone === undefined) continue;
          assert.equal(message.parityDone, id, 'Node の上流完了通知');
          return;
        }
      },
    }),
    async stop() {
      if (trackUpstreams) {
        const timeout = setTimeout(() => child.kill('SIGKILL'), 25_000);
        try {
          if (child.connected) child.send({ parityShutdown: true }, (error) => {
            if (error) child.kill('SIGKILL');
          });
          assert.equal(await closed, 0, `Node の比較プロセスが異常終了:\n${output}`);
          assert(stopped, 'Node の比較プロセスから終了通知が届かなかった');
        } finally {
          clearTimeout(timeout);
        }
        return;
      }
      if (child.exitCode !== null) return;
      const ended = once(child, 'exit');
      child.kill('SIGTERM');
      await ended;
    },
  };
}

/** nodeArgs: TypeScript を読むための Node の引数。 */
export const startNode = (dataDir, extra, nodeArgs = ['--import', 'tsx']) =>
  start('Node 版', process.execPath,
    [...nodeArgs, '--import', new URL('./node-upstreams.mjs', import.meta.url).href, join(repoDir, 'src', 'index.ts')],
    dataDir, extra, { trackUpstreams: true });
export const startNative = (executable, dataDir, extra) => start('C++ 版', executable, [], dataDir, extra);
