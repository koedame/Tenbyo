// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { mkdtempSync, readFileSync, readdirSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { test } from 'node:test';
import { INPUTS, PANELS, THEMES, sketch } from './sketch.js';
import { starter } from './worker/catalog.js';

const NATIVE = { 'esp-idf': 'extras/esp-idf/main/main.cpp', 'raspberry-pi': 'extras/raspberry-pi/main.cpp' };
const I2C = PANELS.filter((p) => p.kind === 'i2c').map((p) => p.id);
const DRAWING = /if \(keys\.step\).*?(?=(?:oled\.show|showU8g2|showAdafruit)\()/s;

const offered = () => [
  ...PANELS.flatMap((panel) => INPUTS.flatMap((input) => THEMES.map((theme) => [`${panel.id} ${input.read} ${theme}`, sketch(panel, input, theme)]))),
  ...Object.keys(NATIVE).flatMap((platform) => I2C.flatMap((panel) => THEMES.map((theme) => [`${platform} ${panel} ${theme}`, starter({ platform, panel, theme }).code]))),
];

test('when the platform, panel, input or theme changes, the code that draws the screen stays the same', () => {
  const drawings = new Map();
  for (const [name, code] of offered()) {
    const found = DRAWING.exec(code);
    assert.ok(found, name);
    drawings.set(found[0].split('\n').map((line) => line.trim()).join('\n'), name);
  }
  assert.equal(drawings.size, 1, `the drawing code differs: ${[...drawings.values()].join(' / ')}`);
});

test('when only the theme changes, only the theme name differs, so the boards need each panel with each input only once', () => {
  for (const panel of PANELS) for (const input of INPUTS) {
    const codes = new Set(THEMES.map((theme) => sketch(panel, input, theme).replace(`theme::${theme}`, 'theme::')));
    assert.equal(codes.size, 1, `${panel.id} ${input.read}`);
  }
});

test('when the sketches for the boards are written, every panel is there with every input, and every theme appears', (t) => {
  const folder = mkdtempSync(join(tmpdir(), 'tenbyo-boards-'));
  t.after(() => rmSync(folder, { recursive: true }));
  execFileSync('node', [fileURLToPath(new URL('boards.mjs', import.meta.url)), folder]);
  const written = readdirSync(folder).map((name) => readFileSync(join(folder, name, `${name}.ino`), 'utf8'));
  assert.equal(written.length, PANELS.length * INPUTS.length);
  for (const panel of PANELS) for (const input of INPUTS) {
    assert.ok(THEMES.some((theme) => written.includes(sketch(panel, input, theme))), `${panel.id} ${input.read}`);
  }
  for (const theme of THEMES) assert.ok(written.some((code) => code.includes(`theme::${theme}`)), theme);
});

test('when an SH1106 starter is taken for ESP-IDF or a Raspberry Pi, it is the example with the panel and the theme changed, so CI builds the example with the panel replaced', () => {
  for (const [platform, path] of Object.entries(NATIVE)) {
    const example = readFileSync(new URL(`../../${path}`, import.meta.url), 'utf8');
    const code = starter({ platform, panel: 'sh1106_i2c' }).code;
    assert.equal(code.replace('  setTheme(theme::link);\n', ''), example.replace('SSD1306_I2C', 'SH1106_I2C'), platform);
  }
});
