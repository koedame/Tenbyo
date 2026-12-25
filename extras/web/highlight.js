const escape = s => s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');

export function highlight(code, lang, rules) {
  const list = rules[lang];
  const re = new RegExp(list.map(([, pattern]) => `(${pattern})`).join('|'), 'gm');
  let out = '', at = 0;
  for (const m of code.matchAll(re)) {
    if (!m[0]) continue;
    const kind = list[m.findIndex((x, i) => i && x !== undefined) - 1][0];
    out += `${escape(code.slice(at, m.index))}<span class="${kind}">${escape(m[0])}</span>`;
    at = m.index + m[0].length;
  }
  return out + escape(code.slice(at));
}
