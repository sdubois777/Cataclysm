"""The Void Nexus, the Void's boss: a FIRST PICTURE to judge its shape by, not yet a body for the game.

    blender --background --factory-startup --python void_nexus.py -- <folder outside the repository> [game] [behind] [near] [claws]

It has no legs, because it never walks: its trunk grows out of the floor and breaks up into arms that lie on it. Its chest is
one mouth, wide enough for a person and turned up towards the player, with rings of teeth down into the throat. Eyes cover the
hump over it, one of them far larger than the rest. Two long arms, each wound out of three strands, end in claws for its blows.
The front is towards minus y. The lengths here are a size of their own: `main` brings the whole creature to `TALL`.

It is made from the Voidling's own skin, eyes, teeth and tentacles, because Voidlings climb out of its floor.
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import numpy as np  # noqa: E402
import pieces  # noqa: E402
import voidling_game as game  # noqa: E402
from field import Ball, Field, Tube, noise, ridges, spline  # noqa: E402

bpy = kit.bpy
#: How high it stands in the game, tentacles and all, and how far from its middle anything lies on the floor, in centimetres. Its blows are
#: marked on the floor out to 600, and no mark may be hidden.
TALL, FLOOR = 720.0, 350.0
#: The highest that anything reaches in this script's own lengths, and with it the farthest on the floor.
TOP = 420.0
FAR = FLOOR * TOP / TALL
TILT = np.radians(40)
OUT, BACK, SIDE = np.array((0, -np.cos(TILT), np.sin(TILT))), np.array((0, np.sin(TILT), np.cos(TILT))), np.array((1.0, 0, 0))
# THE WHOLE BODY LEANS BACK over its trunk: the camera looks down past its front at a player who stands 4 m behind it.
MOUTH, WIDE, HIGH = np.array((0, -74, 228.0)), 92.0, 70.0
#: How many teeth in each ring, how deep below the lip, how long, and how wide the throat is there against the lip. IT NARROWS FROM RING TO
#: RING by about as much as a tooth reaches inward, or the first ring would hide all the others.
TEETH = ((36, 4, 34, 0.90), (36, 30, 30, 0.72), (32, 56, 26, 0.55), (26, 82, 21, 0.40), (20, 106, 16, 0.27))
LEFT_ARM = ((112, 40, 292), (184, 30, 280), (208, -10, 190), (146, -72, 104), (106, -90, 58))
RIGHT_ARM = ((-112, 42, 288), (-170, 42, 252), (-188, 8, 166), (-136, -54, 92), (-104, -76, 52))


def lip(turn, scale=1.0, sink=0.0):
    turn = np.asarray(turn, float)[..., None]
    uneven = 1 + 0.07 * np.sin(3 * turn + 0.7) + 0.05 * np.sin(5 * turn)
    return MOUTH + scale * uneven * (WIDE * np.cos(turn) * SIDE + HIGH * np.sin(turn) * BACK) + OUT * (7 * np.sin(turn * 4 + 1) - sink)


def hollow():
    return [Ball(MOUTH - OUT * sink, (WIDE * share, HIGH * share, 30), (40, 0, 0)) for _, sink, _, share in TEETH] + [Ball(MOUTH - OUT * 128, (21, 17, 30), (40, 0, 0))]


def wound(points, radii, seed):
    """Three strands wound round one line."""
    line = spline(points, 40)
    along = np.gradient(line, axis=0)
    along /= np.linalg.norm(along, axis=1, keepdims=True)
    a = np.cross(along, (0.1, 1.0, 0.2))
    a /= np.linalg.norm(a, axis=1, keepdims=True)
    b = np.cross(along, a)
    thick = np.interp(np.linspace(0, 1, 40), np.linspace(0, 1, len(radii)), radii)
    for strand in range(3):
        turn = strand * 2.1 + seed + np.linspace(0, 6.2, 40)
        yield Tube(line + (0.52 * thick)[:, None] * (np.cos(turn)[:, None] * a + np.sin(turn)[:, None] * b), thick * (0.66, 0.56, 0.60)[strand])


def body():
    f = Field((-300, -260, -8), (300, 220, 440), 2.2, far=60)
    # the trunk: narrow over the floor, and spread into roots where it leaves it
    f.add(Ball((0, 46, 232), (136, 112, 122)), 30)
    f.add(Ball((16, 80, 308), (112, 88, 80), (14, 8, 0)), 40)
    f.add(Ball((0, 20, 118), (82, 76, 96)), 50)
    f.add(Ball((0, 12, 22), (102, 98, 54)), 50)
    # the flesh round the mouth, which its hollow is cut out of
    f.add(Ball(MOUTH - OUT * 52 - BACK * 6, (WIDE * 1.18, HIGH * 1.22, 74), (40, 0, 0)), 34)
    for k in range(11):
        a = k / 11 * 2 * np.pi + 0.25 * np.sin(k * 2.3)
        way = np.array((np.sin(a), np.cos(a), 0))
        far = 100 + 17 * np.sin(k * 1.9)
        f.add(Tube(spline((way * 46 + (0, 8, 150), way * 72 + (0, 8, 62), way * far + (0, 8, 14), way * (far + 38) + (0, 8, 2)), 14), np.linspace(30, 12, 14)), 14)
    for points, radii, seed in ((LEFT_ARM, (52, 50, 44, 34, 30), 0.0), (RIGHT_ARM, (42, 36, 29, 23, 21), 1.0)):
        for strand in wound(points, radii, seed):
            f.add(strand, 7)
    for (*_, wrist), big in ((LEFT_ARM, 1.12), (RIGHT_ARM, 0.90)):
        f.add(Ball(np.array(wrist, float) + (0, 0, 2), (31 * big, 31 * big, 21 * big)), 12)
    # folds that hang under the mouth
    for x, z, wide, turn in ((14, 150, 84, 7), (-16, 122, 78, -9), (12, 94, 70, 12)):
        f.add(Ball((x, -34, z), (wide, 34, 20), (20, turn, 0)), 9)
    # the bare spine down its back
    for k in range(9):
        p, away = f.hit((8 * np.sin(k), 215, 120 + 30 * k), (0, -1, 0))
        f.add(Tube(spline((p - away * 8, p + away * 14, p + away * 22 + (0, 0, 12)), 6), np.linspace(15, 3, 6)), 6)
    # strands of flesh that hold the lip
    for turn, end in ((0.2, (128, 4, 258)), (0.95, (92, 14, 344)), (2.2, (-84, 14, 344)), (2.95, (-128, 8, 258)), (3.7, (-86, -38, 150)), (4.4, (-34, -56, 126)),
                      (5.1, (40, -56, 124)), (5.75, (90, -38, 152))):
        a = lip(turn, 1.02)
        f.add(Tube(spline((a, (a + np.array(end)) / 2 + OUT * 12, end), 9), 9 + 3 * np.sin(np.linspace(0, 6, 9))), 12)
    round_ = np.linspace(0, 2 * np.pi, 50)
    f.add(Tube(lip(round_), 14 + 3 * np.sin(round_ * 5 + 1)), 14)
    for shape in hollow():
        f.cut(shape, 7)
    return f


def fine_body(f):
    corners, faces = kit.quads_of(f)
    away = f.slope(corners)
    ring = corners - MOUTH
    deep = -(ring @ OUT)
    inside = np.clip((6 - np.min([shape(corners) for shape in hollow()], axis=0)) / 7, 0, 1) * np.clip((deep + 12) / 16, 0, 1)
    to_lip = np.min([np.linalg.norm(corners - p, axis=1) for p in lip(np.linspace(0, 2 * np.pi, 60))], axis=0)
    rim = np.exp(-np.clip(to_lip - 14, 0, None) / 26.0)
    sinew = ridges(corners * (1, 1, 0.3), 19, 1, 3)
    folds = ridges(corners + 8 * np.sin(corners[:, ::-1] / 21), 30, 6, 3)
    warts = np.clip(noise(corners, 9, 4) - 0.35, 0, 1) * np.clip(noise(corners, 60, 5) * 3, 0, 1)
    turn = np.arctan2(ring @ BACK / HIGH, ring @ SIDE / WIDE)
    lift = 5.0 * (sinew - 0.62) * (1 - inside) + 3.2 * (folds - 0.62) + 5 * warts * (1 - inside) + 1.4 * np.sin(turn * 34) * inside
    for _, sink, *_ in TEETH:
        lift += 4.5 * np.exp(-(((deep - sink) / 5) ** 2)) * inside
    shade = f.shade(corners, away, (6, 13, 27))
    corners = corners + away * lift[:, None]
    corners[:, 2] = np.maximum(corners[:, 2], -3)
    return pieces.Fine(corners, faces, {"open": np.clip(shade - 0.5 * np.clip(0.55 - sinew, 0, 1), 0, 1), "flesh": inside, "pale": rim * (1 - inside),
                                        "throat": np.clip((deep - 50) / 80, 0, 1) ** 1.4 * inside, "tip": np.zeros(len(corners))}, "skin")


def fine_claw(chipped):
    """A claw of horn, `pieces.TOOTH_LONG` long: flat at its sides, ridged across where it grew, and worn or broken at its point."""
    long, end = pieces.TOOTH_LONG, 0.88 if chipped else 1.0
    t, a = np.linspace(0, end, 260), 2 * np.pi * np.arange(72) / 72
    tt, aa = np.meshgrid(t, a, indexing="ij")
    r = 0.80 * np.interp(tt, (0, 0.08, 0.22, 0.55, 0.85, 1), (0.95, 1.12, 0.95, 0.62, 0.26, 0.03))
    round_ = np.stack((np.cos(aa) * 2, np.sin(aa) * 2, tt * long), -1)
    grown = np.sin(tt * 62 + 2.5 * noise(round_, 2.2, 3)) * np.clip(1.1 - 1.3 * tt, 0, 1)
    grooves = ridges(np.stack((np.cos(aa) * 3, np.sin(aa) * 3, tt * 1.2), -1), 0.8, 5, 2) - 0.6
    bite = np.clip(noise(round_ * (1, 1, 0.8), 1.1, 9) - 0.42, 0, 1) * np.clip(tt * 2.5 - 0.7, 0, 1)
    r = r * (1 + 0.055 * grown + 0.10 * grooves - 0.9 * bite)
    p = np.stack((0.78 * r * np.cos(aa), r * np.sin(aa), tt * long), -1)
    if chipped:
        # broken off aslant, so that what is left still ends in a sharp edge
        last = np.clip((tt - 0.80) / 0.07, 0, 1)
        p[..., 2] += last * (0.55 * np.cos(aa) + 0.5 * noise(np.stack((np.cos(aa) * 2, np.sin(aa) * 2, 0 * aa), -1), 1.0, 6))
        p[..., :2] *= (1 - np.clip((tt - 0.87) / 0.01, 0, 1) * 0.98)[..., None]
    p[..., 1] += 0.42 * long * tt**2
    return pieces.Fine(p.reshape(-1, 3), pieces.grid_faces(260, 72), {"tip": tt.ravel(), "bare": np.clip(bite * 6 + chipped * np.clip((tt - 0.85) / 0.02, 0, 1), 0, 1).ravel()}, "horn")


def horn_material():
    """Dark horn, black where it leaves the finger; only the worn point and a fresh break are paler."""
    n = kit.Nodes("fine_horn")
    along, bare, streaks = n.layer("tip"), n.layer("bare"), n.noise(0.5, 5, 0.65, (1, 1, 0.10))
    colour = n.mix((0.006, 0.005, 0.006), (0.040, 0.031, 0.025), n.fit(along, 0.12, 0.75))
    colour = n.mix(colour, (0.115, 0.090, 0.066), n.math("MULTIPLY", n.fit(along, 0.55, 1.0), n.fit(streaks, 0.45, 0.70)))
    colour = n.mix(colour, (0.150, 0.120, 0.090), n.math("MULTIPLY", bare, 0.7))
    n.set(Base_Color=colour, Roughness=n.fit(streaks, 0.3, 0.7, 0.30, 0.62), Emission_Strength=0.0)
    n.set(Normal=n.bump(streaks, 0.10))
    return n.material


def fang_material(light):
    """The Voidling's tooth, dirtier: black far up from the gum, brown in its cracks, and no two of the same tone."""
    n = kit.Nodes("fine_fang")
    along, streaks, dirt = n.layer("tip"), n.noise(0.7, 5, 0.65, (1, 1, 0.12)), n.noise(2.2, 5, 0.6)
    own = n.tree.nodes.new("ShaderNodeObjectInfo").outputs["Random"]
    pale = n.mix([0.33 * light, 0.26 * light, 0.17 * light], [0.56 * light, 0.49 * light, 0.36 * light], own)
    colour = n.mix([0.085 * light, 0.050 * light, 0.028 * light], pale, n.fit(along, 0.22, 0.78))
    colour = n.mix(colour, (0.050, 0.028, 0.018), n.fit(streaks, 0.48, 0.66, 0, 0.85))
    colour = n.mix(colour, (0.030, 0.018, 0.016), n.math("MULTIPLY", n.fit(dirt, 0.44, 0.62), n.fit(along, 1.0, 0.35, 0.25, 0.9)))
    bone = n.math("ADD", along, n.fit(streaks, 0.3, 0.7, -0.05, 0.05))
    colour = n.mix((0.010, 0.007, 0.009), colour, n.fit(bone, 0.17, 0.30))
    n.set(Base_Color=colour, Roughness=n.fit(streaks, 0.3, 0.7, 0.22, 0.60), Emission_Strength=0.0)
    n.set(Normal=n.bump(streaks, 0.07))
    return n.material


class Scene:
    """Every eye and tooth is one shape set down many times; every tentacle is a shape of its own."""

    def __init__(self):
        self.looks = {"skin": game.skin_material(), "eye": game.eye_material(), "horn": horn_material(), **{ring: fang_material(light) for ring, light in game.BONE.items()}}
        # THE VOIDLING'S LIGHT IS A NUMBER, which the game's material colours. Here it is drawn at once.
        for look, colour in (("skin", (0.36, 0.09, 1.0)), ("eye", (0.42, 0.13, 1.0))):
            for node in self.looks[look].node_tree.nodes:
                if node.type == "BSDF_PRINCIPLED":
                    node.inputs["Emission Color"].default_value = (*colour, 1)
        self.meshes, self.long = {}, pieces.fine_round("tentacle", 300, 48)[0]
        # ITS LAST TENTH RUNS OUT TO A POINT: the piece itself ends in a flat cut, which shows at this size.
        self.long.corners[:, :2] *= np.sqrt(np.clip((1 - self.long.corners[:, 2:] / pieces.LONG) / 0.1, 0, 1))
        # A FINGER is a tentacle without the wide foot, which would stand out of the narrow wrist.
        along = self.long.corners[:, 2:] / pieces.LONG
        slim = np.hstack((self.long.corners[:, :2] / (1 + 1.5 * np.exp(-along / 0.032)) * (0.8 + 0.9 * along), self.long.corners[:, 2:]))
        self.finger = pieces.Fine(slim, self.long.faces, self.long.layers, "skin")

    def make(self, fine, corners=None):
        thing = kit.new_mesh(fine.look, fine.corners if corners is None else corners, fine.faces)
        for name, values in fine.layers.items():
            kit.paint(thing, name, values)
        thing.data.materials.append(self.looks[fine.look])
        return thing

    def set_down(self, kind, place, out, size, turn=0.0):
        eye = kind.startswith("eye")
        if kind not in self.meshes:
            claw = kind.startswith("claw")
            first = [self.make(fine) for fine in (pieces.fine_eye(kind, kit.quads_of) if eye else [fine_claw(kind == "claw_chipped")] if claw else pieces.fine_round(kind))]
            self.meshes[kind] = [thing.data for thing in first]
            for thing in first:
                bpy.data.objects.remove(thing)
        whole = np.eye(4)
        whole[:3, :3], whole[:3, 3] = pieces.frame(out, turn) * size / (pieces.EYE if eye else pieces.TOOTH_LONG), place
        for mesh in self.meshes[kind]:
            thing = bpy.data.objects.new(kind, mesh)
            thing.matrix_world = kit.Matrix(whole.tolist())
            bpy.context.scene.collection.objects.link(thing)

    def tentacle(self, path, thick, finger=False):
        kind = self.finger if finger else self.long
        self.make(kind, pieces.bent(kind, spline(path, 60), thick))


def teeth(scene, f, rng):
    for ring, (count, sink, long, _) in enumerate(TEETH):
        middle = MOUTH - OUT * sink
        for k in range(count):
            turn = (k + 0.5 * (ring % 2) + rng.uniform(-0.16, 0.16)) / count * 2 * np.pi
            fault = rng.random()
            if fault < (0.09 if ring else 0.03):
                continue
            root, wall = f.hit(middle, np.cos(turn) * WIDE * SIDE + np.sin(turn) * HIGH * BACK)
            inward = middle - root
            room = np.linalg.norm(inward)
            lean = inward / room + OUT * 0.12 + rng.normal(0, 0.26 if fault < 0.22 else 0.10, 3)
            lean = lean / np.linalg.norm(lean)
            lean = lean + wall * max(0.0, 0.5 - lean @ wall)
            lean /= np.linalg.norm(lean)
            size = min(long, 0.6 * room) * (rng.uniform(0.45, 0.70) if rng.random() < 0.28 else rng.uniform(0.80, 1.28))
            x, y, _ = pieces.frame(lean).T
            broken = ring < 2 and rng.random() < 0.16
            scene.set_down("tooth_broken" if broken else "tooth" if not ring else f"tooth_{ring + 1}", root - lean * 0.12 * size, lean, size, np.arctan2(OUT @ x, -(OUT @ y)))


def eyes(scene, f, rng):
    taken = []

    def eye(centre, turns, rises, size):
        for _ in range(60):
            a, b = np.radians(rng.uniform(*turns)), np.radians(rng.uniform(*rises))
            towards = -np.array((np.sin(a) * np.cos(b), -np.cos(a) * np.cos(b), np.sin(b)))
            p, n = f.hit(np.array(centre) - towards * 215, towards, 400)
            off = p - MOUTH
            if np.hypot(off @ SIDE / WIDE, off @ BACK / HIGH) < 1.30 or any(np.linalg.norm(p - q) < (size + r) * 1.4 for q, r in taken):
                continue
            taken.append((p, size))
            scene.set_down("eye_half" if size > 14 else str(rng.choice(("eye_open", "eye_half", "eye_slit"), p=(0.2, 0.45, 0.35))), p, n, size, rng.uniform(-0.4, 0.4))
            return

    hump = (12, 68, 292)
    eye(hump, (4, 12), (44, 50), 30)
    for _ in range(7):
        eye(hump, (-75, 75), (18, 78), rng.uniform(12, 17))
    for _ in range(22):
        eye(hump, (-140, 140), (-10, 85), rng.uniform(4.5, 8.5))
    for middle in (LEFT_ARM[2], RIGHT_ARM[2], LEFT_ARM[1]):
        eye(middle, (-60, 60), (0, 60), rng.uniform(7, 10))


def tentacles(scene, f, rng):
    # THOSE THAT LIE ON THE FLOOR, flat, and wind to one side rather than reach out
    for k in range(15):
        a = np.pi * 2 * (k + rng.uniform(-0.25, 0.25)) / 15
        way = np.array((np.sin(a), np.cos(a), 0))
        reach, bend = rng.uniform(0.80, 0.98) * FAR, rng.choice((-1, 1)) * rng.uniform(0.35, 1.0)
        thick = rng.uniform(13, 21)
        row = [way * 58 + (0, 8, 74), way * 92 + (0, 8, 38)]
        for t in np.linspace(0.15, 1, 9):
            turned = a + bend * 0.95 * t * t + 0.05 * np.sin(7 * t + k)
            out = 104 + (reach - thick - 104) * np.sin(t * np.pi / 2)
            row.append(out * np.array((np.sin(turned), np.cos(turned), 0)) + (0, 0, thick * (1 - 0.82 * t) + 1))
        scene.tentacle(row, thick)
    # THOSE ON ITS BACK bend to the sides and hang: they count in its height
    for k in range(17):
        a = np.radians(np.interp(k, (0, 16), (58, 302)) + rng.uniform(-6, 6))
        way = np.array((np.sin(a), -np.cos(a), 0))
        high = np.radians(rng.uniform(5, 40))
        towards = way * np.cos(high) + np.array((0, 0, np.sin(high)))
        p, _ = f.hit(np.array((12, 68, 272)) + towards * 215, -towards, 400)
        long, bend = rng.uniform(100, 175), rng.uniform(-1, 1)
        row, here, go = [p - towards * 14], p, towards + (0, 0, 0.30)
        for t in np.linspace(0, 1, 9):
            row.append(np.array((here[0], here[1], min(here[2], TOP - 9))))
            go = go + np.array((np.cos(a), np.sin(a), 0)) * bend * 0.30 * np.sin(4 * t + k) + np.array((0, 0, 0.10 - 0.62 * t))
            go /= np.linalg.norm(go)
            here = here + go * long / 9
        scene.tentacle(row, 5 + long * 0.030)
    # and thin ones from its lower lip
    for turn in np.linspace(np.pi * 1.12, np.pi * 1.88, 9):
        p = lip(turn, 1.10, 6)
        fall = rng.uniform(45, 105)
        scene.tentacle([p + BACK * 6, p + OUT * 10, p + OUT * 16 - (0, 0, fall * 0.4), p + OUT * 8 + (rng.uniform(-16, 16), 0, -fall)], rng.uniform(5, 8))


def claws(scene, rng):
    chipped = {(0, 1), (1, 2)}
    for hand, (arm, big) in enumerate(((LEFT_ARM, 1.12), (RIGHT_ARM, 0.90))):
        wrist, way = np.array(arm[-1], float), np.array(arm[-1], float) - arm[-2]
        flat = np.array((wrist[0], wrist[1] * 1.6, 0)) + 40 * np.array((way[0], way[1], 0)) / np.hypot(*way[:2])
        flat /= np.linalg.norm(flat)
        aside = np.array((flat[1], -flat[0], 0))
        for n, spread in enumerate((-1.05, -0.38, 0.30, 0.98)):
            go = flat * np.cos(spread) + aside * np.sin(spread)
            kind, size, out = "claw_chipped" if (hand, n) in chipped else "claw", rng.uniform(46, 55) * big, go * 0.62 - (0, 0, 0.50)
            # THE POINT RESTS ON THE FLOOR: a claw set lower goes through it and looks cut off.
            low = (fine_claw(kind == "claw_chipped").corners @ pieces.frame(out, np.pi).T)[:, 2].min() * size / pieces.TOOTH_LONG
            knuckle, end = wrist + go * 22 * big + (0, 0, 17 * big), wrist + go * 36 * big
            end[2] = 0.8 - low - 9 * big
            scene.tentacle([wrist + go * 4, wrist + go * 13 * big + (0, 0, 11 * big), knuckle, (knuckle + end) / 2 + go * 4 * big, end + go * 5 * big - (0, 0, 6)], 13 * big, finger=True)
            scene.set_down(kind, end - go * 6 * big + (0, 0, 9 * big), out, size, np.pi)
            print(f"OM1 claw {hand} {n}: its root {end[2] + 9 * big:.0f} above the floor, the wrist {wrist[2]:.0f}")


def room_light():
    """The boss's round black room: a floor of 36 metres, dark, and light from high above on one side."""
    a = np.linspace(0, 2 * np.pi, 96, endpoint=False)
    floor = kit.new_mesh("floor", [(1800 * np.cos(k), 1800 * np.sin(k), 0) for k in a], [tuple(range(96))], False)
    floor.data.materials.append(kit.plain("floor", (0.020, 0.018, 0.021), 0.7))
    kit.lamp((-900, -500, 1500), (0, 0, 200), 700, 5200, (1.0, 0.95, 0.9))
    kit.lamp((1000, 900, 1200), (0, 0, 200), 600, 2600, (0.72, 0.74, 1.0))
    kit.background((0.45, 0.45, 0.52), 0.20)


def bring_to_its_size():
    """The whole creature `TALL` high, and what it then measures."""
    def corners():
        for thing in bpy.context.scene.objects:
            yield thing, np.array([thing.matrix_world @ kit.Vector(c) for c in thing.bound_box])
    top = max(box[:, 2].max() for _, box in corners())
    grow = kit.Matrix.Scale(TALL / top, 4)
    for thing in bpy.context.scene.objects:
        thing.matrix_world = grow @ thing.matrix_world
    bpy.context.view_layer.update()
    low = 0.0
    for thing in bpy.context.scene.objects:
        flat = np.empty(len(thing.data.vertices) * 3)
        thing.data.vertices.foreach_get("co", flat)
        whole = np.array(thing.matrix_world)
        points = flat.reshape(-1, 3) @ whole[:3, :3].T + whole[:3, 3]
        low = max(low, np.hypot(*points[:, :2].T)[points[:, 2] < 60].max(initial=0.0))
    every = np.vstack([box for _, box in corners()])
    print(f"OM1 {top:.0f} high in its own lengths, {TALL / top:.3f} times larger in the game: {every[:, 2].max():.0f} high, "
          f"{np.ptp(every[:, 0]):.0f} wide, on the floor out to {low:.0f}")


def main():
    folder = pathlib.Path(sys.argv[sys.argv.index("--") + 1])
    wanted = sys.argv[sys.argv.index("--") + 2 :] or ["game", "behind", "near", "claws"]
    folder.mkdir(parents=True, exist_ok=True)
    kit.fresh_scene()
    rng = np.random.default_rng(4)
    f = body()
    scene = Scene()
    scene.make(fine_body(f))
    print("OM1 body made")
    teeth(scene, f, rng)
    eyes(scene, f, rng)
    tentacles(scene, f, rng)
    claws(scene, rng)
    bpy.context.view_layer.update()
    bring_to_its_size()
    room_light()
    kit.use_graphics_card(64)
    for name in wanted:
        # IT ALWAYS TURNS TO FACE THE PLAYER, and the camera stands on the same side of the player whatever happens.
        ahead = -400 if name == "behind" else -500
        figure = kit.person(place=(0, ahead, 0))
        if name == "game":
            kit.game_camera(800, (0, ahead, 90))
        elif name == "behind":
            kit.camera((0, ahead + 400, 90 + 693), (0, ahead, 90))
        elif name == "near":
            kit.camera((-420, -1180, 420), (0, -60, 330), 56)
        else:
            kit.camera((330, -640, 260), (190, -260, 70), 50)
        kit.picture(folder / f"nexus_{name}.png", (1920, 1080))
        for part in figure:
            bpy.data.objects.remove(part)


if __name__ == "__main__":
    main()
