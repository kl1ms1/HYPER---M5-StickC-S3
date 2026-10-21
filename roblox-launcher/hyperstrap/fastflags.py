"""FastFlags: written to ClientSettings/ClientAppSettings.json in the client folder.

Roblox only honours flags on its allowlist, so anything else is silently ignored.
The presets below stick to flags that are known to be allowlisted.
"""
import json
from pathlib import Path

# Each preset: title -> (flag name, {option label: value or None to remove})
PRESETS = {
    "Лимит FPS": ("DFIntTaskSchedulerTargetFps", {
        "По умолчанию": None, "60": 60, "144": 144, "240": 240, "Без лимита": 9999,
    }),
    "Графический API": ("__renderer__", {
        "Автоматически": None, "Direct3D 11": "FFlagDebugGraphicsPreferD3D11",
        "Vulkan": "FFlagDebugGraphicsPreferVulkan", "OpenGL": "FFlagDebugGraphicsPreferOpenGL",
    }),
    "Сглаживание (MSAA)": ("FIntDebugForceMSAASamples", {
        "По умолчанию": None, "Выкл": 0, "1x": 1, "2x": 2, "4x": 4,
    }),
    "Пост-эффекты (блюр, блум)": ("FFlagDisablePostFx", {
        "Включены": None, "Выключены": True,
    }),
    "Качество текстур": ("__texture__", {
        "По умолчанию": None, "Низкое": 0, "Среднее": 1, "Высокое": 2, "Максимум": 3,
    }),
    "Трава": ("__grass__", {
        "По умолчанию": None, "Выключить": 0,
    }),
}

RENDERER_FLAGS = ["FFlagDebugGraphicsPreferD3D11", "FFlagDebugGraphicsPreferVulkan",
                  "FFlagDebugGraphicsPreferOpenGL"]


def apply_preset(flags: dict, title: str, option: str) -> dict:
    flag, options = PRESETS[title]
    value = options[option]
    flags = dict(flags)
    if flag == "__renderer__":
        for f in RENDERER_FLAGS:
            flags.pop(f, None)
        if value:
            flags[value] = True
    elif flag == "__texture__":
        flags.pop("DFFlagTextureQualityOverrideEnabled", None)
        flags.pop("DFIntTextureQualityOverride", None)
        if value is not None:
            flags["DFFlagTextureQualityOverrideEnabled"] = True
            flags["DFIntTextureQualityOverride"] = value
    elif flag == "__grass__":
        flags.pop("FIntFRMMinGrassDistance", None)
        flags.pop("FIntFRMMaxGrassDistance", None)
        if value is not None:
            flags["FIntFRMMinGrassDistance"] = value
            flags["FIntFRMMaxGrassDistance"] = value
    elif value is None:
        flags.pop(flag, None)
    else:
        flags[flag] = value
    return flags


def current_option(flags: dict, title: str) -> str:
    flag, options = PRESETS[title]
    labels = list(options)
    if flag == "__renderer__":
        for label, f in options.items():
            if f and flags.get(f):
                return label
        return labels[0]
    if flag == "__texture__":
        if not flags.get("DFFlagTextureQualityOverrideEnabled"):
            return labels[0]
        flag = "DFIntTextureQualityOverride"
    if flag == "__grass__":
        flag = "FIntFRMMaxGrassDistance"
    for label, v in options.items():
        if v is not None and flags.get(flag) == v:
            return label
    return labels[0]


def parse_json(text: str) -> dict:
    data = json.loads(text or "{}")
    if not isinstance(data, dict):
        raise ValueError("Нужен JSON-объект: { \"ИмяФлага\": значение }")
    return data


def write_to_client(version_dir: Path, flags: dict) -> None:
    out = version_dir / "ClientSettings" / "ClientAppSettings.json"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(flags, indent=2), encoding="utf-8")
