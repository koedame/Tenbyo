// SPDX-License-Identifier: MIT
// node --test extras/web/page.test.mjs: what the built pages promise a visitor whose browser does not run the script, and what they say about the input.
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { runInNewContext } from 'node:vm';
import { before, test } from 'node:test';
import { bindCopy } from './copy.js';
import { tokens } from './highlight.js';
import { INPUTS, PANELS, THEMES, sketch } from './sketch.js';

const web = new URL('.', import.meta.url);
const read = path => readFileSync(new URL(path, web), 'utf8');
const REPO = 'https://github.com/koedame/Tenbyo';
const pages = { en: 'dist/index.html', ja: 'dist/ja/index.html' };
const text = { en: JSON.parse(read('text/en.json')), ja: JSON.parse(read('text/ja.json')) };
const rules = JSON.parse(read('highlight.json'));
const escape = s => s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
const coloured = code => tokens(code, 'cpp', rules).map(([kind, part]) => kind ? `<span class="${kind}">${escape(part)}</span>` : escape(part)).join('');

before(() => { execFileSync('python3', [new URL('site.py', web).pathname], { stdio: 'ignore' }); });

test('when a page is not found, the page links to the GitHub repository in the navigation like the other pages', () => {
  const nav = /<header class="top"><nav>(.*?)<\/nav>/s.exec(read('dist/404.html'));
  assert.ok(nav, 'the 404 page has the navigation of the other pages');
  assert.match(nav[1], new RegExp(`<a href="${REPO}">GitHub</a>`));
  for (const name of Object.values(pages)) assert.match(/<header class="top"><nav>(.*?)<\/nav>/s.exec(read(name))[1], new RegExp(`<a href="${REPO}">GitHub</a>`));
});

for (const lang of ['en', 'ja']) {
  test(`when the page is built (${lang}), the sketch of the default choices is already in it, as the page would show it`, () => {
    const html = read(pages[lang]);
    const pre = /<pre id="sketch" tabindex="0">(.*?)<\/pre>/s.exec(html);
    assert.ok(pre, 'the sketch element');
    assert.equal(pre[1], coloured(sketch(PANELS[0], INPUTS[0], THEMES[0])));
  });

  test(`when the page is built (${lang}), every agent's install commands are visible until the script has chosen one`, () => {
    const html = read(pages[lang]);
    const agents = [...html.matchAll(/<div class="agent"([^>]*)>/g)];
    assert.ok(agents.length > 1);
    for (const a of agents) assert.doesNotMatch(a[1], /hidden/);
  });

  test(`when the page is built (${lang}), a hidden notice waits for the script to fail, and the script that shows it is not a module`, () => {
    const html = read(pages[lang]);
    assert.match(html, new RegExp(`<p class="note" id="broken" hidden>${text[lang].broken}</p>`));
    assert.match(html, /<script src="\/ready\.js"><\/script><script type="module" src="\/app\.js"><\/script>/);
  });

  test(`when the page is built (${lang}), a visitor whose browser runs no script is told that the screens need it, and the notice for a script that failed is not visible`, () => {
    const html = read(pages[lang]);
    assert.ok(html.includes(`<noscript><p>${text[lang].noscript}</p></noscript>`));
    assert.match(text[lang].noscript, /JavaScript/);
    assert.match(html, /<p class="note" id="broken" hidden>/);
  });

  test(`when the page is built (${lang}), every copy button names a block that is on the page, and the words for copied and selected are the page's own`, () => {
    const html = read(pages[lang]);
    const buttons = [...html.matchAll(/data-copy="([^"]+)"/g)].map(m => m[1]);
    assert.ok(buttons.length > 1);
    for (const id of buttons) assert.ok(html.includes(`id="${id}"`), id);
    const { copied, selected } = JSON.parse(/id="text">(.*?)<\/script>/s.exec(html)[1]);
    assert.equal(copied, text[lang].copied); assert.equal(selected, text[lang].selected);
    assert.notEqual(copied, selected);
  });

  test(`when the input is a single button (${lang}), the label and the hint do not tell to use the arrow keys`, () => {
    const { label, hint } = text[lang].panel;
    assert.equal(label.length, INPUTS.length); assert.equal(hint.length, INPUTS.length);
    const single = INPUTS.findIndex(i => i.read.includes('keys.single'));
    for (const s of [label[single], hint[single]]) assert.doesNotMatch(s, /↑|↓|矢印|arrow/i);
    for (const i of [0, 1]) { assert.match(label[i], /矢印|arrow/i); assert.match(hint[i], /↑ ↓/); }
    assert.equal(new Set(label).size, INPUTS.length);
  });

  test(`when the page is built (${lang}), it starts with the guidance of the first input`, () => {
    const html = read(pages[lang]), { label, hint } = text[lang].panel;
    assert.ok(html.includes(`aria-label="${label[0]}"`));
    assert.ok(html.includes(`<p class="note" id="hint">${hint[0]}</p>`));
    assert.deepEqual(JSON.parse(/id="text">(.*?)<\/script>/s.exec(html)[1]).panel, text[lang].panel);
  });
}

test('when the input is changed, the page shows the guidance of that input', () => {
  assert.match(read('app.js'), /board\.setAttribute\('aria-label', T\.panel\.label\[i\]\); \$\('hint'\)\.textContent = T\.panel\.hint\[i\];/);
});

function load(ready) {
  const notice = { hidden: true }, handlers = {};
  runInNewContext(read('ready.js'), {
    addEventListener: (type, fn) => { handlers[type] = fn; },
    document: { documentElement: { hasAttribute: n => n === 'data-ready' && ready }, getElementById: id => (id === 'broken' ? notice : null) },
  });
  assert.equal(notice.hidden, true, 'the notice stays hidden until the page has loaded');
  handlers.load();
  return notice;
}

test('when app.js did not start by the time the page has loaded, the notice is shown', () => {
  assert.equal(load(false).hidden, false);
});

test('when app.js has started by the time the page has loaded, the notice stays hidden', () => {
  assert.equal(load(true).hidden, true);
});

test('when app.js has run to its end, it marks the page as started for ready.js', () => {
  assert.match(read('app.js'), /document\.documentElement\.dataset\.ready = ''/);
});

function copyButton(clipboard) {
  const button = { textContent: 'Copy' }, source = { textContent: 'code to copy' }, waits = [], selected = [];
  bindCopy(button, source, { copied: 'Copied', selected: 'Selected' }, { clipboard, select: el => selected.push(el), wait: (fn, ms) => waits.push([fn, ms]) });
  return { button, source, waits, selected, click: () => button.onclick() };
}

test('when the browser copies the code, the button says it was copied and goes back to its own words after two seconds', async () => {
  const written = [], c = copyButton(() => ({ writeText: async s => { written.push(s); } }));
  await c.click();
  assert.deepEqual(written, ['code to copy']); assert.equal(c.button.textContent, 'Copied'); assert.deepEqual(c.selected, []);
  assert.equal(c.waits.length, 1); assert.equal(c.waits[0][1], 2000);
  c.waits[0][0](); assert.equal(c.button.textContent, 'Copy');
});

test('when the browser refuses to copy, the code is selected and the button says to press Ctrl+C', async () => {
  const c = copyButton(() => ({ writeText: async () => { throw new Error('denied'); } }));
  await c.click();
  assert.deepEqual(c.selected, [c.source]); assert.equal(c.button.textContent, 'Selected');
  c.waits[0][0](); assert.equal(c.button.textContent, 'Copy');
});

test('when the page has no clipboard at all, as on a page that is not secure, the code is selected as when the browser refuses', async () => {
  const c = copyButton(() => undefined);
  await c.click();
  assert.deepEqual(c.selected, [c.source]); assert.equal(c.button.textContent, 'Selected');
});

test('when app.js binds the copy buttons, it gives them the page text and selects through the browser', () => {
  assert.match(read('app.js'), /bindCopy\(b, \$\(b\.dataset\.copy\), T, \{[^}]*select: el => getSelection\(\)\.selectAllChildren\(el\)/);
  assert.ok(read('dist/copy.js').includes('export function bindCopy'));
});
