"""Death's bones, linen, iron and faces in Blender: their pictures, a look at them, and one file for each model.

    blender --background --factory-startup -t 4 --python death_models.py -- pictures|look|export <folder> [<part> ...]

The shapes are in `death_shapes.py`, and those for the Greataxe in `death_grave_shapes.py`. `pictures` writes `death_colour.png`, `death_normal.png` (Unreal's way round) and
`death_rough_shade_cover.png`; the blue of the last says where there is cloth at all. DRY AND DULL: old yellow-grey bone, torn grey linen,
rusted iron, and no light of any kind, because the cold light comes from the game's materials.
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import death_coffin_shapes as coffins  # noqa: E402
import death_grave_shapes as graves  # noqa: E402
import death_shapes as shapes  # noqa: E402
import numpy as np  # noqa: E402
import skill_models as shared  # noqa: E402

bpy = kit.bpy
THERE = {"Emission_Color": (1, 1, 1), "Emission_Strength": 1.0}  # there is something everywhere: nothing of this part is torn away


def old_bone(light=1.0, there=True):
    """Bone that lay in the earth: yellow-grey, brown in its joints and cracks, grey where the surface has flaked."""
    n = kit.Nodes("fine_old_bone")
    fine, wide = n.noise(0.6, 6, 0.65, (0.25, 1, 1)), n.noise(7, 5, 0.6)
    colour = n.mix([k * light for k in (0.235, 0.185, 0.115)], [k * light for k in (0.430, 0.375, 0.270)], n.fit(wide, 0.34, 0.66))
    colour = n.mix(colour, [k * light for k in (0.520, 0.475, 0.375)], n.math("MULTIPLY", n.layer("rim"), n.fit(fine, 0.35, 0.65, 0.1, 0.7)))
    colour = n.mix(colour, [k * light for k in (0.300, 0.285, 0.250)], n.math("MULTIPLY", n.layer("inside"), 0.7))
    earth = n.mix((0.045, 0.032, 0.020), (0.120, 0.086, 0.052), n.fit(fine, 0.35, 0.65))
    colour = n.mix(colour, earth, n.math("MULTIPLY", n.layer("wet"), n.fit(n.noise(1.5, 5), 0.32, 0.60, 0.25, 0.92)))
    n.set(Base_Color=n.mix((0.016, 0.011, 0.007), colour, n.layer("open")), Roughness=n.fit(fine, 0.3, 0.7, 0.74, 0.94), Specular_IOR_Level=0.3, Normal=n.bump(fine, 0.03), **(THERE if there else {"Emission_Strength": 0.0}))
    return n.material


def rusted():
    n = kit.Nodes("fine_rusted")
    fine, wide = n.noise(0.5, 6, 0.65), n.noise(3.2, 5, 0.6)
    metal = n.mix((0.040, 0.037, 0.035), (0.125, 0.120, 0.115), n.math("MULTIPLY", n.layer("rim"), n.fit(fine, 0.3, 0.7, 0.3, 1.0)))
    rust = n.mix((0.048, 0.027, 0.018), (0.118, 0.066, 0.040), n.fit(n.math("ADD", n.math("MULTIPLY", fine, 0.5), n.math("MULTIPLY", wide, 0.5)), 0.38, 0.62))
    n.set(Base_Color=n.mix((0.012, 0.008, 0.006), n.mix(metal, rust, n.layer("iron")), n.layer("open")), Roughness=n.fit(fine, 0.3, 0.7, 0.66, 0.92), Normal=n.bump(fine, 0.05), **THERE)
    return n.material


def grey_cloth(low, high, stain, worn_, cover=True):
    """Linen, burial cloth and rope: `edge` says where there is any."""
    n = kit.Nodes("fine_cloth")
    fine, wide = n.noise(0.35, 6, 0.7), n.noise(9, 5, 0.6)
    colour = n.mix(low, high, n.fit(n.math("ADD", n.math("MULTIPLY", wide, 0.6), n.math("MULTIPLY", fine, 0.4)), 0.36, 0.64))
    colour = n.mix(colour, stain, n.math("MULTIPLY", n.layer("wet"), n.fit(n.noise(5, 5), 0.34, 0.62, 0.15, 0.85)))
    colour = n.mix(colour, worn_, n.math("MULTIPLY", n.layer("rim"), n.fit(fine, 0.35, 0.65, 0.15, 0.7)))
    n.set(Base_Color=n.mix([k * 0.25 for k in low], colour, n.layer("open")), Roughness=0.95, Specular_IOR_Level=0.15, Normal=n.bump(fine, 0.04))
    n.set(Emission_Color=(1, 1, 1), Emission_Strength=n.layer("edge") if cover else 1.0)
    return n.material


def dead_skin(cover=False):
    """Dry grey skin, darker where it is sunken, and bone where it has torn."""
    n = kit.Nodes("fine_dead_skin")
    fine, wide = n.noise(0.5, 6, 0.65), n.noise(5, 5, 0.6)
    colour = n.mix((0.135, 0.128, 0.112), (0.265, 0.255, 0.225), n.fit(wide, 0.34, 0.66))
    colour = n.mix(colour, (0.400, 0.385, 0.335), n.math("MULTIPLY", n.layer("rim"), n.fit(fine, 0.3, 0.7, 0.45, 1.0)))
    colour = n.mix(colour, (0.085, 0.078, 0.070), n.math("MULTIPLY", n.layer("wet"), 0.75))
    colour = n.mix(colour, (0.082, 0.066, 0.052), n.math("MULTIPLY", n.layer("inside"), 0.75))
    colour = n.mix(colour, (0.090, 0.085, 0.078), n.fit(n.noise(1.6, 5), 0.56, 0.72, 0, 0.6))
    n.set(Base_Color=n.mix((0.006, 0.005, 0.005), colour, n.layer("open")), Roughness=n.fit(fine, 0.3, 0.7, 0.70, 0.90), Specular_IOR_Level=0.3, Normal=n.bump(fine, 0.05), **THERE)
    if cover:
        n.set(Emission_Strength=n.layer("edge"))
    return n.material


def pale_blade():
    """The Wraith Knife: a dull pale edge that is not quite iron, a grip of bound linen, a knob and a guard of bone."""
    n = kit.Nodes("fine_pale_blade")
    fine, wide = n.noise(0.5, 6, 0.65, (0.3, 1, 1)), n.noise(6, 5, 0.6)
    blade = n.mix((0.080, 0.081, 0.080), (0.215, 0.215, 0.207), n.fit(wide, 0.32, 0.68))
    blade = n.mix(blade, (0.470, 0.468, 0.445), n.math("MULTIPLY", n.layer("rim"), n.fit(fine, 0.3, 0.7, 0.4, 1.0)))
    blade = n.mix(blade, (0.105, 0.088, 0.066), n.math("MULTIPLY", n.layer("wet"), n.fit(n.noise(1.4, 5), 0.34, 0.60, 0.15, 0.92)))
    linen = n.mix((0.085, 0.080, 0.070), (0.215, 0.205, 0.180), n.fit(n.noise(1.2, 5), 0.34, 0.66))
    bone = n.mix((0.200, 0.155, 0.095), (0.420, 0.365, 0.262), n.fit(wide, 0.32, 0.66))
    colour = n.mix(n.mix(linen, blade, n.layer("iron")), bone, n.layer("tip"))
    rough = n.mix((0.93,) * 3, n.fit(fine, 0.3, 0.7, 0.42, 0.66), n.layer("iron"))
    n.set(Base_Color=n.mix((0.020, 0.016, 0.012), colour, n.layer("open")), Roughness=n.mix(rough, (0.82,) * 3, n.layer("tip")), Normal=n.bump(fine, 0.03), **THERE)
    return n.material


def coffin_wood():
    """Boards that lay in the earth: grey-brown, black in their cracks, with soil in all of it."""
    n = kit.Nodes("fine_coffin_wood")
    fine, wide = n.noise(0.7, 6, 0.65, (0.12, 1, 1)), n.noise(14, 5, 0.6, (0.5, 1, 1))
    colour = n.mix((0.050, 0.038, 0.028), (0.135, 0.112, 0.088), n.fit(wide, 0.34, 0.66))
    colour = n.mix(colour, (0.250, 0.228, 0.195), n.math("MULTIPLY", n.layer("rim"), n.fit(fine, 0.35, 0.65, 0.15, 0.80)))
    colour = n.mix(colour, (0.034, 0.026, 0.019), n.math("MULTIPLY", n.layer("wet"), n.fit(n.noise(3.0, 5), 0.32, 0.62, 0.30, 0.90)))
    n.set(Base_Color=n.mix((0.006, 0.005, 0.004), colour, n.layer("open")), Roughness=n.fit(fine, 0.3, 0.7, 0.80, 0.96), Specular_IOR_Level=0.2, Normal=n.bump(fine, 0.05), **THERE)
    return n.material


def pairs():
    """For each part of the picture: the fine shape, its material, the light shape, and how far the two may lie apart."""
    rows, round_ = np.linspace(0, 1, 140), shapes.TAU * np.arange(32) / 32
    around = np.linspace(0, 1, 33)[None]

    def tube(place, box):
        return shapes.sheet(place(round_[None], rows[:, None]), rows[:, None], around, box, True)

    bone = tube(lambda a, t: shapes.bone_place(a, shapes.BONE_FROM + (shapes.BONE_TO - shapes.BONE_FROM) * t), "shaft")
    linen = ((0.200, 0.190, 0.168), (0.400, 0.385, 0.345), (0.130, 0.100, 0.068), (0.500, 0.485, 0.440))
    black = ((0.0090, 0.0088, 0.0090), (0.0250, 0.0240, 0.0235), (0.088, 0.081, 0.070), (0.200, 0.188, 0.166))
    rope = ((0.085, 0.078, 0.064), (0.205, 0.190, 0.158), (0.060, 0.047, 0.033), (0.300, 0.282, 0.240))
    yield "cloth", shapes.fine_cloth(), grey_cloth(*black), shapes.placed(shapes.burial_cloth(), np.eye(3)), 4.5
    yield "face", shapes.fine_face(), dead_skin(), shapes.face_skin(), 3.0
    yield "linen", shapes.fine_linen(), grey_cloth(*linen), shapes.linen_skin(), 1.6
    yield "shaft", shapes.fine_bone(), old_bone(), bone, 1.0
    yield "knife", shapes.fine_knife(), pale_blade(), shapes.sheet(shapes.knife_place(np.linspace(-34.9, 34.95, 200)[:, None], np.linspace(0, 1, 24)[None]), np.linspace(0.0014, 0.9993, 200)[:, None], np.linspace(0, 1, 24)[None], "knife", flip=True), 0.6
    yield "iron", shapes.fine_iron(), rusted(), tube(shapes.iron_place, "iron"), 0.4
    yield "rope", shapes.fine_rope(), grey_cloth(*rope, cover=False), tube(shapes.rope_place, "rope"), 0.9
    yield "horn", shapes.fine_horn(), old_bone(1.1), tube(shapes.horn_place, "horn"), 0.5
    yield "marrow", shapes.fine_marrow(), old_bone(0.6), tube(shapes.marrow_place, "marrow"), 0.6
    yield "teeth", shapes.fine_teeth(), old_bone(0.95), shapes.teeth_skin(), 0.9
    yield "skull", shapes.fine_skull(), old_bone(), shapes.skull_skin(), 1.6
    yield "wood", graves.fine_planks(), coffin_wood(), graves.planks_skin(), 1.4
    yield "grass", graves.fine_grass(), grey_cloth((0.150, 0.138, 0.105), (0.330, 0.308, 0.240), (0.060, 0.048, 0.034), (0.420, 0.395, 0.315)), graves.grass_skin(), 0.8


# a look at them ---------------------------------------------------------------------------------------------------------------------------


def worn(folder, first="death"):
    """The pictures as the game's material shows them, torn where there is no cloth, and an eye socket darker still."""
    material = shared.worn(folder, 0.0, 0.0, first, third="rough_shade_cover")
    tree, skin = material.node_tree, next(k for k in material.node_tree.nodes if k.type == "BSDF_PRINCIPLED")
    picture = next(k for k in tree.nodes if k.type == "TEX_IMAGE" and "cover" in k.image.name)
    parts, cut = tree.nodes.new("ShaderNodeSeparateColor"), tree.nodes.new("ShaderNodeMath")
    cut.operation = "GREATER_THAN"
    cut.inputs[1].default_value = 0.5
    tree.links.new(picture.outputs[0], parts.inputs[0])
    tree.links.new(parts.outputs[2], cut.inputs[0])
    tree.links.new(cut.outputs[0], skin.inputs["Alpha"])
    return material


def put(one, material, place=(0, 0, 0), turn=(0, 0, 0), size=1.0, corners=None, name="piece"):
    thing = shared.light_thing(name, one, corners)
    thing.data.materials.append(material)
    thing.location, thing.scale, thing.rotation_euler = place, (size,) * 3, np.radians(turn)
    return thing


def show_loose(m):
    """What a burst minion leaves, and each kind once in a row before it."""
    rng = np.random.default_rng(5)
    kinds = [shapes.splinter(k) for k in range(1, 7)] + [shapes.rib(), shapes.vertebra(), shapes.small_bone(), shapes.skull()]
    for k in range(38):
        a, far = rng.uniform(0, shapes.TAU), 95 * rng.uniform(0.05, 1) ** 0.7
        put(kinds[(k * 7) % 9], m, (-120 + far * np.cos(a), 60 + 0.8 * far * np.sin(a), 2 + 34 * (1 - far / 95) * rng.uniform(0, 1.6)), rng.uniform(0, 360, 3))
    put(kinds[9], m, (-120, 45, 9), (6, -10, -70))
    for k, one in enumerate(kinds):
        put(one, m, (40 + 21 * k, -110 + 4 * (k % 2), 8 if k == 9 else 3), (0, 0, -75 if k == 9 else 60))
    return (0, -20, 30), [((-120, -130, 95), (-120, 45, 8), 50), ((140, -230, 80), (140, -108, 4), 80)]


def show_long(m):
    """The three long bones end to end out of the floor, as the game lays them, and once side by side."""
    made = shapes.bones()
    number = np.floor(made.phase).astype(int)
    joints = np.array(((-260, 40, -22), (-190, 40, 34), (-96, 25, 14), (-10, 5, 74)), float)
    for k in range(3):
        a, b = joints[k], joints[k + 1]
        ahead = (b - a) / np.linalg.norm(b - a)
        side = np.cross((0, 0, 1.0), ahead)
        side /= np.linalg.norm(side)
        spin = np.stack((ahead, side, np.cross(ahead, side)))
        corners = np.where((number == k)[:, None], (made.open * (np.linalg.norm(b - a) / 100, 1.15, 1.15)) @ spin + a, (0, 0, -300))
        put(made, m, corners=corners)
        put(made, m, corners=np.where((number == k)[:, None], made.open * (1, 1, 1) + (60, -60 - 28 * k, 4), (0, 0, -300)))
    return (0, -10, 30), [((-150, -250, 130), (-130, 30, 25), 50), ((115, -230, 90), (115, -85, 4), 62)]


def hang(one, place, turn, size, wave, number):
    """One strip of the linen, moved by a slow wave: the game's material does the same."""
    t = one.along
    x, y, z = one.open.T
    corners = np.stack((x * (1 - 0.15 * t) + 4 * np.sin(t * 5 + wave) * t, y + 7 * np.sin(t * 4 + wave * 1.7) * t, z * size), 1)
    a = np.radians(turn)
    corners = np.stack((corners[:, 0] * np.cos(a) - corners[:, 1] * np.sin(a), corners[:, 0] * np.sin(a) + corners[:, 1] * np.cos(a), corners[:, 2]), 1) + place
    return np.where((np.floor(one.phase) == number)[:, None], corners, (0, 0, -300))


def show_linen(m):
    kit.person(place=(-140, 40, 0), colour=(0.05, 0.05, 0.05))
    one = shapes.linen()
    for k in range(6):
        side = -1 if k % 2 else 1
        put(one, m, corners=hang(one, (-140 + side * (21 + 1.6 * k), 32 - 3 * (k % 3), 138 - 9 * k), 25 * k - 40, 0.45 + 0.09 * k, 1.3 * k, k % 3))
    for k in range(3):
        put(one, m, corners=hang(one, (60 + 24 * k, -40, 104), 0, 1.0, 1 + k, k))
    return (0, 0, 60), [((-140, -190, 150), (-140, 40, 95), 40), ((85, -190, 90), (85, -40, 54), 44)]


def draped(one, high):
    """The burial cloth thrown over something round: it lies on top and falls in folds."""
    x, y, _ = one.open.T
    far, a = np.hypot(x, y), np.arctan2(y, x)
    on = np.minimum(far, 24.0)
    gone = np.maximum(far - 24, 0)
    out = on + gone * 0.24 + 5.5 * shapes.step(gone, 0, 60) * np.sin(a * 7 + 1.2 * np.sin(a * 3))
    down = high - 0.010 * on**2 - gone * 0.95
    return np.stack((out * np.cos(a), out * np.sin(a), np.maximum(down, 1.5 + 0.8 * np.sin(a * 9 + far / 9))), 1)


def show_cloth(m):
    one = shapes.burial_cloth()
    put(one, m, (-150, 40, 0), corners=draped(one, 172))
    x, y, _ = one.open.T
    put(one, m, (110, -30, 3), (0, 0, 20), corners=np.stack((x * 0.9, y * 0.9, 5 + 6 * np.sin(x / 19) * np.cos(y / 27) + 3 * np.sin(y / 11)), 1))
    return (0, 0, 60), [((-150, -290, 190), (-150, 40, 90), 46), ((110, -230, 190), (110, -30, 4), 54)]


def show_face(m):
    one, small = shapes.face(1), shapes.face(2, True)
    put(one, m, (-190, 40, 90), (0, -12, -80), corners=shapes.jaw_down(one.open, one.glow, 0))
    put(one, m, (-60, 40, 90), (0, -12, -70), corners=shapes.jaw_down(one.open, one.glow, 32))
    put(one, m, (90, 60, 80), (0, 0, -10), corners=shapes.jaw_down(one.open, one.glow, 26))
    for k in range(4):
        put(small, m, (-160 + 70 * k, -110 - 14 * (k % 2), 40), (0, -10, -90 + 25 * k))
    return (-10, -10, 60), [((-70, -140, 125), (-60, 30, 86), 50), ((-190, -140, 125), (-190, 30, 90), 46)]


def show_iron(m):
    for k in range(2):
        put(shapes.chain(), m, (-260 + 100 * np.cos(0.12) * k, 20 + 100 * np.sin(0.12) * k, 6), (0, 0, np.degrees(0.12)))
    put(shapes.hook(), m, (-60, 44, 6), (12, 0, 7))
    put(shapes.hook(), m, (90, 40, 150), (90, 80, 0), 3.4)
    put(shapes.rope(), m, (-200, -90, 2), (0, 0, 8))
    put(shapes.noose(), m, (-101, -76, 3), (0, 0, 8))
    put(shapes.one_link(), m, (20, -110, 2), (0, 0, 40))
    return (-20, -20, 50), [((-120, -100, 90), (-90, 30, 5), 62), ((-90, -210, 80), (-95, -78, 4), 56), ((95, -190, 110), (100, 40, 90), 50)]


def show_knife(m):
    put(shapes.knife(), m, (-90, 20, 100), (24, 0, -10))
    put(shapes.knife(), m, (40, -80, 3), (0, 0, 30))
    put(shapes.knife(), m, (80, 30, 110), (90, -60, 20))
    return (-10, -20, 60), [((-90, -110, 150), (-90, 20, 100), 42), ((40, -165, 70), (40, -80, 3), 48)]


def show_neck(m):
    kit.person(place=(-120, 40, 0), colour=(0.06, 0.06, 0.06))
    put(graves.necklace(), m, (-120, 40, 150), (4, -5, -70))
    put(graves.necklace(), m, (60, -40, 24), (0, 0, 30))
    put(graves.bell(), m, (0, -150, 21), (0, 0, 60))
    put(graves.bell(), m, (45, -150, 22), (0, 100, 20))
    return (-10, -20, 60), [((-150, -170, 215), (-120, 40, 140), 34), ((60, -200, 130), (60, -40, 14), 40), ((20, -260, 60), (22, -150, 12), 36)]


def show_grave(m):
    for kind, place, turn in ((1, (-190, 60, 0), -75), (2, (-60, 90, 0), -100), (3, (60, 60, 0), -60)):
        put(graves.coffin(kind), m, place, (0, 0, turn))
    put(graves.lid(1), m, (-90, -60, 0), (0, 0, 25))
    put(graves.lid(2), m, (40, -70, 0), (0, 0, -40))
    rng = np.random.default_rng(7)
    for k in range(26):
        put(graves.grass(1 + k % 3), m, (rng.uniform(-270, 150), rng.uniform(-150, 150), 0), (0, 0, rng.uniform(0, 360)), rng.uniform(0.7, 1.15))
    return (-60, 0, 40), [((-130, -330, 170), (-90, 40, 40), 58), ((60, -230, 70), (30, 0, 25), 52)]


def show_coffin(m):
    put(coffins.carried_coffin(), m, (-40, 150, 112), (0, 0, -8))
    for x in (-128, 0, 128):
        for side in (-1, 1):
            kit.person(230.0, (-40 + x + 14 * side, 150 + 78 * side - 0.14 * x, 0), (0.05, 0.05, 0.05))
    put(coffins.fallen_coffin(), m, (-20, -130, 0), (0, 0, 10))
    return (-10, 10, 60), [((-260, -160, 260), (-40, 150, 115), 40), ((150, -60, 210), (-40, 150, 112), 40), ((-190, -370, 180), (-30, -130, 25), 40), ((210, -330, 230), (-10, -130, 25), 40)]


def show_arm(m):
    for place, turn in (((-120, 30, 0), (0, -80, -70)), ((40, -60, 40), (0, 0, 20))):
        put(graves.arm(), m, place, turn)
        line = graves.GRIP + np.linspace(-34, 60, 5)[:, None] * graves.GRIP_WAY
        put(shapes.hose(line, np.full(5, graves.GRIP_THICK - 0.1), 8, "horn", np.linspace(0, 1, 5)), m, place, turn)
    return (-40, -10, 60), [((-150, -230, 130), (-120, 30, 60), 44), ((130, -170, 110), (125, -45, 40), 40)]


SHOWS = {"loose": show_loose, "long": show_long, "linen": show_linen, "cloth": show_cloth, "face": show_face, "iron": show_iron, "knife": show_knife,
         "neck": show_neck, "grave": show_grave, "coffin": show_coffin, "arm": show_arm}


def look(folder, what):
    for floor in ("dark", "light"):
        shared.stage(floor == "light")
        at, near = SHOWS[what](worn(folder))
        if what != "linen":
            kit.person(place=(290, 40, 0))
        kit.game_camera(800, at)
        kit.picture(folder / f"{what}_game_{floor}.png", (2560, 1440), (0.22, 0.14, 0.78, 0.86))
        for k, (place, towards, wide) in enumerate(near):
            if floor == "dark" or k == 0:
                kit.camera(place, towards, wide)
                kit.picture(folder / f"{what}_near{k}_{floor}.png", (1400, 1000))


def main():
    what, folder, *names = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    if what == "pictures":
        shared.pictures(folder, names, pairs, shapes.BOXES, "death", "rough_shade_cover")
    elif what == "export":
        shared.export(folder, names, {name: make for name, (make, _) in (shapes.MODELS | graves.MODELS | coffins.MODELS).items()}, shapes.further_places, shapes.corner_colours, "death_things")
    for name in (names or SHOWS) if what == "look" else ():
        look(folder, name)


if __name__ == "__main__":
    main()
