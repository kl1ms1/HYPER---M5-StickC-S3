"""Downloads and installs a private copy of the Roblox client, the way Bloxstrap does.

Flow:
  1. ask clientsettingscdn which version is live,
  2. fetch <version>-rbxPkgManifest.txt,
  3. download each package zip (md5-checked, cached),
  4. extract every zip into its folder from PACKAGE_MAP,
  5. write AppSettings.xml.

If the CDN cannot be reached, the newest official install is copied instead.
"""
import hashlib
import json
import shutil
import urllib.request
import zipfile
from dataclasses import dataclass
from pathlib import Path
from typing import Callable, Optional

from . import paths

CLIENT_VERSION_URL = "https://clientsettingscdn.roblox.com/v2/client-version/WindowsPlayer"
CDN_BASE = "https://setup.rbxcdn.com"
USER_AGENT = "HyperStrap/1.0"
PLAYER_EXE = "RobloxPlayerBeta.exe"

# zip name -> folder inside the version directory
PACKAGE_MAP = {
    "RobloxApp.zip": "",
    "redist.zip": "",
    "WebView2.zip": "",
    "shaders.zip": "shaders/",
    "ssl.zip": "ssl/",
    "WebView2RuntimeInstaller.zip": "WebView2RuntimeInstaller/",
    "content-avatar.zip": "content/avatar/",
    "content-configs.zip": "content/configs/",
    "content-fonts.zip": "content/fonts/",
    "content-sky.zip": "content/sky/",
    "content-sounds.zip": "content/sounds/",
    "content-textures2.zip": "content/textures/",
    "content-models.zip": "content/models/",
    "content-platform-fonts.zip": "PlatformContent/pc/fonts/",
    "content-platform-dictionaries.zip": "PlatformContent/pc/shared_compression_dictionaries/",
    "content-terrain.zip": "PlatformContent/pc/terrain/",
    "content-textures3.zip": "PlatformContent/pc/textures/",
    "extracontent-luapackages.zip": "ExtraContent/LuaPackages/",
    "extracontent-translations.zip": "ExtraContent/translations/",
    "extracontent-models.zip": "ExtraContent/models/",
    "extracontent-textures.zip": "ExtraContent/textures/",
    "extracontent-places.zip": "ExtraContent/places/",
}

APP_SETTINGS_XML = (
    '<?xml version="1.0" encoding="UTF-8"?>\r\n'
    "<Settings>\r\n"
    "\t<ContentFolder>content</ContentFolder>\r\n"
    "\t<BaseUrl>http://www.roblox.com</BaseUrl>\r\n"
    "</Settings>\r\n"
)

Progress = Callable[[str, float], None]  # (message, 0..1)


@dataclass
class Package:
    name: str
    md5: str
    packed_size: int
    size: int


def _get(url: str, timeout: int = 30) -> bytes:
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    with urllib.request.urlopen(req, timeout=timeout) as r:
        return r.read()


def _cdn(channel: str) -> str:
    if channel.upper() in ("", "LIVE", "PRODUCTION"):
        return CDN_BASE
    return f"{CDN_BASE}/channel/{channel.lower()}"


def latest_version(channel: str = "LIVE") -> str:
    url = CLIENT_VERSION_URL
    if channel.upper() not in ("", "LIVE", "PRODUCTION"):
        url += f"/channel/{channel}"
    data = json.loads(_get(url))
    return data["clientVersionUpload"]


def parse_manifest(text: str) -> list[Package]:
    lines = [l.strip() for l in text.splitlines() if l.strip()]
    if not lines or lines[0] != "v0":
        raise ValueError(f"Неизвестный формат манифеста: {lines[:1]}")
    body = lines[1:]
    if len(body) % 4:
        raise ValueError("Манифест обрезан")
    return [
        Package(body[i], body[i + 1], int(body[i + 2]), int(body[i + 3]))
        for i in range(0, len(body), 4)
    ]


def _md5(path: Path) -> str:
    h = hashlib.md5()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def _download(url: str, dest: Path, on_bytes: Callable[[int], None]) -> None:
    tmp = dest.with_suffix(dest.suffix + ".part")
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    with urllib.request.urlopen(req, timeout=60) as r, open(tmp, "wb") as f:
        while chunk := r.read(1 << 16):
            f.write(chunk)
            on_bytes(len(chunk))
    tmp.replace(dest)


def extract_package(zip_path: Path, target: Path) -> None:
    root = target.resolve()
    with zipfile.ZipFile(zip_path) as z:
        for info in z.infolist():
            name = info.filename.replace("\\", "/")
            if name.endswith("/"):
                continue
            out = (target / name).resolve()
            if root not in out.parents:  # zip-slip guard
                continue
            out.parent.mkdir(parents=True, exist_ok=True)
            with z.open(info) as src, open(out, "wb") as dst:
                shutil.copyfileobj(src, dst)


def install_version(version: str, channel: str = "LIVE", progress: Optional[Progress] = None) -> Path:
    progress = progress or (lambda m, p: None)
    paths.ensure_dirs()
    cdn = _cdn(channel)
    dest = paths.VERSIONS / version
    if (dest / PLAYER_EXE).exists():
        return dest

    progress("Получаю список пакетов…", 0.0)
    packages = parse_manifest(_get(f"{cdn}/{version}-rbxPkgManifest.txt").decode())
    packages = [p for p in packages if p.name in PACKAGE_MAP]
    total = sum(p.packed_size for p in packages) or 1
    done = 0

    def tick(n: int) -> None:
        nonlocal done
        done += n
        progress(f"Скачивание… {done // (1 << 20)} / {total // (1 << 20)} МБ", 0.8 * done / total)

    staging = paths.VERSIONS / (version + ".staging")
    shutil.rmtree(staging, ignore_errors=True)
    staging.mkdir(parents=True)

    for pkg in packages:
        zpath = paths.DOWNLOADS / f"{pkg.md5}.zip"
        if not (zpath.exists() and _md5(zpath) == pkg.md5):
            _download(f"{cdn}/{version}-{pkg.name}", zpath, tick)
            if _md5(zpath) != pkg.md5:
                zpath.unlink(missing_ok=True)
                raise IOError(f"Хэш не совпал для {pkg.name}")
        else:
            tick(pkg.packed_size)

    for i, pkg in enumerate(packages):
        progress(f"Распаковка {pkg.name}", 0.8 + 0.2 * i / len(packages))
        extract_package(paths.DOWNLOADS / f"{pkg.md5}.zip", staging / PACKAGE_MAP[pkg.name])

    (staging / "AppSettings.xml").write_text(APP_SETTINGS_XML, encoding="utf-8")
    shutil.rmtree(dest, ignore_errors=True)
    staging.replace(dest)
    progress("Готово", 1.0)
    return dest


def copy_official_install(progress: Optional[Progress] = None) -> Optional[Path]:
    """Fallback: clone the newest version from the official Roblox folder."""
    progress = progress or (lambda m, p: None)
    if not paths.OFFICIAL_VERSIONS.is_dir():
        return None
    candidates = [d for d in paths.OFFICIAL_VERSIONS.iterdir() if (d / PLAYER_EXE).exists()]
    if not candidates:
        return None
    src = max(candidates, key=lambda d: (d / PLAYER_EXE).stat().st_mtime)
    dest = paths.VERSIONS / src.name
    if not (dest / PLAYER_EXE).exists():
        progress(f"Копирую {src.name} из официальной установки…", 0.5)
        shutil.rmtree(dest, ignore_errors=True)
        shutil.copytree(src, dest)
    return dest


def cleanup_old_versions(keep: str) -> None:
    for d in paths.VERSIONS.iterdir():
        if d.is_dir() and d.name != keep:
            shutil.rmtree(d, ignore_errors=True)
