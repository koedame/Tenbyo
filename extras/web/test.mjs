// node extras/web/test.mjs <folder>: writes every sketch the page and the MCP server offer for Tenbyo's own drivers and for U8g2 and Adafruit, in every input and theme, and the code of every component, for CI to compile.
import { readFileSync, writeFileSync } from 'node:fs';
import { PANELS, INPUTS, THEMES, sketch } from './sketch.js';
import { starter } from './worker/catalog.js';
const folder = process.argv[2];
for (const p of PANELS) INPUTS.forEach((input, i) => THEMES.forEach((theme) => writeFileSync(`${folder}/${p.id}_${i}_${theme}.ino`, sketch(p, input, theme))));
for (const panel of ['ssd1306_i2c', 'sh1106_i2c'])
  for (const theme of THEMES) {
    writeFileSync(`${folder}/linux_${panel}_${theme}.cpp`, starter({ platform: 'raspberry-pi', panel, theme }).code);
    writeFileSync(`${folder}/idf_${panel}_${theme}.cpp`, starter({ platform: 'esp-idf', panel, theme }).code);
  }
const LOCALS = {
  4: 'uint8_t hist[32];', 5: 'Knot knots[6] = {};', 14: 'const char* text = "";', 16: 'const char* text = "";', 17: 'int sel = 0;',
  21: 'uint8_t v[12] = {}; int sel = 0;', 23: 'Log log;', 28: 'char s[120];', 31: 'int32_t v[48] = {};',
  41: 'Quartiles q[7]; int32_t hours[24] = {};', 43: 'int sel = 0;', 44: 'int32_t in[48] = {}, out[48] = {};',
  45: 'int32_t temp[64] = {}, humid[64] = {}; int n = 64;', 48: 'Date sel{2026, 12, 1}, today{2026, 12, 1}; uint32_t marks = 0;',
};
for (const language of ['en', 'ja']) {
  const text = JSON.parse(readFileSync(new URL(`./text/${language}.json`, import.meta.url), 'utf8'));
  for (const [, items] of text.groups) for (const [id, , , code] of items) {
    const statements = code.replace(', …}', '}').replace(/\) …$/, ') {}');
    writeFileSync(`${folder}/snippet_${language}_${id}.cpp`, `#include "snippets.h"\nvoid snippet() {\n${LOCALS[id] ?? ''}\n${statements};\n}\n`);
  }
}
