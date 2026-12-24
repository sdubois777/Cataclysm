"""The C++ figures of the six creatures agreed to on 2026-12-24 must be the simulation's.

`ARCHETYPES` and `ABILITIES` in `sim/cataclysm_sim` are authoritative; each creature's header hard-codes them. The Gorge,
the Splinterer, the Unburied, the Pallbearer and the Nailer are here; the last joins as it is written.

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
HEADER = {name: CHARACTERS / f"Cataclysm{name}Character.h" for name in ("Gorge", "Splinterer", "Unburied", "Pallbearer", "Nailer")}
CATACLYSM = {"Gorge": "Void", "Splinterer": "Void", "Unburied": "Death", "Pallbearer": "Death", "Nailer": "Death"}
CPP = {name: CHARACTERS / f"Cataclysm{name}Character.cpp" for name in HEADER}


@pytest.mark.parametrize("name", HEADER)
@pytest.mark.parametrize(("cpp_name", "field"), [
    ("DesignedAttackIntervalSeconds", "attack_interval"),
    ("DesignedResistancePercent", "resistance"),
    ("DesignedCritChancePercent", "crit_chance"),
    ("DesignedCritMultiplierPercent", "crit_multiplier"),
    ("DesignedEvasionPercent", "evasion"),
    ("DesignedTurnRateDegreesPerSecond", "turn_rate_degrees"),
])
def test_a_stat_is_the_models(name, cpp_name, field):
    assert math.isclose(constant(cpp_name, HEADER[name]), getattr(archetype(name), field)), cpp_name


@pytest.mark.parametrize("name", HEADER)
def test_its_walk_its_row_and_its_fallback_figures_are_the_models(name):
    kind = archetype(name)
    assert kind.cataclysm == CATACLYSM[name]
    assert f'ArchetypeRow = TEXT("{name}");' in source(CPP[name])
    assert math.isclose(constant("DesignedWalkSpeedCmPerSecond", HEADER[name]), kind.move_speed * CM_PER_METRE)
    stats = stats_on_floor("Common", 1, "Cataclysm", kind=name)
    assert constant(f"{name}Health", GAME_MODE_HEADER) == pytest.approx(stats.health, abs=0.51)
    assert math.isclose(constant(f"{name}AttackDamage", GAME_MODE_HEADER), 20.0 * kind.damage_share)
    armour = "nullptr"
    if stats.armor:
        armour = f"&{name}Armour"
        assert constant(f"{name}Armour", GAME_MODE_HEADER) == pytest.approx(stats.armor, abs=0.51)
    assert f"Build({name}RarityStep, {name}Health, {name}AttackDamage, {armour});" in source(DUNGEON_GAME_MODE)


def test_the_gorges_attacks_are_the_models():
    bite, slap = abilities("Gorge")
    header = HEADER["Gorge"]
    assert math.isclose(constant("BiteLengthCm", header), bite.params["Range"] * CM_PER_METRE)
    assert math.isclose(constant("BiteHalfWidthCm", header), bite.params["Radius"] * CM_PER_METRE)
    assert math.isclose(constant("BiteCooldownSeconds", header), bite.cooldown)
    assert math.isclose(constant("BiteWindUpSeconds", header), warning_seconds(bite))
    assert math.isclose(constant("DesignedMeleeReachCm", header), slap.params["Radius"] * CM_PER_METRE)
    assert slap.params["Radius"] == ATTACK_REACH["Gorge"]
    assert is_telegraphed(bite, "Gorge") and not is_telegraphed(slap, "Gorge")
    # EACH WINDOW THE NOTE NAMES: open for so long, and shut in so much more.
    assert constant("MouthStaysOpenSeconds", header) == 1.5 and "1.5 seconds and shuts in 0.4" in bite.note
    assert constant("MouthShutsSeconds", header) == 0.4


def test_the_splinterers_attacks_are_the_models():
    step, shard = abilities("Splinterer")
    header = HEADER["Splinterer"]
    assert math.isclose(constant("StepsAwayCm", header), step.params["Range"] * CM_PER_METRE)
    assert math.isclose(constant("StepCooldownSeconds", header), step.cooldown)
    assert math.isclose(constant("ShardLaneCm", header), shard.params["Range"] * CM_PER_METRE)
    assert math.isclose(constant("ShardRadiusCm", header), shard.params["Radius"] * CM_PER_METRE)
    assert math.isclose(constant("ShardSpeedCmPerSecond", header), shard.params["Speed"])
    assert math.isclose(constant("ShardWindUpSeconds", header), warning_seconds(shard))
    assert math.isclose(constant("ShardReachCm", header), ATTACK_REACH["Splinterer"] * CM_PER_METRE)
    assert is_telegraphed(shard, "Splinterer") and not is_telegraphed(step, "Splinterer")
    assert {constant(name, header) for name in ("FoldsSeconds", "GoneSeconds", "UnfoldsSeconds")} == {0.5}
    assert step.note.count("half a second") == 3


def test_the_unburieds_attacks_are_the_models():
    burst, claw = abilities("Unburied")
    header = HEADER["Unburied"]
    assert math.isclose(constant("CircleRadiusCm", header), burst.params["Radius"] * CM_PER_METRE)
    assert math.isclose(constant("ComesUpCooldownSeconds", header), burst.cooldown)
    assert math.isclose(constant("ComesUpWindUpSeconds", header), warning_seconds(burst))
    assert math.isclose(constant("DesignedMeleeReachCm", header), claw.params["Radius"] * CM_PER_METRE)
    assert claw.params["Radius"] == ATTACK_REACH["Unburied"]
    assert is_telegraphed(burst, "Unburied") and not is_telegraphed(claw, "Unburied")
    assert constant("MostAtOnce", header) == 3 and "At most three come up at once" in burst.note
    # IT CANNOT BE DOWN AGAIN BEFORE ITS COOLDOWN HAS RUN by more than the run back to its target.
    assert constant("DivesFromCm", header) > constant("GoesUnderBeyondCm", header)


def test_the_pallbearers_attacks_are_the_models():
    blow, fist = abilities("Pallbearer")
    header = HEADER["Pallbearer"]
    assert math.isclose(constant("CoffinHalfWidthCm", header), blow.params["Radius"] * CM_PER_METRE)
    assert math.isclose(constant("CoffinCooldownSeconds", header), blow.cooldown)
    assert math.isclose(constant("CoffinWindUpSeconds", header), warning_seconds(blow))
    assert math.isclose(constant("DesignedMeleeReachCm", header), fist.params["Radius"] * CM_PER_METRE)
    assert fist.params["Radius"] == ATTACK_REACH["Pallbearer"]
    assert is_telegraphed(blow, "Pallbearer") and not is_telegraphed(fist, "Pallbearer")
    assert constant("CoffinLaneCm", header) == 400.0 and "4 metres long" in blow.note
    assert constant("CoffinLiesSeconds", header) == 2.0 and "on the floor for 2 seconds" in blow.note
    assert constant("CoffinIsLiftedSeconds", header) == 0.9 and "lifts it in 0.9" in blow.note
    assert constant("CarryingDamageTakenShare", header) == 0.5 and "all of a blow instead of half" in blow.note


def test_the_nailers_attacks_are_the_models():
    nails, chains = abilities("Nailer")
    header = HEADER["Nailer"]
    warns, apart = constant("NailWarnsSeconds", header), constant("NailsApartSeconds", header)
    assert math.isclose(constant("NailRadiusCm", header), nails.params["Radius"] * CM_PER_METRE)
    assert math.isclose(warns, warning_seconds(nails))
    assert math.isclose(constant("ChainsWarnSeconds", header), warning_seconds(chains))
    assert math.isclose(constant("NailReachCm", header), ATTACK_REACH["Nailer"] * CM_PER_METRE)
    assert is_telegraphed(nails, "Nailer") and is_telegraphed(chains, "Nailer")
    assert [round(warns + apart * one, 2) for one in range(3)] == [0.8, 1.4, 2.0] and "0.8, 1.4 and 2.0" in nails.note
    # THE TRIANGLE: 3.5 metres from nail to nail, a nail 2 metres from its middle and a side 1 metre.
    side = constant("NailsApartCm", header) / CM_PER_METRE
    assert side == 3.5 and "3.5 metres" in nails.note
    assert side / math.sqrt(3) == pytest.approx(chains.params["Radius"], abs=0.05)
    assert side / math.sqrt(12) == pytest.approx(chains.way_out_metres, abs=0.05)
    # FOUR SECONDS WITHOUT NAILS after the chains, for an interval that begins at the first nail.
    strikes = warns + 2 * apart + constant("ChainsWarnSeconds", header)
    assert warns + constant("DesignedAttackIntervalSeconds", header) - strikes == pytest.approx(4.0)


def test_the_nailers_triangle_can_be_walked_out_of():
    """FROM ITS MIDDLE, the whole body as well, after the time it takes to notice."""
    header = HEADER["Nailer"]
    way_out = constant("NailsApartCm", header) / CM_PER_METRE / math.sqrt(12) + PLAYER_BODY_RADIUS
    assert REACTION_ALLOWANCE + way_out / WALK_OUT_SPEED <= constant("ChainsWarnSeconds", header)
    nail = constant("NailRadiusCm", header) / CM_PER_METRE + PLAYER_BODY_RADIUS
    assert REACTION_ALLOWANCE + nail / WALK_OUT_SPEED <= constant("NailWarnsSeconds", header) + 0.01


def test_three_unburied_round_one_player_can_be_walked_out_of():
    """BETWEEN TWO OF THREE CIRCLES that stand 120 degrees apart, the longest way out there is, the whole body as well."""
    header = HEADER["Unburied"]
    beside = constant("BesideCm", header) / CM_PER_METRE
    radius = constant("CircleRadiusCm", header) / CM_PER_METRE
    assert beside < radius, "the player would stand outside the circle that is laid for them"
    along = beside * math.cos(math.radians(60))
    way_out = along + math.sqrt(radius ** 2 - beside ** 2 + along ** 2) + PLAYER_BODY_RADIUS
    assert REACTION_ALLOWANCE + way_out / WALK_OUT_SPEED <= constant("ComesUpWindUpSeconds", header)


@pytest.mark.parametrize(("name", "half_width", "seconds"), [
    ("Gorge", "BiteHalfWidthCm", "BiteWindUpSeconds"),
    ("Splinterer", "ShardRadiusCm", "ShardWindUpSeconds"),
    ("Pallbearer", "CoffinHalfWidthCm", "CoffinWindUpSeconds"),
])
def test_a_lane_can_be_stepped_out_of(name, half_width, seconds):
    """OUT OF ITS SIDE, the whole body as well, after the time it takes to notice."""
    out = constant(half_width, HEADER[name]) / CM_PER_METRE + PLAYER_BODY_RADIUS
    assert REACTION_ALLOWANCE + out / WALK_OUT_SPEED <= constant(seconds, HEADER[name])


@pytest.mark.parametrize("name", HEADER)
def test_only_the_table_of_bodies_names_what_it_wears(name):
    code = re.sub(r"//[^\n]*", " ", source(CPP[name]))
    assert "/Game/" not in code
    assert f"FCataclysmVoidBodies::{name}()" in code


@pytest.mark.parametrize("name", HEADER)
def test_no_build_has_it_before_its_body(name):
    """THE SWITCH. It is turned in the change that brings the body, and this line with it."""
    population = source(SOURCE / "Dungeon" / "CataclysmFloorPopulation.cpp")
    assert f"bool FCataclysmFloorPopulator::bThe{name}IsPlaced = false;" in population
