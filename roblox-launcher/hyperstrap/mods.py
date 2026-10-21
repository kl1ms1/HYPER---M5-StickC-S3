"""Overlay mods onto the client folder (Bloxstrap-style), reversibly.

Every launch first restores the files changed last time, then lays the
current overlay on top. Originals live in <version>/.hyperstrap/backup.

Layers, later ones win:
  sky pack   -> content/sky/
  cursor     -> content/textures/Cursors/KeyboardMouse/
  font       -> content/fonts/CustomFont.* + rewritten families/*.json
  Mods/      -> mirrored 1:1 onto the client folder
"""
import json
import shutil
from pathlib import Path
from typing import Union

from . import paths
from .config import Settings

SKY_FILES = [f"sky512_{s}.tex" for s in ("bk", "dn", "ft", "lf", "rt", "up")]
CURSOR_DIR = "content/textures/Cursors/KeyboardMouse"
CURSOR_FILES = ["ArrowCursor.png", "ArrowFarCursor.png"]
FONT_DIR = "content/fonts"

Source = Union[Path, bytes]


def _meta(version_dir: Path) -> Path:
    return version_dir / ".hyperstrap"


def list_sky_packs() -> list[str]:
    if not paths.SKYPACKS.is_dir():
        return []
    return sorted(d.name for d in paths.SKYPACKS.iterdir() if d.is_dir())


def restore(version_dir: Path) -> None:
    meta = _meta(version_dir)
    record = meta / "applied.json"
    try:
        applied = json.loads(record.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return
    backup = meta / "backup"
    for rel in applied.get("replaced", []):
        src = backup / rel
        if src.exists():
            shutil.copy2(src, version_dir / rel)
    for rel in applied.get("created", []):
        (version_dir / rel).unlink(missing_ok=True)
    shutil.rmtree(backup, ignore_errors=True)
    record.unlink(missing_ok=True)


def _font_overlay(version_dir: Path, font: Path) -> dict[str, Source]:
    out: dict[str, Source] = {}
    target_name = "CustomFont" + font.suffix.lower()
    out[f"{FONT_DIR}/{target_name}"] = font
    families = version_dir / FONT_DIR / "families"
    if families.is_dir():
        for fam in families.glob("*.json"):
            try:
                data = json.loads(fam.read_text(encoding="utf-8"))
            except (OSError, ValueError):
                continue
            for face in data.get("faces", []):
                face["assetId"] = f"rbxasset://fonts/{target_name}"
            out[f"{FONT_DIR}/families/{fam.name}"] = json.dumps(data, indent=2).encode()
    return out


def build_overlay(version_dir: Path, s: Settings) -> dict[str, Source]:
    overlay: dict[str, Source] = {}

    if s.sky_pack:
        pack = paths.SKYPACKS / s.sky_pack
        for f in pack.glob("*.tex"):
            overlay[f"content/sky/{f.name}"] = f

    if s.cursor_png and Path(s.cursor_png).is_file():
        for name in CURSOR_FILES:
            overlay[f"{CURSOR_DIR}/{name}"] = Path(s.cursor_png)

    if s.custom_font and Path(s.custom_font).is_file():
        overlay.update(_font_overlay(version_dir, Path(s.custom_font)))

    if paths.MODS.is_dir():
        for f in paths.MODS.rglob("*"):
            if f.is_file():
                overlay[f.relative_to(paths.MODS).as_posix()] = f

    return overlay


def apply(version_dir: Path, s: Settings) -> int:
    """Restore the stock client, then apply the overlay. Returns files changed."""
    restore(version_dir)
    overlay = build_overlay(version_dir, s)
    meta = _meta(version_dir)
    backup = meta / "backup"
    replaced, created = [], []

    for rel, src in overlay.items():
        dst = version_dir / rel
        if dst.exists():
            b = backup / rel
            b.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(dst, b)
            replaced.append(rel)
        else:
            created.append(rel)
        dst.parent.mkdir(parents=True, exist_ok=True)
        if isinstance(src, bytes):
            dst.write_bytes(src)
        else:
            shutil.copy2(src, dst)

    meta.mkdir(parents=True, exist_ok=True)
    (meta / "applied.json").write_text(
        json.dumps({"replaced": replaced, "created": created}, indent=2), encoding="utf-8")
    return len(overlay)
