"""The Death boss's movements start early enough that each lands on its blow, and no blow moves.

WHY THIS EXISTS. Ruled on 2026-12-11 for the Gatekeeper's clips and kept for The Cursed Abomination's on 2027-01-01: a movement
starts as long before its blow as it needs to land on it, and the blow stays where it is. The Harvest's Fall lands 2.0 s in, so
it begins 2.0 s before the end of the 3.1 s at the bier; each beat of the Reaping's arms lands 2.0 s in, so it begins 2.0 s
before its blow.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests never run on a pull
request. WHAT IS NOT: that they start on those seconds in a world. The automation tests
`Cataclysm.BossFloor.TheHarvestRunsToTheBierOpensItsChestAndFallsSoItsBodyLandsOnTheBlow` and
`Cataclysm.BossFloor.TheReapingBeatsItsArmsSoTheyFallOnItsBlows` check that.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
RULE_H = SOURCE / "Dungeon" / "CataclysmGraveyardHeadstones.h"
GRAVE_CPP = SOURCE / "Character" / "CataclysmGraveGatekeeperCharacter.cpp"
MOVES_H = SOURCE / "Character" / "CataclysmAbominationMoves.h"


def code(path: pathlib.Path) -> str:
    return path.read_text(encoding="utf-8")


def braced(text: str, opening: str) -> str:
    start = text.index(opening)
    depth = 0
    for index in range(text.index("{", start), len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[start:index + 1]
    raise AssertionError(f"no closing brace after {opening}")


def movement(name: str) -> tuple[float, float]:
    """A movement's length and its blow, in seconds."""
    match = re.search(rf'FMove {name}\{{TEXT\("\w+"\), ([0-9.]+)f, ([0-9.]+)f', code(MOVES_H))
    assert match, f"no longer has the movement {name}"
    return float(match.group(1)), float(match.group(2))


def test_the_harvest_starts_its_fall_before_the_blow_and_its_blow_does_not_move():
    assert movement("CreepFall") == (2.6, 2.0)
    assert "static_assert(FCataclysmAbominationMoves::CreepFall.BlowSeconds < WindUpSeconds," in code(RULE_H)
    step = braced(code(GRAVE_CPP),
                  "void ACataclysmGraveGatekeeperCharacter::StepTheHarvest(float NowSeconds, float DeltaSeconds)")
    assert "const float BlowAt = RunTakesSeconds() + Rule::WindUpSeconds;" in step
    fall = step.index("Elapsed + UE_KINDA_SMALL_NUMBER >= BlowAt - BlowOf(Moves::CreepFall)")
    assert "Play(Moves::CreepFall);" in step[fall:fall + 200]
    assert "Elapsed + UE_KINDA_SMALL_NUMBER >= BlowAt)" in step
    strike = braced(code(GRAVE_CPP), "void ACataclysmGraveGatekeeperCharacter::StrikeWithTheHarvest()")
    assert "if (!bHarvestFallStarted)" in strike, "the blow starts the fall again, 2.0 s late"


def test_each_beat_of_the_reaping_starts_before_its_blow():
    assert movement("UpBeatsSteps") == (2.7, 2.0)
    step = re.sub(r"\s+", " ", braced(
        code(GRAVE_CPP), "void ACataclysmGraveGatekeeperCharacter::StepTheReaping(float NowSeconds, float DeltaSeconds)"))
    assert ("FirstBlowAt + Attacks::ReapingBlowSeconds * ReapingSwingsStarted - BlowOf(Moves::UpBeatsSteps))" in step)
    # Each blow is still on its second.
    assert "Elapsed + UE_KINDA_SMALL_NUMBER >= FirstBlowAt + Attacks::ReapingBlowSeconds * ReapingBlowsDone" in step
    strike = braced(code(GRAVE_CPP), "void ACataclysmGraveGatekeeperCharacter::StrikeWithTheReaping()")
    assert "if (ReapingSwingsStarted <= ReapingBlowsDone)" in strike
