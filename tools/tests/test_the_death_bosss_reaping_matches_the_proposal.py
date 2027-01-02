"""The Death boss's Reaping is the proposal's row 9. Its slice of the Death boss.

WHY THIS EXISTS. `docs/Proposal_Death_Cataclysm_Boss.md`, row 9 of the attack table, lead cells "3, at 15% health and
every 20 s after": the boss runs to the mausoleum's steps, the doorway lights for 3.1 s while it pulls the player
towards the mausoleum, then one blow for each Soul it holds as it begins, and never fewer than one, 2.7 s apart, each
striking everything within 23 m of the steps for 1200%; each blow that strikes no player costs it a Soul; then it runs
back to the bier and stands for 2.5 s. The coordinating session accepted the plan on 2026-12-10 and ruled: the Reaping
before a Harvest due at the same time (R1); every 20 s counted from its start (R2); one shard a Reaping (R3); the pull
the Harvest's 3.5 m a second from the light to the last blow (R4); the brain held by `IsChannellingItsOwnAttack`, never
`TakesNoHostileAction` (R5); the boss and the reach at the proposal's (+15, 0), with a lit rectangle on the mausoleum's
face (R6); and, its clock unsaved, due at once after a load below 15% (R7).

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests never run on a pull
request. Reading the source as text does.

WHAT IS NOT: that the boss runs, pulls and strikes in a world, or that its brain chooses it. The automation tests
`Cataclysm.BossFloor.TheReaping...`, `...AReapingBlow...` and `...TheDeathBosssBrainBeginsTheReaping...` check that.
"""

from __future__ import annotations

import math
import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
RULE_H = SOURCE / "Dungeon" / "CataclysmGraveyardHeadstones.h"
FLOOR_H = SOURCE / "Dungeon" / "CataclysmDungeonFloor.h"
GRAVE_H = SOURCE / "Character" / "CataclysmGraveGatekeeperCharacter.h"
GRAVE_CPP = SOURCE / "Character" / "CataclysmGraveGatekeeperCharacter.cpp"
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


def constant(text: str, name: str) -> float:
    match = re.search(rf"static constexpr (?:float|int32) {name} = (-?[0-9.]+)f?;", text)
    assert match, f"no longer states {name}"
    return float(match.group(1))


def attack(name: str) -> float:
    """A constant of `FCataclysmDeathBossAttacks`' own body."""
    return constant(braced(code(RULE_H), "struct CATACLYSM_API FCataclysmDeathBossAttacks"), name)


def harvest(name: str) -> float:
    """A constant of `FCataclysmGraveHarvest`' own body."""
    return constant(braced(code(RULE_H), "struct CATACLYSM_API FCataclysmGraveHarvest"), name)


def floor(name: str) -> float:
    return constant(code(FLOOR_H), name)


def test_the_proposal_still_says_what_the_code_was_built_from():
    proposal = PROPOSAL.read_text(encoding="utf-8")
    row = next(line for line in proposal.splitlines() if line.startswith("| 9 | **The Reaping** |"))
    assert "| 3, at 15% health and every 20 s after |" in row
    for words in ("It runs to the mausoleum's steps, goes up on its feet, and the doorway lights.",
                  "One blow for each Soul it holds as it begins, and never fewer than one, 2.7 s apart, each striking "
                  "everything within 23 m of the steps, 1200%.",
                  "It pulls the player towards the mausoleum from the moment the doorway lights.",
                  "Each blow that strikes no player costs it a Soul.",
                  "A blow kills the Risen it reaches and gains no Soul from them; the Risen are not drawn anywhere "
                  "during the Reaping and keep coming for the player.",
                  "Then it runs back to the bier and stands for 2.5 s",
                  "The doorway lit for 3.1 s before the first blow; the 23 m reach marked before each blow",
                  "Creep_Run 0.8 repeated; Creep_GoesUp 0.8; Up_BeatsSteps 2.7 for each blow, the blow at 2.0"):
        assert words in row, words
    shards = next(line for line in proposal.splitlines() if line.startswith("| 5 | **Soul shards** |"))
    assert "a Reaping blow hits the player" in shards
    assert "One shard an attack" in shards
    assert "the Gatekeeper stands at (+15, 0)" in proposal
    assert "12 m deep on the centre line and 17.6 m deep at the side walls" in " ".join(proposal.split())


def move(name: str, clip: str) -> tuple[float, float]:
    """A movement's length and its blow, from the table of the boss's movements."""
    table = code(SOURCE / "Character" / "CataclysmAbominationMoves.h")
    match = re.search(rf'FMove {name}\{{TEXT\("{clip}"\), ([0-9.]+)f(?:, ([0-9.]+)f)?', table)
    assert match, f"no longer has {clip}"
    return float(match.group(1)), float(match.group(2) or 0.0)


def test_the_figures_are_row_nines():
    assert attack("ReapingHealthFraction") == 0.15
    assert attack("ReapingIntervalSeconds") == 20.0
    assert attack("ReapingLightSeconds") == 3.1
    assert attack("ReapingBlowSeconds") == 2.7
    assert attack("ReapingReachCm") == 2300.0
    assert attack("ReapingDamagePercent") == 1200.0
    assert attack("ReapingStandSeconds") == 2.5
    # One beat of its arms is one blow, and it is up on its feet before the first begins.
    beat, lands = move("UpBeatsSteps", "Up_BeatsSteps")
    goes_up, _ = move("CreepGoesUp", "Creep_GoesUp")
    assert (beat, lands) == (attack("ReapingBlowSeconds"), 2.0)
    assert goes_up + lands <= attack("ReapingLightSeconds")
    # A judgement ruled to be the Harvest's: its pull's 3.5 m a second (R4).
    assert attack("ReapingPullCmPerSecond") == harvest("PullCmPerSecond")
    # R6: the doorway, 2 m by 3 m.
    assert (attack("DoorwayWidthCm"), attack("DoorwayHeightCm")) == (200.0, 300.0)
    # Its length from the bier, upright: each way 15 m at 9 m a second and half a second to go down. Four Souls make 18.0 s
    # of the 20 from one to the next (R2); five, from ability level 2, make 20.7 s, so the next is due as it ends.
    way = 0.5 + attack("ReapingPlaceFromTheBierCm") / 900.0
    four = 2.0 * way + attack("ReapingLightSeconds") + attack("ReapingBlowSeconds") * 3 + attack("ReapingStandSeconds")
    assert round(four, 2) == 18.03
    assert round(four + attack("ReapingBlowSeconds"), 2) == 20.73


def test_the_south_end_is_the_proposals():
    # R6: the boss stands, and the 23 m is measured, at the front edge of the proposal's steps, 3 m in front of the face.
    half_length = floor("GraveyardInnerHalfLengthCm")
    half_width = floor("GraveyardInnerHalfWidthCm")
    face = half_length - floor("GraveyardMausoleumDepthCm")
    place = attack("ReapingPlaceFromTheBierCm")
    assert place == face - attack("ReapingStepsDepthCm") == 1500.0
    reach = attack("ReapingReachCm")
    assert half_length - (reach - place) == 1200.0
    side = place - math.sqrt(reach ** 2 - half_width ** 2)
    assert round((half_length + side) / 100.0, 1) == 17.6


def test_it_is_the_last_of_the_bosss_abilities_and_comes_before_a_harvest_due_with_it():
    header = code(GRAVE_H)
    assert "static constexpr int32 GraveReapingAbility = GraveSoulSiphonAbility + 1;" in header
    abilities = braced(code(GRAVE_CPP),
                       "TArray<FCataclysmEnemyAbility> ACataclysmGraveGatekeeperCharacter::EnemyAbilities() const")
    assert abilities.index("Abilities.Add(Siphon);") < abilities.index("Abilities.Add(Reaping);")
    wind_up = re.search(r"Reaping\.WindUpSeconds =([^;]*);", abilities)
    assert wind_up and "RunSecondsFor(" in wind_up.group(1) and "+ Attacks::ReapingLightSeconds" in wind_up.group(1)
    # R1: the Harvest is due only when the Reaping is not.
    assert "const bool bHarvestDue = World && !bReapingDue && IsHarvestDue(Now);" in abilities


def test_its_blows_are_an_area_and_knock_out_one_shard_a_reaping():
    source = code(GRAVE_CPP)
    assert 'ACataclysmGraveGatekeeperCharacter::ReapingTags = TEXT("Type.AOE.PointBlank, Type.Ranged");' in source
    noted = braced(source, "void ACataclysmGraveGatekeeperCharacter::NoteABlowOnThePlayer(")
    assert "bReapingShardGiven = true;" in noted
    strike = braced(source, "void ACataclysmGraveGatekeeperCharacter::StrikeWithTheReaping()")
    assert strike.index("bReapingBlowLanding = true;") < strike.index(
        "StrikeThese(Caught, Attacks::ReapingDamagePercent, ReapingTags);") < strike.index("bReapingBlowLanding = false;")
    assert "SetSouls(Souls - 1);" in strike
    begin = braced(source, "void ACataclysmGraveGatekeeperCharacter::BeginTheReaping()")
    assert "bReapingShardGiven = false;" in begin
    assert "ReapingBlows = FCataclysmDeathBossAttacks::ReapingBlowsFor(Souls);" in begin


def test_it_holds_the_brain_and_does_not_make_the_boss_passive():
    # R5: the boss is attacking through the whole Reaping and its stand, so its modifier rows keep working.
    channelling = braced(code(GRAVE_H), "virtual bool IsChannellingItsOwnAttack() const override")
    assert "bReaping" in channelling
    passive = braced(code(GRAVE_CPP), "bool ACataclysmGraveGatekeeperCharacter::TakesNoHostileAction() const")
    assert "bReaping" not in passive
    # Ruled 2026-12-10 with it: the Harvest and the stand after a missed Harvest hold the brain the same way, and the
    # Death boss's passive check is the Gatekeeper's alone.
    assert "bHarvesting" in channelling and "IsStandingAfterAMiss()" in channelling
    assert "return Super::TakesNoHostileAction();" in passive and "bHarvesting" not in passive


def test_its_clock_is_due_at_once_until_the_first_reaping():
    # R7: not saved, so a load below 15% reaps at the fight's first beat; the run and the light still warn 4.3 s at the least.
    assert "float NextReapingAt = 0.0f;" in code(GRAVE_H)
