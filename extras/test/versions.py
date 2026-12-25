# SPDX-License-Identifier: MIT
"""python3 extras/test/versions.py [--tag vX.Y.Z] [--root DIR]: stops unless every file that carries the version carries the same one, and the tag names it."""
import json
import re
import sys
from pathlib import Path

args = sys.argv[1:]
tag = args[args.index("--tag") + 1] if "--tag" in args else None
root = Path(args[args.index("--root") + 1]) if "--root" in args else Path(__file__).resolve().parents[2]

def read(name):
    return (root / name).read_text("utf-8")

versions = {
    "library.properties": re.search(r"^version=(.+)$", read("library.properties"), re.M),
    "src/Tenbyo.h": re.search(r'^#define TENBYO_VERSION "(.+)"$', read("src/Tenbyo.h"), re.M),
}
versions = {name: match[1] if match else None for name, match in versions.items()}
for name in ("library.json", "server.json", "gemini-extension.json"):
    versions[name] = json.loads(read(name)).get("version")
if tag is not None:
    versions["the tag"] = tag[1:] if tag.startswith("v") else None

if None in versions.values() or len(set(versions.values())) != 1:
    sys.exit("The files do not agree on the version:\n" + "\n".join(f"  {name}: {version}" for name, version in versions.items()))
print("version", versions["library.properties"], "in", ", ".join(versions))
