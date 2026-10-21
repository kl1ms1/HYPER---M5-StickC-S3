"""Where HyperStrap keeps its files on Windows (and a fallback for other OSes)."""
import os
from pathlib import Path

APP_NAME = "HyperStrap"


def _local_appdata() -> Path:
    env = os.environ.get("LOCALAPPDATA")
    if env:
        return Path(env)
    return Path.home() / ".local" / "share"


def _temp() -> Path:
    return Path(os.environ.get("TEMP") or os.environ.get("TMP") or "/tmp")


# Can be overridden for tests via HYPERSTRAP_HOME
ROOT = Path(os.environ.get("HYPERSTRAP_HOME") or (_local_appdata() / APP_NAME))

VERSIONS = ROOT / "Versions"        # installed Roblox client copies
DOWNLOADS = ROOT / "Downloads"      # package zip cache
MODS = ROOT / "Mods"                # free-form overlay, mirrors the client folder
SKYPACKS = ROOT / "SkyPacks"        # each subfolder = one sky (6 .tex files)
ASSETS = ROOT / "AssetReplacements" # files used by cache rules
LOGS = ROOT / "Logs"
SETTINGS_FILE = ROOT / "settings.json"
STATE_FILE = ROOT / "state.json"

# The official Roblox install (used as a fallback source)
OFFICIAL_VERSIONS = _local_appdata() / "Roblox" / "Versions"

# Roblox asset caches (old and new formats). Fleasion-style replacement works on these.
CACHE_DIRS = [
    _local_appdata() / "Roblox" / "rbx-storage",
    _temp() / "Roblox" / "http",
]


def ensure_dirs() -> None:
    for p in (ROOT, VERSIONS, DOWNLOADS, MODS, SKYPACKS, ASSETS, LOGS):
        p.mkdir(parents=True, exist_ok=True)
