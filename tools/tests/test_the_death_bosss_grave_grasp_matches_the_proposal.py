"""The Death boss's Grave Grasp is the proposal's row 3, and its lane follows the walk-out rule. Slice 3e of the Death boss.

WHY THIS EXISTS. `docs/Proposal_Death_Cataclysm_Boss.md`, row 3 of the attack table: every 8 s when the player is further
than 8 m, a ghost hand travels from the boss along a straight line to the wall at 15 m a second, over the headstones; if it
reaches the player, 150%, the player is dragged to 3 m in front of the boss, and a shard is knocked out where the player was
caught; warned by a line marker 3 m wide for 1.1 s. Since 2027-01-01 The Cursed Abomination drives its arm into the ground
for it. The coordinating session accepted the plan and its rulings on
2026-12-10: the drag goes through the one displacement body (a); the blow is an area blow, not
evaded (G7), so tagged as the Throw's burst is; and its arm goes into the ground as the hand starts. The rule is
`FCataclysmDeathBossAttacks`.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests never run on a pull
request. Reading the source as text does.

WHAT IS NOT: whether the hand catches, drags and stops in play. The automation tests `Cataclysm.DeathGraveyard.` and
`Cataclysm.BossFloor.` check that.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
RULE_H = SOURCE / "Dungeon" / "CataclysmGraveyardHeadstones.h"
MOVES_H = SOURCE / "Character" / "CataclysmAbominationMoves.h"
PSYKER_H = SOURCE / "Character" / "CataclysmPsykerCharacter.h"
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


def test_the_proposal_still_says_what_the_code_was_built_from():
    text = PROPOSAL.read_text(encoding="utf-8")
    for said in ("Every 8 s when the player is further than 8 m",
                 "along a straight line to the wall at 15 m a second, over the headstones",
                 "150%, the player is dragged to 3 m in front of the Gatekeeper",
                 "a shard is knocked out where the player was caught",
                 "A line marker 3 m wide for 1.1 s", "Creep_ArmIn 2.2, Up_ArmIn 2.4, the hand starting at 1.1"):
        assert said in text, f"the proposal no longer says {said!r}; the code was built from it"


def test_grave_grasps_figures_are_the_proposals():
    assert attack("GraspMinRangeCm") == 800.0
    assert attack("GraspCooldownSeconds") == 8.0
    assert attack("GraspHalfWidthCm") * 2.0 == 300.0
    assert attack("GraspSpeedCmPerSecond") == 1500.0
    assert attack("GraspDamagePercent") == 150.0
    assert attack("GraspLeavesAtCm") == 300.0
    assert attack("WarningSeconds") == 1.1


def test_its_lane_follows_the_psykers_walk_out_rule():
    """A player in the middle of the lane must be able to step out of it in the warning: half its width is within reach."""
    psyker = code(PSYKER_H)
    speed_m = constant(psyker, "WalkOutSpeedCmPerSecond") / 100.0
    reaction = constant(psyker, "WalkOutReactionSeconds")
    assert (speed_m, reaction) == (5.92, 0.3), "the walk-out rule's figures have moved"
    allowed_cm = speed_m * (attack("WarningSeconds") - reaction) * 100.0
    assert attack("GraspHalfWidthCm") <= allowed_cm


def test_its_blow_is_an_area_blow_so_it_is_not_evaded():
    """G7, ruled 2026-12-10: as the Sweep's and the Throw's; the way to avoid it is to leave the lane.

    `Type.AOE` alone is not area damage: `UCataclysmSkillEffects::IsAreaDamage` reads only the point-blank and aura
    tags, and the window of 2026-12-10 found a player with evasion evade a Grasp tagged `Type.AOE, Type.Ranged`.
    """
    match = re.search(r'GraveGraspTags = TEXT\("([^"]*)"\);', code(GRAVE_CPP))
    assert match, "no longer names Grave Grasp's tags"
    tags = [tag.strip() for tag in match.group(1).split(",")]
    assert tags == ["Type.AOE.PointBlank", "Type.Ranged"]
    effects = code(SOURCE / "AbilitySystem" / "CataclysmSkillEffects.cpp")
    assert re.search(r'PointBlankAreaTagName\s*=\s*TEXT\("Type\.AOE\.PointBlank"\)', effects), (
        "the area check no longer reads Type.AOE.PointBlank; Grave Grasp may now be evaded")


def test_the_hand_strikes_before_it_drags_and_drags_through_the_one_displacement_body():
    """(a) and (b): the blow first, so the shard is recorded where the player was caught; then the game's one pull."""
    body = braced(code(GRAVE_CPP), "void ACataclysmGraveGatekeeperCharacter::StepTheGrasp(float DeltaSeconds)")
    strike = body.find("StrikeThese(")
    pull = body.find("UCataclysmSkillEffects::ApplyPullFrom(")
    assert strike != -1 and pull != -1, "no longer strikes and pulls"
    assert strike < pull, "the drag must come after the blow, or the shard leaves from where the player was left"
    assert "SetActorLocation" not in body.replace("Hand->SetActorLocation", ""), (
        "something other than the hand is set in place; the drag must be swept, not a teleport")


def test_its_arm_goes_into_the_ground_as_the_hand_starts_and_stays_until_it_is_out():
    """Creeping and upright, its blow is the warning's 1.1 s, and nothing else begins until the movement has ended.

    The automation test
    `Cataclysm.BossFloor.TheDeathBosssArmGoesIntoTheGroundAsTheHandStartsAndHoldsItUntilItIsOut` checks it in a world.
    """
    table = code(MOVES_H)
    for name, clip, seconds in (("CreepArmIn", "Creep_ArmIn", 2.2), ("UpArmIn", "Up_ArmIn", 2.4)):
        match = re.search(rf'FMove {name}\{{TEXT\("{clip}"\), ([0-9.]+)f, ([0-9.]+)f', table)
        assert match, f"no longer has {clip}"
        assert (float(match.group(1)), float(match.group(2))) == (seconds, attack("WarningSeconds"))
    source = code(GRAVE_CPP)
    assert "Moves::UpArmIn : Moves::CreepArmIn" in source
