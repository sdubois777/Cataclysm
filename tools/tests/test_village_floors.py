"""Death's village as a dungeon: the baked floors the game chooses from, each checked as the game uses it.

`tools/bake_village_floor.py` writes them; the game reads them with `FCataclysmVillageFile`, chooses one for a floor by the dungeon's
seed and the floor's number, turns it, and makes its plan of it (`FCataclysmVillageMaker`). So what a carved floor is asked by the
generator's sweeps is asked here of every file: a start, stairs, ground that hangs together FOR A BODY THAT GOES ROUND WHAT STANDS
THERE, and a free place for the last floor's boss. The engine's own tests (`Cataclysm.DeathVillage.`) ask the rest: the creatures.
"""

import pathlib
import re
import struct
import sys

import pytest

np = pytest.importorskip("numpy")

ROOT = pathlib.Path(__file__).resolve().parents[2]
TOOLS = ROOT / "tools"
FOLDER = ROOT / "game" / "Content" / "Dungeons" / "Village"
DUNGEON = ROOT / "game" / "Source" / "Cataclysm" / "Dungeon"
#: The order of 2026-12-31: forty floors now, five outlines of eight seeds each. One of them is left out (`bake_village_floor.LEFT_OUT`).
FLOORS = 39
#: The order: the boss's room is at least 14 m across; a free square of four cells is 16 m
BOSS_CELLS = 4


@pytest.fixture(scope="module")
def baker():
    sys.path.insert(0, str(TOOLS))
    try:
        import bake_village_floor
    finally:
        sys.path.remove(str(TOOLS))
    return bake_village_floor


@pytest.fixture(scope="module")
def floors(baker):
    """Every committed floor's parts by its name."""
    found = sorted(FOLDER.glob("*.cvf"))
    if found and found[0].read_bytes().startswith(b"version https://git-lfs"):
        pytest.skip("the baked floors are LFS pointers in this checkout: their bytes were not fetched")
    return {path.stem: baker.unpacked(path.read_bytes()) for path in found}


def told_of(baker, parts) -> dict:
    """What `bake_village_floor.play` told of a floor, read back from its file."""
    cells = struct.unpack_from("<iiii", parts["HEAD"])[2]
    spot = struct.unpack("<10h", parts["SPOT"])
    count = struct.unpack_from("<I", parts["STOP"])[0]
    return {"kinds": np.frombuffer(parts["CELL"], np.uint8).reshape(cells, cells), "start": spot[0:2], "stairs": spot[2:4],
            "boss_place": spot[4:8], "boss": spot[8:10], "boxes": [struct.unpack_from("<7f", parts["STOP"], 4 + 28 * i) for i in range(count)]}


def test_the_floors_are_baked_eight_of_each_outline_but_the_one_left_out(baker, floors):
    assert len(floors) == FLOORS == len(baker.FLOORS)
    assert sorted(floors) == sorted(f"{outline}_{seed}_{floor}" for outline, seed, floor in baker.FLOORS)
    for outline in baker.vp.OUTLINES:
        assert sum(name.startswith(outline + "_") for name in floors) == 8 - sum(left == outline for left, _ in baker.LEFT_OUT)
    for name in floors:
        assert (FOLDER / f"{name}.cvf").stat().st_size <= 300 * 1024, f"{name} is over 300 KB"


def test_every_floor_can_be_played(baker, floors):
    """Start, stairs and the boss on ground; all ground reached from the start, cell by cell and by a body; a free place for the boss."""
    for name, parts in floors.items():
        told = told_of(baker, parts)
        assert baker.play_faults(told) == [], name
        x0, y0, x1, y1 = told["boss_place"]
        assert min(x1 - x0, y1 - y0) >= BOSS_CELLS, f"{name}: the boss's place is under {BOSS_CELLS * 4} m across"
        # THE WALKED CELLS OF THE DRAWING THAT THE RULES DO NOT COUNT AS GROUND have something on them or lie behind it.
        walked = np.frombuffer(parts["WALK"], np.uint8).reshape(told["kinds"].shape).astype(bool)
        ground = (told["kinds"] == baker.WALKED) | (told["kinds"] == baker.BARRED)
        assert not (ground & ~walked).any(), f"{name}: ground to the rules where the drawing has none"
        assert ((told["kinds"] == baker.TAKEN) <= walked).all(), f"{name}: a taken cell that was never walked on"


def test_a_floor_whose_way_is_shut_is_noticed(baker, floors):
    """CONTROL of the test above: a box across the start's cell cuts the ground off, and a stairs' cell made solid is named."""
    told = told_of(baker, floors["hamlets_41_1"])
    x, y = told["start"]
    shut = dict(told, boxes=told["boxes"] + [((x + 0.5) * 4.0, (y + 0.5) * 4.0, 0.0, -6.0, 6.0, 6.0, 1.0)])
    assert any("by a body" in fault for fault in baker.play_faults(shut))
    kinds = told["kinds"].copy()
    kinds[tuple(told["stairs"])] = baker.SOLID
    assert any("stairs" in fault for fault in baker.play_faults(dict(told, kinds=kinds)))


def test_the_game_and_the_baker_number_the_cells_alike(baker):
    for name in ("CataclysmVillageFile.h", "CataclysmVillagePlan.h"):
        text = (DUNGEON / name).read_text(encoding="utf-8")
        found = dict(re.findall(r"\b(Outside|Ground|Solid|Taken|Barred) = (\d)", text))
        assert found == {"Outside": str(baker.OUTSIDE), "Ground": str(baker.WALKED), "Solid": str(baker.SOLID), "Taken": str(baker.TAKEN),
                         "Barred": str(baker.BARRED)}, name


def test_the_village_is_planned_as_full_as_halls_by_its_mean_ground(baker, floors):
    """`DeathVillageCrowding` is 968 over the mean cells of ground of the baked floors, as `LavaIslandsCrowding` is 968 over 877."""
    ground = [int(np.isin(np.frombuffer(parts["CELL"], np.uint8), (baker.WALKED, baker.BARRED)).sum()) for parts in floors.values()]
    header = (DUNGEON / "CataclysmFloorPopulation.h").read_text(encoding="utf-8")
    over = float(re.search(r"DeathVillageCrowding = 968\.0f / ([\d.]+)f;", header).group(1))
    assert over == pytest.approx(sum(ground) / len(ground), abs=1.0), "bake changed the floors' ground: set the constant to their mean"
    assert min(ground) >= baker.LEAST_GROUND
