"""Prepares the client (update, mods, flags, asset rules) and starts Roblox."""
import logging
import subprocess
import time
from pathlib import Path
from typing import Callable, Optional

from . import cache, config, deployment, fastflags, mods, paths

log = logging.getLogger("hyperstrap")
Progress = Callable[[str, float], None]


def current_version_dir() -> Optional[Path]:
    v = config.load_state().get("version")
    if v and (paths.VERSIONS / v / deployment.PLAYER_EXE).exists():
        return paths.VERSIONS / v
    return None


def ensure_client(s: config.Settings, progress: Progress) -> Path:
    state = config.load_state()
    installed = current_version_dir()
    if installed and not s.auto_update:
        return installed

    try:
        progress("Проверяю обновления Roblox…", 0.0)
        latest = deployment.latest_version(s.channel)
        target = deployment.install_version(latest, s.channel, progress)
    except Exception as e:  # network/CDN problems
        log.warning("CDN недоступен: %s", e)
        if installed:
            return installed
        target = deployment.copy_official_install(progress)
        if not target:
            raise RuntimeError(
                "Не удалось скачать Roblox и не найдена официальная установка.\n"
                "Проверь интернет или установи Roblox с roblox.com один раз.") from e

    if state.get("version") != target.name:
        state["version"] = target.name
        config.save_state(state)
        deployment.cleanup_old_versions(keep=target.name)
    return target


def prepare(s: config.Settings, progress: Progress) -> Path:
    paths.ensure_dirs()
    vdir = ensure_client(s, progress)
    progress("Применяю моды…", 0.9)
    n = mods.apply(vdir, s)
    log.info("Модов применено: %d", n)
    fastflags.write_to_client(vdir, s.fast_flags)
    cdir = cache.find_cache_dir(s.cache_dir)
    if cdir and s.cache_rules:
        log.info("Ассетов заменено: %d", cache.apply_rules(cdir, s.cache_rules))
    return vdir


def launch(s: config.Settings, uri: str = "", progress: Optional[Progress] = None,
           wait: bool = True) -> subprocess.Popen:
    """uri is the roblox-player:... link from the browser, or "" to open the app."""
    progress = progress or (lambda m, p: None)
    vdir = prepare(s, progress)
    args = [str(vdir / deployment.PLAYER_EXE)]
    args.append(uri if uri else "--app")
    progress("Запускаю Roblox…", 1.0)
    proc = subprocess.Popen(args, cwd=str(vdir))

    cdir = cache.find_cache_dir(s.cache_dir)
    if cdir and s.cache_rules:
        watcher = cache.RuleWatcher(cdir, s.cache_rules, alive=lambda: proc.poll() is None)
        watcher.start()
        if wait:  # keep the process alive so the watcher keeps working
            while proc.poll() is None:
                time.sleep(1)
    return proc
