"""Three rough new bodies for the Void Nexus. Form only: grey clay, with the real teeth and eyes. `-- <A|B|C> ...`"""
import pathlib, sys
sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent), str(pathlib.Path(__file__).resolve().parents[1])]
import blender_kit as kit
import numpy as np
import nexus_new as nx
import nexus_rig as rig
import pieces
import today_far as far
import inspect
from field import Ball, Field, Tube, noise, ridges, spline
bpy = kit.bpy
# A DARK EYEBALL: the Voidling's is pale with red veins, which on an eye of this size reads as pink flesh.
_source = inspect.getsource(nx.game.eye_material).replace("(0.36, 0.27, 0.20), (0.17, 0.04, 0.11)", "(0.060, 0.052, 0.058), (0.008, 0.003, 0.012)")
exec(_source, nx.game.__dict__)
G = rig.IN_GAME
OUT_FOLDER = pathlib.Path("C:/vn1_shots/r")


def aim(mouth, tilt, wide, high):
    """The mouth with its five rings of teeth as it is, set in another place and turned another way."""
    t = np.radians(tilt)
    new = dict(MOUTH=np.array(mouth, float), OUT=np.array((0, -np.cos(t), np.sin(t))), BACK=np.array((0, np.sin(t), np.cos(t))), WIDE=float(wide), HIGH=float(high))
    for module in (rig, nx):
        for name, value in new.items():
            setattr(module, name, value)
    nx.hollow = lambda: [Disc(nx.MOUTH - nx.OUT * sink, nx.WIDE * share, nx.HIGH * share, 30) for _, sink, _, share in nx.TEETH] + [Disc(nx.MOUTH - nx.OUT * 128, 21, 17, 30)]


class Disc(Ball):
    """An egg shape that lies in the plane of the mouth: `wide` and `high` in it, `deep` along the way out."""
    def __init__(self, centre, wide, high, deep, out=None, back=None):
        out, back = nx.OUT if out is None else out, nx.BACK if back is None else back
        self.c, self.r, self.m = np.array(centre, float), np.array((wide, high, deep), float), np.stack((np.cross(back, out), back, out), 1)


def strands(points, radii, count, turns, loose=0.55, seed=0.0, shares=None, steps=56):
    """`count` tentacles wound round one line; `loose` is how far each lies from it, against the thickness, from its start to its end."""
    line = spline(points, steps)
    t = np.linspace(0, 1, steps)
    along = np.gradient(line, axis=0)
    along /= np.linalg.norm(along, axis=1, keepdims=True)
    a = np.zeros_like(line)
    before = np.cross(along[0], (0.3, 0.2, 1.0))
    for k in range(steps):
        before = before - along[k] * (before @ along[k])
        before /= np.linalg.norm(before)
        a[k] = before
    b = np.cross(along, a)
    thick = np.interp(t, np.linspace(0, 1, len(radii)), radii)
    away = np.interp(t, np.linspace(0, 1, np.size(loose)), np.atleast_1d(loose)) * thick
    out = []
    for k in range(count):
        turn = seed + 2 * np.pi * k / count + 2 * np.pi * turns * t + 0.5 * np.sin(5 * t + k * 2 + seed)
        own = (shares[k] if shares else 1.0) * thick * {1: 1.0, 2: 0.70, 3: 0.60, 4: 0.52, 5: 0.46}[count]
        out.append((line + away[:, None] * (np.cos(turn)[:, None] * a + np.sin(turn)[:, None] * b), own))
    return out


class Shape:
    def __init__(self):
        self.f = Field((-300, -290, -8), (300, 240, 470), 2.6, far=60)
        self.small, self.eyes, self.claws, self.gums = [], [], [], []

    def ball(self, at, radii, soft=34, turn=(0, 0, 0)):
        self.f.add(Ball(at, radii, turn), soft)

    def wind(self, points, radii, count, turns, soft=6, **more):
        got = strands(points, radii, count, turns, **more)
        for line, thick in got:
            line = line.copy(); line[:, 2] = np.maximum(line[:, 2], thick * 0.72)
            self.f.add(Tube(line, thick), soft)
        return got

    def root(self, angle, top, out, thick, bend, count=3, start=58, seed=0.0, first=0.0):
        """A bundle as thick as a man's body: down the trunk, winding round it, and out over the floor until it is thin."""
        a0, points, radii = np.radians(angle), [], []
        for t in np.linspace(0, 1, 9):
            a = a0 + np.radians(bend) * (1.25 * (t - 0.45))
            r = np.interp(t, (0, 0.30, 0.52, 1), (start, start + 26, 112, out))
            z = np.interp(t, (0, 0.30, 0.52, 0.66, 1), (top, top * 0.55, 34, thick * 0.75, 3))
            points.append((r * np.sin(a), 24 - r * np.cos(a) + first, z))
            radii.append(thick * np.interp(t, (0, 0.2, 0.5, 0.72, 1), (0.95, 1.2, 1.15, 0.62, 0.10)))
        return self.wind(points, radii, count, 1.0, soft=4, loose=(0.55, 0.6, 0.66, 0.4, 0.1), seed=seed)

    def arm(self, points, radii, count, turns, loose, seed, fingers, long, wrist_soft=5, shares=None, ahead=None):
        """Tentacles that have grown into one arm and part again towards the hand; each ends in a claw."""
        self.wind(points, radii, count, turns, loose=loose, seed=seed, shares=shares)
        elbow = np.array(points[len(points) // 2], float)
        wrist = np.array(points[-1], float)
        way = wrist - points[-2]
        flat = np.array((way[0], way[1], 0)) / max(np.hypot(*way[:2]), 1e-6)
        if ahead is not None:
            flat = np.array((*ahead, 0.0)) / np.hypot(*ahead)
        aside = np.array((flat[1], -flat[0], 0))
        for spread, reach in fingers:
            go = flat * np.cos(spread) + aside * np.sin(spread)
            end = wrist + go * long * reach
            knee = wrist + go * long * reach * 0.55 + (0, 0, 10 + 0.22 * long)
            root = wrist - way / np.linalg.norm(way) * 46 + aside * np.sin(spread) * radii[-1] * 0.8
            end[2] = 15
            r = radii[-1] * 0.50
            self.f.add(Tube(spline((root, wrist + go * 6 + (0, 0, 6), knee, end), 20), np.interp(np.linspace(0, 1, 20), (0, 0.3, 0.6, 1), (r, r * 1.05, r * 0.8, r * 0.55))), wrist_soft)
            self.claws.append((end, go, 40 * reach ** 0.5 * (r / 13)))
        return elbow, wrist

    def mouth(self, soft=34):
        self.f.add(Disc(nx.MOUTH - nx.OUT * 50, nx.WIDE * 1.22, nx.HIGH * 1.26, 74), soft)

    def sinews(self, turns, long, seed=0):
        """Cords that hold the lip, stretched back over the head; they stand out under the skin and keep it from being smooth."""
        for k, turn in enumerate(turns):
            points = []
            for q in np.linspace(0, 1, 7):
                p = rig.lip(turn, 1.02 + 0.55 * q) - nx.OUT * (2 + long * q)
                d = float(self.f.at(p[None])[0])
                n = self.f.slope(p[None])[0]
                points.append(p - n * (d - 2.0 * np.sin(np.pi * q) + 5 * q * q))
            self.f.add(Tube(spline(points, 16), (8.5 + 2.5 * np.sin(k * 2.1 + seed)) * np.interp(np.linspace(0, 1, 16), (0, 0.3, 1), (1.2, 0.85, 0.35))), 9)

    def drips(self, count=8, long=(40, 95), seed=1):
        """Thin tentacles that hang from the lower lip."""
        rng = np.random.default_rng(seed)
        for turn in np.linspace(np.pi * 1.12, np.pi * 1.88, count):
            p, fall = rig.lip(turn, 1.06, 4), rng.uniform(*long)
            line = spline([p + nx.BACK * 6, p + nx.OUT * 9, p + nx.OUT * 13 - (0, 0, fall * 0.4), p + nx.OUT * 4 + (rng.uniform(-18, 18), 0, -fall)], 14)
            self.f.add(Tube(line, np.linspace(rng.uniform(6, 9), 1.6, 14)), 6)

    def spines(self, start, towards, steps, size):
        """Bare vertebrae and torn thorns along its back."""
        for k in range(steps):
            q = np.array(start, float) + (np.array(towards[1], float) - start) * k / (steps - 1)
            p, n = self.f.hit(q, towards[0], 400)
            big = size * (0.75 + 0.5 * abs(np.sin(k * 1.7)))
            self.f.add(Tube(spline((p - n * big * 0.4 + (0, 0, -4), p + n * big * 0.9, p + n * big * 1.5 + (0, 10, big * 0.9)), 7), np.linspace(big * 0.85, 1.5, 7)), 7)

    def lip(self):
        a = np.linspace(0, 2 * np.pi, 60)
        self.f.add(Tube(rig.lip(a), 13 + 4 * np.sin(a * 5 + 1) + 2.5 * np.sin(a * 11)), 12)
        for shape in nx.hollow():
            self.f.cut(shape, 7)

    def small_mouth(self, at, towards, size):
        """In a gap: a mouth of its own with a closed ring of teeth. `towards` is the way in."""
        p, n = self.f.hit(at, towards, 300)
        n = n - np.array((0, 0, 0.35)) * (n[2] < -0.2)
        n /= np.linalg.norm(n)
        side = np.cross((0, 0, 1.0), n); side /= np.linalg.norm(side)
        back = np.cross(n, side)
        a = np.linspace(0, 2 * np.pi, 30)
        self.f.add(Tube(p + n * size * 0.1 + size * 1.05 * (np.cos(a)[:, None] * side + 0.82 * np.sin(a)[:, None] * back), size * 0.30), size * 0.4)
        for deep, share in ((0, 0.86), (0.6, 0.66), (1.2, 0.44)):
            self.f.cut(Disc(p - n * size * deep, size * share, size * share * 0.82, size * 0.62, n, back), size * 0.15)
        self.small.append((p, n, side, back, size))

    def eye(self, at, towards, size, turn=0.0):
        p, n = self.f.hit(at, towards, 420)
        self.eyes.append((p, n, size, turn))

    def eye_from(self, middle, turns, rises, size, turn=0.0):
        a, b = np.radians(turns), np.radians(rises)
        towards = -np.array((np.sin(a) * np.cos(b), -np.cos(a) * np.cos(b), np.sin(b)))
        self.eye(np.array(middle) - towards * 235, towards, size, turn)

    def head(self, root, points, thick, end=None, torn=False):
        """A heavy tentacle on the head, two grown into one. `end`: it swells and splits open round an eye or a small mouth; `torn`: a ragged stump."""
        root = np.array(root, float)
        line = spline([root] + [root + np.array(p, float) for p in points], 44)
        t = np.linspace(0, 1, 44)
        r = thick * (np.interp(t, (0, 0.18, 0.7, 1), (1.6, 1.05, 0.95, 0.8)) if torn else np.interp(t, (0, 0.18, 0.55, 0.80, 1), (1.7, 1.1, 0.80, 0.72, 0.95)) if end else np.interp(t, (0, 0.18, 0.55, 1), (1.7, 1.1, 0.70, 0.05)))
        r = r * (1 + 0.10 * np.sin(t * 34))
        self.f.add(Tube(line, r), 14)
        x = np.cross(np.gradient(line, axis=0), (0.2, 0.1, 1)); x /= np.linalg.norm(x, axis=1, keepdims=True)
        self.f.add(Tube(line[:36] + x[:36] * r[:36, None] * 0.75, r[:36] * np.linspace(0.6, 0.15, 36)), 5)
        tip, go = line[-1], line[-1] - line[-4]
        go /= np.linalg.norm(go)
        side = np.cross(go, (0.2, 0.1, 1)); side /= np.linalg.norm(side); up = np.cross(go, side)
        if torn:
            for k in range(5):
                a = 2 * np.pi * k / 5 + 0.6
                q = tip + (np.cos(a) * side + np.sin(a) * up) * thick * 0.5
                self.f.add(Tube((q - go * thick * 0.5, q + go * thick * (0.4 + 0.5 * (k % 2)), q + go * thick * (0.9 + 0.8 * (k % 3)) - (0, 0, 4)), (thick * 0.36, thick * 0.24, 1.0)), 4)
            self.f.cut(Ball(tip + go * thick * 0.3, thick * 0.42), 3)
        elif end:
            # LONG RAGGED FLAPS stand round what it carries, so that it is a torn end that opened and no ball on a stalk.
            for k in range(5):
                a = 2 * np.pi * k / 5 + 0.3
                w = np.cos(a) * side + np.sin(a) * up
                far_ = 1.1 + 0.9 * ((k * 2) % 5) / 4
                self.f.add(Tube(spline((tip - go * thick * 0.9 + w * thick * 0.6, tip + go * thick * 0.5 + w * thick * 1.05, tip + go * thick * (0.7 + far_) + w * thick * (0.9 + 0.35 * (k % 2))), 8), np.linspace(thick * 0.42, 1.2, 8)), 6)
            if end == "eye":
                self.f.add(Ball(tip, thick * 1.12), 14)
                self.eyes.append((tip + go * thick * 1.02, go, thick * 0.66, 0.2))
            else:
                self.small_mouth(tip + go * thick * 4, -go, thick * 0.80)

    def eaten(self, what, at, towards, turn=0.0):
        """Something it swallowed presses against the skin from inside."""
        p, n = self.f.hit(at, towards, 300)
        p = p + n * 3.5
        side = np.cross((0, 0, 1.0), n); side /= np.linalg.norm(side)
        up = np.cross(n, side)
        c, s, big = np.cos(turn), np.sin(turn), 1.5
        side, up = big * (c * side + s * up), big * (c * up - s * side)
        if what == "ribs":
            self.f.add(Tube([p + up * h - n * 1 for h in np.linspace(-20, 20, 6)], 3.6), 5)
            for k in range(5):
                for way in (-1, 1):
                    h = 17 - 8.5 * k
                    self.f.add(Tube([p + up * (h - 5 * q * q) + side * way * 21 * np.sin(q * 1.35) + n * (3.5 - 9 * (1 - np.cos(q * 1.35))) for q in np.linspace(0.05, 1, 8)], 2.6), 4)
        elif what == "helmet":
            self.f.add(Ball(p + n * 1, (11, 11, 14)), 5)
            self.f.add(Tube([p + side * 12.5 * np.cos(a) + n * (1 + 12.5 * np.sin(a)) - up * 5 for a in np.linspace(-0.3, 3.45, 14)], 2.4), 3)
            self.f.add(Tube((p + n * 12 + up * 11, p + n * 14.5 - up * 1, p + n * 14 - up * 13), 2.4), 3)
        else:
            self.f.add(Ball(p + n * 1.5, (8.5, 5, 9)), 4)
            for k, a in enumerate((-0.95, -0.30, 0.0, 0.28, 0.6)):
                go = up * np.cos(a) + side * np.sin(a)
                self.f.add(Tube((p + n * 2 + go * 5, p + n * 6 + go * 14, p + n * 3.5 + go * (23 if k else 17)), (2.9, 2.6, 2.0)), 3)


ALL_ROUND = (0.35, 0.85, 1.25, 1.75, 2.2, 2.75, 3.3, 3.75, 5.6, 6.05)


def low_things(s, wide):
    """Between and on the bundles, where the camera sees them from above: small mouths, eyes and what it has eaten."""
    down = lambda x, y, z=0.62: -np.array((x, y, z)) / np.linalg.norm((x, y, z))
    for a, size in ((-24, 19), (38, 16), (96, 20), (-84, 17), (150, 17), (-140, 15)):
        x, y = np.sin(np.radians(a)), -np.cos(np.radians(a))
        s.small_mouth((x * wide * 1.7, 20 + y * wide * 1.7, 62 + 0.62 * wide * 0.8), down(x, y, 0.5), size)
    for a, size in ((-6, 10), (14, 8), (-42, 9), (58, 10), (74, 7), (-66, 8), (120, 9), (-112, 10), (176, 9)):
        x, y = np.sin(np.radians(a)), -np.cos(np.radians(a))
        s.eye((x * wide * 1.7, 20 + y * wide * 1.7, 88 + 0.5 * wide * 0.8), down(x, y, 0.4), size)


def A():
    """THE WAVE: a body that rears up behind and falls forward over the player."""
    aim((4, -112, 190), 24, 98, 72)
    s = Shape()
    s.ball((0, 34, 96), (92, 82, 104), 40)
    s.ball((6, 34, 200), (128, 104, 84), 44, (-22, 0, 0))
    s.ball((26, 66, 272), (100, 84, 58), 34, (-26, 10, 0))
    s.ball((-56, 10, 252), (58, 58, 44), 30, (0, -20, 0))
    s.mouth()
    s.sinews(ALL_ROUND, 95)
    for angle, top, out, thick, bend, seed in ((10, 140, 172, 33, 50, 0.0), (-46, 160, 188, 31, -54, 1.0), (62, 165, 196, 35, 44, 2.0), (112, 165, 200, 32, -46, 0.4), (160, 175, 190, 36, 50, 1.4), (-150, 160, 200, 32, 44, 2.4), (-98, 165, 192, 34, -42, 3.0)):
        s.root(angle, top, out, thick, bend, seed=seed)
    s.ball((122, 28, 256), (52, 48, 46), 22, (0, 24, 0))
    s.ball((104, 30, 284), (26, 34, 20), 16, (0, 20, 0))
    s.arm(((100, 34, 262), (156, 34, 280), (216, 14, 262), (222, -30, 176), (184, -84, 96), (136, -124, 42)), (50, 47, 34, 36, 34, 24), 4, 1.1, (0.42, 0.42, 0.46, 0.62), 0.3, ((-0.95, 0.9), (-0.32, 1.15), (0.28, 1.1), (0.92, 0.85)), 62)
    s.f.add(Tube(spline(((214, 10, 262), (238, 30, 288), (244, 58, 322)), 9), np.linspace(24, 2, 9)), 12)
    s.arm(((-108, 40, 232), (-156, 62, 246), (-206, 48, 206), (-210, 0, 120), (-180, -46, 58), (-142, -78, 26)), (36, 31, 23, 27, 30, 22), 5, 1.5, (0.4, 0.5, 0.78, 1.1, 1.05, 0.7), 1.0, ((-0.9, 1.0), (-0.2, 1.25), (0.5, 0.95)), 58)
    s.spines((26, 260, 150), ((0, -1, 0), (30, 260, 292)), 6, 15)
    s.lip()
    s.drips()
    s.head((66, 82, 296), ((24, 26, 38), (82, 26, 62), (142, -22, 44), (158, -78, -8)), 20, "eye")
    s.head((-20, 100, 298), ((-14, 30, 44), (-60, 58, 84), (-128, 50, 88), (-160, 26, 44)), 22)
    s.head((-84, 40, 262), ((-34, 4, 34), (-82, -24, 36), (-112, -72, -4), (-106, -112, -56)), 17, "mouth")
    s.head((40, 124, 270), ((18, 48, 20), (44, 100, -10), (36, 134, -78), (20, 150, -120)), 21)
    s.head((16, 52, 318), ((6, 2, 26), (18, -6, 52)), 18, torn=True)
    s.head((-50, 96, 286), ((-22, 26, 20), (-44, 40, 18)), 14, torn=True)
    low_things(s, 122)
    s.eaten("ribs", (-70, -190, 345), (0.02, 0.72, -0.62), 0.35)
    s.eaten("hand", (74, -190, 330), (0.0, 0.78, -0.45), 0.5)
    s.eaten("helmet", (-190, -170, 170), (0.45, 0.88, 0.0), 0.2)
    s.eye_from((26, 40, 258), -26, 44, 42, 0.15)
    for t, r, size in ((26, 40, 15), (44, 58, 12), (-56, 32, 16), (-66, 58, 11), (8, 72, 10), (60, 30, 9), (-2, 26, 11), (16, 24, 7), (-40, 74, 7)):
        s.eye_from((14, 34, 252), t, r, size)
    return s


def B():
    """THE SPRAWL: broad and low, hung between two arms whose elbows stand above its back."""
    aim((-6, -118, 156), 30, 120, 74)
    s = Shape()
    s.ball((0, 30, 84), (112, 92, 84), 44)
    s.ball((0, 20, 168), (156, 112, 76), 44, (-14, 0, 0))
    s.ball((56, 60, 222), (88, 76, 50), 32, (-16, 16, 0))
    s.ball((-74, 44, 206), (72, 70, 46), 32, (-10, -16, 0))
    s.mouth(38)
    s.sinews(ALL_ROUND, 90)
    for angle, top, out, thick, bend, seed in ((14, 100, 178, 33, 60, 0.0), (-32, 110, 186, 31, -56, 1.0), (72, 130, 204, 36, 44, 2.0), (118, 130, 206, 33, -46, 0.4), (164, 140, 196, 36, 50, 1.4), (-148, 130, 204, 33, 46, 2.4), (-100, 130, 206, 36, -44, 3.0), (-66, 105, 190, 29, 50, 3.6)):
        s.root(angle, top, out, thick, bend, start=70, seed=seed)
    s.ball((146, 24, 196), (54, 50, 46), 22)
    s.ball((-140, 28, 190), (42, 42, 38), 22)
    s.arm(((116, 28, 196), (176, 34, 246), (226, 26, 322), (246, -26, 250), (218, -84, 128), (166, -130, 42)), (50, 46, 31, 36, 34, 24), 4, 1.0, (0.40, 0.45, 0.42, 0.62), 0.3, ((-0.95, 0.9), (-0.32, 1.15), (0.28, 1.1), (0.92, 0.85)), 64)
    s.f.add(Tube(spline(((224, 24, 318), (236, 46, 354), (226, 76, 396)), 9), np.linspace(24, 2, 9)), 12)
    s.arm(((-116, 32, 190), (-164, 56, 232), (-210, 66, 296), (-236, 12, 216), (-220, -44, 100), (-178, -86, 28)), (38, 32, 22, 27, 30, 22), 5, 1.4, (0.4, 0.5, 0.65, 1.1, 1.05, 0.7), 1.0, ((-0.9, 1.0), (-0.2, 1.25), (0.5, 0.95)), 58)
    s.f.add(Tube(spline(((-208, 68, 292), (-222, 92, 322), (-214, 116, 352)), 9), np.linspace(17, 2, 9)), 10)
    s.spines((10, 260, 110), ((0, -1, 0), (30, 260, 236)), 6, 15)
    s.lip()
    s.drips(9, (30, 70))
    s.head((72, 88, 246), ((14, 28, 44), (18, 28, 96), (-24, -18, 122), (-70, -66, 96)), 20, "eye")
    s.head((-24, 104, 232), ((-14, 36, 40), (-54, 74, 70), (-112, 74, 58), (-150, 48, 10)), 22)
    s.head((-92, 66, 226), ((-28, 12, 40), (-40, -26, 72), (-18, -78, 62), (6, -112, 24)), 16, "mouth")
    s.head((100, 108, 212), ((38, 46, 20), (76, 92, -4), (76, 130, -70), (52, 146, -120)), 21)
    s.head((12, 66, 262), ((2, 0, 26), (-10, -4, 50)), 18, torn=True)
    low_things(s, 130)
    s.eaten("ribs", (-104, -170, 300), (0.0, 0.70, -0.65), 0.4)
    s.eaten("hand", (112, -170, 280), (0.0, 0.75, -0.5), 0.4)
    s.eaten("helmet", (-150, -200, 130), (0.12, 1, 0.0), 0.2)
    s.eye_from((56, 34, 200), 18, 46, 42, -0.12)
    for t, r, size in ((-14, 46, 15), (-36, 54, 12), (-52, 34, 17), (58, 44, 12), (4, 72, 10), (-66, 56, 9), (-4, 32, 9), (44, 70, 8), (-26, 34, 7)):
        s.eye_from((10, 20, 190), t, r, size)
    return s


def C():
    """THE HOOK: a neck of wound bundles that rises on one side, arches over and hangs its mouth above the player."""
    aim((14, -128, 180), 18, 96, 74)
    s = Shape()
    neck = ((-40, 60, 0), (-74, 74, 90), (-84, 66, 190), (-50, 36, 290), (6, -10, 312), (30, -48, 262))
    s.f.add(Tube(spline(neck, 24), np.interp(np.linspace(0, 1, 24), (0, 0.3, 0.6, 0.85, 1), (70, 46, 40, 46, 56))), 20)
    s.wind(neck, (100, 72, 60, 60, 66, 70), 5, 1.35, soft=4, loose=(0.70, 0.68, 0.64, 0.58, 0.42), seed=0.5)
    s.ball((0, 34, 60), (92, 78, 66), 40)
    s.ball((22, -66, 214), (104, 74, 78), 32, (14, 0, 0))
    s.mouth(28)
    s.sinews(ALL_ROUND, 80)
    for angle, top, out, thick, bend, seed in ((4, 80, 180, 33, 62, 0.0), (-40, 110, 192, 31, -58, 1.0), (48, 110, 196, 35, 52, 2.0), (104, 160, 204, 33, -46, 0.4), (150, 180, 200, 36, 50, 1.4), (-150, 170, 204, 33, 46, 2.4), (-98, 140, 204, 35, -46, 3.0)):
        s.root(angle, top, out, thick, bend, start=60, seed=seed, first=24)
    s.ball((70, 40, 122), (56, 54, 60), 34)
    s.ball((104, 50, 172), (48, 46, 44), 24)
    s.arm(((86, 54, 168), (146, 70, 212), (212, 58, 250), (232, 4, 176), (204, -62, 94), (158, -110, 42)), (47, 44, 32, 36, 34, 24), 4, 1.1, (0.42, 0.42, 0.46, 0.62), 0.3, ((-0.95, 0.9), (-0.32, 1.15), (0.28, 1.1), (0.92, 0.85)), 62)
    s.f.add(Tube(spline(((212, 60, 250), (234, 84, 280), (238, 110, 318)), 9), np.linspace(23, 2, 9)), 12)
    s.arm(((-96, 66, 178), (-142, 80, 206), (-196, 66, 196), (-198, 24, 114), (-180, -34, 54), (-144, -74, 26)), (34, 30, 22, 27, 30, 22), 5, 1.5, (0.4, 0.5, 0.75, 1.1, 1.05, 0.7), 1.0, ((-0.9, 1.0), (-0.2, 1.25), (0.5, 0.95)), 58)
    s.wind(((-44, -110, 120), (-54, -80, 84), (-44, -36, 40)), (12, 9, 16), 2, 0.8, seed=1, loose=0.8)
    s.wind(((60, -106, 132), (48, -76, 84), (56, -26, 34)), (14, 9, 17), 2, 0.8, seed=2, loose=0.8)
    s.spines((-60, 280, 60), ((0, -1, 0), (-60, 280, 290)), 9, 15)
    s.lip()
    s.drips()
    s.head((40, -4, 306), ((26, 20, 34), (82, 8, 48), (130, -44, 18), (132, -96, -38)), 20, "eye")
    s.head((-46, 54, 318), ((-12, 34, 34), (-56, 76, 56), (-118, 82, 30), (-150, 60, -20)), 22)
    s.head((-52, 0, 300), ((-34, 2, 34), (-82, -28, 34), (-108, -78, -8), (-98, -116, -60)), 16, "mouth")
    s.head((-80, 108, 230), ((-10, 50, 16), (-24, 98, -16), (-14, 128, -80), (4, 142, -120)), 21)
    s.head((-4, 6, 346), ((4, -6, 26), (14, -18, 50)), 18, torn=True)
    low_things(s, 122)
    s.eaten("ribs", (-30, -190, 330), (0.0, 0.8, -0.45), 0.4)
    s.eaten("hand", (-120, -200, 150), (0.12, 1, 0), -0.2)
    s.eaten("helmet", (96, -200, 110), (0.0, 1, 0), 0.2)
    s.eye_from((26, -40, 236), 30, 46, 40, -0.12)
    for t, r, size in ((-14, 42, 15), (-36, 48, 13), (-58, 30, 14), (62, 40, 11), (0, 70, 10), (-22, 68, 8), (54, 62, 8), (-4, 26, 8)):
        s.eye_from((22, -40, 230), t, r, size)
    return s


def clay(name):
    """Three skins, roughly: wet black, dry dark grey, and a thin one with light behind it."""
    n = kit.Nodes(name)
    dry, thin, open_ = n.layer("dry"), n.layer("thin"), n.layer("open")
    colour = n.mix(n.mix((0.014, 0.012, 0.014), (0.058, 0.055, 0.058), dry), (0.050, 0.036, 0.062), thin)
    colour = n.mix(tuple(0.004 for _ in range(3)), colour, open_)
    n.set(Base_Color=colour, Roughness=n.math("ADD", n.math("MULTIPLY", dry, 0.42), n.fit(n.noise(5, 5), 0.35, 0.65, 0.26, 0.44)), Emission_Color=(0.36, 0.09, 1.0))
    n.set(Emission_Strength=n.math("ADD", n.math("MULTIPLY", n.layer("throat"), 1.6), n.math("MULTIPLY", n.math("MULTIPLY", thin, n.fit(n.noise(26, 3), 0.42, 0.70)), 0.05)))
    return n.material


def show(name):
    kit.fresh_scene()
    s = {"A": A, "B": B, "C": C}[name]()
    f = s.f
    corners, faces = kit.quads_of(f)
    away = f.slope(corners)
    deep = np.clip(-(corners - nx.MOUTH) @ nx.OUT, 0, None)
    inside = np.clip((6 - np.min([shape(corners) for shape in nx.hollow()], axis=0)) / 7, 0, 1)
    throat = inside * np.clip((deep - 55) / 75, 0, 1) ** 1.4
    for p, n, side, back, size in s.small:
        off = corners - p
        wide = np.hypot(off @ side, (off @ back) / 0.82) / size
        throat = np.maximum(throat, 0.7 * (wide < 0.62) * np.clip((-(off @ n) / size - 0.8) / 0.8, 0, 1) * (-(off @ n) / size < 2.4))
    shade = f.shade(corners, away, (5, 12, 26))
    sinew, folds = ridges(corners * (1, 1, 0.35), 21, 1, 3), ridges(corners + 8 * np.sin(corners[:, ::-1] / 21), 34, 6, 3)
    warts = np.clip(noise(corners, 9, 4) - 0.35, 0, 1) * np.clip(noise(corners, 60, 5) * 3, 0, 1)
    lift = (6.0 * (sinew - 0.62) + 5.0 * (folds - 0.62) + 5 * warts) * (1 - inside)
    dry = np.clip(0.55 + 0.9 * (corners[:, 1] - 20) / 120 + 0.9 * np.clip((np.abs(corners[:, 0]) - 150) / 60, 0, 1) + 0.5 * noise(corners, 55, 8) - 0.5 * np.clip(away[:, 2] - 0.4, 0, 1), 0, 1) * (1 - inside)
    dry *= np.clip((np.linalg.norm(corners - nx.MOUTH, axis=1) - 105) / 50, 0, 1)
    thin = np.clip(1.25 - np.linalg.norm((corners - (0, -60, 92)) / (75, 60, 46), axis=1), 0, 1) * (1 - inside)
    scene = nx.Scene()
    body = kit.new_mesh("body", corners + away * lift[:, None], faces)
    for layer, values in (("open", np.clip(shade - 0.4 * np.clip(0.55 - sinew, 0, 1), 0, 1)), ("throat", throat), ("dry", dry), ("thin", thin)):
        kit.paint(body, layer, values)
    body.data.materials.append(clay("clay"))
    rng = np.random.default_rng(4)
    nx.teeth(scene, f, rng)
    for p, n, side, back, size in s.small:
        for ring, (count, sink, wide, long) in enumerate(((13, 0.05, 0.92, 0.80), (11, 0.60, 0.72, 0.60), (8, 1.15, 0.48, 0.42))):
            for k in range(count):
                a = 2 * np.pi * (k + 0.5 * (ring % 2) + rng.uniform(-0.2, 0.2)) / count
                go = np.cos(a) * side + 0.82 * np.sin(a) * back
                lean = -go + n * (0.45 if not ring else 0.2) + rng.normal(0, 0.12, 3)
                scene.set_down(("tooth", "tooth_2", "tooth_3")[ring], p - n * size * sink + go * size * wide, lean / np.linalg.norm(lean), size * long * rng.uniform(0.75, 1.15), 0)
    for p, n, size, turn in s.eyes:
        scene.set_down("eye_half" if size > 13 else str(rng.choice(("eye_open", "eye_half", "eye_slit"))), p, n, size, turn or rng.uniform(-0.4, 0.4))
    for end, go, size in s.claws:
        out = go * 0.62 - np.array((0, 0, 0.50))
        low = (nx.fine_claw(False).corners @ pieces.frame(out, np.pi).T)[:, 2].min() * size / pieces.TOOTH_LONG
        scene.set_down("claw", np.array((end[0], end[1], 0.8 - low)) - go * 4, out, size, np.pi)
    bpy.context.view_layer.update()
    for thing in bpy.context.scene.objects:
        thing.matrix_world = kit.Matrix.Scale(G, 4) @ thing.matrix_world
    flat = (corners + away * lift[:, None]) * G
    low = flat[flat[:, 2] < 60]
    print("OM1", name, f"high {flat[:, 2].max():.0f} wide {np.ptp(flat[:, 0]):.0f} on the floor out to {np.hypot(low[:, 0], low[:, 1]).max():.0f}; lip lowest {rig.lip(4.71)[2] * G:.0f}")
    nx.room_light()
    kit.use_graphics_card(40)
    bpy.context.view_layer.update()
    far.view(OUT_FOLDER, name, sides=("front", "beside"))
    figure = kit.person(place=(0, -500, 0))
    kit.camera((-420, -1180, 420), (0, -60, 290), 56)
    kit.picture(OUT_FOLDER / f"{name}_near.png", (1280, 720))
    for part in figure:
        bpy.data.objects.remove(part)
    kit.person(place=(0, -500, 0))
    kit.camera((0, -500 - 600, 90 + 1039), (0, -500, 90), far.WIDE)
    kit.picture(OUT_FOLDER / f"{name}_front_12.png", (1280, 540))


if __name__ == "__main__":
    for which in sys.argv[sys.argv.index("--") + 1:]:
        show(which)
