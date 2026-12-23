"""A Cataclysm boss dungeon's arena boss attacks the player, below a taunt and above every other choice.

WHY THIS EXISTS. In the project owner's second fight against the Psyker on 2026-12-05, 17 of its 18 attacks were begun
on the player's Bolt Turrets: every creature takes the nearest thing it can attack (issue #2553), and a boss is refused
both a taunt and the minion draw, so nothing kept it on the player. The owner ruled the same day, verbatim: "it should
target you unless a minion/gadget/trap has a taunt effect or something that pulls aggro", and of which creatures, "Just
the cataclysm bosses".

So `ACataclysmEnemyCharacter::bIsACataclysmArenaBoss` is set where the dungeon records its Cataclysm boss
(`ACataclysmDungeonGameMode::NoteTheCataclysmBoss`, which placing and loading both call), copied to the Psyker's Mirror
Split bodies, and read by `ACataclysmEnemyController::ChooseFromWhatIsThere` straight after the taunt.

WHY IT IS CHECKED FROM PYTHON AS WELL. Continuous integration compiles no C++, so the Unreal tests that prove it
(`Cataclysm.BossFloor.ACataclysmArenaBossChoosesThePlayerOverANearerTurretAndATauntStillWins`,
`Cataclysm.BossFloor.AnOrdinaryBossStillChoosesTheNearerTurretAndAMarkedOneIsNotTaunted` and
`Cataclysm.BossFloor.TheCataclysmBossIsMarkedAsAnArenaBossWhenPlacedAndWhenALoadPutsItBack`) never run on a pull
request. This file checks each link is present, in its place, and not only in a comment.
"""

from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
CONTROLLER = SOURCE / "Character" / "CataclysmEnemyController.cpp"
ENEMY_HEADER = SOURCE / "Character" / "CataclysmEnemyCharacter.h"
PSYKER = SOURCE / "Character" / "CataclysmPsykerCharacter.cpp"
GAME_MODE = SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp"

FLAG = "bIsACataclysmArenaBoss"


def without_comments(text: str) -> str:
    """`text` with every line comment and every block comment removed, so prose naming a call does not pass for it."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return "\n".join(re.sub(r"//.*$", "", line) for line in text.splitlines())


def body_of(path: pathlib.Path, signature: str) -> str:
    """The body of the function whose definition is `signature(`, comments removed."""
    if not path.is_file():
        pytest.skip(f"{path.name} is not present")
    text = without_comments(path.read_text(encoding="utf-8"))
    opening = text.find(f"{signature}(")
    assert opening != -1, f"{path.name} no longer defines {signature}; if it was renamed, rename it here"
    brace = text.find("{", opening)
    depth = 0
    for index in range(brace, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[brace:index + 1]
    raise AssertionError("an unbalanced brace: the source could not be read as blocks")


def test_the_flag_defaults_to_false_so_every_other_creature_is_unchanged() -> None:
    header = without_comments(ENEMY_HEADER.read_text(encoding="utf-8"))
    assert re.search(rf"\bbool\s+{FLAG}\s*=\s*false\s*;", header), (
        f"ACataclysmEnemyCharacter::{FLAG} must default to false: the owner ruled \"Just the cataclysm bosses\"")


def test_the_dungeon_marks_its_cataclysm_boss_where_it_records_it() -> None:
    """`NoteTheCataclysmBoss` is the one call both placing and loading make, so the mark is set there."""
    body = body_of(GAME_MODE, "void ACataclysmDungeonGameMode::NoteTheCataclysmBoss")
    assert re.search(rf"Boss->{FLAG}\s*=\s*true\s*;", body), (
        f"NoteTheCataclysmBoss no longer marks the boss with {FLAG}; a placed or loaded boss would take the nearest "
        "turret again")
    calls = without_comments(GAME_MODE.read_text(encoding="utf-8")).count("NoteTheCataclysmBoss(")
    assert calls >= 3, (
        f"NoteTheCataclysmBoss is defined once and called from placing and from loading; found {calls} mentions, so "
        "one of the two routes no longer records the boss")


def test_the_psykers_split_bodies_carry_the_mark() -> None:
    body = body_of(PSYKER, "bool ACataclysmPsykerCharacter::BeginMirrorSplit")
    assert re.search(rf"Body->{FLAG}\s*=\s*{FLAG}\s*;", body), (
        "BeginMirrorSplit no longer copies the arena boss mark to its bodies, so each body would take the nearest "
        "turret")


def test_the_brain_asks_the_mark_after_a_taunt_and_before_every_other_choice() -> None:
    body = body_of(CONTROLLER, "AActor* ACataclysmEnemyController::ChooseFromWhatIsThere")
    taunt = body.find("UCataclysmTaunt::TaunterOf(Driven)")
    mark = body.find(f"->{FLAG}")
    assert taunt != -1 and mark != -1, "ChooseFromWhatIsThere no longer asks the taunt, or no longer asks the arena boss mark"
    assert taunt < mark, (
        "the owner: \"unless a minion/gadget/trap has a taunt effect\": the taunt is asked first, then the mark")
    # Guard the Master's step (`CommandersLastAttackerFor`) is retired by slice M3 of the minion threat build.
    for later in ("UCataclysmCommand::OrderedTargetFor(", "NearestHostile(", "UCataclysmCommand::MinionDrawingEnemyFrom("):
        found = body.find(later)
        assert found != -1, f"ChooseFromWhatIsThere no longer calls {later}; if it moved, follow it here"
        assert mark < found, f"the arena boss mark must be asked before {later}, which can hand it a minion"
    block = body[mark:body.find("\n\t}\n", mark)]
    assert "GetPlayerControllerIterator()" in block and "IsDead(" in block, (
        "the arena boss takes the nearest living player")
    for limit in ("NoticesFromCm(", "SightRadiusCm(", "NoticeRadiusCm"):
        assert limit not in block, (
            f"the arena boss's choice reads {limit}: it takes the player at any distance, because its 14 m notice is "
            "less than the round room's 22 m wall radius (ruled 2026-12-05)")
    assert "return NearestPlayer;" in block, "and returns it, or nothing: never falling through to a minion"
