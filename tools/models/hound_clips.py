"""Every movement of the Hellhounds as numbers: a function from the size of a hound and the time to a `Pose` of `hound_rig`. No Blender in here.

THEY ARE FAST AND HUNGRY. The back does the work: it folds and stretches like a spring, hips and shoulders rise in turn and roll against each other, the shoulder blades stand up over
the back one after the other, the tail follows late. THE HEAD STAYS QUIET on its prey: the neck takes up what the chest does. A body that is carried by its legs like a table is wrong.
All four move alike and at the same times; only how deep a body sinks and how high its side lies over the floor is its own (`Size`).
The times of the game: it prowls 200 cm/s until it notices somebody, runs 750 cm/s, bites every 1.1 s, warns of its charge for 0.83 s and covers 1000 cm in 0.70 s.
"""

from __future__ import annotations

from dataclasses import dataclass, replace

import numpy as np
from hound_rig import Pose, carried, headed, neck_of, solve
from hound_rig import moved as moved_corners
from hound_shapes import BONES
from moving import along, circle, ease, stepping, swell

RUN_SPEED, PROWL_SPEED, RUSH_SPEED = 750.0, 200.0, 1000 / 0.7
RUN, PROWL, RUSH = 0.42, 1.0, 0.35
BITE_LANDS, WIND_UP, NOTICES = 0.30, 0.83, 0.40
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
    #: How much higher (lower) than others hips and chest ride, so that no leg has to fold tighter than it can or reach further: in the gallop, in the charge and on the prowl.
    gallops: tuple = (0.0, 0.0)
    charges: tuple = (0.0, 0.0)
    prowls: tuple = (0.0, 0.0)
    #: How far it throws itself up when it rises from its side.
    rises: float = 20.0
    #: Every fourth corner of these parts with its shares, to keep them off the floor.
    trunk: tuple = ()
    haunch: tuple = ()
    front: tuple = ()
    mouth: tuple = ()
    brush: tuple = ()

    @property
    def hollow(self):
        """How much more its back was built hollow than the starved one's: so much more it has to bend for the same arch."""
        a, b = (np.degrees(np.arctan2(self.joints[one][2] - self.joints[other][2], self.joints[other][1] - self.joints[one][1])) for one, other in (("loin", "pelvis"), ("chest", "waist")))
        return 16.0 + b - a

    def stride(self, table):
        """The same table for these legs: shorter ones reach less far."""
        out = {}
        for paw, (lands, (x, y), reach, high) in table.items():
            upper, lower, end, long = ("upperarm", "forearm", "hand", 67.0) if paw[0] == "h" else ("thigh", "calf", "foot", 79.0)
            a, b, c = (self.joints[f"{k}_{paw[-1]}"] for k in (upper, lower, end))
            much = min((np.linalg.norm(b - a) + np.linalg.norm(c - b)) / long, 1.0)
            out[paw] = lands, (x, y * much), reach * much, high
        return out

    def to(self, paw, x, y, z):
        """How far a paw has to go from where it was built to a place given over the middle of the body."""
        goal = self.joints[paw.replace("hand", "claws").replace("foot", "toes")]
        return (x - goal[0], y - goal[1], z - goal[2])


SIZES = {"starved": (11.0, 17.0, 59.0, 4.0, (0, 0), (0, 2)), "heavy": (17.0, 25.0, 42.0, 3.0, (0, 8), (2, 12)), "ram": (17.0, 25.0, 42.0, 3.0, (0, 9), (4, 13)), "long": (12.0, 14.0, 30.0, 0.0, (10, 14), (14, 19), (8, 4))}


def size(name, joints, corners=None, share=None):
    """What the movements have to know of this hound; its corners and their shares come from `hound_models.body`. Without them nothing is kept off the floor."""
    if corners is None:
        return Size(joints, *SIZES[name])
    of = {part: share[:, [BONES.index(k) for k in names]].sum(1) > 0.6 for part, names in (("trunk", ("pelvis", "loin", "waist", "chest")), ("haunch", ("thigh_l", "thigh_r", "upperarm_l", "upperarm_r")), ("front", ("neck_2", "head", "jaw")), ("mouth", ("jaw",)), ("brush", ("tail_3", "tail_4")))}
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


def spine(arch, yaw=0.0, roll=0.0, late=None):
    """How the back bends from the hips to the chest: `arch` rounds it (below nought hollows it), `yaw` and `roll` turn the chest against the hips. The loin does most, the ribs little.

    `late`: the arch as the waist and as the chest have it, if the bend runs through the back."""
    waist, chest = late or (arch, arch)
    return {"loin": (0.42 * arch, 0.30 * roll, 0.30 * yaw), "waist": (0.36 * waist, 0.35 * roll, 0.35 * yaw), "chest": (0.22 * chest, 0.35 * roll, 0.35 * yaw)}


def level(h, pose, high, reach, side=0.0, look=(0.0, 0.0, 0.0)):
    """The skull at a height over the floor, straight ahead of where the neck begins, as far out as `reach` of the neck's length allows."""
    start, long = neck_of(h.joints, pose)
    return headed(h.joints, pose, (side, start[1] - np.sqrt(max((reach * long) ** 2 - (high - start[2]) ** 2 - (side - start[0]) ** 2, 25.0)), high), look)


def poised(h, pose, hips, chest, head, look=(0.0, 0.0, 0.0)):
    """Hips and chest so high and the skull so far from where they were built, whatever the back does between them."""
    return headed(h.joints, carried(h.joints, pose, hips, chest), h.joints["head"] + np.array(head, float), look)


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
    return Pose(body=(1.2 * np.sin(a), 0.6 * np.cos(a), -1.5 + 0.7 * np.sin(2 * a)), lean=(0.4 * np.sin(2 * a), 1.2 * np.sin(a), 0), **spine(4 + 2.0 * pants - 8 * looks, 7 * looks, 3 * np.sin(a)), blade_l=(0, 1.5 + 1.5 * np.sin(a)), blade_r=(3 * step, 1.5 - 1.5 * np.sin(a) - 2 * step),
                neck=(5 - 13 * looks, 0, 9 * looks - 3), nape=(3 - 7 * looks, 0, 9 * looks - 2), head=(-4 + 11 * looks + 0.8 * pants, 2 + 8 * looks, 11 * looks - 3), jaw=2 + 2.2 * pants - 7 * looks,
                hand_r=(0, -5 * step, 7 * np.sin(np.pi * step) if step < 1 else 0), claws=(0, 14 * step, 0, 0), tail=wags(3, 6, lambda late: np.sin(a - 5 * late)))


#: When each paw lands, over which place against where it was built it stands in the middle of its time on the floor, how far it is carried and how high it is thrown.
#: THE GALLOP HAS A LEADING SIDE: the second paw of a pair lands beside the first and further ahead.
GALLOP = {"foot_l": (0.00, (3, -9), 66, 13), "foot_r": (0.08, (-1, -17), 68, 16), "hand_l": (0.46, (-2, -9), 72, 14), "hand_r": (0.55, (2, -16), 76, 17)}
WALK = {"foot_l": (0.00, (-2, -4), 94, 9), "hand_l": (0.25, (-3, -4), 88, 15), "foot_r": (0.50, (2, -4), 94, 9), "hand_r": (0.75, (3, -4), 88, 15)}
#: A gallop's clip begins in the long flight, where the hind paws have just left the floor: so the start and the charge's warning run straight into it.
FLIES = 0.36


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


def blades(h, table, share, distance, up=5.5, ahead=8.0):
    """THE SHOULDER BLADES work in turn: the one that carries stands up over the back, the one that reaches sinks and slides ahead."""
    out, tall = {}, 0.55 + 0.45 * h.breast / 59
    for s in "lr":
        lands, _, reach, _ = table[f"hand_{s}"]
        down, p = reach / distance, (share - lands) % 1.0
        rides = ((0.0, -0.1), (0.45 * down, 1.0), (down, -0.1), (down + 0.30 * (1 - down), -0.45), (down + 0.85 * (1 - down), -0.35))
        slides = ((0.0, 1.0), (down, -0.15), (down + 0.3 * (1 - down), -0.2), (down + 0.85 * (1 - down), 1.0))
        out[f"blade_{s}"] = (ahead * circle(slides, p), up * tall * circle(rides, p))
    return out


def running(h, t, whole=RUN, speed=RUN_SPEED, low=0.0, drive=1.0, look=(-3.0, 0.0, 0.0)):
    """A gallop: both hind legs throw it forward into one long low line, the forelegs catch it, and the back folds into an arch under which the hind paws land ahead of where the forepaws left the floor."""
    share, distance, tall, table = (t / whole + FLIES) % 1.0, speed * whole, 0.45 + 0.55 * h.breast / 59, h.stride(GALLOP)
    # 1: FOLDED, just before the hind paws land; -1: stretched. The bend runs from the loin to the chest.
    bend = ((0.00, 0.92), (0.10, 0.45), (0.22, -0.55), (0.36, -1.0), (0.46, -0.90), (0.60, -0.10), (0.78, 0.80), (0.92, 1.0))
    folds = [circle(bend, share - late) for late in (0.0, 0.02, 0.05)]
    arch = [h.hollow + 21 + 42 * drive * k for k in folds]
    # HIPS AND SHOULDERS RISE IN TURN: each falls hard when its own legs land and is carried up slowly.
    hips = circle(((0.00, 0.0), (0.13, -7.5), (0.28, -2.0), (0.45, 5.0), (0.60, 6.5), (0.85, 3.5)), share) * tall * drive
    chest = circle(((0.00, 6.0), (0.11, 6.5), (0.24, 2.5), (0.36, -2.5), (0.46, -5.5), (0.58, -7.5), (0.74, 0.5), (0.88, 5.0)), share) * tall * drive
    # THE LEADING SIDE: hips and shoulders roll and turn against each other.
    rolls = circle(((0.05, -1.0), (0.30, 0.4), (0.55, 1.0), (0.80, 0.1)), share)
    dips = circle(((0.00, 0.1), (0.30, -0.3), (0.55, -1.0), (0.70, 1.0), (0.85, 0.5)), share)  # the shoulders come down on one foreleg and then on the other
    turns = circle(((0.04, 1.0), (0.40, -0.6), (0.60, -1.0), (0.85, 0.3)), share)
    base, rides = -6 - low, h.charges if speed > RUN_SPEED else h.gallops
    pose = Pose(body=(0.8 * rolls, -5 * folds[0], 0), lean=(0, 4.6 * rolls, 3.6 * turns), jaw=6 - 4 * folds[2], **spine(arch[0], -7.4 * turns, 4.8 * dips - 4.6 * rolls, arch[1:]), **blades(h, table, share, distance), **paws(h, table, share, distance))
    pose = carried(h.joints, pose, base + hips + rides[0], base + chest + rides[1])
    # THE TAIL steadies it: a wave runs to its end, against the turn of the hips; its root gives way to the tuck of the hips.
    tail = tuple((8 - 6 * k - 11 * circle(bend, share - 0.10 - 0.10 * k) if k else 8 - 0.45 * pose.lean[0], 0, -(6 + 2.5 * k) * circle(((0.04, 1.0), (0.40, -0.6), (0.60, -1.0), (0.85, 0.3)), share - 0.08 - 0.10 * k)) for k in range(4))
    pose = replace(pose, tail=tail)
    return level(h, pose, h.joints["head"][2] - low + 0.5 * rides[1] + 1.0 * folds[2], 0.79 - 0.19 * folds[1], look=look)


def prowling(h, t, whole=2 * PROWL):
    """It hunts and has found nobody: one paw after the other, the belly low, the blades rolling high over the back, the back winding like a snake's; the head hangs low and swings once in two rounds of its paws."""
    share, distance, tall, table = t / PROWL % 1.0, PROWL_SPEED * PROWL, 0.45 + 0.55 * h.breast / 59, h.stride(WALK)
    a, slow = 2 * np.pi * share, 2 * np.pi * t / whole
    # THE HIP goes ahead with its hind paw and sinks on the side that hangs in the air; the shoulders do the same a quarter of a round later.
    hip, shoulder = -np.cos(a + 0.15), -np.cos(a - np.pi / 2 + 0.15)
    sags, dips = -np.sin(a), -np.sin(a - np.pi / 2)
    base = -11 * tall
    pose = Pose(body=(-2.4 * sags, 0, 0), lean=(0, 3.6 * sags, 4.8 * hip), jaw=5 + 2 * np.sin(slow), **spine(10 + 3 * np.sin(2 * a), 4.8 * (shoulder - hip), 3.4 * (dips - sags)),
                **blades(h, table, share, distance, 7.0), **paws(h, table, share, distance))
    pose = carried(h.joints, pose, base + h.prowls[0] + 1.6 * np.cos(2 * a + 0.6) * tall, base + h.prowls[1] - 2 * tall + 1.8 * np.cos(2 * (a - np.pi / 2) + 0.6) * tall)
    pose = replace(pose, tail=tuple((-6 + 7 * k + 2.5 * np.sin(2 * a - 0.8 * k), 0, (5 + 2.5 * k) * np.sin(a - 0.5 - 0.8 * k)) for k in range(4)))
    swings = np.sin(slow)
    return level(h, pose, h.joints["head"][2] - (17 + 6) * tall - 6 + 1.5 * np.sin(2 * slow + 1), 0.95, 15 * swings, (2, 5 * np.sin(slow + 0.5), 20 * np.sin(slow + 0.45)))


def noticing(h, t, whole=NOTICES):
    """It has seen somebody: it freezes with its head up, draws its hind legs under itself and throws itself into the gallop."""
    tall = 0.45 + 0.55 * h.breast / 59
    if t >= 0.18:  # the round begins with the hind paws landing far under it, and ends where `Run` begins
        pose = running(h, (float(ease((t - 0.18) / (whole - 0.18)) * 0.35 + (t - 0.18) / (whole - 0.18) * 0.65) - 1) * FLIES * RUN)
        return replace(pose, jaw=pose.jaw + 6)
    a, b = h.prowls
    low = carried(h.joints, replace(STAND, **spine(10), foot_l=(-1, -12, 0), foot_r=(1, 14, 0), hand_l=(-1, 12, 0), hand_r=(1, -16, 0), blade_l=(0, 4), blade_r=(3, 2)), a - 9 * tall, b - 11 * tall)
    low = level(h, low, h.joints["head"][2] - 20 * tall - 6, 0.95, 4, (2, 0, 6))
    freezes = carried(h.joints, replace(low, **spine(-4), jaw=0, tail=((16, 0, 0), (10, 0, 0), (4, 0, 0), (2, 0, 0))), 0.6 * a - 5 * tall, 0.6 * b - 1 * tall)
    freezes = level(h, freezes, h.joints["head"][2] + 14, 0.88, 0, (-6, 0, 0))
    return along([(0.0, low), (0.08, freezes), (0.11, freezes), (0.18, running(h, -FLIES * RUN))], t)


def afraid(h, t, whole=0.36):
    """The same gallop, pressed low, the tail between the legs, the head turned back over the shoulder."""
    pose, a = running(h, t, whole, RUN_SPEED * 0.8, 4.0, 0.95), 2 * np.pi * t / whole
    return replace(pose, neck=(pose.neck[0] + 3, 5, 26), nape=(pose.nape[0], 5, 24), head=(-3, 9, 34 + 4 * np.sin(a)), jaw=12, tail=tuple((much * (0.3 + 0.7 * h.breast / 59), 0, side) for much, side in ((-26, 0), (-24, 4), (-18, 5), (-12, 4))))


# what it does to the player -----------------------------------------------------------------------------------------------

STAND = Pose(body=(0, 0, -2), neck=(4, 0, 0), nape=(2, 0, 0), head=(-4, 0, 0), jaw=2)


def biting(side):
    """It draws itself back into its hind legs, the back round, the head to one side and the lips already open; the back throws the head forward and the jaws shut; then it tears, and the whole back tears along. The forepaw of that side goes with it."""

    def at(h, t, whole=0.90):
        s, lower = side, 1 - h.breast / 59  # low bodies reach up: the teeth meet at a man's thigh
        tall, base = 1 - 0.55 * lower, -0.6 * h.sinks
        paw = "hand_l" if s > 0 else "hand_r"
        blade, other = (("blade_l", "blade_r") if s > 0 else ("blade_r", "blade_l"))
        near = {paw: (0.0, -20.0, 0.0)}
        draws = poised(h, replace(STAND, body=(3 * s, 11, 0), lean=(0, -3 * s, -5 * s), **spine(h.hollow + 36, 17 * s, 5 * s), jaw=18, claws=(12, 12, 14, 14), tail=((14, 0, -8 * s), (8, 0, -9 * s), (4, 0, -9 * s), (2, 0, -9 * s)), **{paw: (0, -5, 7), blade: (4, -1), other: (-2, 5)}),
                       base - 15 * tall, base - 1, (34 * s, 23, 25 - 7 * lower), (-17, 28 * s, 49 * s))
        opens = poised(h, replace(STAND, body=(0, -4, 0), lean=(0, 2 * s, 2 * s), **spine(4, -4 * s, 2 * s), jaw=20, claws=(8, 8, 18, 18), tail=((-4, 0, -3 * s),) * 4, **near, **{blade: (6, 0), other: (-2, 4)}), base - 4 * tall, base - 10 * tall, (2.5 * s, -9.5, -15.5 + 16 * lower), (-7 - 9 * lower, 12 * s, 7.5 * s))
        shuts = poised(h, replace(STAND, body=(-2 * s, -20, 0), lean=(0, 3 * s, 4 * s), **spine(-10, -13 * s, 3 * s), jaw=-19, claws=(14, 14, 20, 20), tail=((-10, 0, 7 * s), (-8, 0, 7 * s), (-4, 0, 6 * s), (0, 0, 6 * s)), **near, **{blade: (3, 4), other: (-3, 5)}),
                       base - 2 * tall, base - 11 * tall, (-17 * s, -21, -8.7 + 15.5 * lower), (-9 - 14 * lower, 10.5 * s, -20 * s))
        tears = poised(h, replace(shuts, body=(2 * s, -1, 0), lean=(0, -3 * s, -6 * s), **spine(h.hollow + 24, 20 * s, 8 * s), tail=((6, 0, -9 * s), (5, 0, -10 * s), (4, 0, -11 * s), (2, 0, -11 * s))), base - 11 * tall, base - 9 * tall, (13 * s, -2.7, 3 + 9 * lower), (-9 - 10 * lower, -2 * s, 46.5 * s))
        back = poised(h, replace(shuts, body=(0, -4, 0), lean=(0, 2 * s, 4 * s), **spine(h.hollow + 10, -13 * s, -5 * s), jaw=-12, tail=((3, 0, 8 * s), (2, 0, 8 * s), (0, 0, 8 * s), (0, 0, 8 * s))), base - 7 * tall, base - 7 * tall, (-17 * s, -6.8, -4 + 14 * lower), (-8 - 11 * lower, 3 * s, -28 * s))
        stands = replace(STAND, **{paw: (0, -9, 4)})
        return along([(0.0, STAND), (0.17, draws), (0.26, opens), (BITE_LANDS, shuts), (0.45, tears), (0.58, back), (0.72, stands), (whole, STAND)], t)

    return at


def winding_up(h, t, whole=WIND_UP):
    """The warning: it sinks on to its forelegs and scrapes the floor twice, the back hollow, the hips high, the blades standing up over the back; the mouth opens over the fire.
    Then it draws the hind legs under itself and the back rounds: at the end it is a drawn spring."""
    tall, lower, much = h.breast / 59, 1 - h.breast / 59, ease(t / 0.30)
    late = ease((t - 0.45) / (whole - 0.45))
    a = 2 * np.pi * (t - 0.22) / 0.26
    scrape = swell(t, (0.18, 0.24), 0.66, 0.74)
    back = scrape * (0.5 - 0.5 * np.cos(a))  # the paw drags back over the floor and is lifted forward again
    lift = scrape * max(np.sin(a) * -1, 0) * 6
    works = scrape * np.sin(a)  # the shoulders roll with it
    shakes = 0.8 * late * np.sin(2 * np.pi * 14 * t)
    pose = Pose(body=(shakes + 1.5 * works, 5 * much + 5 * late, 0), lean=(0, 2.5 * works, -3 * works), **spine((h.hollow * 0.5 - 12) * much + (46 + 0.5 * h.hollow) * late, 6 * works + shakes, -7 * works), jaw=2 + 8 * much + 10 * late,
                blade_l=(-2 * much, (5 + 1.5 * works) * much), blade_r=(4 * back - 2 * much, (5 - 3 * works) * much),
                hand_l=(3 * much, -4 * much, 0), hand_r=(-3 * much, -7 * much + 11 * back, lift), foot_l=(3 * much, 5 * much - 9 * late, 0), foot_r=(-3 * much, -3 * much - 9 * late, 0), heels=(0, 16 * back, 12 * late, 12 * late), claws=(16 * much, 20 * much, 26 * much, 26 * much),
                tail=((14 * much + 8 * late, 0, shakes), (10 * much, 0, 2 * shakes), (6 * much, 0, 3 * shakes), (4 * much, 0, 4 * shakes)))
    head = np.array((0, 17, -40 + 14 * lower + 8 * lower * lower)) * much + np.array((0, 3, -2 - 3 * lower)) * late
    return poised(h, pose, (2 * much - 17 * late) * (0.45 + 0.55 * tall), -(5 + 19 * tall) * much - 3 * late, head + (1.5 * works + shakes, 0, 0), (-4 * much - 5 * late, 0, 2 * works))


def rushing(h, t, whole=RUSH):
    """The charge: longer and flatter than its gallop, the head thrust out, the jaws wide open, the tail straight behind."""
    pose = running(h, t, whole, RUSH_SPEED, 5.0, 1.05, (-7.0, 0.0, 0.0))
    return replace(pose, jaw=19 + 0.6 * pose.jaw, tail=tuple((p[0] + 7 - 3 * k, 0, p[2]) for k, p in enumerate(pose.tail)))


def braking(h, t, whole=0.60):
    """It throws its weight on to the hind legs: the hips tuck under and the back rounds; it slides on four stiff paws, and shakes itself from the head to the tail."""
    tall, lower, base = 0.45 + 0.55 * h.breast / 59, 1 - h.breast / 59, -0.6 * h.sinks
    lands = poised(h, replace(STAND, body=(0, 4, 0), **spine(h.hollow + 34), jaw=18, hand_l=(3, -24, 0), hand_r=(-3, -17, 0), foot_l=(4, -32, 0), foot_r=(-4, -22, 0), claws=(26, 26, 26, 26), blade_l=(4, 3), blade_r=(1, 5), tail=((30, 0, 0), (12, 0, 0), (6, 0, 0), (2, 0, 0))), base - 14 * tall, base, (0, 12, 14), (-14, 0, 0))
    slides = poised(h, replace(lands, body=(2, 9, 0), lean=(0, 4, 7), **spine(h.hollow + 48, -5, -5), jaw=10, blade_l=(0, 6), blade_r=(-2, 5), tail=((22, 0, 8), (8, 0, 12), (0, 0, 14), (-6, 0, 14))), base - 23 * tall, base - 9 * tall, (14, 17, -22 + 8 * lower), (6, 5, 16))
    pose = along([(0.0, replace(running(h, 0.0, RUSH, RUSH_SPEED, 5.0), hand_l=(3, -40, 9), hand_r=(-3, -30, 12), foot_l=(3, -2, 10), foot_r=(-3, 6, 12), heels=(0, 0, 0, 0))), (0.09, lands), (0.27, slides), (0.42, replace(STAND, **spine(4))), (whole, STAND)], t)
    # THE SHAKE runs through it: the head first, each part a little later, the hips against the shoulders.
    much = swell(t, (0.30, 0.37), 0.46, 0.57)
    by = [much * np.sin(2 * np.pi * (t - 0.33 - late) / 0.115) for late in (0.0, 0.012, 0.025, 0.045, 0.065)]
    return moved(h, pose, head=(0, 13 * by[0], 6 * by[0]), nape=(0, 5 * by[1], 0), neck=(0, 5 * by[1], 0), chest=(0, 5 * by[2], 0), waist=(0, 5 * by[3], 0), loin=(0, 5 * by[3], 0), lean=(0, -6 * by[4], 0), blade_l=(0, 3 * by[2]), blade_r=(0, -3 * by[2]), tail=tuple((0, 0, (4 + 3 * k) * by[4]) for k in range(4)))


# what is done to it -------------------------------------------------------------------------------------------------------


def struck(way):
    """The struck side gives: the back rounds or bends away from the blow, the head last; the paws stay."""
    dx, dy, arch, roll, yaw = {"back": (0, -7, -18, 0, 0), "left": (-7, 1, 10, -7, -15), "right": (7, 1, 10, 7, 15)}[way]

    def at(h, t, whole=0.33):
        g, late = swell(t, (0.0, 0.06), 0.08, whole - 0.03), swell(t, (0.02, 0.10), 0.12, whole)
        tall, pitch = 0.45 + 0.55 * h.breast / 59, 6 * np.sign(dy) * (dx == 0)
        pose = replace(STAND, body=(dx * g, dy * g, 0), lean=(0, roll * g, -0.5 * yaw * g), **spine(arch * g, yaw * g, 0.6 * roll * g), blade_l=(0, 3 * g), blade_r=(0, 3 * g))
        pose = carried(h.joints, pose, -2 - (9 * (dy > 0) + 2) * tall * g, -2 - (5 + 5 * (dy < 0)) * tall * g)
        return replace(pose, neck=(4 - 0.12 * arch * g - 1.5 * pitch * late, 0, 0.9 * yaw * late), nape=(2 - pitch * late, 0, 0.9 * yaw * late), head=(-4 - 1.5 * pitch * late, 1.5 * roll * late, 0.8 * yaw * late), jaw=2 + 16 * late, tail=tuple((-8 * late, 0, -0.55 * yaw * late * (0.6 + 0.25 * k)) for k in range(4)))

    return at


def struck_in_the_face(h, t, whole=0.33):
    """The blow the player sees most, and from above: the head is thrown to the left and up, the left shoulder drops under it, the hips swing the other way and the tail comes last. The paws stay."""
    g, head, late = swell(t, (0.0, 0.06), 0.08, whole - 0.03), swell(t, (0.0, 0.07), 0.10, whole - 0.01), swell(t, (0.03, 0.13), 0.16, whole)
    tall = 0.45 + 0.55 * h.breast / 59
    pose = replace(STAND, body=(-3 * g, (2 + 0.1 * h.breast) * g, 0), lean=(0, 3 * g, -9 * g), **spine((30 + 0.8 * h.hollow) * g, 14 * g, 10 * g), blade_l=(-2 * g, -2 * g), blade_r=(2 * g, 5 * g))
    pose = carried(h.joints, pose, -2 - 0.17 * h.breast * tall * g, -2 - 5 * tall * g)
    return replace(pose, neck=(4 - 14 * head, 3 * head, 8 * head), nape=(2 - 11 * head, 0, 6 * head), head=(-4 - 10 * head, -9 * head, 8 * head), jaw=2 + 20 * head, tail=tuple((-7 * late, 0, (9 + 2 * k) * late) for k in range(4)))


def reeling(h, t, whole=1.4):
    """On its two folded forelegs, the hips still up; the head hangs just over the floor and swings."""
    a = 2 * np.pi * t / whole
    deep = 0.36 * h.breast
    return Pose(body=(2 * np.sin(a), 3, -0.30 * deep), lean=(17, -4 + 4 * np.sin(a), 3 * np.sin(a)), **spine(6 - 4 * np.cos(2 * a), -8 * np.sin(a - 0.3), -5 * np.sin(a - 0.3)), blade_l=(0, 4 + 2 * np.sin(a)), blade_r=(0, 4 - 2 * np.sin(a)), neck=(-17, 0, 6 * np.sin(a - 0.5)), nape=(-9, 0, 7 * np.sin(a - 0.7)), head=(-6 + 3 * np.cos(2 * a), 8 * np.sin(a - 0.9), 7 * np.sin(a - 0.9)), jaw=8 + 4 * np.sin(a),
                hand_l=(5, -7, 0), hand_r=(-5, 4, 0), foot_l=(3, 2, 0), foot_r=(-3, -6, 0), heels=(0, 24, 0, 0), claws=(18, 30, 10, 10), tail=wags(-10, 7, lambda late: np.sin(a - 4 * late)))


def to_its_knees(h, t, whole=0.30):
    gives = replace(STAND, body=(2, 5, -6 - h.sinks), lean=(3, 5, -4), **spine(20, 8, 4), neck=(-14, 0, 8), nape=(-8, 0, 8), head=(-6, 9, 12), jaw=16, hand_r=(-3, 3, 5), heels=(0, 20, 0, 0))
    return along([(0.0, STAND), (0.12, gives), (whole, reeling(h, 0))], t)


def on_its_side(h):
    """On its right side: the lower legs lie on the floor, the upper ones over them."""
    over = h.hip - h.joints["pelvis"][2]
    fore, hind = 0.62 * h.joints["upperarm_l"][2], 0.62 * h.joints["thigh_l"][2]  # the legs lie as far out as they are long
    return Pose(body=(-8, 2, over + 1), lean=(0, -86, 0), **spine(16), neck=(6, 0, 5), nape=(4, 0, 4), head=(-4, 0, 3), jaw=12, tail=((-6, 0, -8), (-4, 0, -6), (0, 0, 0), (4, 0, 4)),
                hand_r=h.to("hand_r", fore, h.joints["claws_r"][1] - 6, 9), hand_l=h.to("hand_l", fore - 2, h.joints["claws_l"][1] + 12, 1.5 * h.chest), foot_r=h.to("foot_r", hind, h.joints["toes_r"][1] + 6, 8), foot_l=h.to("foot_l", hind - 3, h.joints["toes_l"][1] - 10, 1.7 * h.hip),
                heels=(26, 14, 24, 12), claws=(24, 14, 24, 14), limp=1.0)


def moved(h, pose, **by):
    """The same pose with some of its places moved by so much."""
    return replace(pose, **{name: tuple(np.add(getattr(pose, name), much)) if np.ndim(getattr(pose, name)) else getattr(pose, name) + much for name, much in by.items()})


def lying(h, t, whole=1.1):
    """It lies on its side and kicks, and cannot find the floor."""
    a, short = 2 * np.pi * t / whole, 2 * (1 - h.breast / 59)  # a short leg kicks further from its shoulder, or it would fold too far
    return moved(h, on_its_side(h), body=(np.sin(a), np.sin(a), 0.6 * np.sin(2 * a)), lean=(2 * np.sin(a) - 5 * np.sin(a + 0.4), 3 * np.sin(2 * a), 0), **spine(11 * h.breast / 59 * np.sin(a + 0.4)), neck=(4 * np.sin(a), 0, 9 * max(np.sin(a), 0)), head=(0, 0, 9 * max(np.sin(a - 0.4), 0)), jaw=6 * np.sin(2 * a),
                 hand_l=(8 * short + 5 * np.cos(a), -7 * short - 15 * np.sin(a), 3 * np.cos(a)), hand_r=(0, 9 * np.sin(a + 0.8), 0), foot_l=(4 * np.sin(a), 15 * np.sin(a + 0.5), 3 * np.cos(a)), foot_r=(0, -9 * np.sin(a + 1.2), 0))


def falling(h, t, whole=0.35):
    down = on_its_side(h)
    tips = replace(STAND, body=(-3, 3, -9 - h.sinks), lean=(0, -34, 8), **spine(-4, -6), neck=(-8, 6, 8), nape=(-4, 6, 8), head=(6, 10, 8), jaw=18, hand_l=(8, -10, 20), foot_l=(8, 4, 18), hand_r=(34, 6, 8), foot_r=(24, 4, 4), heels=(24, 8, 24, 8), limp=0.4)
    lands = moved(h, down, lean=(0, -5, 0), **spine(8), neck=(-8, 0, -3), jaw=8, hand_l=(-2, -8, 8), foot_l=(-2, 8, 8))
    return along([(0.0, STAND), (0.13, tips), (0.27, lands), (whole, lying(h, 0))], t)


def getting_up(h, t, whole=0.45):
    """It gathers its legs, rolls over them, and is up."""
    draws = moved(h, on_its_side(h), lean=(-5 * h.breast / 59, 26, 0), **spine(14 * h.breast / 59), body=(2, 0, 4), neck=(-8, 0, 12), head=(0, 0, 10), hand_l=(-8, -6, -6), hand_r=(-12, -16, 0), foot_l=(-8, 6, -6), foot_r=(-12, 10, 0), limp=-0.3)
    crouches = replace(STAND, body=(0, 2, -0.62 * h.breast + 6), lean=(-6, -8, 0), **spine(h.hollow + 24, 6, 6), neck=(-14, 0, 5), nape=(-8, 0, 5), jaw=9, blade_l=(0, 5), blade_r=(0, 5), hand_l=(4, -9, 0), hand_r=(-1, -16, 0), foot_l=(4, -4, 0), foot_r=(-3, -11, 0), claws=(18, 18, 18, 18))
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
    return replace(pose, body=place(pose.body), blade_l=pose.blade_r, blade_r=pose.blade_l, **{k: turn(getattr(pose, k)) for k in ("lean", "loin", "waist", "chest", "neck", "nape", "head")}, tail=tuple(turn(k) for k in pose.tail),
                   hand_l=place(pose.hand_r), hand_r=place(pose.hand_l), foot_l=place(pose.foot_r), foot_r=place(pose.foot_l), heels=(b, a, d, c), claws=(f, e, i, g))


def dead(h, y):
    """How a hound lies for good that sank down where it was: on its left side, the legs drawn back, the head on the floor. On its belly it would look as if it crouched."""
    return mirrored(moved(h, on_its_side(h), body=(0, y, 0), neck=(5, 0, -4), nape=(4, 0, -3), head=(0, 0, -2), jaw=-2, hand_l=(-3, 12, -0.8 * h.chest), hand_r=(4, 16, 0), foot_l=(4, 16, -h.hip), foot_r=(0, 4, 0)))


def on_its_belly(h):
    return Pose(body=(0, 2, 5 - h.breast), lean=(0, 5, 0), neck=(4, 0, 6), nape=(4, 0, 6), head=(0, 12, 6), jaw=6, hand_l=(9, -20, 0), hand_r=(-8, 9, 0), foot_l=(13, -14, 0), foot_r=(-12, -21, 0), claws=(4, 10, 6, 6), tail=((-10, 0, 10), (-10, 0, 14), (-4, 0, 14), (8, 0, 10)))


def goes_on(h, t, whole=1.3):
    """Killed as it runs: the forelegs give, it slides on breast and chin and the hips come after and turn it on its side; the legs stretch once more."""
    end = on_its_belly(h)
    stumbles = replace(STAND, body=(0, -4, -9 - h.sinks), lean=(8, 3, 0), **spine(16), neck=(-9, 0, 0), nape=(-6, 0, 0), jaw=14, hand_l=(2, 10, 0), hand_r=(-2, 14, 0), heels=(30, 34, 0, 0), foot_l=(2, 4, 0), foot_r=(-2, 9, 0), tail=((14, 0, 0),) * 4)
    slides = replace(end, body=(0, -6, 0.62 * end.body[2]), lean=(17, 3, 0), **spine(-8, -6), neck=(-16, 0, 4), nape=(-8, 0, 4), head=(-2, 6, 4), jaw=18, hand_l=(9, 2, 0), hand_r=(-8, 14, 0), foot_l=(6, 4, 0), foot_r=(-6, 10, 0), heels=(0, 20, 20, 26), tail=((18, 0, 0),) * 4)
    rests = dead(h, -8)
    lands = moved(h, rests, **spine(-16), neck=(-8, 0, 4), jaw=9, hand_r=(3, -8, 8), foot_r=(3, -10, 8))
    twitch = moved(h, rests, **spine(12), jaw=6, foot_r=(-4, 9, 2), hand_r=(-2, -6, 2))
    return along([(0.0, STAND), (0.15, stumbles), (0.36, slides), (0.66, lands), (0.84, twitch), (1.08, rests), (whole, rests)], t)


def thrown(h, t, whole=1.2):
    """The blow lifts it off its paws and throws it on its side; the upper legs run on for a moment and sink."""
    down = on_its_side(h)
    lifted = replace(STAND, body=(-2, 8, 13), lean=(9, -26, -6), **spine(-22, 24, -16), neck=(-16, 8, 8), nape=(-10, 8, 10), head=(8, 14, 12), jaw=20, hand_l=(8, -16, 24), hand_r=(4, -12, 14), foot_l=(8, 2, 10), foot_r=(4 + 28 * (1 - h.breast / 59), -3, 0), heels=(40, 40, 22, 14), limp=0.3, tail=((-16, 0, -10),) * 4)
    lands = moved(h, down, body=(0, 10, 2), lean=(4, -4, 0), **spine(-15 * h.breast / 59), neck=(-14, 0, -3), jaw=12, hand_l=(0, -14, 12), foot_l=(0, 12, 12))
    kicks = moved(h, down, body=(0, 10, 0), **spine(13), neck=(-6, 0, 6), jaw=8, hand_l=(4 + 16 * (1 - h.breast / 59), 8 - 16 * (1 - h.breast / 59), 2), foot_l=(4, -12, 2))
    rests = moved(h, down, body=(0, 10, 0), neck=(4, 0, -2), nape=(2, 0, -2), head=(0, 0, -2), jaw=2, hand_l=(5 + 16 * (1 - h.breast / 59), -8, -1.0 * h.chest), foot_l=(5, 4, -1.1 * h.hip))
    return along([(0.0, STAND), (0.16, lifted), (0.38, lands), (0.58, kicks), (0.92, rests), (whole, rests)], t)


def burns_out(h, t, whole=1.6):
    """It lifts its head and howls without a sound while the fire goes out from the hips to the mouth; then the hind legs give, then the forelegs, and it falls on its side."""
    end, rests = on_its_belly(h), dead(h, 4)
    howls = replace(STAND, body=(0, 6, -3), lean=(-3, 0, 0), **spine(-16), blade_l=(-2, 4), blade_r=(-2, 4), neck=(-24, 0, 4), nape=(-17, 0, 4), head=(-6, 6, 4), jaw=20, tail=((-12, 0, 0),) * 4)
    howls = carried(h.joints, howls, -7 - 0.5 * h.sinks, -1)
    sits = replace(howls, body=(0, 7, 0.55 * end.body[2]), lean=(-0.33 * h.breast - 6, 3, 0), **spine(h.hollow + 22, 4), neck=(-12, 0, 8), nape=(-8, 0, 8), foot_l=(9, -12, 0), foot_r=(-8, -16, 0), jaw=14, hand_l=(1, 1, 0), hand_r=(-1, 4, 0))
    drops = moved(h, rests, **spine(-14), neck=(-6, 0, 3), jaw=5, hand_r=(2, -4, 6), foot_r=(2, -4, 6))
    return along([(0.0, STAND), (0.34, howls), (0.60, moved(h, howls, neck=(-2, 0, -6), head=(0, -8, 0))), (0.92, sits), (1.24, drops), (1.42, rests), (whole, rests)], t)


#: Name: the movement, how long it is, whether it goes round, how many pictures a second it needs.
CLIPS = {
    "Wait": (waiting, 3.2, True, 30),
    "Run": (running, RUN, True, 60),
    "Prowl": (prowling, 2 * PROWL, True, 60),
    "Notices": (noticing, NOTICES, False, 60),
    "Afraid": (afraid, 0.36, True, 60),
    "Bite_Left": (biting(1), 0.90, False, 60),
    "Bite_Right": (biting(-1), 0.90, False, 60),
    "Rush_WindUp": (winding_up, WIND_UP, False, 60),
    "Rush": (rushing, RUSH, True, 60),
    "Rush_End": (braking, 0.60, False, 60),
    **{f"Struck_{way.title()}": (struck(way), 0.33, False, 60) for way in ("back", "left", "right")},
    "Struck_Front": (struck_in_the_face, 0.33, False, 60),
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
