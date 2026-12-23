"""The Voidling: a small eldritch horror, all of its surface made from nothing by this script.

Black wet skin, one wide mouth with rows of teeth where a head would be, eyes where no eyes belong, thin tentacles in place of
fingers and on its back. It is built on the joints of a skeleton that a file outside the repository names, so it walks and
strikes with that skeleton's clips. The front is towards minus y and the lengths are centimetres.

`describe(joints, shape, seed)` returns everything `blender_kit.py` needs. The same shape and seed give the same body.
"""

from __future__ import annotations

import json
import pathlib

import numpy as np
from field import Ball, Cone, Field, Tube, spline

SHAPES = ("crater", "lamprey", "split")
FINGERS = ("thumb", "index", "middle", "ring", "pinky")


def joints_from(path) -> dict[str, np.ndarray]:
    """Joint places from a file written outside the repository; its y is turned round, as Unreal's is the other way."""
    rows = json.loads(pathlib.Path(path).read_text())
    return {row["name"]: np.array([row["pos"][0], -row["pos"][1], row["pos"][2]]) for row in rows}


class Body:
    def __init__(self, joints, seed):
        self.j = joints
        self.rng = np.random.default_rng(seed)
        self.seed = seed
        self.f = Field((-78, -48, -4), (78, 52, 178), 0.5)
        self.tubes, self.teeth, self.eyes, self.flesh, self.lines = [], [], [], [], []

    # the body's trunk and limbs -------------------------------------------------------------------------------------

    def limbs(self, arm=1.0, forearm=1.0, leg=1.0):
        f, j = self.f, self.j
        for s, x in (("l", 1), ("r", -1)):
            up, low, hand = j[f"upperarm_{s}"], j[f"lowerarm_{s}"], j[f"hand_{s}"]
            f.add(Cone(up, low, 6.2 * arm, 3.9 * arm), 5, f"upperarm_{s}")
            f.add(Ball(up + (x * 1, 0, 0), np.array((7.5, 7.5, 7.0)) * arm), 6, f"upperarm_{s}")
            f.add(Ball(up * 0.55 + low * 0.45 + (x * 1.5, 2, 0), np.array((3.6, 3.6, 8)) * arm), 3, f"upperarm_{s}")
            f.add(Ball(low + (x, 2.5, 0), 3.3 * arm), 2, f"lowerarm_{s}")
            f.add(Cone(low, hand, 4.2 * arm, 3.0 * forearm), 4, f"lowerarm_{s}")
            mid = low * 0.62 + hand * 0.38
            f.add(Ball(mid + (x * 1.6, 1, 0), np.array((4.4, 4.6, 10)) * forearm, (0, -14 * x, 0)), 4, f"lowerarm_{s}")
            f.add(Ball(hand + (0, -1.5, -3), np.array((3.6, 5.6, 5.4)) * forearm), 4, f"hand_{s}")
            hip, knee, foot, toe = (j[f"{n}_{s}"] for n in ("thigh", "calf", "foot", "ball"))
            f.add(Cone(hip, knee, 7.6 * leg, 4.0 * leg), 6, f"thigh_{s}")
            f.add(Ball(hip * 0.6 + knee * 0.4 + (x * 1.5, -2, 0), np.array((5.4, 6, 12)) * leg), 4, f"thigh_{s}")
            f.add(Ball(knee + (0, -2.2, 0), 3.6 * leg), 2.5, f"calf_{s}")
            f.add(Cone(knee, foot, 3.8 * leg, 2.5), 3, f"calf_{s}")
            f.add(Ball(knee * 0.7 + foot * 0.3 + (0, 2.6, 0), np.array((3.6, 3.8, 9)) * leg), 3, f"calf_{s}")
            f.add(Cone(foot + (0, 3, -3), toe + (0, -1, 3.2), 3.0, 2.8), 3, f"foot_{s}")
            for k, side in enumerate((-1, 0, 1)):
                start = toe + (side * 2.4, -1, 3.0)
                tip = toe + (side * 6.0 + x * 1.2, -12.5 + abs(side) * 2, 0.9)
                bend = (start + tip) / 2 + (0, 0, 2.4)
                f.add(Tube(spline((start, bend, tip), 6), np.linspace(2.3, 0.7, 6)), 1.2, f"ball_{s}")
                self.teeth.append((tip + (0, 1.0, 0.4), (side * 0.25, -1, -0.35), 4.2, 0.85, f"ball_{s}", k))

    def trunk(self, waist=1.0, chest=(21, 14, 17), chest_at=(0, 2, 118)):
        f, j = self.f, self.j
        f.add(Ball(j["pelvis"] + (0, 1, 0), np.array((12.5, 9, 9)) * waist), 5, "pelvis")
        f.add(Cone(j["pelvis"], j["spine_02"], 8.5 * waist, 8.0 * waist), 5, "spine_01")
        f.add(Cone(j["spine_02"], j["spine_03"], 8.5 * waist, 11), 5, "spine_02")
        f.add(Ball(chest_at, chest), 7, "spine_03")
        for s, x in (("l", 1), ("r", -1)):
            f.add(Cone((x * 12, 2, 124), j[f"upperarm_{s}"], 10, 7), 8, f"clavicle_{s}")

    def spine(self, low=80, high=122, size=2.3, y=9.0, bulge=5.0):
        for k, z in enumerate(np.arange(low, high, 5.2)):
            t = (z - low) / (high - low)
            bone = "pelvis" if z < 88 else "spine_01" if z < 97 else "spine_02" if z < 108 else "spine_03"
            try:
                p, _ = self.f.hit((0, 45, z), (0, -1, 0))
            except ValueError:
                continue
            grown = size * (0.75 + 0.6 * np.sin(np.pi * t))
            self.f.add(Cone(p + (0, -1, 0.8), p + (0, 1.4 + (k % 2) * 0.5, -1.4), grown, grown * 0.55), 1.2, bone)

    def ribs(self, count=5, top=121, gap=5.0, depth=0.9):
        """Arches round the chest that stand out of the skin."""
        for k in range(count):
            z = top - gap * k
            for x in (1, -1):
                row = []
                for turn in np.radians(np.linspace(20, 158, 9)):
                    out = np.array((x * np.sin(turn), np.cos(turn), 0.0))
                    drop = -7.0 * (1 - np.cos(turn)) / 2
                    try:
                        p, _ = self.f.hit(np.array((0, 2, z + drop)) + out * 45, -out)
                    except ValueError:
                        continue
                    row.append(p - out * 0.3)
                if len(row) > 3:
                    self.f.add(Tube(spline(row, 14), depth * 1.3), 1.4, "spine_02" if z < 106 else "spine_03")

    # what grows on it ------------------------------------------------------------------------------------------------

    def fingers(self, length=17.0, thick=2.0):
        """Tentacles in place of fingers, along the skeleton's own finger bones, so they grip as the fingers did."""
        for s in ("l", "r"):
            hand = self.j[f"hand_{s}"]
            for finger in FINGERS:
                names = [n for n in (f"{finger}_0{k}_{s}" for k in (1, 2, 3)) if n in self.j]
                row = [hand + (self.j[names[0]] - hand) * 0.35] + [self.j[n] for n in names]
                way = row[-1] - row[-2]
                way = way / np.linalg.norm(way)
                long = length * self.rng.uniform(0.75, 1.25) * (0.7 if finger == "thumb" else 1)
                curl = np.array((0, -1.0, 0.1)) * self.rng.uniform(0.3, 1.1)
                end = row[-1]
                for k in range(3):
                    way = way + curl * 0.38 * (k + 0.5)
                    way /= np.linalg.norm(way)
                    end = end + way * long / 3
                    row.append(end)
                points = spline(row, 15)
                radii = thick * (1 - np.linspace(0, 1, 15) ** 1.4 * 0.82)
                hung = [(Cone(row[0], row[1], 1, 1), f"hand_{s}")]
                hung += [(Cone(self.j[a], self.j[b], 1, 1), a) for a, b in zip(names, names[1:], strict=False)]
                hung += [(Tube(row[len(names) :], 1), names[-1])]
                self.tubes.append((points, radii, hung, 0.0))
                self.f.add(Cone(points[0], points[3], thick * 1.1, thick * 0.9), 2.5, f"hand_{s}")

    def tentacle(self, start, out, length, thick, bone="spine_03", droop=0.5, curl=0.0, sway=1.0):
        """One tentacle that leaves the body at `start` along `out`, sinks and curls to the side."""
        way = np.array(out, float) / np.linalg.norm(out)
        aside = np.cross(way, (0, 0, 1.0))
        aside /= max(np.linalg.norm(aside), 1e-6)
        row, p = [np.array(start, float) - way * thick * 1.2], np.array(start, float)
        steps, phase = 14, self.rng.uniform(0, 2 * np.pi)
        for k in range(steps):
            row.append(p)
            t = k / steps
            wave = np.sin(phase + t * 7.5) * (0.15 + 0.55 * t)
            way = way + aside * (curl * 0.16 + wave * 0.5) + np.array((0, 0, 1.0)) * (-droop * 0.34 * (1 - t) + 0.42 * t * t)
            way /= np.linalg.norm(way)
            p = p + way * length / steps
        points = spline(row, 26)
        radii = thick * (1 - np.linspace(0, 1, 26) ** 0.8 * 0.9)
        self.f.add(Cone(points[0], points[3], thick * 1.7, thick * 0.9), thick * 2.0, bone)
        self.tubes.append((points, radii, [(Tube(points, 1), bone)], sway))

    def back_tentacles(self, centre, count, length=(46, 78), thick=(1.7, 3.0), spread=150, rise=(5, 60), sway=1.0):
        for k in range(count):
            turn = np.radians((k + 0.5) / count * 2 * spread - spread + self.rng.uniform(-9, 9))
            up = np.radians(self.rng.uniform(*rise))
            out = np.array((np.sin(turn) * np.cos(up), np.cos(turn) * np.cos(up), np.sin(up)))
            p, _ = self.f.hit(np.array(centre) + out * 60, -out)
            self.tentacle(p, out + (0, 0, 0.35), self.rng.uniform(*length), self.rng.uniform(*thick),
                          droop=self.rng.uniform(0.45, 1.0), curl=self.rng.uniform(-1, 1), sway=sway)

    def eye(self, start, towards, size, bone="spine_03", look=None):
        """An eye where a line from `start` meets the skin: a hollow, a lid round it and the ball."""
        try:
            p, n = self.f.hit(start, towards)
        except ValueError:
            return False
        for at, _, r, _ in self.eyes:
            if np.linalg.norm(at - p) < (r + size) * 1.12:
                return False
        middle = p - n * size * 0.35
        self.f.add(Ball(p - n * size * 0.4, size * 1.42), size * 0.9, bone)
        self.f.cut(Ball(p + n * size * 0.25, size * 1.02), size * 0.35)
        look = n if look is None else n + np.array(look)
        self.eyes.append((middle, look / np.linalg.norm(look), size * 1.02, bone))
        return True

    def eyes_on(self, centre, count, sizes, turns, rises, bone="spine_03"):
        """Eyes of different sizes over one part of the body; the large ones find their place first."""
        wanted = np.sort(self.rng.uniform(0, 1, count) ** 2.2)[::-1] * (sizes[1] - sizes[0]) + sizes[0]
        for size in wanted:
            for _ in range(12):
                a, b = np.radians(self.rng.uniform(*turns)), np.radians(self.rng.uniform(*rises))
                out = np.array((np.sin(a) * np.cos(b), np.cos(a) * np.cos(b), np.sin(b)))
                if self.eye(np.array(centre) + out * 60, -out, size, bone):
                    break

    def mouth(self, middle, tilt, wide, high, deep, lip=3.0, rows=3, count=26, tooth=(5.0, 9.0), upper="head", lower="spine_03"):
        """A ring of flesh with rows of teeth round a pit. `tilt` is how far the opening looks forward from straight up."""
        t = np.radians(tilt)
        out = np.array((0, -np.sin(t), np.cos(t)))
        back = np.array((0, np.cos(t), np.sin(t)))
        side = np.array((1.0, 0, 0))
        middle = np.array(middle, float)

        def ring(a, scale=1.0, sink=0.0):
            a = np.asarray(a)[..., None]
            return middle + scale * (wide * np.cos(a) * side + high * np.sin(a) * back) - out * sink

        for half, bone in ((np.linspace(-0.1, np.pi + 0.1, 16), upper), (np.linspace(np.pi, 2 * np.pi, 16), lower)):
            row = ring(half) + 0.9 * np.sin(half * 9 + self.seed)[:, None] * out
            self.f.add(Tube(row, lip * (1 + 0.18 * np.sin(half * 5 + 1))), 3.5, bone)
        self.f.cut(Ball(middle - out * deep * 0.42, (wide * 0.9, high * 0.9, deep * 0.72), (tilt, 0, 0)), 2.0)
        self.flesh.append(Ball(middle - out * deep * 0.3, (wide * 1.05, high * 1.05, deep), (tilt, 0, 0)))
        for r in range(rows):
            n = int(count * (1 - 0.18 * r))
            for k in range(n):
                a = (k + 0.5 * (r % 2) + self.rng.uniform(-0.28, 0.28)) / n * 2 * np.pi
                bone = upper if np.sin(a) > 0.0 else lower
                foot = ring(a, 0.95 - 0.17 * r, sink=-0.6 + deep * 0.26 * r)
                inward = middle - ring(a)
                inward /= np.linalg.norm(inward)
                lean = out * (0.95 - 0.25 * r) + inward * (0.45 + 0.3 * r) + self.rng.normal(0, 0.12, 3)
                long = self.rng.uniform(*tooth) * (1 - 0.22 * r) * (1.25 if self.rng.random() < 0.18 else 1)
                self.teeth.append((foot, lean, long, long * 0.135 + 0.22, bone, k + 31 * r))
        return middle, out, back


def crater(b: Body):
    """No head at all: the shoulders open into a wide pit of teeth that looks up and forward."""
    b.trunk(waist=0.82, chest=(25, 16, 18), chest_at=(0, 3, 119))
    b.f.add(Ball((0, 4, 128), (23, 15, 12)), 6, "neck_01")
    b.ribs(count=5, top=112, depth=0.8)
    b.limbs(arm=0.95, forearm=1.15, leg=0.9)
    b.spine()
    b.mouth((0, -5, 137), 42, 19, 12.5, 17, lip=3.4, rows=3, count=26)
    b.back_tentacles((0, 4, 122), 9, spread=118, rise=(10, 48))
    b.eyes_on((0, 6, 124), 16, (1.1, 4.4), (-95, 95), (5, 62))
    b.fingers()


def lamprey(b: Body):
    """A gaunt body whose neck reaches forward and ends in a round mouth; eyes cover the hump behind it."""
    b.trunk(waist=0.72, chest=(18, 14, 17), chest_at=(0, 5, 117))
    b.f.add(Ball((0, 9, 129), (17, 13, 12)), 7, "spine_03")
    b.f.add(Tube(spline(((0, 5, 130), (0, -6, 139), (0, -17, 141)), 8), np.linspace(11, 9.5, 8)), 5, "neck_01")
    b.ribs(count=6, top=119, depth=1.0)
    b.f.add(Ball((0, -14, 139), (12.5, 13, 12)), 5, "head")
    b.limbs(arm=0.78, forearm=0.95, leg=0.8)
    b.spine(size=2.8)
    b.mouth((0, -24, 145), 62, 11.5, 11.5, 11, lip=2.8, rows=4, count=20, tooth=(3.5, 6.0), upper="head", lower="head")
    b.back_tentacles((0, 8, 122), 12, length=(50, 88), thick=(1.4, 2.5), spread=125, rise=(-5, 45))
    b.eyes_on((0, 9, 128), 20, (0.9, 3.8), (-120, 120), (15, 80))
    b.fingers(length=22, thick=1.7)


def split(b: Body):
    """The head has opened down the middle, from the crown to the belly, and the ribs have become teeth."""
    b.trunk(waist=0.95, chest=(22, 15, 18), chest_at=(0, 3, 117))
    for x, turn in ((1, -20), (-1, 20)):
        b.f.add(Ball((x * 9.5, -1, 141), (8, 11, 17), (14, -turn, 0)), 5, "head")
    b.limbs(arm=1.05, forearm=1.3, leg=0.95)
    b.spine()
    t = np.radians(68)
    b.mouth((0, -11, 128), 68, 9.5, 27, 15, lip=3.0, rows=2, count=34, tooth=(5.0, 9.5))
    b.f.cut(Ball((0, -6, 150), (4.2, 16, 15), (np.degrees(t) * 0.2, 0, 0)), 2)
    b.back_tentacles((0, 4, 124), 7, length=(38, 62), thick=(2.2, 3.5), spread=110, rise=(20, 60))
    b.eyes_on((0, 3, 134), 14, (1.0, 3.6), (-140, 140), (0, 60), "neck_01")
    for s, x in (("l", 1), ("r", -1)):
        for z in (82, 90, 75):
            b.eye((x * 80, b.rng.uniform(-6, 4), z), (-x, 0, 0), b.rng.uniform(1.0, 2.2), f"lowerarm_{s}")
    b.fingers(length=15, thick=2.5)


def describe(joints, shape="crater", seed=1) -> Body:
    body = Body(joints, seed)
    {"crater": crater, "lamprey": lamprey, "split": split}[shape](body)
    return body
