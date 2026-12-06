"""The round boss room's pillars that break, against `docs/Proposal_Psyker_Boss_Fight.md`. Issue #3037, P4.

WHY IT IS CHECKED FROM PYTHON AS WELL. Continuous integration compiles no C++, so the automation tests in
`CataclysmBreakablePillarTests.cpp` never run on a pull request. Reading the source does: these pin the pillar's two
figures to the proposal's sentences, and check that the pillar and the room build their round meshes with one shared
function rather than two copies, which the coordinating session asked for on 2026-12-04.
"""

from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DUNGEON = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon"
PILLAR_H = DUNGEON / "CataclysmBreakablePillar.h"
PILLAR_CPP = DUNGEON / "CataclysmBreakablePillar.cpp"
FLOOR_CPP = DUNGEON / "CataclysmDungeonFloor.cpp"
ROUND_MESH_CPP = DUNGEON / "CataclysmRoundMesh.cpp"
PROPOSAL = REPO_ROOT / "docs" / "Proposal_Psyker_Boss_Fight.md"

WORDS = {"two": 2, "three": 3, "four": 4}


def read(path: pathlib.Path) -> str:
    if not path.is_file():
        pytest.skip(f"{path.name} is not present")
    return path.read_text(encoding="utf-8")


def without_comments(text: str) -> str:
    """`text` with block and line comments removed, so a name a comment mentions does not pass for code."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return "\n".join(re.sub(r"//.*$", "", line) for line in text.splitlines())


def constant(name: str) -> int:
    found = re.findall(rf"static constexpr int32 {name} = (\d+);", read(PILLAR_H))
    assert len(found) == 1, f"CataclysmBreakablePillar.h should declare {name} once, found {found}"
    return int(found[0])


def proposal_number(pattern: str) -> int:
    found = re.findall(pattern, read(PROPOSAL))
    assert len(found) == 1, f"the proposal should state {pattern!r} once, found {found}"
    return WORDS[found[0]]


def test_three_blocks_break_a_pillar_as_the_proposal_states():
    assert constant("BlocksToBreak") == proposal_number(r"Each pillar breaks after (\w+) blocks")


def test_the_contributions_figure_is_the_proposals_ability_level_four():
    assert constant("BlocksToBreakAtAbilityLevelFour") == proposal_number(
        r"Ability level 4 \(20\): pillars break after (\w+) blocks, not three"
    )


def test_the_pillar_builds_its_mesh_with_the_rooms_shared_cylinder_at_the_rooms_sides():
    code = without_comments(read(PILLAR_CPP))
    assert "CataclysmRoundMesh::AddCylinder(" in code, "the pillar must build its mesh with the shared cylinder"
    assert "ACataclysmDungeonFloor::RoundRoomSides" in code, "and with the room's own number of sides"
    assert "ACataclysmDungeonFloor::RoundRoomPillarRadiusCm" in code, "and the room's pillar radius"


def test_the_round_mesh_is_defined_once_and_the_floor_uses_it():
    floor = without_comments(read(FLOOR_CPP))
    assert "CataclysmRoundMesh::AddCylinder(" in floor and "CataclysmRoundMesh::Ring(" in floor
    for copy in ("DungeonFloorAddCylinder", "DungeonFloorRoundRing", "FDungeonFloorRoundMesh"):
        assert copy not in floor, f"the floor still defines its own {copy}: the round mesh should exist once"
    shared = without_comments(read(ROUND_MESH_CPP))
    assert shared.count("CataclysmRoundMesh::AddCylinder(") == 1


def test_a_broken_pillar_opens_its_cell_and_is_destroyed():
    body = without_comments(read(PILLAR_CPP))
    opening = body.index("bool ACataclysmBreakablePillar::TakeABlock()")
    take = body[opening : body.index("\n}\n", opening)]
    assert "OpenPillarCell(Cell)" in take, "a broken pillar must open its cell in the plan"
    assert "Destroy()" in take, "and be destroyed, taking its collision and navigation modifier with it"


def test_each_block_a_pillar_takes_is_said_in_the_log():
    """The coordinating session's ruling of 2026-12-05: the owner's sixth Psyker fight could not say which pillars the
    Nova wore. `TakeABlock` says each block it takes, and the block that breaks it before the actor goes. The words are
    `BlockLine`'s, asserted in `Cataclysm.BreakablePillar.ItBreaksOnItsThirdBlockAndNotBefore`; this checks that the
    one function the game calls says them, which no automation test reads."""
    body = without_comments(read(PILLAR_CPP))
    opening = body.index("bool ACataclysmBreakablePillar::TakeABlock()")
    take = body[opening : body.index("\n}\n", opening)]

    def said(broke: str) -> int:
        found = re.search(
            rf'UE_LOG\(LogCataclysm,\s*Display,\s*TEXT\("%s"\),\s*\*BlockLine\(this,\s*Blocks,\s*{broke}\s*\)\);', take)
        assert found is not None, f"TakeABlock no longer says its line with bBroke {broke}"
        return found.start()

    counted = take.index("++Blocks;")
    assert counted < said("false") < take.index("return false;", counted), (
        "a block that does not break it is said once counted and before it returns")
    assert said("true") < take.index("Destroy()"), "the block that breaks it is said before the actor goes"


def test_only_the_psykers_hurled_ruin_counts_a_block_against_a_pillar():
    """The coordinating session's judgement of 2026-12-04: no other shot wears a pillar down. So the one call to
    `TakeABlock` outside the pillar's own tests is the Psyker's, made when its thrown block stops."""
    source = REPO_ROOT / "game" / "Source"
    callers = sorted(
        path.relative_to(source).as_posix()
        for path in source.rglob("*.cpp")
        if "Tests" not in path.parts and "TakeABlock(" in without_comments(path.read_text(encoding="utf-8"))
    )
    assert callers == [
        "Cataclysm/Character/CataclysmPsykerCharacter.cpp",
        "Cataclysm/Dungeon/CataclysmBreakablePillar.cpp",
    ], callers
    psyker = without_comments(read(source / "Cataclysm" / "Character" / "CataclysmPsykerCharacter.cpp"))
    assert "OnFinished.AddUObject(this, &ACataclysmPsykerCharacter::HurledRuinStopped)" in psyker
