"""The War Cataclysm's colosseum has the proposal's four gates and two paths, and answers its boss. Slice W3.

WHY THIS EXISTS. `docs/Proposal_War_Cataclysm_Boss.md`, "What the room generator needs", lists what is new for the
room. Slice W3 builds three of them, all but the stands and their army:
- the four gates: two great gates 6 m wide at the east and west ends and two lesser gates 4 m wide at the north and
  south sides, each holding two crashes and showing them;
- the two paths, 2 m wide, crossing at the centre, which change nothing in play;
- the room's answers to its boss: its centre, its half-lengths, where a line meets its wall, which gate a point on the
  wall is on and which quarter a point is in.

NORTH IS MINUS Y, derived from the camera and accepted by the coordinating session on 2026-12-11: the proposal names
the sides and never says which sign of Y is north. A crashed gate LEANS INTO THE SAND, the coordinating session's
ruling of the same day, so every state of it can be seen.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests named at the end never
run on a pull request. Reading the source as text does. WHAT IS NOT: whether the gates and paths stand, lean and
collide as stated in a world. The automation tests named at the end check that.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DUNGEON = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon"
TESTS = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Tests"
PROPOSAL = REPO_ROOT / "docs" / "Proposal_War_Cataclysm_Boss.md"
SHAPE_H = DUNGEON / "CataclysmColosseumShape.h"
SHAPE_CPP = DUNGEON / "CataclysmColosseumShape.cpp"
GATE_H = DUNGEON / "CataclysmArenaGate.h"
GATE_CPP = DUNGEON / "CataclysmArenaGate.cpp"
PILLAR_H = DUNGEON / "CataclysmBreakablePillar.h"
FLOOR_H = DUNGEON / "CataclysmDungeonFloor.h"
FLOOR_CPP = DUNGEON / "CataclysmDungeonFloor.cpp"


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def body(text: str, signature: str) -> str:
    """The braces-matched body of the first block that opens after `signature`."""
    start = text.find(signature)
    assert start != -1, f"no longer has {signature!r}"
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


def proposal() -> str:
    return " ".join(PROPOSAL.read_text(encoding="utf-8").split())


def test_the_gates_are_the_proposals_six_and_four_metres_and_hold_two_crashes() -> None:
    words = proposal()
    assert "Two great gates 6 m wide, at the east and west ends; two lesser gates 4 m wide, at the north and south" in words
    assert "Each holds two crashes" in words
    assert constant(SHAPE_H, "float", "GreatGateWidthCm") == 600.0
    assert constant(SHAPE_H, "float", "LesserGateWidthCm") == 400.0
    assert constant(GATE_H, "int32", "CrashesToHold") == 2


def test_the_paths_are_the_proposals_two_metres_and_sit_under_the_centre_stone() -> None:
    assert "Paved, 2 m wide, running gate to gate and crossing at the centre" in proposal()
    assert constant(FLOOR_H, "float", "ColosseumPathHalfWidthCm") * 2.0 == 200.0
    path = constant(FLOOR_H, "float", "ColosseumPathHeightCm")
    stone = constant(FLOOR_H, "float", "ColosseumCentreStoneHeightCm")
    assert 0.0 < path < stone, "the paths must lie under the centre stone's top so the stone is drawn over the crossing"
    assert constant(FLOOR_H, "int32", "ColosseumPathsSection") == 3
    assert constant(FLOOR_H, "int32", "ColosseumSectionsBuilt") == 4


def test_the_colosseums_marks_lie_under_everything_that_is_drawn_on_the_floor() -> None:
    """The owner, 2026-12-27, of the fight against War's last boss: "the telegraph textures were tearing".

    The centre stone and the paths have no collision, so a drawing over them is put `LiftCm` above the floor under
    them. The stone's top stood at 2 cm, which is `LiftCm`: a telegraph's flat cone and reach area lay in it.
    """
    placement = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmEffectPlacement.h"
    marker = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmTelegraphMarker.h"
    lift = float(re.search(r"inline constexpr float LiftCm = ([0-9.]+)f;", code(placement)).group(1))
    under = float(re.search(r"inline constexpr float FloorMarksStayUnderCm = ([0-9.]+)f;", code(placement)).group(1))
    thick = constant(marker, "float", "MarkerThicknessCm")
    steps = constant(marker, "int32", "LowestBandStepsDown")
    lowest_piece = lift + thick * 0.5 - thick * 0.2 * steps
    stone = constant(FLOOR_H, "float", "ColosseumCentreStoneHeightCm")
    path = constant(FLOOR_H, "float", "ColosseumPathHeightCm")
    assert 0.0 < path < stone < under < lowest_piece <= lift, (path, stone, under, lowest_piece, lift)
    assert (stone, path) == (1.0, 0.5)
    # The marker's bands are stepped down as the header says, and its flat pieces lie at the lift itself.
    marker_cpp = code(marker.with_suffix(".cpp"))
    assert marker_cpp.count("OutlineThicknessCm, LowestBandStepsDown);") == 2
    assert "-MarkerThicknessCm * 0.2f * StepsDown" in marker_cpp
    build = code(FLOOR_CPP)
    assert "ColosseumCentreStoneHeightCm < CataclysmEffectPlacement::FloorMarksStayUnderCm" in build


def test_only_the_colosseum_raises_gates_and_draws_paths_and_neither_collides() -> None:
    build = code(FLOOR_CPP)
    colosseum = body(build, "if (IsColosseum())")
    assert "ACataclysmArenaGate::Raise(" in colosseum, "the colosseum's branch of Build no longer raises the gates"
    assert build.count("ACataclysmArenaGate::Raise(") == 1, "gates are raised somewhere other than the colosseum"
    assert re.search(r"CreateMeshSection\(\s*ColosseumPathsSection\s*,[^;]*?NoTangents\s*,\s*false\s*\)", colosseum), (
        "the paths' section is no longer made with no collision")
    assert build.count("DestroyColosseumGates();") >= 2, "Build and EndPlay must both destroy the gates"
    gate = code(GATE_CPP)
    assert "SetCollisionEnabled(ECollisionEnabled::NoCollision)" in gate
    assert "SetCanEverAffectNavigation(false)" in gate
    assert re.search(r"CreateMeshSection\([^;]*?NoTangents\s*,\s*false\s*\)", gate), "a gate's bars collide"


def test_a_crashed_gate_leans_into_the_sand_and_darkens_by_the_pillars_steps() -> None:
    assert constant(GATE_H, "float", "TiltAfterOneCrashDegrees") == 8.0
    assert constant(GATE_H, "float", "TiltAfterTwoCrashesDegrees") == 25.0
    assert constant(GATE_H, "float", "BrightnessAfterOneCrash") == constant(PILLAR_H, "float", "BrightnessAfterOneBlock")
    assert constant(GATE_H, "float", "BrightnessAfterTwoCrashes") == constant(
        PILLAR_H, "float", "BrightnessAfterTwoBlocks")
    show = body(code(GATE_CPP), "void ACataclysmArenaGate::ShowCrashes(")
    assert re.search(r"SetActorRotation\(\s*FRotator\(\s*Degrees\s*,", show), (
        "a crashed gate must lean by a positive pitch, which swings its bottom toward the centre it faces")


def test_north_is_minus_y_in_every_answer() -> None:
    shape = code(SHAPE_CPP)
    centre = body(shape, "FVector FCataclysmColosseumShape::GateCentre(")
    assert re.search(r"case ECataclysmArenaGate::North:\s*return Centre \+ FVector\(0\.0, -HalfWidthCm, 0\.0\);", centre)
    gate_at = body(shape, "ECataclysmArenaGate FCataclysmColosseumShape::GateAt(")
    assert "Local.Y < 0.0 ? ECataclysmArenaGate::North : ECataclysmArenaGate::South" in gate_at
    quarter = body(shape, "ECataclysmArenaQuarter FCataclysmColosseumShape::QuarterOf(")
    assert "bSouth ? ECataclysmArenaQuarter::EastSouth : ECataclysmArenaQuarter::EastNorth" in quarter


def test_the_answers_the_warlords_slice_reads_keep_their_signatures() -> None:
    """The coordinating session, 2026-12-11: the Warlord's slice reads these three. A rename breaks it."""
    shape = code(SHAPE_H)
    for signature in (
        "bool WallPointAlong(const FVector& From, const FVector& Direction, FVector& OutWallPoint) const;",
        "ECataclysmArenaGate GateAt(const FVector& WallPoint) const;",
        "ECataclysmArenaQuarter QuarterOf(const FVector& Point) const;",
    ):
        assert signature in " ".join(shape.split()), f"FCataclysmColosseumShape no longer declares {signature}"
    assert "FCataclysmColosseumShape ColosseumShape() const;" in code(FLOOR_H)
    assert "static ACataclysmDungeonFloor* FindColosseum(const UWorld* World);" in code(FLOOR_H)


def test_the_slices_tests_are_registered() -> None:
    tests = code(TESTS / "CataclysmDungeonFloorTests.cpp")
    for name in (
        "Cataclysm.DungeonFloor.TheColosseumRaisesFourGatesOnItsWallTwoOfSixMetresAndTwoOfFour",
        "Cataclysm.DungeonFloor.AGateHoldsTwoCrashesShowsEachAndStopsNoChargeAfterTheSecond",
        "Cataclysm.DungeonFloor.TheColosseumsTwoPathsAreTwoMetresWideAndCrossAtTheCentreAndBlockNothing",
        "Cataclysm.DungeonFloor.TheColosseumAnswersItsCentreHalfLengthsWhichGateAWallPointIsOnAndWhichQuarter",
    ):
        assert f'"{name}"' in tests, f"{name} is not registered"
