"""Every movement of the Hellhounds as numbers: a function from the size of a hound and the time to a `Pose` of `hound_rig`. No Blender in here.

THEY ARE FAST AND HUNGRY. The head leads, low, and the back does the work: it folds and stretches like a spring, the shoulder blades rise and fall, the tail follows late.
All four move alike and at the same times; only how deep a body sinks and how high its side lies over the floor is its own (`Size`).
The times of the game: it runs 750 cm/s, bites every 1.1 s, warns of its charge for 0.83 s and covers 1000 cm in 0.70 s.
"""

from __future__ import annotations

from dataclasses import dataclass, replace

import numpy as np
from hound_rig import Pose, solve
from hound_rig import moved as moved_corners
from hound_shapes import BONES
from moving import along, ease, stepping, swell

RUN_SPEED, TROT_SPEED, RUSH_SPEED = 750.0, 450.0, 1000 / 0.7
RUN, TROT, RUSH = 0.42, 0.46, 0.35
BITE_LANDS, WIND_UP = 0.30, 0.83
PAWS = ("hand_l", "hand_r", "foot_l", "foot_r")


@dataclass
class Size:
    """What the movements have to know of a body."""

    joints: dict
    #: Half how wide it is at hip and chest, how high its breast is over the floor, and how much deeper than the others it runs so that its paws reach the ground.
    hip: float
    chest: float
    breast: float
    sinks: float = 0.0
    #: How far it throws itself up when it rises from its side.
    rises: float = 20.0
    #: Every fourth corner of these parts with its shares, to keep them off the floor.
    trunk: tuple = ()
    haunch: tuple = ()
    front: tuple = ()
    mouth: tuple = ()
    brush: tuple = ()

    def to(self, paw, x, y, z):
        """How far a paw has to go from where it was built to a place given over the middle of the body."""
        goal = self.joints[paw.replace("hand", "claws").replace("foot", "toes")]
        return (x - goal[0], y - goal[1], z - goal[2])


SIZES = {"starved": (11.0, 17.0, 59.0, 4.0), "heavy": (17.0, 25.0, 42.0, 3.0), "ram": (17.0, 25.0, 42.0, 3.0), "long": (12.0, 14.0, 30.0, 0.0)}


def size(name, joints, corners=None, share=None):
    """What the movements have to know of this hound; its corners and their shares come from `hound_models.body`. Without them nothing is kept off the floor."""
    if corners is None:
        return Size(joints, *SIZES[name])
    of = {part: share[:, [BONES.index(k) for k in names]].sum(1) > 0.6 for part, names in (("trunk", ("pelvis", "loin", "chest")), ("haunch", ("thigh_l", "thigh_r", "upperarm_l", "upperarm_r")), ("front", ("neck_2", "head", "jaw")), ("mouth", ("jaw",)), ("brush", ("tail_3", "tail_4")))}
    return Size(joints, *SIZES[name], **{part: (corners[which][::4], share[which][::4]) for part, which in of.items()})


def depth(joints, points, bones):
    """How deep a part of the body is in the floor. A twenty-fifth of it may be: hair and the points of broken bones."""
    return -float(np.quantile(moved_corners(joints, *points, bones)[:, 2], 0.04))


def off_the_floor(movement):
    """The same movement for a body as it is: where it would sink into the floor the trunk is lifted, and neck and tail raised, by just so much."""

    def at(h, t):
        pose = movement(h, t)
        if not h.trunk:
            return pose
        for part in ("trunk", "haunch", "front", "front", "mouth", "mouth", "brush", "brush"):
            deep = depth(h.joints, getattr(h, part), solve(h.joints, pose)) + 0.5
            if deep <= 0:
                continue
            roll = np.radians(pose.lean[1])  # up is to its side when the hound lies on its side
            if part in ("trunk", "haunch"):
                pose = moved(h, pose, body=(0, 0, deep))
            elif part == "brush":  # the four bones share it; the tail is about 60 cm long
                angle = np.degrees(np.arctan(deep / 60.0)) / 2
                pose = replace(pose, tail=tuple((a + angle * np.cos(roll), b, c + angle * np.sin(roll)) for a, b, c in pose.tail))
            else:  # the neck is about 45 cm long to the middle of the head
                angle = np.degrees(np.arctan(deep / 40.0))
                pose = moved(h, pose, neck=(-angle * np.cos(roll), 0, -angle * np.sin(roll)))
        return pose

    return at


def wags(pitch, yaw, when, late=0.06):
    """The tail, each part later than the one before it. `when(late)`: where the hips were so much earlier, -1 to 1."""
    return tuple((pitch * (1 - 0.35 * k), 0.0, yaw * (0.6 + 0.3 * k) * when(late * (k + 1))) for k in range(4))


# standing and running -----------------------------------------------------------------------------------------------------


def waiting(h, t, whole=3.2):
    """It stands and pants, the head low; it lifts the head and listens to one side, then puts one forepaw anew."""
    a = 2 * np.pi * t / whole
    pants = np.sin(8 * a)
    looks = swell(t, (0.7, 0.9), 1.6, 1.9)
    step = swell(t, (2.3, 2.45), 2.5, 2.75)
    return Pose(body=(1.2 * np.sin(a), 0.6 * np.cos(a), -1.5 + 0.7 * np.sin(2 * a)), lean=(0.4 * np.sin(2 * a), 1.2 * np.sin(a), 0), loin=(0.5 * pants, 0, 2 * looks), chest=(0.8 * pants, 0, 3 * looks),
                neck=(5 - 13 * looks, 0, 9 * looks - 3), nape=(3 - 7 * looks, 0, 9 * looks - 2), head=(-4 + 11 * looks + 0.8 * pants, 2 + 8 * looks, 11 * looks - 3), jaw=2 + 2.2 * pants - 7 * looks,
                hand_r=(0, -5 * step, 7 * np.sin(np.pi * step) if step < 1 else 0), claws=(0, 14 * step, 0, 0), tail=wags(3, 6, lambda late: np.sin(a - 5 * late)))


#: When each paw lands, over which place against where it was built it stands in the middle of its time on the floor, how far it is carried and how high it is thrown.
GALLOP = {"foot_l": (0.00, (-2, -10), 56, 11), "foot_r": (0.10, (2, -10), 56, 11), "hand_l": (0.44, (-3, -3), 58, 12), "hand_r": (0.56, (3, -3), 58, 12)}
TROTS = {"foot_l": (0.00, (-1, -5), 46, 10), "hand_r": (0.02, (1, -4), 46, 11), "foot_r": (0.50, (1, -5), 46, 10), "hand_l": (0.52, (-1, -4), 46, 11)}


def paws(h, table, share, distance):
    """Short legs are thrown less high: a paw never comes near its hip."""
    tall = h.breast / 59
    at = {name: stepping(share, lands, reach, under, high * tall, distance) for name, (lands, under, reach, high) in table.items()}
    heels = []
    for name in PAWS:
        lands, _, reach, _ = table[name]
        down, p = reach / distance, (share - lands) % 1.0
        # THE HEEL comes up while the paw is left behind; in the air the paw hangs folded back, and it is open again before it lands.
        heels.append(38 * float(ease((p / down - 0.45) / 0.55)) if p < down else 38 + (22 if name[0] == "h" else 4) * at[name][1] - 38 * float(ease(((p - down) / (1 - down) - 0.55) / 0.4)))
    heels = tuple(k * (1 if k > 0 else 0) for k in heels)
    return {name: tuple(at[name][0]) for name in PAWS} | {"heels": heels, "claws": tuple(20 * at[name][1] for name in PAWS)}


def running(h, t, whole=RUN, speed=RUN_SPEED, low=0.0, drive=1.0):
    """A gallop: both hind legs throw it forward, the back stretches, the forelegs catch it and the back folds until the hind paws reach past them."""
    share, distance = t / whole % 1.0, speed * whole
    a = 2 * np.pi * share
    folds = np.cos(a - 2 * np.pi * 0.93) * drive  # 1: folded, just before the hind paws land; -1: stretched
    rocks = np.sin(a - 2 * np.pi * 0.10) * drive
    return Pose(body=(0, -1.5 * folds, -5 - h.sinks - low + 2.6 * np.cos(2 * a - 2 * np.pi * 0.72)), lean=(-7 * folds + 2 * rocks, 1.5 * np.sin(a), 0), loin=(7.5 * folds, 0, 0), chest=(6.5 * folds - 2 * rocks, -1.5 * np.sin(a), 0),
                neck=(2 - 3.5 * folds - 3 * rocks, 0, 0), nape=(1 - 2 * folds - 2 * rocks, 0, 0), head=(-4 + 5 * folds + 4 * rocks, 0, 0), jaw=4 + 4 * rocks,
                tail=tuple((8 - 5 * np.cos(a - 1.2 - 0.6 * k) * (0.7 + 0.25 * k), 0, 4 * np.sin(a - 0.6 * k)) for k in range(4)), **paws(h, GALLOP, share, distance))


def trotting(h, t, whole=TROT, speed=TROT_SPEED):
    """Two paws at a time, crosswise; the back stays level, the head nods."""
    share, distance = t / whole % 1.0, speed * whole
    a = 2 * np.pi * share
    nods, side = np.cos(2 * a - 0.9), np.sin(a - 0.3)
    return Pose(body=(1.0 * side, 0, -3 - 0.6 * h.sinks + 1.8 * np.cos(2 * a - 2.4)), lean=(0.8 * nods, 2.2 * side, 3 * np.cos(a)), loin=(0.5 * nods, -1.5 * side, -2.5 * np.cos(a)), chest=(0.8 * nods, -1.5 * side, -3 * np.cos(a)),
                neck=(3 + 2 * nods, 0, 2 * np.cos(a)), nape=(2 + nods, 0, 1.5 * np.cos(a)), head=(-4 - 3 * nods, 1.5 * side, 0), jaw=3 + 2 * nods, tail=wags(7, 9, lambda late: np.sin(a - 14 * late)), **paws(h, TROTS, share, distance))


def afraid(h, t, whole=0.36):
    """The same gallop, pressed low, the tail between the legs, the head turned back over the shoulder."""
    pose, a = running(h, t, whole, RUN_SPEED * 0.8, 3.0, 0.8), 2 * np.pi * t / whole
    return replace(pose, neck=(pose.neck[0] + 3, 5, 26), nape=(pose.nape[0], 5, 24), head=(-3, 9, 34 + 4 * np.sin(a)), jaw=12, tail=((-26, 0, 0), (-24, 0, 4), (-18, 0, 5), (-12, 0, 4)))


# what it does to the player -----------------------------------------------------------------------------------------------

STAND = Pose(body=(0, 0, -2), neck=(4, 0, 0), nape=(2, 0, 0), head=(-4, 0, 0), jaw=2)


def biting(side):
    """It draws the head back to one side, the lips already open, throws it forward and shuts the jaws; then it tears. The forepaw of that side goes along."""

    def at(h, t, whole=0.90):
        s, up = side, 14 * (1 - h.breast / 59) + 4  # low bodies reach up: the teeth meet at a man's thigh
        draws = replace(STAND, body=(2 * s, 15, -8 - h.sinks), lean=(-3, 0, 4 * s), loin=(-3, 0, 3 * s), chest=(-4, 3 * s, 5 * s), neck=(-20, 0, 13 * s), nape=(-13, 0, 14 * s), head=(20, 10 * s, 8 * s), jaw=18, claws=(12, 12, 14, 14), tail=((6, 0, -8 * s),) * 4)
        open_ = replace(STAND, body=(0, -8, -8 - h.sinks), lean=(3, 0, 0), loin=(3, 0, 0), chest=(3, 2 * s, 0), neck=(-9 - up, 0, 2 * s), nape=(-6 - up, 0, 3 * s), head=(4 + up, 10 * s, 2 * s), jaw=20, claws=(8, 8, 18, 18), tail=((0, 0, -3 * s),) * 4)
        shuts = replace(STAND, body=(-1 * s, -20, -9 - h.sinks), lean=(4, 0, -2 * s), loin=(-3, 0, -2 * s), chest=(3, 0, -3 * s), neck=(-7 - up, 0, -5 * s), nape=(-6 - up, 0, -5 * s), head=(4 + up, 12 * s, -3 * s), jaw=-19, claws=(14, 14, 20, 20), tail=((-4, 0, 6 * s),) * 4)
        tears = replace(shuts, body=(1 * s, -4, -8 - h.sinks), chest=(-2, 4 * s, 6 * s), neck=(-12 - up, 0, 13 * s), nape=(-9 - up, 0, 15 * s), head=(12 + up, -18 * s, 16 * s), tail=((4, 0, -8 * s),) * 4)
        back = replace(shuts, body=(0, -6, -6 - h.sinks), chest=(1, -2 * s, -3 * s), neck=(-6 - up, 0, -5 * s), nape=(-5 - up, 0, -7 * s), head=(5 + up, 10 * s, -9 * s), jaw=-12, tail=((3, 0, 6 * s),) * 4)
        paw = "hand_l" if s > 0 else "hand_r"
        near = (0.0, -20.0, 0.0)
        keys = [(0.0, STAND), (0.17, replace(draws, **{paw: (0, -5, 7)})), (0.26, replace(open_, **{paw: near})), (BITE_LANDS, replace(shuts, **{paw: near})), (0.45, replace(tears, **{paw: near})), (0.58, replace(back, **{paw: near})), (0.72, replace(STAND, **{paw: (0, -9, 4)})), (whole, STAND)]
        return along(keys, t)

    return at


def winding_up(h, t, whole=WIND_UP):
    """The warning: it sinks on to its forelegs and scrapes the floor twice, the hips stay high and the hind paws dig in; the mouth opens over the fire. At the end it is a drawn spring."""
    tall, much = h.breast / 59, ease(t / 0.30)
    late = ease((t - 0.45) / (whole - 0.45))
    a = 2 * np.pi * (t - 0.22) / 0.26
    scrape = swell(t, (0.18, 0.24), 0.66, 0.74)
    back = scrape * (0.5 - 0.5 * np.cos(a))  # the paw drags back over the floor and is lifted forward again
    lift = scrape * max(np.sin(a) * -1, 0) * 6
    shakes = 0.8 * late * np.sin(2 * np.pi * 14 * t)
    return Pose(body=(shakes, 11 * much + 6 * late, -(4 + 0.55 * h.sinks) * much - 5 * late), lean=((11 * much + 3 * late) * tall, 0, 0), loin=((5 * much - 4 * late) * tall, 0, 0), chest=((6 * much - 1 * late) * tall, 0, shakes),
                neck=((-9 * much + 2 * late) * tall, 0, 0), nape=((-8 * much + 1 * late) * tall, 0, 0), head=(-9 * much - 3 * late, 0, 1.5 * shakes), jaw=2 + 8 * much + 10 * late,
                hand_l=(3 * much, -4 * much, 0), hand_r=(-3 * much, -7 * much + 11 * back, lift), foot_l=(3 * much, 5 * much, 0), foot_r=(-3 * much, -3 * much, 0), heels=(0, 16 * back, 12 * late, 12 * late), claws=(16 * much, 20 * much, 26 * much, 26 * much),
                tail=((14 * much, 0, shakes), (10 * much, 0, 2 * shakes), (6 * much, 0, 3 * shakes), (4 * much, 0, 4 * shakes)))


def rushing(h, t, whole=RUSH):
    """The charge: longer and flatter than its gallop, the head thrust out, the jaws wide open, the tail straight behind."""
    pose = running(h, t, whole, RUSH_SPEED, 3.0, 1.35)
    return replace(pose, neck=(pose.neck[0] + 4, 0, 0), nape=(pose.nape[0] - 3, 0, 0), head=(pose.head[0] - 5, 0, 0), jaw=19 + 0.6 * pose.jaw, tail=tuple((16 - 5 * k + 0.4 * (p[0] - 8), 0, p[2]) for k, p in enumerate(pose.tail)))


def braking(h, t, whole=0.60):
    """It throws its weight on to the hind legs, slides on four stiff paws, and shakes itself."""
    lands = replace(STAND, body=(0, 4, -9 - h.sinks), lean=(-5, 0, 0), loin=(-4, 0, 0), chest=(-4, 0, 0), neck=(-10, 0, 0), nape=(-5, 0, 0), head=(6, 0, 0), jaw=18, hand_l=(3, -14, 0), hand_r=(-3, -9, 0), foot_l=(4, -16, 0), foot_r=(-4, -9, 0), claws=(26, 26, 26, 26), tail=((16, 0, 0),) * 4)
    slides = replace(lands, body=(1, 8, -11 - h.sinks), lean=(-3, 3, 3), loin=(4, 0, 2), chest=(3, 0, 3), neck=(6, 0, 4), nape=(4, 0, 4), head=(-8, 5, 5), jaw=10, tail=((-6, 0, 8),) * 4)
    shakes = replace(STAND, body=(-1, 2, -5 - 0.5 * h.sinks), neck=(2, 0, -9), nape=(1, 0, -10), head=(-4, -14, -10), jaw=5, hand_l=(1, -5, 0), hand_r=(-1, -3, 0), foot_l=(1, -5, 0), foot_r=(-1, -3, 0), tail=((3, 0, -9),) * 4)
    return along([(0.0, replace(running(h, 0.0, RUSH, RUSH_SPEED, 3.0), hand_l=(3, -20, 9), hand_r=(-3, -14, 12), foot_l=(3, -22, 0), foot_r=(-3, -14, 4), heels=(0, 0, 0, 0))), (0.09, lands), (0.27, slides), (0.43, shakes), (whole, STAND)], t)


# what is done to it -------------------------------------------------------------------------------------------------------


def struck(way):
    """The struck side gives, the head last; the paws stay."""
    dx, dy, pitch, roll, yaw = {"front": (0, 6, -5, 0, 0), "back": (0, -5, 5, 0, 0), "left": (-5, 1, -1, -7, -7), "right": (5, 1, -1, 7, 7)}[way]

    def at(h, t, whole=0.33):
        g, late = swell(t, (0.0, 0.06), 0.08, whole - 0.03), swell(t, (0.02, 0.10), 0.12, whole)
        return replace(STAND, body=(dx * g, dy * g, -2 - (4 + h.sinks) * g), lean=(pitch * g, roll * g, 0.3 * yaw * g), loin=(0.4 * pitch * g, 0.4 * roll * g, 0.6 * yaw * g), chest=(0.4 * pitch * g, 0.3 * roll * g, 0.8 * yaw * g),
                       neck=(4 + 1.5 * pitch * late, 0, 2.2 * yaw * late), nape=(2 + pitch * late, 0, 2.0 * yaw * late), head=(-4 + 1.5 * pitch * late, 1.5 * roll * late, 1.6 * yaw * late), jaw=2 + 16 * late, tail=((-8 * late, 0, -1.2 * yaw * late),) * 4)

    return at


def reeling(h, t, whole=1.4):
    """On its two folded forelegs, the hips still up; the head hangs just over the floor and swings."""
    a = 2 * np.pi * t / whole
    deep = 0.36 * h.breast
    return Pose(body=(2 * np.sin(a), 3, -0.30 * deep), lean=(15, -4 + 2 * np.sin(a), 0), loin=(5, 0, 0), chest=(5, 0, 2 * np.sin(a)), neck=(-17, 0, 6 * np.sin(a - 0.5)), nape=(-9, 0, 7 * np.sin(a - 0.7)), head=(-6 + 3 * np.cos(2 * a), 8 * np.sin(a - 0.9), 7 * np.sin(a - 0.9)), jaw=8 + 4 * np.sin(a),
                hand_l=(5, -7, 0), hand_r=(-5, 4, 0), foot_l=(3, 2, 0), foot_r=(-3, -6, 0), heels=(0, 24, 0, 0), claws=(18, 30, 10, 10), tail=wags(-10, 7, lambda late: np.sin(a - 4 * late)))


def to_its_knees(h, t, whole=0.30):
    gives = replace(STAND, body=(2, 5, -6 - h.sinks), lean=(3, 5, 0), neck=(-14, 0, 8), nape=(-8, 0, 8), head=(-6, 9, 12), jaw=16, hand_r=(-3, 3, 5), heels=(0, 20, 0, 0))
    return along([(0.0, STAND), (0.12, gives), (whole, reeling(h, 0))], t)


def on_its_side(h):
    """On its right side: the lower legs lie on the floor, the upper ones over them."""
    over = h.hip - h.joints["pelvis"][2]
    fore, hind = 0.62 * h.joints["upperarm_l"][2], 0.62 * h.joints["thigh_l"][2]  # the legs lie as far out as they are long
    return Pose(body=(-8, 2, over + 1), lean=(0, -86, 0), loin=(4, 0, 0), chest=(4, 0, 0), neck=(6, 0, 5), nape=(4, 0, 4), head=(-4, 0, 3), jaw=12, tail=((-6, 0, -8), (-4, 0, -6), (0, 0, 0), (4, 0, 4)),
                hand_r=h.to("hand_r", fore, h.joints["claws_r"][1] - 6, 9), hand_l=h.to("hand_l", fore - 2, h.joints["claws_l"][1] + 12, 1.5 * h.chest), foot_r=h.to("foot_r", hind, h.joints["toes_r"][1] + 6, 8), foot_l=h.to("foot_l", hind - 3, h.joints["toes_l"][1] - 10, 1.7 * h.hip),
                heels=(26, 14, 24, 12), claws=(24, 14, 24, 14), limp=1.0)


def moved(h, pose, **by):
    """The same pose with some of its places moved by so much."""
    return replace(pose, **{name: tuple(np.add(getattr(pose, name), much)) if np.ndim(getattr(pose, name)) else getattr(pose, name) + much for name, much in by.items()})


def lying(h, t, whole=1.1):
    """It lies on its side and kicks, and cannot find the floor."""
    a = 2 * np.pi * t / whole
    return moved(h, on_its_side(h), body=(np.sin(a), np.sin(a), 0.6 * np.sin(2 * a)), lean=(2 * np.sin(a), 3 * np.sin(2 * a), 0), chest=(3 * np.sin(a), 0, 0), neck=(4 * np.sin(a), 0, 9 * max(np.sin(a), 0)), head=(0, 0, 9 * max(np.sin(a - 0.4), 0)), jaw=6 * np.sin(2 * a),
                 hand_l=(5 * np.cos(a), -15 * np.sin(a), 3 * np.cos(a)), hand_r=(0, 9 * np.sin(a + 0.8), 0), foot_l=(4 * np.sin(a), 15 * np.sin(a + 0.5), 3 * np.cos(a)), foot_r=(0, -9 * np.sin(a + 1.2), 0))


def falling(h, t, whole=0.35):
    down = on_its_side(h)
    tips = replace(STAND, body=(-3, 3, -9 - h.sinks), lean=(0, -34, 0), chest=(-3, -6, 0), neck=(-8, 6, 8), nape=(-4, 6, 8), head=(6, 10, 8), jaw=18, hand_l=(8, -10, 20), foot_l=(8, 4, 18), hand_r=(9, 0, 0), foot_r=(9, 0, 0), heels=(24, 8, 24, 8), limp=0.4)
    lands = moved(h, down, lean=(0, -5, 0), neck=(-8, 0, -3), jaw=8, hand_l=(-2, -8, 8), foot_l=(-2, 8, 8))
    return along([(0.0, STAND), (0.13, tips), (0.27, lands), (whole, lying(h, 0))], t)


def getting_up(h, t, whole=0.45):
    """It gathers its legs, rolls over them, and is up."""
    draws = moved(h, on_its_side(h), lean=(0, 26, 0), body=(2, 0, 4), neck=(-8, 0, 12), head=(0, 0, 10), hand_l=(-8, -6, -6), hand_r=(-12, -16, 0), foot_l=(-8, 6, -6), foot_r=(-12, 10, 0), limp=-0.3)
    crouches = replace(STAND, body=(0, 2, -0.62 * h.breast + 6), lean=(4, -8, 0), neck=(-8, 0, 5), nape=(-4, 0, 5), jaw=9, hand_l=(4, -9, 0), hand_r=(-1, -16, 0), foot_l=(4, -4, 0), foot_r=(-3, -11, 0), claws=(18, 18, 18, 18))
    pose = along([(0.0, lying(h, 0)), (0.10, draws), (0.31, crouches), (whole, STAND)], t)
    return moved(h, pose, body=(0, 0, h.rises * swell(t, (0.06, 0.16), 0.22, 0.34)))  # it throws itself up, so that the lower legs find room under it


# deaths -------------------------------------------------------------------------------------------------------------------


def mirrored(pose):
    """The same pose with left and right exchanged."""
    def turn(k):
        return k[0], -k[1], -k[2]

    def place(k):
        return -k[0], k[1], k[2]

    a, b, c, d = pose.heels
    e, f, g, i = pose.claws
    return replace(pose, body=place(pose.body), **{k: turn(getattr(pose, k)) for k in ("lean", "loin", "chest", "neck", "nape", "head")}, tail=tuple(turn(k) for k in pose.tail),
                   hand_l=place(pose.hand_r), hand_r=place(pose.hand_l), foot_l=place(pose.foot_r), foot_r=place(pose.foot_l), heels=(b, a, d, c), claws=(f, e, i, g))


def dead(h, y):
    """How a hound lies for good that sank down where it was: on its left side, the legs drawn back, the head on the floor. On its belly it would look as if it crouched."""
    return mirrored(moved(h, on_its_side(h), body=(0, y, 0), neck=(5, 0, -4), nape=(4, 0, -3), head=(0, 0, -2), jaw=-2, hand_l=(-3, 12, -0.8 * h.chest), hand_r=(4, 16, 0), foot_l=(4, 16, -h.hip), foot_r=(0, 4, 0)))


def on_its_belly(h):
    return Pose(body=(0, 2, 5 - h.breast), lean=(0, 5, 0), neck=(4, 0, 6), nape=(4, 0, 6), head=(0, 12, 6), jaw=6, hand_l=(9, -20, 0), hand_r=(-8, 9, 0), foot_l=(13, -14, 0), foot_r=(-12, -21, 0), claws=(4, 10, 6, 6), tail=((-10, 0, 10), (-10, 0, 14), (-4, 0, 14), (8, 0, 10)))


def goes_on(h, t, whole=1.3):
    """Killed as it runs: the forelegs give, it slides on breast and chin and the hips come after and turn it on its side; the legs stretch once more."""
    end = on_its_belly(h)
    stumbles = replace(STAND, body=(0, -4, -9 - h.sinks), lean=(11, 3, 0), chest=(4, 0, 0), neck=(-6, 0, 0), nape=(-6, 0, 0), jaw=14, hand_l=(2, 10, 0), hand_r=(-2, 14, 0), heels=(30, 34, 0, 0), foot_l=(2, 4, 0), foot_r=(-2, 9, 0), tail=((14, 0, 0),) * 4)
    slides = replace(end, body=(0, -6, 0.62 * end.body[2]), lean=(13, 3, 0), loin=(4, 0, 0), neck=(-14, 0, 4), nape=(-8, 0, 4), head=(-2, 6, 4), jaw=18, hand_l=(9, 2, 0), hand_r=(-8, 14, 0), foot_l=(6, 4, 0), foot_r=(-6, 10, 0), heels=(0, 20, 20, 26), tail=((18, 0, 0),) * 4)
    rests = dead(h, -8)
    lands = moved(h, rests, neck=(-8, 0, 4), jaw=9, hand_r=(3, -8, 8), foot_r=(3, -10, 8))
    twitch = moved(h, rests, jaw=6, foot_r=(-4, 9, 2), hand_r=(-2, -6, 2))
    return along([(0.0, STAND), (0.15, stumbles), (0.36, slides), (0.66, lands), (0.84, twitch), (1.08, rests), (whole, rests)], t)


def thrown(h, t, whole=1.2):
    """The blow lifts it off its paws and throws it on its side; the upper legs run on for a moment and sink."""
    down = on_its_side(h)
    lifted = replace(STAND, body=(-2, 8, 16), lean=(-12, -26, 4), loin=(-5, 0, 0), chest=(-8, -4, 0), neck=(-16, 8, 8), nape=(-10, 8, 10), head=(8, 14, 12), jaw=20, hand_l=(8, -16, 24), hand_r=(4, -12, 14), foot_l=(8, 2, 10), foot_r=(4, -3, 0), heels=(40, 40, 22, 14), limp=0.3, tail=((-16, 0, -10),) * 4)
    lands = moved(h, down, body=(0, 10, 2), lean=(-4, -4, 0), neck=(-14, 0, -3), jaw=12, hand_l=(0, -14, 12), foot_l=(0, 12, 12))
    kicks = moved(h, down, body=(0, 10, 0), neck=(-6, 0, 6), jaw=8, hand_l=(4, 8, 2), foot_l=(4, -12, 2))
    rests = moved(h, down, body=(0, 10, 0), neck=(4, 0, -2), nape=(2, 0, -2), head=(0, 0, -2), jaw=2, hand_l=(5, -8, -1.0 * h.chest), foot_l=(5, 4, -1.1 * h.hip))
    return along([(0.0, STAND), (0.16, lifted), (0.38, lands), (0.58, kicks), (0.92, rests), (whole, rests)], t)


def burns_out(h, t, whole=1.6):
    """It lifts its head and howls without a sound while the fire goes out from the hips to the mouth; then the hind legs give, then the forelegs, and it falls on its side."""
    end, rests = on_its_belly(h), dead(h, 4)
    howls = replace(STAND, body=(0, 6, -3), lean=(-4, 0, 0), loin=(-3, 0, 0), chest=(-5, 0, 0), neck=(-24, 0, 4), nape=(-17, 0, 4), head=(-6, 6, 4), jaw=20, tail=((-12, 0, 0),) * 4)
    sits = replace(howls, body=(0, 7, 0.55 * end.body[2]), lean=(-0.33 * h.breast, 3, 0), loin=(4, 0, 0), chest=(4, 0, 0), neck=(-12, 0, 8), nape=(-8, 0, 8), foot_l=(9, -12, 0), foot_r=(-8, -16, 0), jaw=14, hand_l=(1, 1, 0), hand_r=(-1, 4, 0))
    drops = moved(h, rests, neck=(-6, 0, 3), jaw=5, hand_r=(2, -4, 6), foot_r=(2, -4, 6))
    return along([(0.0, STAND), (0.34, howls), (0.60, moved(h, howls, neck=(-2, 0, -6), head=(0, -8, 0))), (0.92, sits), (1.24, drops), (1.42, rests), (whole, rests)], t)


#: Name: the movement, how long it is, whether it goes round, how many pictures a second it needs.
CLIPS = {
    "Wait": (waiting, 3.2, True, 30),
    "Run": (running, RUN, True, 60),
    "Trot": (trotting, TROT, True, 60),
    "Afraid": (afraid, 0.36, True, 60),
    "Bite_Left": (biting(1), 0.90, False, 60),
    "Bite_Right": (biting(-1), 0.90, False, 60),
    "Rush_WindUp": (winding_up, WIND_UP, False, 60),
    "Rush": (rushing, RUSH, True, 60),
    "Rush_End": (braking, 0.60, False, 60),
    **{f"Struck_{way.title()}": (struck(way), 0.33, False, 60) for way in ("front", "back", "left", "right")},
    "Stun": (to_its_knees, 0.30, False, 60),
    "Stunned": (reeling, 1.4, True, 30),
    "Fall": (falling, 0.35, False, 60),
    "Down": (lying, 1.1, True, 30),
    "GetUp": (getting_up, 0.45, False, 60),
    "Death_GoesOn": (goes_on, 1.3, False, 60),
    "Death_Thrown": (thrown, 1.2, False, 60),
    "Death_BurnsOut": (burns_out, 1.6, False, 60),
}
CLIPS = {name: (off_the_floor(make), *rest) for name, (make, *rest) in CLIPS.items()}
