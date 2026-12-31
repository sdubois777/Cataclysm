"""Death's village: from formula to picture. The small sheet's surfaces as pictures that come again, its forms as files for the game,
and one list of where everything stands, so that the SAME small scene can be laid out in the game beside the sheet.

    python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --python tools/models/village_small_bake.py -- <folder> [only=pictures|models]

Into `<folder>`:
- `<surface>_colour.png`, `_slopes.png` (red to the right, green up), `_rough_height.png` (red roughness, green height) of every
  surface in `SURFACES`, each drawn flat by its formula in `village_small_sheet.py` and made to come again;
- `straw_colour.png`: five to nine thin bent blades on one card, with what is not blade left open;
- `rut_slopes.png`, `rut_masks.png` (red: the rut's dark bottom; green: ice on water that stood in a rut; blue: how much is road): a strip of 4 x 8 m of road
  at 256 points a metre that comes again along its length. The player's screen shows 160 points a metre;
- `<model>.fbx`: every form of the small scene where it stands in its row, and three trees and three tufts for the village itself;
- `mark_x.fbx`, `mark_y.fbx`, `mark_z.fbx`: a small box 10 m along each of the drawing's directions, from which the game's side
  reads how a file is turned when it is brought in, and stops when that is not what it expects;
- `torn.png`: where frost lies first (8 m, comes again);
- `small_scene.json`: the pictures' sizes, each model's look and triangles, and what every row holds.
Nothing bought is read. The pictures and files are made again from this script and are not committed.
"""

from __future__ import annotations

import json
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import village_small_sheet as sheet  # noqa: E402

#: surface: how it is made, its size in cm, its points. 512 points a metre, the floor's two 683.
SURFACES = {
    "grass": (lambda: sheet.ground_look("drawn_grass", 0.0), (300, 300), (2048, 2048)),
    "frosted": (lambda: sheet.ground_look("drawn_frosted", 1.0), (300, 300), (2048, 2048)),
    "bare": (lambda: sheet.ground_look("drawn_bare", 0.0, bare=True), (200, 200), (1024, 1024)),
    "bark": (lambda: sheet.bark_look(False, False), (200, 200), (1024, 1024)),
    "old_wood": (lambda: sheet.wood_look(False), (200, 200), (1024, 1024)),
    "ice": (sheet.ice_look, (100, 100), (512, 512)),
}
#: The strip of road: its size in cm and its points.
RUT = ((400, 800), (1024, 2048))
#: What a look is in the game, for the looks that are one colour: low, high (by a point's own tone), roughness.
PLAIN = {"twig": ((0.030, 0.026, 0.023), (0.075, 0.066, 0.058), 0.9), "stone": ((0.045, 0.042, 0.040), (0.150, 0.142, 0.132), 0.85),
         "shaving": ((0.46, 0.34, 0.20), (0.74, 0.60, 0.40), 0.7), "iron": ((0.016, 0.014, 0.013), (0.060, 0.045, 0.036), 0.6),
         "wax": ((0.42, 0.38, 0.28), (0.52, 0.47, 0.36), 0.5)}
TUFTS = {"small": 16.0, "medium": 24.0, "large": 33.0}


def straw_card(points=(256, 512), seed=5):
    """One card of a tuft: seven thin blades that fan out of its foot and bend over at the tip. (high, wide, 4), the foot in row 0."""
    wide, high = points
    rng = np.random.default_rng(seed)
    v, u = np.meshgrid((np.arange(high) + 0.5) / high, (np.arange(wide) + 0.5) / wide, indexing="ij")
    # WHAT IS NOT BLADE has the straw's colour too, so that no dark seam shows where the game thins the picture out.
    colour, cover = np.broadcast_to(np.array(sheet.STRAW_PALE) * 0.9, (high, wide, 3)).copy(), np.zeros((high, wide))
    blades = 7
    for blade in rng.permutation(blades):
        root = 0.5 + rng.uniform(-0.10, 0.10)
        lean = (blade - (blades - 1) / 2) / (blades - 1) * 0.78 + rng.uniform(-0.04, 0.04)
        long, bend, thick = rng.uniform(0.72, 0.98), rng.uniform(0.04, 0.16) * np.sign(lean if lean else 1), rng.uniform(0.028, 0.055)
        own = np.zeros((high, wide))
        for t in np.linspace(0, 1, 140):
            at_u, at_v = root + lean * t + bend * t * t * t, long * (t - 0.22 * t * t * t)
            half = thick / 2 * (1 - t) ** 0.55 + 0.004
            # A point is twice as high as it is wide on the card (14 x 28 cm), so across counts double.
            far = np.hypot(u - at_u, (v - at_v) * 2.0)
            own = np.maximum(own, np.clip((half - far) * wide + 0.5, 0, 1))
        shade = rng.uniform(0.82, 1.0)
        # ITS FOOT IS SHADED only in the lowest third; above that it is the pale straw of the floor's blades.
        tone = np.clip(v / 0.33, 0, 1) ** 0.7
        mine = (np.array(sheet.STRAW_DARK)[None, None] * (1 - tone[..., None]) + np.array(sheet.STRAW_PALE)[None, None] * tone[..., None]) * shade * 1.12
        colour = colour * (1 - own[..., None]) + mine * own[..., None]
        cover = np.maximum(cover, own)
    return np.concatenate((colour, cover[..., None]), -1)


#: Where water stood in the right rut, in cm along the road from the strip's middle, and how high it stood over the level ground
ICE, WATER = ((-205.0, -95.0), (40.0, 100.0)), -1.6
#: The road's height is smoothed over so many cm
ROUNDED = 1.2


def rut_strip():
    """The road's ruts and shoulders as a height in cm that comes again along the road, with rounded clods in groups along the
    ruts' shoulders and few between them; and its three masks: the ruts' dark bottoms, how much is road, and the ice."""
    import village_surfaces as surfaces

    (wide_cm, long_cm), (wide, long) = RUT
    rng = np.random.default_rng(12)

    def chance(lumps, seed):
        return surfaces.again(long, lumps, seed)[:, :wide]

    step = wide_cm / wide
    y, x = np.meshgrid((np.arange(long) + 0.5) * long_cm / long, (np.arange(wide) + 0.5) * step - wide_cm / 2, indexing="ij")
    turn = 2 * np.pi * y / long_cm
    high = 0.6 * chance(18, 1) + 0.25 * chance(90, 2)
    is_road = np.clip((150 - np.abs(x + 8 * np.sin(2 * turn))) / 45, 0, 1)
    wobble = 6 * np.sin(3 * turn + 1) + 3 * np.sin(7 * turn)
    dark, ruts = np.zeros(x.shape), ((-66, 5.0, 8.5), (64, 5.6, 9.0), (-47, 2.4, 7.0), (84, 2.2, 7.0))
    for k, (middle, deep, broad) in enumerate(ruts):
        d = np.abs(x - middle - wobble * (1.0 if deep > 3 else 0.55))
        bottom = np.clip(1 - (d / broad) ** 3, 0, 1)
        high -= deep * (0.8 + 0.2 * chance(13, 5 + k)) * bottom
        # THE SHOULDER the wheel pressed up beside it.
        high += 1.3 * np.exp(-(((d - broad - 3.5) / 3.2) ** 2))
        dark = np.maximum(dark, bottom * (0.75 if deep > 3 else 0.4))
    # CLODS: each a rounded lump 0.5 to 3 cm high. Nine in ten lie in groups on a rut's shoulder, the rest between the ruts.
    lumps = np.zeros(x.shape)
    groups = [(ruts[int(rng.integers(0, 2))], rng.choice((-1.0, 1.0)), rng.uniform(0, long_cm)) for _ in range(26)]
    for _ in range(150):
        if rng.random() < 0.9:
            (middle, _, broad), side, along = groups[int(rng.integers(len(groups)))]
            at_y = (along + rng.normal(0, 14)) % long_cm
            at_x = middle + np.interp(at_y, y[:, 0], wobble[:, 0]) + side * (broad + rng.uniform(2.0, 13.0))
        else:
            at_x, at_y = rng.uniform(-140, 140), rng.uniform(0, long_cm)
        tall = float(np.clip(rng.lognormal(0.25, 0.5), 0.5, 3.0))
        across, back, turned = max(1.8, tall * rng.uniform(1.2, 2.2)), rng.uniform(0.6, 1.0), rng.uniform(0, np.pi)
        # AS HIGH AS SAID AFTER THE SMOOTHING BELOW, which lowers a narrow lump more than a broad one.
        tall *= 1 + 2 * ROUNDED * ROUNDED / (across * across * back)
        reach = int(3 * across / step) + 2
        i, j = int(at_y / step), int((at_x + wide_cm / 2) / step)
        rows, cols = np.arange(i - reach, i + reach + 1) % long, np.clip(np.arange(j - reach, j + reach + 1), 0, wide - 1)
        dy, dx = np.meshgrid((np.arange(-reach, reach + 1)) * step, (np.arange(-reach, reach + 1)) * step, indexing="ij")
        u, v = dx * np.cos(turned) + dy * np.sin(turned), (-dx * np.sin(turned) + dy * np.cos(turned)) / back
        # THE HIGHER OF TWO THAT TOUCH, not their sum: a group stays as high as its highest clod.
        lumps[np.ix_(rows, cols)] = np.maximum(lumps[np.ix_(rows, cols)], tall * np.exp(-(u * u + v * v) / (across * across)))
    high += lumps
    ky, kx = np.meshgrid(np.fft.fftfreq(long, step), np.fft.fftfreq(wide, step), indexing="ij")

    def smoothed(field, cm):
        return np.real(np.fft.ifft2(np.fft.fft2(field) * np.exp(-2 * (np.pi * cm) ** 2 * (kx * kx + ky * ky))))

    # ROUNDED: the height is smoothed before its slopes are made, so no lump has a flat top or a hard edge.
    high = smoothed(high, ROUNDED)
    # ICE on the water that stood in the deeper right rut. ITS OUTLINE IS THE WATER'S: the line on which the ground is as high as
    # the water, which sinks away towards a puddle's two ends. Over its last 4 cm the ice thins out to nothing, so no line stands
    # round it; its top is level from side to side and sinks gently towards those ends.
    ice, along = np.zeros(x.shape), y - long_cm / 2
    for low, top in ICE:
        full = np.clip(np.minimum(along - low, top - along) / 30.0, 0, 1)
        level = WATER - 5.0 * (1 - full * full * (3 - 2 * full))
        stood = ((high < level) & (np.abs(x - 64 - wobble) < 14) & (full > 0)).astype(float)
        much = np.clip((smoothed(stood, 3.0) - 0.5) / 0.45, 0, 1)
        much = much * much * (3 - 2 * much)
        high = high * (1 - much) + level * much
        ice = np.maximum(ice, much)
    # LEVEL AT ITS TWO SIDES, where it meets the floor.
    high *= np.clip((wide_cm / 2 - np.abs(x)) / 18, 0, 1)
    return high, dark, is_road, ice


def pictures(folder):
    import blender_kit as kit
    import bpy
    import village_bake as bake
    import village_surfaces as surfaces

    kit.fresh_scene()
    kit.use_graphics_card(4)
    told = {}
    for name, (make, size, points) in SURFACES.items():
        colour, rough, slopes = bake.flat(make(), size, points, {})
        colour, rough, slopes = surfaces.seamless(colour), surfaces.seamless(rough), surfaces.seamless(slopes, True)
        height = surfaces.height_of(slopes, size[0] / points[0])
        low, high = float(height.min()), float(height.max())
        bake.write(folder / f"{name}_colour.png", colour, colour=True)
        bake.write(folder / f"{name}_slopes.png", slopes)
        bake.write(folder / f"{name}_rough_height.png", rough, (height - low) / max(high - low, 1e-6))
        seen = np.where(colour <= 0.0031308, 12.92 * colour, 1.055 * np.clip(colour, 0, 1) ** (1 / 2.4) - 0.055).mean((0, 1)) * 255
        told[name] = {"size_cm": size, "points": points, "height_cm": [round(low, 3), round(high, 3)], "a_metre": round(points[0] / size[0] * 100)}
        print(f"PICTURE {name}: {points[0]} x {points[1]} points, {points[0] / size[0] * 100:.0f} a metre; its colour's middle on a screen ({seen[0]:.0f}, {seen[1]:.0f}, {seen[2]:.0f})")
    card = straw_card()
    card[..., :3] = np.where(card[..., :3] <= 0.0031308, 12.92 * card[..., :3], 1.055 * card[..., :3] ** (1 / 2.4) - 0.055)
    image = bpy.data.images.new("straw", card.shape[1], card.shape[0], alpha=True)
    image.pixels.foreach_set(card.astype(np.float32).ravel())
    image.filepath_raw, image.file_format = str(folder / "straw_colour.png"), "PNG"
    image.save()
    told["straw"] = {"size_cm": (14, 28), "points": card.shape[1::-1], "a_metre": round(card.shape[1] / 14 * 100)}
    print(f"PICTURE straw: {card.shape[1]} x {card.shape[0]} points, {100 * (card[..., 3] > 0.5).mean():.0f}% of the card is blade")
    high, dark, is_road, ice = rut_strip()
    step = RUT[0][0] / RUT[1][0]
    low, top = float(high.min()), float(high.max())
    bake.write(folder / "rut_slopes.png", surfaces.slopes_of(high, step))
    bake.write(folder / "rut_masks.png", dark, ice, is_road)
    told["rut"] = {"size_cm": RUT[0], "points": RUT[1], "height_cm": [round(low, 3), round(top, 3)], "a_metre": round(RUT[1][0] / RUT[0][0] * 100)}
    torn = (1.3 * (0.5 + 0.5 * surfaces.clouds(512, 7, 31, 5, 0.62)) + 0.35 * (0.5 + 0.5 * surfaces.clouds(512, 61, 32, 4))) / 1.65
    bake.write(folder / "torn.png", torn)
    told["torn"] = {"size_cm": (800, 800), "points": (512, 512), "a_metre": 64}
    print(f"PICTURE rut: {RUT[1][0]} x {RUT[1][1]} points, {RUT[1][0] / RUT[0][0] * 100:.0f} a metre, height {low:+.1f} to {top:+.1f} cm")
    return told


def models(folder):
    """Every form of the small scene where it stands in its row, each a file; and what each row holds."""
    import blender_kit as kit
    import bpy

    rng = np.random.default_rng(41)
    made, rows = {}, {}

    def kept(name, heap, look, colour=("tone", "white"), sharp=0.0, up=False):
        kit.fresh_scene()
        thing = heap.mesh(name, None, sharp, colour=colour)
        if up:
            # A TUFT IS LIT AS THE FLOOR UNDER IT: its points look up.
            thing.data.normals_split_custom_set_from_vertices([(0.0, 0.0, 1.0)] * len(thing.data.vertices))
        thing.select_set(True)
        bpy.ops.export_scene.fbx(filepath=str(folder / f"{name}.fbx"), use_selection=True, object_types={"MESH"}, bake_anim=False, mesh_smooth_type="EDGE",
                                 axis_forward="-Z", axis_up="Y", colors_type="LINEAR")
        faces = thing.data.polygons
        made[name] = {"look": look, "triangles": int(sum(len(f.vertices) - 2 for f in faces))}

    def row(name, holds, frost, large, person, more=None):
        eye, to, wide = large
        rows[name] = {"models": holds, "frost": frost, "large": {"eye": eye, "at": to, "wide": wide}, "person": person} | (more or {})

    def tufts(name, places, share, white):
        sizes = rng.choice(list(TUFTS.values()), len(places), p=share)
        kept(name, sheet.tuft_cards(rng, places, sizes, np.broadcast_to(white, (len(places),))), "card", up=True)

    # WHAT THE VILLAGE ITSELF TAKES: three trees, three tufts, each at its own middle.
    for letter, seed in (("a", 7), ("b", 8), ("c", 9)):
        bark, twigs = sheet.tree(np.random.default_rng(seed))
        kept(f"tree_{letter}_bark", bark, "bark")
        kept(f"tree_{letter}_twigs", twigs, "twig")
        print(f"TREE {letter}: {made[f'tree_{letter}_bark']['triangles'] + made[f'tree_{letter}_twigs']['triangles']:,} triangles")
    for size, high in TUFTS.items():
        kept(f"tuft_{size}", sheet.tuft_cards(np.random.default_rng(int(high)), [(0.0, 0.0, 0.0)], [high], [1.0]), "card", up=True)
    floor = sheet.Heap()
    floor.add([(-800, -800, 0), (800, -800, 0), (800, 800, 0), (-800, 800, 0)], [(0, 1, 2, 3)], np.array(((0, 0), (1, 0), (1, 1), (0, 1.0))))
    kept("floor", floor, "floor", ())

    places = sheet.scattered(rng, 70, (-330, -330), (330, 330), lambda a, b: np.hypot(a, b) > 45)
    tufts("row_tree_tufts", places, (0.45, 0.35, 0.2), 0.6)
    row("tree", ["tree_a_bark", "tree_a_twigs", "row_tree_tufts"], 0.5, ((-240, -520, 300), (10, 0, 135), 62.0), (150, -60, 0))

    places = sheet.scattered(rng, 260, (-330, -260), (330, 260))
    places = np.concatenate((places, np.array((70.0, 35.0, 0.0)) + np.concatenate((rng.normal(0, 1, (46, 2)) * 26, np.zeros((46, 1))), 1)))
    places = places[np.hypot(places[:, 0] - 70, places[:, 1] - 35) > 15]
    tufts("row_grass_tufts", places, (0.45, 0.35, 0.2), np.clip((places[:, 0] + 170) / 340, 0, 1) * 0.95)
    kept("row_grass_stone", sheet.stones(rng, [(70.0, 35.0, 3.0)], [17.0]), "stone")
    row("grass", ["row_grass_tufts", "row_grass_stone"], "x", ((0, -215, 185), (0, 5, 5), 58.0), (-190, 40, 0))

    # THE ROAD: a level strip that carries the picture of its ruts; stones along the ruts. Its ice is drawn by its material.
    strip = sheet.Heap()
    (wide_cm, long_cm), _ = RUT
    strip.add([(-wide_cm / 2, -long_cm / 2, 0.4), (wide_cm / 2, -long_cm / 2, 0.4), (wide_cm / 2, long_cm / 2, 0.4), (-wide_cm / 2, long_cm / 2, 0.4)], [(0, 1, 2, 3)],
              np.array(((0, 0), (1, 0), (1, 1), (0, 1.0))))
    kept("row_road_strip", strip, "road", ())
    def beside_a_rut(a, b):
        return min(abs(abs(a - 64) - 15), abs(abs(a + 66) - 15)) < 7 or 140 < abs(a) < 165

    # STONES: a third as many as the first run had, of many sizes, most of them small.
    places = sheet.scattered(rng, 36, (-195, -390), (195, 390), beside_a_rut)
    places[:, 2] = 0.3
    kept("row_road_stones", sheet.stones(rng, places, np.clip(rng.lognormal(0.5, 0.5, len(places)), 0.8, 5.0)), "stone")
    places = sheet.scattered(rng, 60, (-320, -390), (320, 390), lambda a, b: abs(a) > 150)
    tufts("row_road_tufts", places, (0.6, 0.3, 0.1), 0.4)
    row("road", ["row_road_strip", "row_road_stones", "row_road_tufts"], 0.42, ((-25, -235, 200), (10, -40, 0), 62.0), (-5, 150, 0))

    # THE LANTERN: its parts as the sheet builds them.
    kit.fresh_scene()
    sheet.lantern(0.0, None, None, None, None)
    for thing in [o for o in bpy.data.objects if o.type == "MESH"]:
        for other in bpy.data.objects:
            other.select_set(other == thing)
        bpy.ops.export_scene.fbx(filepath=str(folder / f"{thing.name}.fbx"), use_selection=True, object_types={"MESH"}, bake_anim=False, mesh_smooth_type="EDGE",
                                 axis_forward="-Z", axis_up="Y", colors_type="LINEAR")
        made[thing.name] = {"look": {"lantern_iron": "iron", "lantern_ring": "iron", "lantern_horn": "horn", "lantern_wax": "wax", "lantern_flame": "flame"}[thing.name],
                            "triangles": int(sum(len(f.vertices) - 2 for f in thing.data.polygons))}
    places = sheet.scattered(rng, 90, (-320, -320), (320, 320), lambda a, b: np.hypot(a, b) > 22)
    tufts("row_lantern_tufts", places, (0.45, 0.35, 0.2), 0.3)
    row("lantern", ["lantern_iron", "lantern_ring", "lantern_horn", "lantern_wax", "lantern_flame", "row_lantern_tufts"], 0.3, ((35, -150, 105), (0, 0, 17), 52.0), (150, 30, 0),
        {"lamp": (0.0, 0.0, 14.5)})

    boards = sheet.Heap()
    for place, turn in (((-25, 0, 2.9), 0.20), ((2, 14, 3.0), 0.05), ((26, -8, 6.0), -0.16), ((70, 30, 14.0), 1.15), ((-70, 60, 2.9), -0.6)):
        corners, faces = sheet.board(rng, rng.uniform(170, 240), rng.uniform(15, 21), 2.6)
        # ITS UNFOLDING IN METRES, taken before it is turned: the grain runs along the board and is not stretched.
        unfolded = corners[:, :2] / 100.0 + rng.uniform(0, 2, 2)
        c, s = np.cos(turn), np.sin(turn)
        boards.add(corners @ np.array(((c, s, 0), (-s, c, 0), (0, 0, 1))) + place, faces, unfolded, tone=rng.uniform(0.3, 0.7))
    kept("row_board_boards", boards, "old_wood", sharp=40.0)
    places = np.array((-70.0, -60.0, 0.0)) + np.concatenate((rng.normal(0, 1, (90, 2)) * (30, 20), np.zeros((90, 1))), 1)
    kept("row_board_shavings", sheet.shavings(rng, places), "shaving")
    places = sheet.scattered(rng, 70, (-320, -320), (320, 320), lambda a, b: abs(a) > 95 or abs(b) > 135)
    tufts("row_board_tufts", places, (0.45, 0.35, 0.2), 0.45)
    row("board", ["row_board_boards", "row_board_shavings", "row_board_tufts"], 0.45, ((-20, -225, 180), (-15, -10, 4), 60.0), (165, -30, 0))

    # HOW THE GAME TURNS A FILE is read from these three: a small box 10 m along each of the drawing's directions.
    for k, letter in enumerate("xyz"):
        heap, middle = sheet.Heap(), 1000.0 * np.eye(3)[k]
        c = np.array([(a, b, d) for a in (-1, 1) for b in (-1, 1) for d in (-1, 1)], float) + middle
        heap.add(c, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)])
        kept(f"mark_{letter}", heap, "mark", ())
    return made, rows


def main():
    given = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(given[0])
    folder.mkdir(parents=True, exist_ok=True)
    options = dict(x.split("=", 1) for x in given[1:])
    record = folder / "small_scene.json"
    told = json.loads(record.read_text()) if record.exists() else {}
    if options.get("only", "pictures") == "pictures" or "only" not in options:
        told["pictures"] = pictures(folder)
    if options.get("only", "models") == "models" or "only" not in options:
        told["models"], told["rows"] = models(folder)
    told |= {"plain": PLAIN, "bars": sheet.BARS, "frost": sheet.FROST, "moon": sheet.MOON, "game_camera": {"away_cm": 800.0, "down_degrees": 60.0, "wide_degrees": 90.0, "before_the_tree_cm": 230.0}, "part": sheet.PART, "screen": sheet.SCREEN, "large": sheet.LARGE, "floor_cm": 1600.0,
             "aims": {"lit dry grass": (78, 72, 62), "earth": (66, 62, 57), "lit frost": (92, 96, 100)}}
    record.write_text(json.dumps(told, indent=1))
    print("WRITTEN", record)


if __name__ == "__main__":
    main()
