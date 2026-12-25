// node extras/web/test.mjs <folder>: writes every sketch the page and the MCP server offer for Tenbyo's own drivers and for U8g2 and Adafruit, in every input and theme, for CI to compile.
import { writeFileSync } from 'node:fs';
import { PANELS, INPUTS, THEMES, sketch } from './sketch.js';
import { starter } from './worker/catalog.js';
const folder = process.argv[2];
for (const p of PANELS) INPUTS.forEach((input, i) => THEMES.forEach((theme) => writeFileSync(`${folder}/${p.id}_${i}_${theme}.ino`, sketch(p, input, theme))));
for (const panel of ['ssd1306_i2c', 'sh1106_i2c'])
  for (const theme of THEMES) {
    writeFileSync(`${folder}/linux_${panel}_${theme}.cpp`, starter({ platform: 'raspberry-pi', panel, theme }).code);
    writeFileSync(`${folder}/idf_${panel}_${theme}.cpp`, starter({ platform: 'esp-idf', panel, theme }).code);
  }
