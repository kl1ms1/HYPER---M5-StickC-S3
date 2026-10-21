"""Registers HyperStrap as the handler for roblox:// and roblox-player:// links,
so pressing "Play" on roblox.com opens HyperStrap instead of the stock launcher."""
import sys
from pathlib import Path

PROTOCOLS = ("roblox", "roblox-player")
BACKUP_KEY = r"Software\HyperStrap\ProtocolBackup"


def launcher_command() -> str:
    if getattr(sys, "frozen", False):  # PyInstaller build
        return f'"{sys.executable}" "%1"'
    runner = Path(__file__).resolve().parent.parent / "run.pyw"
    exe = Path(sys.executable)
    pythonw = exe.with_name("pythonw.exe")
    if pythonw.exists():
        exe = pythonw
    return f'"{exe}" "{runner}" "%1"'


def _winreg():
    import winreg  # noqa: only exists on Windows
    return winreg


def _read_command(wr, proto: str):
    try:
        with wr.OpenKey(wr.HKEY_CURRENT_USER, rf"Software\Classes\{proto}\shell\open\command") as k:
            return wr.QueryValueEx(k, "")[0]
    except OSError:
        return None


def is_registered() -> bool:
    if sys.platform != "win32":
        return False
    wr = _winreg()
    return all(_read_command(wr, p) == launcher_command() for p in PROTOCOLS)


def register() -> None:
    wr = _winreg()
    cmd = launcher_command()
    for proto in PROTOCOLS:
        old = _read_command(wr, proto)
        if old and old != cmd:
            with wr.CreateKey(wr.HKEY_CURRENT_USER, BACKUP_KEY) as b:
                wr.SetValueEx(b, proto, 0, wr.REG_SZ, old)
        with wr.CreateKey(wr.HKEY_CURRENT_USER, rf"Software\Classes\{proto}") as k:
            wr.SetValueEx(k, "", 0, wr.REG_SZ, f"URL: {proto} Protocol")
            wr.SetValueEx(k, "URL Protocol", 0, wr.REG_SZ, "")
        with wr.CreateKey(wr.HKEY_CURRENT_USER, rf"Software\Classes\{proto}\shell\open\command") as k:
            wr.SetValueEx(k, "", 0, wr.REG_SZ, cmd)


def unregister() -> None:
    """Give the links back to whatever handled them before (usually stock Roblox)."""
    wr = _winreg()
    for proto in PROTOCOLS:
        try:
            with wr.OpenKey(wr.HKEY_CURRENT_USER, BACKUP_KEY) as b:
                old = wr.QueryValueEx(b, proto)[0]
        except OSError:
            old = None
        if old:
            with wr.CreateKey(wr.HKEY_CURRENT_USER, rf"Software\Classes\{proto}\shell\open\command") as k:
                wr.SetValueEx(k, "", 0, wr.REG_SZ, old)
