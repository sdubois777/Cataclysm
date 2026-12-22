"""The eight dungeon looks are the designed ones, stay readable, and are never like ground that hurts.

WHY THIS EXISTS. Issues #810 and #573. Until 2026-12-21 every dungeon floor was the engine's grey test grid. Each
Cataclysm's dungeons now have a floor and walls of their own. The colours stand in three places that nothing else holds
together: the design document's section XIII, the game's table in `CataclysmDungeonLook.cpp`, and the pictures and
materials two scripts make.

WHAT IS ASSERTED HERE.

    the game's table is the design document's, all eight rows
    no colour is brighter than the 30% the design allows a surface of the world
    Death and Void, and Famine and Pestilence, are told apart by which part is lighter as well as by colour
    no colour can be taken for the same Cataclysm's ground hazard, and every gap is narrow
    only Chaos moves, and slowly
    the materials' script and the game name the same assets and the same parameters
    a picture repeats without a seam and is the same every time it is drawn

WHAT IS NOT ASSERTED. How any of it looks on the screen: that is lit by the engine, and the pictures
`Cataclysm.DungeonLookShots` takes are its check. `Cataclysm.DungeonLook.` in the Unreal tests checks that a floor wears
its look and that the built assets take every parameter.
"""

from __future__ import annotations

import ast
import csv
import functools
import math
import pathlib
import re
import sys

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "tools" / "tests"))

import dungeon_look_patterns as patterns  # noqa: E402
from test_effect_palette_stays_readable import (  # noqa: E402
    MINIMUM_SEPARATION,
    WORLD_BRIGHTNESS_CAP,
    brightness,
    lab,
    separation,
)

GENERATOR = ROOT / "tools" / "generate_dungeon_look_assets.py"
LOOK_CPP = ROOT / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmDungeonLook.cpp"
DESIGN = ROOT / "docs" / "Cataclysm_GDD_v2.md"
EFFECT_COLOURS = ROOT / "game" / "Data" / "ElementVisuals.csv"
DEFAULT_GAME_INI = ROOT / "game" / "Config" / "DefaultGame.ini"

NAMES = ("Demonic", "Death", "War", "Pestilence", "Famine", "Celestial", "Chaos", "Void")
COLOURS = ("ground", "ground_gap", "wall", "wall_gap", "glow")

#: The three whose gaps give off light or look wet, so could be read as burning, poisoned or void ground.
LIKE_A_HAZARD = ("Demonic", "Pestilence", "Void")

#: How far a floor's colour stays from its own Cataclysm's effect colour, which hazards are drawn in.
LEAST_DARKER_THAN_A_HAZARD = 30.0

#: The widest a gap may be, in centimetres of floor. The smallest patch of ground that hurts found on 2026-12-21 is
#: 300 cm across (`PlagueHarbingersPatchRadiusCm`), and the smallest mark of any kind 180 (`DemonicGuideMarkerRadiusCm`).
#: The widest gap is the middle of Celestial's stars, where the rays meet.
WIDEST_GAP_CM = 50.0

#: The widest a streak of Chaos may be: it has no colour to be taken for a hazard by, so it may be wider.
WIDEST_STREAK_CM = 170.0


def text(path: pathlib.Path) -> str:
    return path.read_bytes().decode("utf-8").replace("\r\n", "\n")


def number(value: str) -> float:
    return float(value.rstrip("f"))


@functools.lru_cache(maxsize=1)
def game_table() -> dict[str, dict]:
    """Every row of `DungeonLookTable`."""
    source = text(LOOK_CPP)
    body = source[source.index("DungeonLookTable[] = {"):]
    body = body[:body.index("\n\t};")]
    body = re.sub(r"//[^\n]*", "", body)
    hexes = r'\{TEXT\("(\w{6})"\), TEXT\("(\w{6})"\)\}'
    row = re.compile(r'\{ECataclysmType::(\w+), TEXT\("(\w+)"\), ' + hexes + r",\s*" + hexes
                     + r',\s*(?:TEXT\("(\w{6})"\)|FCataclysmDungeonLooks::(NoGlow)),\s*([^{}]*)\}')
    found = {}
    for one in row.finditer(body):
        name, pattern, ground, ground_gap, wall, wall_gap, glow, _, numbers = one.groups()
        values = [number(value) for value in numbers.split(",")]
        found[name] = dict(zip(
            ("surface_roughness", "gap_roughness", "gap_metallic", "variation", "tile_cm", "drift", "warp"), values,
            strict=True))
        found[name].update(pattern=pattern, ground=f"#{ground}", ground_gap=f"#{ground_gap}", wall=f"#{wall}",
                           wall_gap=f"#{wall_gap}", glow=f"#{glow}" if glow else None)
    assert tuple(found) == NAMES, f"the game's table was read as {tuple(found)}"
    return found


@functools.lru_cache(maxsize=1)
def design_table() -> dict[str, dict]:
    """The design document's table of what each dungeon's floor and walls are made of."""
    section = text(DESIGN)
    section = section[section.index("### **How the eight dungeons are told apart**"):]
    section = section[section.index("| Dungeon | Floor | Floor stone |"):section.index("**The light and the air of each**")]
    found = {}
    for line in section.splitlines()[2:]:
        if not line.startswith("|"):
            continue
        name, _, *cells = (cell.strip().strip("`") for cell in line.strip("|").split("|"))
        found[name] = dict(zip(("ground", "ground_gap", "wall", "wall_gap", "glow"),
                               (None if cell == "None" else cell for cell in cells), strict=True))
    return found


@functools.lru_cache(maxsize=1)
def hazard_colours() -> dict[str, str]:
    """Each Cataclysm's effect colour, which `ACataclysmGroundZone` draws ground that hurts in."""
    def encoded(value: float) -> int:
        return round(255 * (12.92 * value if value <= 0.0031308 else 1.055 * value ** (1 / 2.4) - 0.055))

    with EFFECT_COLOURS.open(encoding="utf-8-sig", newline="") as file:
        rows = list(csv.DictReader(file))
    return {row["Name"]: "#" + "".join(f"{encoded(float(value)):02X}"
                                       for value in re.findall(r"[RGB]=([\d.]+)", row["PrimaryColour"]))
            for row in rows}


def strength(colour: str) -> float:
    """How far a colour is from grey."""
    _, a, b = lab(colour)
    return math.hypot(a, b)


@functools.lru_cache(maxsize=1)
def generator_constants() -> dict[str, object]:
    """The script's module-level constants, read without importing it: it imports `unreal`."""
    found: dict[str, object] = {}
    for node in ast.parse(text(GENERATOR)).body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                found[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return found


def test_the_games_table_is_the_design_documents() -> None:
    assert tuple(design_table()) == NAMES
    for name, row in design_table().items():
        have = {part: game_table()[name][part] for part in COLOURS}
        assert have == row, f"{name}: the game has {have} and the design document {row}"


def test_no_surface_is_brighter_than_the_design_allows_the_world() -> None:
    assert WORLD_BRIGHTNESS_CAP == 30.0
    bright = {(name, part): round(brightness(row[part]), 1) for name, row in game_table().items() for part in COLOURS
              if row[part] and brightness(row[part]) > WORLD_BRIGHTNESS_CAP}
    assert not bright, f"brighter than {WORLD_BRIGHTNESS_CAP}%, so markers and hazards fade on them: {bright}"


@pytest.mark.parametrize(("one", "other"), [("Death", "Void"), ("Famine", "Pestilence")])
def test_the_two_pairs_issue_573_names_are_told_apart(one: str, other: str) -> None:
    a, b = game_table()[one], game_table()[other]
    assert separation(a["ground"], b["ground"]) >= MINIMUM_SEPARATION
    assert separation(a["ground_gap"], b["ground_gap"]) >= MINIMUM_SEPARATION

    def gaps_are_lighter(look: dict) -> bool:
        return brightness(look["ground_gap"]) > brightness(look["ground"])

    # NOT BY COLOUR ALONE: in one of each pair the gaps are the lighter part, and in the other the darker.
    assert gaps_are_lighter(a) != gaps_are_lighter(b)


@pytest.mark.parametrize("name", NAMES)
def test_no_colour_of_a_floor_can_be_taken_for_its_cataclysms_hazard(name: str) -> None:
    hazard, row = hazard_colours()[name], game_table()[name]
    for part in COLOURS:
        if row[part] is None:
            continue
        darker = brightness(hazard) - brightness(row[part])
        assert darker >= LEAST_DARKER_THAN_A_HAZARD, f"{name}'s {part} is only {darker:.0f} darker than its hazards"
    if name in LIKE_A_HAZARD:
        for part in ("ground_gap", "wall_gap", "glow"):
            if row[part]:
                assert strength(row[part]) <= strength(hazard) / 2, f"{name}'s {part} is nearly as strong as its hazards"


def widest_gap_cm(name: str, size: int = 150) -> float:
    """Across the largest circle that fits inside one gap of `name`'s picture, in centimetres of floor. 150 because it is
    not a multiple of War's plates, whose joints would fall between two pixels every time."""
    data = patterns.pixels(name, size)
    far = float(size)
    # A QUARTER OF A GAP COUNTS AS ONE, so a joint thinner than a pixel is not missed.
    away = [[far if data[(row * size + column) * 4] > 63 else 0.0 for column in range(size)] for row in range(size)]
    near = ((-1, -1, math.sqrt(2.0)), (-1, 0, 1.0), (-1, 1, math.sqrt(2.0)), (0, -1, 1.0))
    # TWICE ROUND, because the picture repeats: a gap may run off one side and in at the other.
    for _ in range(2):
        for sign, order in ((1, range(size)), (-1, range(size - 1, -1, -1))):
            for row in order:
                line = away[row]
                for column in order:
                    if line[column]:
                        line[column] = min(line[column], *(
                            away[(row + sign * down) % size][(column + sign * across) % size] + step
                            for down, across, step in near))
    return 2.0 * max(map(max, away)) * game_table()[name]["tile_cm"] / size


@pytest.mark.parametrize("name", NAMES)
def test_every_gap_is_too_narrow_to_be_a_pool_or_a_patch(name: str) -> None:
    widest = widest_gap_cm(name)
    assert 0.0 < widest <= (WIDEST_STREAK_CM if name == "Chaos" else WIDEST_GAP_CM), f"{name}: {widest:.0f} cm"


def test_only_chaos_moves_and_slowly() -> None:
    for name, row in game_table().items():
        assert (row["drift"] > 0.0 and row["warp"] > 0.0) == (name == "Chaos"), f"{name} moves, or Chaos stands still"
    # THE DESIGN'S LIMIT IS TWO CHANGES FROM LIGHT TO DARK A SECOND. The second layer crosses its own picture in
    # 1 / drift seconds, and the finest shape in it is a fortieth of a picture across.
    assert game_table()["Chaos"]["drift"] * 40.0 < 2.0


def test_no_surface_is_smooth_enough_for_the_engine_to_trace_reflections() -> None:
    least = number(re.search(r"SmoothestRoughness = ([\d.]+f);", text(LOOK_CPP.with_suffix(".h")))[1])
    assert least > 0.4
    for name, row in game_table().items():
        assert min(row["surface_roughness"], row["gap_roughness"]) >= least, name


def test_the_script_and_the_game_name_the_same_assets() -> None:
    constants, source = generator_constants(), text(LOOK_CPP)
    folder = constants["PACKAGE_PATH"]
    assert f'FCataclysmDungeonLooks::Folder = TEXT("{folder}");' in source
    for name in (constants["GROUND_NAME"], constants["WALL_NAME"]):
        assert f'TEXT("{folder}/{name}.{name}");' in source
    assert constants["LOOKS"] == NAMES == tuple(patterns.DRAWN_BY)
    assert constants["PICTURE_SIZE"] == patterns.SIZE
    assert constants["TEXTURE_NAME"] == patterns.FILE_NAME
    assert constants["PICTURES"] == patterns.OUTPUT.name
    for name, row in game_table().items():
        assert row["pattern"] == patterns.FILE_NAME.format(name)
    assert '+DirectoriesToAlwaysCook=(Path="/Game/Effects")' in text(DEFAULT_GAME_INI), (
        "nothing but code names these assets, so a packaged game would leave them out")


def test_the_script_and_the_game_name_the_same_parameters() -> None:
    constants, source = generator_constants(), text(LOOK_CPP)
    game = dict(re.findall(r'FCataclysmDungeonLooks::(\w+)Parameter = TEXT\("(\w+)"\);', source))
    assert set(game.values()) == {constants["PATTERN"], *constants["VECTORS"], *constants["SCALARS"]}
    # AND EVERY ONE IS SET ON A FLOOR, but the brightness, which only a struck pillar and a crashed gate change.
    painted = source[source.index("void DungeonLookPaint("):source.index("TConstArrayView<FCataclysmDungeonLook>")]
    assert set(re.findall(r"Looks::(\w+)Parameter,", painted)) == set(game) - {"Brightness"}


@pytest.mark.parametrize("name", NAMES)
def test_a_picture_is_the_same_every_time_and_repeats_without_a_seam(name: str) -> None:
    size = 64
    data = patterns.pixels(name, size)
    assert data == patterns.pixels(name, size)
    assert len(data) == size * size * 4
    assert min(data[3::4]) >= 1, "alpha 0 lets the importer repaint the other channels"

    def step(a: int, b: int) -> float:
        """The mean change in tone between two rows, and between two columns."""
        rows = sum(abs(data[(a * size + i) * 4 + 1] - data[(b * size + i) * 4 + 1]) for i in range(size))
        columns = sum(abs(data[(i * size + a) * 4 + 1] - data[(i * size + b) * 4 + 1]) for i in range(size))
        return max(rows, columns) / size

    inside = max(step(i, i + 1) for i in range(size - 1))
    assert step(size - 1, 0) <= inside * 1.25 + 2.0, "the picture's edge shows as a line on the floor"
