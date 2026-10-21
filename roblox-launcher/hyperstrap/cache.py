"""Fleasion-style asset replacement through the Roblox asset cache.

Roblox stores every downloaded asset (decals, sky textures, sounds, meshes)
as a file named by a hash. Replacing such a file with your own content makes
the game load yours instead — only on your PC, nobody else sees it.

Workflow: join a game, open the "Ассеты" tab, find the freshly cached file
(newest first, with previews), assign a replacement. The rule is stored by
the file's hash and re-applied on every launch and while the game runs.
"""
import shutil
import threading
import time
from dataclasses import dataclass
from pathlib import Path
from typing import Callable, Optional

from . import paths

MAGICS = [
    (b"\x89PNG", "png"),
    (b"\xff\xd8\xff", "jpg"),
    (b"\xabKTX", "ktx"),
    (b"DDS ", "dds"),
    (b"OggS", "ogg"),
    (b"ID3", "mp3"),
    (b"RIFF", "wav"),
    (b"<roblox!", "rbxm"),
    (b"<roblox", "rbxmx"),
    (b"version ", "mesh"),
    (b"\x28\xb5\x2f\xfd", "zstd"),
]
HEADER_MAGIC = b"RBXH"   # old %TEMP%/Roblox/http format: header, then content
SNIFF = 4096
SKIP_SUFFIXES = {".db", ".db-wal", ".db-shm", ".tmp", ".lock", ".log"}


@dataclass
class CacheEntry:
    path: Path
    kind: str      # png/jpg/ogg/... or "?" if unknown
    offset: int    # where the asset bytes start inside the file
    size: int
    mtime: float

    @property
    def name(self) -> str:
        return self.path.name


def detect(head: bytes) -> tuple[str, int]:
    for magic, kind in MAGICS:
        if head.startswith(magic):
            return kind, 0
    if head.startswith(HEADER_MAGIC):
        best = None
        for magic, kind in MAGICS:
            i = head.find(magic, len(HEADER_MAGIC))
            if i != -1 and (best is None or i < best[1]):
                best = (kind, i)
        if best:
            return best
    return "?", 0


def find_cache_dir(override: str = "") -> Optional[Path]:
    if override and Path(override).is_dir():
        return Path(override)
    for d in paths.CACHE_DIRS:
        if d.is_dir():
            return d
    return None


def _iter_files(cache_dir: Path):
    for f in cache_dir.rglob("*"):
        if f.is_file() and f.suffix.lower() not in SKIP_SUFFIXES:
            yield f


def read_entry(f: Path) -> Optional[CacheEntry]:
    try:
        st = f.stat()
        with open(f, "rb") as fh:
            head = fh.read(SNIFF)
    except OSError:
        return None
    kind, offset = detect(head)
    return CacheEntry(f, kind, offset, st.st_size - offset, st.st_mtime)


def _mtime(f: Path) -> float:
    try:
        return f.stat().st_mtime
    except OSError:  # removed by Roblox mid-scan
        return 0.0


def scan(cache_dir: Path, kinds: Optional[set] = None, limit: int = 300) -> list[CacheEntry]:
    files = sorted(_iter_files(cache_dir), key=_mtime, reverse=True)
    out = []
    for f in files:
        e = read_entry(f)
        if e and (not kinds or e.kind in kinds):
            out.append(e)
            if len(out) >= limit:
                break
    return out


def asset_bytes(entry: CacheEntry) -> bytes:
    return entry.path.read_bytes()[entry.offset:]


def export(entry: CacheEntry, dest: Path) -> None:
    dest.write_bytes(asset_bytes(entry))


def _locate(cache_dir: Path, name: str) -> Optional[Path]:
    direct = [cache_dir / name, cache_dir / name[:2] / name]
    for p in direct:
        if p.is_file():
            return p
    for p in cache_dir.rglob(name):
        if p.is_file():
            return p
    return None


def store_replacement(source: Path) -> Path:
    """Copy the user's file into AssetReplacements so the rule survives moves."""
    paths.ASSETS.mkdir(parents=True, exist_ok=True)
    dest = paths.ASSETS / source.name
    if source.resolve() != dest.resolve():
        shutil.copy2(source, dest)
    return dest


def apply_one(cache_file: Path, replacement: Path) -> bool:
    """Write the replacement into the cache file. Returns True if it changed."""
    try:
        data = cache_file.read_bytes()
        new = replacement.read_bytes()
    except OSError:
        return False
    _, offset = detect(data[:SNIFF])
    target = data[:offset] + new
    if data == target:
        return False
    try:
        cache_file.write_bytes(target)
        return True
    except OSError:  # Roblox is holding the file; the watcher will retry
        return False


def apply_rules(cache_dir: Path, rules: dict) -> int:
    changed = 0
    for name, repl in rules.items():
        f = _locate(cache_dir, name)
        if f and Path(repl).is_file() and apply_one(f, Path(repl)):
            changed += 1
    return changed


def drop_cached(cache_dir: Path, name: str) -> None:
    """Undo a rule: delete the cache file, Roblox re-downloads the original."""
    f = _locate(cache_dir, name)
    if f:
        try:
            f.unlink()
        except OSError:
            pass


class RuleWatcher(threading.Thread):
    """Keeps replacements in place while Roblox runs (it may rewrite the cache)."""

    def __init__(self, cache_dir: Path, rules: dict, alive: Callable[[], bool], interval: float = 1.0):
        super().__init__(daemon=True)
        self.cache_dir, self.rules, self.alive, self.interval = cache_dir, dict(rules), alive, interval

    def run(self) -> None:
        while self.alive():
            apply_rules(self.cache_dir, self.rules)
            time.sleep(self.interval)
