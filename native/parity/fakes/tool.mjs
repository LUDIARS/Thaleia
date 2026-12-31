#!/usr/bin/env node
// claude と augur の身代わり。渡された引数と標準入力を書き残し、用意された答えを返す
//   PARITY_ANSWERS: 答えの JSON (lib/world.mjs の answers)、PARITY_LOG: 書き残す先
import { appendFileSync, readFileSync } from 'node:fs';

const args = process.argv.slice(2);
const input = readFileSync(0, 'utf8');
const PROMPTS = { 'UX レビュアー': 'ux', 'ドメイン分割を読む': 'domains', '実装委託の受け手': 'specificity', '議論の分析者': 'personas' };

function questionOf() {
  if (args[0] !== '-p') return args[0] === 'tests' ? 'tests list' : args[0];
  return PROMPTS[Object.keys(PROMPTS).find((words) => input.includes(words))];
}

appendFileSync(process.env.PARITY_LOG, `${JSON.stringify({ args, input })}\n`);
const answer = JSON.parse(readFileSync(process.env.PARITY_ANSWERS, 'utf8'))[questionOf()];
if (typeof answer === 'number') process.exitCode = answer;
else process.stdout.write(answer);
