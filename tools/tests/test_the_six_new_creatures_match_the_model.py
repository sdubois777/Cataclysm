"""The C++ figures of the six creatures agreed to on 2026-12-24 must be the simulation's.

`ARCHETYPES` and `ABILITIES` in `sim/cataclysm_sim` are authoritative; each creature's header hard-codes them. The Gorge,
the Splinterer, the Unburied, the Pallbearer, the Nailer and the Walking Grave are all here.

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
CATACLYSM = {"Gorge": "Void", "Splinterer": "Void", "Unburied": "Death", "Pallbearer": "Death", "Nailer": "Death", "Walking Grave": "Death"}


def joined(name: str) -> str:
    """Its name in the code: "WalkingGrave". Its row in the table is "Walking_Grave"."""
    return name.replace(" ", "")


HEADER = {name: CHARACTERS / f"Cataclysm{joined(name)}Character.h" for name in CATACLYSM}
CPP = {name: CHARACTERS / f"Cataclysm{joined(name)}Character.cpp" for name in HEADER}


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
    row = name.replace(" ", "_")
    assert kind.cataclysm == CATACLYSM[name]
    assert f'ArchetypeRow = TEXT("{row}");' in source(CPP[name])
    assert math.isclose(constant("DesignedWalkSpeedCmPerSecond", HEADER[name]), kind.move_speed * CM_PER_METRE)
    stats = stats_on_floor("Common", 1, "Cataclysm", kind=name)
    assert constant(f"{joined(name)}Health", GAME_MODE_HEADER) == pytest.approx(stats.health, abs=0.51)
    assert math.isclose(constant(f"{joined(name)}AttackDamage", GAME_MODE_HEADER), 20.0 * kind.damage_share)
    armour = "nullptr"
    if stats.armor:
        armour = f"&{joined(name)}Armour"
        assert constant(f"{joined(name)}Armour", GAME_MODE_HEADER) == pytest.approx(stats.armor, abs=0.51)
    assert f"Build({joined(name)}RarityStep, {joined(name)}Health, {joined(name)}AttackDamage, {armour});" in source(DUNGEON_GAME_MODE)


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


def test_the_walking_graves_attacks_are_the_models():
    falls, grave = abilities("Walking Grave")
    header = HEADER["Walking Grave"]
    for ability, radius, warns, waits in ((falls, "FallRadiusCm", "FallWindUpSeconds", "FallCooldownSeconds"),
                                          (grave, "GraveHalfWidthCm", "GraveWindUpSeconds", "GraveCooldownSeconds")):
        assert math.isclose(constant(radius, header), ability.params["Radius"] * CM_PER_METRE)
        assert math.isclose(constant(warns, header), warning_seconds(ability))
        assert math.isclose(constant(waits, header), ability.cooldown)
        assert is_telegraphed(ability, "Walking Grave")
    reach = constant("FallAheadCm", header) + constant("FallRadiusCm", header)
    assert reach == constant("FallsWithinCm", header) == ATTACK_REACH["Walking Grave"] * CM_PER_METRE
    assert constant("BodyRadiusCm", header) == archetype("Walking Grave").body_radius * CM_PER_METRE
    assert constant("GraveLaneCm", header) == 800.0 and "8 metres long" in grave.note
    assert constant("GetsUpSeconds", header) == 1.2 and "1.2 seconds" in falls.note


def test_the_walking_graves_circle_can_be_walked_out_of():
    """FROM ITS FRONT, where a player stands against it, past its middle to the far edge or out of its side."""
    header = HEADER["Walking Grave"]
    ahead, radius = (constant(name, header) / CM_PER_METRE for name in ("FallAheadCm", "FallRadiusCm"))
    stands = constant("BodyRadiusCm", header) / CM_PER_METRE + PLAYER_BODY_RADIUS - ahead
    assert stands > 0.0, "the player would stand behind the circle's middle"
    way_out = radius + PLAYER_BODY_RADIUS - stands
    assert REACTION_ALLOWANCE + way_out / WALK_OUT_SPEED <= constant("FallWindUpSeconds", header)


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
    ("Walking Grave", "GraveHalfWidthCm", "GraveWindUpSeconds"),
])
def test_a_lane_can_be_stepped_out_of(name, half_width, seconds):
    """OUT OF ITS SIDE, the whole body as well, after the time it takes to notice."""
    out = constant(half_width, HEADER[name]) / CM_PER_METRE + PLAYER_BODY_RADIUS
    assert REACTION_ALLOWANCE + out / WALK_OUT_SPEED <= constant(seconds, HEADER[name])


@pytest.mark.parametrize("name", HEADER)
def test_only_the_table_of_bodies_names_what_it_wears(name):
    code = re.sub(r"//[^\n]*", " ", source(CPP[name]))
    # WHAT IS NO PART OF THE BODY is named by the class that shows it: the tear beside a Splinterer, a Nailer's nail and its chain, the
    # earth over an Unburied, the coffins a Walking Grave has lost, and the effects a blow throws up, which the test at the end of this file reads.
    others = {"Splinterer": {"SplintererTear"}, "Nailer": {"Nailer/SM_Nailer_Nail", "Nailer/M_Nailer_Chain", "SM_Death_chain"},
              "Unburied": {"Unburied/Heap/"}, "Walking Grave": {"WalkingGrave/Coffin"}}.get(name, set())
    named = {path for path in re.findall(r'"(/Game/[^."]+)', code) if not path.startswith("/Game/Effects/Systems/Skills/")}
    assert all(any(other in path for other in others) for path in named), named
    assert not any(f"/SK_{joined(name)}." in path + "." for path in named)
    assert f"FCataclysmVoidBodies::{joined(name)}()" in code


@pytest.mark.parametrize("name", HEADER)
def test_every_one_is_placed(name):
    """THE SWITCH. It was turned in the change that brought the body: four on 2026-12-30, the last two on 2026-12-31."""
    population = source(SOURCE / "Dungeon" / "CataclysmFloorPopulation.cpp")
    assert f"bool FCataclysmFloorPopulator::bThe{joined(name)}IsPlaced = true;" in population


@pytest.mark.parametrize("name", HEADER)
def test_what_its_blow_throws_up_has_a_file_and_is_loaded_ahead(name):
    """An effect whose file is missing is left out of the blow, and nothing in play says so."""
    text = source(CPP[name])
    named = dict(re.findall(r'::(\w+Path) = TEXT\("/Game/(Effects/[\w/]+)\.\w+"\);', text))
    assert named
    ahead = re.search(r"BlowEffects = \{([^}]*)\};", text).group(1)
    assert {one.strip() for one in ahead.split(",")} == set(named)
    for path in named.values():
        assert (REPO_ROOT / "game/Content" / f"{path}.uasset").is_file(), path


@pytest.mark.parametrize(("name", "thing", "how_many"), [("Splinterer", "SplintererTear", 3), ("Nailer", "NailersNail", 3)])
def test_what_its_attack_sets_down_is_loaded_ahead_and_never_waited_for(name, thing, how_many):
    """The second tear and a nail appear in the middle of a fight, where the game must not stop to read their files."""
    code = re.sub(r"//[^\n]*", " ", source(CPP[name]))
    assert "TryLoad" not in code and "LoadObject" not in code
    named = set(re.findall(rf"ACataclysm{thing}::(\w+Path) = TEXT", code))
    assert len(named) == how_many
    ahead = re.search(r"BlowThings = \{([^}]*)\};", code).group(1)
    assert {one.strip() for one in ahead.split(",")} == {f"ACataclysm{thing}::{each}" for each in named}
    assert named == set(re.findall(r"FCataclysmReadyAssets::Get<\w+>\((\w+Path)\)", code))
    assert "Files.Append(BlowThings);" in source(CHARACTERS / "CataclysmDressedCreatureCharacter.cpp")


def test_the_earth_and_the_coffins_are_loaded_ahead_and_never_waited_for():
    """The same for what is named by a list, or shown by a function that is told which movement."""
    for name, thing in (("Unburied", "UnburiedsEarth"), ("Walking Grave", "GravesCoffin")):
        code = re.sub(r"//[^\n]*", " ", source(CPP[name]))
        assert "TryLoad" not in code and "LoadObject" not in code
        named = set(re.findall(rf"ACataclysm{thing}::(\w+Paths?)(?:\[Models\])? = ", code))
        assert len(named) == (6 if name == "Unburied" else 3)
        for each in named:
            assert len(re.findall(rf"\b{each}\b", code)) >= 3, f"{each} is named, loaded ahead and shown"
            if name == "Unburied":
                assert f"ACataclysm{thing}::{each}" in re.search(r"BlowThings = \{([^}]*)\};", code).group(1)
            else:
                assert f"BlowThings.Append(ACataclysm{thing}::{each}, ACataclysm{thing}::Models);" in code


@pytest.mark.parametrize("name", ["Gorge", "Unburied", "Walking Grave"])
def test_it_is_as_wide_as_the_models(name):
    bodies = source(CHARACTERS / "CataclysmVoidBodies.cpp")
    its = bodies[bodies.index(f"FCataclysmVoidBodies::{joined(name)}()"):]
    assert float(re.search(r"One\.CapsuleRadiusCm = ([\d.]+)f;", its).group(1)) == pytest.approx(archetype(name).body_radius * CM_PER_METRE)
