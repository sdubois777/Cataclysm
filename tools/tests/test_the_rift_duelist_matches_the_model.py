"""The Rift Duelist's C++ constants must agree with the simulation, and its timings with each other.

`game/Source/Cataclysm/Character/CataclysmRiftDuelistCharacter.h` hard-codes the numbers `ARCHETYPES["Rift Duelist"]` in
`sim/cataclysm_sim/enemy_stats.py` and `ABILITIES["Rift Duelist"]` and `ATTACK_REACH["Rift Duelist"]` in
`sim/cataclysm_sim/enemy_abilities.py` design (the Void's first creature, step 5a of the Void plan the project owner
approved on 2026-12-21). The Python is authoritative: when this file fails, the usual fix is to change the C++.

THE NUMBERS THE MODEL DOES NOT STATE, the circling's and the timing inside the attack, are held to what must stay true
of them, to `game/docs/enemy-source-assets.md`, which records what was read from the clips, and to the design document's
own sentences about them.

WHY A SOURCE-TEXT TEST: continuous integration never builds the C++. This reads the source, which is present either way.
Metres in the model, centimetres in Unreal; the factor of 100 is stated at each conversion.
`tools/tests/test_war_creatures_match_the_model.py` is the same check for War's six.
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

SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
HEADER = SOURCE / "Character" / "CataclysmRiftDuelistCharacter.h"
CPP = SOURCE / "Character" / "CataclysmRiftDuelistCharacter.cpp"
DRESSED_HEADER = SOURCE / "Character" / "CataclysmDressedCreatureCharacter.h"
BRAIN_HEADER = SOURCE / "Character" / "CataclysmEnemyController.h"
BRAIN = SOURCE / "Character" / "CataclysmEnemyController.cpp"
ENEMY = SOURCE / "Character" / "CataclysmEnemyCharacter.cpp"
GAME_MODE_HEADER = SOURCE / "Player" / "CataclysmGameMode.h"
DUNGEON_GAME_MODE = SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp"
FLOOR_POPULATION_H = SOURCE / "Dungeon" / "CataclysmFloorPopulation.h"
ASSET_RECORD = REPO_ROOT / "game" / "docs" / "enemy-source-assets.md"
GDD = REPO_ROOT / "docs" / "Cataclysm_GDD_v2.md"
NAME = "Rift Duelist"
CM_PER_METRE = 100.0


def source(path: pathlib.Path) -> str:
    if not path.is_file():
        pytest.fail(f"{path.relative_to(REPO_ROOT)} does not exist")
    return path.read_text(encoding="utf-8", errors="replace").replace("\r\n", "\n")


def code(path: pathlib.Path) -> str:
    """A source file without its comments, which name the very calls these tests look for."""
    return re.sub(r"//[^\n]*", " ", re.sub(r"/\*.*?\*/", " ", source(path), flags=re.DOTALL))


def constant(name: str, path: pathlib.Path = HEADER) -> float:
    """The value of a `static constexpr float <name> = <number>f;` (or int32) line, or a `float <name> = <n>f;`."""
    match = re.search(
        rf"(?:static\s+constexpr\s+(?:float|int32)\s+|\bfloat\s+){re.escape(name)}\s*=\s*(-?\d+(?:\.\d+)?)f?\s*;",
        source(path))
    if match is None:
        pytest.fail(f"{path.name} has no '{name} = <number>;' line. If it was renamed, rename it here too.")
    return float(match.group(1))


def body_of(path: pathlib.Path, signature: str) -> str:
    text = code(path)
    start = text.find(signature)
    assert start != -1, f"{path.name} has no {signature!r}"
    return text[start:text.index("\n}", start)]


def archetype():
    from cataclysm_sim.enemy_stats import archetype as find

    return find(NAME)


def ability(name: str):
    from cataclysm_sim.enemy_abilities import abilities

    found = [each for each in abilities(NAME) if each.name == name]
    assert len(found) == 1, f"ABILITIES[{NAME!r}] holds {len(found)} abilities named {name!r}"
    return found[0]


def section() -> str:
    """Its subsection of the design document."""
    text = source(GDD)
    start = text.find(f"### **The {NAME}**")
    assert start != -1, f"docs/Cataclysm_GDD_v2.md has no ### **The {NAME}** subsection"
    return text[start:min(at for at in (text.find("\n### ", start + 1), text.find("\n# ", start + 1)) if at != -1)]


# ---------------------------------------------------------------------------
# The stat block
# ---------------------------------------------------------------------------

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
    stated, designed = constant(cpp_name), getattr(archetype(), field)
    assert math.isclose(stated, designed), f"{HEADER.name} says {cpp_name} = {stated}; the model's {field} is {designed}."


def test_its_walk_and_its_body_are_the_models():
    assert math.isclose(constant("DesignedWalkSpeedCmPerSecond"), archetype().move_speed * CM_PER_METRE)
    assert math.isclose(constant("RiftDuelistCapsuleRadius"), archetype().body_radius * CM_PER_METRE)
    assert archetype().chase_speed == 0.0, "it has no faster gait for a chase, so the game sets none"


def test_it_is_the_voids_and_reads_its_own_row():
    assert archetype().cataclysm == "Void"
    assert 'ArchetypeRow = TEXT("Rift_Duelist");' in source(CPP)


def test_its_fallback_figures_are_the_models_tier_one_figures():
    """`ACataclysmGameMode`'s, read when `DT_EnemyArchetypes` has no row: health and armour are
    `stats_on_floor("Common", 1, "Cataclysm", kind)` rounded, and the attack is the training dummy's 20 times the
    damage share, the Wraith's derivation."""
    from cataclysm_sim.enemy_stats import stats_on_floor

    stats = stats_on_floor("Common", 1, "Cataclysm", kind=NAME)
    assert constant("RiftDuelistHealth", GAME_MODE_HEADER) == round(stats.health)
    assert constant("RiftDuelistArmour", GAME_MODE_HEADER) == round(stats.armor)
    assert math.isclose(constant("RiftDuelistAttackDamage", GAME_MODE_HEADER), round(20.0 * archetype().damage_share))


# ---------------------------------------------------------------------------
# Quick Cut and Twin Cut
# ---------------------------------------------------------------------------

def test_quick_cut_is_the_models_unmarked_swing():
    from cataclysm_sim.enemy_abilities import ATTACK_REACH, is_telegraphed

    cut = ability("Quick Cut")
    assert cut.slot == "Basic" and cut.params["MaxTargets"] == 1 and not is_telegraphed(cut, NAME)
    assert math.isclose(constant("DesignedMeleeReachCm"), ATTACK_REACH[NAME] * CM_PER_METRE)
    assert math.isclose(ATTACK_REACH[NAME], cut.params["Radius"])
    assert "PlaySwingAt(" in body_of(CPP, "void ACataclysmRiftDuelistCharacter::AttackTarget")
    assert constant("LongestQuickCutSeconds") < constant("DesignedAttackIntervalSeconds"), (
        "a swing longer than the interval plays faster than it was read, so its strike is no longer where it was read")


def test_twin_cut_is_the_models_marked_circle_cut_twice():
    from cataclysm_sim.enemy_abilities import is_telegraphed, wind_up_seconds

    cut = ability("Twin Cut")
    assert cut.params["Mode"] == "Leap" and is_telegraphed(cut, NAME)
    assert math.isclose(constant("TwinCutRangeCm"), cut.params["Range"] * CM_PER_METRE)
    assert math.isclose(constant("TwinCutRadiusCm"), cut.params["Radius"] * CM_PER_METRE)
    assert math.isclose(constant("TwinCutCooldownSeconds"), cut.cooldown)
    assert math.isclose(constant("TwinCutWindUpSeconds"), wind_up_seconds(cut.params["Radius"]), abs_tol=1e-3)
    # TWO CUTS: a blow repeated over a duration lands 1 + Duration / Interval times (`tools/skill_costs.py`).
    assert 1 + math.floor(cut.params["Duration"] / cut.params["Interval"]) == 2
    assert math.isclose(constant("SecondsBetweenTheCuts"), cut.params["Interval"])


def test_it_marks_the_circle_it_cuts_itself():
    """Its brain would mark a charge's lane for a Movement ability, and the cuts are a circle."""
    assert "bDrawsNoMarker = true" in body_of(
        CPP, "TArray<FCataclysmEnemyAbility> ACataclysmRiftDuelistCharacter::EnemyAbilities")
    for marks in ("void ACataclysmRiftDuelistCharacter::BeginEnemyAbilityWindUp",
                  "void ACataclysmRiftDuelistCharacter::UseEnemyAbility"):
        body = body_of(CPP, marks)
        assert "MarkUntilTheStrike(" in body and "TwinCutCentre, TwinCutRadiusCm" in body, (
            f"{marks} does not draw the circle the cuts land in, so one of the two comes unannounced")


def test_the_ability_never_asks_its_brain_whether_it_is_ready():
    """`IsAbilityReady` asks `EnemyAbilities`, so asking it back from there never returns."""
    for signature in ("TArray<FCataclysmEnemyAbility> ACataclysmRiftDuelistCharacter::EnemyAbilities",
                      "bool ACataclysmRiftDuelistCharacter::HoldsTheTwinCutBack",
                      "bool ACataclysmRiftDuelistCharacter::FindsAPlaceRound"):
        assert "IsAbilityReady" not in body_of(CPP, signature), signature


def test_each_entry_has_its_clip_and_release():
    text = source(CPP)
    entries = len(re.findall(r"FCataclysmEnemyAbility\s+\w+\s*;", body_of(
        CPP, "TArray<FCataclysmEnemyAbility> ACataclysmRiftDuelistCharacter::EnemyAbilities")))
    clips = re.search(r"AbilityClipNames\s*=\s*\{(.*?)\};", text, flags=re.DOTALL)
    releases = re.search(r"AbilityReleaseSeconds\s*=\s*\{(.*?)\};", text, flags=re.DOTALL)
    swings = re.search(r"SwingClipNames\s*=\s*\{(.*?)\};", text, flags=re.DOTALL)
    strikes = re.search(r"SwingStrikeSeconds\s*=\s*\{(.*?)\};", text, flags=re.DOTALL)
    assert clips and releases and swings and strikes
    assert entries == len(re.findall(r'TEXT\("', clips.group(1))) == len(releases.group(1).split(",")) == 1
    assert len(re.findall(r'TEXT\("', swings.group(1))) == len(strikes.group(1).split(",")) == 2


# ---------------------------------------------------------------------------
# The timing inside the attack
# ---------------------------------------------------------------------------

def test_the_roll_the_two_cuts_and_their_clips_follow_one_another():
    """The roll ends before the first sword is raised, no clip plays faster than the ceiling, and it stops inside its
    own circle, beside its target rather than on it."""
    from cataclysm_sim.enemy_abilities import PLAYER_BODY_RADIUS

    wind_up, ceiling = constant("TwinCutWindUpSeconds"), constant("MaximumPlayRate", DRESSED_HEADER)
    assert constant("RollClipSeconds") / wind_up <= ceiling
    first_clip = wind_up - constant("FirstCutStrikeSeconds") / ceiling
    assert 0.0 < constant("RollLeavesAtSeconds") < constant("RollArrivesAtSeconds") < first_clip
    assert constant("SecondCutStrikeSeconds") < constant("SecondsBetweenTheCuts")
    touching = constant("RiftDuelistCapsuleRadius") + PLAYER_BODY_RADIUS * CM_PER_METRE
    assert touching <= constant("RollStopsShortCm") < constant("TwinCutRadiusCm")


def test_the_roll_harms_nobody():
    """It is a charge with no damage and no shove, and such a charge touches nobody: it would otherwise deal a hit of
    nought to whoever it passed, which thorns and every other answer to a hit still answers."""
    roll = re.search(r"BeginCharge\((.*?)\);", body_of(CPP, "void ACataclysmRiftDuelistCharacter::RollIn"), re.DOTALL)
    assert roll and re.search(r",\s*0\.0f\s*$", roll.group(1)) and roll.group(1).count(",") == 3, (
        "the roll must give BeginCharge a destination, a speed, a half width and no damage, and nothing after")
    step = body_of(ENEMY, "bool ACataclysmEnemyCharacter::StepCharge")
    assert re.search(r"bTouchesNobody\s*=\s*ChargeDamagePercent <= 0\.0f && ChargeKnockbackCm <= 0\.0f;", step)
    assert re.search(r"if \(bTouchesNobody \|\|", step), "StepCharge no longer passes over everybody for such a charge"


# ---------------------------------------------------------------------------
# Running round to its target's side
# ---------------------------------------------------------------------------

def test_it_can_reach_the_side_inside_its_time_limit():
    """From straight in front, a quarter of a circle at its speed takes less than the longest it circles; each pass
    sends it further round than it can run in one; and it circles inside its roll and outside every melee reach."""
    from cataclysm_sim.enemy_abilities import ATTACK_REACH

    radius, speed = constant("CircleRadiusCm"), constant("DesignedWalkSpeedCmPerSecond")
    assert math.radians(constant("CircleGoalDegrees")) * radius / speed < constant("LongestCircleSeconds")
    assert constant("AtTheSideDegrees") < constant("CircleGoalDegrees") <= 90.0
    a_pass = constant("ThinkIntervalSeconds", BRAIN_HEADER) * speed
    assert math.radians(constant("CircleStepDegrees")) * radius > a_pass
    assert ATTACK_REACH[NAME] * CM_PER_METRE < radius < constant("TwinCutRangeCm")


def test_the_brain_asks_for_its_place_after_its_abilities_and_before_a_swing_or_a_chase():
    think = body_of(BRAIN, "ECataclysmBrainAction ACataclysmEnemyController::Think()")
    order = [think.find(call) for call in ("UseAbilitiesOn(Driven, Target, Distance)", "CircleRoundTo(Driven, Target)",
                                           "SwingAtWhatIsInReach(Driven, Target)")]
    assert -1 not in order and order == sorted(order), order
    assert order[-1] < think.rfind("ECataclysmBrainAction::Chasing"), "it would chase before it circled"


# ---------------------------------------------------------------------------
# The documents, and the dungeon
# ---------------------------------------------------------------------------

@pytest.mark.parametrize(("name", "clip"), [
    ("FirstCutStrikeSeconds", "Anim_Attack1_Alien5Remake"),
    ("SecondCutStrikeSeconds", "Anim_Attack2_Alien5Remake"),
    ("QuickCutStrikeSeconds", "Anim_Attack3_Alien5Remake"),
    ("KickStrikeSeconds", "Anim_Kick_Alien5Remake"),
])
def test_a_strike_is_the_records(name, clip):
    text = source(ASSET_RECORD)
    start = text.find("### The Rift Duelist's measured strikes")
    assert start != -1, "game/docs/enemy-source-assets.md has no table of the Rift Duelist's strikes"
    row = re.search(rf"^\| {NAME} \| `{clip}` \| ([\d.]+) s \|", text[start:text.find("\n#", start + 1)], re.MULTILINE)
    assert row, f"the table records no strike for `{clip}`"
    assert math.isclose(constant(name), float(row.group(1))), f"{name} is {constant(name)}; the record has {row.group(1)}"


def test_the_dungeon_can_spawn_and_build_it():
    assert re.search(r"^\s*RiftDuelist,", source(FLOOR_POPULATION_H), flags=re.MULTILINE)
    text = source(DUNGEON_GAME_MODE)
    assert ("case ECataclysmDungeonCreature::RiftDuelist:\n\t\treturn ACataclysmRiftDuelistCharacter::StaticClass();"
            in text)
    assert "Build(RiftDuelistRarityStep, RiftDuelistHealth, RiftDuelistAttackDamage, &RiftDuelistArmour);" in text


def test_the_design_documents_table_is_the_models():
    tests_dir = str(pathlib.Path(__file__).resolve().parent)
    if tests_dir not in sys.path:
        sys.path.insert(0, tests_dir)
    from cataclysm_sim.enemy_abilities import abilities
    from test_enemy_abilities import assert_row_matches

    for each in abilities(NAME):
        assert_row_matches(section(), each, NAME)


@pytest.mark.parametrize(("words", "name", "scale"), [
    (r"It runs round the player, (\d+) metres out", "CircleRadiusCm", CM_PER_METRE),
    (r"attacks once it is (\d+) degrees or more from the way they face", "AtTheSideDegrees", 1.0),
    (r"It circles for at most (\d+) seconds", "LongestCircleSeconds", 1.0),
    (r"Each cut deals (\d+)% of its attack", "TwinCutDamagePercent", 1.0),
])
def test_what_only_the_game_states_is_what_the_document_says(words, name, scale):
    """The figures the model does not hold, each in the document's own sentence and the class's constant."""
    found = re.search(words, " ".join(section().split()))
    assert found, f"the subsection no longer says {words!r}"
    assert math.isclose(float(found.group(1)) * scale, constant(name)), (found.group(0), constant(name))
