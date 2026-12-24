#!/usr/bin/env python3
"""Builds the website into extras/web/dist: / in English and /ja/ in Japanese, from text/*.json. Needs only Python.

Preview: python3 extras/web/site.py && python3 -m http.server -d extras/web/dist
"""
import html, json, re, shutil
from datetime import date
from pathlib import Path

WEB = Path(__file__).resolve().parent
OUT = WEB / "dist"
SITE = "https://tenbyo.koeda.me"
REPO = "https://github.com/koedame/Tenbyo"
INSTALL = "claude plugin marketplace add koedame/Tenbyo\nclaude plugin install koedame@Tenbyo"
TYPE = (8, 10, 17, 27)
esc = html.escape


def shape(v):
    """The structure of a text file without its words, to compare the languages."""
    if isinstance(v, dict): return {k: shape(x) for k, x in v.items()}
    if isinstance(v, list): return [shape(x) for x in v]
    return v if type(v) is int else type(v).__name__


def rules(items): return '<ul class="rules">' + "".join(f"<li><b>{a}</b>{b}</li>" for a, b in items) + "</ul>"


def options(t, key):
    label, names = t["options"][key]
    if key == "themes":
        buttons = "".join(f'<button type="button" id="theme{i}"><canvas aria-hidden="true"></canvas><b>{n}</b>{d}</button>' for i, (n, d) in enumerate(names))
        return f'<div class="themes" id="themes" role="group" aria-label="{label}">{buttons}</div>'
    buttons = "".join(f'<button type="button">{n}</button>' for n in names)
    return f'<div class="row"><span>{label}</span><div class="seg" id="{key}" role="group" aria-label="{label}">{buttons}</div></div>'


def keypads(k):
    key = lambda bit, label, text, cls="": f'<div><button type="button"{cls} data-key="{bit}" aria-label="{label}"></button>{text}</div>'
    turn = lambda n, sign, text: f'<div><button type="button" class="turn" data-turn="{n}" aria-label="{text}">{sign}</button>{text}</div>'
    pads = (key(1, k["up"], "▲ " + k["up"]) + key(2, k["down"], "▼ " + k["down"]) + key(4, k["okLabel"], k["ok"]),
            turn(-1, "↺", k["left"]) + key(4, k["knobLabel"], k["knob"], ' class="knob"') + turn(1, "↻", k["right"]),
            key(4, k["oneLabel"], k["one"]))
    return "".join(f'<div class="keys"{" hidden" if i else ""}>{p}</div>' for i, p in enumerate(pads))


def grid(t):
    out = ""
    for name, parts in t["groups"]:
        out += f"<h3>{name}</h3>"
        for i, title, text, code in parts:
            out += (f'<article><canvas data-part="{i}" role="img" aria-label="{t["components"]["sample"].format(title)}"></canvas>'
                    f"<h4>{title}</h4><p>{text}</p><code>{esc(code, False)}</code></article>")
    return out


def head(t):
    url = SITE + t["path"]
    alternates = "".join(f'<link rel="alternate" hreflang="{l}" href="{SITE}{p}">' for l, p in (("en", "/"), ("ja", "/ja/"), ("x-default", "/")))
    data = {"@context": "https://schema.org", "@type": "SoftwareSourceCode", "name": "Tenbyo", "url": url, "description": t["description"],
            "codeRepository": REPO, "programmingLanguage": "C++", "runtimePlatform": ["Arduino", "ESP-IDF", "Linux"], "license": REPO + "/blob/main/LICENSE",
            "inLanguage": t["lang"], "image": SITE + "/og.png", "author": {"@type": "Organization", "name": "koedame", "url": "https://koeda.me/"}}
    og = {"og:type": "website", "og:site_name": "Tenbyo", "og:title": t["title"], "og:description": t["description"], "og:url": url,
          "og:locale": t["locale"], "og:image": SITE + "/og.png", "og:image:width": "1200", "og:image:height": "630", "og:image:alt": "Tenbyo"}
    return (f'<title>{t["title"]}</title><meta name="description" content="{esc(t["description"])}">\n<link rel="canonical" href="{url}">{alternates}\n'
            f'<link rel="alternate" type="text/markdown" href="{t["path"]}index.md">\n'
            + "".join(f'<meta property="{k}" content="{esc(v)}">' for k, v in og.items()) + '<meta name="twitter:card" content="summary_large_image">\n'
            f'<script type="application/ld+json">{json.dumps(data, ensure_ascii=False)}</script>')


def page(t):
    s, st, a = t["size"], t["start"], t["agents"]
    plan = f'<div class="h">{s["header"]}</div><div class="h">16px</div>' + "".join(f'<div>{s["row"].format(i)}</div><div>12px</div>' for i in range(1, 5))
    kinds = "".join(f'<div><span>{n}</span><i class="px{px}"></i><span>{px * .17:.1f}mm</span></div>' for n, px in zip(s["type"], TYPE))
    select = lambda items: "".join(f'<option value="{i}">{x}</option>' for i, x in enumerate(items))
    built = {
        "head": head(t), "grid": grid(t), "keypads": keypads(t["keys"]), "plan": plan, "type": kinds, "install": INSTALL, "repo": REPO,
        "size.rules": rules(s["rules"]), "settings.rules": rules(t["settings"]["rules"]), "settings.code": esc(t["settings"]["code"], False),
        "steps": "".join(f"<li>{x}</li>" for x in st["steps"]), "panels": select(st["panels"]), "inputs": select(t["options"]["input"][1]),
        "agents.other": a["other"].format(md=t["path"] + "index.md"), "facts": rules(t["facts"]["items"]),
        "text": json.dumps({k: t[k] for k in ("japanese", "copied", "selected")}, ensure_ascii=False),
        **{"options." + k: options(t, k) for k in t["options"]},
    }

    def fill(m):
        if m[1] in built: return built[m[1]]
        v = t
        for k in m[1].split("."): v = v[k]
        return v
    return re.sub(r"\{\{([\w.]+)\}\}", fill, (WEB / "page.html").read_text("utf-8"))


def markdown(t):
    md = lambda s: html.unescape(re.sub(r"</?(?:b|code)>", lambda m: "**" if m[0].endswith("b>") else "`",
                                       re.sub(r'<a href="([^"]+)">(.*?)</a>', lambda m: f"[{m[2]}]({SITE + m[1] if m[1][0] == '/' else m[1]})", s)))
    bullets = lambda items: "\n".join(f"- **{a}**: {md(b)}" for a, b in items)
    s, st, a, f = t["size"], t["start"], t["agents"], t["facts"]
    out = [f"# Tenbyo", t["lead"], t["status"], f"GitHub: {REPO}", f'## {a["title"]}', a["lead"], f"```sh\n{INSTALL}\n```", md(a["other"].format(md=t["path"] + "index.md").rsplit("。" if t["japanese"] else ". ", 2 if t["japanese"] else 1)[0]) + ("。" if t["japanese"] else "."),
           f'## {st["title"]}', md(st["lead"]),
           "\n".join(f"{i}. {md(x)}" for i, x in enumerate(st["steps"][:3], 1)), md(st["dark"]),
           f'## {t["components"]["title"]}']
    for name, parts in t["groups"]:
        out += [f"### {name}"] + [f"**{n}**: {d}\n\n```cpp\n{c}\n```" for _, n, d, c in parts]
    out += [f'## {s["title"]}', s["lead"], bullets(s["rules"]), f'## {t["settings"]["title"]}', t["settings"]["lead"],
            f'```cpp\n{t["settings"]["code"]}\n```', bullets(t["settings"]["rules"]), f'## {f["title"]}', bullets(f["items"]), md(t["footer"]["license"])]
    return "\n\n".join(out) + "\n"


def main():
    en, ja = (json.loads((WEB / "text" / f"{l}.json").read_text("utf-8")) for l in ("en", "ja"))
    drop = lambda t: shape({k: v for k, v in t.items() if k != "japanese"})
    if drop(en) != drop(ja): raise SystemExit("text/en.json and text/ja.json do not have the same entries")
    shutil.rmtree(OUT, ignore_errors=True)
    shutil.copytree(WEB / "static", OUT)
    for name in ("style.css", "app.js", "sketch.js", "kit.js"): shutil.copy(WEB / name, OUT)
    shutil.copy(WEB.parent / "fonts/OFL.txt", OUT)
    for t in (en, ja):
        d = OUT / t["path"].strip("/"); d.mkdir(exist_ok=True)
        (d / "index.html").write_text(page(t), "utf-8"); (d / "index.md").write_text(markdown(t), "utf-8")
    (OUT / "llms.txt").write_text(f"""# Tenbyo

> {en["description"]}

{en["status"]}

## Docs

- [Overview]({SITE}/index.md): installation, every component with its call, layout rules and requirements
- [Overview in Japanese]({SITE}/ja/index.md)
- [Skill for coding agents](https://raw.githubusercontent.com/koedame/Tenbyo/main/skills/tenbyo/SKILL.md): how to build screens with Tenbyo
- [README](https://raw.githubusercontent.com/koedame/Tenbyo/main/README.md)
- [Source code]({REPO})
""", "utf-8")
    urls = "".join(f"<url><loc>{SITE}{p}</loc></url>" for p in ("/", "/ja/"))
    (OUT / "sitemap.xml").write_text(f'<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">{urls}</urlset>\n', "utf-8")
    expires = date.fromisoformat(re.search(r"Expires: (\S{10})", (OUT / ".well-known/security.txt").read_text())[1])
    if (expires - date.today()).days < 30: print("Extend Expires in static/.well-known/security.txt")
    print(OUT)


if __name__ == "__main__": main()
