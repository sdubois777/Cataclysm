"""The Death boss's Souls and its Harvest are the proposal's, and only the Death arena's boss has them. Slice 3a.

WHY THIS EXISTS. `docs/Proposal_Death_Cataclysm_Boss.md`, rows 4 and 7 of the attack table: the boss starts with 2 Souls
and holds at most 4, each a "less damage taken" multiplier of 15%; every 22 s it harvests, with a 3.1 s wind-up that
pulls the player towards the bier at 3.5 m a second and draws the Risen at 8 m a second, then strikes everything within
10 m of the bier for 1200%; every four Risen killed give it a Soul, and a blow that strikes no player and kills fewer
than four costs it one, and it stands for 2.5 s. The coordinating session ruled on 2026-12-10 that its phases change at
70% and 35%. The rule is `FCataclysmGraveHarvest`; the boss is `ACataclysmGraveGatekeeperCharacter`.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests never run on a pull
request. Reading the source as text does, and the proposal's rows are read beside it.

WHAT IS NOT: whether the Harvest moves, pulls, kills and counts in play, which only running it shows. The automation
tests `Cataclysm.DeathGraveyard.` and `Cataclysm.BossFloor.` check that.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
RULE_H = SOURCE / "Dungeon" / "CataclysmGraveyardHeadstones.h"
BOSS_H = SOURCE / "Character" / "CataclysmGraveGatekeeperCharacter.h"
GAME_MODE = SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp"
PROPOSAL = REPO_ROOT / "docs" / "Proposal_Death_Cataclysm_Boss.md"


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def braced(text: str, opener: str) -> str:
    """The braces-matched block that follows the first `opener` in `text`."""
    start = text.find(opener)
    assert start != -1, f"no longer has {opener!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[opening:index + 1]
    raise AssertionError(f"{opener!r} is not closed")


def figure(name: str, kind: str = "float") -> float:
    """A constant of `FCataclysmGraveHarvest`'s own body: the Risen's struct beside it has constants too."""
    rule = braced(code(RULE_H), "struct CATACLYSM_API FCataclysmGraveHarvest")
    match = re.search(rf"static constexpr {kind} {name} = (-?[0-9.]+)f?;", rule)
    assert match, f"FCataclysmGraveHarvest no longer states {kind} {name}"
    return float(match.group(1))


def row(number: int, name: str) -> str:
    """The proposal's attack-table row `number`, which names `name`."""
    rows = [line for line in PROPOSAL.read_text(encoding="utf-8").splitlines()
            if line.startswith(f"| {number} | **{name}**")]
    assert len(rows) == 1, f"the proposal has {len(rows)} rows for {name}, expected 1"
    return rows[0]


def test_the_proposals_rows_still_say_what_the_code_was_built_from():
    souls = row(4, "Souls")
    for said in ("It starts with 2 and holds at most 4", "multiplier of 15% for each Soul held"):
        assert said in souls, f"the proposal's Souls row no longer says {said!r}; the code was built from it"
    harvest = row(7, "The Harvest")
    for said in ("every 22 s", "For a wind-up of 3.1 s", "towards the bier at 3.5 m a second", "at 8 m a second",
                 "within 10 m of the bier, 1200%", "For every four Risen the blow kills, it gains a Soul",
                 "it loses one Soul, and it stands for 2.5 s"):
        assert said in harvest, f"the proposal's Harvest row no longer says {said!r}; the code was built from it"


def test_the_souls_are_the_proposals():
    assert figure("StartingSouls", "int32") == 2
    assert figure("MostSouls", "int32") == 4
    assert figure("LessDamageTakenPerSoul") == 0.15


def test_the_harvests_timing_reach_and_blow_are_the_proposals():
    assert figure("IntervalSeconds") == 22.0
    assert figure("WindUpSeconds") == 3.1
    assert figure("ReachCm") == 1000.0
    assert figure("DamagePercent") == 1200.0
    assert figure("PullCmPerSecond") == 350.0
    assert figure("DrawCmPerSecond") == 800.0


def test_its_souls_and_its_miss_are_the_proposals():
    assert figure("RisenPerSoul", "int32") == 4
    assert figure("StandSeconds") == 2.5


def test_its_phases_are_the_rulings_and_the_gatekeepers_are_unchanged():
    boss = code(BOSS_H)
    assert re.search(r"GraveSecondPhaseHealthFraction = 0\.70f;", boss), "its second phase is no longer at 70%"
    assert re.search(r"GraveThirdPhaseHealthFraction = 0\.35f;", boss), "its third phase is no longer at 35%"
    parent = code(SOURCE / "Character" / "CataclysmGatekeeperCharacter.h")
    assert re.search(r"SecondPhaseHealthFraction = 0\.60f;", parent), "the floor Gatekeeper's 60% moved"
    assert re.search(r"ThirdPhaseHealthFraction = 0\.30f;", parent), "the floor Gatekeeper's 30% moved"


def test_only_the_death_cataclysm_is_given_the_gatekeeper_of_the_graveyard():
    body = braced(code(GAME_MODE), "ACataclysmDungeonGameMode::CataclysmBossClassFor(")
    cases = re.findall(r"case ECataclysmType::(\w+):\s*return (\w+)::StaticClass\(\);", body)
    assert ("Death", "ACataclysmGraveGatekeeperCharacter") in cases, f"Death's boss is no longer the graveyard's: {cases}"
    assert [case for case in cases if case[1] == "ACataclysmGraveGatekeeperCharacter"] == [
        ("Death", "ACataclysmGraveGatekeeperCharacter")], f"another Cataclysm is given the graveyard's boss: {cases}"
