"""The models of War's Dagger and Whip: a clay pot, a lash wound round hips and legs, blades along a lash, and a hook.

    python blender_slot.py --background --factory-startup --python war_cunning_gear.py -- <folder of the pictures and models> --kit <own-models' folder>

What each is for stands in `docs/Skill_Looks.md`, "War", at Smoke Bomb, Entangle, Whirlwind of Steel and Whip Swing. They are made of pieces as the signs are
(`war_signs.py`), and `tools/war_cunning_moves.py` holds the words that move them. The blades are those of the whip's post (`war_machines_more.whip_post`), so
that the storm on the player and the one left behind are one thing. No model of an art pack is in them.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from war_parts import unit  # noqa: E402
from war_signs import UP, ZERO, Pieces, told_apart  # noqa: E402

#: How far the lash of blades reaches, in cm: what Whirlwind of Steel strikes.
STORM_CM = 700.0


def clay_pot(seed=701):
    """SMOKE BOMB: a clay pot as large as two fists, held by its middle. A piece of oiled leather is tied over its mouth and stands off below the cord. One piece."""
    p = Pieces(seed)
    p.piece(0, ZERO, 16)
    p.turned((0, 0, -9), UP, [(0, 4.6), (1.0, 6.0), (3.4, 7.9), (6.6, 8.8), (9.6, 8.6), (12.2, 7.2), (14.2, 5.2), (15.6, 4.3), (17.4, 4.1)], around=20, dents=0.02, surface="earth", wear=0.25)
    # THE LEATHER, from its middle over the rim, in under the cord and out again to a torn hem. Its folds begin at the rim.
    a, fold, hem = np.arange(22) / 22 * 2 * np.pi, p.rng.uniform(0, 7, 3), p.rng.uniform(-1.3, 0.8, 22)
    rings = []
    for r, z, deep, torn in ((8.0, 4.6, 0.17, 1), (6.5, 6.0, 0.13, 0.5), (4.6, 7.2, 0.05, 0), (4.6, 8.0, 0.05, 0), (5.5, 9.0, 0.05, 0), (5.1, 10.2, 0.04, 0), (3.2, 10.9, 0.02, 0), (0.4, 11.1, 0, 0)):
        wave = 0.6 * np.sin(5 * a + fold[0]) + 0.4 * np.sin(8 * a + fold[1])
        far = r * (1 + deep * wave)
        rings.append(np.column_stack((np.cos(a) * far, np.sin(a) * far, z + torn * hem + 0.25 * min(1, r / 6) ** 3 * np.sin(3 * a + fold[2]))))
    p.loft(rings, "leather", "leather", wear=[0.3] * 22)
    # THE CORD, three times round the neck and tight, and its two ends.
    a = np.linspace(0, 6 * np.pi, 37)
    p.rope(np.column_stack((np.cos(a) * 4.95, np.sin(a) * 4.95, np.linspace(6.9, 8.4, 37))), 0.45, 5, count=37)
    for way in (1, -1):
        p.rope([(4.9, 0, 7.6), (6.6, 1.0 * way, 7.4), (8.6, 2.6 * way, 5.2), (9.0, 3.2 * way, 2.0)], 0.4, 4, count=5)
    return {"ClayPot": (p, ZERO)}


def legs(at):
    """HOW THICK A LEG IS so many cm above the floor, and how far its middle is from the body's: both in cm. Above 84 they grow together into the hips."""
    return np.interp(at, (10, 35, 50, 70, 84, 100), (5.6, 7.0, 7.4, 8.8, 11.0, 13.6)), np.interp(at, (10, 70, 84, 100), (10.5, 10.5, 8.0, 3.5))


def wound_lash(seed=711):
    """ENTANGLE: dark leather wound round hips and legs from 16 to 96 cm. Zero is on the floor between the feet. Four windings (pieces 0 to 3, from below), and
    the lash's end that hangs from the uppermost (4). ONE LASH: each winding goes on where the one below it ends, twice round, aslant and across itself. Level
    rings looked like a wire spring, and windings with ends of their own like four hoops."""
    p = Pieces(seed)
    joints, turn_on = (18, 37, 57, 77, 92), np.radians(200)
    for k, (turns, leans) in enumerate(((2.15, 7.0), (1.9, -8.5), (2.1, 8.5), (2.1, -6.5))):
        a = turn_on + np.linspace(0, turns * 2 * np.pi, 33)
        turn_on, on, middle = a[-1], np.linspace(-1, 1, 33), (joints[k] + joints[k + 1]) / 2
        # THE SECOND TIME ROUND LEANS THE OTHER WAY, and lies on the first where they cross.
        at = middle + (joints[k + 1] - joints[k]) / 2 * on - leans * np.cos(a) * np.sin(np.pi * on)
        p.piece(k, (0, 0, middle), 26)
        # TIGHT ROUND TWO LEGS BELOW AND THE HIPS ABOVE: round each leg's outer side, and straight over the gap between them.
        thick, apart = legs(at)
        c, s = np.abs(np.cos(a)), np.abs(np.sin(a))
        r = np.where(thick * s <= apart * c, thick / np.maximum(c, 1e-6), apart * s + np.sqrt(np.maximum(thick**2 - (apart * c) ** 2, 0)))
        # WITH ROOM for the five times it is drawn tighter, and for what a soldier wears.
        r += 2.7 + 2.2 * np.exp(-(((on - 0.35) / 0.35) ** 2))
        way = np.column_stack((np.cos(a) * r, np.sin(a) * r, at))
        # FLAT ON THE BODY: 5 cm of plaited leather, 2 thick, its edges rounded.
        ahead = unit(np.gradient(way, axis=0))
        off = unit(np.cross(ahead, UP))
        off *= np.sign((off * way * (1, 1, 0)).sum(1, keepdims=True))
        up, turn = np.cross(off, ahead), np.arange(6) / 6 * 2 * np.pi
        size = (1 + p.rng.uniform(-0.05, 0.05, (33, 6)))[..., None]
        p.loft(way[:, None] + size * (2.5 * np.cos(turn)[None, :, None] * up[:, None] + 1.05 * np.sin(turn)[None, :, None] * off[:, None]), "leather", "leather")
        if k == 3:
            end = np.array((np.cos(a[-1]) * r[-1], np.sin(a[-1]) * r[-1], at[-1]))
    out = unit(end * (1, 1, 0))
    p.piece(4, end, 46, np.degrees(np.arctan2(out[1], out[0])))
    p.rope([end, end + out * 3 + np.array((0, 0, -9.0)), end + out * 4.5 + np.array((0, 0, -26.0)), end + out * 3 + np.array((0, 0, -44.0))], 1.6, 5, count=9, surface="leather")
    return {"WoundLash": (p, ZERO)}


def bladed_lash(seed=721):
    """WHIRLWIND OF STEEL: 7 m of lash along +x in one bow that trails, blades along it. Zero is the hand. Piece 0 is the leather, 1 to 14 a blade each, from
    the hand outward; each hangs where it is tied."""
    p = Pieces(seed)
    a = np.linspace(0, 1, 17)
    way = np.column_stack((STORM_CM * a * np.cos(0.62 * a), STORM_CM * a * np.sin(0.62 * a), -12 * np.sin(np.pi * a) - 8 * a))
    p.piece(0, ZERO, STORM_CM)
    p.rope(way, 1.8, 5, count=46, surface="leather", sway=True)
    fine = np.column_stack([np.interp(np.linspace(0.13, 1, 14), a, way[:, k]) for k in range(3)])
    ahead = unit(np.gradient(fine, axis=0))
    for k in range(14):
        root, side = fine[k], unit(np.cross(UP, ahead[k]))
        p.piece(k + 1, root, 24, np.degrees(np.arctan2(ahead[k][1], ahead[k][0])))
        p.blade([root - ahead[k] * 13, root - ahead[k] * 5, root + ahead[k] * 21], (3.6, 7.8, 0.3), 2.0, side, 5, both=True, nicks=0.05, surface="iron" if k % 3 == 0 else "steel")
        p.band(root - ahead[k] * 9, ahead[k], 4.4, 3.6, 5, 0.6, nailed=())
    return {"BladedLash": (p, ZERO)}


def hook(seed=731):
    """WHIP SWING: a forged hook on the lash's end, 24 cm, that bites an enemy's shoulder. Zero is its point, +x leads back to the hand; the lash is one more
    piece (1) of 100 cm along +x, which the game makes as long as it has to be."""
    p = Pieces(seed)
    p.piece(0, ZERO, 36)
    # ONE SWEEP from its point, up and over, down into the shank: smooth, thickest over the bend.
    way = [(0, 0, 0), (0.5, 0, 5.2), (4.2, 0, 11.0), (10.2, 0, 13.2), (16.2, 0, 11.2), (20.4, 0, 6.2), (24.6, 0, 1.6), (30.2, 0, 0)]
    thick = (1.1, 2.0, 3.2, 3.7, 3.5, 3.0, 2.7, 2.6)
    p.iron(way, thick, thick, (0, 1, 0), 0.7, 2.7, 0.06)
    # A BARB, split off its inner side behind the point and leaning back.
    p.blade([(0.1, 0, 1.2), (1.3, 0, 3.4), (4.4, 0, 5.6)], (0.8, 2.0, 0.2), 1.3, (1, 0, -1), 5, nicks=0.02, surface="steel")
    p.hoop((32.4, 0, 0), (0, 1, 0), 3.4, 1.1, 1.5, 12)
    p.coil((35, 0, 0), (1, 0, 0), 7, 1.9, 4, 0.7, 4, 8)
    p.piece(1, (36, 0, 0), 100)
    p.rope([(36, 0, 0), (70, 0, 0), (136, 0, 0)], 1.6, 6, count=13, surface="leather")
    return {"Hook": (p, ZERO)}


def smoke():
    """SMOKE BOMB'S CLOUD: three level sheets, one over another, 100 cm in radius, that the game makes as wide as the cloud. Nothing of it is thick: what is seen
    of the smoke is worked out at its corners and between them. Pieces 0 to 2, from below."""
    p = Pieces(741)
    round_ = np.linspace(0, 2 * np.pi, 49)[:-1]
    for k, high in enumerate((9, 24, 41)):
        p.piece(k, (0, 0, high), 101)
        # THE RINGS RUN FROM THE MIDDLE OUTWARD, seen from above, and lie close enough that a hole a step wide is round (it is worked out at the corners).
        p.loft([np.column_stack((np.cos(round_) * r, np.sin(round_) * r, 0 * round_ + high)) for r in (1.5, *np.linspace(6, 100, 17))], "cloth", seen_from=(0, 0, 1))
    return {"LyingSmoke": (p, ZERO)}


def gear():
    return clay_pot() | smoke() | wound_lash() | bladed_lash() | hook()


#: The most triangles each may have. One player has one of each; of the wound lash there may be twelve.
MOST = {"ClayPot": 1400, "LyingSmoke": 5000, "WoundLash": 1800, "BladedLash": 3000, "Hook": 1200}
#: From how many degrees an edge is drawn sharp, where that is not 38: a lash of six sides is round, not square.
SHARP = {"ClayPot": 62, "WoundLash": 65, "Hook": 62}
CLOTHED = ("ClayPot",)


def count():
    for name, (pile, _) in gear().items():
        low, high = pile.size()
        print(f"{name}: {pile.triangles()} triangles of {MOST[name]}, {int(max(t[:, 0].max() for t in pile.pieces)) + 1} pieces, {np.round(low)} to {np.round(high)} cm")


def in_grey(folder, models):
    """EACH ALONE IN PLAIN GREY, before colour can hide a poor form: from four sides, from above and from below. `models` is name -> [(thing, where it stands)]."""
    import bpy
    from blender_kit import background, camera, plain
    from mathutils import Matrix, Vector

    scene, layer = bpy.context.scene, bpy.context.view_layer
    before, layer.material_override = set(scene.objects), plain("grey", (0.30, 0.30, 0.30), 0.6)
    background((0.6, 0.65, 0.75), 0.35)
    for at, strength in (((-0.7, -1.0, 1.1), 3.2), ((1.0, -0.3, 0.2), 0.7)):
        data = bpy.data.lights.new("sun", "SUN")
        data.energy, data.angle = strength, 0.12
        sun = bpy.data.objects.new("sun", data)
        sun.rotation_euler = (-Vector(at)).to_track_quat("-Z", "Y").to_euler()
        scene.collection.objects.link(sun)
    for thing in before:
        thing.hide_render = True
    turned = [Matrix.Rotation(np.radians(20), 4, "X") @ Matrix.Rotation(np.radians(k * 90), 4, "Z") for k in range(4)]
    turned += [Matrix.Rotation(np.radians(k), 4, "X") for k in (90, -90)]
    for name, parts in models.items():
        corners = np.vstack([np.array([v.co for v in thing.data.vertices]) + at for thing, at in parts])
        middle = (corners.min(0) + corners.max(0)) / 2
        wide = 2.1 * np.linalg.norm(corners - middle, axis=1).max()

        def show(spots, size, word, across, parts=parts, name=name):
            made = []
            for turn, where, about in spots:
                for thing, at in parts:
                    copy = thing.copy()
                    copy.hide_render = False
                    copy.matrix_world = Matrix.Translation(where) @ turn @ Matrix.Translation(np.asarray(at, float) - about)
                    scene.collection.objects.link(copy)
                    made.append(copy)
            eye = camera((0, -3000, 0), (0, 0, 0))
            eye.data.type, eye.data.ortho_scale = "ORTHO", across
            machines_taken(folder, f"grey_{name}{word}", size)
            for copy in made:
                bpy.data.objects.remove(copy)

        spots = [(turn, ((k % 3 - 1) * wide, 0, (0.5 - k // 3) * wide), middle) for k, turn in enumerate(turned)]
        show(spots, (1800, 1200), "", 3 * wide)
        if wide > 600:
            # OF A LONG ONE ALSO A METRE AND A HALF OF IT, four metres out.
            far = np.linalg.norm(corners[:, :2], axis=1)
            about = corners[np.abs(far - 400) < 25].mean(0)
            show([(turned[0], (0, 0, 40), about), (turned[4], (0, 0, -40), about)], (1800, 1200), "_near", 160)
        if name == "Hook":
            # THE HOOK WITHOUT ITS LASH, or it is a few points wide.
            about = corners.min(0) + (21, 3, 9)
            show([(turned[0], (0, 0, 9), about), (turned[4], (0, 0, -9), about)], (1800, 1200), "_near", 50)
    layer.material_override = None
    for thing in set(scene.objects) - before:
        bpy.data.objects.remove(thing)
    for thing in before:
        thing.hide_render = False


def machines_taken(folder, name, size):
    import war_machines

    war_machines.taken(folder, name, size)


def main():
    arguments = sys.argv[sys.argv.index("--") + 1:]
    folder = pathlib.Path(arguments[0]).resolve()
    sys.path.append(arguments[arguments.index("--kit") + 1])
    import war_machines as machines
    from war_machines_more import MORE
    from blender_kit import camera, fresh_scene, game_camera, person, use_graphics_card

    fresh_scene()
    war, cloth = machines.surface(folder), machines.surface(folder, True)
    # WHERE EACH STANDS IN THE PICTURE, and which way round (degrees about z).
    places = {"ClayPot": (-300, -34, 104, 0), "WoundLash": (-160, 0, 0, -90), "BladedLash": (0, 0, 118, -65), "Hook": (150, 0, 130, 180)}
    use_graphics_card(96)
    alone = {}
    for name, (pile, middle) in gear().items():
        thing = machines.build(name, pile, np.asarray(middle, float), cloth if name in CLOTHED else war, SHARP.get(name, 38))
        told_apart(thing, pile)
        machines.save_fbx(thing, folder)
        alone[name] = [(thing, np.asarray(middle, float))]
    # THE CLOUD HAS NO FORM OF ITS OWN: the game's material makes it.
    cloud = alone.pop("LyingSmoke")[0][0]
    # BESIDE THREE FINISHED MACHINES, which are the measure.
    finished = {}
    for name in ("DroppedAxe", "SpikePost", "WhipPost"):
        finished[f"finished_{name}"] = [(machines.build(f"{name}_{part}", pile, np.asarray(middle, float), war, 38), np.asarray(middle, float))
                                        for part, (pile, middle) in MORE[name]().items()]
    in_grey(folder, alone | finished)
    for thing in [cloud] + [thing for parts in finished.values() for thing, _ in parts]:
        thing.hide_render = True
    for name, (x, y, z, faces) in places.items():
        thing = alone[name][0][0]
        thing.location = (x, y, z)
        thing.rotation_euler = (0, 0, np.radians(faces))
    for x in (-300, -160, 0, 162):
        person(place=(x, 0, 0))
    machines.dark_floor()
    machines.two_lamps()
    game_camera(800, (-20, -80, 60))
    machines.taken(folder, "cunning_gear_game", (2560, 1440))
    for number, (name, eye, at) in enumerate((("ClayPot", (-330, -190, 170), (-300, -34, 104)), ("WoundLash", (-160, -230, 170), (-160, 0, 55)),
                                              ("BladedLash", (190, -560, 260), (110, -260, 100)), ("Hook", (95, -150, 170), (150, 0, 125)))):
        camera(eye, at, 55)
        machines.taken(folder, f"cunning_gear_near_{number + 1}_{name}", (1200, 900))


if __name__ == "__main__":
    if "--" in sys.argv:
        main()
    else:
        count()
