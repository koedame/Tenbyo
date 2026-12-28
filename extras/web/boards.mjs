// SPDX-License-Identifier: MIT
import { mkdirSync, writeFileSync } from 'node:fs';
import { PANELS, INPUTS, THEMES, sketch } from './sketch.js';

const folder = process.argv[2];
PANELS.forEach((panel, p) => INPUTS.forEach((input, i) => {
  const name = `${panel.id}_${i}`;
  mkdirSync(`${folder}/${name}`, { recursive: true });
  writeFileSync(`${folder}/${name}/${name}.ino`, sketch(panel, input, THEMES[(p + i) % THEMES.length]));
}));
