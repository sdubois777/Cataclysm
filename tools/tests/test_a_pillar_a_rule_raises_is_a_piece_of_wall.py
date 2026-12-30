"""A pillar that a rule raises on a floor wears the walls' stone and tops, and its warning takes a colour.

WHY THIS EXISTS. The project owner, 2026-12-26: "Some sections of wall aren't being painted with the texture". The
sections were `ACataclysmFloorObstacle` pillars: the gated shortcuts of Soul Chains, Warzone Control Points and The
Labrynth, Siege Lines, Lightforged Walls, Angelic Wardens and Heaven's Quake close a passage with one. The actor drew
the engine's unit cube and gave it no material, so it wore the cube's own, and the cube's own is the engine's grey
checker, `WorldGridMaterial`. The source said "The engine's basic shape material carries a vector parameter" and set
"Color" on it: the checker has no such parameter, so that painted nothing either.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++. The automation test named at the end checks the
same in a world. WHAT IS NOT CHECKED HERE: what the pillar looks like on the screen.
"""

from __future__ import annotations

import os
import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DUNGEON = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon"
OBSTACLE_H = DUNGEON / "CataclysmFloorObstacle.h"
OBSTACLE_CPP = DUNGEON / "CataclysmFloorObstacle.cpp"
FLOOR_CPP = DUNGEON / "CataclysmDungeonFloor.cpp"
TESTS = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Tests" / "CataclysmDungeonModifierEffectsTests.cpp"
TERRAIN_CPP = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmTerrain.cpp"
ARENA_CPP = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character" / "CataclysmOneOnOneArena.cpp"
ENGINE_ROOT = pathlib.Path(os.environ.get("UE_ROOT", r"C:\Users\iamst\Epic Games\UE_5.9"))


def code(path: pathlib.Path) -> str:
    """A source file without its comments."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", "", text)


def body(text: str, opening: str) -> str:
    """The braces that follow `opening`, and what is in them."""
    start = text.index(opening)
    brace = text.index("{", start)
    depth = 0
    for index in range(brace, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[brace : index + 1]
    raise AssertionError(f"the braces after {opening!r} do not close")


def test_the_engines_cube_wears_the_grey_checker_and_only_the_basic_shape_material_takes_a_colour() -> None:
    """The cause, read out of the engine's own files."""
    shapes = ENGINE_ROOT / "Engine" / "Content" / "BasicShapes"
    if not (shapes / "Cube.uasset").is_file():
        pytest.skip(f"no Unreal Engine at {ENGINE_ROOT}, so what its cube wears is not read; the source below is")
    cube = (shapes / "Cube.uasset").read_bytes()
    assert b"/Engine/EngineMaterials/WorldGridMaterial" in cube
    assert b"BasicShapeMaterial" not in cube, "the engine's cube names the basic shape material after all"
    assert b"Color" in (shapes / "BasicShapeMaterial.uasset").read_bytes()


def test_the_obstacle_puts_a_material_that_takes_a_colour_on_the_cube() -> None:
    source = code(OBSTACLE_CPP)
    assert 'PaintedMaterialPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")' in source
    constructor = body(source, "ACataclysmFloorObstacle::ACataclysmFloorObstacle()")
    assert "FObjectFinder<UMaterialInterface> Painted(PaintedMaterialPath)" in constructor
    assert "Drawn->SetMaterial(0, Painted.Object);" in constructor, "the cube is left in its own grey checker"
    draws = body(source, "void ACataclysmFloorObstacle::DrawAs(")
    assert 'SetVectorParameterValue(TEXT("Color"), Primary)' in draws


def test_a_raised_pillar_wears_the_walls_stone_and_their_tops_and_a_pit_does_not() -> None:
    source = code(OBSTACLE_CPP)
    raises = body(source, "void ACataclysmFloorObstacle::Raise()")
    pillar = body(raises, "if (Kind == ECataclysmObstacleKind::Pillar)")
    assert pillar.index("DrawAs(") < pillar.index("WearTheWalls();"), "the walls' stone is put on before the size is set"
    assert raises.count("WearTheWalls();") == 1, "a pit is not a piece of wall"
    # A PIT IS ITS OWN PICTURE SINCE 2026-12-30 (Cryptquake's pits of bone): its cube is hidden, and it opens by itself.
    assert "OpenThePit();" in raises and "WearTheWalls" not in body(source, "void ACataclysmFloorObstacle::OpenThePit()")
    places = body(source, "ACataclysmFloorObstacle* ACataclysmFloorObstacle::Place(")
    assert places.index("Obstacle->OnFloor = ") < places.index("Obstacle->DrawAs("), "the floor is known before anything is drawn"
    assert "Obstacle->Drawn->SetVisibility(false);" in places
    assert "Obstacle->OnFloor = const_cast<ACataclysmDungeonFloor*>(&Floor);" in body(
        source, "ACataclysmFloorObstacle* ACataclysmFloorObstacle::Place("
    )
    wears = body(source, "void ACataclysmFloorObstacle::WearTheWalls()")
    assert "Floor->Walls->GetMaterial(0)" in wears
    assert "Drawn->SetMaterial(0, Stone);" in wears
    assert "ACataclysmDungeonFloor::WallTopsOver(Drawn->GetComponentLocation(), Size)" in wears
    assert "Floor->WallTops[Piece.Kind]" in wears
    # Not attached to the scaled cube, looked at only, and gone with the obstacle.
    assert "SetupAttachment" not in wears and "AttachToComponent" not in wears
    assert "Cap->SetCollisionEnabled(ECollisionEnabled::NoCollision);" in wears
    assert "Cap->SetCanEverAffectNavigation(false);" in wears
    assert "NewObject<UStaticMeshComponent>(this)" in wears


def test_the_floor_lays_its_own_wall_tops_with_the_same_rule() -> None:
    source = code(FLOOR_CPP)
    lays = body(source, "void ACataclysmDungeonFloor::LayTheWallTops()")
    assert "WallTopsOver(Block.GetLocation(), Block.GetScale3D() * DungeonFloorUnitCubeSizeCm)" in lays
    rule = body(source, "ACataclysmDungeonFloor::WallTopsOver(const FVector& Middle, const FVector& Size)")
    assert "GetTypeHash(FIntVector(At))" in rule, "which model lies where no longer comes from the place alone"
    assert source.count("GetTypeHash(FIntVector(At))") == 1, "the rule is written twice"


def test_the_automation_test_that_checks_it_in_a_world_is_there() -> None:
    name = "FloorObstacleARaisedPillarWearsTheWallsStoneAndTopsAndAWarningTakesItsColour"
    assert name in TESTS.read_text(encoding="utf-8")
    assert "WallTopPieces()" in code(OBSTACLE_H)


def test_a_wall_a_skill_raises_wears_the_floors_stone_and_is_a_painted_cube_without_a_floor() -> None:
    """The same bare cube elsewhere (the second reader, 2026-12-30): `ACataclysmTerrain`'s wall."""
    source = code(TERRAIN_CPP)
    assert 'PaintedBlockMaterialPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")' in source
    constructor = body(source, "ACataclysmTerrain::ACataclysmTerrain()")
    assert "Blocks->SetMaterial(0, Painted.Object);" in constructor, "the wall's cube is left in its own grey checker"
    wears = body(source, "void ACataclysmTerrain::WearTheFloorsStone()")
    assert "ACataclysmDungeonFloor::WallStoneIn(GetWorld())" in wears and "Blocks->SetMaterial(0, Stone);" in wears
    assert 'SetVectorParameterValue(TEXT("Color"), WallColourWithoutAFloor())' in wears
    begins = body(source, "void ACataclysmTerrain::BeginPlay()")
    assert begins.count("WearTheFloorsStone();") == 2, "a wall along a line and a ring of wall both wear it"
    assert begins.index("BuildWallRing();") < begins.index("WearTheFloorsStone();")
    stone = body(code(FLOOR_CPP), "UMaterialInterface* ACataclysmDungeonFloor::WallStoneIn(const UWorld* World)")
    assert "It->IsBuilt()" in stone and "It->Walls->GetMaterial(0)" in stone
    assert "AWallASkillRaisesWearsTheStoneOfTheFloorsWallsAndIsAPaintedCubeWhereThereIsNoFloor" in TESTS.read_text(encoding="utf-8")


def test_the_ring_of_one_on_one_is_painted_in_wars_colour_and_is_not_stone() -> None:
    """Shots pass through that ring, so it is not a piece of wall: a painted cube, until its pikes are built."""
    source = code(ARENA_CPP)
    assert 'OneOnOnePaintedMaterialPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")' in source
    assert 'ACataclysmOneOnOneArena::PaintedAsType(TEXT("War"))' in source
    constructor = body(source, "ACataclysmOneOnOneArena::ACataclysmOneOnOneArena()")
    assert "Segments->SetMaterial(0, Painted.Object);" in constructor, "the ring is left in the cube's own grey checker"
    builds = body(source, "void ACataclysmOneOnOneArena::BuildRing()")
    assert "UCataclysmElementVisuals::ColoursFor(PaintedAsType, Primary, Secondary)" in builds
    assert 'SetVectorParameterValue(TEXT("Color"), Primary)' in builds
    assert "WallStoneIn" not in source, "the ring wears the walls' stone, which says shots do not pass"
    assert "TheRingOfOneOnOneIsPaintedInWarsColourAndIsNotTheGreyChecker" in TESTS.read_text(encoding="utf-8")
