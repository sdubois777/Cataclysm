"""War's creatures' C++ constants must agree with the simulation.

`Cataclysm<Creature>Character.h` for the Shieldbearer, the Archer and the Legionary (slice 1a of the War creatures
plan) and the Gunner, the Diver and the Centurion (slice 1b), both 2026-12-10, hard-code the numbers `ARCHETYPES` in
`sim/cataclysm_sim/enemy_stats.py` and `ABILITIES` and `ATTACK_REACH` in `sim/cataclysm_sim/enemy_abilities.py`
design for them. The Python is authoritative: when this file fails, the usual fix is to change the C++.

The measured strike times are held to `game/docs/enemy-source-assets.md` instead, which records the measurement.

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

#: The six, in the order the enum lists them.
WAR_CREATURES = ("Shieldbearer", "Archer", "Legionary", "Gunner", "Diver", "Centurion")
ASSET_RECORD = REPO_ROOT / "game" / "docs" / "enemy-source-assets.md"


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


@pytest.mark.parametrize(("creature", "swing"), [("Shieldbearer", "Axe Swing"), ("Legionary", "Sword Cut"),
                                               ("Diver", "Blade Cut"), ("Centurion", "Greatsword Swing")])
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


# ---------------------------------------------------------------------------
# Slice 1b: the Gunner, the Diver and the Centurion
# ---------------------------------------------------------------------------

def test_the_gunner_holds_at_its_spread_shots_range():
    from cataclysm_sim.enemy_abilities import ATTACK_REACH

    h = header("Gunner")
    assert math.isclose(constant("SpreadShotRangeCm", h), ATTACK_REACH["Gunner"] * CM_PER_METRE)
    assert math.isclose(constant("SpreadShotRangeCm", h), ability("Gunner", "Spread Shot").params["Range"] * CM_PER_METRE)
    assert constant("GunnerNoticeRadiusCm", h) >= constant("TheElevenRangeCm", h), (
        "the Gunner would notice the player only from inside its long shot's range")


def test_the_spread_shot_is_the_models_quick_cast():
    spread = ability("Gunner", "Spread Shot")
    h = header("Gunner")
    assert spread.quick_cast and spread.slot == "Basic"
    assert math.isclose(constant("SpreadShotRadiusCm", h), spread.params["Radius"] * CM_PER_METRE)
    assert math.isclose(constant("SpreadShotSpeedCmPerSecond", h), spread.params["Speed"])
    assert constant("SpreadShotPellets", h) == spread.params["Count"]
    assert math.isclose(constant("SpreadShotWindUpSeconds", h), 0.5)
    body = function_body(source(cpp("Gunner")), "TArray<FCataclysmEnemyAbility> ACataclysmGunnerCharacter::EnemyAbilities")
    assert "bDrawsNoMarker = true" in body and "bIsBasicAttack = true" in body, (
        "the Spread Shot must be a quick cast with no marker, and the Gunner's Basic attack")


def test_the_eleven_is_the_models_marked_lane():
    from cataclysm_sim.enemy_abilities import warning_seconds, wind_up_seconds

    eleven = ability("Gunner", "The Eleven")
    h = header("Gunner")
    assert eleven.slot == "Heavy" and not eleven.quick_cast
    assert math.isclose(constant("TheElevenRangeCm", h), eleven.params["Range"] * CM_PER_METRE)
    assert math.isclose(constant("TheElevenRadiusCm", h), eleven.params["Radius"] * CM_PER_METRE)
    assert math.isclose(constant("TheElevenSpeedCmPerSecond", h), eleven.params["Speed"])
    assert math.isclose(constant("TheElevenCooldownSeconds", h), eleven.cooldown)
    # AS LONG AS ITS ANIMATION TAKES TO THE SHOT, which is longer than its lane asks for.
    assert math.isclose(constant("TheElevenWindUpSeconds", h), warning_seconds(eleven), abs_tol=1e-3)
    assert math.isclose(constant("TheElevenReleaseSeconds", h), eleven.animation_seconds, abs_tol=1e-3)
    assert warning_seconds(eleven) > wind_up_seconds(eleven.params["Radius"])
    # IT PIERCES, so the lane its brain marks is what it hits: a piercing projectile's radius is its body's.
    assert constant("TheElevenPierce", h) > 0


def test_the_diver_cuts_at_the_models_reach():
    from cataclysm_sim.enemy_abilities import ATTACK_REACH

    assert math.isclose(constant("DesignedMeleeReachCm", header("Diver")), ATTACK_REACH["Diver"] * CM_PER_METRE)
    assert math.isclose(ATTACK_REACH["Diver"], ability("Diver", "Blade Cut").params["Radius"])


def test_the_dive_is_the_models_and_beats_walking():
    from cataclysm_sim.enemy_abilities import wind_up_seconds

    dive = ability("Diver", "Dive")
    h = header("Diver")
    assert dive.params["Mode"] == "Leap"
    assert math.isclose(constant("DiveRangeCm", h), dive.params["Range"] * CM_PER_METRE)
    assert math.isclose(constant("DiveRadiusCm", h), dive.params["Radius"] * CM_PER_METRE)
    assert math.isclose(constant("DiveCooldownSeconds", h), dive.cooldown)
    assert math.isclose(constant("DiveWindUpSeconds", h), wind_up_seconds(dive.params["Radius"]), abs_tol=1e-3)
    # IT DIVES FROM FURTHER THAN IT COULD WALK DURING THE WIND-UP, and not from inside its own circle.
    text = source(h)
    assert re.search(r"DiveMinimumRangeCm\s*=\s*DesignedWalkSpeedCmPerSecond\s*\*\s*DiveWindUpSeconds\s*;", text)
    walked = constant("DesignedWalkSpeedCmPerSecond", h) * constant("DiveWindUpSeconds", h)
    assert walked < constant("DiveRangeCm", h)
    assert walked > constant("DiveRadiusCm", h) + constant("DiverCapsuleRadius", h)


def test_the_wing_flap_is_the_models_and_pushes():
    from cataclysm_sim.enemy_abilities import wind_up_seconds

    flap = ability("Diver", "Wing Flap")
    h = header("Diver")
    assert math.isclose(constant("WingFlapRadiusCm", h), flap.params["Radius"] * CM_PER_METRE)
    assert math.isclose(constant("WingFlapKnockbackCm", h), flap.params["Knockback"] * CM_PER_METRE)
    assert math.isclose(constant("WingFlapCooldownSeconds", h), flap.cooldown)
    assert math.isclose(constant("WingFlapWindUpSeconds", h), wind_up_seconds(flap.params["Radius"]), abs_tol=1e-3)
    body = function_body(source(cpp("Diver")), "void ACataclysmDiverCharacter::FlapTheWings")
    assert "UCataclysmSkillEffects::ApplyKnockback(" in body, (
        "the wing flap must shove through ApplyKnockback, which refuses a target immune to being knocked back")


def test_the_dive_cannot_be_hit_while_it_is_in_the_air():
    """Ruled 2026-12-06, "No, only after it lands": untargetable for the wind-up, which is the time it is in the air."""
    body = function_body(source(cpp("Diver")), "void ACataclysmDiverCharacter::BeginEnemyAbilityWindUp")
    assert "UCataclysmSkillEffects::ApplyUntargetable(this, this, DiveWindUpSeconds)" in body


def test_the_centurion_swings_at_the_models_reach():
    from cataclysm_sim.enemy_abilities import ATTACK_REACH

    assert math.isclose(constant("DesignedMeleeReachCm", header("Centurion")),
                        ATTACK_REACH["Centurion"] * CM_PER_METRE)
    assert math.isclose(ATTACK_REACH["Centurion"], ability("Centurion", "Greatsword Swing").params["Radius"])


def test_the_sword_throw_is_the_models_lob():
    from cataclysm_sim.enemy_abilities import lob_minimum_range, wind_up_seconds

    throw = ability("Centurion", "Sword Throw")
    h = header("Centurion")
    assert math.isclose(constant("ThrowRangeCm", h), throw.params["Range"] * CM_PER_METRE)
    assert math.isclose(constant("ThrowRadiusCm", h), throw.params["Radius"] * CM_PER_METRE)
    assert math.isclose(constant("ThrowApexFraction", h), throw.params["Arc"])
    assert math.isclose(constant("ThrowCooldownSeconds", h), throw.cooldown)
    assert math.isclose(constant("ThrowWindUpSeconds", h), wind_up_seconds(throw.params["Radius"]), abs_tol=1e-3)
    assert re.search(r"ThrowMinimumRangeCm\s*=\s*ThrowRadiusCm\s*\+\s*CenturionCapsuleRadius\s*;", source(h))
    assert math.isclose(constant("ThrowRadiusCm", h) + constant("CenturionCapsuleRadius", h),
                        lob_minimum_range(throw, "Centurion") * CM_PER_METRE)


def test_the_return_is_the_models():
    from cataclysm_sim.enemy_abilities import wind_up_seconds

    back = ability("Centurion", "Return to the Sword")
    h = header("Centurion")
    assert back.params["Mode"] == "Recall"
    assert math.isclose(constant("ReturnRangeCm", h), back.params["Range"] * CM_PER_METRE)
    assert math.isclose(constant("ReturnRadiusCm", h), back.params["Radius"] * CM_PER_METRE)
    assert math.isclose(constant("ReturnCooldownSeconds", h), back.cooldown)
    assert math.isclose(constant("ReturnWindUpSeconds", h), wind_up_seconds(back.params["Radius"]), abs_tol=1e-3)


def seconds_in(text: str, name: str) -> float | None:
    """The figure of a `static constexpr float <name> = ...;` line: a number, a sum of numbers, or another figure's name."""
    found = re.search(rf"static\s+constexpr\s+float\s+{re.escape(name)}\s*=\s*([^;]+);", text)
    if found is None:
        return None
    figure = found.group(1).strip()
    if re.fullmatch(r"[A-Za-z]\w*", figure):
        return seconds_in(text, figure)
    arithmetic = re.sub(r"(?<=\d)f\b", "", figure)
    if not re.fullmatch(r"[\d.+*/() -]+", arithmetic):
        return None
    return float(eval(arithmetic, {"__builtins__": {}}))  # noqa: S307 - digits and operators only, checked above


def test_no_marked_attack_is_warned_of_for_less_time_than_its_animation_takes_to_the_blow():
    """The design's rule of 2026-12-21, "A wind-up is at least as long as the animation that shows it", for every creature
    whose header states both figures of one attack under one name: `<Attack>WindUpSeconds`, and `<Attack>ReleaseSeconds`
    or `<Attack>StrikeSeconds`. A quick cast draws no marker and is left out.

    WHAT IT CANNOT SEE is an attack whose figures have other names. `docs/DECISIONS.md` lists those known on 2026-12-21.
    """
    compared = {}
    for path in sorted(CHARACTER_DIR.glob("Cataclysm*Character.h")):
        text = source(path)
        for name, blow in re.findall(r"static\s+constexpr\s+float\s+(\w+?)(Release|Strike)Seconds\s*=", text):
            wind_up = seconds_in(text, f"{name}WindUpSeconds")
            quick_cast = re.search(
                rf"\b{name}WindUpSeconds\s*==\s*FCataclysmEnemyAbility::QuickCastSeconds", text)
            if wind_up is None or quick_cast:
                continue
            compared[f"{path.stem} {name}"] = (wind_up, seconds_in(text, f"{name}{blow}Seconds"))
    for expected in ("CataclysmGunnerCharacter TheEleven", "CataclysmCenturionCharacter Throw",
                     "CataclysmDiverCharacter Dive", "CataclysmLichCharacter GraveBurst"):
        assert expected in compared, f"the search no longer finds {expected}: it found {sorted(compared)}"
    too_short = {attack: figures for attack, figures in compared.items() if figures[0] < figures[1] - 1e-4}
    assert not too_short, (
        f"warned of for less time than the animation takes to the blow, so it is played faster than it was made: "
        f"{too_short}. Lengthen the wind-up, not the animation's speed: the Attack Telegraphs section of "
        f"docs/Cataclysm_GDD_v2.md.")


# ---------------------------------------------------------------------------
# The measured strikes (slice 1b's carry-over from 1a)
# ---------------------------------------------------------------------------

#: Each measured strike constant, the creature whose header holds it, and the clip it was measured on.
MEASURED_STRIKES = (
    ("Shieldbearer", "AxeSwingAStrikeSeconds", "Primary_Melee_A_slow"),
    ("Shieldbearer", "AxeSwingBStrikeSeconds", "Primary_Melee_B_slow"),
    ("Shieldbearer", "AxeSwingCStrikeSeconds", "Primary_Melee_C_slow"),
    ("Shieldbearer", "WideSwingReleaseSeconds", "Q_swing_B"),
    ("Legionary", "SwordCutAStrikeSeconds", "Melee_A_Fast"),
    ("Legionary", "SwordCutBStrikeSeconds", "Melee_B_Fast"),
    ("Legionary", "SwordCutCStrikeSeconds", "Melee_C_Fast"),
    ("Legionary", "LungeReleaseSeconds", "Dash_Attack"),
    ("Gunner", "TheElevenReleaseSeconds", "TheEleven"),
    ("Gunner", "SpreadShotReleaseSeconds", "SpreadShot"),
    ("Diver", "WingFlapReleaseSeconds", "E_Ability_Wing_Flap"),
    ("Centurion", "ThrowReleaseSeconds", "Ability_Q_Throw"),
    ("Centurion", "ReturnReleaseSeconds", "Ability_Q_Catch"),
    ("Diver", "BladeCutAStrikeSeconds", "Primary_Attack_A_Fast"),
    ("Diver", "BladeCutBStrikeSeconds", "Primary_Attack_B_Fast"),
    ("Centurion", "GreatswordAStrikeSeconds", "PrimaryAttack_A_Slow"),
    ("Centurion", "GreatswordBStrikeSeconds", "PrimaryAttack_B_Slow"),
    ("Centurion", "GreatswordCStrikeSeconds", "PrimaryAttack_C_Slow"),
    ("Centurion", "GreatswordDStrikeSeconds", "PrimaryAttack_D_Slow"),
)


def measured_strike_table() -> dict[str, float]:
    """The clip and seconds of each row of the record's War table."""
    text = source(ASSET_RECORD).replace("\r\n", "\n")
    start = text.find("### War's measured strikes")
    assert start != -1, "game/docs/enemy-source-assets.md has no '### War's measured strikes' table"
    end = text.find("\n#", start + 1)
    rows = re.findall(r"^\|[^|\n]*\|\s*`([^`]+)`[^|\n]*\|\s*(\d+\.\d+) s\s*\|", text[start:end if end != -1 else None],
                      flags=re.MULTILINE)
    return {clip: float(seconds) for clip, seconds in rows}


@pytest.mark.parametrize(("creature", "name", "clip"), MEASURED_STRIKES)
def test_a_measured_strike_is_the_records(creature, name, clip):
    table = measured_strike_table()
    assert clip in table, f"the War strike table records no row for `{clip}`"
    assert math.isclose(constant(name, header(creature)), table[clip], abs_tol=5e-4), (
        f"{header(creature).name} says {name} = {constant(name, header(creature))}; the record measured "
        f"{table[clip]} s for `{clip}`.")


@pytest.mark.parametrize("creature", WAR_CREATURES)
def test_every_swing_has_its_strike_or_none_is_stated(creature):
    """`SwingStrikeSeconds` is read by the swing's index, so a list of the wrong length times a swing by another clip's
    strike. One per swing clip, or none at all (NOT MEASURED, every blow at once)."""
    text = source(cpp(creature))
    swings = re.search(r"SwingClipNames\s*=\s*\{(.*?)\};", text, flags=re.DOTALL)
    strikes = re.search(r"SwingStrikeSeconds\s*=\s*\{(.*?)\};", text, flags=re.DOTALL)
    swing_count = len(re.findall(r'TEXT\("', swings.group(1))) if swings else 0
    strike_count = len([each for each in strikes.group(1).split(",") if each.strip()]) if strikes else 0
    assert strike_count in (0, swing_count), (creature, swing_count, strike_count)


def test_the_shieldbearer_plays_no_swing_whose_strike_could_not_be_measured():
    """`Primary_Melee_D_slow`'s three rules disagree by 0.178 s; dropped rather than judged by eye, 2026-12-10."""
    assert "Primary_Melee_D_slow" not in re.sub(r"//[^\n]*", "", source(cpp("Shieldbearer")))
