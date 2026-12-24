// node extras/web/test.mjs <folder>: writes every sketch the page offers for Tenbyo's own drivers, for run.sh to compile.
import { writeFileSync } from 'node:fs';
import { PANELS, INPUTS, THEMES, sketch } from './sketch.js';
for (const p of PANELS.filter(p => /^(i2c|spi)$/.test(p.kind)))
  INPUTS.forEach((n, i) => writeFileSync(`${process.argv[2]}/${p.id}_${i}.ino`, sketch(p, n, THEMES[i])));
