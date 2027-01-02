"""The Void Nexus's second body, shape B: broad and low between two arms whose elbows stand above its back.

    -- <name> [step] [near|front|beside|eye|low|twelve ...]
"""
import pathlib, sys
sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent), str(pathlib.Path(__file__).resolve().parents[1])]
import blender_kit as kit
import numpy as np
import nexus_new as nx
import nexus_rig as rig
import pieces
import rough
import today_far as far
from field import Tube, noise, ridges, shards, spline, tube_mesh
import nexus_eaten as eaten
import nexus_room
from nexus_eye import Eye, ball_material, small_piece, soft
bpy = kit.bpy
G, OUT_FOLDER = rig.IN_GAME, pathlib.Path("C:/vn1_shots/r")

#: The bundles that carry it: a path over the floor and how thick. Each is wound out of three tentacles; the two in front wind round each other.
BUNDLES = (
    (((92, 30, 92), (140, 0, 62), (174, 28, 26), (184, 82, 12), (154, 130, 3)), (30, 31, 24, 14, 1.5), 0.6),
    (((-92, 30, 92), (-144, 14, 62), (-176, 52, 26), (-172, 106, 12), (-136, 146, 3)), (30, 30, 24, 14, 1.5), 1.7),
    (((44, 66, 98), (70, 122, 58), (26, 162, 24), (-44, 180, 10), (-96, 172, 3)), (30, 30, 22, 13, 1.5), 2.3),
    (((-44, 66, 98), (-76, 122, 58), (-34, 150, 34), (34, 164, 20), (96, 168, 4)), (30, 29, 22, 14, 1.5), 0.3),
)

#: The tentacles in front, each as thick as a man: they come out from under the jaw, lie across one another and curl up at their ends.
FRONT = (
    ((-50, 0, 98), (-80, -64, 86), (-86, -98, 44), (-72, -118, 16), (-46, -124, 13), 17, 0.4, -1),
    ((50, 0, 100), (78, -58, 94), (88, -90, 52), (76, -113, 17), (50, -121, 14), 18, 1.2, 1),
    ((4, -46, 66), (-6, -100, 54), (6, -120, 18), (16, -134, 10), 11, 0.7, 1),
    ((-88, 14, 84), (-138, 26, 66), (-170, 26, 28), (-176, 4, 10), 12, 1.0, 1),
    ((92, 14, 88), (136, 24, 70), (168, 20, 28), (175, -4, 10), 12, 2.6, -1),
)

#: What presses through its skin: where the skin is asked for, how large, and turned how far.
EATEN = (("hand", (-285, -290, 236), (0.52, 0.80, -0.32), 1.55, -0.25),)
#: The face is in the web between the left upper arm and its forearm: where, facing which way, how large, turned how far.
WEB = ("face", (-178, -26, 216), (0.16, -0.86, 0.48), 1.50, 0.22)
#: Where on the lip the imp's skull is stuck, how large, and turned how far.
SKULL = (4.10, 1.7, 0.35)

LOOK_AT = {}
#: The way of each arm from the shoulder over the elbow to the hand.
ARMS = (((116, 28, 200), (176, 34, 248), (222, 26, 322), (226, -16, 244), (190, -46, 124), (148, -61, 42)),
        ((-116, 32, 194), (-164, 56, 234), (-208, 64, 296), (-222, 12, 212), (-196, -26, 98), (-152, -46, 28)))


class Body(rough.Shape):
    def __init__(self, step):
        super().__init__()
        self.f = rough.Field((-272, -236, -8), (272, 236, 424), step, far=60)
        self.great, self.runners, self.suckers = [], [], []

    def bundle(self, points, radii, seed):
        """Three tentacles as thick as a man, wound round each other, and thin ones that creep over them."""
        got = self.wind(points, radii, 3, 1.45, soft=1.6, loose=(0.60, 0.68, 0.72, 0.74, 0.9, 1.5, 8.0), seed=seed, shares=(1.06, 0.90, 0.76))
        middle = spline(points, 56)
        for line, thick in got:
            out = line - middle
            self.sucker_rows(line, thick, out)
        for line, thick in rough.strands(points, np.array(radii) * 1.0, 2, -1.7, loose=(1.02, 1.06, 1.08, 1.05, 0.4), seed=seed + 1, shares=(0.24, 0.17)):
            line = line.copy(); line[:, 2] = np.maximum(line[:, 2], thick * 0.7)
            self.f.add(Tube(line, thick), 2.5)

    def sucker_rows(self, line, thick, sides, first=8):
        """SUCKERS in two rows down one side, so that it reads as a tentacle."""
        along = np.gradient(line, axis=0)
        step = np.linalg.norm(along, axis=1)
        gone, next_ = np.concatenate(([0], np.cumsum(step[1:]))), 0.0
        for k in range(first, len(line) - 3):
            if gone[k] < next_:
                continue
            go = along[k] / step[k]
            out = sides[k] - go * (sides[k] @ go)
            out /= max(np.linalg.norm(out), 1e-6)
            over, luck = np.cross(go, out), np.random.default_rng(int(1000 * abs(line[k] @ (1.0, 2.0, 3.0))))
            large = 0.30 * thick[k]
            for side in (-1, 1):
                if luck.random() < 0.18:
                    continue
                size, way = large * luck.uniform(0.45, 1.30), side * luck.uniform(0.22, 0.66)
                n = np.cos(way) * out + np.sin(way) * over
                self.suckers.append((line[k] + go * luck.uniform(-0.8, 0.8) * large + n * thick[k], n, size))
            next_ = gone[k] + large * luck.uniform(2.0, 3.6)

    def front(self, points, thick, turn, curl):
        """One thick tentacle over the floor; its end curls up."""
        points = [np.array(p, float) for p in points]
        go = points[-1] - points[-2]
        a = np.arctan2(go[1], go[0])
        for k in range(1, 11):
            a += curl * (0.24 + 0.034 * k)
            points.append(points[-1] + np.array((np.cos(a), np.sin(a), 0)) * thick * (0.92 - 0.048 * k) + (0, 0, 0.6 - points[-1][2] * 0.05))
        line, t = spline(points, 90), np.linspace(0, 1, 90)
        r = thick * np.interp(t, (0, 0.20, 0.40, 0.60, 0.80, 1), (1.45, 1.20, 0.86, 0.50, 0.25, 0.04)) * (1 + 0.035 * np.sin(t * 60))
        line[:, 2] = np.maximum(line[:, 2], r * 0.80)
        self.f.add(Tube(line, r), 3.0)
        along = np.gradient(line, axis=0)
        flat = np.stack((along[:, 1], -along[:, 0], 0 * t), -1) * curl
        flat /= np.maximum(np.linalg.norm(flat, axis=1, keepdims=True), 1e-6)
        roll = 0.35 * np.sin(t * 7 + turn) + 0.45
        self.sucker_rows(line, r, (-flat * 0.75 + (0, -0.55, 0)) * np.cos(roll)[:, None] + np.array((0, 0, 1.0)) * np.sin(roll)[:, None], 18)
        self.runners.append((line, r))

    def on_tentacle(self, which, t, lean=(0, -0.65, 1.0)):
        """The upper side of a tentacle in front, `t` of the way along it, where the player and the light see it."""
        line, _ = self.runners[which]
        way = np.array(lean, float) / np.linalg.norm(lean)
        return line[int(t * 89)] + way * 40, -way

    def on_top(self, x, y, lean=(0, -0.55, 1.0)):
        """The place on the flesh that light from above reaches first, over a point of the floor."""
        way = np.array(lean, float) / np.linalg.norm(lean)
        return np.array((x, y, 40.0)) + way * 60, -way


def build(step):
    rough.aim((-6, -118, 160), 30, 120, 74)
    # THE THROAT GOES DEEPER than its last ring of teeth.
    shallow = nx.hollow
    nx_funnel = [rough.Disc(nx.MOUTH - nx.OUT * d + nx.BACK * 0.08 * (d - 90), w, 0.80 * w, 26) for d, w in ((104, 33), (118, 30), (132, 27), (146, 24), (160, 21), (174, 18), (188, 15), (202, 11))]
    nx.hollow = lambda: shallow() + nx_funnel
    s = Body(step)
    nx.game.BONE.update({ring: 0.55 * light for ring, light in nx.game.BONE.items()})
    s.ball((0, 34, 90), (104, 84, 84), 44)
    s.ball((0, 22, 172), (156, 112, 74), 44, (-14, 0, 0))
    s.ball((56, 60, 226), (88, 76, 50), 32, (-16, 16, 0))
    s.ball((-74, 44, 210), (72, 70, 46), 32, (-10, -16, 0))
    s.mouth(38)
    s.sinews(rough.ALL_ROUND, 90)
    s.ball((146, 24, 200), (54, 50, 46), 22)
    s.ball((-140, 28, 194), (42, 42, 38), 22)
    s.arm(ARMS[0], (50, 46, 31, 36, 34, 25), 4, 1.0, (0.40, 0.45, 0.42, 0.62), 0.3,
          ((-0.80, 0.9), (-0.30, 1.05), (0.24, 1.0), (0.80, 0.9)), 27, ahead=(-0.10, -1))
    s.f.add(Tube(spline(((222, 24, 318), (234, 46, 354), (224, 76, 396)), 9), np.linspace(24, 2, 9)), 12)
    s.arm(ARMS[1], (38, 32, 22, 27, 30, 23), 5, 1.4, (0.4, 0.5, 0.65, 1.1, 1.05, 0.7), 1.0,
          ((-0.75, 0.9), (-0.15, 1.15), (0.55, 0.9)), 27, ahead=(0.25, -1))
    s.f.add(Tube(spline(((-206, 66, 292), (-220, 90, 322), (-212, 114, 352)), 9), np.linspace(17, 2, 9)), 10)
    s.spines((10, 235, 110), ((0, -1, 0), (30, 235, 240)), 6, 15)
    s.lip()
    for points, radii, seed in BUNDLES:
        s.bundle([(x * 0.87, y * 0.87, z) for x, y, z in points], radii, seed)
    for *points, thick, turn, curl in FRONT:
        s.front([(x, y, z) for x, y, z in points], thick, turn, curl)
    s.drips(7, (24, 52))
    # THE GREAT EYE lies in the head, not on it.
    p, n = s.f.hit((74, -160, 330), (-0.10, 0.74, -0.62), 420)
    n = n + np.array((0.0, -0.45, 0.10)); n /= np.linalg.norm(n)
    p = p + (0, 0, 15)
    s.ball(p - n * 34, (54, 50, 40), 30)
    s.great.append(Eye(p - n * 17, 41, n, -0.16, "great", 3, gaze=(-0.05, -0.10)).into(s.f, 20, 3))
    s.head((-10, 92, 246), ((14, 28, 40), (18, 24, 88), (-24, -20, 110), (-66, -62, 86)), 20, "mouth")
    s.head((-24, 104, 236), ((-14, 36, 40), (-54, 70, 66), (-112, 70, 54), (-150, 48, 10)), 22)
    s.head((-96, 66, 230), ((-28, 12, 40), (-40, -26, 68), (-18, -74, 58), (6, -104, 22)), 16, "mouth")
    s.head((100, 104, 216), ((38, 40, 20), (76, 80, -4), (76, 108, -70), (52, 122, -120)), 21)
    s.head((12, 66, 266), ((2, 0, 26), (-10, -4, 50)), 18, torn=True)
    # SMALL MOUTHS at the player's height and on the bundles that lie in the light.
    for x, y, size in ((150, 0, 15), (-150, 24, 15), (60, 124, 15), (-68, 124, 13)):
        s.small_mouth(*s.on_top(x, y, (x * 0.004, -0.5 if y < 50 else 0.5, 1.0)), size)
    for which, t, size in ((0, 0.27, 16), (1, 0.28, 19), (2, 0.33, 10)):
        s.small_mouth(*s.on_tentacle(which, t), size)
    head = np.array((10, 20, 190.0))
    for t, r, size, kind in ((-9, 50, 12, "open"), (-34, 58, 16, "torn"), (-58, 30, 19, "half"), (62, 44, 11, "low"), (-12, 74, 8, "shut"), (-74, 52, 9, "open"), (-22, 38, 7, "shut"), (52, 72, 9, "half"), (-46, 41, 8, "low"), (78, 24, 10, "open"), (120, 50, 13, "half"), (-130, 45, 14, "open"), (165, 40, 12, "low")):
        a, b = np.radians(t), np.radians(r)
        way = np.array((np.sin(a) * np.cos(b), -np.cos(a) * np.cos(b), np.sin(b)))
        s.eyes.append((*s.f.hit(head + way * 215, -way, 420), size, kind))
    for which, t, size, kind in ((0, 0.41, 8, "torn"), (1, 0.42, 9, "open"), (3, 0.34, 8, "half"), (4, 0.34, 8, "low")):
        s.eyes.append((*s.f.hit(*s.on_tentacle(which, t), 300), size, kind))
    for x, y, size, kind in ((164, 24, 10, "open"), (-166, 60, 9, "half")):
        s.eyes.append((*s.f.hit(*s.on_top(x, y), 300), size, kind))
    return s


def skin():
    n = kit.Nodes("nexus_skin")
    open_, dry, thin, throat, crest = (n.layer(k) for k in ("open", "dry", "thin", "throat", "crest"))
    fine, wide, grain = n.noise(1.6, 6, 0.65), n.noise(9, 4, 0.55), n.noise(3.5, 5, 0.7)
    wet = n.mix((0.0022, 0.0018, 0.0022), (0.0095, 0.0075, 0.0090), n.fit(wide, 0.38, 0.68))
    wet = n.mix(wet, (0.030, 0.026, 0.029), n.math("MULTIPLY", crest, n.fit(fine, 0.40, 0.66, 0.15, 0.85)))
    # DRY PLATES OF BLACK HORN, not of stone: a dull shine, long grain, chipped edges, and violet-black in the cracks between them.
    gap = n.math("ADD", n.math("MULTIPLY", n.layer("gap"), 12.0), n.fit(n.noise(1.7, 4, 0.7), 0.3, 0.7, -0.55, 0.55))
    split, along = n.fit(gap, 0.45, 1.25), n.noise(3.2, 5, 0.6, stretch=(1, 1, 0.16))
    worn = n.math("MULTIPLY", n.fit(gap, 2.9, 1.2), n.fit(n.noise(5, 4), 0.44, 0.62))
    hide = n.mix((0.0050, 0.0042, 0.0058), (0.0190, 0.0165, 0.0205), n.fit(along, 0.34, 0.68))
    hide = n.mix(hide, (0.050, 0.044, 0.049), n.math("MULTIPLY", worn, 0.60))
    hide = n.mix((0.0060, 0.0015, 0.0140), hide, split)
    edge = n.fit(n.math("ADD", dry, n.fit(grain, 0.3, 0.7, -0.25, 0.25)), 0.35, 0.65)
    colour = n.mix(wet, hide, edge)
    veins = n.math("MULTIPLY", n.fit(n.math("ABSOLUTE", n.math("SUBTRACT", n.noise(8, 3, 0.5, twist=0.8), 0.5)), 0.030, 0.004), n.fit(n.noise(14, 2), 0.36, 0.52))
    colour = n.mix(colour, (0.0095, 0.0070, 0.0110), thin)
    colour = n.mix(colour, n.mix((0.004, 0.0025, 0.004), (0.020, 0.012, 0.018), n.fit(grain, 0.36, 0.66)), n.layer("inside"))
    colour = n.mix((0.0025, 0.0018, 0.0028), colour, n.fit(open_, 0.05, 0.55))
    n.set(Base_Color=colour, Roughness=n.math("ADD", n.math("MULTIPLY", edge, 0.24), n.math("ADD", n.fit(wide, 0.3, 0.7, 0.12, 0.33), n.math("MULTIPLY", n.layer("inside"), 0.02))), Specular_IOR_Level=n.math("SUBTRACT", 0.27, n.math("MULTIPLY", n.layer("inside"), 0.17)), Emission_Color=(0.27, 0.055, 1.0))
    # THE THROAT: clouds with black between them, and brightest far inside.
    clouds = n.math("MULTIPLY", n.fit(n.noise(38, 2, 0.45), 0.30, 0.66, 0.30, 1.0), n.fit(n.noise(15, 3, 0.5), 0.28, 0.68, 0.55, 1.0))
    behind = n.math("MULTIPLY", n.math("MULTIPLY", n.layer("behind"), n.fit(veins, 0.0, 0.5, 1.0, 0.1)), n.fit(n.noise(13, 4), 0.38, 0.68, 0.04, 1.0))
    n.set(Emission_Strength=n.math("ADD", n.math("MULTIPLY", n.math("MULTIPLY", throat, clouds), 1.6), n.math("MULTIPLY", behind, 0.26)))
    n.set(Normal=n.bump(fine, n.fit(edge, 0.0, 1.0, 0.03, 0.08), n.bump(n.mix(grain, along, edge), n.fit(edge, 0.0, 1.0, 0.05, 0.45), n.bump(split, n.math("MULTIPLY", edge, 1.3)))))
    return n.material


def teeth(scene, f, rng):
    """Five closed rings; the outer one is uneven: a few far longer than the rest, some broken off."""
    long_, broken = {3, 11, 20, 26, 31}, {7, 23, 29}
    for ring, (count, sink, long, _) in enumerate(nx.TEETH):
        middle = nx.MOUTH - nx.OUT * sink
        for k in range(count):
            turn = (k + 0.5 * (ring % 2) + rng.uniform(-0.22, 0.22)) / count * 2 * np.pi
            if ring == 4 or (ring == 3 and k % 3 == 2):
                continue
            if rng.random() < (0.07 if ring else 0.0):
                continue
            root, wall = f.hit(middle, np.cos(turn) * nx.WIDE * nx.SIDE + np.sin(turn) * nx.HIGH * nx.BACK)
            inward = middle - root
            room = np.linalg.norm(inward)
            lean = inward / room + nx.OUT * (0.16 if ring else 0.30) + rng.normal(0, 0.13, 3)
            lean /= np.linalg.norm(lean)
            lean = lean + wall * max(0.0, 0.5 - lean @ wall)
            lean /= np.linalg.norm(lean)
            size = min(long, 0.6 * room) * rng.uniform(0.70, 1.20)
            if not ring:
                size = long * (rng.uniform(1.30, 1.55) if k in long_ else rng.uniform(1.0, 1.2) if k in broken else rng.uniform(0.60, 1.15))
            x, y, _ = pieces.frame(lean).T
            kind = "tooth_broken" if (not ring and k in broken) or (ring and rng.random() < 0.08) else "tooth" if not ring else f"tooth_{ring + 1}"
            scene.set_down(kind, root - lean * (0.12 if ring else 0.20) * size, lean, size, np.arctan2(nx.OUT @ x, -(nx.OUT @ y)))


def made(name, corners, faces, layers, material):
    thing = kit.new_mesh(name, corners, faces)
    for layer, values in layers.items():
        kit.paint(thing, layer, values)
    thing.data.materials.append(material)
    return thing


def fine_surface(s):
    f = s.f
    corners, faces = kit.quads_of(f)
    away = f.slope(corners)
    x, y, z = corners.T
    deep = np.clip(-(corners - nx.MOUTH) @ nx.OUT, 0, None)
    inside = np.clip((6 - np.min([shape(corners) for shape in nx.hollow()], axis=0)) / 7, 0, 1)
    throat = inside * soft(deep, 74, 205) ** 1.3
    for p, n, side, back, size in s.small:
        off = corners - p
        wide = np.hypot(off @ side, (off @ back) / 0.82) / size
        throat = np.maximum(throat, 0.5 * (wide < 0.62) * np.clip((-(off @ n) / size - 0.9) / 0.8, 0, 1) * (-(off @ n) / size < 2.4))
    shade = f.shade(corners, away, (5, 12, 26))
    # WHERE IT IS DRY: back, elbows and upper arms. Wet round the mouth, the eyes, the hands and all that lies on the floor.
    arms = soft(np.abs(x), 150, 190) * soft(z, 120, 190)
    dry = soft(y, 10, 90) * soft(z, 90, 150) + 0.35 * noise(corners, 50, 8) - 0.2 - 1.6 * arms
    dry -= 1.2 * soft(-np.linalg.norm(corners - nx.MOUTH, axis=1), -165, -120)
    for eye in s.great:
        dry -= 1.2 * soft(-np.linalg.norm(corners - eye.c, axis=1), -80, -55)
    for p, *_, size, _ in s.eyes:
        dry -= 0.9 * soft(-np.linalg.norm(corners - p, axis=1), -2.6 * size, -1.5 * size)
    dry = np.clip(dry, 0, 1) * (1 - inside)
    face, gap = shards((corners + 7 * np.stack([noise(corners, 22, 40 + k) for k in range(3)], 1)) * (1, 1, 0.65), 26, 5)
    plate = 5.5 * face + 1.6 * soft(gap, 0.4, 2.0) - 2.0 * (1 - soft(gap, 0.3, 1.8))
    sinew = ridges(corners * (1, 1, 0.35), 21, 1, 3)
    folds = ridges(corners + 8 * np.sin(corners[:, ::-1] / 21), 26, 6, 3)
    warts = np.clip(noise(corners, 8, 4) - 0.35, 0, 1) * np.clip(noise(corners, 60, 5) * 3, 0, 1)
    slime = 5.0 * (sinew - 0.62) + 4.2 * (folds - 0.62) + 6 * warts
    keep = np.ones(len(corners))
    for eye in s.great:
        keep = np.minimum(keep, 0.25 + 0.75 * soft(np.linalg.norm(corners - eye.c, axis=1), 48, 74))
    for p, *_, size, _, _, _ in s.shell:                         # under a plate the flesh is calm, so that nothing comes through it
        keep = np.minimum(keep, 0.12 + 0.88 * soft(np.linalg.norm(corners - p, axis=1), 0.50 * size, 0.80 * size))
    lift = (slime * (1 - dry) + plate * dry) * (1 - inside) * keep + inside * (1 - soft(deep, 100, 130)) * (5.5 * (folds - 0.62) + 2.6 * (ridges(corners + 5 * np.sin(corners[:, ::-1] / 9), 11, 9, 3) - 0.62))
    crest = np.clip(soft(sinew, 0.70, 0.92) * (1 - dry) + dry * np.exp(-((gap - 3.4) / 1.6) ** 2), 0, 1)
    # THE TENTACLES ON THE FLOOR are a little paler on their upper side, so that they stand out from the black under the jaw.
    low_ = 1 - soft(z, 84, 118)
    crest = np.maximum(crest, low_ * soft(away[:, 2], 0.15, 0.80) * (0.55 + 0.45 * soft(folds, 0.5, 0.8)) * (1 - inside))
    crest = crest * (1 - inside)
    layers = {"open": shade, "throat": throat, "dry": dry, "crest": crest, "inside": inside, "gap": np.clip(gap / 12, 0, 1)}
    return corners + away * lift[:, None], faces, layers


def soft_wet():
    """The suckers' skin: dull, dark and uneven."""
    n = kit.Nodes("nexus_sucker")
    spots, open_ = n.noise(0.35, 4), n.layer("open")
    colour = n.mix((0.0025, 0.0020, 0.0025), (0.0115, 0.0092, 0.0108), n.fit(spots, 0.34, 0.68))
    n.set(Base_Color=n.mix((0.002, 0.0015, 0.002), colour, n.fit(open_, 0.1, 0.8)), Roughness=n.fit(spots, 0.3, 0.7, 0.42, 0.75), Specular_IOR_Level=0.24, Normal=n.bump(spots, 0.10))
    return n.material


def suckers(count=6):
    """Suckers of flesh, no two alike: a low soft rim that sinks into the skin, bent out of the round; one in three is torn open."""
    look, out = soft_wet(), []
    for kind in range(count):
        profile = np.array(((1.75, -0.45), (1.45, -0.10), (1.15, 0.16), (0.86, 0.18), (0.66, 0.00), (0.46, -0.30), (0.24, -0.46), (0.01, -0.50)))
        profile = spline(np.hstack((profile, np.zeros((8, 1)))), 26)[:, :2]
        a = 2 * np.pi * np.arange(40) / 40
        way = np.stack((np.cos(a), np.sin(a), 0 * a + 3.7 * kind), -1)
        bent, rough_ = noise(way * 1.1, 1.0, kind), noise(way * 4.0, 1.0, kind + 20)
        r = np.outer(profile[:, 0], np.ones(40)) * (1 + 0.42 * bent + 0.12 * rough_)[None]
        z = np.outer(profile[:, 1], np.ones(40)) * (1 + 1.1 * bent[::-1] + 0.5 * rough_)[None]
        if kind % 3 == 2:
            # TORN: a piece of the rim is gone and its edge hangs in.
            gone = np.exp(-(((a - 1.7 * kind + np.pi) % (2 * np.pi) - np.pi) / 0.42) ** 2)
            z = z - 0.75 * gone[None] * soft(profile[:, 1], -0.2, 0.15)[:, None]
            r = r * (1 - 0.35 * gone[None] * soft(profile[:, 1], -0.2, 0.15)[:, None])
        p = np.stack((r * np.cos(a), r * np.sin(a) * (0.72 + 0.1 * (kind % 4)), z), -1).reshape(-1, 3)
        thing = made(f"sucker_{kind}", p, pieces.grid_faces(26, 40), {"open": np.repeat(np.interp(profile[:, 0], (0.25, 0.75, 1.0), (0.0, 0.4, 1.0)), 40)}, look)
        out.append(thing.data)
        bpy.data.objects.remove(thing)
    return out


def one_plate(s, p, x_, y_, n_, wide, long, lift, seed):
    """A broken piece of black shell that grew on this very place of the arm: it follows the flesh, its far edge stands off, its outline is uneven."""
    rng, step = np.random.default_rng(seed), 0.9 if wide < 30 else 1.2
    x, y, z = np.meshgrid(*(np.arange(-a, b + step / 2, step) for a, b in ((wide * 0.66 + 3, wide * 0.66 + 3), (long * 0.66 + 3, long * 0.66 + 3), (wide * 0.42 + 4, 16.0))), indexing="ij")
    turns = np.sort(rng.uniform(-0.38, 0.38, 6) + np.arange(6) * 2 * np.pi / 6)
    whole, flat = x.shape, np.stack((x[..., 0], y[..., 0], 0 * x[..., 0]), -1).reshape(-1, 3)
    edge = np.max([(np.cos(a) * x[..., :1] / (0.5 * wide * k) + np.sin(a) * y[..., :1] / (0.5 * long * k) - 1) * 0.5 * min(wide, long) * k for a, k in zip(turns, rng.uniform(0.74, 1.12, 6), strict=True)], axis=0)
    chips, _ = shards(flat, 7.5, seed); big, line = shards(flat * (1, 0.55, 1), 0.42 * wide, seed + 50); tilt, _ = shards(flat * (1, 0.7, 1), 13, seed + 9)
    of = lambda q: q.reshape(*whole[:2], 1)
    edge = edge + np.clip(of(chips), -0.2, 0.7) * 5.5; crack = np.exp(-(of(line) / 0.7) ** 2) * (of(big) > 0.15)
    away = s.f.at((p + x[..., None] * x_ + y[..., None] * y_ + z[..., None] * n_).reshape(-1, 3)).reshape(whole)     # how far each point is from the flesh
    stands = 1.0 + lift * soft(y[..., :1], -0.40 * long, 0.50 * long) + 0.9 * of(tilt); thick = (2.8 + 0.050 * wide) * (1 - 0.45 * soft(edge, -6.0, 0.0)) - 1.6 * crack
    d = np.maximum(np.broadcast_to(edge, whole), np.abs(away - stands - 0.5 * thick) - 0.5 * thick)
    f = rough.Field((-1, -1, -1), (1, 1, 1), step, far=30)
    f.low, f.size, f.d = np.array((x[0, 0, 0], y[0, 0, 0], z[0, 0, 0])), np.array(whole), d.astype(np.float32)
    corners, faces = kit.quads_of(f)
    i = tuple(np.clip(np.round((corners - f.low) / step).astype(int), 0, f.size - 1).T)
    return p + corners @ np.stack((x_, y_, n_)), faces, np.clip((-np.broadcast_to(edge, whole)[i] + 1.0) / 12, 0, 1)


#: The three great plates of each arm, about a metre in the game: how far along the arm, on which side of it, how large, turned how far.
GREAT = ((((0.10, (0.25, -0.75, 0.75), 56, -0.5), (0.44, (0.75, -0.55, 0.55), 60, 0.35), (0.72, (0.85, -0.65, 0.0), 54, -0.15))),
         (((0.17, (-0.45, -0.60, 0.80), 50, 0.6), (0.47, (-0.80, -0.55, 0.40), 52, -0.45), (0.70, (-0.85, -0.60, 0.1), 47, 0.30))))


def places_of_plates(s):
    """Twelve to fifteen plates on each arm in three sizes, none in the other's place, wet flesh between them."""
    rng, face_at, out = np.random.default_rng(23), np.array(WEB[1], float), []
    for which, path in enumerate(ARMS):
        line = spline(path, 120); go = np.gradient(line, axis=0); go /= np.linalg.norm(go, axis=1)[:, None]; mine, side = [], (1, -1)[which]

        def set_down(share, way, size, roll, must, tries=0, line=line, go=go, mine=mine, which=which):
            k = int(share * 119); way = np.array(way, float); way -= go[k] * (way @ go[k]); way /= np.linalg.norm(way)
            try:
                p, n = s.f.hit(line[k] + way * 78, -way, 78)
            except ValueError:
                return False
            if not must and (np.linalg.norm(p - line[k]) > 62 or np.linalg.norm(p - face_at) < 60 + size * 0.5 or p[2] < 62 + size * 0.4 or any(np.linalg.norm(p - q[0]) < q[2] * 2.0 + size * 0.5 for q in s.eyes)
                             or any(np.linalg.norm(p - q[0]) < (0.47 if tries < 2500 else 0.43) * (size + q[4]) for q in mine)):
                return False
            n = way * 0.5 + n * 0.5; n /= np.linalg.norm(n); y_ = go[k] - n * (go[k] @ n); y_ /= np.linalg.norm(y_); x_ = np.cross(y_, n); c, q = np.cos(roll), np.sin(roll)
            mine.append((p, c * x_ + q * y_, c * y_ - q * x_, n, size, size * rng.uniform(0.95, 1.30), rng.uniform(6, 13) * size / 45, 100 * which + len(mine)))
            return True

        for share, way, size, roll in GREAT[which]:
            set_down(share, way, size, roll, True)
        for want, low, high in ((5, 32, 38), (6, 18, 25)):
            got = tries = 0
            while got < want and tries < 5000:
                tries += 1; a = rng.uniform(-1.9, 1.9); way = np.array((side * np.cos(a), -np.sin(abs(a)) if a > -0.8 else 0.6, np.sin(a) * 0.8 + 0.2))
                got += set_down(rng.uniform(0.02, 0.86), way, rng.uniform(low, high), rng.uniform(-1.2, 1.2), False, tries)
        out += mine; print(f"OM1 arm {which}: {len(mine)} plates, sizes in the game {sorted(round(q[4] * G) for q in mine)}")
    return out


def plates(s, look):
    """BOTH ARMS carry a broken shell: few large plates in different directions."""
    for p, x_, y_, n, wide, long, lift, seed in s.shell:
        corners, faces, gap = one_plate(s, p, x_, y_, n, wide, long, lift, seed)
        if len(corners): made("plate", corners, faces, {"open": 0.35 + 0.65 * s.f.shade(corners, np.repeat(n[None], len(corners), 0), (3, 8, 16)), "dry": np.ones(len(gap)), "gap": gap}, look)


def assemble(s):
    look, wet_ball = skin(), ball_material()
    s.shell = places_of_plates(s); corners, faces, layers = fine_surface(s)
    made("body", corners, faces, layers, look)
    plates(s, look)
    print(f"OM1 surface {len(faces)} faces, high {corners[:, 2].max() * G:.0f}")
    scene, rng = nx.Scene(), np.random.default_rng(4)
    teeth(scene, s.f, rng)
    for p, n, side, back, size in s.small:
        for ring, (count, sink, wide, long) in enumerate(((13, 0.05, 0.92, 0.80), (11, 0.60, 0.72, 0.60), (8, 1.15, 0.48, 0.42))):
            for k in range(count):
                a = 2 * np.pi * (k + 0.5 * (ring % 2) + rng.uniform(-0.2, 0.2)) / count
                go = np.cos(a) * side + 0.82 * np.sin(a) * back
                lean = -go + n * (0.45 if not ring else 0.2) + rng.normal(0, 0.12, 3)
                scene.set_down(("tooth", "tooth_2", "tooth_3")[ring], p - n * size * sink + go * size * wide, lean / np.linalg.norm(lean), size * long * rng.uniform(0.6, 1.25), 0)
    slime = kit.plain("slime", (0.05, 0.045, 0.055), 0.08)
    for eye in s.great:
        made("great_eye", *eye.ball(420, 760), wet_ball)
        for line, thick in eye.threads(2):
            kit.new_mesh("thread", *tube_mesh(line, thick, 8)[:2]).data.materials.append(slime)
    pieces_of = {}
    for number, (p, n, size, kind) in enumerate(s.eyes):
        key = (kind, number % 2)
        if key not in pieces_of:
            lids, ball, threads = small_piece(kind, 11 + 7 * len(pieces_of))
            first = [made("lids", *lids, look), made("ball", *ball, wet_ball)] + [kit.new_mesh("thread", *tube_mesh(line, thick, 6)[:2]) for line, thick in threads]
            for thing in first[2:]:
                thing.data.materials.append(slime)
            pieces_of[key] = [thing.data for thing in first]
            for thing in first:
                bpy.data.objects.remove(thing)
        whole = np.eye(4)
        up = np.array((0, 0, 1.0)) - n * n[2] if abs(n[2]) < 0.95 else np.array((0, 1.0, 0)) - n * n[1]
        up /= np.linalg.norm(up)
        a = rng.uniform(-0.6, 0.6)
        side = np.cross(up, n)
        whole[:3, :3] = np.stack((np.cos(a) * side + np.sin(a) * up, np.cos(a) * up - np.sin(a) * side, n), 1) * size / 12.0
        whole[:3, 3] = p - n * size * 0.60
        for mesh in pieces_of[key]:
            thing = bpy.data.objects.new("eye", mesh)
            thing.matrix_world = kit.Matrix(whole.tolist())
            bpy.context.scene.collection.objects.link(thing)
    tips = []
    for end, go, size in s.claws:
        out = go * 0.62 - np.array((0, 0, 0.50))
        size *= 0.85
        low = (nx.fine_claw(False).corners @ pieces.frame(out, np.pi).T)[:, 2].min() * size / pieces.TOOTH_LONG
        scene.set_down("claw", np.array((end[0], end[1], 0.8 - low)) - go * 4, out, size, np.pi)
        tips.append(np.hypot(*(end[:2] + go[:2] * size * 0.75)) * G)
    low = corners[corners[:, 2] * G < 60] * G
    far_ = np.hypot(low[:, 0], low[:, 1])
    print("OM1 farthest on the floor:", low[far_ > 350][:: max(1, (far_ > 350).sum() // 8)].round().tolist())
    print(f"OM1 floor out to {np.hypot(low[:, 0], low[:, 1]).max():.0f}, claws out to {max(tips):.0f}, wide {np.ptp(corners[:, 0]) * G:.0f}, lip lowest {rig.lip(4.71)[2] * G:.0f}")
    for kind, at, way, size, turn in (*EATEN, WEB):
        web = kind == "face"
        p, n = (np.array(at, float), np.array(way) / np.linalg.norm(way)) if web else s.f.hit(at, way, 420)
        x_, y_, _ = pieces.frame(n).T
        up = np.array((0, 0, 1.0)) - n * n[2]
        up /= np.linalg.norm(up)
        side = np.cross(up, n)
        c, q = np.cos(turn), np.sin(turn)
        thing = made(kind, *eaten.blister(kind, 3, web), look)
        whole = np.eye(4)
        whole[:3, :3], whole[:3, 3] = np.stack((c * side + q * up, c * up - q * side, n), 1) * size, p + n * 2.5 * size
        thing.matrix_world = kit.Matrix(whole.tolist())
        LOOK_AT[kind] = (p * G, n)
        print("OM1", kind, (p * G).round(), n.round(2))
    lip, out = rig.lip(SKULL[0], 0.86, -12), nx.OUT * 0.75 + np.array((0, 0, 0.35))
    corners_, faces_, layers_ = eaten.skull()
    thing = made("skull", corners_, faces_, layers_, eaten.bone_material())
    front = -out / np.linalg.norm(out)
    up = nx.BACK - front * (nx.BACK @ front); up /= np.linalg.norm(up)
    side = np.cross(front, up)
    c, q = np.cos(SKULL[2]), np.sin(SKULL[2])
    whole = np.eye(4)
    whole[:3, :3], whole[:3, 3] = np.stack((c * side + q * up, front, c * up - q * side), 1) * SKULL[1], lip
    thing.matrix_world = kit.Matrix(whole.tolist())
    LOOK_AT["skull"] = (lip * G, out)
    dishes = suckers()
    for p, n, size in s.suckers:
        d = float(s.f.at(p[None])[0])
        if p[2] < 2.5 or d < -2.0 or size < 1.3:
            continue
        x_, y_, _ = pieces.frame(n).T
        whole = np.eye(4)
        whole[:3, :3], whole[:3, 3] = np.stack((np.cos(spin := rng.uniform(0, 6.28)) * x_ + np.sin(spin) * y_, np.cos(spin) * y_ - np.sin(spin) * x_, n), 1) * size, p - n * (d - 0.10 * size - 0.8)
        thing = bpy.data.objects.new("sucker", dishes[rng.integers(len(dishes))])
        thing.matrix_world = kit.Matrix(whole.tolist())
        bpy.context.scene.collection.objects.link(thing)
    bpy.context.view_layer.update()
    for thing in bpy.context.scene.objects:
        thing.matrix_world = kit.Matrix.Scale(G, 4) @ thing.matrix_world
    # THE THROAT'S LIGHT reaches the teeth from behind, and a little of the floor before it.
    data = bpy.data.lights.new("throat", "POINT")
    data.energy, data.color, data.shadow_soft_size = 16e4, (0.36, 0.10, 1.0), 26
    lamp = bpy.data.objects.new("throat", data)
    lamp.location = (nx.MOUTH - nx.OUT * 98) * G
    bpy.context.scene.collection.objects.link(lamp)


def pictures(name, wanted):
    nx.room_light()
    kit.use_graphics_card(64)
    bpy.context.view_layer.update()
    sides = [side for side in ("front", "beside") if side in wanted]
    if sides:
        far.view(OUT_FOLDER, name, sides=sides, size=(1920, 810) if "large" in wanted else (1280, 540))
    kit.person(place=(0, -500, 0))
    if "near" in wanted:
        kit.camera((-420, -1180, 420), (0, -60, 290), 56)
        kit.picture(OUT_FOLDER / f"{name}_near.png", (1920, 1080) if "large" in wanted else (1280, 720))
    if "twelve" in wanted:
        kit.camera((0, -500 - 600, 90 + 1039), (0, -500, 90), far.WIDE)
        kit.picture(OUT_FOLDER / f"{name}_front_12.png", (1280, 540))
    for part in [thing for thing in bpy.context.scene.objects if thing.name.startswith("person")]:
        bpy.data.objects.remove(part)
    if "low" in wanted:
        kit.camera((0, -640, 170), (0, -120, 215), 88)
        kit.picture(OUT_FOLDER / f"{name}_low.png", (1280, 720))
    for kind, (p, n) in LOOK_AT.items():
        if kind in wanted:
            kit.camera(p + 330 * (n + (0, -0.35, 0.35)) / np.linalg.norm(n + (0, -0.35, 0.35)), p, 42)
            kit.picture(OUT_FOLDER / f"{name}_{kind}.png", (900, 700))
    if "arms" in wanted:
        for side, x in (("right", 1), ("left", -1)):
            at = kit.Vector((205 * x * G, -10 * G, 205 * G)) if hasattr(kit, "Vector") else np.array((205 * x, -10, 205.0)) * G
            kit.camera(np.array(at) + 760 * np.array((0.42 * x, -0.86, 0.30)), at, 50)
            kit.picture(OUT_FOLDER / f"{name}_arm_{side}.png", (1000, 1200))
    if "eye" in wanted:
        kit.camera((60, -620, 700), (95, -40, 440), 40)
        kit.picture(OUT_FOLDER / f"{name}_eye.png", (1280, 720))


def in_its_room(name):
    """The same body as the game would show it, with the player in front."""
    for thing in [k for k in bpy.context.scene.objects if k.type == "LIGHT" and k.name != "throat" or k.name.startswith(("floor", "person"))]:
        bpy.data.objects.remove(thing)
    nexus_room.room(0.35)
    kit.person(place=(0, -500, 0), colour=(0.45, 0.43, 0.42))
    kit.camera((-420, -1180, 420), (0, -60, 290), 56)
    kit.picture(OUT_FOLDER / f"{name}_room_near.png", (1920, 1080))
    for metres in (8, 12):
        kit.camera((0, -500 - 50 * metres, 90 + 86.6 * metres), (0, -500, 90), far.WIDE)
        kit.picture(OUT_FOLDER / f"{name}_room_{metres}.png", (1920, 810))


if __name__ == "__main__":
    name, step, *wanted = sys.argv[sys.argv.index("--") + 1:]
    OUT_FOLDER.mkdir(parents=True, exist_ok=True)
    kit.fresh_scene()
    assemble(build(float(step)))
    pictures(name, wanted)
    if "room" in wanted:
        in_its_room(name)
