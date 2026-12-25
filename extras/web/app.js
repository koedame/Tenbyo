// Everything drawn on the page comes from kit.js: the C++ of src/ and examples/, compiled for the browser.
import kit from './kit.js';
import { PANELS, INPUTS, THEMES, sketch } from './sketch.js';
import { paint as colour } from './highlight.js';

const $ = id => document.getElementById(id);
const T = JSON.parse($('text').textContent);
const still = matchMedia('(prefers-reduced-motion:reduce)').matches;
const WHITE = [238, 246, 255], BLUE = [92, 196, 255], YELLOW = [255, 214, 60];
const TINTS = [[WHITE], [BLUE], [YELLOW, BLUE]];   // one colour, or header and body

let product = 0, theme = 0, mode = 0, tint = 0, japanese = T.japanese, keys = 0, tapped = 0, tapTime = 0, turns = 0, angle = 0, time = 0, dt = 16;
kit._initialize(); kit.setup(japanese);

// ---- Painting a 1-bit frame buffer
const img = new ImageData(128, 64);
let drawn = new WeakMap();
// Every canvas is drawn from a 128x64 canvas of its own. One canvas shared by all of them is rewritten for the next one while the
// browser may still be reading it for the last one, and a phone then shows a picture on the wrong canvas for a frame.
const sources = new WeakMap(), grids = new Map();
function source(cv) {
  let s = sources.get(cv);
  if (!s) { const c = document.createElement('canvas'); c.width = 128; c.height = 64; sources.set(cv, s = { c, x: c.getContext('2d') }); }
  return s;
}
// The lines between the dots, drawn once for each size.
function lines(k) {
  let c = grids.get(k);
  if (!c) {
    c = document.createElement('canvas'); c.width = 128 * k; c.height = 64 * k;
    const g = c.getContext('2d'); g.fillStyle = 'rgba(5,5,6,.35)';
    for (let x = 1; x <= 128; x++) g.fillRect(x * k - 1, 0, 1, c.height);
    for (let y = 1; y <= 64; y++) g.fillRect(0, y * k - 1, c.width, 1);
    grids.set(k, c);
  }
  return c;
}
function paint(cv, ptr, gain = 1, gap = true) {
  const b = new Uint8Array(kit.memory.buffer, ptr, 1024), t = TINTS[tint], d = img.data;
  const was = drawn.get(cv);
  if (was && was.width === cv.width && was.tint === tint && was.gain === gain && was.gap === gap && was.bits.every((v, i) => v === b[i])) return;
  drawn.set(cv, { width: cv.width, tint, gain, gap, bits: b.slice() });
  for (let y = 0; y < 64; y++) {
    const c = t[y < 16 ? 0 : t.length - 1];
    for (let x = 0; x < 128; x++) {
      const i = (y * 128 + x) * 4, on = b[(y >> 3) * 128 + x] >> (y & 7) & 1;
      d[i] = on ? c[0] * gain : 5; d[i + 1] = on ? c[1] * gain : 5; d[i + 2] = on ? c[2] * gain : 6; d[i + 3] = 255;
    }
  }
  const s = source(cv), g = cv.getContext('2d'), k = cv.width / 128;
  s.x.putImageData(img, 0, 0);
  g.imageSmoothingEnabled = false; g.drawImage(s.c, 0, 0, cv.width, cv.height);
  if (gap && k >= 4) g.drawImage(lines(k), 0, 0);
}
// Always a whole multiple of the panel's pixels, so that the dots are even.
function fit(cv, width) {
  const r = devicePixelRatio || 1, k = Math.max(1, Math.floor(width * r / 128));
  if (cv.width !== 128 * k) { cv.width = 128 * k; cv.height = 64 * k; }
  cv.style.width = 128 * k / r + 'px'; cv.style.height = 64 * k / r + 'px';
}

// A phone that comes back to the page may have emptied the canvases.
const repaint = () => { drawn = new WeakMap(); draw(true); };
addEventListener('pageshow', repaint); document.addEventListener('visibilitychange', () => { if (!document.hidden) repaint(); });

// ---- Components
const parts = [...document.querySelectorAll('#grid canvas')].map(cv => ({ cv, id: +cv.dataset.part, seen: false }));
const part = (p, step) => paint(p.cv, kit.specimen(p.id, p.id, theme, time, step));
const io = new IntersectionObserver(es => es.forEach(e => { 
  const p = parts.find(p => p.cv === e.target);
  if ((p.seen = e.isIntersecting)) part(p, .001);
}), { rootMargin: '300px' });
const themes = THEMES.map((_, i) => $('theme' + i).querySelector('canvas'));
function draw(all) {
  const gain = Math.min(1, .2 + kit.bright() / 100);
  paint($('screen'), kit.fb(), gain); paint($('real'), kit.fb(), gain, false);
  for (const p of parts) if (p.seen && (all || !still)) part(p, all ? .001 : dt);
  if (all || !still) themes.forEach((cv, i) => paint(cv, kit.specimen(30 + i, 1, i, time, all ? .001 : dt)));
}

// ---- Rows of options
function options(id, get, put) {
  const buttons = [...$(id).querySelectorAll('button')], mark = () => buttons.forEach((b, i) => b.setAttribute('aria-pressed', i === get()));
  buttons.forEach((b, i) => { b.onclick = () => { put(i); mark(); draw(true); }; });
  mark();
}
options('product', () => product, i => { product = i; });
options('themes', () => theme, i => { theme = i; showSketch(); });
options('input', () => mode, setMode);
options('language', () => japanese ? 1 : 0, i => { japanese = i; kit.setup(i); });
options('tint', () => tint, i => { tint = i; });

// ---- Keys under the panel
const board = $('board'), pads = [...document.querySelectorAll('.keys')];
function press(bits, down) {
  keys = down ? keys | bits : keys & ~bits;
  if (down) { tapped = bits; tapTime = 60; }   // a tap can be shorter than a frame
  for (const b of pads[mode].querySelectorAll('[data-key]')) b.classList.toggle('on', !!(keys & b.dataset.key));
}
function turn(n) { turns += n; angle += n * 18; board.querySelector('.knob').style.setProperty('--a', angle + 'deg'); }
function act(e) {
  const b = e.target.closest('.keys button');
  if (!b) return false;
  if (b.dataset.turn) turn(+b.dataset.turn); else press(+b.dataset.key, true);
  return true;
}
for (const pad of pads) {
  pad.onpointerdown = e => { if (act(e)) e.target.setPointerCapture(e.pointerId); };
  pad.onpointerup = pad.onpointercancel = () => press(7, false);
  pad.oncontextmenu = e => e.preventDefault();
}
board.onkeydown = e => {
  const bit = { ArrowUp: 1, ArrowDown: 2, Enter: 4, ' ': 4 }[e.key];
  if (!bit) return;
  e.preventDefault();
  if (bit === 4) { if (!e.repeat && !act(e)) press(4, true); }
  else if (mode === 1) turn(bit === 1 ? -1 : 1);
  else if (mode === 0) press(bit, true);
};
const release = () => press(7, false);
board.onkeyup = release; board.addEventListener('focusout', release); addEventListener('blur', release);
function setMode(i) {
  release(); mode = i; pads.forEach((p, n) => { p.hidden = n !== i; }); $('sketch-input').value = i; showSketch();
  board.setAttribute('aria-label', T.panel.label[i]); $('hint').textContent = T.panel.hint[i];
}

// ---- Sketch
function showSketch() { colour($('sketch'), sketch(PANELS[$('sketch-panel').value], INPUTS[mode], THEMES[theme]), 'cpp', T.highlight); }
$('sketch-panel').onchange = showSketch;
const showAgent = () => document.querySelectorAll('.agent').forEach((a, i) => { a.hidden = i !== +$('agent').value; });
$('agent').onchange = showAgent; showAgent();
$('sketch-input').onchange = e => $('input').querySelectorAll('button')[e.target.value].click();
for (const b of document.querySelectorAll('[data-copy]')) {
  const label = b.textContent;
  b.onclick = async () => {
    const from = $(b.dataset.copy);
    try { await navigator.clipboard.writeText(from.textContent); b.textContent = T.copied; }
    catch { getSelection().selectAllChildren(from); b.textContent = T.selected; }
    setTimeout(() => { b.textContent = label; }, 2000);
  };
}

// ---- Start
setMode(0);
$('real').width = 512; $('real').height = 256;
for (let i = 0; i < 120; i++) kit.step(16, 0, 0, 0, 0, 0);
// Bring each sample to a state worth looking at before it scrolls into view, a few per frame.
const cold = [...parts.map(p => p.id), 30, 31, 32];
function warm() {
  for (const id of cold.splice(0, 3)) for (let i = 1; i <= 120; i++) kit.specimen(id, id < 30 ? id : 1, id < 30 ? 0 : id - 30, i * 16, 16);
}
time = 1920;
new ResizeObserver(() => {
  themes.forEach(cv => fit(cv, 128)); fit($('screen'), $('glass').clientWidth - 16);
  parts.forEach(p => fit(p.cv, p.cv.parentElement.clientWidth)); draw(true);
}).observe($('glass'));
parts.forEach(p => io.observe(p.cv));
let last = 0;
requestAnimationFrame(function frame(now) {
  dt = Math.min(50, now - last || 16); last = now; time += dt;
  const warming = cold.length > 0;
  if (warming) warm();
  kit.step(dt, product, theme, mode, keys | tapped, turns); turns = 0;
  if ((tapTime -= dt) <= 0) tapped = 0;
  draw(warming);
  requestAnimationFrame(frame);
});
document.documentElement.dataset.ready = '';   // ready.js shows the notice when this is missing after the page has loaded
