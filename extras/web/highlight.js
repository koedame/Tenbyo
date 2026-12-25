export function tokens(code, lang, rules) {
  const list = rules[lang];
  const re = new RegExp(list.map(([, pattern]) => `(${pattern})`).join('|'), 'gm');
  const out = [];
  let at = 0;
  for (const m of code.matchAll(re)) {
    if (!m[0]) continue;
    if (m.index > at) out.push([null, code.slice(at, m.index)]);
    out.push([list[m.findIndex((x, i) => i && x !== undefined) - 1][0], m[0]]);
    at = m.index + m[0].length;
  }
  if (at < code.length) out.push([null, code.slice(at)]);
  return out;
}

export function paint(element, code, lang, rules) {
  element.replaceChildren(...tokens(code, lang, rules).map(([kind, text]) => {
    if (!kind) return document.createTextNode(text);
    const span = document.createElement('span');
    span.className = kind;
    span.textContent = text;
    return span;
  }));
}
