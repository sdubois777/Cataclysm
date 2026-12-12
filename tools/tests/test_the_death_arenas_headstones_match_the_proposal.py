"""The Death arena's 24 headstones, their schedule and their draw are the proposal's. Slice 2 of the Death boss.

WHY THIS EXISTS. `docs/Proposal_Death_Cataclysm_Boss.md` places 24 headstones round the bier, makes 16 of them active
as the boss's health falls (two at the start; the owner's 16 and random order, 2026-12-09), keeps the four inside the
Harvest's reach for the two phase changes, and holds an active one at 10% of the boss's maximum health (4% until the
owner asked for more on 2026-12-11 and the coordinating session ruled 10%). The rule that
holds those figures is `FCataclysmGraveyardHeadstones`; the dungeon game mode places and steps them.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests in
`CataclysmGraveyardHeadstonesTests.cpp` and the four `Cataclysm.BossFloor.` headstone tests never run on a pull
request. Reading the source as text does, and the proposal's own table is read here beside it.

WHAT IS NOT: whether the draw obeys its limits, which only running it shows. The automation tests check that.
"""

from __future__ import annotations

import math
import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
RULE_H = SOURCE / "Dungeon" / "CataclysmGraveyardHeadstones.h"
RULE_CPP = SOURCE / "Dungeon" / "CataclysmGraveyardHeadstones.cpp"
STONE_H = SOURCE / "Character" / "CataclysmHeadstoneCharacter.h"
GAME_MODE = SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp"
CONTROLLER = SOURCE / "Player" / "CataclysmPlayerController.cpp"
PROPOSAL = REPO_ROOT / "docs" / "Proposal_Death_Cataclysm_Boss.md"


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


def places() -> list[tuple[float, float]]:
    """The places `Places()` builds: every pairing of its X and Y lists, either sign."""
    places_body = body(code(RULE_CPP), "FCataclysmGraveyardHeadstones::Places()")
    lists = re.findall(r"for \(const float \w+ : \{([^}]*)\}\)", places_body)
    assert len(lists) == 4, f"Places() no longer pairs two lists with two signs: {lists}"
    along, across = ([float(v.strip().rstrip("f")) for v in group.split(",")] for group in lists[:2])
    return [(x * sx, y * sy) for x in along for y in across for sx in (1, -1) for sy in (1, -1)]


def schedule() -> list[tuple[float, int, bool]]:
    steps = re.findall(r"\{([0-9.]+)f, (\d+), (true|false)\}", body(code(RULE_CPP), "FCataclysmGraveyardHeadstones::Schedule()"))
    return [(float(share), int(count), flag == "true") for share, count, flag in steps]


def test_the_places_are_the_proposals_table() -> None:
    """Four at each of the proposal's six distances from the bier, read from its own table."""
    table = PROPOSAL.read_text(encoding="utf-8")
    section = table[table.index("**Where the 24 headstones stand"):table.index("**Distances that the fight follows from")]
    rows = re.findall(r"\| 4 \| (\d+) m east or west[^|]*?(\d+) m north or south[^|]*\| ([0-9.]+) m", section)
    assert len(rows) == 6, f"the proposal's table no longer has six rows of four: {rows}"
    wanted = sorted((float(across) * 100, float(along) * 100) for across, along, _ in rows)
    built = places()
    assert len(built) == 24
    got = sorted({(abs(y), abs(x)) for x, y in built})
    assert got == wanted, f"the places are {got}, the proposal's table {wanted}"
    for _, _, metres in rows:
        at = [p for p in built if round(math.hypot(*p) / 100, 1) == float(metres)]
        assert len(at) == 4, f"{len(at)} headstones at {metres} m, the proposal says 4"


def test_four_stand_inside_the_harvest() -> None:
    reach = constant(RULE_H, "float", "HarvestReachCm")
    assert reach == 1000.0, "the Harvest reaches 10 m from the bier"
    assert sum(math.hypot(*p) < reach for p in places()) == 4


def test_the_schedule_is_the_proposals_phase_table() -> None:
    """Two at the start; one at 90% and 80%; two at 70%; one at 60, 50, 40; three at 35%; one at 28, 21, 14, 7."""
    assert schedule() == [
        (1.00, 2, False), (0.90, 1, False), (0.80, 1, False), (0.70, 2, True), (0.60, 1, False), (0.50, 1, False),
        (0.40, 1, False), (0.35, 3, True), (0.28, 1, False), (0.21, 1, False), (0.14, 1, False), (0.07, 1, False),
    ]
    assert sum(count for _, count, _ in schedule()) == constant(RULE_H, "int32", "MostActive") == 16


def test_an_active_headstone_holds_ten_percent_and_limit_two_is_six_metres() -> None:
    assert constant(RULE_H, "float", "HealthShareOfTheBoss") == 0.10
    assert "**An active headstone holds 10% of the Gatekeeper's maximum health" in PROPOSAL.read_text(encoding="utf-8")
    assert constant(RULE_H, "float", "NeighbourCm") == 600.0
    assert constant(RULE_H, "int32", "Count") == 24


def test_the_stone_is_one_metre_wide_and_one_and_a_half_tall() -> None:
    assert constant(STONE_H, "float", "WidthCm") == 100.0
    assert constant(STONE_H, "float", "HeightCm") == 150.0


def test_only_the_graveyard_places_headstones_and_the_beat_steps_them() -> None:
    mode = code(GAME_MODE)
    place = body(mode, "void ACataclysmDungeonGameMode::PlaceTheHeadstones()")
    assert "ECataclysmFloorLayout::CataclysmGraveyard" in place
    assert "FloorBrief.bArena" in place
    tick = body(mode, "void ACataclysmDungeonGameMode::Tick(float DeltaSeconds)")
    assert "StepTheHeadstones();" in tick, "the game mode's beat no longer steps the headstones"


def test_a_click_passes_through_an_inactive_headstone() -> None:
    click = body(code(CONTROLLER), "bool ACataclysmPlayerController::IsClickableEnemy(")
    assert "ACataclysmHeadstoneCharacter" in click and "IsActive()" in click
