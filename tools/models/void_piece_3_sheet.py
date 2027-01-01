"""The small things: each alone, then set into the approved picture 2, the city into picture 3, and a ruin whose floor is no longer bare.

    blender --background --factory-startup --python void_piece_3_sheet.py -- <folder> tiles [name ...]
    blender --background --factory-startup --python void_piece_3_sheet.py -- <folder> square|city|ruin [wide=1900] [samples=96]
    python void_piece_3_sheet.py <folder> <sheet.jpg>
"""

from __future__ import annotations

import json
import pathlib
import sys
from types import SimpleNamespace

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import void_piece_2_sheet as two  # noqa: E402
import void_piece_city as city  # noqa: E402
import void_piece_things as things  # noqa: E402

#: Where picture 2 was taken: beside the fountain of this plan.
SQUARE = (2, (-204.0, -392.0))
LARGE = ("fountain", "stall", "stall_fallen", "cart", "cart_broken", "drift_3", "sunken_1", "sunken_2", "sunken_3", "sunken_4", "low_4", "low_5")


def night(folder):
    """The city's picture as its own light."""
    import blender_kit as kit

    n = kit.Nodes("city")
    node = n.tree.nodes.new("ShaderNodeTexImage")
    node.image = kit.bpy.data.images.load(str(folder / "city_colour.png"))
    node.extension = "EXTEND"
    n.set(Base_Color=(0, 0, 0), Roughness=1.0, Specular_IOR_Level=0.0, Emission_Color=node.outputs[0], Emission_Strength=city.MOST)
    return n.material


class Maker(two.Maker):
    def __init__(self, folder):
        super().__init__(folder)
        self.looks |= {"things": two.wears(folder, "things"), "night": night(folder)}

    def mesh(self, name, given=None):
        import void_town as town

        if name in self.made or given or not (name in things.CATALOGUE or name == "city"):
            return super().mesh(name, given)
        made = city.piece() if name == "city" else things.piece(name)
        corners, faces, tone, laid = made[:4]
        living = name in things.OF_LIVING
        thing = town.fast_mesh(name, corners, faces, self.looks["night" if name == "city" else "living" if living else "things"], 0 if living else 50.0, tone=tone, void=np.zeros(len(corners)))
        if len(thing.data.polygons) != len(faces):
            raise RuntimeError(f"{name}: Blender kept {len(thing.data.polygons)} of {len(faces)} faces")
        thing.data.uv_layers.new(name="UVMap").uv.foreach_set("vector", (laid / two.SIZE).astype(np.float32).ravel())
        thing.hide_render = True
        self.made[name], self.told[name] = thing.data, 2 * len(faces)
        return self.made[name]


NAMES = [*things.CATALOGUE, "low_4", "low_5"]


def tiles(folder, only=(), samples=48):
    kit = two.start(samples)
    import void_town as town
    import void_town_looks as looks

    bpy, maker, all_looks = kit.bpy, Maker(folder), looks.all_looks()
    before = set(bpy.data.objects)
    town.wanderer((0, 0), 2.6, all_looks, False)
    figure = set(bpy.data.objects) - before
    dark = kit.Nodes("below")
    dark.set(Base_Color=(0, 0, 0), Emission_Color=(0.05, 0.018, 0.20), Emission_Strength=0.05)
    shots = []
    for k, name in enumerate(NAMES):
        if (only and name not in only) or name == "fountain_eye":
            continue
        x, air = k * 4000.0, name.startswith(("drift", "sunken"))
        if not air:
            c = np.array([(x - 1999, -2500, 0), (x + 1999, -2500, 0), (x + 1999, 2500, 0), (x - 1999, 2500, 0)], float)
            town.fast_mesh("level", c, [(0, 1, 2, 3)], all_looks["earth"], 0, tone=np.full(4, 0.5), void=np.zeros(4))
        else:
            c = np.array([(x - 1999, -3500, -900), (x + 1999, -3500, -900), (x + 1999, 6000, -900), (x - 1999, 6000, -900)], float)
            town.fast_mesh("level", c, [(0, 1, 2, 3)], dark.material, 0)
        turned = 0 if name in ("fountain", "bench", "hearth", "drift_1", "drift_2", "drift_3", "low_4", "low_5") else 20 if name.startswith("sunken") else -25
        shown = [maker.put(name, (x, 0), turned)]
        if name == "fountain":
            shown.append(maker.put("fountain_eye", (x, 0)))
        size = np.ptp(things.piece(name)[0] if name in things.CATALOGUE else np.array([(-500, -350, 0), (500, 350, 80)]), axis=0)
        if not air:
            for part in figure:
                new = bpy.data.objects.new("figure", part.data)
                # THE LIGHT COMES FROM THE LEFT: beside a small thing it stands on the right, or its shadow hides what is to be judged.
                aside = size[0] / 2 * 0.9 + 52 if max(size[:2]) < 240 else -size[0] / 2 * 0.9 - 42
                new.matrix_world = kit.Matrix.Translation((x + aside, -size[1] * 0.25 - 8, 0)) @ part.matrix_world
                bpy.context.scene.collection.objects.link(new)
                shown.append(new)
        shots.append((name, (x, 0, 40), 0.62 * max(size[:2]) + (190 if not air else 120), shown))
    told = folder / "three.json"
    told.write_text(json.dumps((json.loads(told.read_text()) if told.exists() else {}) | maker.told, indent=1))
    town.light(SimpleNamespace(focus=np.array((0.0, -90000.0))), False)
    for part in figure:
        part.hide_render = True
    for name, at, distance, shown in shots:
        size = (640, 470)
        at, distance = two.framed(shown, at, distance, size)
        kit.game_camera(distance, at)
        bpy.context.scene.camera.data.clip_end = 90000
        bpy.context.scene.camera.data.angle = np.radians(68)
        kit.picture(folder / f"t_{name}.png", size)
        print("PICTURE", name, flush=True)


def chapel_end(folder, wide, samples):
    """Picture 3's end once more, with the sheet of the city instead of the city (`void_piece_2_sheet.scene`)."""
    import void_town as town

    def build(rng, middle, deep, size, fast_mesh, touched, clay=None):
        del rng, deep, size, fast_mesh, touched, clay
        Maker(folder).put("city", np.asarray(middle) - city.MIDDLE)
        return 0, 0
    town.city.build = build
    two.scene(folder, "chapel", wide, samples, "city")


def square(folder, what, wide, samples):
    """`square`: picture 2 with our things on their places. `ruin`: one of the ruins with what belongs on its floor, and a low wall with gaps."""
    kit = two.start(samples)
    import void_town as town
    import void_town_looks as looks
    import void_town_plan as planning

    bpy, maker, materials = kit.bpy, Maker(folder), looks.all_looks()
    number, aside = SQUARE
    plan = planning.make_plan(number)
    focus = plan.square[0] + aside
    if what == "ruin":
        focus = plan.square[0] + (-40, -420)
        plan.things = []
    view = town.View(focus)
    materials["earth_loose"], materials["flesh_end"], materials["*"] = materials["earth"], materials["flesh"], materials["wall"]
    dice = np.random.default_rng(7)
    same = {"fountain": ("fountain",), "well": ("well",), "stall": ("stall", "stall_fallen"), "cart": ("cart", "cart_broken"), "bench": ("bench", "bench_over"), "barrel": ("barrel",), "barrel_lying": ("barrel_lying",),
            "crate": ("crates", "crate"), "sack": ("sacks", "sack"), "jar": ("jar", "jar_broken"), "planks": ("planks",), "wheel": ("wheel",), "slab": ("fallen_wall",)}
    count = {}

    class Ours(town.Town):
        def drifting(self):
            kept, plan.drifting = plan.drifting, [t for t in plan.drifting if t.size < 95]
            town.Town.drifting(self)
            for t in kept:
                if t.size >= 95 and self.view.near(t.place, 250 - 0.4 * t.place[2]):
                    name, own = min((("drift_1", 115), ("drift_2", 150), ("drift_3", 250)), key=lambda row: abs(np.log(row[1] / t.size)))
                    new = maker.put(name, t.place, np.degrees(t.angle), (t.size / own,) * 3)
                    new.matrix_world = new.matrix_world @ kit.Matrix.Rotation(np.radians(t.lean[0]), 4, "X") @ kit.Matrix.Rotation(np.radians(t.lean[1]), 4, "Y")
            plan.drifting = kept

        def sunken(self):
            for k, (x, y, deep) in enumerate(((-1500, 900, 900), (-900, 2300, 1300), (1700, 1900, 1100))):
                new = maker.put(f"sunken_{1 + k}", (focus[0] + x, focus[1] + y, -deep), dice.uniform(0, 360))
                new.matrix_world = new.matrix_world @ kit.Matrix.Rotation(dice.normal(0, 0.22), 4, "X") @ kit.Matrix.Rotation(dice.normal(0, 0.22), 4, "Y")

    def of(kind):
        def make(self, rng, t):
            del self, rng
            names = same[kind]
            k = count[kind] = count.get(kind, -1) + 1
            maker.put(names[k % len(names)], t.place, np.degrees(t.angle))
            if kind == "fountain":
                maker.put("fountain_eye", t.place)
        return make
    for kind in same:
        setattr(Ours, f"make_{kind}", of(kind))
    here = Ours(plan, view, materials)
    for step in ("grow", "ground", "paving", "houses", "things", "litter", "drifting", "sunken", "arms"):
        getattr(here, step)()
    here.eyes(False)
    if what == "ruin":
        x, y = focus
        maker.put("ruin_1", (x - 330, y + 110))
        for name, u, v, turn in (("fill_rafters", -60, 10, 20), ("bed", -330, 150, 96), ("hearth", -120, 212, 0), ("fill_heap", 60, 130, 70), ("fill_slates", -250, -60, 40)):
            maker.put(name, (x - 330 + u + 60, y + 110 + v - 10), turn)
        maker.put("low_5", (x + 560, y + 130))
        maker.put("fill_slates", (x + 500, y + 100), 120)
    here.finish()
    town.wanderer(focus, 2.6, materials, False)
    town.light(view, False)
    town.depth(view, plan, False)
    kit.game_camera(800, (*focus, 90))
    bpy.context.scene.camera.data.clip_end = 90000
    kit.picture(folder / f"scene_{what}.png", (wide, wide * 9 // 16))
    print("PICTURE", what, flush=True)


def sheet(folder, out):
    from PIL import Image, ImageDraw, ImageFont

    told = json.loads((folder / "three.json").read_text())
    font = ImageFont.truetype("C:/Windows/Fonts/segoeui.ttf", 16)
    second, third = (Image.open(f"C:/ws1_shots/void_town_{n}.png").convert("RGB") for n in ("2_square", "3_chapel"))
    laid, y = [], 0

    def row(pictures, high):
        nonlocal y
        w = 1900 // len(pictures)
        for k, (image, word) in enumerate(pictures):
            share = max((w - 2) / image.width, (high - 2) / image.height)
            p = image.resize((round(image.width * share), round(image.height * share)), Image.LANCZOS)
            a, b = (p.width - w + 2) // 2, (p.height - high + 2) // 2
            laid.append((p.crop((a, b, a + w - 2, b + high - 2)), (k * w, y), word))
        y += high

    def tile(name):
        many = told[name] + (told["fountain_eye"] if name == "fountain" else 0)
        return Image.open(folder / f"t_{name}.png").convert("RGB"), f"{name}{' + its eye' if name == 'fountain' else ''}: {many:,}"

    def near(x0, y0, x1, y1, word, of=second):
        return of.crop((x0, y0, x1, y1)), "APPROVED: " + word
    names = [n for n in NAMES if n != "fountain_eye"]
    row([tile("fountain"), near(1300, 120, 1880, 590, "its fountain"), tile("well"), near(2100, 80, 2500, 400, "its well"), tile("cart"), tile("cart_broken"), near(420, 290, 1010, 740, "its wagon")], 232)
    row([tile("stall"), tile("stall_fallen"), near(1780, 480, 2560, 1180, "its stall"), tile("bench"), tile("bench_over"), near(980, 0, 1230, 130, "its bench"), tile("fallen_wall")], 232)
    rest = [n for n in names if n not in ("fountain", "well", "cart", "cart_broken", "stall", "stall_fallen", "bench", "bench_over", "fallen_wall")]
    small, large = rest[:11], rest[11:]
    row([*map(tile, small)], 150)
    row([*map(tile, large[:6])], 250)
    row([*map(tile, large[6:12]), near(0, 300, 430, 940, "its plates")], 232)
    row([*map(tile, large[12:]), (Image.open(folder / "city_colour.png").convert("RGB"), "city: one picture, 18 triangles")], 250)
    for picture, mine, word in ((second, "square", "approved picture 2"), (third, "city", "approved picture 3")):
        row([(picture, word), (Image.open(folder / f"scene_{mine}.png").convert("RGB"), "our pieces, same camera and light")], 534)
    row([(Image.open(folder / "scene_ruin.png").convert("RGB").crop((0, 90, 1900, 990)), "ruin_1 with what now lies on its floor, and low_5")], 800)
    whole = Image.new("RGB", (1900, y), (16, 16, 18))
    draw = ImageDraw.Draw(whole)
    for p, at, word in laid:
        whole.paste(p, at)
        draw.text((at[0] + 6, at[1] + 3), word, (255, 255, 255), font, stroke_width=2, stroke_fill=(0, 0, 0))
    whole.save(out, quality=86)
    print("SHEET", out, whole.size)


if __name__ == "__main__":
    if "--" in sys.argv:
        where, what, *more = sys.argv[sys.argv.index("--") + 1 :]
        where, options = pathlib.Path(where), dict(x.split("=", 1) for x in more if "=" in x)
        wide, samples = int(options.get("wide", 1900)), int(options.get("samples", 96))
        if what == "tiles":
            tiles(where, [x for x in more if "=" not in x], int(options.get("samples", 48)))
        elif what == "city":
            chapel_end(where, wide, samples)
        else:
            square(where, what, wide, samples)
    else:
        sheet(pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]))
