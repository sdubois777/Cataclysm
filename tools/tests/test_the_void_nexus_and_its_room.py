"""The Void Cataclysm's boss, the Void Nexus: its room, its body and the command it is fought through.

WHY THIS EXISTS. Step 6 of the Void plan the owner approved on 2026-12-21: "a round black arena with five seals", and the
golem Prime Helix "larger, black and purple", which "stands in the middle and never walks". This slice builds the room and
the body, with no attack, and `Cataclysm.PracticeBoss <Cataclysm> <tier>`, which keeps the campaign while a boss is fought:
- `LayoutFor` gives the Void's arena `ECataclysmFloorLayout::CataclysmNexusRoom`, asked of the ARENA'S Cataclysm;
- the wall is 18 m from the middle, the 49 walkable cells are at least 2 m inside it, and five seals 6 m across lie 14.5 m
  from the middle, 72 degrees apart, the player arriving midway between two;
- the ground is dark enough to be ground, by the design document's rule, and a seal is in the Void's own colour;
- nothing pushes or pulls the Nexus;
- a campaign that faces the Void still fights the plain Gatekeeper, because the Nexus has no attack yet: only a practice
  fight stands the Nexus;
- a practice fight writes the campaign before it changes anything, and a walk ended while a campaign is kept gives it back
  before anything of the walk's end is recorded.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests named at the end never run
on a pull request. Reading the source as text does.

WHAT IS NOT CHECKED HERE: whether the room is built, whether the boss stands in it, and whether saving is on again after
each way out of a fight. The automation tests named at the end check those.
"""

from __future__ import annotations

import math
import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source"
GAME = SOURCE / "Cataclysm"
DUNGEON = GAME / "Dungeon"
DESIGN = REPO_ROOT / "docs" / "Cataclysm_GDD_v2.md"
BRIEF_CPP = DUNGEON / "CataclysmFloorBrief.cpp"
GENERATOR_H = DUNGEON / "CataclysmFloorGenerator.h"
GENERATOR_CPP = DUNGEON / "CataclysmFloorGenerator.cpp"
FLOOR_H = DUNGEON / "CataclysmDungeonFloor.h"
FLOOR_CPP = DUNGEON / "CataclysmDungeonFloor.cpp"
SEAL_H = DUNGEON / "CataclysmNexusSeal.h"
SEAL_CPP = DUNGEON / "CataclysmNexusSeal.cpp"
MODE_CPP = DUNGEON / "CataclysmDungeonGameMode.cpp"
NEXUS_H = GAME / "Character" / "CataclysmVoidNexusCharacter.h"
MOVEMENT_CPP = GAME / "AbilitySystem" / "CataclysmMovement.cpp"
KEPT_CPP = GAME / "Save" / "CataclysmKeptCampaign.cpp"
PLAYER_CPP = GAME / "Character" / "CataclysmPlayerCharacter.cpp"


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def body(text: str, signature: str) -> str:
    """The braces-matched body of the function whose definition opens with `signature`."""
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


def hex_named(path: pathlib.Path, name: str) -> str:
    match = re.search(rf'::{name} = TEXT\("([0-9A-F]{{6}})"\);', code(path))
    assert match, f"{path.name} no longer states {name}"
    return match.group(1)


def brightness(colour: str, opacity: float = 1.0) -> float:
    """CIE L*, in percent, of a colour drawn at `opacity` over black: what the design document's two limits measure."""
    channels = [int(colour[at:at + 2], 16) / 255 for at in (0, 2, 4)]
    linear = [c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in channels]
    luminance = opacity * (0.2126 * linear[0] + 0.7152 * linear[1] + 0.0722 * linear[2])
    return 116 * luminance ** (1 / 3) - 16 if luminance > 0.008856 else 903.3 * luminance


def in_order(text: str, *steps: str) -> None:
    """Every step is in the text, and each first appears after the one before it."""
    found = [text.find(step) for step in steps]
    assert -1 not in found, f"missing: {[step for step, at in zip(steps, found, strict=True) if at == -1]}"
    assert found == sorted(found), f"not in this order: {steps}"


def test_the_voids_arena_is_the_nexus_room() -> None:
    layout = body(code(BRIEF_CPP), "ECataclysmFloorLayout FCataclysmDungeonFloorRules::LayoutFor(")
    assert re.search(r"if\s*\(\s*Dungeon\.ArenaCataclysm\s*==\s*ECataclysmType::Void\s*\)\s*\{\s*return\s+"
                     r"ECataclysmFloorLayout::CataclysmNexusRoom;", layout), (
        "LayoutFor no longer gives the Void's arena the Nexus's room")
    generate = body(code(GENERATOR_CPP), "FCataclysmFloorPlan FCataclysmFloorGenerator::Generate(")
    assert re.search(r"if\s*\(\s*Request\.Layout\s*==\s*ECataclysmFloorLayout::CataclysmNexusRoom\s*\)\s*\{\s*"
                     r"return\s+CataclysmNexusRoomPlan\(Seed\);", generate), (
        "Generate does not return the Nexus room's own plan for its layout")
    build = body(code(FLOOR_CPP), "bool ACataclysmDungeonFloor::Build(")
    assert re.search(r"if\s*\(IsNexusRoom\(\)\)\s*\{\s*return BuildTheNexusRoom\(\);", build), (
        "ACataclysmDungeonFloor::Build has no branch for the Nexus's room")


def test_the_49_walkable_cells_are_2_metres_inside_the_wall_and_the_seals_fit() -> None:
    """Computed here from the constants: 49 cells by row 1, 5, 7, 7, 9, 7, 7, 5, 1, and no other cell centre could be one."""
    cell = constant(GENERATOR_H, "float", "CellSizeCm")
    reach = int(constant(GENERATOR_H, "int32", "CataclysmNexusRoomRadiusCells"))
    wall = constant(FLOOR_H, "float", "NexusRoomWallRadiusCm")
    assert wall == 1800.0
    rows: dict[int, int] = {}
    for dy in range(-6, 7):
        for dx in range(-6, 7):
            walkable = dx * dx + dy * dy <= reach * reach
            assert walkable == (math.hypot(dx, dy) * cell <= wall - 200.0), (dx, dy)
            if walkable:
                rows[dy] = rows.get(dy, 0) + 1
    assert [rows[dy] for dy in sorted(rows)] == [1, 5, 7, 7, 9, 7, 7, 5, 1]
    assert sum(rows.values()) == 49

    count = int(constant(FLOOR_H, "int32", "NexusSealCount"))
    out = constant(FLOOR_H, "float", "NexusSealFromMiddleCm")
    radius = constant(SEAL_H, "float", "RadiusCm")
    assert (count, out, radius) == (5, 1450.0, 300.0)
    assert wall - (out + radius) == 50.0, "a seal's rim is no longer half a metre inside the wall"
    assert out - radius > constant(FLOOR_H, "float", "NexusOuterRingRadiusCm")
    apart = 2 * out * math.sin(math.pi / count)
    assert apart > 2 * radius, "two seals touch"
    # THE PLAYER ARRIVES ON THE CENTRE ROW TOWARDS MINUS X, 180 DEGREES, MIDWAY BETWEEN TWO SEALS.
    plan = body(code(GENERATOR_CPP), "FCataclysmFloorPlan FCataclysmFloorGenerator::CataclysmNexusRoomPlan(")
    assert "Plan.Exit = Centre;" in plan
    assert "Plan.Entrance = Centre - FIntPoint(CataclysmNexusRoomRadiusCells, 0);" in plan
    bearings = [360.0 * which / count for which in range(count)]
    assert min(abs(180.0 - bearing) for bearing in bearings) == 36.0


def test_the_ground_is_ground_and_a_seal_is_the_voids_colour() -> None:
    design = DESIGN.read_text(encoding="utf-8")
    assert "**A world surface may not exceed 30% brightness." in design
    void = re.search(r"\| Void \| `#([0-9A-F]{6})` \| `#([0-9A-F]{6})` \|", design)
    assert void, "the design document's visual themes no longer give the Void two colours"
    assert hex_named(SEAL_CPP, "ColourHex") == void.group(1), "a seal is not in the Void's primary"
    assert hex_named(FLOOR_CPP, "NexusWallColourHex") == void.group(2), "the wall is not in the Void's dark colour"
    assert brightness(hex_named(FLOOR_CPP, "NexusFloorColourHex")) <= 30.0
    assert brightness(hex_named(FLOOR_CPP, "NexusWallColourHex")) <= 30.0
    lines = brightness(void.group(1), constant(FLOOR_H, "float", "NexusLineOpacity"))
    assert lines <= 30.0, f"the lines on the floor are at {lines:.1f}% and are ground, not an effect"
    assert brightness(void.group(1)) >= 60.0


def test_nothing_moves_the_nexus_and_it_does_nothing_to_anybody_yet() -> None:
    nexus = code(NEXUS_H)
    assert "virtual bool NothingMovesIt() const override { return true; }" in nexus
    assert "virtual bool TakesNoHostileAction() const override { return true; }" in nexus
    move = body(code(MOVEMENT_CPP), "void UCataclysmMovement::MoveWithoutSticking(")
    refused = re.search(r"Fixed->NothingMovesIt\(\)\s*\)\s*\{\s*return;", move)
    assert refused, "a push no longer asks whether anything can move the creature"
    assert refused.start() < move.index("SafeMoveUpdatedComponent("), "it is asked after the creature has moved"


def test_a_campaign_keeps_the_gatekeeper_until_the_nexus_has_attacks() -> None:
    """THE VOID CAN COME UP IN A CAMPAIGN FROM TIER 4, so its boss there must be one that fights."""
    mode = code(MODE_CPP)
    by_cataclysm = body(mode, "TSubclassOf<ACataclysmEnemyCharacter> ACataclysmDungeonGameMode::CataclysmBossClassFor(")
    assert "ACataclysmVoidNexusCharacter" not in by_cataclysm, "a campaign's Void arena would stand a boss with no attack"
    here = body(mode, "TSubclassOf<ACataclysmEnemyCharacter> ACataclysmDungeonGameMode::CataclysmBossClassHere(")
    assert re.search(r"Cataclysm == ECataclysmType::Void && UCataclysmKeptCampaign::IsKeptIn\(this\)", here), (
        "the Nexus is no longer stood only while a campaign is kept")


def test_a_practice_fight_writes_the_campaign_first_and_its_end_gives_it_back() -> None:
    mode = code(MODE_CPP)
    begin = body(mode, "FString ACataclysmDungeonGameMode::BeginPracticeFight(")
    in_order(begin, "if (!Campaign->Keep())", "BeginAPracticeRun(", "EnterEmpireDungeon(")
    end = body(mode, "bool ACataclysmDungeonGameMode::ReturnToTheCapital(")
    in_order(end, "UCataclysmKeptCampaign::In(this)->GiveBack()", "RestockAfterAWalk(", "TravelTo(")
    kept = code(KEPT_CPP)
    assert "Writer->HandOver(" in body(kept, "bool UCataclysmKeptCampaign::Keep(")
    gone = body(kept, "void UCataclysmKeptCampaign::Deinitialize(")
    for held in ("Instance->EmpireRun = nullptr;", "Instance->HeldAccount = nullptr;",
                 "Instance->PlayLoopAwayAccount.Reset();"):
        assert held in gone, f"a fight's level ends without {held!r}, so the next level would hold what was played"
    assert "ACataclysmVoidNexus" not in kept and "Boss" not in kept, (
        "the class that keeps a campaign knows what is played, so no other command can use it")
    command = code(PLAYER_CPP)
    in_order(command[command.index('TEXT("Cataclysm.PracticeBoss"),'):], "Campaign->GiveBack()", "BeginPracticeFight(")


def test_its_tests_are_registered() -> None:
    group = "Cataclysm.VoidNexus."
    expected = {
        GAME / "Tests" / "CataclysmVoidNexusRoomTests.cpp": {
            "ItsRoomIs49CellsInACircleTheSameOnEverySeed",
            "ItsRoomIsARoundBlackFloorARoundWallAndLinesThatBlockNothing",
            "ItsWallStopsAShotAndAWalkerAllTheWayRound",
            "FiveSealsLieInsideTheWallBlockNothingAndGoWithTheRoom",
            "ItTurnsToThePlayerAndNeitherWalksNorAttacks",
            "NoKnockbackPushPullOrLaunchMovesIt",
            "ItWearsTheGolemInBlackAndPurple"},
        GAME / "Tests" / "CataclysmPracticeBossTests.cpp": {
            "APracticeFightFromAWalkWritesTheCampaignAndStandsTheNexusInItsRoom",
            "ACampaignsVoidArenaIsTheNexusRoomWithTheGatekeeper",
            "EveryCataclysmsBossCanBeFoughtAtItsTierOneAfterAnother",
            "AFightIsRefusedWhenTheCampaignCannotBeSaved",
            "APracticeFightFromTheCapitalBeginsInTheDungeonLevelAndEndsInTheCapital",
            "SavingIsOnAgainAfterTheBossDies",
            "SavingIsOnAgainAfterThePlayerDies",
            "SavingIsOnAgainAfterTheFrontEndContinuesACharacter",
            "SavingIsOnAgainAfterTheFrontEndMakesANewCharacter",
            "SavingIsOnAgainAfterAnotherRunIsBegunOrALoadAskedForDuringTheFight",
            "SavingIsOnAgainAfterTheConsoleStopsTheFightItBegan"},
        SOURCE / "CataclysmEditor" / "Tests" / "CataclysmDungeonNavigationTests.cpp": {
            "ItsRoomGetsANavigationMeshUpToItsWallAndNotBeyond"},
    }
    for path, names in expected.items():
        text = path.read_text(encoding="utf-8")
        found = set(re.findall(r'IMPLEMENT_SIMPLE_AUTOMATION_TEST\(\w+,\s*"' + re.escape(group) + r'(\w+)"', text))
        assert found == names, f"{path.name}: {sorted(found ^ names)}"
