// node extras/web/test.mjs <folder>: writes the sketches the page and the MCP server offer for Tenbyo's own drivers, for CI to compile.
import { writeFileSync } from 'node:fs';
import { PANELS, INPUTS, THEMES, sketch } from './sketch.js';
import { starter } from './worker/catalog.js';
for (const p of PANELS.filter(p => /^(i2c|spi)$/.test(p.kind)))
  INPUTS.forEach((n, i) => writeFileSync(`${process.argv[2]}/${p.id}_${i}.ino`, sketch(p, n, THEMES[i])));
for (const panel of ['ssd1306_i2c', 'sh1106_i2c'])
  writeFileSync(`${process.argv[2]}/linux_${panel}.cpp`, starter({ platform: 'raspberry-pi', panel, theme: 'quiet' }).code);
