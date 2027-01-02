"""The Death Cataclysm's arena is the walled graveyard, at its stated sizes. `docs/Proposal_Death_Cataclysm_Boss.md`.

WHY THIS EXISTS. The owner, 2026-12-09: "the death room to be a graveyard or something like that". The first build
slice of the Death Cataclysm's boss fight gives Death's arena a room of its own:
- the rule that picks a floor's layout is told the ARENA'S Cataclysm (`FCataclysmDungeonIdentity::ArenaCataclysm`),
  which the game mode fills from `CataclysmTheBossBelongsTo`;
- `LayoutFor` gives Death's arena `ECataclysmFloorLayout::CataclysmGraveyard`, and every arena whose Cataclysm has no
  room of its own the round room;
- the yard is 40 m along X and 30 m along Y inside the wall, its walkable cells 9 by 7, and the mausoleum 8 m wide
  stands 2 m into it. The floor, walls and mausoleum are built as cubes scaled to their exact sizes (a judgement the
  coordinating session accepted on 2026-12-10).

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests named at the end never
run on a pull request. Reading the source as text does.

WHAT IS NOT: whether the yard is built and collides as stated in a world. The automation tests named at the end check
that.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
DUNGEON = SOURCE / "Dungeon"
TESTS = SOURCE / "Tests"
BRIEF_H = DUNGEON / "CataclysmFloorBrief.h"
BRIEF_CPP = DUNGEON / "CataclysmFloorBrief.cpp"
PLAN_H = DUNGEON / "CataclysmFloorPlan.h"
GENERATOR_H = DUNGEON / "CataclysmFloorGenerator.h"
GENERATOR_CPP = DUNGEON / "CataclysmFloorGenerator.cpp"
FLOOR_H = DUNGEON / "CataclysmDungeonFloor.h"
FLOOR_CPP = DUNGEON / "CataclysmDungeonFloor.cpp"
GAME_MODE = DUNGEON / "CataclysmDungeonGameMode.cpp"


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def body(text: str, signature: str) -> str:
    """The braces-matched body of the function or struct whose definition opens with `signature`."""
    start = text.find(signature)
    assert start != -1, f"no longer defines {signature!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[opening:index + 1]
    raise AssertionError(f"{signature!r} is not closed")


def constant(path: pathlib.Path, kind: str, name: str) -> float:
    match = re.search(rf"static constexpr {kind} {name} = ([0-9.]+)f?;", code(path))
    assert match, f"{path.name} no longer states {kind} {name}"
    return float(match.group(1))


def test_the_identity_and_the_brief_carry_the_arenas_cataclysm() -> None:
    brief = code(BRIEF_H)
    for struct in ("struct CATACLYSM_API FCataclysmDungeonIdentity", "struct CATACLYSM_API FCataclysmFloorBrief"):
        assert re.search(r"ECataclysmType ArenaCataclysm = ECataclysmType::None;", body(brief, struct)), (
            f"{struct} does not carry `ECataclysmType ArenaCataclysm = ECataclysmType::None`")


def test_the_game_mode_fills_it_from_the_arenas_own_cataclysm_and_not_the_sender() -> None:
    identity = body(code(GAME_MODE), "FCataclysmDungeonIdentity ACataclysmDungeonGameMode::DungeonIdentity(")
    assert re.search(r"Dungeon\.ArenaCataclysm\s*=\s*Dungeon\.bCataclysmArenas\s*\?\s*CataclysmTheBossBelongsTo\(\)\s*"
                     r":\s*ECataclysmType::None;", identity), (
        "DungeonIdentity does not set ArenaCataclysm from CataclysmTheBossBelongsTo() on an arena")


def test_deaths_arena_is_the_graveyard_and_every_other_the_round_room() -> None:
    """Death's arena is the graveyard. Since War's Cataclysm arena (`docs/Proposal_War_Cataclysm_Boss.md`) War's is
    the colosseum, which `test_the_war_arena_is_an_oval.py` checks, and since 2026-12-21 the Void's is the Void Nexus's
    round black room, which `test_the_void_nexus_and_its_room.py` checks; every other arena is still the round room."""
    layout = body(code(BRIEF_CPP), "ECataclysmFloorLayout FCataclysmDungeonFloorRules::LayoutFor(")
    assert re.search(r"if\s*\(\s*Dungeon\.bCataclysmArenas\s*\)\s*\{\s*if\s*\(\s*Dungeon\.ArenaCataclysm\s*==\s*"
                     r"ECataclysmType::Death\s*\)\s*\{\s*return\s+ECataclysmFloorLayout::CataclysmGraveyard;\s*\}"
                     r"\s*if\s*\(\s*Dungeon\.ArenaCataclysm\s*==\s*ECataclysmType::War\s*\)\s*\{\s*return\s+"
                     r"ECataclysmFloorLayout::CataclysmColosseum;\s*\}\s*if\s*\(\s*Dungeon\.ArenaCataclysm\s*==\s*"
                     r"ECataclysmType::Void\s*\)\s*\{\s*return\s+ECataclysmFloorLayout::CataclysmNexusRoom;\s*\}"
                     r"\s*return\s+ECataclysmFloorLayout::CataclysmBossRoom;",
                     layout), (
        "LayoutFor no longer gives Death's arena the graveyard, War's the colosseum, the Void's the Nexus's room and "
        "every other the round room")
    assert "CataclysmGraveyard UMETA" in code(PLAN_H), "ECataclysmFloorLayout has no CataclysmGraveyard"


def test_the_yards_sizes_are_the_proposals() -> None:
    assert constant(FLOOR_H, "float", "GraveyardInnerHalfLengthCm") == 2000.0
    assert constant(FLOOR_H, "float", "GraveyardInnerHalfWidthCm") == 1500.0
    assert constant(FLOOR_H, "float", "GraveyardMausoleumDepthCm") == 200.0
    assert constant(FLOOR_H, "float", "GraveyardMausoleumHalfWidthCm") == 400.0
    assert constant(FLOOR_H, "int32", "GraveyardWallBlocks") == 5
    assert constant(GENERATOR_H, "int32", "CataclysmGraveyardReachCellsX") == 4
    assert constant(GENERATOR_H, "int32", "CataclysmGraveyardReachCellsY") == 3


def test_the_walkable_cells_are_every_cell_centre_at_least_2_metres_inside_the_wall() -> None:
    """The round room's rule, on each axis: the last cell whose centre is 2 m or more inside the wall."""
    cell = constant(GENERATOR_H, "float", "CellSizeCm")
    for reach, inner in (("CataclysmGraveyardReachCellsX", "GraveyardInnerHalfLengthCm"),
                         ("CataclysmGraveyardReachCellsY", "GraveyardInnerHalfWidthCm")):
        cells = constant(GENERATOR_H, "int32", reach)
        half = constant(FLOOR_H, "float", inner)
        assert cells * cell + 200.0 <= half < (cells + 1) * cell + 200.0, (reach, cells, half)
    assert (2 * 4 + 1) * (2 * 3 + 1) == 63


def test_the_generator_and_the_floor_build_the_graveyard_on_their_own_paths() -> None:
    generate = body(code(GENERATOR_CPP), "FCataclysmFloorPlan FCataclysmFloorGenerator::Generate(")
    assert re.search(r"if\s*\(\s*Request\.Layout\s*==\s*ECataclysmFloorLayout::CataclysmGraveyard\s*\)\s*\{\s*"
                     r"return\s+CataclysmGraveyardPlan\(Seed\);", generate), (
        "Generate does not return the graveyard's own plan for its layout")
    build = body(code(FLOOR_CPP), "bool ACataclysmDungeonFloor::Build(")
    assert "if (IsGraveyard())" in build, "ACataclysmDungeonFloor::Build has no graveyard branch"


def test_the_sweeps_leave_out_the_cataclysm_rooms_and_the_tests_are_registered() -> None:
    """The sweeps leave out the four rooms of the Cataclysm's arenas: the round room, the graveyard, the colosseum and,
    since 2026-12-21, the Void Nexus's room. The test that says so no longer has their number in its name. Since 2026-12-31
    they leave out a fifth layout, Death's village, whose floors are baked files and are not carved; the test names it."""
    generator_tests = (TESTS / "CataclysmFloorGeneratorTests.cpp").read_text(encoding="utf-8")
    assert '"Cataclysm.Dungeon.TheSweepsLeaveOutOnlyTheCataclysmRooms"' in generator_tests
    assert "static_cast<int32>(ECataclysmFloorLayout::Count) - 5" in generator_tests
    assert "Swept.Contains(ECataclysmFloorLayout::DeathVillage)" in generator_tests
    for path, name in (
            ("CataclysmFloorGeneratorTests.cpp",
             "Cataclysm.Dungeon.TheDeathGraveyardIsNineCellsBySevenWithTheBierInTheMiddleAndTheGate16MetresSouth"),
            ("CataclysmDungeonFloorTests.cpp",
             "Cataclysm.DungeonFloor.TheGraveyardIsOneGroundBlockFourWallsAndAMausoleumAtTheirExactSizes"),
            ("CataclysmDungeonFloorTests.cpp",
             "Cataclysm.DungeonFloor.TheGraveyardsWallsAndMausoleumStopAShotAndAWalkerAtTheirFaces"),
            ("CataclysmFloorBriefTests.cpp",
             "Cataclysm.FloorBrief.EachArenaIsItsOwnCataclysmsRoomOrTheRoundRoomWhereItHasNone"),
            ("CataclysmBossFloorTests.cpp",
             "Cataclysm.BossFloor.EveryArenaHoldsItsCataclysmsBossAtItsRungAndSealsItsStairs")):
        tests = (TESTS / path).read_text(encoding="utf-8")
        assert re.search(r'IMPLEMENT_SIMPLE_AUTOMATION_TEST\(\w+,\s*"' + re.escape(name) + '"', tests), (
            f"{name} is not registered in {path}")


# ---------------------------------------------------------------------------------------------------------------------
# Part B: the arena's always-on Necrotic Ground, without the boss's regeneration. The owner, 2026-12-09: "just make it
# so it always has necrotic ground then" and, asked which parts, "All but boss regen". The coordinating session,
# 2026-12-10: the room's row is not an active modifier for the empire tree.
# ---------------------------------------------------------------------------------------------------------------------

def test_deaths_arena_carries_necrotic_ground_at_no_score() -> None:
    brief = code(BRIEF_CPP)
    room = body(brief, "FName FCataclysmDungeonFloorRules::RoomModifierOf(")
    assert re.search(r"ArenaCataclysm\s*==\s*ECataclysmType::Death\s*\?\s*"
                     r"FName\(UCataclysmDungeonModifierEffects::NecroticGroundKey\)\s*:\s*FName\(NAME_None\)", room), (
        "RoomModifierOf no longer gives Death's arena Necrotic Ground and every other arena nothing")
    rule = body(brief, "void FCataclysmDungeonFloorRules::ModifiersFor(")
    arena = body(rule, "if (Dungeon.bCataclysmArenas)")
    assert re.search(r"OutModifiers\.Reset\(\);\s*OutScore\s*=\s*0\.0f;\s*const FName Room = "
                     r"RoomModifierOf\(Dungeon\.ArenaCataclysm\);", arena), (
        "an arena no longer starts from no modifier at a score of 0 before adding its room's row")
    assert "OutScore" not in arena[arena.index("RoomModifierOf"):], "the room's row moves the arena's score"


def test_the_empire_tree_is_handed_the_list_the_run_rolled() -> None:
    mode = code(GAME_MODE)
    calls = [" ".join(call.split())
             for call in re.findall(r"UCataclysmEmpireTree::DungeonStateFor\(([^;]*)\);", mode)]
    # `FloorsDown`: two waves of a Horde are one floor, since 2027-01-01.
    assert calls == ["*Run, *Dungeon, FloorBrief.ModifiersTheRunRolled(), FloorsDown(FloorNumber)"], (
        "the game mode should ask DungeonStateFor once, in EmpireTreeDungeonStateHere, with the rolled list: "
        f"{calls}")
    assert mode.count("EmpireTreeDungeonStateHere()") >= 3, "a reader of the tree's state does not go through it"
    rolled = body(code(BRIEF_CPP), "TArray<FName> FCataclysmFloorBrief::ModifiersTheRunRolled() const")
    assert re.search(r"if\s*\(\s*bArena\s*\)", rolled) and "Out.Remove(Room);" in rolled, (
        "ModifiersTheRunRolled no longer takes an arena's room row out")


def test_the_arenas_boss_does_not_regenerate_and_the_panel_says_so() -> None:
    step = body(code(GAME_MODE), "void ACataclysmDungeonGameMode::StepNecroticGround(")
    assert re.search(r"const bool bRoomsOwnRow = FloorBrief\.bArena\s*&&\s*FCataclysmDungeonFloorRules::"
                     r"RoomModifierOf\(FloorBrief\.ArenaCataclysm\)\s*==\s*FName\(Effects::NecroticGroundKey\);", step)
    assert "const ACataclysmEnemyCharacter* ArenaBoss = bRoomsOwnRow ? CataclysmBossNow() : nullptr;" in step
    assert "|| (ArenaBoss && Creature == ArenaBoss))" in step, "the walk no longer passes over the arena's boss"
    assert "BeatSeconds, Creature->IsBoss())" in step, "every other boss lost its own 0.5% share"


def test_the_arenas_fog_does_not_burn_the_player_and_every_other_floors_does() -> None:
    """The Death arena's fog keeps its healing cut and burns nothing. The owner, 2026-12-12, of the Death boss fight:
    "Maybe we need to remove the health drain part of the necrotic fog for that fight, it's pretty agressive especially
    with the heal cut". An ordinary floor that rolled the row still burns: the flag is the arena's, from bRoomsOwnRow.
    The Unreal test `DeathsArenaFogDoesNotBurnThePlayerAndAnOrdinaryFloorsFogStillBurnsOnePercentASecond` acts on it.
    """
    step = body(code(GAME_MODE), "void ACataclysmDungeonGameMode::StepNecroticGround(")
    assert "const bool bBurnsThePlayer = !bRoomsOwnRow;" in step, (
        "StepNecroticGround no longer burns everywhere but the arena whose room carries the row")
    assert "if (bBurnsThePlayer && NecroticGroundSecondsToNextBurn <= KINDA_SMALL_NUMBER)" in step, (
        "the fog's burn is no longer gated on bBurnsThePlayer")
    # THE CUT IS NOT GATED: it is written on every floor carrying the row, the arena's included.
    cut = step[step.index("if (!FMath::IsNearlyEqual(Effects::NecroticGroundHealingLessPercent"):step.index("if (bBurnsThePlayer &&")]
    assert "bBurnsThePlayer" not in cut and "bRoomsOwnRow" not in cut, "the healing cut is gated by the arena now"
    name = "Cataclysm.BossFloor.DeathsArenaFogDoesNotBurnThePlayerAndAnOrdinaryFloorsFogStillBurnsOnePercentASecond"
    tests = (TESTS / "CataclysmBossFloorTests.cpp").read_text(encoding="utf-8")
    assert re.search(r'IMPLEMENT_SIMPLE_AUTOMATION_TEST\(\w+,\s*"' + re.escape(name) + '"', tests), (
        f"{name} is not registered in CataclysmBossFloorTests.cpp")


def test_part_bs_tests_are_registered() -> None:
    for path, name in (
            ("CataclysmFloorBriefTests.cpp",
             "Cataclysm.FloorBrief.DeathsArenaCarriesNecroticGroundAloneAtNoScoreAndEveryOtherArenaNothing"),
            ("CataclysmBossFloorTests.cpp",
             "Cataclysm.BossFloor.DeathsArenaHasNecroticGroundButItsBossDoesNotRegenerateAndItIsNoActiveModifier")):
        tests = (TESTS / path).read_text(encoding="utf-8")
        assert re.search(r'IMPLEMENT_SIMPLE_AUTOMATION_TEST\(\w+,\s*"' + re.escape(name) + '"', tests), (
            f"{name} is not registered in {path}")
