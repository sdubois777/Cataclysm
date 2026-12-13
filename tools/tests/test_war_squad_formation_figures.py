"""A War squad's formation: its figures are the coordinating session's rulings of 2026-12-13, and the brain uses them.

War creature squads slice S3a (2026-12-13), from `docs/Proposal_War_Creatures.md`, "The formation" and "When the
leader dies", and the coordinating session's rulings 1 to 10 of 2026-12-13 under the owner's delegation of unstated
numbers (`docs/DECISIONS.md`). Every figure is a prototype figure and a judgement, to be moved by play.

WHY A SOURCE-TEXT TEST: continuous integration never builds the C++, so an automation test cannot run on a pull
request. The `Cataclysm.WarFormation.` automation tests check the same rules in the built game.
"""
from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
CHARACTER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character"
RULES_H = CHARACTER / "CataclysmWarFormation.h"
CONTROLLER_CPP = CHARACTER / "CataclysmEnemyController.cpp"
DECISIONS = REPO_ROOT / "docs" / "DECISIONS.md"

# THE RULINGS OF 2026-12-13, by the constant that holds each.
RULED = {
    "ShieldSpacingCm": 150.0,  # ruling 1: Shieldbearers 1.5 m apart
    "RangedRankBehindCm": 250.0,  # ruling 2: the ranged rank 2.5 m behind the line
    "LeaderRankBehindCm": 500.0,  # answer Q2: the leader a rank behind the ranged
    "DriftBeforeWalkingBackCm": 100.0,  # ruling 4: 1 m before walking back
    "TurnDegreesPerSecond": 90.0,  # ruling 4: the line turns 90 degrees a second
    "ClosedUpGapCm": 20.0,  # ruling 7: a capsule's width plus 0.2 m
    "LeaderFallPauseSeconds": 2.0,  # ruling 8: no attack for 2.0 s after the leader dies
    "StandingStillReachCm": 800.0,  # ruling 5 (slice S3b): within 8 m in front of the line
    "StandingStillMoveCm": 50.0,  # ruling 5: moved under 0.5 m
    "StandingStillSeconds": 2.0,  # ruling 5: for 2.0 s
}


def constants() -> dict[str, float]:
    text = RULES_H.read_text(encoding="utf-8")
    return {name: float(value) for name, value in
            re.findall(r"static constexpr float (\w+) = ([\d.]+)f;", text)}


@pytest.mark.parametrize(("name", "ruled"), sorted(RULED.items()))
def test_each_figure_is_the_ruling(name: str, ruled: float) -> None:
    assert constants().get(name) == ruled, f"{name} is {constants().get(name)}, ruled {ruled}"


def think_body() -> str:
    text = CONTROLLER_CPP.read_text(encoding="utf-8")
    start = text.index("ECataclysmBrainAction ACataclysmEnemyController::Think()")
    return text[start:text.index("\nbool ACataclysmEnemyController::AbilityNeedsFacing(", start)]


def test_the_brain_holds_fire_after_the_wind_up_and_before_any_ability() -> None:
    # A WIND-UP UNDER WAY STILL LANDS (ruling 8), so the hold comes after `ContinueWindUp`, and it stops abilities as
    # well as swings, so it comes before `UseAbilitiesOn`.
    think = think_body()
    wind_up = think.index("if (ContinueWindUp(Driven))")
    hold = think.index("HoldsFireAfterItsLeaderFell()")
    abilities = think.index("UseAbilitiesOn(Driven, Target, Distance)")
    assert wind_up < hold < abilities


def test_the_brain_keeps_places_after_abilities_and_before_the_chase() -> None:
    # ABILITIES ARE STILL USED FROM WHEREVER IT STANDS, and the walk to its place replaces the chase.
    think = think_body()
    abilities = think.index("UseAbilitiesOn(Driven, Target, Distance)")
    place = think.index("FormationPlaceFor(Target, Place)")
    chase = think.index("FAIMoveRequest Request = MakeChaseMoveRequest(Target, Reach);", place)
    assert abilities < place < chase
    assert "FCataclysmWarFormationRules::DriftBeforeWalkingBackCm" in think[place:chase]


def test_the_decisions_entry_states_each_figure_and_the_test_limit() -> None:
    text = DECISIONS.read_text(encoding="utf-8")
    start = text.index("## 2026-12-13 — War creature squads slice S3a")
    entry = text[start:text.index("\n## ", start + 1)]
    for figure in ("1.5 m", "2.5 m", "5 m", "1 m", "90 degrees a second", "0.2 m", "2.0 s", "4.6 m/s"):
        assert figure in entry, f"the S3a entry does not state {figure}"
    # CONDITION (b) OF THE GO: the world tests check where a member is sent, and the owner's play checks the walking.
    assert "where a member is sent" in entry
    assert "owner's play" in entry


def test_the_s3b_entry_states_the_standing_still_figures_and_its_judgements() -> None:
    text = DECISIONS.read_text(encoding="utf-8")
    start = text.index("## 2026-12-13 — War creature squads slice S3b")
    entry = text[start:text.index("\n## ", start + 1)]
    for figure in ("8 m", "0.5 m", "2.0 s", "0.25 s"):
        assert figure in entry, f"the S3b entry does not state {figure}"
    # THE COORDINATING SESSION'S READING OF "IN FRONT", recorded as a judgement.
    assert "centre point" in entry
