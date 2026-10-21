"""User settings and launcher state, stored as JSON next to the app data."""
import json
from dataclasses import asdict, dataclass, field
from pathlib import Path

from . import paths


@dataclass
class Settings:
    channel: str = "LIVE"
    auto_update: bool = True
    sky_pack: str = ""               # folder name in SkyPacks, "" = stock sky
    custom_font: str = ""            # path to .ttf/.otf, "" = stock fonts
    cursor_png: str = ""             # path to .png, "" = stock cursor
    fast_flags: dict = field(default_factory=dict)
    # Fleasion-style rules: cache file name (hash) -> replacement file path
    cache_rules: dict = field(default_factory=dict)
    cache_dir: str = ""              # "" = autodetect
    close_launcher_on_start: bool = True


def _load_json(path: Path) -> dict:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}


def _save_json(path: Path, data: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(".tmp")
    tmp.write_text(json.dumps(data, indent=2, ensure_ascii=False), encoding="utf-8")
    tmp.replace(path)


def load_settings() -> Settings:
    raw = _load_json(paths.SETTINGS_FILE)
    known = {k: v for k, v in raw.items() if k in Settings.__dataclass_fields__}
    return Settings(**known)


def save_settings(s: Settings) -> None:
    _save_json(paths.SETTINGS_FILE, asdict(s))


def load_state() -> dict:
    return _load_json(paths.STATE_FILE)


def save_state(state: dict) -> None:
    _save_json(paths.STATE_FILE, state)
