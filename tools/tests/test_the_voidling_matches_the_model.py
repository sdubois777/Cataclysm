"""The Voidling's C++ constants must agree with the simulation, and its one rule with the design document.

`game/Source/Cataclysm/Character/CataclysmVoidlingCharacter.h` hard-codes the numbers `ARCHETYPES["Voidling"]` in
`sim/cataclysm_sim/enemy_stats.py` and `ABILITIES["Voidling"]` and `ATTACK_REACH["Voidling"]` in
`sim/cataclysm_sim/enemy_abilities.py` design (the Void's second creature, step 5b of the Void plan the project owner
approved on 2026-12-21). The Python is authoritative: when this file fails, the usual fix is to change the C++.

WHAT THE MODEL DOES NOT HOLD is how a voidling clings and what takes it off. Those figures are the dungeon rule's
(`UCataclysmDungeonModifierEffects`), and are held here to the design document's own sentences.

WHY A SOURCE-TEXT TEST: continuous integration runs no automation test. This reads the source, which is present either way.
`tools/tests/test_the_rift_duelist_matches_the_model.py` is the same check for the Void's first creature.
"""
from __future__ import annotations

import dataclasses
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
    CM_PER_METRE, CPP as RIFT_DUELIST_CPP, DRESSED_HEADER, DUNGEON_GAME_MODE, FLOOR_POPULATION_H, GAME_MODE_HEADER, GDD,
    SOURCE, body_of, constant, source)

HEADER = SOURCE / "Character" / "CataclysmVoidlingCharacter.h"
CPP = SOURCE / "Character" / "CataclysmVoidlingCharacter.cpp"
IMP_CPP = SOURCE / "Character" / "CataclysmImpCharacter.cpp"
EFFECTS_H = SOURCE / "Dungeon" / "CataclysmDungeonModifierEffects.h"
HUD = SOURCE / "Interface" / "CataclysmHUD.cpp"
NAME = "Voidling"

#: THE RULES THAT PICK ONE OF THE FLOOR'S CREATURES FOR A PART, each of which must pass a voidling over: it leaves the floor
#: without dying when it clings, so a part that ends with its holder's death would not end. A rule added later that picks one
#: belongs here.
PICKS_A_CREATURE_FOR_A_PART = (
    "void ACataclysmDungeonGameMode::ChooseTheFloorsMedic",
    "void ACataclysmDungeonGameMode::ChooseTheFloorsCommander",
    "void ACataclysmDungeonGameMode::StepBloodBond",
    "void ACataclysmDungeonGameMode::ChooseThePlagueHarbingers",
    "void ACataclysmDungeonGameMode::ChooseThePlaguebearer",
    "void ACataclysmDungeonGameMode::ChooseTheMoraleLeaders",
    "void ACataclysmDungeonGameMode::ChooseTheSoulChainBearers",
    "void ACataclysmDungeonGameMode::ChooseTheSealBearers",
)


def archetype(name: str = NAME):
    from cataclysm_sim.enemy_stats import archetype as find

    return find(name)


def gnaw():
    from cataclysm_sim.enemy_abilities import abilities

    (only,) = abilities(NAME)
    return only


def section() -> str:
    """Its subsection of the design document, its lines joined."""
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
    stated, designed = constant(cpp_name, HEADER), getattr(archetype(), field)
    assert math.isclose(stated, designed), f"{HEADER.name} says {cpp_name} = {stated}; the model's {field} is {designed}."


def test_its_walk_and_its_body_are_the_models():
    assert math.isclose(constant("DesignedWalkSpeedCmPerSecond", HEADER), archetype().move_speed * CM_PER_METRE)
    assert math.isclose(constant("VoidlingCapsuleRadius", HEADER), archetype().body_radius * CM_PER_METRE)
    assert archetype().chase_speed == 0.0, "it has no faster gait for a chase, so the game sets none"


def test_it_is_the_voids_and_reads_its_own_row():
    """A ROW OF ITS OWN, or `FCataclysmSaveApply::ClassForArchetype` would bring a saved Imp back as a voidling."""
    assert archetype().cataclysm == "Void"
    assert 'ArchetypeRow = TEXT("Voidling");' in source(CPP)


def test_every_figure_is_the_imps():
    """The coordinating session's ruling of 2026-09-25 made a voidling as strong as an Imp, and it still is one's equal
    since it has a row of its own."""
    differ = {field.name for field in dataclasses.fields(archetype())
              if getattr(archetype(), field.name) != getattr(archetype("Imp"), field.name)}
    assert differ == {"name", "role", "cataclysm"}, f"the Voidling's row differs from the Imp's in {sorted(differ)}"


def test_its_fallback_figures_are_the_models_tier_one_figures():
    """`ACataclysmGameMode`'s, read when `DT_EnemyArchetypes` has no row, derived as the Rift Duelist's are. No armour."""
    from cataclysm_sim.enemy_stats import stats_on_floor

    stats = stats_on_floor("Common", 1, "Cataclysm", kind=NAME)
    assert constant("VoidlingHealth", GAME_MODE_HEADER) == round(stats.health)
    assert math.isclose(constant("VoidlingAttackDamage", GAME_MODE_HEADER), round(20.0 * archetype().damage_share))
    assert archetype().armor_share == 0.0, "it has armour now, so the dungeon must build it with a fallback for that"


# ---------------------------------------------------------------------------
# Gnaw, and the body it is swung with
# ---------------------------------------------------------------------------

def test_gnaw_is_the_models_unmarked_swing():
    from cataclysm_sim.enemy_abilities import ATTACK_REACH, is_telegraphed

    assert gnaw().slot == "Basic" and gnaw().params["MaxTargets"] == 1 and not is_telegraphed(gnaw(), NAME)
    assert math.isclose(constant("DesignedMeleeReachCm", HEADER), ATTACK_REACH[NAME] * CM_PER_METRE)
    assert math.isclose(ATTACK_REACH[NAME], gnaw().params["Radius"])
    assert "PlaySwingAt(" in body_of(CPP, "void ACataclysmVoidlingCharacter::AttackTarget")


def test_each_swipe_has_the_moment_the_imps_connects():
    """The five clips are those the Imp wore until 2026-12-23, and its swipes still land when they did."""
    text = body_of(CPP, "ACataclysmVoidlingCharacter::ACataclysmVoidlingCharacter()")
    clips = re.search(r"SwingClipNames\s*=\s*\{(.*?)\};", text, flags=re.DOTALL)
    strikes = re.search(r"SwingStrikeSeconds\s*=\s*\{(.*?)\};", text, flags=re.DOTALL)
    assert clips and strikes
    assert re.findall(r'TEXT\("Attack_(\w)_SetA"\)', clips.group(1)) == ["A", "B", "C", "D", "E"]
    assert re.findall(r"ACataclysmImpCharacter::Rend(\w+)StrikeSeconds", strikes.group(1)) == [
        "A", "Unmeasured", "Unmeasured", "D", "E"]


def test_it_plays_the_clips_made_for_its_skeleton():
    found = re.search(r'ACataclysmVoidlingCharacter::AnimationFolder\w*\s*=\s*TEXT\("([^"]*)"\)', source(CPP))
    assert found and found.group(1) == "/Game/ParagonMinions/Characters/Minions/Down_Minions/Animations/Melee"


def test_its_walk_needs_no_more_than_the_ceiling():
    """A smaller body takes a shorter stride. The header holds the same rule for the compiler."""
    stride = constant("VoidlingAuthoredJogSpeedCmPerSecond", HEADER) * constant("VoidlingMeshScale", HEADER)
    rate = constant("DesignedWalkSpeedCmPerSecond", HEADER) / stride
    assert 1.0 < rate <= constant("MaximumPlayRate", DRESSED_HEADER)
    assert 0.0 < constant("VoidlingMeshScale", HEADER) < 1.0, "it is no longer worn smaller than the Imp"


# ---------------------------------------------------------------------------
# Clinging: one rule, wherever it came from
# ---------------------------------------------------------------------------

def test_what_stops_it_clinging_is_asked():
    body = body_of(CPP, "bool ACataclysmVoidlingCharacter::MayClingTo")
    for question, why in (("IsHostileTo(", "a voidling that fights for the player would cling to them"),
                          ("!UCataclysmSkillEffects::CannotAct(this)", "a stunned one would cling"),
                          ("!UCataclysmFear::FleeSourceOf(", "one that flees in fear would cling"),
                          ("!HasPendingBasicAttack()", "one in the middle of its blow would cling"),
                          ("VoidParasiteAttachCm", "it would cling from any distance")):
        assert question in body, f"MayClingTo no longer asks {question}, so {why}"


def test_the_dungeon_asks_every_voidling_in_the_world_on_any_floor():
    step = body_of(DUNGEON_GAME_MODE, "void ACataclysmDungeonGameMode::StepVoidParasite")
    assert "TActorIterator<ACataclysmVoidlingCharacter>" in step and "MayClingTo(Player)" in step, (
        "only some voidlings cling, so which do depends on where one came from")
    assert "VoidParasiteKey" not in step, "voidlings cling only on a floor with Void Parasite"
    assert "StandsInALight(Player->GetActorLocation())" in step, "no light takes them off"


def test_only_as_many_spring_as_can_hold_on_and_the_nearest_first():
    """The project owner, 2026-12-25: "if you have 5 stacks they should stop jumping on you and just go to attacking"."""
    step = body_of(DUNGEON_GAME_MODE, "void ACataclysmDungeonGameMode::StepVoidParasite")
    steps = [step.index(part) for part in ("Ready.Reset();", "Ready.Sort(", "VoidParasiteStacks >= Effects::VoidParasiteMostStacks",
                                           "++VoidParasiteStacks;", "Voidling->Destroy()")]
    assert steps == sorted(steps), "a voidling leaves the floor though the player cannot carry it"
    text = " ".join(section().split())
    assert "while five do, every other voidling stays on the floor and attacks the player" in text
    assert "No voidling clings to a player who stands in one" in text


def test_every_light_does_both_jobs():
    lights = body_of(DUNGEON_GAME_MODE, "bool ACataclysmDungeonGameMode::StandsInALight")
    assert "VoidlingLightCells" in lights and "ShadowLightCells" in lights
    assert "StandsInALight(At)" in body_of(DUNGEON_GAME_MODE, "void ACataclysmDungeonGameMode::StepShadowyEnemies"), (
        "a voidling's light no longer takes a creature's shroud off")


@pytest.mark.parametrize("signature", PICKS_A_CREATURE_FOR_A_PART)
def test_no_floor_rule_gives_a_voidling_a_part(signature):
    assert "DungeonGameModeMayHoldAPart(Enemy" in body_of(DUNGEON_GAME_MODE, signature), (
        f"{signature} may pick a voidling, which leaves the floor without dying when it clings")


# ---------------------------------------------------------------------------
# The dungeon, and the documents
# ---------------------------------------------------------------------------

def test_the_dungeon_can_spawn_build_raise_and_restore_it():
    assert re.search(r"^\s*Voidling,", source(FLOOR_POPULATION_H), flags=re.MULTILINE)
    text = source(DUNGEON_GAME_MODE)
    assert "case ECataclysmDungeonCreature::Voidling:\n\t\treturn ACataclysmVoidlingCharacter::StaticClass();" in text
    assert "Build(VoidlingRarityStep, VoidlingHealth, VoidlingAttackDamage, nullptr);" in text
    raised = body_of(DUNGEON_GAME_MODE, "ACataclysmEnemyCharacter* ACataclysmDungeonGameMode::RaiseAVoidling")
    assert "ECataclysmDungeonCreature::Voidling" in raised and "bDiesUnpaid = true" in raised
    # A SAVE FROM BEFORE 2026-12-21 NAMES THE IMP'S ROW for one, and its tag is what says it is a voidling.
    restored = body_of(DUNGEON_GAME_MODE,
                       "TSubclassOf<ACataclysmEnemyCharacter> ACataclysmDungeonGameMode::ClassToRestore")
    assert re.search(r"FName\(RaisedVoidling\)\)\s*\{\s*return ACataclysmVoidlingCharacter::StaticClass\(\);", restored)


def test_the_design_documents_table_is_the_models():
    from test_enemy_abilities import assert_row_matches

    assert_row_matches(section(), gnaw(), NAME)


@pytest.mark.parametrize(("words", "name", "scale"), [
    (r"Within (\d+(?:\.\d+)?) metres of the player it leaves the floor and clings", "VoidParasiteAttachCm", CM_PER_METRE),
    (r"Each one that clings takes (\d+)% of the player's damage, resistances and movement speed",
     "VoidParasitePercentPerStack", 1.0),
    (r"each a circle (\d+) metres in radius", "VoidParasiteLightRadiusCm", CM_PER_METRE),
    (r"at least (\d+) metres from the entrance and from one another", "EternalChorusApartCm", CM_PER_METRE),
])
def test_a_figure_of_the_rule_is_what_the_document_says(words, name, scale):
    found = re.search(words, " ".join(section().split()))
    assert found, f"the subsection no longer says {words!r}"
    assert math.isclose(float(found.group(1)) * scale, constant(name, EFFECTS_H)), (found.group(0), name)


def test_the_counts_of_the_rule_are_what_the_document_says():
    """Five cling at most, a Void floor has three lights, and Void Parasite one. The counts are words in the document."""
    prose = " ".join(section().split())
    assert constant("VoidParasiteMostStacks", EFFECTS_H) == 5 and "Five at most cling: while five do" in prose
    assert "VoidFloorLightZonesPerFloor = ShadowyEnemiesLightZonesPerFloor;" in source(EFFECTS_H)
    assert constant("ShadowyEnemiesLightZonesPerFloor", EFFECTS_H) == 3 and "A Void dungeon's floor has three" in prose
    assert constant("VoidParasiteLightZonesPerFloor", EFFECTS_H) == 1
    assert "a floor with either has those instead: Void Parasite a single one" in prose


def test_the_arrow_is_drawn_outside_the_headstones_switch():
    """`DrawHUD` draws the boss fights' arrows only while their switch is on; the light's must not depend on it."""
    body = body_of(HUD, "void ACataclysmHUD::DrawHUD()")
    switched = re.search(r"if \(UCataclysmOffScreenArrow::Enabled\(\)\)\s*\{(.*?)\}", body, flags=re.DOTALL)
    assert switched and "DrawBossFightArrows();" in switched.group(1)
    assert "DrawLightArrow();" in body and "DrawLightArrow();" not in switched.group(1)


def test_the_two_void_creatures_name_different_rows():
    """The positive control for the row check above: the Rift Duelist's file names another."""
    assert 'ArchetypeRow = TEXT("Voidling");' not in source(RIFT_DUELIST_CPP)
