"""The building methods of the Spear's things, in the style of War's machines, and a wider bow for the Ballista with its lighter bolt.

The first round's knee-high shield and dark barbed stakes were made here until 2026-12-30; the ones the game shows are in `war_spear_round_2.py`.

    python war_spear_things.py                                     triangles and sizes, no Blender
    blender --background --factory-startup --python-exit-code 1 --python war_spear_things.py -- <folder> [names]    one FBX for each part

The building methods are those of War's machines (`war_parts.py`, `war_surfaces.py`), which came with another branch: until both are merged
CATACLYSM_WAR_PARTS names a folder with them. Lengths are centimeters, z is up, a thing looks along +x. EVERY PART IS MADE WHERE IT IS WHEN THE THING
STANDS OPEN, and turns about the middle that is given beside it.
"""

from __future__ import annotations

import os
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
if os.environ.get("CATACLYSM_WAR_PARTS"):
    sys.path.append(os.environ["CATACLYSM_WAR_PARTS"])
from war_parts import CUT, CUT_WEAR, Pile, frames, smooth_way, turn, unit  # noqa: E402
from war_surfaces import STRIPS  # noqa: E402

UP, AHEAD, LEFT, ZERO = np.array((0.0, 0, 1)), np.array((1.0, 0, 0)), np.array((0.0, 1, 0)), (0.0, 0.0, 0.0)
#: Where 19 cm of the rusty iron beside the steel are free of rust.
CLEAN = (0.06, 0.32, 0.505, 0.835)


class Things(Pile):
    fine = True  # no edge further than 2 mm from the true circle

    def bar(self, points, wide, high, up=UP, surface="iron", ends=None, cut=0.3, count=None, rough=0.08):
        """A bar with narrow cut edges and plain ends: half the triangles of `iron`, for what is thin or half hidden."""
        way = smooth_way(points, count or len(points))
        _, side, top = frames(way, up)
        at = np.linspace(0, 1, len(way))
        w, h = (np.interp(at, np.linspace(0, 1, np.size(a)), np.atleast_1d(np.asarray(a, float))) / 2 for a in (wide, high))
        bite = np.minimum(cut, 0.7 * np.minimum(w, h))[:, None]
        across = CUT[:, 0] * w[:, None] + CUT[:, 2] * bite + self.rng.uniform(-rough, rough, (len(way), 8))
        upward = CUT[:, 1] * h[:, None] + CUT[:, 3] * bite + self.rng.uniform(-rough, rough, (len(way), 8))
        self.loft(way[:, None] + across[..., None] * side[:, None] + upward[..., None] * top[:, None], surface, ends or surface, own_sides=True, wear=CUT_WEAR)

    # colour: War's own pictures and corner colours, only laid on with more care ---------------------------------------

    def rusty(self, first, along, start, up=0.0):
        """The faces from number `first` on wear the strip with the rust, laid on in its true size along `along`: from `start` (0 to 1, where in the picture), `up` cm over the strip's foot."""
        along, (low, tall) = unit(np.asarray(along, float)), self.strip("rust")
        corners, faces = np.vstack(self.corners), self.faces[first:]
        used = corners[np.unique([k for face in faces for k in face])]
        zero, middle = (used @ along).min(), used.mean(0)
        for number, face in enumerate(faces, first):
            at = corners[list(face)]
            across = np.cross(np.cross(at[1] - at[0], at[2] - at[0]), along)
            if np.linalg.norm(across) < 1e-3:
                continue
            across = unit(across)
            across = across * (1 if across @ (0.31, 0.52, 0.80) > 0 else -1)
            half = np.abs((used - middle) @ across).max()
            v = up + ((at - middle) @ across + half) * min(1.0, (tall - up) / (2 * half))
            self.places[number] = np.column_stack((start + (at @ along - zero) / 200, low + v / 200))
            self.colours[number][:, 2] = 0.12  # rust as brown as this picture can give it

    def keen(self, first_face, first_corner, rim=1.3):
        """A blade's two edges are rubbed bright, its ridge stays dark iron: in the picture the steel lies right over the rusty iron, so each side begins `rim` cm inside the steel."""
        corners, border = np.vstack(self.corners), STRIPS["steel"][0]
        root, tip = corners[first_corner:].reshape(-1, 4, 3).mean(1)[[0, -1]]
        way, start = unit(tip - root), self.rng.choice(CLEAN)
        for number, face in enumerate(self.faces[first_face:], first_face):
            sharp = np.array([(k - first_corner) % 4 in (0, 2) for k in face])
            self.colours[number][:, 1] = np.where(sharp, 1.0, 0.1)
            if sharp.sum() != 2 or face[-1] - face[0] == 3 or face[0] - face[-1] == 3:
                continue
            at = corners[list(face)]
            deep = [0.0 if s else np.linalg.norm(np.cross(at[k] - at[sharp][0], unit(at[sharp][1] - at[sharp][0]))) for k, s in enumerate(sharp)]
            self.places[number] = np.column_stack((start + (at - root) @ way / 200, border + (rim - np.minimum(deep, 14.0)) / 200))

    def darker(self, first, share=0.55):
        for colour in self.colours[first:]:
            colour[:, 2] *= share

    def barb(self, *where, **how):
        face, corner = len(self.faces), self.count
        self.blade(*where, both=True, surface="iron", **how)
        self.keen(face, corner)

    def plank(self, y, wide, low, high, slope, thick=3.4):
        """A split board that stands: wavy edges, a crooked upper end that was never sawn. `slope` cm higher on its +y side."""
        at = np.array((low, low + 0.45 * (high - low), high - 3.5, high))
        size = np.array((wide - 0.6, wide, wide - 0.5, wide - 2.6)) / 2
        bite, off = self.rng.uniform(0.5, 1.5, (4, 8)), self.rng.uniform(-0.45, 0.45, 4)
        deep = np.array((1.0, 1.0, 0.95, 0.55)) * thick / 2
        across = CUT[:, 1] * size[:, None] + CUT[:, 3] * bite + self.rng.uniform(-0.35, 0.35, (4, 8)) + off[:, None]
        ahead = -CUT[:, 0] * deep[:, None] - CUT[:, 2] * np.minimum(bite, 0.8) + self.rng.uniform(-0.2, 0.2, (4, 8))
        up = at[:, None] + np.array((0, 0, 0.8, 1.0))[:, None] * slope * across / wide + self.rng.uniform(-0.8, 0.8, (4, 8)) * np.array((1, 0, 0.5, 1))[:, None]
        rings = np.stack((ahead, y + across, up), -1)
        if np.cross(rings[0, 1] - rings[0, 0], rings[0, 3] - rings[0, 0])[2] < 0:
            rings = rings[:, ::-1]
        first = len(self.faces)
        self.loft(rings, "oak", "oak_end", own_sides=True, wear=CUT_WEAR)
        self.darker(first)


#: How high the axle lies on which a shield of the Spear turns (`war_spear_round_2.py`).
AXLE = 3.0


# the wider bow --------------------------------------------------------------------------------------------------------------------------

HIGH = 62.0  # the middle of today's beam
STRING, APART, FAN = -34.0, 15.5, 5.0  # where the bolts end, how far apart they lie there, how many degrees each turns from the next
BOLT_UP = HIGH + 15.6  # as today's bolt


def bolt_place(k):
    """Where the bolt number k (-2 to 2) lies: the place of its end and its turn about z."""
    return (STRING, APART * k, BOLT_UP), FAN * k


def in_groove(k, x, z):
    return np.array((x, APART * k + (x - STRING) * np.tan(np.radians(FAN * k)), z))


def wide_bow(seed=461):
    """It takes the place of `Ballista_head`: the same beam and winch, a deck with five grooves, a frame half as wide again."""
    p, z = Things(seed), HIGH
    p.beam([(-72, 0, z), (86, 0, z + 0.5)], 15, (17, 13), cut=1.8, every=80, chips=0.35)
    # TWO SLEEPERS across the beam, iron-strapped to it, carry the deck.
    for x, half in ((-26, 37), (72, 49)):
        p.beam([(x, -half, z + 6.2), (x, half, z + 6.0)], 9, 5.2, UP, cut=1.0, every=99, chips=0.4)
    p.band((-14, 0, z), AHEAD, 15, 17, 5, 0.8, nailed=(0, 1))
    # THE GROOVES: a board under each bolt, a rail between them. The rails begin ahead of the feathers.
    deck = len(p.faces)
    for k in range(-2, 3):
        p.bar([in_groove(k, -32, z + 10.2), in_groove(k, 84 - 2.5 * abs(k) + p.rng.uniform(-2, 2), z + 10.2)], (14.3, 23.5), 2.8, UP, "oak", "oak_end", cut=0.6, rough=0.3)
    for k in np.arange(-2.5, 3):
        p.bar([in_groove(k, 9, z + 12.4), in_groove(k, 78 - 2 * abs(k) + p.rng.uniform(-2, 2), z + 12.4)], (3.4, 4.4), 4.4, UP, "oak", "oak_end", cut=0.7, rough=0.25)
    p.darker(deck)
    # THE FRAME that holds the two thick twists of rope.
    x, inner, rope_at, outer = 46.0, 53.0, 64.0, 75.0
    for up, thick in ((z - 2.0, 9), (z + 33, 8)):
        p.beam([(x, -81, up), (x, 0, up + p.rng.uniform(-0.8, 0.8)), (x, 81, up)], 17, thick, cut=1.6, chips=0.4, every=40)
    for y in (-outer, -inner, inner, outer):
        p.beam([(x, y, z + 1.5), (x, y, z + 30)], 11, 6.5, LEFT, cut=1.0, every=60)
        for up in (z - 2.0, z + 33):
            face = len(p.faces)
            p.band((x, y, up), LEFT, 17, 8.6, 4.6, 0.8, nailed=(0,))
            if (y, up) in ((-outer, z + 33), (inner, z - 2.0)):
                p.rusty(face, AHEAD, (0.64, 0.92)[y > 0], 6.0)
    p.band((x, 0, z - 1), AHEAD, 15.4, 20, 5, 0.8, nailed=(0, 1))
    for side in (-1, 1):
        y = side * rope_at
        for k in range(4):
            a = np.radians(90 * k + 20)
            b = a + np.radians(80)
            p.rope([(x + 3.6 * np.cos(a), y + 3.6 * np.sin(a), z + 1), (x + 2.7 * np.cos((a + b) / 2), y + 2.7 * np.sin((a + b) / 2), z + 15.5),
                    (x + 3.6 * np.cos(b), y + 3.6 * np.sin(b), z + 30)], 2.7, 6, count=3)
        p.turned((x, y, z + 37), UP, [(-0.5, 7.4), (2.0, 7.0), (2.8, 5.4)], around=12)
        p.bar([(x - 7, y + 1, z + 40.4), (x + 7, y - 1, z + 40.4)], 2.2, 1.8)
        # THE ARMS ARE DRAWN BACK, as they stand before the shot.
        root, elbow, tip = np.array((x + 4, y - side * 4, z + 15.5)), np.array((x - 14, side * (rope_at + 18), z + 16)), np.array((x - 42, side * (rope_at + 37), z + 15))
        p.beam([root, elbow, tip], (8.4, 8, 4.8), (9.4, 8.4, 5.2), cut=1.1, every=28, chips=0.4)
        for share, size in ((0.62, 7.6), (0.9, 5.8)):
            p.band(elbow + (tip - elbow) * (share * 2 - 1), tip - elbow, size, size + 0.8, 4, 0.55, nailed=())
        p.band(tip - unit(tip - elbow) * 2.5, tip - elbow, 5.0, 5.4, 3.0, 1.3, nailed=(), surface="rope")
        p.rope([tip, (-17, side * 68, z + 14.8), (STRING - 3.4, side * 34, z + 14.4)], 1.3, 6, count=4, soft=0.05)
    # THE SHOE: an iron bar across all five bolts. The string pulls at its two ends, the claw holds it in the middle.
    face = len(p.faces)
    p.iron([(STRING - 2.6, -37.5, z + 14.6), (STRING - 2.6, 37.5, z + 14.6)], 3.6, 5.6, UP, every=80)
    p.rusty(face, LEFT, 0.60, 9.0)
    p.bar([(-49, 0, z + 12), (STRING - 1, 0, z + 12.4)], 8, 5.4, cut=0.8)
    p.bar([(STRING - 1.6, 0, z + 15), (STRING - 1.6, 0, z + 21)], 5, 2.4, LEFT)
    # THE WINCH, as today.
    p.turned((-61, -15, z + 12), LEFT, [(0, 8.6), (1.6, 8.6), (2.2, 5), (27.8, 5), (28.4, 8.6), (30, 8.6)], "oak", 12)
    p.coil((-61, -8, z + 12), LEFT, 15, 6.2, 2.5, 2.2, 4, 9)
    p.rope([(-61, 2, z + 18.8), (-48, 1, z + 13.5)], 1.5, 6, count=2)
    for side in (-1, 1):
        p.bar([(-61, side * 12.4, z + 4), (-61, side * 12.4, z + 19)], 6, 2.2, LEFT)
        for k in range(2):
            d = turn(np.array((24.0, 0, 0)), LEFT, 38 + 90 * k + 17 * side)
            p.bar([(-61, side * 19, z + 12) - d, (-61, side * 19, z + 12) + d], 2.8, 2.8, LEFT, "oak", "oak_end", cut=0.6)
        p.turned((-61, side * 15, z + 12), (0, side, 0), [(0, 3), (6.5, 2.8)], around=8)
    p.drop_unseen()
    return {"head": (p, (0, 0, 49.5))}


def light_bolt(seed=481):
    """Half the triangles of `Ballista_bolt`, the same length, thickness, head and three feathers: for a bow that carries three bolts or more."""
    p, z = Things(seed), BOLT_UP
    p.bar([(STRING, 0, z), (40, 0.4, z + 0.3), (113, 0, z)], (4.6, 5.6, 4.6), (4.6, 5.6, 4.6), UP, "oak", "oak", cut=1.35, rough=0.2)
    a = np.radians((0, 60, 120, 180, 240, 300))
    p.loft([np.column_stack((np.full(6, at), r * np.cos(a), z + r * k * np.sin(a))) for at, r, k in ((106, 3.4, 1), (115, 3.4, 1), (117.5, 6.2, 0.55), (127, 3.6, 0.6), (137.5, 0.5, 1))],
           "steel", "steel", own_sides=True, wear=[1] * 6)
    p.band((103, 0, z), AHEAD, 5, 5, 3.4, 0.5, nailed=())
    p.band((-24, 0, z), AHEAD, 4.8, 4.8, 4.0, 0.6, nailed=(), surface="rope")
    for degrees in (90, 215, 325):
        out = np.array((0, np.cos(np.radians(degrees)), np.sin(np.radians(degrees))))
        p.bar([np.array((-22.0, 0, z)) + out * 5.6, np.array((6.0, 0, z)) + out * 4.6], (7.4, 4.2), 0.9, np.cross(AHEAD, out), "oak", cut=0.25, rough=0.15)
    return {"bolt": (p, (STRING, 0, z))}


THINGS = {"WideBallista": wide_bow, "LightBolt": light_bolt}
#: What the coordinator asked for, "about", and a tenth more.
MOST = {"WideBallista": 3900, "LightBolt": 400}


def count():
    for name, make in THINGS.items():
        parts = make()
        each = {part: p.triangles() for part, (p, _) in parts.items()}
        low, high = np.min([p.size()[0] for p, _ in parts.values()], 0), np.max([p.size()[1] for p, _ in parts.values()], 0)
        print(f"{name}: {sum(each.values())} triangles of {MOST[name]} {each}, {np.round(high - low).astype(int)} cm, from {np.round(low).astype(int)} to {np.round(high).astype(int)}")


def main():
    import war_machines

    folder, *names = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    from blender_kit import fresh_scene, plain

    fresh_scene()
    grey = plain("grey", (0.2, 0.2, 0.2))  # Unreal puts on M_War, and M_War_Cloth on what is called cloth
    for name in names or THINGS:
        for part, (pile, about) in THINGS[name]().items():
            war_machines.save_fbx(war_machines.build(f"{name}_{part}", pile, np.asarray(about, float), grey), folder)
            print("SM1 file", f"{name}_{part}.fbx", pile.triangles())


if __name__ == "__main__":
    if "--" in sys.argv:
        main()
    else:
        count()
