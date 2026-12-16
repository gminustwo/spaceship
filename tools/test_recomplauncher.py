#!/usr/bin/env python3
"""Manifest contracts and optional runtime smoke tests; never require game content."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = ROOT / "recomplauncher.json"  # Spaceship: Pikmin 1 and 2, a pack of two games
MANIFEST3 = ROOT / "recomplauncher3.json"  # Spaceship 3: Pikmin 3 Deluxe (make dist PACKAGE=3 ships it as recomplauncher.json)
SCHEMA = EXE = PARSER = None
# each program: its manifest, its program's name, its data folder on Linux, its games' keys (runtime/title.c)
PROGRAMS = [(MANIFEST, "spaceship", "Spaceship.AppImage", ["spaceship1", "spaceship2"]),
            (MANIFEST3, "spaceship3", "Spaceship3.AppImage", ["spaceship3"])]


def load_manifest(path=MANIFEST):
    return json.loads(path.read_text(encoding="utf-8"))


def title_build_ids():
    """runtime/title.c: each game's key and the build id its setup accepts."""
    text = (ROOT / "runtime/title.c").read_text(encoding="utf-8")
    out = {}
    for key, ids in re.findall(r'\{"(spaceship\d)",[^{]*\{([^}]*)\}', text):
        out[key] = "".join(b.strip()[2:] for b in ids.split(","))
    return out


class ManifestTests(unittest.TestCase):
    def test_one_file_starts_windows_and_linux(self):
        for path, exe, appimage, _ in PROGRAMS:
            m = load_manifest(path)
            self.assertEqual(m["repo"], "gminustwo/" + exe)
            # The exe is tried first; the AppImage name is rebound by the launcher to the downloaded file.
            self.assertEqual(m["start"]["program"], [exe + ".exe", appimage])
            self.assertEqual(m["prepare"]["program"], m["start"]["program"])

    def test_done_is_the_file_the_game_writes(self):
        # Issue #113: --prepare writes the file --done names once the game is ready, and --play removes it when the
        # game isn't set up any more; prepare.done must name that same file (in the launcher's {data}: the game's own
        # files are in a different place on Windows and Linux, and prepare.done takes one list for both).
        for path, *_ in PROGRAMS:
            m = load_manifest(path)
            done = m["prepare"]["done"]
            self.assertEqual(len(done), 1)
            self.assertTrue(done[0].startswith("{data}/"))
            self.assertIn("--done=" + done[0], m["prepare"]["args"])
            self.assertIn("--done=" + done[0], m["start"]["args"])

    def test_no_prepare_timeout(self):
        # RecompLauncher has no time limit on the step any more (only an hour with no output stops it), and its
        # schema no longer has the field.
        for path, *_ in PROGRAMS:
            self.assertNotIn("timeout", load_manifest(path)["prepare"])

    def test_build_id_check_matches_the_game(self):
        # The launcher refuses another version when the folder is picked; it must be the build the setup accepts.
        ids = title_build_ids()
        m = load_manifest(MANIFEST)
        self.assertEqual([i["check"] for i in m["inputs"]],
                         [{"nup_build_id": ids["spaceship1"]}, {"nup_build_id": ids["spaceship2"]}])
        self.assertEqual(load_manifest(MANIFEST3)["inputs"][0]["check"], {"nup_build_id": ids["spaceship3"]})

    def test_each_game_its_input_and_setup_argument(self):
        # Spaceship is a pack: a tile per game, each with its own optional copy, set up by --<game>=<folder>
        # (runtime/launcher_cli.c) - one game is enough
        m = load_manifest(MANIFEST)
        games = {g["id"]: g for g in m["games"]}
        for gid, key in (("pikmin1", "spaceship1"), ("pikmin2", "spaceship2")):
            self.assertEqual(games[gid]["args"], ["--title=" + key])
            self.assertEqual(games[gid]["inputs"], [gid])
            self.assertIn("--%s={input:%s}" % (key, gid), m["prepare"]["args"])
        self.assertTrue(all(i.get("optional") for i in m["inputs"]))
        m3 = load_manifest(MANIFEST3)
        self.assertNotIn("games", m3)
        self.assertIn("--game={input:game}", m3["prepare"]["args"])

    def test_matches_the_schema(self):
        if not SCHEMA: self.skipTest("pass --schema to validate against the published schema")
        import jsonschema
        for path, *_ in PROGRAMS:
            jsonschema.Draft7Validator(json.loads(SCHEMA.read_text(encoding="utf-8"))).validate(load_manifest(path))

    def test_only_a_package_or_extracted_folder_no_keys(self):
        # The extracted folders, or a .nup package (the same files packed, nothing encrypted: runtime/nup.c)
        for path, *_ in PROGRAMS:
            m = load_manifest(path)
            for i in m["inputs"]:
                self.assertEqual(i["formats"], [{"type": "file", "extensions": ["nup"]}, {"type": "folder"}])
            self.assertFalse(any(i.get("role") == "key" for i in m["inputs"]))
            text = json.dumps(m).lower()
            for word in ("prod.keys", "title.keys", "prod-keys", "--keys"):
                self.assertNotIn(word, text)

    def test_data_roots_match_the_game(self):
        # runtime/paths.c: next to the exe on Windows, ~/.local/share/<spaceship or spaceship3> on Linux; saves in
        # user/<game>/save, settings user/spaceship.ini. No --data-root is passed, so the game picks the same folder
        # the launcher reads.
        for path, exe, _, keys in PROGRAMS:
            m = load_manifest(path)
            self.assertFalse(any("--data-root" in a for a in m["start"]["args"] + m["prepare"]["args"]))
            self.assertEqual(m["saves"], ["{install}/user/%s/save" % k for k in keys] +
                             ["{local}/%s/user/%s/save" % (exe, k) for k in keys])
            files = m["config"][0]["file"]
            self.assertEqual(files[0], {"path": "{install}/user/spaceship.ini", "if": "{install}/%s.exe" % exe})
            self.assertEqual(files[-1], {"path": "{local}/%s/user/spaceship.ini" % exe})
            for name in ("saves", "logs", "data"):
                places = m["folders"][name]
                self.assertEqual(places[0]["if"], "{install}/%s.exe" % exe)
                self.assertNotIn("if", places[-1])

    def test_options_match_real_ini_keys(self):
        text = (ROOT / "runtime/settings.c").read_text(encoding="utf-8")
        runtime_keys = set(re.findall(r'put\(o, "([a-z_][a-z_0-9]*) = ', text))
        # Some are written in the same format string after a newline.
        runtime_keys.update(re.findall(r'\\n([a-z_][a-z_0-9]*) = ', text))
        for path, *_ in PROGRAMS:
            m = load_manifest(path)
            ids = [s["id"] for s in m["settings"]]
            self.assertEqual(len(ids), len(set(ids)))
            groups = {g["id"] for g in m["groups"]}
            for s in m["settings"]:
                if s.get("in") == "args": continue
                self.assertIn(s["id"], runtime_keys)
                if "slider" in s:
                    self.assertLess(s["slider"]["min"], s["slider"]["max"])
                    self.assertGreater(s["slider"]["step"], 0)
            self.assertTrue(groups <= {s.get("group") for s in m["settings"]})


@unittest.skipUnless(EXE, "pass --exe to run native headless smoke tests")
class RuntimeTests(unittest.TestCase):
    def run_cli(self, *args):
        with tempfile.TemporaryDirectory(prefix="prime setup α ") as d:
            root = Path(d)
            data = root / "data"
            data.mkdir()
            save = data / "save/save_0"
            save.mkdir(parents=True)
            sentinel = save / "keep.bin"
            sentinel.write_bytes(b"existing synthetic save")
            env = os.environ.copy()
            env.update(LARECOMP_DATA_ROOT=str(data), LARECOMP_SAVE_DIR=str(data / "save"),
                       APPIMAGE_EXTRACT_AND_RUN="1", SDL_VIDEODRIVER="invalid-driver", SDL_AUDIODRIVER="invalid-driver")
            for key in ("DISPLAY", "WAYLAND_DISPLAY", "LARECOMP_LAUNCHER_SETUP", "LARECOMP_LAUNCHER_EXTRACT"):
                env.pop(key, None)
            source = root / "game files β"
            source.mkdir()
            if "package-only" in args:  # a game package, which isn't read: refused as unusable
                (source / "synthetic.nsp").write_bytes(bytes(512))
                args = ()
            if "wrong-version" in args:
                (source / "exefs").mkdir()
                (source / "romfs/Worlds").mkdir(parents=True)
                (source / "exefs/main").write_bytes(bytes(128))
                (source / "exefs/main.npdm").write_bytes(b"fixture")
                args = ()
            r = subprocess.run([str(EXE), "--prepare", "--game=" + str(source), *args], cwd=root,
                               env=env, capture_output=True, text=True, timeout=30)
            self.assertNotEqual(r.returncode, 0)
            self.assertEqual(sentinel.read_bytes(), b"existing synthetic save")
            self.assertNotIn("video", r.stderr.lower())  # setup never attempts a window
            progress = [line for line in r.stdout.splitlines() if line.startswith("progress ")]
            self.assertTrue(progress, r.stderr)
            values = [float(line.split(" ", 2)[1]) for line in progress]
            self.assertEqual(values, sorted(values))
            self.assertTrue(all(0 <= x < 1 for x in values))
            log = data / "spaceship-setup.log"
            self.assertTrue(log.is_file())
            self.assertFalse((data / ".spaceship-setup-source").exists())
            return log.read_text()

    def test_empty_folder_fails_without_window_or_save_changes(self):
        self.assertIn("No game files", self.run_cli())

    def test_wrong_game_version_fails_without_window(self):
        self.assertIn("Wrong version", self.run_cli("wrong-version"))

    def test_folder_of_packages_is_refused(self):
        self.assertIn("can't be used", self.run_cli("package-only"))

    def test_package_file_and_key_options_are_refused(self):
        with tempfile.TemporaryDirectory(prefix="prime package ") as d:
            package = Path(d) / "synthetic.nsp"
            package.write_bytes(bytes(512))
            for args in (["--prepare", "--game=" + str(package)], ["--prepare", "--game=" + d, "--keys=" + str(package)]):
                r = subprocess.run([str(EXE), *args], capture_output=True, text=True, timeout=15)
                self.assertEqual(r.returncode, 2, args)

    def test_help_without_display(self):
        r = subprocess.run([str(EXE), "--help"], capture_output=True, text=True, timeout=15)
        self.assertEqual(r.returncode, 0)
        self.assertNotIn("keys", r.stdout.lower())


class ParserTests(unittest.TestCase):
    def test_native_parser(self):
        if not PARSER: self.skipTest("pass --parser to run compiled parser tests")
        with tempfile.TemporaryDirectory(prefix="prime args α ") as d:
            subprocess.run([str(PARSER), d], check=True)


if __name__ == "__main__":
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("--schema", type=Path)
    args.add_argument("--exe", type=lambda s: Path(s).resolve())
    args.add_argument("--parser", type=lambda s: Path(s).resolve())
    o, remaining = args.parse_known_args()
    SCHEMA, EXE, PARSER = o.schema, o.exe, o.parser
    # unittest decorators are evaluated before CLI arguments are parsed.
    if EXE:
        RuntimeTests.__unittest_skip__ = False
    unittest.main(argv=[os.sys.argv[0], *remaining])
