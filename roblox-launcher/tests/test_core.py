"""Offline tests for everything except the window. Run: python -m unittest discover tests"""
import hashlib
import io
import json
import os
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

HOME = tempfile.mkdtemp()
os.environ["HYPERSTRAP_HOME"] = HOME
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

from hyperstrap import cache, config, deployment, fastflags, mods, paths  # noqa: E402


def make_zip(files: dict) -> bytes:
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w") as z:
        for name, data in files.items():
            z.writestr(name, data)
    return buf.getvalue()


class DeploymentTest(unittest.TestCase):
    def test_manifest(self):
        pk = deployment.parse_manifest("v0\nRobloxApp.zip\nabc\n10\n20\nssl.zip\ndef\n1\n2\n")
        self.assertEqual([p.name for p in pk], ["RobloxApp.zip", "ssl.zip"])
        self.assertEqual(pk[0].size, 20)
        with self.assertRaises(ValueError):
            deployment.parse_manifest("v1\n")

    def test_install_with_fake_cdn(self):
        zips = {
            "RobloxApp.zip": make_zip({"RobloxPlayerBeta.exe": b"exe"}),
            "content-sky.zip": make_zip({"sky512_up.tex": b"sky"}),
            "evil.zip": make_zip({"x": b"ignored, not in map"}),
        }
        manifest = "v0\n" + "".join(
            f"{n}\n{hashlib.md5(d).hexdigest()}\n{len(d)}\n{len(d) * 2}\n" for n, d in zips.items())
        ver = "version-test123"

        def fake_get(url, timeout=30):
            assert url.endswith(f"{ver}-rbxPkgManifest.txt"), url
            return manifest.encode()

        def fake_download(url, dest, on_bytes):
            name = url.split(f"{ver}-", 1)[1]
            dest.write_bytes(zips[name])
            on_bytes(len(zips[name]))

        deployment._get, deployment._download = fake_get, fake_download
        steps = []
        d = deployment.install_version(ver, progress=lambda m, p: steps.append(p))
        self.assertEqual((d / "RobloxPlayerBeta.exe").read_bytes(), b"exe")
        self.assertEqual((d / "content/sky/sky512_up.tex").read_bytes(), b"sky")
        self.assertTrue((d / "AppSettings.xml").exists())
        self.assertFalse((d / "x").exists())
        self.assertEqual(steps[-1], 1.0)

    def test_zip_slip(self):
        z = Path(HOME) / "slip.zip"
        z.write_bytes(make_zip({"../../escaped.txt": b"no"}))
        t = Path(HOME) / "slip_target"
        deployment.extract_package(z, t)
        self.assertFalse((Path(HOME) / "escaped.txt").exists())


class ModsTest(unittest.TestCase):
    def test_apply_and_restore(self):
        v = Path(HOME) / "Versions" / "version-mods"
        (v / "content/sky").mkdir(parents=True)
        (v / "content/sky/sky512_up.tex").write_bytes(b"stock")
        fam = v / "content/fonts/families"
        fam.mkdir(parents=True)
        (fam / "Arial.json").write_text(json.dumps(
            {"name": "Arial", "faces": [{"name": "Regular", "assetId": "rbxasset://fonts/arial.ttf"}]}))

        pack = paths.SKYPACKS / "Space"
        pack.mkdir(parents=True)
        (pack / "sky512_up.tex").write_bytes(b"space")
        font = Path(HOME) / "my.ttf"
        font.write_bytes(b"font")
        (paths.MODS / "content/sounds").mkdir(parents=True)
        (paths.MODS / "content/sounds/ouch.ogg").write_bytes(b"oof")

        s = config.Settings(sky_pack="Space", custom_font=str(font))
        mods.apply(v, s)
        self.assertEqual((v / "content/sky/sky512_up.tex").read_bytes(), b"space")
        self.assertEqual((v / "content/fonts/CustomFont.ttf").read_bytes(), b"font")
        face = json.loads((fam / "Arial.json").read_text())["faces"][0]
        self.assertEqual(face["assetId"], "rbxasset://fonts/CustomFont.ttf")
        self.assertEqual((v / "content/sounds/ouch.ogg").read_bytes(), b"oof")

        # switching back to stock restores originals and removes added files
        (paths.MODS / "content/sounds/ouch.ogg").unlink()
        mods.apply(v, config.Settings())
        self.assertEqual((v / "content/sky/sky512_up.tex").read_bytes(), b"stock")
        self.assertFalse((v / "content/fonts/CustomFont.ttf").exists())
        self.assertFalse((v / "content/sounds/ouch.ogg").exists())
        face = json.loads((fam / "Arial.json").read_text())["faces"][0]
        self.assertEqual(face["assetId"], "rbxasset://fonts/arial.ttf")


class FlagsTest(unittest.TestCase):
    def test_presets_roundtrip(self):
        f = {}
        for title, (_, options) in fastflags.PRESETS.items():
            for label in options:
                f = fastflags.apply_preset(f, title, label)
                self.assertEqual(fastflags.current_option(f, title), label, (title, label))
        for title, (_, options) in fastflags.PRESETS.items():
            f = fastflags.apply_preset(f, title, list(options)[0])
        self.assertEqual(f, {})

    def test_renderer_exclusive(self):
        f = fastflags.apply_preset({}, "Графический API", "Vulkan")
        f = fastflags.apply_preset(f, "Графический API", "OpenGL")
        self.assertEqual(f, {"FFlagDebugGraphicsPreferOpenGL": True})

    def test_parse(self):
        self.assertEqual(fastflags.parse_json('{"A": 1}'), {"A": 1})
        with self.assertRaises(ValueError):
            fastflags.parse_json("[1]")


class CacheTest(unittest.TestCase):
    def setUp(self):
        self.dir = Path(tempfile.mkdtemp())

    def test_detect(self):
        self.assertEqual(cache.detect(b"\x89PNG...."), ("png", 0))
        self.assertEqual(cache.detect(b"RBXH\x00\x10https://x\x00OggS..."), ("ogg", 16))
        self.assertEqual(cache.detect(b"garbage"), ("?", 0))

    def test_rules_raw_and_header(self):
        (self.dir / "ab").mkdir()
        raw = self.dir / "ab" / "abcdef"
        raw.write_bytes(b"\x89PNG old image")
        hdr = self.dir / "fff"
        hdr.write_bytes(b"RBXH header \x89PNG old")
        repl = Path(tempfile.mkdtemp()) / "new.png"
        repl.write_bytes(b"\x89PNG NEW")

        rules = {"abcdef": str(repl), "fff": str(repl)}
        self.assertEqual(cache.apply_rules(self.dir, rules), 2)
        self.assertEqual(raw.read_bytes(), b"\x89PNG NEW")
        self.assertEqual(hdr.read_bytes(), b"RBXH header \x89PNG NEW")
        self.assertEqual(cache.apply_rules(self.dir, rules), 0)  # idempotent

        entries = cache.scan(self.dir, {"png"})
        self.assertEqual({e.name for e in entries}, {"abcdef", "fff"})
        self.assertEqual(cache.asset_bytes([e for e in entries if e.name == "fff"][0]), b"\x89PNG NEW")

        cache.drop_cached(self.dir, "abcdef")
        self.assertFalse(raw.exists())


if __name__ == "__main__":
    unittest.main()
