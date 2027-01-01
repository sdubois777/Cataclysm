"""The pieces of War's battlefield: that each keeps its measures, that the game's table tells what they are, and that every script speaks of the same ones.

The pieces are made by `tools/models/war_piece_*.py`, written out by `war_field_export.py`, brought in by `tools/generate_war_pieces.py` and read by the game
from `CataclysmFieldPieceRows.inl`, which is made from the pieces. Making all of them takes some time, so it is done once.
"""
from __future__ import annotations

import importlib
import pathlib
import re
import sys

import pytest

np = pytest.importorskip("numpy")

ROOT = pathlib.Path(__file__).resolve().parents[2]
MODELS = ROOT / "tools" / "models"
DUNGEON = ROOT / "game" / "Source" / "Cataclysm" / "Dungeon"
GENERATOR = ROOT / "tools" / "generate_war_pieces.py"
FILM = DUNGEON / "CataclysmFieldPiecesFilm.cpp"
#: The most triangles a kind may have.
MOST = {"TrenchSide": 1500, "TrenchFloor": 500, "TrenchStrut": 100, "TrenchCheek": 1000, "Bridge": 1500, "FilledWay": 1000, "Basket": 1500, "Stakes": 1000, "GreatSword": 8000, "Engine": 5000, "EngineBroken": 5000,
        "Palisade": 2000, "PalisadeLow": 2000, "PalisadeCorner": 2000, "PalisadeCornerLow": 2000, "Gate": 4000, "GroupUpright": 6000, "GroupLying": 5000, "Single": 2000, "Tent": 6000, "Table": 4000, "FarEnd": 4000, "Fire": 60}
#: And one of two by two cells, which holds three or four of the small ones.
MOST_OF_FOUR_CELLS = 17000
#: What may lie on walked ground, and the lowest block: a lower one lifts a body.
STEP, LOWEST_BLOCK = 22.0, 120.0
#: How far before the thing seen a body may be stopped: 60 cm, and 6 for the places asked lying 4 cm and more apart.
BEFORE = 66.0


@pytest.fixture(scope="module")
def out():
    sys.path.insert(0, str(MODELS))
    try:
        yield importlib.import_module("war_field_export")
    finally:
        sys.path.remove(str(MODELS))


@pytest.fixture(scope="module")
def made(out):
    return {name: out.piece(name) for name in out.CATALOGUE}


@pytest.fixture(scope="module")
def told(out, made):
    first, out.piece = out.piece, made.__getitem__
    try:
        return {name: out.told(name) for name in out.CATALOGUE}
    finally:
        out.piece = first


@pytest.fixture(scope="module")
def runner():
    sys.path.insert(0, str(ROOT / "tools"))
    try:
        yield importlib.import_module("war_field_pieces")
    finally:
        sys.path.remove(str(ROOT / "tools"))


def test_the_table_is_what_the_pieces_are(out, told):
    assert out.TABLE.read_text(encoding="utf-8") == out.table(told), "make it again: python tools/models/war_field_export.py table"


def test_every_piece_is_in_the_table_once_and_the_table_has_no_other(out):
    held = re.findall(r'^\{TEXT\("(\w+)"\)', out.TABLE.read_text(encoding="utf-8"), re.M)
    assert held == list(out.CATALOGUE)
    assert len(set(held)) == len(held) == 84


def test_every_kind_of_the_table_is_one_of_the_games(told):
    header = (DUNGEON / "CataclysmFieldPieces.h").read_text(encoding="utf-8")
    declared = re.sub(r"/\*.*?\*/|//[^\n]*", "", re.search(r"enum class ECataclysmFieldPieceKind : uint8\s*\{(.*?)\};", header, re.S).group(1), flags=re.S)
    assert set(re.findall(r"\w+", declared)) == {one["kind"] for one in told.values()} == set(MOST)


def test_no_piece_has_more_triangles_than_its_kind_may(told):
    large = {name for name, one in told.items() if one["cells"] == [2, 2]}
    assert len(large) == 6
    assert not {name: one["triangles"] for name, one in told.items() if one["triangles"] > (MOST_OF_FOUR_CELLS if name in large else MOST[one["kind"]])}


def test_a_record_says_how_far_the_faces_reach_and_nothing_else(out, told):
    """The engine keeps only corners of faces that have an area; on 2027-01-01 it refused three models for corners of cloth that is torn away."""
    for name in out.CATALOGUE:
        file = out.kept(name)
        corners, faces = np.asarray(file["corners"], float), np.asarray(file["faces"])
        assert len(np.unique(faces)) == len(corners), f"{name} has {len(corners) - len(np.unique(faces))} corners that no face has"
        thirds = np.concatenate((faces[:, [0, 1, 2]], faces[:, [0, 2, 3]]))
        a, b, c = (corners[thirds[:, k]] for k in range(3))
        seen = corners[np.unique(thirds[np.linalg.norm(np.cross(b - a, c - a), axis=1) > 2e-3])][:, [1, 0, 2]]
        assert seen.min(0) == pytest.approx(told[name]["low"], abs=0.06) and seen.max(0) == pytest.approx(told[name]["high"], abs=0.06), name


def test_each_piece_stands_on_the_ground_and_within_its_cells(told):
    for name, one in told.items():
        (x0, y0, z0), (x1, y1, z1) = one["low"], one["high"]
        if one["kind"] in ("TrenchSide", "TrenchFloor", "TrenchStrut", "TrenchCheek"):
            assert z0 > -250 and z1 < 30, f"{name} leaves its trench: {z0} to {z1}"
            continue
        if one["kind"] == "FarEnd":
            continue
        assert -60 < z0 <= 0, f"{name} begins at {z0}"
        for cell, low, high in zip(one["cells"], (x0, y0), (x1, y1), strict=True):
            # A BRIDGE lies on both brims and a gate stands open; a shaft or a banner may reach into the next cell by half a metre.
            assert not cell or one["kind"] in ("Gate", "Bridge", "FilledWay") or (low > -cell * 200 - 50 and high < cell * 200 + 50), f"{name} reaches from {low} to {high} on {cell} cells"


def test_what_is_higher_than_a_step_stops_a_body_and_no_block_is_low(told):
    walked = {"TrenchSide", "TrenchFloor", "TrenchStrut", "TrenchCheek", "Bridge", "FilledWay", "GroupLying", "FarEnd", "Fire"}
    for name, one in told.items():
        if one["kind"] in walked:
            assert not one["boxes"], name
            assert one["kind"] in ("FarEnd", "Fire") or one["high"][2] <= STEP, f"{name} is {one['high'][2]} cm high and is walked over"
            continue
        assert one["boxes"] or one["high"][2] <= STEP, f"{name} is {one['high'][2]} cm high and stops nobody"
        for x, y, half_x, half_y, _, high in one["boxes"]:
            assert half_x > 10 and half_y > 10 and high >= LOWEST_BLOCK, name
            assert one["low"][0] - 40 < x < one["high"][0] + 40 and one["low"][1] - 40 < y < one["high"][1] + 40, name


def outline(boxes, step=15.0):
    """Points on the outline of all boxes together."""
    kept = []
    for number, (x, y, half_x, half_y, yaw, _) in enumerate(boxes):
        a, s, t = np.radians(yaw), np.linspace(-1, 1, max(3, int(2 * half_x / step))), np.linspace(-1, 1, max(3, int(2 * half_y / step)))
        own = np.vstack([np.c_[s * half_x, 0 * s + half_y], np.c_[s * half_x, 0 * s - half_y], np.c_[0 * t + half_x, t * half_y], np.c_[0 * t - half_x, t * half_y]])
        points = np.c_[own[:, 0] * np.cos(a) - own[:, 1] * np.sin(a), own[:, 0] * np.sin(a) + own[:, 1] * np.cos(a)] + (x, y)
        for other, (ox, oy, ohx, ohy, oyaw, _) in enumerate(boxes):
            if other != number:
                b, d = np.radians(oyaw), points - (ox, oy)
                points = points[~((abs(d @ (np.cos(b), np.sin(b))) < ohx - 1) & (abs(d @ (-np.sin(b), np.cos(b))) < ohy - 1))]
        kept.append(points)
    return np.vstack(kept)


def test_a_body_is_stopped_at_the_thing_and_not_before_it(out, made, told):
    checked = 0
    for name, one in told.items():
        if not one["boxes"]:
            continue
        seen = out.stands(made[name])[:, [1, 0]]
        seen = np.unique((seen // 4).astype(int), axis=0) * 4.0 + 2
        points = outline(one["boxes"])
        gaps = np.sqrt(np.min([((points[:, None] - part[None]) ** 2).sum(-1).min(1) for part in np.array_split(seen, max(1, len(seen) // 2000))], 0))
        assert gaps.max() < BEFORE, f"{name}: a body stops {gaps.max():.0f} cm before it"
        checked += 1
    assert checked > 40


def test_nobody_comes_into_the_middle_of_a_large_group(told):
    """The player's body, 42 cm in radius, walked over places 10 cm apart from outside inward. THE TRAIN STANDS OPEN on one side, 2.6 m wide, and one sees it: whatever closed it
    would stop a body more than 60 cm before the next thing, so there he comes in, and out again the same way."""
    middles = np.arange(-550.0, 551.0, 10.0)
    x, y = np.meshgrid(middles, middles, indexing="ij")
    asked = 0
    for name, one in told.items():
        if one["cells"] != [2, 2]:
            continue
        room = np.full(x.shape, 1e9)
        for bx, by, half_x, half_y, yaw, _ in one["boxes"]:
            a = np.radians(yaw)
            u, v = abs((x - bx) * np.cos(a) + (y - by) * np.sin(a)) - half_x, abs((y - by) * np.cos(a) - (x - bx) * np.sin(a)) - half_y
            room = np.minimum(room, np.hypot(np.maximum(u, 0), np.maximum(v, 0)))
        free = room > 42
        come, edge = {(0, 0)}, [(0, 0)]
        while edge:
            i, j = edge.pop()
            for near in ((i + 1, j), (i - 1, j), (i, j + 1), (i, j - 1)):
                if near not in come and 0 <= min(near) and max(near) < len(middles) and free[near]:
                    come.add(near)
                    edge.append(near)
        nearest = min(np.hypot(middles[i], middles[j]) for i, j in come)
        assert nearest > (35 if name == "large_train" else 75), f"{name}: somebody comes to {nearest:.0f} cm of its middle"
        shut_in = int(free.sum()) - len(come)
        assert shut_in < 20, f"{name}: {shut_in} places inside it where a body has room and no way out"
        asked += 1
    assert asked == 6


def test_every_face_keeps_to_one_panel_of_its_picture(out, made):
    panels = {0: importlib.import_module("war_piece_set").PANELS, 1: importlib.import_module("war_piece_iron_set").PANELS, 2: importlib.import_module("war_piece_camp_set").PANELS}
    for name, piece in made.items():
        if out.kind_of(name) in ("FarEnd", "Fire"):
            continue
        laid, slots = piece.all()[4], piece.slots()
        low, high, inside = laid.min(1), laid.max(1), np.zeros(len(laid), bool)
        for slot, held in panels.items():
            for p in held.values():
                inside |= (slots == slot) & (low >= (p.left - 4.81, p.low - 4.81)).all(1) & (high <= (p.left + p.wide + 4.81, p.low + p.high + 4.81)).all(1)
        assert np.all(inside), f"{name}: {np.count_nonzero(~inside)} of {len(inside)} faces leave their panel and would show another material"


def test_a_fire_burns_over_what_glows(out, made, told):
    """Each place of a fire lies within what the piece draws, and its flames are a row of the table."""
    burning = {name for name, one in told.items() if one["fires"]}
    assert {"fire_basket", "group_barrels", "group_smithy", "group_kitchen", "large_smithy", "large_kitchen", "large_train", "large_tent_ridge", "far_end"} <= burning
    for name in burning:
        for x, y, z, wide, high, flames in told[name]["fires"]:
            assert out.kind_of(flames) == "Fire"
            assert all(a - 1 < v < b + 1 for v, a, b in zip((x, y, z), told[name]["low"], told[name]["high"], strict=True)), name
            if name != "far_end":
                assert 50 <= 62 * high <= 90 and wide * 38 <= 90, f"{name}: a flame {62 * high:.0f} cm high, {38 * wide:.0f} wide"
    assert len([one for one in told["far_end"]["fires"] if one[5] == "far_fire"]) == 5


def test_the_balls_warmer_panel_is_the_ball_s():
    panel = (sys.path.insert(0, str(MODELS)), importlib.import_module("war_piece_set").PANELS["ball"])[1]
    sys.path.remove(str(MODELS))
    left, low, wide, high = (float(v) for v in re.search(r"^BALL, WARMER = \(([^)]*)\)", GENERATOR.read_text(encoding="utf-8"), re.M).group(1).split(","))
    assert (left, low, wide, high) == pytest.approx((panel.left, panel.low, panel.wide, panel.high))


def test_every_slot_of_a_model_has_a_look_and_every_look_is_worn(told):
    looks = set(re.findall(r'^    "(\w+)": \("(?:Piece|Far|Flame|FireSmoke)"', GENERATOR.read_text(encoding="utf-8"), re.M))
    assert looks == {slot for one in told.values() for slot in one["slots"]}


def test_the_game_asks_for_what_the_importer_makes():
    text = GENERATOR.read_text(encoding="utf-8")
    here = re.search(r'^HERE = "([^"]+)"', text, re.M).group(1)
    assert f"{here}/SM_War_%s" in (DUNGEON / "CataclysmFieldPieces.cpp").read_text(encoding="utf-8")
    assert 'f"SM_War_{name}"' in text
    assert '"used_with_instanced_static_meshes": True' in text
    # ONLY THE FIRES are seen through.
    assert text.count("BLEND_TRANSLUCENT") == 1


def test_the_film_shows_every_piece_and_the_runner_reads_it(out, runner):
    shown = runner.scenes()
    assert len(shown) == FILM.read_text(encoding="utf-8").count("EStage::Yard, FVector2D") + FILM.read_text(encoding="utf-8").count("EStage::Trench, FVector2D") + 1
    pieces = {piece[0] for scene in shown.values() for piece in scene["pieces"]}
    assert pieces == set(out.CATALOGUE) - {"fire", "far_fire", "street_fire"}
    assert set(runner.DRAWN) | set(runner.APPROVED) <= set(shown)
    filmed = re.search(r"Filmed\[\] = \{([^}]*)\}", FILM.read_text(encoding="utf-8")).group(1)
    assert set(re.findall(r'TEXT\("(\w+)"\)', filmed)) <= set(shown)
    assert set(runner.measures()) == set(out.CATALOGUE)


def test_the_runner_finds_a_place_on_the_picture(runner):
    """What the camera looks at is the picture's middle; what is farther away is higher on it, what is to the right is to the right."""
    scene = {"focus": (0, 0, 90), "camera": 800.0}
    assert runner.on_the_screen(scene, 0, 0, 90) == pytest.approx((1280, 720))
    (right, _), (_, up) = runner.on_the_screen(scene, 0, 100, 90), runner.on_the_screen(scene, 100, 0, 90)
    assert right == pytest.approx(1440) and up < 720


@pytest.mark.parametrize("name", ["T_War_wood_colour", "T_War_iron_orm", "T_War_camp_normal", "T_War_far_colour", "M_War_Piece", "M_War_Far", "M_War_Flame", "M_War_FireSmoke", "MI_War_iron", "SM_War_fire", "SM_War_group_smithy"])
def test_what_the_importer_made_is_there_or_still_to_be_made(name):
    folder = ROOT / "game" / "Content" / "Models" / "WarField" / "Pieces"
    if not folder.is_dir():
        pytest.skip(f"{folder} is not there: the pieces were not imported yet")
    file = folder / f"{name}.uasset"
    assert file.is_file()
    head = file.read_bytes()[:8]
    if head.startswith(b"version"):
        pytest.skip(f"{file} is a pointer of Git LFS here")
    assert head[:4] == b"\xc1\x83\x2a\x9e"
