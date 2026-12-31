"""A War floor's boss is the Champion, a Centurion at the Boss rung, and a squad guards it in its room.

War creature squads slice S2, 2026-12-12. `docs/Proposal_War_Creatures.md`: "The boss floor's guard is a squad whose
leader is a Champion at the Boss rung". The coordinating session's rulings Q1 to Q10 of 2026-12-12 settled what the
proposal left open (`docs/DECISIONS.md`): the guard stands in the boss room on its free cells nearest the boss; it counts
toward the floor's creatures; its rung is drawn as any squad's; it is the full S1 squad, its own Centurion included,
trimmed only where the room has too few cells; a Horde's last wave halves it as S1 halves a squad; the boss bar says
"Champion"; the population flags the floor's boss, and a load or Nothing Is Forgotten, which have no placement to ask,
take "a Gatekeeper, or a War creature at the Boss rung".

WHY IT IS A PYTHON TEST. Continuous integration does not build the C++. The automation tests
`Cataclysm.WarSquad.AWarBossFloorsBossIsTheChampionWithAWholeSquadGuardingItInItsRoom`,
`Cataclysm.WarSquad.AWarHordesLastWaveBringsTheChampionAndHalfItsGuardRoundedUp`,
`Cataclysm.PlacedBoss.AWarFloorsBossIsTheChampionWithItsGuardAndItsDeathDropsAndOpensTheStairs` and
`Cataclysm.PlacedBoss.ALoadFindsAWarFloorsChampionAgainAndNotAHeraldCenturion` check it when the game is built; this
reads the source on every pull request.

WHAT IT CANNOT CHECK. Anything about a built game. It reads code with its comments removed, so a sentence in a comment
cannot satisfy it.
"""

from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
POPULATION = SOURCE / "Dungeon" / "CataclysmFloorPopulation.cpp"
POPULATION_HEADER = SOURCE / "Dungeon" / "CataclysmFloorPopulation.h"
GAME_MODE = SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp"
EFFECTS_HEADER = SOURCE / "Dungeon" / "CataclysmDungeonModifierEffects.h"
ENEMY_HEADER = SOURCE / "Character" / "CataclysmEnemyCharacter.h"
CENTURION_HEADER = SOURCE / "Character" / "CataclysmCenturionCharacter.h"
CENTURION = SOURCE / "Character" / "CataclysmCenturionCharacter.cpp"
PROPOSAL = REPO_ROOT / "docs" / "Proposal_War_Creatures.md"


def code(path: pathlib.Path) -> str:
    """The file with its comments removed, so only code is read."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", "", text)


def squeezed(text: str) -> str:
    return re.sub(r"\s+", "", text)


def body(path: pathlib.Path, signature: str) -> str:
    """A function's body, comments removed: from its signature to the first closing brace at its margin."""
    text = code(path)
    start = text.find(signature)
    if start < 0:
        pytest.fail(f"{signature!r} is not in {path.name}")
    line_start = text.rfind("\n", 0, start) + 1
    end = text.find("\n" + text[line_start:start] + "}", start)
    return text[start:end]


def constant(path: pathlib.Path, name: str) -> int:
    found = re.search(rf"\b{name}\s*=\s*(\d+)\s*;", code(path))
    if not found:
        pytest.fail(f"{name} is not set to a number in {path.name}")
    return int(found.group(1))


def populate() -> str:
    return squeezed(body(POPULATION, "FCataclysmFloorPopulation FCataclysmFloorPopulator::Populate("))


def test_only_a_war_floor_with_a_boss_that_is_not_an_arena_gets_the_champion():
    """Q1 and the proposal: War's boss floors, and not War's Cataclysm boss arena, which is the Warlord's."""
    place = populate()
    assert ("constboolbWarFloorBoss=Brief.bBossAtTheExit&&!Brief.bArena&&Brief.Cataclysm==ECataclysmType::War;"
            in place)
    assert ("Boss.bFloorBoss=true;if(bWarFloorBoss){Boss.Creature=ECataclysmDungeonCreature::Centurion;"
            "Boss.Rung=ACataclysmEnemyCharacter::FirstBossRarityStep;WarBossAt=Out.Enemies.Num();}") in place, (
        "every floor's boss is flagged, and on War it is a Centurion at the Boss rung")
    assert "Boss.Creature=ECataclysmDungeonCreature::Gatekeeper;" in place, "every other Cataclysm keeps the Gatekeeper"


def test_the_guard_stands_in_the_room_after_it_is_held_and_before_the_barred_cells_are():
    """Q1. Placed once the room is held, so it frees the room's own cells for itself, and before `NoCreatureOn` is
    folded in, which it reads itself. Never in the doorway: only `IsInBossRoom`, not `IsInBossRoomOrItsWall`."""
    place = populate()
    held = place.index("if(Plan.IsInBossRoomOrItsWall(Plan.CellAt(Index))){Occupied.Add(Index);}")
    # THE FLOOR'S SHARE OF COMMONS RAISED GOES WITH IT SINCE 2026-12-30 (Hunting Grounds), as with every squad's rung.
    guard = place.index("constint32GuardRung=DrawWarSquadRung(Plan.Seed,Out.PackCount,Brief.CommonEnemiesRaised);")
    barred = place.index("for(constFIntPoint&Barred:NoCreatureOn){constint32BarredIndex=Plan.IndexOf(Barred);"
                         "if(BarredIndex!=INDEX_NONE){Occupied.Add(BarredIndex);}}if(Out.Wanted<=0)")
    assert held < guard < barred
    assert "if(!Plan.HasBossRoom()||Plan.IsInBossRoom(Plan.CellAt(Cell.Value))){GuardCells.Add(Cell);}" in place


def test_the_guard_is_a_whole_squad_trimmed_only_by_the_cells_and_halved_in_a_wave():
    """Q3, Q4 and Q5: drawn as any squad is, the full S1 squad, halved as S1 halves one in a wave."""
    place = populate()
    assert "constTArray<ECataclysmDungeonCreature>Guard=WarSquadMembers(GuardRung);" in place
    assert "constint32GuardHere=FMath::Min(Guard.Num(),GuardCells.Num());" in place
    assert "constint32GuardStanding=Brief.bWaveWalksIn?WarSquadInAWave(GuardHere):GuardHere;" in place
    assert "Placement.Rung=Member==0?WarSquadLeaderRung(GuardRung):GuardRung;" in place
    assert "Out.Enemies[WarBossAt].Pack=GuardPack;" in place, "the Champion joins its guard's pack"


def test_the_guard_counts_toward_the_floors_creatures():
    """Q2: the floor's other squads are fewer by it."""
    place = populate()
    assert "GuardBudget=GuardHere;" in place
    assert "int32Placed=GuardPlaced;int32Budget=GuardBudget;" in place


def test_a_war_squad_creature_never_stands_at_the_boss_rung():
    """Q8's premise: a load and Nothing Is Forgotten take a War creature at the Boss rung for the floor's boss, which
    is right only while nothing else of War's reaches that rung. A squad is held below it, and so are the two rules
    that raise a placed creature's rung, Volatile Evolution and Those in the Dark."""
    first_boss = constant(ENEMY_HEADER, "FirstBossRarityStep")
    highest = squeezed(body(POPULATION, "int32 FCataclysmFloorPopulator::HighestWarSquadRung("))
    assert "returnACataclysmEnemyCharacter::FirstBossRarityStep-1;" in highest
    leader = squeezed(body(POPULATION, "int32 FCataclysmFloorPopulator::WarSquadLeaderRung("))
    assert "returnFMath::Min(SquadRung+1,HighestWarSquadRung());" in leader
    assert constant(EFFECTS_HEADER, "VolatileEvolutionHighestRung") < first_boss
    assert "ThoseInTheDarkHeraldRung = VolatileEvolutionHighestRung;" in code(EFFECTS_HEADER)


def test_the_game_mode_names_the_floors_boss_by_the_flag_and_finds_it_again_by_kind_and_rung():
    """Q8. Where a placement is at hand, its flag; on a load and for Nothing Is Forgotten, `CouldBeTheFloorsBoss`."""
    mode = squeezed(code(GAME_MODE))
    assert "Placement.Creature==ECataclysmDungeonCreature::Gatekeeper&&Placement.Pack==INDEX_NONE" not in mode
    assert ("returnCreature.IsA<ACataclysmGatekeeperCharacter>()||(Creature.IsBoss()"
            "&&(Creature.IsA<ACataclysmWarCreatureCharacter>()||Creature.IsA<ACataclysmAbyssalWardenCharacter>()));") in squeezed(body(GAME_MODE, "bool ACataclysmDungeonGameMode::CouldBeTheFloorsBoss("))
    assert "if(IsValid(Enemy)&&CouldBeTheFloorsBoss(*Enemy)&&(!Boss||FVector::DistSquared2D(" in mode, (
        "Nothing Is Forgotten feeds the floor's boss, which on War is the Champion")


def test_the_champion_is_named_on_its_bar_at_the_boss_rung_only():
    """Q7. A guard's own Centurion stands beside it, and keeps its row's name."""
    header = squeezed(code(CENTURION_HEADER))
    assert ("virtualFStringNameInsteadOfItsRow()constoverride{returnIsBoss()?FString(ChampionName):FString();}"
            in header)
    assert 'constTCHAR*ACataclysmCenturionCharacter::ChampionName=TEXT("Champion");' in squeezed(code(CENTURION))
    assert "a Champion at the Boss rung" in PROPOSAL.read_text(encoding="utf-8")


def test_the_placement_carries_the_flag():
    assert "boolbFloorBoss=false;" in squeezed(code(POPULATION_HEADER))
