// 画面の操作をひととおり行い、見た目と、保存された結果を確かめる
import assert from 'node:assert/strict';
import { until } from './chrome.mjs';

const TITLE = '庭 <b>改</b> & "続き"'; // 記号がそのまま文字として出ること
// 図の中の部品には click() が無いので、出来事を送る
const click = (page, selector) => page.run((wanted) => { document.querySelector(wanted).dispatchEvent(new MouseEvent('click', { bubbles: true, cancelable: true })); }, selector);
const write = (page, selector, value) => page.run((wanted, text) => { document.querySelector(wanted).value = text; }, selector, value);
const text = (page, selector) => page.run((wanted) => document.querySelector(wanted).textContent, selector);
const says = (selector, words) => [(wanted, expected) => document.querySelector(wanted)?.textContent.includes(expected), selector, words];
const fitsWidth = (page) => page.run(() => document.documentElement.scrollWidth <= window.innerWidth + 1);

async function checkCreate(page) {
  await until(page, '一覧', ...says('#cards', 'まだ施策がありません'));
  assert.match(await text(page, '.notice'), /Genius/);
  assert.doesNotMatch(await text(page, '.notice'), /Anatomia \//);
  await click(page, '#create button');
  await until(page, '直すところの知らせ', ...says('#createMsg', '失敗: title は必須です'));
  await write(page, '#create [name="title"]', TITLE);
  await write(page, '#create [name="project"]', '庭 1');
  await write(page, '#create [name="body"]', '毎日の天気で育ち方が変わる庭');
  await click(page, '#create button');
  await until(page, '登録の知らせ', ...says('#createMsg', '登録しました'));
  await until(page, '足したカード', ...says('.card', '未評価'));
  assert.equal(await text(page, '.card b'), TITLE);
  assert.equal(await page.run(() => document.querySelector('#create [name="title"]').value), '');
}

async function checkEvaluate(page) {
  await click(page, '.card');
  await until(page, '詳細の画面', ...says('#detail', 'まだ評価されていません'));
  await click(page, '#evaluate');
  await until(page, '評価の結果', () => document.querySelector('.score') !== null);
  assert(Number(await text(page, '.score')) > 0);
  assert(await page.run(() => document.querySelectorAll('svg').length >= 2)); // 5 軸と四象限の図
  assert.match(await text(page, '#detail'), /根拠/);

  const shown = () => page.run(() => [...document.querySelectorAll('.persona')].filter((each) => each.offsetHeight > 0).map(({ id }) => id));
  assert.deepEqual(await shown(), []);
  await click(page, 'svg [data-persona="1"]');
  assert.deepEqual(await shown(), ['persona-1']);
  await click(page, 'table [data-persona="0"]');
  assert.deepEqual(await shown(), ['persona-0']);
}

async function checkReturn(page, url) {
  await click(page, 'a.button.ghost');
  await until(page, '点の付いたカード', ...says('.card', '総合'));
  await page.resize({ width: 390, height: 800 });
  assert(await fitsWidth(page), '狭い画面で、一覧が横にはみ出す');
  await page.resize({ width: 1280, height: 900 });

  await page.goto(`${url}/unified`);
  await until(page, '統合ビューの入力欄', ...says('.empty', 'project を入力'));
  await write(page, '#an', '庭 1');
  await write(page, '#pf', 'pf');
  await page.run(() => document.querySelector('form').requestSubmit());
  await until(page, '統合ビューの表', () => document.querySelectorAll('tbody tr').length > 2);
  assert.equal(await page.run(() => new URLSearchParams(location.search).get('pfProject')), 'pf');
  assert.equal(await page.run(() => document.querySelector('#an').value), '庭 1');
}

export async function runScenario(page, url) {
  await checkCreate(page);
  await checkEvaluate(page);
  await checkReturn(page, url);
  assert.deepEqual(page.problems, []);
}
