"""The engine finishes every pose before the physics step, because a line of the settings file tells it to.

WHY THIS EXISTS. Issue #3032. With `Cataclysm.BodyPartsInTheScene 1`, the switch of
one measuring run, a character's body parts go to the physics scene once a frame, as
the physics step begins (`ACataclysmCharacterBase::BeginPlay`). The engine's own value
of `tick.AnimationDelaysEndGroup` lets a pose finish after that step, and the parts are
then one frame late. Without the switch no part is in the scene, since 2026-12-23, and
nothing needs the line. Both go out, or this reason changes, after that run.

WHAT IS CHECKED. That `game/Config/DefaultEngine.ini` sets it to 0, once, in the
section the engine reads such a setting from, and that the code still hands the parts
over once a frame, which is the line's only reason.

WHAT IS NOT CHECKED. That the engine obeys the line. No Unreal test shows that either.
Continuous integration compiles no C++, so this is what runs on a pull request.
"""

from __future__ import annotations

import pathlib

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SETTINGS = REPO_ROOT / "game" / "Config" / "DefaultEngine.ini"
CHARACTER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character" / "CataclysmCharacterBase.cpp"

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
        f"{NAME}=0 has to stand once in [{SECTION}] of game/Config/DefaultEngine.ini. Without it, and with "
        "Cataclysm.BodyPartsInTheScene 1, a character's arms and legs are in the physics scene in the pose of the frame before.")


def test_the_line_is_still_needed() -> None:
    code = "\n".join(line for line in CHARACTER.read_text(encoding="utf-8").splitlines()
                     if not line.lstrip().startswith(("//", "*", "/*")))
    assert "bDeferKinematicBoneUpdate = true;" in code, (
        f"{CHARACTER.name} no longer hands the body parts over once a frame. Take {NAME} out of the settings file, and "
        "this test with it.")


@pytest.mark.parametrize("text", [
    "[SystemSettings]\nfx.Budget.Enabled=1\n",
    "[SystemSettings]\n; tick.AnimationDelaysEndGroup=0\n",
    "[SystemSettings]\ntick.AnimationDelaysEndGroup=1\n",
    "[SystemSettings]\n[/Script/Engine.Engine]\ntick.AnimationDelaysEndGroup=0\n",
    "[SystemSettings]\ntick.AnimationDelaysEndGroup=0\ntick.AnimationDelaysEndGroup=1\n",
], ids=["missing", "a comment", "the engine's own value", "another section", "set again"])
def test_a_line_that_would_not_do_is_refused(text: str) -> None:
    assert values_of(text, SECTION, NAME) != ["0"]
