"""Which screens pause the game in a dungeon, and that one function sets the pause.

Issue #3204. The project owner, 2026-12-06: "any menu screen such as
inventory/character screens should also pause the game when in a dungeon."
The coordinating session ruled the list: the eleven screens
`ACataclysmPlayerController::IsAFullScreenOpen` checks pause the game in a
dungeon; the floor object's choice panel and the Tab floor map do not.

WHY THIS READS SOURCE TEXT. A test world has no viewport, so no automation test
can put a real screen on it: `Cataclysm.Pause.` stands a flag in for "a menu
screen is open". Which screens that flag stands for is this file's job, and
continuous integration runs it, which it does not do for the C++ tests.

WHAT IS NOT CHECKED HERE. Whether the pause works; the `Cataclysm.Pause.` tests
do that, with the engine's own pause.
"""

from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
PLAYER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Player"
CONTROLLER_CPP = PLAYER / "CataclysmPlayerController.cpp"
CONTROLLER_H = PLAYER / "CataclysmPlayerController.h"
PAUSE_SCREEN_CPP = (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Interface"
                    / "CataclysmPauseScreenWidget.cpp")

#: The eleven menu screens, as `IsAFullScreenOpen` names the members holding
#: them. Ruled 2026-12-06 (issue #3204): each one pauses the game in a dungeon.
MENU_SCREENS = {
    "InventoryScreen",
    "CharacterCreationScreen",
    "PassiveTreeScreen",
    "EmpireTreeScreen",
    "ForgeScreen",
    "EmpireMapScreen",
    "CharacterSheetScreen",
    "SkillAssignmentScreen",
    "CityScreen",
    "LootFilterScreen",
    "MerchantScreen",
}


def code_of(text: str) -> str:
    """The text with every line comment removed, so a name in a comment cannot pass a check."""
    return "\n".join(re.sub(r"//.*$", "", line) for line in text.splitlines())


def body_of(path: pathlib.Path, opening: str) -> str:
    """The body of the function whose definition starts with `opening`, comments removed."""
    if not path.is_file():
        pytest.skip(f"{path.name} is not present")
    text = path.read_text(encoding="utf-8")
    start = text.find(opening)
    assert start != -1, f"{path.name} no longer defines {opening!r}"
    brace = text.find("{", start)
    depth = 0
    for index in range(brace, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return code_of(text[brace:index + 1])
    pytest.fail(f"{opening!r} is never closed")


def test_the_eleven_menu_screens_are_the_ones_the_full_screen_check_reads() -> None:
    body = body_of(CONTROLLER_CPP, "bool ACataclysmPlayerController::IsAFullScreenOpen(")
    listed = set(re.findall(r"\b(\w+Screen)\b", body.split("for")[0]))
    listed.discard("Screen")
    assert listed == MENU_SCREENS, (
        f"IsAFullScreenOpen lists {sorted(listed)}; the ruled menu screens are "
        f"{sorted(MENU_SCREENS)}. A screen added there pauses the game in a "
        "dungeon (issue #3204): add it here once that is ruled, or keep it out "
        "of the check.")


def test_a_menu_screen_is_a_full_screen_or_the_test_stand_in_and_not_the_choice_panel() -> None:
    text = CONTROLLER_H.read_text(encoding="utf-8")
    match = re.search(r"bool IsAMenuScreenOpen\(\) const \{([^}]*)\}", text)
    assert match, "CataclysmPlayerController.h no longer defines IsAMenuScreenOpen inline"
    body = match.group(1)
    assert "IsAFullScreenOpen()" in body
    assert "bScreenOpenForTest" in body
    assert "ChoicePanel" not in body, (
        "the floor object's choice panel stays live: a choice made in the "
        "world, not a menu screen (ruled 2026-12-06, issue #3204)")
    assert "FloorMap" not in body, "the Tab floor map is drawn over play and stays live"


def test_the_pause_rule_reads_the_dungeon_and_the_menu_screens() -> None:
    body = body_of(CONTROLLER_CPP, "bool ACataclysmPlayerController::ApplyThePause(")
    for call in ("IsInADungeon()", "IsAMenuScreenOpen()", "bPauseScreenWanted", "bHeldUntilFirstInput",
                 "SetPause("):
        assert call in body, f"ApplyThePause does not use {call}"


def test_only_the_pause_rule_sets_the_engines_pause() -> None:
    """The one place the game pauses or runs. A `SetPause` anywhere else is a reason that can let the game run while
    another still holds it, which is the Esc-order fault issue #3204 named."""
    code = code_of(CONTROLLER_CPP.read_text(encoding="utf-8"))
    outside = code.replace(body_of(CONTROLLER_CPP, "bool ACataclysmPlayerController::ApplyThePause("), "")
    assert re.search(r"\bSetPause\s*\(", outside) is None, (
        "CataclysmPlayerController.cpp calls SetPause outside ApplyThePause")


def test_esc_and_the_pause_command_read_the_pause_screen_not_the_engines_pause() -> None:
    escape = body_of(CONTROLLER_CPP, "ECataclysmEscape ACataclysmPlayerController::PressEscape(")
    assert "EscapeDoes(HasAScreenEscCloses(), IsPauseScreenWanted())" in escape
    command = code_of(PAUSE_SCREEN_CPP.read_text(encoding="utf-8"))
    start = command.find('TEXT("Cataclysm.PauseGame")')
    assert start != -1, "the Cataclysm.PauseGame command is gone"
    assert "Controller->IsPauseScreenWanted()" in command[start:]
    assert "Controller->IsPaused()" not in command[start:]
