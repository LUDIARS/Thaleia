// 2 つの版の答えを、時刻と乱数と宛先だけをそろえてから比べる
import assert from 'node:assert/strict';
import { once } from 'node:events';
import { existsSync, readdirSync, readFileSync, statSync } from 'node:fs';
import { request as httpRequest } from 'node:http';
import { join, relative } from 'node:path';
import { text } from 'node:stream/consumers';

const COMPARED_HEADERS = ['content-type', 'vary', 'access-control-allow-origin', 'access-control-allow-methods', 'access-control-allow-headers'];

/** 時刻、乱数、ポートを決まった言葉にする。 */
export function settled(content, edition, upstreamBase) {
  return content.replaceAll(upstreamBase, 'http://upstream').replaceAll(String(edition.port), '0')
    .replace(/\d{8}t\d{9}z-[0-9a-f]{12}/g, 'TIME-RANDOM')
    .replace(/\d{4}-\d{2}-\d{2}T\d{2}-\d{2}-\d{2}-\d{3}Z-[0-9a-f]{12}/g, 'TIME-RANDOM')
    .replace(/\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}\.\d{3}Z/g, 'TIME');
}

/** Host と Origin を選べるように、fetch でなく node:http で送る。 */
export async function send(edition, { method = 'GET', path, headers = {}, body }) {
  const length = body === undefined ? {} : { 'content-length': Buffer.byteLength(body) };
  const own = Object.fromEntries(Object.entries(headers).map(([name, value]) => [name, value.replace('PORT', edition.port)]));
  const request = httpRequest(edition.base + path, { method, headers: { ...own, ...length } });
  request.end(body);
  const [response] = await once(request, 'response');
  return {
    status: response.statusCode,
    headers: Object.fromEntries(COMPARED_HEADERS.map((name) => [name, response.headers[name]])),
    body: await text(response),
  };
}

/** 置き場所の中の全部のファイルの、名前と中身。 */
export function filesIn(folder) {
  if (!existsSync(folder)) return [];
  return readdirSync(folder, { recursive: true }).map((name) => join(folder, name)).filter((file) => statSync(file).isFile())
    .map((file) => ({ name: relative(folder, file), content: readFileSync(file, 'utf8') }));
}

/** 欠損と条件の並びをそろえる。Node 版は、並べて取りに行った上流の欠損を終わった順に並べるため。 */
export function sortedMissing(value, key = '') {
  if (Array.isArray(value)) {
    const items = value.map((item) => sortedMissing(item));
    if (key !== 'missing' && key !== 'conditions') return items;
    return items.sort((a, b) => (JSON.stringify(a) < JSON.stringify(b) ? -1 : 1));
  }
  if (value === null || typeof value !== 'object') return value;
  return Object.fromEntries(Object.entries(value).map(([name, item]) => [name, sortedMissing(item, name)]));
}

export class Tally {
  compared = 0;
  failures = 0;
  check(title, native, node) {
    this.compared += 1;
    try {
      assert.deepEqual(native, node);
    } catch (error) {
      this.failures += 1;
      console.log(`FAIL ${title}\n${error.message}`);
    }
  }
}
