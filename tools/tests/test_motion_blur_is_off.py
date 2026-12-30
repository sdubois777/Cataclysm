"""Motion blur is off in the whole game (`docs/DECISIONS.md`, 2026-12-24).

WHAT IT CANNOT CHECK: that the engine applies the setting, and a blur set by hand inside a level or another binary asset.
"""

from __future__ import annotations

import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[2]
CONFIG = ROOT / "game" / "Config"
SOURCE = ROOT / "game" / "Source"


def renderer_settings() -> list[str]:
    """The lines of the renderer's section, where this setting belongs, without comments."""
    text = (CONFIG / "DefaultEngine.ini").read_text(encoding="utf-8")
    section = re.search(r"^\[/Script/Engine\.RendererSettings\]$(.*?)(?=^\[|\Z)", text, re.M | re.S)
    assert section, "DefaultEngine.ini has no section for the renderer"
    return [line.strip() for line in section.group(1).splitlines() if not line.strip().startswith(";")]


def test_the_engines_own_motion_blur_is_turned_off():
    assert [line for line in renderer_settings() if "MotionBlur" in line] == ["r.DefaultFeature.MotionBlur=False"]


def test_nothing_in_the_settings_or_the_code_turns_it_on_again():
    settings = [f"{file.name}: {line.strip()}" for file in sorted(CONFIG.rglob("*.ini")) for line in file.read_text(encoding="utf-8").splitlines()
                if "MotionBlur" in line and not line.strip().startswith(";")]
    assert settings == ["DefaultEngine.ini: r.DefaultFeature.MotionBlur=False"]
    files = [file for ending in ("*.cpp", "*.h") for file in SOURCE.rglob(ending)]
    assert files, "no game code was found to look through"
    assert [file.name for file in files if "MotionBlurAmount" in file.read_text(encoding="utf-8", errors="replace")] == []
