// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';
import { paint } from './highlight.js';
import { PANELS, INPUTS, THEMES, sketch } from './sketch.js';

const rules = JSON.parse(readFileSync(new URL('./highlight.json', import.meta.url), 'utf8'));
const text = JSON.parse(readFileSync(new URL('./text/en.json', import.meta.url), 'utf8'));
const escape = s => s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
// The page colours a sketch with paint() into a real element. This stands in for the few parts of the DOM that paint() uses, and writes the result as HTML.
globalThis.document = {
  createTextNode: text => ({ text }),
  createElement: () => ({ className: '', textContent: '' }),
};
const highlight = (code, lang, rules) => {
  const element = { replaceChildren(...nodes) { this.nodes = nodes; } };
  paint(element, code, lang, rules);
  return element.nodes.map(n => 'text' in n ? escape(n.text) : `<span class="${n.className}">${escape(n.textContent)}</span>`).join('');
};
const strip = html => html.replace(/<span class="\w">/g, '').replace(/<\/span>/g, '').replace(/&lt;/g, '<').replace(/&gt;/g, '>').replace(/&amp;/g, '&');

const cpp = [...text.groups.flatMap(([, parts]) => parts.map(p => p[3])), text.settings.code,
  ...PANELS.flatMap(p => INPUTS.map((n, i) => sketch(p, n, THEMES[i])))];
const agents = JSON.parse(readFileSync(new URL('./agents.json', import.meta.url), 'utf8'));
const samples = [...cpp.map(c => [c, 'cpp']), ...agents.flatMap(a => [[a.skill, 'sh'], [a.mcp, a.file ? 'json' : 'sh']])];

test('when code is coloured, the text of the page is the code that was given, so that copying gives the same code', () => {
  for (const [code, lang] of samples) assert.equal(strip(highlight(code, lang, rules)), code);
});

test('when the browser colours a sketch, it gets the same HTML as the page that site.py builds', () => {
  const py = [
    'import importlib.util, json, sys',
    'spec = importlib.util.spec_from_file_location("tenbyo_site", sys.argv[1])',
    'site = importlib.util.module_from_spec(spec); spec.loader.exec_module(site)',
    'print(json.dumps([site.highlight(code, lang) for code, lang in json.load(sys.stdin)]))',
  ].join('\n');
  const built = JSON.parse(execFileSync('python3', ['-c', py, new URL('./site.py', import.meta.url).pathname], { input: JSON.stringify(samples), encoding: 'utf8' }));
  samples.forEach(([code, lang], i) => assert.equal(highlight(code, lang, rules), built[i]));
});

test('when a sketch is coloured, keywords, strings, numbers, comments and includes each get their own colour', () => {
  const html = highlight('#include <Wire.h>\nvoid setup() { delay(10); /* x */ Serial.println("hi"); }', 'cpp', rules);
  for (const kind of ['p', 's', 'k', 'f', 'n', 'c', 't']) assert.match(html, new RegExp(`<span class="${kind}">`), kind);
});
