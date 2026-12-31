#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""python3 extras/test/site_test.py: what extras/web/site.py stops for, and what it only warns about. It builds the site in a copy of the repository that each test changes first."""
import json, pathlib, re, shutil, subprocess, sys, tempfile, unittest
from datetime import date, timedelta

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent


class Site(unittest.TestCase):
    def setUp(self):
        self.copy = pathlib.Path(tempfile.mkdtemp(prefix="tenbyo-site-"))
        self.addCleanup(shutil.rmtree, self.copy, True)
        names = subprocess.run(["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard"], cwd=ROOT, capture_output=True, text=True, check=True).stdout.split("\0")
        for name in filter(None, names):
            if (ROOT / name).is_file(): (self.copy / name).parent.mkdir(parents=True, exist_ok=True); shutil.copy2(ROOT / name, self.copy / name)

    def build(self):
        return subprocess.run([sys.executable, str(self.copy / "extras/web/site.py")], cwd=self.copy, capture_output=True, text=True)

    def edit(self, name, change):
        path = self.copy / name; path.write_text(change(path.read_text("utf-8")), "utf-8")

    def expires(self, days):
        self.edit("extras/web/static/.well-known/security.txt", lambda t: re.sub(r"Expires: \S+", f"Expires: {date.today() + timedelta(days=days)}T00:00:00.000Z", t))

    def test_when_nothing_is_changed_the_site_is_built_without_a_warning(self):
        r = self.build(); self.assertEqual(r.returncode, 0, r.stderr); self.assertNotIn("Extend Expires", r.stdout)
        self.assertTrue((self.copy / "extras/web/dist/index.html").exists() and (self.copy / "extras/web/dist/ja/index.html").exists())

    def test_when_the_site_is_built_the_notices_kit_js_names_are_in_the_site_and_linked_from_both_pages(self):
        r = self.build(); self.assertEqual(r.returncode, 0, r.stderr); dist = self.copy / "extras/web/dist"
        head = "\n".join((dist / "kit.js").read_text("utf-8").split("\n", 3)[:3])
        for name in ("THIRD-PARTY.txt", "OFL.txt"):
            with self.subTest(name):
                self.assertIn(name, head); self.assertTrue((dist / name).is_file())
                for page in ("index.html", "ja/index.html"): self.assertIn(f'href="/{name}"', (dist / page).read_text("utf-8"))

    def test_when_the_japanese_text_lacks_an_entry_of_the_english_text_the_build_stops_and_builds_nothing(self):
        def drop(t): d = json.loads(t); del d["lead"]; return json.dumps(d, ensure_ascii=False)
        self.edit("extras/web/text/ja.json", drop)
        r = self.build(); self.assertNotEqual(r.returncode, 0); self.assertIn("do not have the same entries", r.stderr)
        self.assertFalse((self.copy / "extras/web/dist").exists())

    def test_when_an_entry_has_another_kind_of_value_in_the_other_language_the_build_stops(self):
        def other(t): d = json.loads(t); d["lead"] = [d["lead"]]; return json.dumps(d, ensure_ascii=False)
        self.edit("extras/web/text/en.json", other)
        r = self.build(); self.assertNotEqual(r.returncode, 0); self.assertIn("do not have the same entries", r.stderr)

    def test_when_the_extension_file_has_another_version_than_the_library_the_build_stops_and_names_the_files(self):
        self.edit("gemini-extension.json", lambda t: re.sub(r'"version": "[^"]+"', '"version": "0.0.1"', t))
        r = self.build(); self.assertNotEqual(r.returncode, 0); self.assertIn("gemini-extension.json has another version than library.properties", r.stderr)

    def test_when_a_readme_lacks_an_install_command_the_page_offers_the_build_stops_and_names_the_readme_and_the_command(self):
        agents = json.loads((ROOT / "extras/web/agents.json").read_text("utf-8")); command = next(c for c in agents[0]["skill"].split("\n") if c)
        for readme in ("README.md", "README.ja.md"):
            with self.subTest(readme):
                self.setUp()
                self.edit(readme, lambda t: t.replace(command, "removed"))
                r = self.build(); self.assertNotEqual(r.returncode, 0); self.assertIn(f"{readme} does not have", r.stderr); self.assertIn(command, r.stderr)

    def test_when_security_txt_expires_in_under_30_days_the_build_says_to_extend_it_but_still_finishes(self):
        self.expires(29); r = self.build()
        self.assertEqual(r.returncode, 0, r.stderr); self.assertIn("Extend Expires in static/.well-known/security.txt", r.stdout)

    def test_when_security_txt_expires_in_30_days_or_more_the_build_does_not_warn(self):
        self.expires(30); r = self.build(); self.assertEqual(r.returncode, 0, r.stderr); self.assertNotIn("Extend Expires", r.stdout)

    def test_when_security_txt_has_already_expired_the_build_says_to_extend_it(self):
        self.expires(-1); r = self.build(); self.assertEqual(r.returncode, 0, r.stderr); self.assertIn("Extend Expires", r.stdout)


if __name__ == "__main__": unittest.main()
