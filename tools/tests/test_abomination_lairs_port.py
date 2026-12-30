"""Death's Abomination lairs in the model and in the game: issue #51 slice B5, with the simulation slice A2.

THE RULES, the design's Dead Rising accepted by the owner on 2026-11-24 and L1 to L9 ruled by the coordinating session
on 2026-11-25:

1. A lair is a Quest dungeon Death sent (a Horde).
2. It counts the cities fallen when it appeared, the fall that made it included.
3. A fall while Death is active makes one, placed as a fall moves a Quest dungeon, after War's Siege and before the
   fall's surge, with no cap.
4. Its boss, the Cursed Abomination, is at the Boss rung, and its health, damage and gear are the step to the power of
   the count. The step is the model's `abomination_step`, sized by slice A2.
5. And each Abomination the player has killed in this run makes every later one stronger by a step of its own, on top (the
   owner, 2026-12-24). Killed are Death's cleared Quest dungeons, a count both halves keep already.

The model, `sim/cataclysm_sim/`, is the original; `sim/tests/test_an_abomination_lair.py` checks its behaviour and the
Unreal group `Cataclysm.AbominationLairs.` the game's. This file reads both sources and holds them to the same numbers
and shapes.
"""
from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source"
EMPIRE = SOURCE / "CataclysmEmpire" / "Empire"
GAME_MODE = SOURCE / "Cataclysm" / "Dungeon" / "CataclysmDungeonGameMode.cpp"
RECORDS_H = SOURCE / "Cataclysm" / "Save" / "CataclysmSaveRecords.h"
FIXTURES = REPO_ROOT / "game" / "Tests" / "SaveFixtures"
ENGINE = REPO_ROOT / "sim" / "cataclysm_sim" / "engine.py"


def read(path: pathlib.Path) -> str:
    return path.read_text(encoding="utf-8")


def body(source: str, signature: str) -> str:
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


def model():
    import sys
    sys.path.insert(0, str(REPO_ROOT / "sim"))
    from cataclysm_sim.config import TuningConfig
    return TuningConfig()


def test_the_step_is_the_model_s() -> None:
    step = re.search(r"static constexpr float AbominationStep = ([0-9.]+)f;", read(EMPIRE / "CataclysmSurge.h"))
    assert step, "AbominationStep is gone from CataclysmSurge.h"
    cfg = model()
    assert float(step.group(1)) == cfg.abomination_step
    assert cfg.death_lairs is True, "the model's lairs are switched off"
    a_kill = re.search(r"static constexpr float AbominationStepPerKill = ([0-9.]+)f;", read(EMPIRE / "CataclysmSurge.h"))
    assert a_kill, "AbominationStepPerKill is gone from CataclysmSurge.h"
    assert float(a_kill.group(1)) == cfg.abomination_step_per_kill > 1.0


def test_both_halves_count_the_same_kills() -> None:
    """Death's cleared Quest dungeons, read as the strength is asked for and not as the lair appears."""
    header = read(EMPIRE / "CataclysmEmpireRun.h")
    assert "AbominationsKilled() const { return QuestObjectivesFor(ECataclysmType::Death); }" in header
    asked = body(read(EMPIRE / "CataclysmEmpireRun.cpp"), "float UCataclysmEmpireRun::AbominationMultiplierFor(")
    assert "Dungeon->AbominationMultiplier(AbominationsKilled())" in asked
    strength = body(read(EMPIRE / "CataclysmSurge.cpp"), "float FCataclysmDungeon::AbominationMultiplier(")
    assert "AbominationStep, static_cast<float>(CitiesFallenBefore)" in strength and "AbominationStepPerKill" in strength
    engine = read(ENGINE)
    model_s = engine[engine.index("    def abomination_multiplier("):engine.index("    def is_rift(")]
    assert 'self.objectives_by_type.get("Death", 0)' in model_s and "abomination_step_per_kill" in model_s


def test_both_screens_say_the_strength_in_the_same_words() -> None:
    interface = SOURCE / "Cataclysm" / "Interface"
    for name in ("CataclysmEmpireMapLayout.cpp", "CataclysmCityScreenLayout.cpp"):
        assert "AbominationPartFor(Run, DungeonId)" in read(interface / name), name


def test_a_lair_is_death_s_quest_dungeon_in_both() -> None:
    lair = body(read(EMPIRE / "CataclysmSurge.cpp"), "bool FCataclysmDungeon::IsALair() const")
    assert "Type == ECataclysmDungeonType::Quest" in lair and "Cataclysm == ECataclysmType::Death" in lair
    engine = read(ENGINE)
    is_lair = engine[engine.index("    def is_lair("):engine.index("    def abomination_multiplier(")]
    assert "d.dtype is DungeonType.QUEST" in is_lair and 'd.source == "Death"' in is_lair


def test_the_count_is_taken_where_each_half_makes_a_lair() -> None:
    """The game counts in `RollWave` and in `MakeLairOnAFall`; the model in `_make_dungeon`, which both its paths
    reach. CONTROL: each half counts the map's fallen cities, not something else."""
    surge = read(EMPIRE / "CataclysmSurge.cpp")
    wave = body(surge, "TArray<FCataclysmDungeon> UCataclysmSurgeScheduler::RollWave(")
    assert "Dungeon.CitiesFallenBefore = Map.FallenCityCount();" in wave
    run = read(EMPIRE / "CataclysmEmpireRun.cpp")
    assert "Made.CitiesFallenBefore = Map->FallenCityCount();" in body(run, "void UCataclysmEmpireRun::MakeLairOnAFall(")
    engine = read(ENGINE)
    make = engine[engine.index("    def _make_dungeon("):engine.index("    def _carries_the_corrupted_stalker(")]
    assert "d.cities_fallen_before = len(self.empire.fallen_cities())" in make


def test_a_fall_makes_the_lair_in_the_same_place_in_both() -> None:
    fell = body(read(EMPIRE / "CataclysmEmpireRun.cpp"), "void UCataclysmEmpireRun::CityFell(")
    war = fell.index("MakeWarQuestSiegeOnAFall(CityId, OutReport);")
    lair = fell.index("MakeLairOnAFall(CityId, OutReport);")
    assert war < lair < fell.index("FireSurge(OutReport.Day, /* bFromCityFall */ true, OutReport);")
    # WHILE DEATH IS STILL ACTIVE: not once its boss has died, since 2026-12-09. The model's `active_types` holds the
    # Cataclysms still active (`_stop_cataclysm` takes a stopped one out) and the game's `LivingCataclysms()` the same.
    assert "if (LivingCataclysms().Contains(ECataclysmType::Death))" in fell[war:lair]
    maker = body(read(EMPIRE / "CataclysmEmpireRun.cpp"), "void UCataclysmEmpireRun::MakeLairOnAFall(")
    assert "UCataclysmSurgeScheduler::PickRefuge(" in maker and "LairSeedFor(" in maker
    assert "Stream" not in maker.replace("FRandomStream", ""), "the lair no longer draws from a stream of its own"

    engine = read(ENGINE)
    fall = engine[engine.index("    def _fall("):engine.index("    def _lair_on_a_fall(")]
    at = fall.index("self._lair_on_a_fall(city)")
    assert fall.index("self._war_siege_on_a_fall(city)") < at < fall.index("self.trigger_surge(from_city_fall=True)")
    assert 'cfg.death_lairs and "Death" in self.active_types' in fall[:at]
    assert "self._quest_refuge(_CARRIES_NO_SIEGE, fallen)" in engine


def test_the_boss_is_the_cursed_abomination_at_the_boss_rung() -> None:
    """The rung, the making on the last wave, the finding again on a load (not scaled twice), and the gear."""
    mode = read(GAME_MODE)
    rung = body(mode, "int32 ACataclysmDungeonGameMode::PopulationRungFor(")
    assert "IsALair() && IsOnTheLastFloor()" in rung and "ACataclysmEnemyCharacter::FirstBossRarityStep" in rung
    wave = body(mode, "int32 ACataclysmDungeonGameMode::ContinueTheWaveArriving(bool bReleaseEverything)")
    assert "MakeTheCursedAbomination(Enemy, /*bScale=*/true);" in wave
    assert mode.count("MakeTheCursedAbomination(&Creature, /*bScale=*/false);") == 1, "a load does not find it again"
    make = body(mode, "void ACataclysmDungeonGameMode::MakeTheCursedAbomination(")
    for mark in ("Boss->SetHealth(Boss->GetStartingMaxHealth() * Stronger);", "Boss->SetAbominationDamageMultiplier(Stronger);",
                 "Boss->AbominationGearMore = Stronger;", "EmpireRun()->AbominationMultiplierFor(EmpireDungeonId)"):
        assert mark in make, mark
    drops = read(SOURCE / "Cataclysm" / "Items" / "CataclysmDroppedItem.cpp")
    assert "ExpectedGearDrops(Drops, EnemyRarity, LootQuantity) * FMath::Max(0.0f, GearMore)" in drops
    enemy = read(SOURCE / "Cataclysm" / "Character" / "CataclysmEnemyCharacter.cpp")
    assert "/*GearMore=*/AbominationGearMore" in enemy


