"""The Void Nexus, the Void's boss: a FIRST PICTURE to judge its shape by, not yet a body for the game.

    blender --background --factory-startup --python void_nexus.py -- <folder outside the repository> [game] [near] [front]

It has no legs, because it never walks: its trunk grows out of the floor and breaks up into arms that lie on it. Its chest is
one mouth, wide enough for a person and turned up towards the player, with rings of teeth down into the throat. Eyes cover the
hump over it, one of them far larger than the rest. Two long arms, each wound out of three strands, end in claws for its blows.
The front is towards minus y and the lengths are centimetres at the size it has in the game.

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
TILT = np.radians(40)
OUT, BACK, SIDE = np.array((0, -np.cos(TILT), np.sin(TILT))), np.array((0, np.sin(TILT), np.cos(TILT))), np.array((1.0, 0, 0))
MOUTH, WIDE, HIGH = np.array((0, -112, 232.0)), 92.0, 70.0
#: How many teeth in each ring, how deep below the lip, how long, and how wide the throat is there against the lip. IT NARROWS FROM RING TO
#: RING by about as much as a tooth reaches inward, or the first ring would hide all the others.
TEETH = ((36, 4, 34, 0.90), (36, 30, 30, 0.72), (32, 56, 26, 0.55), (26, 82, 21, 0.40), (20, 106, 16, 0.27))
LEFT_ARM = ((112, 10, 300), (196, 6, 292), (246, -40, 196), (214, -150, 92), (196, -196, 44))
RIGHT_ARM = ((-112, 14, 296), (-182, 24, 262), (-214, -8, 170), (-196, -92, 84), (-188, -130, 40))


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
    f.add(Ball((0, 24, 236), (136, 112, 122)), 30)
    f.add(Ball((16, 52, 318), (112, 88, 84), (14, 8, 0)), 40)
    f.add(Ball((0, 10, 118), (92, 84, 96)), 50)
    f.add(Ball((0, 12, 22), (138, 132, 54)), 50)
    # the flesh round the mouth, which its hollow is cut out of
    f.add(Ball(MOUTH - OUT * 52 - BACK * 6, (WIDE * 1.18, HIGH * 1.22, 74), (40, 0, 0)), 34)
    for k in range(11):
        a = k / 11 * 2 * np.pi + 0.25 * np.sin(k * 2.3)
        way = np.array((np.sin(a), np.cos(a), 0))
        far = 128 + 26 * np.sin(k * 1.9)
        f.add(Tube(spline((way * 46 + (0, 8, 150), way * 84 + (0, 8, 62), way * far + (0, 8, 14), way * (far + 46) + (0, 8, 2)), 14), np.linspace(34, 15, 14)), 16)
    for points, radii, seed in ((LEFT_ARM, (52, 50, 44, 34, 30), 0.0), (RIGHT_ARM, (42, 36, 29, 23, 21), 1.0)):
        for strand in wound(points, radii, seed):
            f.add(strand, 7)
    # folds that hang under the mouth
    for x, z, wide, turn in ((14, 150, 84, 7), (-16, 122, 78, -9), (12, 94, 70, 12)):
        f.add(Ball((x, -66, z), (wide, 34, 20), (20, turn, 0)), 9)
    # the bare spine down its back
    for k in range(9):
        p, away = f.hit((8 * np.sin(k), 215, 120 + 30 * k), (0, -1, 0))
        f.add(Tube(spline((p - away * 8, p + away * 14, p + away * 22 + (0, 0, 12)), 6), np.linspace(15, 3, 6)), 6)
    # strands of flesh that hold the lip
    for turn, end in ((0.2, (128, -30, 262)), (0.95, (92, -20, 352)), (2.2, (-84, -20, 352)), (2.95, (-128, -26, 262)), (3.7, (-92, -72, 150)), (4.4, (-34, -92, 126)),
                      (5.1, (40, -92, 124)), (5.75, (96, -72, 152))):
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


class Scene:
    """Every eye and tooth is one shape set down many times; every tentacle is a shape of its own."""

    def __init__(self):
        self.looks = {"skin": game.skin_material(), "eye": game.eye_material(), **{ring: game.tooth_material(light) for ring, light in game.BONE.items()}}
        # THE VOIDLING'S LIGHT IS A NUMBER, which the game's material colours. Here it is drawn at once.
        for look, colour in (("skin", (0.36, 0.09, 1.0)), ("eye", (0.42, 0.13, 1.0))):
            for node in self.looks[look].node_tree.nodes:
                if node.type == "BSDF_PRINCIPLED":
                    node.inputs["Emission Color"].default_value = (*colour, 1)
        self.meshes, self.long = {}, pieces.fine_round("tentacle", 300, 48)[0]

    def make(self, fine, corners=None):
        thing = kit.new_mesh(fine.look, fine.corners if corners is None else corners, fine.faces)
        for name, values in fine.layers.items():
            kit.paint(thing, name, values)
        thing.data.materials.append(self.looks[fine.look])
        return thing

    def set_down(self, kind, place, out, size, turn=0.0):
        eye = kind.startswith("eye")
        if kind not in self.meshes:
            first = [self.make(fine) for fine in (pieces.fine_eye(kind, kit.quads_of) if eye else pieces.fine_round(kind))]
            self.meshes[kind] = [thing.data for thing in first]
            for thing in first:
                bpy.data.objects.remove(thing)
        whole = np.eye(4)
        whole[:3, :3], whole[:3, 3] = pieces.frame(out, turn) * size / (pieces.EYE if eye else pieces.TOOTH_LONG), place
        for mesh in self.meshes[kind]:
            thing = bpy.data.objects.new(kind, mesh)
            thing.matrix_world = kit.Matrix(whole.tolist())
            bpy.context.scene.collection.objects.link(thing)

    def tentacle(self, path, thick):
        self.make(self.long, pieces.bent(self.long, spline(path, 60), thick))


def teeth(scene, f, rng):
    for ring, (count, sink, long, _) in enumerate(TEETH):
        middle = MOUTH - OUT * sink
        for k in range(count):
            turn = (k + 0.5 * (ring % 2) + rng.uniform(-0.16, 0.16)) / count * 2 * np.pi
            fault = rng.random()
            if fault < 0.05 and ring:
                continue
            root, wall = f.hit(middle, np.cos(turn) * WIDE * SIDE + np.sin(turn) * HIGH * BACK)
            inward = middle - root
            room = np.linalg.norm(inward)
            lean = inward / room + OUT * 0.12 + rng.normal(0, 0.22 if fault < 0.12 else 0.06, 3)
            lean = lean / np.linalg.norm(lean)
            lean = lean + wall * max(0.0, 0.5 - lean @ wall)
            lean /= np.linalg.norm(lean)
            size = min(long, 0.6 * room) * rng.uniform(0.75, 1.2)
            x, y, _ = pieces.frame(lean).T
            scene.set_down("tooth" if not ring else f"tooth_{ring + 1}", root - lean * 0.12 * size, lean, size, np.arctan2(OUT @ x, -(OUT @ y)))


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

    hump = (12, 40, 300)
    eye(hump, (4, 12), (44, 50), 30)
    for _ in range(7):
        eye(hump, (-75, 75), (18, 78), rng.uniform(12, 17))
    for _ in range(22):
        eye(hump, (-140, 140), (-10, 85), rng.uniform(4.5, 8.5))
    for middle in (LEFT_ARM[2], RIGHT_ARM[2], LEFT_ARM[1]):
        eye(middle, (-60, 60), (0, 60), rng.uniform(7, 10))


def tentacles(scene, f, rng):
    # THOSE THAT LIE ON THE FLOOR, thick as a person's body where they leave it
    for k in range(15):
        a = np.pi * 2 * (k + rng.uniform(-0.25, 0.25)) / 15
        way, aside = np.array((np.sin(a), np.cos(a), 0)), np.array((np.cos(a), -np.sin(a), 0))
        long, bend = rng.uniform(180, 330), rng.uniform(-1, 1)
        thick = rng.uniform(17, 27)
        row = [way * 70 + (0, 8, 80), way * 120 + (0, 8, 40)]
        for t in np.linspace(0.15, 1, 8):
            wave = aside * (bend * 95 * t * t + 26 * np.sin(5.5 * t + k) * t)
            row.append(way * (130 + long * t) + wave + (0, 8, thick * (1 - 0.8 * t) + 3 + max(0.0, t - 0.72) * rng.uniform(40, 230)))
        scene.tentacle(row, thick)
    # THOSE ON ITS BACK stand up and bend over it
    for k in range(17):
        a = np.radians(np.interp(k, (0, 16), (72, 288)) + rng.uniform(-6, 6))
        way = np.array((np.sin(a), -np.cos(a), 0))
        high = np.radians(rng.uniform(15, 55))
        towards = way * np.cos(high) + np.array((0, 0, np.sin(high)))
        p, _ = f.hit(np.array((12, 40, 290)) + towards * 215, -towards, 400)
        long, bend = rng.uniform(110, 210), rng.uniform(-1, 1)
        row, here, go = [p - towards * 14], p, towards + (0, 0, 0.5)
        for t in np.linspace(0, 1, 9):
            row.append(here)
            go = go + np.array((np.cos(a), np.sin(a), 0)) * bend * 0.28 * np.sin(4 * t + k) + np.array((0, -0.10, 0.30 - 0.75 * t))
            go /= np.linalg.norm(go)
            here = here + go * long / 9
        scene.tentacle(row, 5 + long * 0.028)
    # and thin ones from its lower lip
    for turn in np.linspace(np.pi * 1.12, np.pi * 1.88, 9):
        p = lip(turn, 1.10, 6)
        fall = rng.uniform(45, 105)
        scene.tentacle([p + BACK * 6, p + OUT * 10, p + OUT * 16 - (0, 0, fall * 0.4), p + OUT * 8 + (rng.uniform(-16, 16), 0, -fall)], rng.uniform(5, 8))


def claws(scene, rng):
    for arm, big in ((LEFT_ARM, 1.35), (RIGHT_ARM, 1.0)):
        wrist, way = np.array(arm[-1], float), np.array(arm[-1], float) - arm[-2]
        flat = np.array((way[0], way[1], 0)) / np.hypot(*way[:2])
        aside = np.array((flat[1], -flat[0], 0))
        for spread in (-1.0, -0.36, 0.3, 0.95):
            go = flat * np.cos(spread) + aside * np.sin(spread)
            knuckle, end = wrist + go * 42 * big + (0, 0, 24 * big), wrist + go * 82 * big
            end[2] = 13 * big
            scene.tentacle([wrist, wrist + go * 20 * big + (0, 0, 12), knuckle, (knuckle + end) / 2 + (0, 0, 5), end], 12 * big)
            scene.set_down("tooth", end - go * 24 * big + (0, 0, 3), go + (0, 0, -0.26), 62 * big, np.pi)


def main():
    folder = pathlib.Path(sys.argv[sys.argv.index("--") + 1])
    wanted = sys.argv[sys.argv.index("--") + 2 :] or ["game", "near", "front"]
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
    game.void_light()
    kit.person(place=(-120, -330, 0))
    kit.use_graphics_card(64)
    for name in wanted:
        if name == "game":
            kit.game_camera(800, (0, -90, 90))
        elif name == "near":
            kit.camera((-330, -960, 380), (0, -40, 190), 50)
        else:
            kit.camera((40, -470, 480), (0, -60, 215), 46)
        kit.picture(folder / f"nexus_{name}.png", (1600, 1000))


if __name__ == "__main__":
    main()
