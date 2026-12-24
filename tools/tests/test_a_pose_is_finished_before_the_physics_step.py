"""The engine finishes every pose before the physics step, because a line of the settings file tells it to.

WHY THIS EXISTS. Issue #3032. The line was needed while a character's body parts were in
the physics scene. Since 2026-12-23 they are not, and nothing known needs it. The game's
frame times have all been measured with it, so it must not go or change unnoticed: it goes
out, and this test with it, when a run has measured the game without it.

WHAT IS CHECKED. That `game/Config/DefaultEngine.ini` sets it to 0, once, in the
section the engine reads such a setting from.

WHAT IS NOT CHECKED. That the engine obeys the line. No Unreal test shows that either.
Continuous integration compiles no C++, so this is what runs on a pull request.
"""

from __future__ import annotations

import pathlib

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SETTINGS = REPO_ROOT / "game" / "Config" / "DefaultEngine.ini"

SECTION = "SystemSettings"
NAME = "tick.AnimationDelaysEndGroup"


def values_of(text: str, section: str, name: str) -> list[str]:
    """Every value that `section` gives `name`, in order. A line that opens with a semicolon is a comment."""
    found, here = [], ""
    for line in (one.strip() for one in text.splitlines()):
        if line.startswith("[") and line.endswith("]"):
            here = line[1:-1]
        elif here == section and "=" in line and not line.startswith(";"):
            key, value = line.split("=", 1)
            if key.strip() == name:
                found.append(value.strip())
    return found


def test_the_settings_file_has_every_pose_finished_before_the_physics_step() -> None:
    assert values_of(SETTINGS.read_text(encoding="utf-8"), SECTION, NAME) == ["0"], (
        f"{NAME}=0 has to stand once in [{SECTION}] of game/Config/DefaultEngine.ini, until a run has measured the game "
        "without it. Then take the line out, and this test with it.")


@pytest.mark.parametrize("text", [
    "[SystemSettings]\nfx.Budget.Enabled=1\n",
    "[SystemSettings]\n; tick.AnimationDelaysEndGroup=0\n",
    "[SystemSettings]\ntick.AnimationDelaysEndGroup=1\n",
    "[SystemSettings]\n[/Script/Engine.Engine]\ntick.AnimationDelaysEndGroup=0\n",
    "[SystemSettings]\ntick.AnimationDelaysEndGroup=0\ntick.AnimationDelaysEndGroup=1\n",
], ids=["missing", "a comment", "the engine's own value", "another section", "set again"])
def test_a_line_that_would_not_do_is_refused(text: str) -> None:
    assert values_of(text, SECTION, NAME) != ["0"]
