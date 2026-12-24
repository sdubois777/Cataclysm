"""The Angler's C++ constants must agree with the simulation, and the Void's boss and escort with one another.

`game/Source/Cataclysm/Character/CataclysmAnglerCharacter.h` hard-codes the numbers `ARCHETYPES["Angler"]` and
`ABILITIES["Angler"]` design. The Python is authoritative. The Watcher has no row: it reads the Gatekeeper's, and its
warnings are held here to the walk-out rule, because no model holds them.

This reads the source, since continuous integration runs no automation test.
"""
from __future__ import annotations

import math
import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
for folder in (REPO_ROOT / "sim", REPO_ROOT / "tools" / "tests"):
    if str(folder) not in sys.path:
        sys.path.insert(0, str(folder))

from test_the_rift_duelist_matches_the_model import (  # noqa: E402
    CM_PER_METRE, DUNGEON_GAME_MODE, GAME_MODE_HEADER, SOURCE, constant, source)

from cataclysm_sim.enemy_abilities import (  # noqa: E402
    ATTACK_REACH, PLAYER_BODY_RADIUS, REACTION_ALLOWANCE, WALK_OUT_SPEED, abilities, is_telegraphed, warning_seconds)
from cataclysm_sim.enemy_stats import archetype, stats_on_floor  # noqa: E402

CHARACTERS = SOURCE / "Character"
HEADER = CHARACTERS / "CataclysmAnglerCharacter.h"
CPP = CHARACTERS / "CataclysmAnglerCharacter.cpp"
BODIES = CHARACTERS / "CataclysmVoidBodies.cpp"
WATCHER = CHARACTERS / "CataclysmWatcherCharacter.h"
EYE = CHARACTERS / "CataclysmDroppedEyeCharacter.h"


@pytest.mark.parametrize(("cpp_name", "field"), [
    ("DesignedAttackIntervalSeconds", "attack_interval"),
    ("DesignedResistancePercent", "resistance"),
    ("DesignedCritChancePercent", "crit_chance"),
    ("DesignedCritMultiplierPercent", "crit_multiplier"),
    ("DesignedEvasionPercent", "evasion"),
    ("DesignedEnergyShieldFraction", "energy_shield_fraction"),
    ("DesignedTurnRateDegreesPerSecond", "turn_rate_degrees"),
])
def test_a_stat_is_the_models(cpp_name, field):
    assert math.isclose(constant(cpp_name, HEADER), getattr(archetype("Angler"), field)), cpp_name


def test_its_walk_and_its_row_are_the_models():
    assert math.isclose(constant("DesignedWalkSpeedCmPerSecond", HEADER), archetype("Angler").move_speed * CM_PER_METRE)
    assert archetype("Angler").cataclysm == "Void"
    assert 'ArchetypeRow = TEXT("Angler");' in source(CPP)


def test_its_fallback_figures_are_the_models_tier_one_figures():
    stats = stats_on_floor("Common", 1, "Cataclysm", kind="Angler")
    assert constant("AnglerHealth", GAME_MODE_HEADER) == round(stats.health)
    assert constant("AnglerArmour", GAME_MODE_HEADER) == round(stats.armor)
    assert math.isclose(constant("AnglerAttackDamage", GAME_MODE_HEADER), 20.0 * archetype("Angler").damage_share)
    assert "Build(AnglerRarityStep, AnglerHealth, AnglerAttackDamage, &AnglerArmour);" in source(DUNGEON_GAME_MODE)


def test_its_bolt_is_the_models_quick_cast():
    _, bolt = abilities("Angler")
    assert bolt.quick_cast and not is_telegraphed(bolt, "Angler")
    assert math.isclose(constant("BoltRangeCm", HEADER), bolt.params["Range"] * CM_PER_METRE)
    assert math.isclose(constant("BoltRangeCm", HEADER), ATTACK_REACH["Angler"] * CM_PER_METRE)
    assert math.isclose(constant("BoltRadiusCm", HEADER), bolt.params["Radius"] * CM_PER_METRE)
    assert math.isclose(constant("BoltSpeedCmPerSecond", HEADER), bolt.params["Speed"])


def test_its_pull_is_the_models_and_can_be_left_in_time():
    pull, _ = abilities("Angler")
    assert is_telegraphed(pull, "Angler")
    assert math.isclose(constant("PullRadiusCm", HEADER), pull.params["Radius"] * CM_PER_METRE)
    assert math.isclose(constant("PullCooldownSeconds", HEADER), pull.cooldown)
    assert math.isclose(constant("PullWindUpSeconds", HEADER), warning_seconds(pull))
    inside = constant("PullRadiusCm", HEADER) - constant("PullMiddleFromThePlayerCm", HEADER)
    assert math.isclose(inside, pull.way_out_metres * CM_PER_METRE)
    # THE WHOLE BODY AS WELL, which the model's rule leaves out.
    needed = REACTION_ALLOWANCE + (pull.way_out_metres + PLAYER_BODY_RADIUS) / WALK_OUT_SPEED
    assert needed <= constant("PullWindUpSeconds", HEADER)



def test_it_does_not_pull_at_one_who_could_not_walk_out():
    """A circle nearer than this lies over somebody who stands in the group already."""
    pull, _ = abilities("Angler")
    walked = (warning_seconds(pull) - REACTION_ALLOWANCE) * WALK_OUT_SPEED
    least = pull.params["Radius"] + PLAYER_BODY_RADIUS - walked
    assert least * CM_PER_METRE <= constant("PullMiddleAtLeastCm", HEADER)
    assert constant("PullMiddleAtLeastCm", HEADER) < constant("PullMiddleFromThePlayerCm", HEADER)
    assert "Along >= PullMiddleAtLeastCm" in source(CPP)


@pytest.mark.parametrize(("seconds", "way_out_cm"), [
    ("StampWarningSeconds", "StampRadiusCm"),
])
def test_the_watchers_stamp_can_be_walked_out_of(seconds, way_out_cm):
    needed = REACTION_ALLOWANCE + constant(way_out_cm, WATCHER) / CM_PER_METRE / WALK_OUT_SPEED
    assert constant(seconds, WATCHER) == pytest.approx(needed, abs=1e-3)


def test_the_watchers_snap_can_be_left_from_beside_its_body():
    """THE BODY'S WIDTH IS PART OF THE WARNING: a narrower one, in its own model, would need a longer one."""
    radius = re.search(r"FCataclysmVoidBodies::Watcher\(\).*?CapsuleRadiusCm = ([\d.]+)f;", source(BODIES), re.DOTALL)
    boss = re.search(r"2\.0736", source(BODIES))
    assert radius and boss
    beside = float(radius.group(1)) * 2.0736 / CM_PER_METRE + PLAYER_BODY_RADIUS
    needed = REACTION_ALLOWANCE + (constant("SnapRadiusCm", WATCHER) / CM_PER_METRE - beside) / WALK_OUT_SPEED
    assert needed <= constant("SnapWarningSeconds", WATCHER)


def test_an_eyes_lane_can_be_left():
    needed = REACTION_ALLOWANCE + (constant("LaneHalfWidthCm", EYE) / CM_PER_METRE + PLAYER_BODY_RADIUS) / WALK_OUT_SPEED
    assert needed <= constant("LaneWarningSeconds", EYE)


def test_only_one_file_names_what_their_bodies_wear():
    """THE PLACE A NEW BODY FILLS. A path or a clip named in a creature's own file would survive the change."""
    for name in ("Watcher", "DroppedEye", "Angler"):
        code = re.sub(r"//[^\n]*", " ", source(CHARACTERS / f"Cataclysm{name}Character.cpp"))
        assert "/Game/" not in code, f"Cataclysm{name}Character.cpp names an asset; it belongs in {BODIES.name}"
        assert f"FCataclysmVoidBodies::{name}()" in code
