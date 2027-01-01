"""The chapel's pieces, the black arms and what they leave: each alone, then set together in the approved pictures 3 and 1.

    blender --background --factory-startup --python void_piece_2_sheet.py -- <folder> tiles [name ...]
    blender --background --factory-startup --python void_piece_2_sheet.py -- <folder> chapel|street [wide=1900] [samples=96]
    python void_piece_2_sheet.py <folder> <sheet.jpg>

`<folder>` holds `chapel_*.png` and `living_*.png`, the folder `house` beside it the houses' pictures.
"""

from __future__ import annotations

import json
import pathlib
import sys
from types import SimpleNamespace

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import void_piece_chapel as chapel  # noqa: E402
import void_piece_living as living  # noqa: E402

SIZE = living.taking.atlas.SIZE
#: What stands on one cell: seen from nearer than the walls.
NEAR = ("drum_1", "drum_2", "column_broken_1", "column_broken_2", "sac_1", "sac_2", "sac_3", "slime_1", "slime_2", "growth_ground_4", "tomb_1", "tomb_2", "altar", "door_steps", "wall_knee_1", "wall_knee_2", "corner_low", "door_low")


def wears(folder, name, violet=None, haze=None):
    """One set of pictures as the game's material reads it. `violet`: its blue channel glows."""
    import blender_kit as kit
    import void_town_looks as looks

    n = kit.Nodes(name)

    def image(what, colour=False):
        node = n.tree.nodes.new("ShaderNodeTexImage")
        node.image = kit.bpy.data.images.load(str(folder / f"{name}_{what}.png"))
        if not colour:
            node.image.colorspace_settings.name = "Non-Color"
        return node.outputs[0]

    split = n.tree.nodes.new("ShaderNodeSeparateColor")
    n.put(split.inputs[0], image("orm"))
    bend = n.tree.nodes.new("ShaderNodeNormalMap")
    n.put(bend.inputs["Color"], image("normal"))
    dark = n.math("MULTIPLY", n.math("MULTIPLY", n.layer("tone"), 2.0), n.math("ADD", 0.65, n.math("MULTIPLY", split.outputs[0], 0.35)))
    shade = n.tree.nodes.new("ShaderNodeVectorMath")
    shade.operation = "SCALE"
    n.put(shade.inputs[0], image("colour", True))
    n.put(shade.inputs["Scale"], dark)
    n.set(Base_Color=shade.outputs[0], Roughness=split.outputs[1], Normal=bend.outputs[0], Specular_IOR_Level=0.62 if violet else 0.38)
    if violet:
        # THE EYES ARE PALER than what shines through skin.
        n.set(Emission_Color=n.mix(looks.VIOLET, (0.62, 0.40, 1.0), n.fit(split.outputs[2], 0.12, 0.45)), Emission_Strength=split.outputs[2])
    return haze(n.material) if haze else looks.mist(n.material, edges=1.0 if violet else 0.12)


def looks_end(folder):
    """The arms that reach the city stand in thinner haze, as in the approved picture."""
    import void_town_looks as looks

    return wears(folder, "living", True, lambda m: looks.mist(m, 9000, 200, 0.42, 0.6, 0.25))


class Maker:
    """Makes each piece once and sets it down as often as it is wanted."""

    def __init__(self, folder):
        import void_piece_house_sheet as one

        self.folder = folder
        self.looks = {"city": looks_end(folder), "chapel": wears(folder, "chapel"), "living": wears(folder, "living", True), "house": one.wears(folder.parent / "house")}
        self.made, self.told = {}, {}

    def mesh(self, name, given=None):
        import void_piece_houses as houses
        import void_town as town

        if name not in self.made:
            kind = "house" if name in houses.CATALOGUE or name in chapel.OF_HOUSES else "city" if name in living.CITY else "living" if name in living.CATALOGUE or given else "chapel"
            corners, faces, tone, laid, *_ = given or (houses.piece(name) if name in houses.CATALOGUE else living.piece(name) if kind in ("living", "city") else chapel.piece(name))
            sharp = 0 if kind in ("living", "city") else 70.0
            thing = town.fast_mesh(name, corners, faces, self.looks[kind], sharp, tone=tone, void=np.zeros(len(corners)))
            if len(thing.data.polygons) != len(faces):
                raise RuntimeError(f"{name}: Blender kept {len(thing.data.polygons)} of {len(faces)} faces")
            thing.data.uv_layers.new(name="UVMap").uv.foreach_set("vector", (laid / SIZE).astype(np.float32).ravel())
            thing.hide_render = True
            self.made[name], self.told[name] = thing.data, 2 * len(faces)
        return self.made[name]

    def put(self, name, at, degrees=0.0, scale=(1, 1, 1), given=None):
        import blender_kit as kit

        new = kit.bpy.data.objects.new(name, self.mesh(name, given))
        at = (*at, 0.0) if len(at) == 2 else at
        new.matrix_world = kit.Matrix.Translation([float(v) for v in at]) @ kit.Matrix.Rotation(np.radians(degrees), 4, "Z") @ kit.Matrix.Diagonal((*scale, 1))
        kit.bpy.context.scene.collection.objects.link(new)
        return new


def start(samples):
    import blender_kit as kit

    kit.fresh_scene()
    kit.use_graphics_card(samples)
    kit.bpy.context.scene.render.threads_mode, kit.bpy.context.scene.render.threads = "FIXED", 4
    return kit


def states(name="arm_stand_2"):
    """The eye at an arm's end: open, half shut and looking aside, shut; by the numbers in the corners alone."""
    made = living.piece(name)
    return [living.moved(made, *how) for how in ((1.0,), (0.45, (0.15, 0.5)), (0.0,))]


def framed(things, at, distance, size, wide=68.0):
    """Where the game's camera looks and from how far, so that all of `things` above the ground is in the picture, a little lower than its name."""
    p = []
    for thing in things:
        corners = np.empty(len(thing.data.vertices) * 3, np.float32)
        thing.data.vertices.foreach_get("co", corners)
        m = np.array(thing.matrix_world)
        p.append(corners.reshape(-1, 3) @ m[:3, :3].T + m[:3, 3])
    p = np.vstack(p)
    p = p[p[:, 2] > -5]
    up, back = np.array((0, np.sin(np.pi / 3), 0.5)), np.array((0, -0.5, np.sin(np.pi / 3)))
    at, half = np.array(at, float), np.tan(np.radians(wide / 2))
    for _ in range(400):
        q = p - at
        far = distance - q @ back
        sides = [v / (far * half) for v in (q[:, 0], q @ up * size[0] / size[1])]
        x, y = ((v.min(), v.max()) for v in sides)
        if (far > 20).all() and x[0] > -0.94 and x[1] < 0.94 and y[0] > -0.94 and y[1] < 0.80:
            break
        at += (np.array((1, 0, 0)) * sum(x) / 2 + up * ((sum(y) + 0.14) / 2)) * distance * half * 0.3
        distance *= 1.01
    return at, distance


def tiles(folder, only=(), samples=48):
    kit = start(samples)
    import void_town as town
    import void_town_looks as looks

    bpy, maker, all_looks = kit.bpy, Maker(folder), looks.all_looks()
    before = set(bpy.data.objects)
    town.wanderer((0, 0), 2.6, all_looks, False)
    figure = set(bpy.data.objects) - before
    dark = kit.Nodes("below")
    dark.set(Base_Color=(0, 0, 0), Emission_Color=(0.05, 0.018, 0.20), Emission_Strength=0.05)

    def level(x, y0, y1, z=0.0, look=None, wide=1999):
        c = np.array([(x - wide, y0, z), (x + wide, y0, z), (x + wide, y1, z), (x - wide, y1, z)], float)
        town.fast_mesh("level", c, [(0, 1, 2, 3)], look or all_looks["earth"], 0, tone=np.full(4, 0.5), void=np.zeros(4))

    shots = []
    names = [*chapel.CATALOGUE, *(n for n in living.CATALOGUE if n not in living.CITY), "eye_1", "eye_2", "eye_3"]
    for k, name in enumerate(names):
        if only and name not in only:
            continue
        x, mid, beside = k * 4000.0, (-25, -25, 50), (-165, -60)
        distance = (230 if name[:3] in ("sac", "sli", "dru") else 330) if name in NEAR else 420 if name.startswith("growth") else 560
        if name.startswith("eye"):
            number = int(name[-1]) - 1
            maker.put(name, (x, 0), given=states()[number])
            level(x, -1500, 1500, -60)
            shots.append((name, (x + 25, -66, 240), 170, None))
            continue
        if name.startswith("arm"):
            high = "stand" in name
            house = "house" in name
            if house:
                maker.put("house_5" if name == "arm_house_1" else "house_4", (x, 0), 52 if name == "arm_house_1" else -62)
            level(x, -2500, 40 if not house else 700)
            level(x, -3500, 6000, -900, dark.material)
            mid, distance, beside = ((-60 if name == "arm_house_1" else 60, 0, 190), 900, (-470, -330)) if house else ((10, 20, 120 if high else 20), 480, (-190, -110))
        elif name.startswith("growth_wall"):
            maker.put("wall_whole_1", (x, 41.5))
            level(x, -2500, 2500)
            mid, distance, beside = (0, 0, 90), 400, (-215, -60)
        else:
            level(x, -2500, 2500)
            mid = {"column_standing": (0, 0, 200), "rafters": (0, 40, 420)}.get(name, mid if distance < 500 else (0, 0, 190))
            if name == "rafters":
                maker.put("wall_whole_2", (x, 0))
        turned = {"corner_tall": -55, "corner_low": -55, "buttress": -30, "arm_house_1": 52, "arm_house_2": -62}.get(name, -30 if name in chapel.CATALOGUE else 0)
        if name == "buttress":
            turn = np.radians(turned)
            maker.put("wall_whole_1", (x - np.sin(turn) * 38.5, np.cos(turn) * 38.5), turned)
        if name == "rafters":
            turned = 0
        shown = [maker.put(name, (x, 0), turned)]
        for part in figure:
            new = bpy.data.objects.new("figure", part.data)
            new.matrix_world = kit.Matrix.Translation((x + beside[0] * (1 if distance < 600 else 1.35), beside[1] * (1 if distance < 600 else 1.3), 0)) @ part.matrix_world
            bpy.context.scene.collection.objects.link(new)
            shown.append(new)
        shots.append((name, (x + mid[0], mid[1], mid[2]), distance, shown))
    told = folder / "two.json"
    (told).write_text(json.dumps((json.loads(told.read_text()) if told.exists() else {}) | maker.told, indent=1))
    town.light(SimpleNamespace(focus=np.array((0.0, -90000.0))), False)
    for part in figure:
        part.hide_render = True
    for name, at, distance, shown in shots:
        size = (760, 660) if name.startswith("arm") else (640, 470)
        if shown:
            at, distance = framed(shown, at, distance, size)
        kit.game_camera(distance, at)
        bpy.context.scene.camera.data.clip_end = 90000
        bpy.context.scene.camera.data.angle = np.radians(68)
        kit.picture(folder / f"t_{name}.png", size)
        print("PICTURE", name, flush=True)


def turned_to(way):
    """How far a piece is turned so that its front (-y) looks along `way`."""
    return float(np.degrees(np.arctan2(way[1], way[0])) + 90)


def scene(folder, what, wide=1900, samples=96, name=None):
    kit = start(samples)
    import void_piece_atlas  # noqa: F401
    import void_town as town
    import void_town_brood as brood
    import void_town_looks as looks
    import void_town_plan as planning

    bpy, maker = kit.bpy, Maker(folder)
    number, where = (1, "end") if what == "chapel" else (4, "way:0.2")
    plan = planning.make_plan(number)
    focus = town.place_of(plan, where)
    view = town.View(focus)
    materials = looks.all_looks()
    materials["earth_loose"], materials["egg"] = materials["earth"], brood.material()
    materials["flesh_end"], materials["*"] = materials["flesh"], materials["wall"]
    arms = []

    def set_arm(piece, at, degrees):
        """Sets one of the nine down; the ground near it turns black by the same formula as in the pictures."""
        body = living.CATALOGUE[piece]()
        maker.put(piece, at, degrees)
        c, s = np.cos(np.radians(degrees)), np.sin(np.radians(degrees))
        line = body.path @ np.array(((c, s, 0), (-s, c, 0), (0, 0, 1))) + (*at[:2], 0)
        arms.append(planning.Arm(line, body.thick, "end", 1))

    class Ours(town.Town):
        def chapel(self, house):
            """The approved chapel's own places, our pieces on them."""
            kept, self.heaps, found = self.heaps, {}, {"column": [], "drum": []}
            inner = []
            self.column = lambda rng, at, angle, high: (found["column"].append((np.array(at), high)), inner.append(1), town.Town.column(self, rng, at, angle, high), inner.pop())
            self.drum = lambda rng, place, turn, high, **more: (None if inner else found["drum"].append((np.array(place), np.array(turn), high)), town.Town.drum(self, rng, place, turn, high, **more))
            town.Town.chapel(self, house)
            wood = self.heaps.get("wood")
            self.heaps = kept
            if wood is not None:
                self.heaps["wood"] = wood
            hx, hy = house.half
            angle = np.degrees(house.angle)

            def put(piece, u, v, more, hold=True):
                at = house.world(np.array((u, v), float))
                if not hold or self.held(np.r_[at, 0][None], 30)[0]:
                    maker.put(piece, at, angle + more)

            # THE LEFT WALL: its torn length where the approved one goes down, tall ones with a window behind it, low ones before it.
            first = -hy + 1.36 * hy - 330 + 110
            put("wall_torn", -hx, first, -90)
            for k, piece in enumerate(("wall_whole_1", "wall_window", "wall_torn")):
                put(piece, -hx, first + 400 * (k + 1), -90)
            for k, piece in enumerate(("wall_knee_1", "wall_knee_2", "wall_knee_1")):
                put(piece, -hx, first - 400 * (k + 1), -90)
            for v in (first + 210, first + 595):
                put("buttress", -hx - 38, v, -90)
            for v in np.arange(-hy + 200, hy, 400):
                put("wall_knee_2", hx, v, 90)
            for at, high in found["column"]:
                maker.put("column_broken_1" if high > 62 else "column_broken_2", at, angle + 90 * (len(maker.made) % 4))
            for at, turn, high in found["drum"]:
                maker.put("drum_1" if high > 36 else "drum_2", (*at[:2], 0), np.degrees(np.arctan2(turn[1, 2], turn[0, 2])))

        def sacs(self, rng, house, at):
            """The approved clumps, each place with one of our three sacs, a pool of slime under each clump and strings between neighbours."""
            clumps, clump = [], brood.clump
            brood.clump = lambda *given: clumps.append(clump(*given)) or clumps[-1]
            before = set(bpy.data.objects)
            count = town.Town.sacs(self, rng, house, at)
            for thing in set(bpy.data.objects) - before:
                bpy.data.objects.remove(thing)
            brood.clump = clump
            dice = np.random.default_rng(5)
            for spots in clumps:
                for k, (x, y, size) in enumerate(spots):
                    maker.put(f"sac_{1 + int(dice.integers(3))}", (x, y, -3), dice.normal(0, 9), (size * dice.uniform(0.93, 1.07), size, size * dice.uniform(0.9, 1.1)))
                    for (p, q, other) in spots[:k]:
                        gap = np.hypot(p - x, q - y)
                        if gap < 62 * (size + other) * 0.62 and min(size, other) > 0.5:
                            maker.put("slime_2", ((p + x) / 2, (q + y) / 2), np.degrees(np.arctan2(q - y, p - x)), (gap * 0.55 / 90, 0.7, 0.75))
                middle = np.mean([s[:2] for s in spots], 0) if spots else None
                if spots and self.plan.inside(middle[None])[0] > 95:
                    maker.put("slime_1", (*middle, 0), dice.uniform(0, 360), (0.85, 0.85, 1))
            return count

    here = Ours(plan, view, materials)
    if what == "chapel":
        here.end()
        at, size = plan.hole
        plan.arms[:] = [a for a in plan.arms if a.kind != "end"]
        # DOWN TO THE CITY, five as in the approved picture, out of two forms.
        for turn, piece, more in ((0.50, "arm_city_1", 0), (1.45, "arm_city_1", -49), (2.40, "arm_city_2", 0), (3.25, "arm_city_2", -53), (5.78, "arm_city_1", 52)):
            way = np.array((np.cos(turn), np.sin(turn)))
            rim = at + way * size * 1.02
            set_arm(piece, rim, turned_to(way) + more)
            spot = rim + way * 120
            if plan.inside(spot[None])[0] > 90:
                maker.put(("growth_ground_2", "growth_ground_4")[int(turn) % 2], spot, np.degrees(turn))
    else:
        house = plan.houses[5]
        degrees = np.degrees(house.angle)
        maker.put("house_5", house.middle, degrees)
        set_arm("arm_house_1", house.middle, degrees)

        def beside(u, v):
            return house.world(np.array((u, v), float))

        for piece, v, z in (("growth_wall_1", -60, -10), ("growth_wall_2", 190, -4)):
            maker.put(piece, (*beside(-354, v), z), degrees - 90)
        maker.put("growth_wall_3", (*beside(-215, -316), -6), degrees)
        maker.put("growth_ground_1", beside(-330, -395), degrees + 20)
        maker.put("growth_ground_3", beside(-440, -110), degrees - 90)
        maker.put("growth_ground_4", beside(-150, -440), degrees)
        set_arm("arm_stand_3", focus + (-500, -190), 97)
        maker.put("growth_ground_2", focus + (-400, -720), 0)
    near = [a for a in plan.arms if a.kind != "deep" and not (what == "street" and view.near(a.path, 900).any())]
    deep = [a for a in plan.arms if a.kind == "deep"]
    plan.arms[:] = near + deep + arms
    here.grow()
    if what == "street":
        plan.houses = [h for h in plan.houses if h is not house]
        here.houses()
        plan.houses = [*plan.houses, house]
        for step in ("ground", "paving"):
            getattr(here, step)()
    else:
        for step in ("ground", "paving", "houses"):
            getattr(here, step)()
    for step in ("things", "litter", "drifting", "sunken"):
        getattr(here, step)()
    plan.arms[:] = near + deep
    here.roots = lambda flesh: None
    here.arms()
    here.eyes(False)
    here.finish()
    town.wanderer(focus, 2.6, materials, False)
    town.light(view, False)
    town.depth(view, plan, False)
    kit.game_camera(800, (*focus, 90))
    bpy.context.scene.camera.data.clip_end = 90000
    print("SCENE", what, flush=True)
    kit.picture(folder / f"scene_{name or what}.png", (wide, wide * 9 // 16))
    print("PICTURE", what, flush=True)


def sheet(folder, out):
    from PIL import Image, ImageDraw, ImageFont

    told = json.loads((folder / "two.json").read_text())
    font = ImageFont.truetype("C:/Windows/Fonts/segoeui.ttf", 17)
    three, one = (Image.open(f"C:/ws1_shots/void_town_{n}.png").convert("RGB") for n in ("3_chapel", "1_street"))
    laid = []

    def row(things, high, y):
        w = 1900 // len(things)
        for k, (image, word) in enumerate(things):
            share = max((w - 2) / image.width, (high - 2) / image.height)
            p = image.resize((round(image.width * share), round(image.height * share)), Image.LANCZOS)
            a, b = (p.width - w + 2) // 2, (p.height - high + 2) // 2
            laid.append((p.crop((a, b, a + w - 2, b + high - 2)), (k * w, y), word))
        return y + high

    def tile(name):
        return Image.open(folder / f"t_{name}.png").convert("RGB"), f"{name}: {told[name]:,}"

    y = 0
    walls = list(chapel.CATALOGUE)
    rows = [[*map(tile, walls[:6])], [*map(tile, walls[6:12])], [*map(tile, walls[12:18])], [*map(tile, walls[18:22]), (three.crop((180, 0, 1000, 600)), "approved picture 3: its wall"), (three.crop((1700, 560, 2400, 1080)), "approved picture 3: its columns")]]
    for things in rows:
        y = row(things, 232, y)
    names = list(living.ARMS)
    y = row([*map(tile, names[:5])], 330, y)
    banner = Image.open("C:/om2_shots/six/object-models_tentacles_banner.jpg").convert("RGB")
    y = row([*map(tile, names[5:]), (one.crop((0, 420, 1000, 1300)), "approved picture 1: its arms"), (banner.crop((1200, 500, 1800, 1000)), "NOT OURS: the modifier's tentacles")], 285, y)
    left = list(living.LEFT)
    y = row([*map(tile, left[:8])], 190, y)
    y = row([*map(tile, left[8:]), *((Image.open(folder / f"t_eye_{k}.png").convert("RGB"), w) for k, w in ((1, "the same eye, open"), (2, "half shut, looks aside"), (3, "shut")))], 190, y)
    for picture, mine, word in ((three, "chapel", "approved picture 3"), (one, "street", "approved picture 1")):
        y = row([(picture, word), (Image.open(folder / f"scene_{mine}.png").convert("RGB"), "our pieces, same camera and light")], 534, y)
    whole = Image.new("RGB", (1900, y), (16, 16, 18))
    draw = ImageDraw.Draw(whole)
    for p, at, word in laid:
        whole.paste(p, at)
        draw.text((at[0] + 6, at[1] + 3), word, (255, 255, 255), font, stroke_width=2, stroke_fill=(0, 0, 0))
    whole.save(out, quality=88)
    print("SHEET", out, whole.size)


if __name__ == "__main__":
    if "--" in sys.argv:
        where, what, *more = sys.argv[sys.argv.index("--") + 1 :]
        options = dict(x.split("=", 1) for x in more if "=" in x)
        if what == "tiles":
            tiles(pathlib.Path(where), [x for x in more if "=" not in x], int(options.get("samples", 48)))
        else:
            scene(pathlib.Path(where), what, int(options.get("wide", 1900)), int(options.get("samples", 96)), options.get("name"))
    else:
        sheet(pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]))
