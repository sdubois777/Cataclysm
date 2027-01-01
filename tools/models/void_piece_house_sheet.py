"""The light house in the place of the approved one: the same town, the same camera, the same light, each of the two in turn.

    blender --background --factory-startup --python void_piece_house_sheet.py -- <folder> [samples=128] [views=game,near,torn,wire] [which=old,new] [dry]
    python void_piece_house_sheet.py <folder> <sheet.jpg>             lays the pictures side by side

`<folder>` holds the pictures of `void_piece_atlas.py`. Nothing but the house is exchanged: ground, arms, light and figure are those of `void_town.py`.
"""

from __future__ import annotations

import json
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
NUMBER, WHERE, HOUSE = 4, "way:0.2", 5
#: What is cut out of the approved picture of 2560 x 1440: left, top, right, bottom.
PART = (0, 0, 1400, 900)


def wears(folder):
    """The pictures as the game's material reads them: tone 0.5 leaves the colour, the joints are a little darker than light alone makes them."""
    import blender_kit as kit
    import void_town_looks as looks

    n = kit.Nodes("house")

    def image(name, colour=False):
        node = n.tree.nodes.new("ShaderNodeTexImage")
        node.image = kit.bpy.data.images.load(str(folder / f"house_{name}.png"))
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
    # THE VOID'S SKIN near its arms, by the approved formula: in the game it comes with the arms (step 2).
    void = n.layer("void")
    ragged = n.math("ADD", void, n.fit(n.noise(16, 5, 0.62), 0.25, 0.75, -0.24, 0.24))
    skin, stain = n.fit(ragged, 0.56, 0.64), n.math("MULTIPLY", n.fit(ragged, 0.25, 0.60), 0.75)
    damp = n.fit(n.math("ADD", void, n.fit(n.noise(38, 5, 0.6), 0.3, 0.7, -0.20, 0.10)), 0.03, 0.20)
    colour = n.mix(shade.outputs[0], (0.020, 0.018, 0.019), n.math("MULTIPLY", damp, 0.52))
    colour = n.mix(n.mix(colour, (0.020, 0.012, 0.026), stain), (0.012, 0.010, 0.014), skin)
    rough = n.math("MULTIPLY", split.outputs[1], n.math("SUBTRACT", 1.0, n.math("MULTIPLY", n.math("MAXIMUM", damp, skin), 0.66)))
    folds = n.math("MULTIPLY", n.fit(n.noise(9, 3, 0.5, (1, 1, 1), 1.2), 0.35, 0.65), skin)
    n.set(Base_Color=colour, Roughness=rough, Normal=n.bump(folds, 2.2, bend.outputs[0]), Specular_IOR_Level=0.38)
    return looks.mist(n.material)


def scene(folder, samples=128, views=("game", "near", "torn", "wire"), which=("old", "new"), dry=False):
    import blender_kit as kit
    import void_piece_house as light
    import void_town as town
    import void_town_looks as looks
    import void_town_plan as planning
    from void_piece_house import EAVES

    bpy = kit.bpy
    plan = planning.make_plan(NUMBER)
    focus = town.place_of(plan, WHERE)
    view = town.View(focus)
    kit.fresh_scene()
    if not dry:
        kit.use_graphics_card(samples)
    bpy.context.scene.render.threads_mode, bpy.context.scene.render.threads = "FIXED", 4
    materials = looks.all_looks()
    materials["earth_loose"], materials["egg"] = materials["earth"], town.brood.material()
    materials["flesh_end"], materials["*"] = materials["flesh"], materials["wall"]
    place = plan.houses[HOUSE]
    here = town.Town(plan, view, materials)
    here.grow()

    # THE LIGHT HOUSE --------------------------------------------------------------------------------------------------------
    made = light.House(place, planning.door_of(place), here.held, here.grown.at, 0.2)
    made.near_ground = plan.inside
    look, new = wears(folder), []
    for name, body in (("house_light", made.make()), ("heap_light", made.heap(lambda p: (plan.inside(p) > 6) & (plan.from_way(p) > 185)))):
        corners, faces, tone, laid = body.all()
        world = np.c_[place.world(corners[:, :2]), corners[:, 2]]
        thing = town.fast_mesh(name, world, faces, look, light.SHARP, tone=tone, void=here.void(world))
        thing.data.uv_layers.new(name="UVMap").uv.foreach_set("vector", (laid / light.atlas.SIZE).astype(np.float32).ravel())
        if len(thing.data.polygons) != len(faces):
            raise RuntimeError(f"Blender kept {len(thing.data.polygons)} of {len(faces)} faces")
        new.append((thing, body))
    told = {"triangles": 2 * len(new[0][1].all()[1]), "heap": 2 * len(new[1][1].all()[1]), "of": dict(made.body.count)}
    new = [thing for thing, _ in new]
    print("LIGHT HOUSE", told, flush=True)

    # THE APPROVED ONE, and everything round both.
    other = town.Town(plan, view, materials)
    other.grown = here.grown
    before = set(bpy.data.objects)
    other.house(place)
    told["approved triangles"] = sum(sum(h.triangles.values()) for h in other.heaps.values())
    other.finish()
    old = set(bpy.data.objects) - before
    before = set(bpy.data.objects)
    plan.houses, houses = [h for h in plan.houses if h is not place], plan.houses
    here.houses()
    plan.houses = houses
    for step in ("ground", "paving", "things", "litter", "drifting", "sunken", "arms", "eyes_in_the_ground"):
        getattr(here, step)()
    here.eyes(False)
    here.finish()
    town.wanderer(focus, 2.6, materials, False)
    town.light(view, False)
    town.depth(view, plan, False)
    round_it = set(bpy.data.objects) - before - old
    print("SCENE", told, flush=True)
    (folder / "house.json").write_text(json.dumps(told, indent=1))

    def at(u, v, z):
        return np.r_[place.world(np.array((u, v), float)), z]

    torn = np.r_[place.world(made.fallen), 150.0]
    outward = (torn[:2] - place.middle) / np.linalg.norm(torn[:2] - place.middle)
    hole = at(0.25 * made.hx, -0.5 * made.hy, 0.5 * (EAVES + made.ridge))
    eyes = {"near": (hole + (60, -370, 330), hole + (0, 0, -40), 70), "torn": (torn + np.r_[outward * 430, 330], torn + (0, 0, 20), 70), "wire": (at(0, 0, 250) + (420, -760, 620), at(0, 0, 215), 60)}
    wire = kit.Nodes("wire")
    line = wire.tree.nodes.new("ShaderNodeWireframe")
    line.use_pixel_size = True
    line.inputs[0].default_value = 1.1
    wire.set(Base_Color=wire.mix((0.50, 0.50, 0.52), (0.01, 0.01, 0.015), line.outputs[0]), Roughness=0.9)
    for name in views:
        wide, high, part = 1900, 1180, None
        if name == "game":
            kit.game_camera(800, (*focus, 90))
            wide, high = 2560, 1440
            part = (PART[0] / wide, 1 - PART[3] / high, PART[2] / wide, 1 - PART[1] / high)
        else:
            kit.camera(*eyes[name])
        bpy.context.scene.camera.data.clip_end = 90000
        for kind in which:
            if kind == "old" and name in ("game", "wire"):
                continue     # the approved picture itself stands beside it
            for thing in old:
                thing.hide_render = kind != "old"
            for thing in new:
                thing.hide_render = kind != "new"
            for thing in round_it:
                if thing.type == "MESH":
                    thing.hide_render = name == "wire"
            if name == "wire":
                for thing in new:
                    thing.data.materials[0] = wire.material
            if not dry:
                kit.picture(folder / f"{name}_{kind}.png", (wide, high), part)
            for thing in new:
                thing.data.materials[0] = look
            print("PICTURE", name, kind, flush=True)


def sheet(folder, out):
    from PIL import Image, ImageDraw, ImageFont

    told = json.loads((folder / "house.json").read_text())
    font = ImageFont.truetype("C:/Windows/Fonts/segoeui.ttf", 24)
    half, gap = 944, 12
    approved = Image.open("C:/ws1_shots/void_town_1_street.png").convert("RGB").crop(PART)
    rows = [((approved, f"approved picture 1: {told['approved triangles']:,} triangles"), (Image.open(folder / "game_new.png"), f"light house: {told['triangles']:,} triangles, what fell from it {told['heap']:,}"))]
    for name, word in (("near", "near"), ("torn", "the torn corner")):
        rows.append(((Image.open(folder / f"{name}_old.png"), f"approved, {word}"), (Image.open(folder / f"{name}_new.png"), f"light, {word}")))
    flat = Image.new("RGB", (1900, 1180))
    for k, kind in enumerate(("colour", "normal")):
        flat.paste(Image.open(folder / f"house_{kind}.png").convert("RGB").resize((945, 945), Image.LANCZOS), (k * 955, 110))
    rows.append(((Image.open(folder / "wire_new.png"), f"{told['triangles']:,} + {told['heap']:,} triangles, one slot"), (flat, "one set for all houses: colour, normal, and light/roughness/metal, 2048 each")))
    lines = []
    for pair in rows:
        line = [(p.convert("RGB").resize((half, round(p.height * half / p.width)), Image.LANCZOS), word) for p, word in pair]
        lines.append((max(p.height for p, _ in line), line))
    whole = Image.new("RGB", (2 * half + gap, sum(h + gap for h, _ in lines)), (16, 16, 18))
    draw, y = ImageDraw.Draw(whole), 0
    for high, line in lines:
        for k, (p, word) in enumerate(line):
            whole.paste(p, (k * (half + gap), y))
            draw.text((k * (half + gap) + 12, y + 8), word, (255, 255, 255), font, stroke_width=2, stroke_fill=(0, 0, 0))
        y += high + gap
    whole.save(out, quality=90)
    print("SHEET", out, whole.size)


if __name__ == "__main__":
    if "--" in sys.argv:
        where, *more = sys.argv[sys.argv.index("--") + 1 :]
        options = dict(x.split("=", 1) for x in more if "=" in x)
        scene(pathlib.Path(where), int(options.get("samples", 128)), options.get("views", "game,near,torn,wire").split(","), options.get("which", "old,new").split(","), "dry" in more)
    else:
        sheet(pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]))
