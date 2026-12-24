"""Every movement of the Corrupted Sentinel as numbers: a function from the time to a `Pose` of `sentinel_rig`. No Blender in here.

IT IS HEAVY. It never hurries; what is quick is only what the gun does to it. Its tail with the barrel is half its weight: when the body goes, the tail follows
late, and when the tail is thrown, the body has to give. The paws that stand do not slide.
The bolt leaves at `BOLT_LEAVES`, the mortar's shell at `MORTAR_LEAVES`: the game's own times, counted from the moment it decides to fire.
"""

from __future__ import annotations

from dataclasses import replace

import numpy as np
from moving import ease, stepping, swell, through
from sentinel_rig import BOLT, MORTAR, STANDS, Pose, held

WALK_SPEED = 250.0
BOLT_LEAVES, MORTAR_LEAVES = 0.5, 1.2571
STAND, UP = STANDS["bolt"], STANDS["mortar"]
FIELDS = tuple(Pose.__dataclass_fields__)
SHAPES = [np.shape(getattr(Pose(), name)) for name in FIELDS]


def as_row(pose):
    return np.concatenate([np.ravel(np.asarray(getattr(pose, name), float)) for name in FIELDS])


def from_row(row):
    out, at = {}, 0
    for name, shape in zip(FIELDS, SHAPES, strict=True):
        many = int(np.prod(shape, dtype=int))
        part = row[at : at + many]
        out[name] = float(part[0]) if not shape else tuple(map(tuple, part.reshape(shape))) if len(shape) == 2 else tuple(part)
        at += many
    return Pose(**out)


def along(keys, t):
    """Through poses at set times: [(time, pose), ...]."""
    return from_row(through([k[0] for k in keys], [as_row(k[1]) for k in keys], t))


def swayed(line, aside=0.0, up=0.0, when=lambda late: 1.0, late=0.055):
    """The tail's line swung to the left and up, more towards the barrel, each part later than the one before it. `when(late)`: how far it has swung so late."""
    out = []
    for k, p in enumerate(line):
        far = (k / 7) ** 1.3 * when(late * k)
        out.append((p[0] + aside * far, p[1], p[2] + up * far))
    return tuple(out)


def chained(movement, whole, repeats):
    """The same movement with the chain's torn end hanging behind the barrel's own: it still points where the barrel was a little earlier."""

    def before(t):
        return movement(t % whole if repeats else max(t, 0.0))

    def gun(t):
        return held(before(t))

    def at(t):
        pose, here = before(t), gun(t)
        swing = list(Pose().chain)
        for k, (late, much) in enumerate(((0.09, 2.0), (0.17, 2.4))):
            gone = np.clip(much * (here - gun(t - late)), -58, 58)
            swing[2 * k] -= gone[1]
            swing[2 * k + 1] += gone[0]
        return replace(pose, chain=tuple(swing))

    return at


# standing and walking -----------------------------------------------------------------------------------------------------


def waiting(t, whole=4.0):
    """Breathes slowly with its whole weight; the head goes to one side and back, low over the floor; the barrel wanders after it, late; one forepaw takes hold anew."""
    a = 2 * np.pi * t / whole
    breath = np.sin(2 * a)
    looks = swell(t, (0.5, 1.0), 1.7, 2.3) - 0.8 * swell(t, (2.4, 2.9), 3.3, 3.9)
    grip = swell(t, (1.9, 2.05), 2.2, 2.5)

    def later(late):
        s = (t - late - 0.25) % whole
        return swell(s, (0.5, 1.0), 1.7, 2.3) - 0.8 * swell(s, (2.4, 2.9), 3.3, 3.9)

    return replace(STAND, body=(1.8 * np.sin(a), 1.0 * np.cos(a), -1.5 + 1.5 * breath), lean=(0.8 * breath, 1.4 * np.sin(a), 0), back=(1.8 * breath, 0, 5 * looks), neck=(-2 - 2.5 * breath, 0, 3 + 13 * looks),
                   head=(3 - 2 * breath, 4 + 5 * looks, 5 + 15 * looks), jaw=4 + 4 * breath, hand_l=(0, -5 - 4 * grip, 3.0 * np.sin(np.pi * grip) * (grip < 1)), claws=(20 * grip, 0, 0, 0),
                   tail=swayed(BOLT, 15, 4, later))


STRIDE = 0.76
#: When each paw lands, how far it is carried, over which place against where it was built, and how high it is thrown. The hind paw first, the forepaw of the same side after it.
STEPS = {"foot_l": (0.0, 114.0, (0, 8), 15.0), "hand_l": (0.23, 118.0, (0, 26), 17.0), "foot_r": (0.5, 114.0, (0, 8), 14.0), "hand_r": (0.73, 118.0, (0, 26), 19.0)}
ORDER = ("hand_l", "hand_r", "foot_l", "foot_r")


def rolls_off(share, lands, reach, distance):
    """The heel comes up while the paw is left behind, and is down again before it lands."""
    down, p = reach / distance, (share - lands) % 1.0
    if p < down:
        return 34 * float(ease((p / down - 0.55) / 0.45))
    return 34 * float(1 - ease((p - down) / (1 - down) / 0.7))


def walking(t, whole=STRIDE, low=0.0, speed=WALK_SPEED):
    """Paw by paw, the shoulders rising one after the other; the head nods at each forepaw, the barrel swings against the step, late."""
    share, long = t / whole % 1.0, speed * whole
    at = {name: stepping(share, lands, reach * long / 190, under, high, long)[0] for name, (lands, reach, under, high) in STEPS.items()}
    a = 2 * np.pi * share
    nod = np.cos(2 * a - 2 * np.pi * 2 * 0.31)
    side = np.sin(a - 2 * np.pi * 0.02)
    tail = swayed(BOLT, 13, 0, lambda late: -np.sin(a - 0.7 - 2 * np.pi * late / whole), 0.03)
    tail = swayed(tail, 0, 5, lambda late: np.cos(2 * a - 1.2 - 4 * np.pi * late / whole), 0.03)
    return replace(STAND, body=(3.0 * side, 0, -5 - low + 2.4 * np.cos(2 * a - 2 * np.pi * 0.62)), lean=(1.6 * np.sin(2 * a), 3.2 * side, 4.5 * np.cos(a - 0.5)), back=(1.5 * nod, -5.5 * np.sin(a - 1.5), -8.0 * np.cos(a - 0.5)),
                   neck=(-3 + 4.5 * nod, 1.5 * side, 3 + 4 * np.cos(a - 1.0)), head=(4 - 5 * nod, 4 + 3 * side, 4 + 4 * np.cos(a - 1.5)), jaw=5 + 3 * nod, tail=tail,
                   heels=tuple(rolls_off(share, STEPS[n][0], STEPS[n][1] * long / 190, long) for n in ORDER), claws=tuple(14 * float(ease(at[n][2] / 10)) for n in ORDER), **{n: tuple(at[n]) for n in ORDER})


def afraid(t, whole=0.60):
    """Runs from the player: shorter and quicker steps, pressed low, the head turned back over the shoulder, the barrel pulled down flat on the back and shaking."""
    pose = walking(t, whole, 9.0)
    a = 2 * np.pi * t / whole
    tail = tuple((p[0] + 1.4 * np.sin(5 * a + k), p[1], p[2] - (10 if k > 3 else 4)) for k, p in enumerate(pose.tail))
    return replace(pose, lean=(pose.lean[0] + 2, pose.lean[1], pose.lean[2]), neck=(pose.neck[0] + 2, 8, 34 + 3 * np.sin(a)), head=(-6, 10, 40 + 4 * np.sin(a)), jaw=20 + 4 * np.sin(2 * a), tail=tail)


# the gun ------------------------------------------------------------------------------------------------------------------

#: The barrel pulled back and up, the tail wound tight behind it; and thrown back by the shot, its mouth up.
DRAWN = ((0, 88, 88), (6, 128, 84), (14, 170, 104), (15, 190, 146), (7, 176, 186), (0, 140, 204), (0, 98, 200), (0, -19, 178))
KICKED = ((0, 88, 88), (4, 128, 90), (9, 168, 116), (9, 176, 166), (5, 152, 208), (2, 112, 224), (3, 70, 212), (8, -42, 236))


def bolt(t):
    """The barrel is drawn back like a fist, driven forward, and fires; the blow runs down the tail into the hips and the claws."""
    draws = replace(STAND, body=(0, 8, -4), lean=(-3, 0, 0), back=(-3, 0, 0), neck=(6, 0, 3), head=(-6, 4, 5), jaw=3, claws=(8, 8, 8, 8), tail=DRAWN)
    fires = replace(STAND, body=(0, -1, -8), lean=(1, 0, 0), back=(1, 0, 0), neck=(8, 0, 3), head=(-8, 4, 5), jaw=7, claws=(18, 18, 18, 18), tail=BOLT)
    kicked = replace(STAND, body=(0, 11, -14), lean=(-5, -1, 0), back=(-5, 0, 0), neck=(-3, 0, 1), head=(-10, 2, 3), jaw=20, claws=(22, 22, 22, 22), tail=KICKED)
    gives = replace(STAND, body=(0, 9, -13), lean=(-3, 1, 0), back=(2, 0, 0), neck=(6, 0, 4), head=(2, 5, 6), jaw=12, claws=(18, 18, 18, 18), tail=swayed(DRAWN, 5, -5))
    calms = replace(STAND, body=(0, -1, -3), tail=swayed(BOLT, -4, -4), jaw=5, claws=(6, 6, 6, 6))
    return along([(0.0, STAND), (0.30, draws), (BOLT_LEAVES, fires), (BOLT_LEAVES + 0.055, kicked), (0.70, gives), (0.86, calms), (1.0, STAND)], t)


#: On its way up: the barrel has left the back and swings through the horizontal behind it. Then wound for the shot, and driven down by it.
RISES = ((0, 88, 88), (-2, 126, 87), (-10, 164, 106), (-12, 180, 150), (-2, 172, 196), (8, 146, 232), (8, 112, 258), (4, 10, 317))
WOUND = ((0, 88, 88), (-6, 126, 82), (-19, 162, 98), (-20, 176, 138), (-3, 162, 180), (12, 130, 204), (9, 102, 234), (-2, 66, 346))
DRIVEN = ((0, 88, 88), (-7, 128, 80), (-22, 170, 92), (-24, 192, 130), (-6, 184, 172), (13, 148, 194), (11, 112, 214), (2, 82, 328))


def mortar(t):
    """It digs in, the tail unrolls over it until the barrel looks at the sky, winds itself, and fires; the shot drives the body to the floor."""
    digs = replace(STAND, body=(0, 5, -8), lean=(-3, 0, 0), back=(2, 0, 0), neck=(-6, 0, 0), head=(-4, 0, 0), jaw=4, claws=(12, 12, 10, 10), tail=DRAWN)
    rises = replace(UP, body=(0, 6, -11), jaw=5, claws=(14, 14, 12, 12), tail=RISES)
    stands = replace(UP, body=(0, 7, -12), tail=swayed(MORTAR, 6, 6))
    wound = replace(UP, body=(0, 8, -20), lean=(-6, 0, 0), neck=(-12, 0, -5), jaw=14, claws=(24, 24, 20, 20), tail=WOUND)
    driven = replace(UP, body=(0, 12, -27), lean=(-6, 1, 0), back=(5, 0, 0), neck=(-10, 0, -3), head=(-2, -5, -4), jaw=26, claws=(30, 30, 26, 26), tail=DRIVEN)
    rests = replace(UP, body=(0, 9, -19), jaw=16, tail=swayed(MORTAR, -9, -6))
    sinks = replace(STAND, body=(0, 5, -8), lean=(-2, 0, 0), neck=(-8, 0, 0), jaw=8, tail=swayed(RISES, -8, 0))
    return along([(0.0, STAND), (0.28, digs), (0.62, rises), (0.92, stands), (1.14, wound), (MORTAR_LEAVES, UP), (MORTAR_LEAVES + 0.07, driven), (1.55, rests), (1.90, sinks), (2.3, STAND)], t)


def warning(clip, t):
    """How far the glow has run from the belly into the barrel, 0 to 1, and how strong all of it is: after the shot it dies down."""
    if clip != "Mortar":
        return 0.0, 1.0
    return float(np.clip(t / MORTAR_LEAVES, 0, 1)), float(1 - ease((t - MORTAR_LEAVES - 0.05) / 0.8))


# what is done to it -------------------------------------------------------------------------------------------------------


def struck(way, whole=0.4):
    """It gives a little and comes back, the head and the barrel later than the body. The paws stay."""
    dx, dy, pitch, roll, yaw = {"front": (0, 7, -5, 0, 0), "back": (0, -6, 4, 0, 0), "left": (-6, 1, -1, -7, -6), "right": (6, 1, -1, 7, 6)}[way]

    def gone(t):
        return swell(t, (0.0, 0.07), 0.09, whole - 0.04)

    def at(t):
        g, late = gone(t), swell(t, (0.02, 0.12), 0.13, whole)
        pose = replace(STAND, body=(dx * g, dy * g, -4 * g), lean=(pitch * g, roll * g, 0.4 * yaw * g), back=(0.4 * pitch * g, 0.5 * roll * g, 0.6 * yaw * g), neck=(-pitch * g, 0, 3 - yaw * g + 1.6 * yaw * late),
                       head=(-pitch * g + 2 * pitch * late, 4 + 1.5 * roll * late, 5 + 2.4 * yaw * late), jaw=14 * late)
        return replace(pose, tail=tuple((p[0] - (2.2 * dx + roll) * swell(t - 0.02 * k, (0.0, 0.1), 0.11, whole - 0.14) * k / 7 * (0.6 if k == 7 else 1), p[1], p[2] + (6 * (way in ("front", "back"))) * late * k / 7) for k, p in enumerate(BOLT)))

    return at


#: On one knee, the right foreleg folded under it; the barrel has sunk against its right side.
DROOPS = ((0, 88, 88), (2, 122, 93), (6, 150, 119), (0, 153, 158), (-14, 128, 184), (-31, 90, 187), (-45, 48, 168), (-62, -62, 130))
KNEELS = replace(STAND, body=(-3, 4, -9), lean=(9, -5, 0), back=(5, -4, 0), neck=(-14, 0, -4), head=(-4, -6, -4), jaw=12, hand_l=(4, 2, 0), hand_r=(-4, 34, 0), heels=(0, 26, 0, 0), claws=(12, 30, 8, 8), tail=DROOPS)


def stunned(t, whole=1.8):
    """It hangs on one knee, the head swings slowly over the floor, the barrel rocks against its side."""
    a = 2 * np.pi * t / whole
    return replace(KNEELS, body=(-3 + 2 * np.sin(a), 4 + np.cos(a), -9 + 1.2 * np.cos(2 * a)), lean=(9, -5 + 2 * np.sin(a), 0), neck=(-14, 0, -4 + 9 * np.sin(a - 0.5)), head=(-4 + 3 * np.cos(2 * a), -6 + 9 * np.sin(a - 0.8), -4 + 10 * np.sin(a - 0.7)),
                   jaw=12 + 4 * np.sin(a), tail=swayed(DROOPS, 7, 3, lambda late: np.sin(a - 0.6 - 2 * np.pi * late / whole)))


def to_its_knee(t, whole=0.45):
    gives = replace(STAND, body=(3, 7, -5), lean=(-3, 4, 0), neck=(-8, 0, 6), head=(-10, 8, 12), jaw=22, hand_r=(0, 20, 7), heels=(0, 20, 0, 0), tail=swayed(BOLT, 12, 10))
    return along([(0.0, STAND), (0.16, gives), (whole, stunned(0))], t)


#: On its right side, the legs stretched out to its left, the tail in its bend flat on the floor.
FLAT = ((0, 88, 88), (-9, 122, 90), (-17, 156, 110), (-21, 168, 150), (-24, 152, 192), (-28, 112, 214), (-31, 68, 210), (-34, -47, 188))
LIES = Pose(body=(8, 4, -31), lean=(-5, -80, 0), back=(0, 0, 0), neck=(0, 8, 0), head=(-6, 10, 4), jaw=18, hand_l=(40, -4, 50), hand_r=(112, 10, 15), foot_l=(38, -6, 50), foot_r=(104, 12, 15), heels=(20, 10, 24, 12), claws=(20, 10, 20, 10), tail=FLAT, limp=1.0)


def lying(t, whole=1.6):
    """It kicks slowly with the two upper legs and cannot lift the barrel."""
    a = 2 * np.pi * t / whole
    return replace(LIES, body=(8, 4 + np.sin(a), -31 + 0.8 * np.sin(2 * a)), lean=(-5 + 1.5 * np.sin(a), -80 + 2 * np.sin(2 * a), 0), neck=(4 * np.sin(a), 8 + 7 * max(np.sin(2 * a), 0), 0), jaw=18 + 7 * np.sin(2 * a),
                   hand_l=(40 + 6 * np.cos(a), -4 - 20 * np.sin(a), 50 + 7 * np.cos(a)), foot_l=(38 + 6 * np.sin(a), -6 + 20 * np.sin(a + 0.6), 50 + 6 * np.cos(a)), hand_r=(112, 10 - 6 * np.sin(a + 1), 15))


def falling(t, whole=0.6):
    tips = replace(STAND, body=(5, 4, -8), lean=(-3, -24, 0), back=(0, -5, 0), neck=(-6, 8, 10), head=(-12, 14, 10), jaw=22, hand_l=(10, -12, 24), foot_l=(12, 0, 22), hand_r=(8, 0, 0), foot_r=(8, 0, 0), heels=(24, 0, 24, 0), tail=swayed(BOLT, 24, 8), limp=0.3)
    lands = replace(LIES, body=(8, 4, -32), lean=(-5, -84, 0), neck=(0, -4, 0), jaw=26, hand_l=(46, -4, 62), foot_l=(44, 0, 62))
    return along([(0.0, STAND), (0.20, tips), (0.46, lands), (whole, lying(0))], t)


def getting_up(t, whole=0.9):
    """It draws its legs under itself, rolls over them on to its belly, and pushes itself up, the barrel last."""
    draws = replace(LIES, body=(8, 4, -30), lean=(-3, -66, 0), neck=(-8, 16, 10), head=(-8, 16, 10), hand_l=(22, -6, 26), hand_r=(76, -14, 16), foot_l=(20, 6, 26), foot_r=(78, 36, 14), limp=0.7, tail=FLAT)
    rolls = replace(STAND, body=(4, 3, -36), lean=(4, -16, 0), neck=(-6, 6, 6), head=(-8, 6, 8), jaw=14, hand_l=(10, -6, 0), hand_r=(4, 8, 0), foot_l=(8, 6, 0), foot_r=(2, -7, 0), claws=(16, 16, 16, 16), tail=swayed(DROOPS, 0, -4))
    pushes = replace(STAND, body=(0, 0, -14), lean=(5, -2, 0), neck=(4, 0, 3), jaw=9, claws=(18, 18, 18, 18), hand_l=(3, -5, 0), foot_l=(2, 6, 0), tail=swayed(BOLT, -10, -8))
    return along([(0.0, lying(0)), (0.24, draws), (0.50, rolls), (0.70, pushes), (whole, STAND)], t)


# deaths -------------------------------------------------------------------------------------------------------------------

#: Flat on its belly, the legs pushed out to the sides; the barrel beside its left flank; and the whole tail behind it.
BELLY = replace(STAND, body=(0, 6, -36), lean=(1, 3, 0), back=(0, 2, 0), neck=(6, 0, -8), head=(-6, -10, -16), jaw=20, hand_l=(24, -12, 0), hand_r=(-20, 14, 0), foot_l=(24, 2, 0), foot_r=(-22, -10, 0), heels=(0, 0, 0, 0), claws=(0, 0, 0, 0))
BESIDE = ((0, 88, 86), (8, 120, 82), (30, 146, 75), (60, 150, 71), (85, 126, 68), (96, 88, 66), (98, 48, 65), (90, -68, 63))
BEHIND = ((0, 88, 86), (-6, 122, 82), (-22, 154, 74), (-28, 188, 70), (-14, 218, 68), (8, 244, 67), (14, 274, 65), (-14, 388, 62))


def slumps(t, whole=1.7):
    """The forelegs give, then the hind legs; the barrel stands over it for a moment, then falls across its side and lies."""
    lifts = replace(STAND, body=(0, 5, 2), lean=(-6, 0, 0), back=(-4, 0, 0), neck=(-14, 0, 6), head=(-10, 6, 12), jaw=26, tail=swayed(BOLT, 4, 14))
    kneels = replace(STAND, body=(0, 0, -16), lean=(10, 2, 0), back=(5, 1, 0), neck=(-16, 0, -4), head=(-6, -4, -6), jaw=22, hand_l=(12, 4, 0), hand_r=(-10, 22, 0), tail=swayed(BOLT, 10, 22))
    drops = replace(BELLY, neck=(4, 0, -4), head=(-12, -4, -8), jaw=24, tail=swayed(BOLT, 44, 10))
    strikes = replace(BELLY, tail=BESIDE, body=(0, 6, -37))
    bounce = replace(BELLY, body=(0, 6, -35), tail=tuple((p[0] + 3, p[1], p[2] + (7 if k > 5 else 3)) for k, p in enumerate(BESIDE)), jaw=24)
    end = replace(BELLY, tail=BESIDE)
    return along([(0.0, STAND), (0.22, lifts), (0.58, kneels), (0.86, drops), (1.16, strikes), (1.28, bounce), (1.42, end), (whole, end)], t)


def backfires(t, whole=1.6):
    """The barrel comes up once more and bursts: the tail is thrown back over its whole length and drags the body with it."""
    lifts = replace(UP, body=(0, 6, -10), tail=RISES, jaw=12)
    shakes = replace(UP, body=(0, 4, -8), neck=(-20, 0, -5), jaw=26, tail=swayed(RISES, 12, 10))
    thrown = replace(BELLY, body=(0, 16, -20), lean=(-9, -4, 0), back=(-8, 0, 0), neck=(-20, 0, 6), head=(-16, 0, 8), jaw=34, hand_l=(8, 8, 8), hand_r=(-8, 14, 12), tail=((0, 88, 88), (-4, 124, 96), (-10, 160, 116), (-12, 194, 142), (-4, 226, 162), (6, 256, 170), (8, 286, 166), (4, 398, 148)))
    lands = replace(BELLY, body=(0, 16, -36), hand_l=(22, 4, 0), hand_r=(-20, 24, 0), tail=BEHIND)
    bounce = replace(lands, body=(0, 16, -34), neck=(0, 0, -6), tail=tuple((p[0], p[1], p[2] + (0, 0, 2, 4, 6, 8, 9, 14)[k]) for k, p in enumerate(BEHIND)))
    return along([(0.0, STAND), (0.30, lifts), (0.52, shakes), (0.74, thrown), (1.0, lands), (1.12, bounce), (1.28, lands), (whole, lands)], t)


def topples(t, whole=1.5):
    """It turns its head to where the blow came from, the legs of its right side fold, and it falls on that side; the upper legs stretch once and sink."""
    turns = replace(STAND, body=(4, 2, -3), lean=(0, 6, 0), neck=(-8, 0, 18), head=(-10, 10, 20), jaw=20, hand_l=(4, -5, 0), tail=swayed(BOLT, -16, 6))
    folds = replace(STAND, body=(-2, 3, -18), lean=(2, -22, 0), back=(4, -6, 0), neck=(-4, 6, 6), head=(-8, 8, 6), jaw=24, hand_l=(8, -8, 8), hand_r=(12, 12, 0), foot_r=(12, -4, 0), heels=(10, 20, 6, 10), tail=swayed(BOLT, 10, 6), limp=0.2)
    lands = replace(LIES, body=(8, 4, -32), lean=(-5, -85, 0), neck=(0, -6, 0), jaw=28, hand_l=(46, -10, 64), foot_l=(46, 8, 66))
    stretch = replace(LIES, body=(8, 4, -30), neck=(-8, 6, -6), jaw=30, hand_l=(42, -30, 52), foot_l=(40, 20, 52), claws=(0, 0, 0, 0))
    end = replace(LIES, body=(8, 4, -32), neck=(2, -4, 0), head=(0, -4, 0), jaw=14, hand_l=(60, -8, 26), foot_l=(56, 2, 26), claws=(26, 12, 26, 12))
    return along([(0.0, STAND), (0.24, turns), (0.52, folds), (0.80, lands), (1.02, stretch), (1.36, end), (whole, end)], t)


#: Name: the movement, how long it is, whether it goes round, how many pictures a second it needs.
CLIPS = {
    "Wait": (waiting, 4.0, True, 30),
    "Walk": (walking, STRIDE, True, 60),
    "Afraid": (afraid, 0.60, True, 60),
    "Bolt": (bolt, 1.0, False, 60),
    "Mortar": (mortar, 2.3, False, 60),
    **{f"Struck_{way.title()}": (struck(way), 0.4, False, 60) for way in ("front", "back", "left", "right")},
    "Stun": (to_its_knee, 0.45, False, 60),
    "Stunned": (stunned, 1.8, True, 30),
    "Fall": (falling, 0.6, False, 60),
    "Down": (lying, 1.6, True, 30),
    "GetUp": (getting_up, 0.9, False, 60),
    "Death_Slumps": (slumps, 1.7, False, 60),
    "Death_Backfires": (backfires, 1.6, False, 60),
    "Death_Topples": (topples, 1.5, False, 60),
}
CLIPS = {name: (chained(make, whole, repeats), whole, repeats, pictures) for name, (make, whole, repeats, pictures) in CLIPS.items()}
