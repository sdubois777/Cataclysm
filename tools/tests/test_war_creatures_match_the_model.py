"""War's first three creatures' C++ constants must agree with the simulation.

`CataclysmShieldbearerCharacter.h`, `CataclysmArcherCharacter.h` and `CataclysmLegionaryCharacter.h` hard-code the
numbers `ARCHETYPES` in `sim/cataclysm_sim/enemy_stats.py` and `ABILITIES` and `ATTACK_REACH` in
`sim/cataclysm_sim/enemy_abilities.py` design for them (slice 1a of the War creatures plan, 2026-12-10). The Python is
authoritative: when this file fails, the usual fix is to change the C++.

WHY A SOURCE-TEXT TEST: continuous integration never builds the C++, so an automation test cannot run on a pull
request. This reads the headers, which are present either way. Metres in the model, centimetres in Unreal; the factor
of 100 is stated at each conversion. `tools/tests/test_wraith_matches_the_model.py` is the same check for the Wraith.
"""
from __future__ import annotations

import math
import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SIM = REPO_ROOT / "sim"
if str(SIM) not in sys.path:
    sys.path.insert(0, str(SIM))

CHARACTER_DIR = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character"
GAME_MODE_HEADER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Player" / "CataclysmGameMode.h"
DUNGEON_GAME_MODE = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmDungeonGameMode.cpp"
FLOOR_POPULATION_H = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmFloorPopulation.h"
GDD = REPO_ROOT / "docs" / "Cataclysm_GDD_v2.md"
CM_PER_METRE = 100.0

#: The three, in the order the enum lists them.
WAR_CREATURES = ("Shieldbearer", "Archer", "Legionary")


def source(path: pathlib.Path) -> str:
    if not path.is_file():
        pytest.fail(f"{path.relative_to(REPO_ROOT)} does not exist")
    return path.read_text(encoding="utf-8", errors="replace")


def header(creature: str) -> pathlib.Path:
    return CHARACTER_DIR / f"Cataclysm{creature}Character.h"


def cpp(creature: str) -> pathlib.Path:
    return CHARACTER_DIR / f"Cataclysm{creature}Character.cpp"


def constant(name: str, path: pathlib.Path) -> float:
    """The value of a `static constexpr float <name> = <number>f;` (or int32) line, or a `float <name> = <n>f;`."""
    match = re.search(
        rf"(?:static\s+constexpr\s+(?:float|int32)\s+|\bfloat\s+){re.escape(name)}\s*=\s*(-?\d+(?:\.\d+)?)f?\s*;",
        source(path))
    if match is None:
        pytest.fail(f"{path.name} has no '{name} = <number>;' line. If it was renamed, rename it here too.")
    return float(match.group(1))


def archetype(creature: str):
    from cataclysm_sim.enemy_stats import archetype as find

    return find(creature)


def ability(creature: str, name: str):
    from cataclysm_sim.enemy_abilities import abilities

    found = [each for each in abilities(creature) if each.name == name]
    assert len(found) == 1, f"ABILITIES[{creature!r}] holds {len(found)} abilities named {name!r}"
    return found[0]


def function_body(text: str, signature: str) -> str:
    start = text.find(signature)
    assert start != -1, f"the source has no {signature!r}"
    end = text.find("\n}", start)
    assert end != -1, f"{signature!r} is not closed"
    body = text[start:end]
    body = re.sub(r"/\*.*?\*/", " ", body, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", body)


# ---------------------------------------------------------------------------
# The stat block
# ---------------------------------------------------------------------------

@pytest.mark.parametrize("creature", WAR_CREATURES)
@pytest.mark.parametrize(("cpp_name", "field"), [
    ("DesignedAttackIntervalSeconds", "attack_interval"),
    ("DesignedResistancePercent", "resistance"),
    ("DesignedCritChancePercent", "crit_chance"),
    ("DesignedCritMultiplierPercent", "crit_multiplier"),
    ("DesignedEvasionPercent", "evasion"),
    ("DesignedEnergyShieldFraction", "energy_shield_fraction"),
    ("DesignedTurnRateDegreesPerSecond", "turn_rate_degrees"),
])
def test_a_stat_is_the_models(creature, cpp_name, field):
    stated = constant(cpp_name, header(creature))
    designed = getattr(archetype(creature), field)
    assert math.isclose(stated, designed), (
        f"{header(creature).name} says {cpp_name} = {stated}; ARCHETYPES[{creature!r}].{field} is {designed}.")


@pytest.mark.parametrize("creature", WAR_CREATURES)
def test_it_walks_at_the_models_speed(creature):
    stated = constant("DesignedWalkSpeedCmPerSecond", header(creature))
    assert math.isclose(stated, archetype(creature).move_speed * CM_PER_METRE), (
        f"{creature} walks at {stated} cm/s; the model's move_speed is {archetype(creature).move_speed} m/s.")


@pytest.mark.parametrize("creature", WAR_CREATURES)
def test_its_body_is_the_models_radius(creature):
    stated = constant(f"{creature}CapsuleRadius", header(creature))
    assert math.isclose(stated, archetype(creature).body_radius * CM_PER_METRE), (
        f"{creature}'s capsule is {stated} cm round; the model's body_radius is {archetype(creature).body_radius} m.")


@pytest.mark.parametrize("creature", WAR_CREATURES)
def test_it_reads_its_own_archetype_row(creature):
    """The DataTable row it reads health, damage and armour from is its own name in `EnemyArchetypes.csv`."""
    assert f'ArchetypeRow = TEXT("{creature}");' in source(cpp(creature))


@pytest.mark.parametrize("creature", WAR_CREATURES)
def test_its_fallback_figures_are_the_models_tier_one_figures(creature):
    """`ACataclysmGameMode`'s fallback figures, read when `DT_EnemyArchetypes` has no row: health and armour are
    `stats_on_floor("Common", 1, "Cataclysm", kind)` rounded, and the attack is the training dummy's 20 times the
    damage share, the Wraith's derivation."""
    from cataclysm_sim.enemy_stats import stats_on_floor

    stats = stats_on_floor("Common", 1, "Cataclysm", kind=creature)
    assert constant(f"{creature}Health", GAME_MODE_HEADER) == round(stats.health)
    assert constant(f"{creature}Armour", GAME_MODE_HEADER) == round(stats.armor)
    assert math.isclose(constant(f"{creature}AttackDamage", GAME_MODE_HEADER),
                        round(20.0 * archetype(creature).damage_share))


# ---------------------------------------------------------------------------
# Reach and abilities
# ---------------------------------------------------------------------------

def test_the_shieldbearer_swings_at_the_models_reach():
    from cataclysm_sim.enemy_abilities import ATTACK_REACH

    assert math.isclose(constant("DesignedMeleeReachCm", header("Shieldbearer")),
                        ATTACK_REACH["Shieldbearer"] * CM_PER_METRE)
    assert math.isclose(ATTACK_REACH["Shieldbearer"], ability("Shieldbearer", "Axe Swing").params["Radius"])


def test_the_wide_swing_is_the_models():
    from cataclysm_sim.enemy_abilities import wind_up_seconds

    wide = ability("Shieldbearer", "Wide Swing")
    h = header("Shieldbearer")
    assert math.isclose(constant("WideSwingRadiusCm", h), wide.params["Radius"] * CM_PER_METRE)
    assert math.isclose(constant("WideSwingAngleDegrees", h), wide.params["Angle"])
    assert math.isclose(constant("WideSwingCooldownSeconds", h), wide.cooldown)
    assert math.isclose(constant("WideSwingWindUpSeconds", h), wind_up_seconds(wide.params["Radius"]), abs_tol=1e-3)


def test_the_archer_holds_at_its_arrows_range():
    from cataclysm_sim.enemy_abilities import ATTACK_REACH

    arrow = ability("Archer", "Arrow")
    h = header("Archer")
    assert math.isclose(constant("ArrowRangeCm", h), ATTACK_REACH["Archer"] * CM_PER_METRE)
    assert math.isclose(constant("ArrowRangeCm", h), arrow.params["Range"] * CM_PER_METRE)
    assert constant("ArcherNoticeRadiusCm", h) >= constant("ArrowRangeCm", h), (
        "the Archer would notice the player only from inside its own range")


def test_the_arrow_is_the_models_quick_cast():
    arrow = ability("Archer", "Arrow")
    h = header("Archer")
    assert arrow.quick_cast and arrow.slot == "Basic"
    assert math.isclose(constant("ArrowRadiusCm", h), arrow.params["Radius"] * CM_PER_METRE)
    assert math.isclose(constant("ArrowSpeedCmPerSecond", h), arrow.params["Speed"])
    assert math.isclose(constant("ArrowWindUpSeconds", h), 0.5)
    body = function_body(source(cpp("Archer")), "TArray<FCataclysmEnemyAbility> ACataclysmArcherCharacter::EnemyAbilities")
    assert "bDrawsNoMarker = true" in body and "bIsBasicAttack = true" in body, (
        "the Arrow must be a quick cast with no marker, and the Archer's Basic attack")


def test_the_legionary_cuts_at_the_models_reach():
    from cataclysm_sim.enemy_abilities import ATTACK_REACH

    assert math.isclose(constant("DesignedMeleeReachCm", header("Legionary")),
                        ATTACK_REACH["Legionary"] * CM_PER_METRE)
    assert math.isclose(ATTACK_REACH["Legionary"], ability("Legionary", "Sword Cut").params["Radius"])


def test_the_lunge_is_the_models_and_beats_walking():
    from cataclysm_sim.enemy_abilities import wind_up_seconds

    lunge = ability("Legionary", "Lunge")
    h = header("Legionary")
    assert lunge.params["Mode"] == "Charge"
    assert math.isclose(constant("LungeRangeCm", h), lunge.params["Range"] * CM_PER_METRE)
    assert math.isclose(constant("LungeRadiusCm", h), lunge.params["Radius"] * CM_PER_METRE)
    assert math.isclose(constant("LungeCooldownSeconds", h), lunge.cooldown)
    assert math.isclose(constant("LungeWindUpSeconds", h), wind_up_seconds(lunge.params["Radius"]), abs_tol=1e-3)
    # A JUDGEMENT THE MODEL DOES NOT STATE: the run takes 0.7 seconds, the Wraith's and the Hellhound's.
    speed = constant("LungeSpeedCmPerSecond", h)
    assert speed > constant("DesignedWalkSpeedCmPerSecond", h), "a lunge slower than its walk is no lunge"
    assert math.isclose(constant("LungeRangeCm", h) / speed, 0.7, abs_tol=1e-3)


@pytest.mark.parametrize(("creature", "swing"), [("Shieldbearer", "Axe Swing"), ("Legionary", "Sword Cut")])
def test_a_swinging_creatures_ordinary_attack_is_a_swing(creature, swing):
    """Its Basic ability is `AttackTarget`, which plays the next swing clip and strikes when it connects."""
    assert ability(creature, swing).slot == "Basic"
    body = function_body(source(cpp(creature)), f"void ACataclysm{creature}Character::AttackTarget")
    assert "PlaySwingAt(" in body, f"{creature}'s AttackTarget does not play its swing"


@pytest.mark.parametrize("creature", WAR_CREATURES)
def test_each_entry_has_its_clip_and_release(creature):
    """`ClipFor(Index)` reads `AbilityClipNames[Index]` and `AbilityReleaseSeconds[Index]`, so each needs exactly one
    per entry of `EnemyAbilities`; one too few silently plays no clip for the last ability."""
    text = source(cpp(creature))
    entries = len(re.findall(
        r"FCataclysmEnemyAbility\s+\w+\s*;",
        function_body(text, f"TArray<FCataclysmEnemyAbility> ACataclysm{creature}Character::EnemyAbilities")))
    clips = re.search(r"AbilityClipNames\s*=\s*\{(.*?)\};", text, flags=re.DOTALL)
    releases = re.search(r"AbilityReleaseSeconds\s*=\s*\{(.*?)\};", text, flags=re.DOTALL)
    assert clips and releases, f"{cpp(creature).name} names no ability clips or no release times"
    assert entries >= 1
    assert len(re.findall(r'TEXT\("', clips.group(1))) == entries, (clips.group(1), entries)
    assert len([each for each in releases.group(1).split(",") if each.strip()]) == entries, (releases.group(1), entries)


# ---------------------------------------------------------------------------
# The dungeon reaches them, and the design document states them
# ---------------------------------------------------------------------------

@pytest.mark.parametrize("creature", WAR_CREATURES)
def test_the_dungeon_can_spawn_and_build_it(creature):
    assert re.search(rf"^\s*{creature},", source(FLOOR_POPULATION_H), flags=re.MULTILINE), (
        f"ECataclysmDungeonCreature has no {creature}")
    text = source(DUNGEON_GAME_MODE)
    assert f"case ECataclysmDungeonCreature::{creature}:\n\t\treturn ACataclysm{creature}Character::StaticClass();" \
        in text.replace("\r\n", "\n"), f"ClassFor does not return ACataclysm{creature}Character"
    assert f"Build({creature}RarityStep, {creature}Health, {creature}AttackDamage, &{creature}Armour);" in text


@pytest.mark.parametrize("creature", WAR_CREATURES)
def test_the_design_documents_table_is_the_models(creature):
    """Every ability row of its subsection in `docs/Cataclysm_GDD_v2.md`, both directions, with the check the other
    creatures' tables use."""
    tests_dir = str(pathlib.Path(__file__).resolve().parent)
    if tests_dir not in sys.path:
        sys.path.insert(0, tests_dir)
    from cataclysm_sim.enemy_abilities import abilities
    from test_enemy_abilities import assert_row_matches

    text = source(GDD).replace("\r\n", "\n")
    start = text.find(f"### **The {creature}**")
    assert start != -1, f"docs/Cataclysm_GDD_v2.md has no ### **The {creature}** subsection"
    end = min(each for each in (text.find("\n### ", start + 1), text.find("\n# ", start + 1)) if each != -1)
    section = text[start:end]
    for each in abilities(creature):
        assert_row_matches(section, each, creature)
