"""Every movement of the Imp, worked out in numbers: no clip and no bone of an art pack.

HOW A MOVEMENT IS MADE. A `Pose` says where the hips are, how the back bends, and where the hands and the feet STAND. `solve` finds the arms and
legs that reach there, so a hand that stands does not slide. A movement is a function from the time to a Pose; `CLIPS` names them all.

THE HEAVY ARM is the right one in here. Five of the ten imps have it on the left: for them `turned_over` exchanges the sides of the whole pose.
It is dragged, thrown and leaned on; the light one is quick. The head leads and the body follows.
"""

from __future__ import annotations

from dataclasses import dataclass, field

import numpy as np
from imp_shapes import BONES, JOINTS, parent
from moving import ease, limb, stepping, swell, through, turned

#: What the enemy runs, and what the player's own runs, in cm a second.
RUN_SPEED, TROT_SPEED = 650.0, 440.0
SIDES = (("l", 1), ("r", -1))
#: How far below its wrist the lowest claw lies when a hand is turned by so many degrees, measured on the ten bodies: the heavy hand and the light one.
TILTS = np.arange(-90, 121, 15)
HEAVY_DEEP = np.array((4, 5, 6, 10, 17, 23, 27, 30, 31, 30, 27, 23, 18, 11, 7.0))
LIGHT_DEEP = np.array((3, 3, 4, 6, 11, 15, 18, 19, 20, 19, 17, 15, 11, 7, 4.0))
#: How high the joint of the toes lies when the foot stands.
TOES = 4.0
#: How the neck is held against the way it was built, in degrees: up and forward.
NECK = -38.0
#: Which way the elbows and the knees point: outward and back, and forward.
BENDS = {f"{upper}_{s}": np.array((x * out, along, up)) for s, x in SIDES for upper, out, along, up in (("upperarm", 0.85, 0.75, 0.25), ("thigh", 0.55, -1.0, 0.25))}


@dataclass
class Pose:
    """How the creature stands at one moment. Every angle is in degrees and is added to the stand it was built in."""

    #: The middle of the hips, and how they lean; then how much the back bends on from there, and how the head is turned against the back: pitch, roll, yaw.
    body: tuple = (0.0, 18.0, 46.0)
    lean: tuple = (36.0, 0.0, 0.0)
    back: tuple = (10.0, 0.0, 0.0)
    head: tuple = (-26.0, 0.0, 0.0)
    jaw: float = 6.0
    #: Where the wrist is over the floor and how high the lowest claw is above it; where the toes are and how high.
    hand_l: tuple = (25.0, -30.0, 0.0)
    hand_r: tuple = (-31.0, -36.0, 0.0)
    foot_l: tuple = (17.0, 4.0, 0.0)
    foot_r: tuple = (-17.0, 17.0, 0.0)
    #: How the hands, light and heavy, and the feet, left and right, are turned: below nought the claws come up forward, above it the heel comes up.
    hands: tuple = (-52.0, -56.0)
    rolls: tuple = (0.0, 0.0)
    feet: tuple = (0.0, 8.0)
    #: How far the claws close, light and heavy.
    claws: tuple = (0.0, 0.0)
    #: Which way the elbow and the knee point, where that is not `BENDS`.
    more: dict = field(default_factory=dict)


FIELDS = tuple(name for name in Pose.__dataclass_fields__ if name != "more")
WIDTHS = [np.size(getattr(Pose(), name)) for name in FIELDS]


def as_row(pose):
    """A pose as one row of numbers, the four elbows and knees last."""
    return np.concatenate([np.atleast_1d(np.asarray(getattr(pose, name), float)) for name in FIELDS] + [np.asarray(pose.more.get(name, BENDS[name]), float) for name in BENDS])


def from_row(row):
    out, at = {}, 0
    for name, wide in zip(FIELDS, WIDTHS, strict=True):
        out[name] = tuple(row[at : at + wide]) if wide > 1 else float(row[at])
        at += wide
    return Pose(**out, more={name: row[at + 3 * k : at + 3 * k + 3] for k, name in enumerate(BENDS)})


def changed(pose, **new):
    """The same pose with some of it said anew."""
    return Pose(**{name: new.get(name, getattr(pose, name)) for name in Pose.__dataclass_fields__})


def along(keys, t):
    """Through poses at set times: [(time, pose), ...]."""
    return from_row(through([k[0] for k in keys], [as_row(k[1]) for k in keys], t))


def deep(tilt, heavy):
    return float(np.interp(tilt, TILTS, HEAVY_DEEP if heavy else LIGHT_DEEP))


def solve(pose: Pose):
    """The place and the turn of every bone: name to (3x3, place)."""
    turn, place = {"root": np.eye(3)}, {"root": np.zeros(3)}

    def hang(name, own):
        above = parent(name)
        turn[name] = turn[above] @ own
        place[name] = place[above] + turn[above] @ (JOINTS[name] - JOINTS[above])

    turn["pelvis"], place["pelvis"] = turned(*pose.lean), np.asarray(pose.body, float)
    for name in ("spine_1", "spine_2", "spine_3"):
        hang(name, turned(*(np.asarray(pose.back, float) / 3)))
    # THE HEAD IS CARRIED FORWARD: the neck was built hanging, so it is held up by itself whatever the back does, and the face looks ahead.
    looks = np.asarray(pose.lean, float) + pose.back + pose.head
    for name, own in (("neck", (NECK + 0.5 * looks[0], 0.5 * looks[1], 0.6 * looks[2])), ("head", (looks[0] - 10, looks[1], looks[2]))):
        hang(name, np.eye(3))
        turn[name] = turned(*own)
    hang("jaw", turned(pose.jaw, 0, 0))
    way_round = turned(0, 0, pose.lean[2])
    for n, (s, x) in enumerate(SIDES):
        hand = turned(0, 0, pose.lean[2] * 0.6) @ turned(pose.hands[n], 0, 0) @ turned(0, pose.rolls[n], 0)
        goal = np.array(getattr(pose, f"hand_{s}"), float)
        goal[2] += deep(pose.hands[n], s == "r")
        # THE SHOULDER GOES A LITTLE to where the hand reaches.
        hang(f"collar_{s}", np.eye(3))
        shoulder = place[f"collar_{s}"] + turn[f"collar_{s}"] @ (JOINTS[f"upperarm_{s}"] - JOINTS[f"collar_{s}"])
        gives = np.clip((goal[1] - shoulder[1]) * 0.30, -20, 14)
        lifts = np.clip((goal[2] - shoulder[2]) * 0.35 + 6, 0, 22)
        turn[f"collar_{s}"] = turned(0, 0, x * gives) @ turned(0, -x * lifts, 0) @ turn[f"collar_{s}"]
        foot = way_round @ turned(pose.feet[n], 0, 0)
        toes = np.array(getattr(pose, f"foot_{s}"), float) + (0, 0, TOES)
        for upper, lower, end, there in (("upperarm", "forearm", "hand", goal), ("thigh", "calf", "foot", toes - foot @ (JOINTS[f"toes_{s}"] - JOINTS[f"foot_{s}"]))):
            u, w, e = f"{upper}_{s}", f"{lower}_{s}", f"{end}_{s}"
            hang(u, np.eye(3))
            turn[u], turn[w] = limb(place[u], there, JOINTS[w] - JOINTS[u], JOINTS[e] - JOINTS[w], way_round @ np.asarray(pose.more.get(u, BENDS[u]), float))
            place[w] = place[u] + turn[u] @ (JOINTS[w] - JOINTS[u])
            place[e] = place[w] + turn[w] @ (JOINTS[e] - JOINTS[w])
        turn[f"hand_{s}"], turn[f"foot_{s}"] = hand, foot
        for name, much in (("claws", 1.0), ("thumb", 0.7)):
            hang(f"{name}_{s}", turned(much * pose.claws[n], 0, 0))
        hang(f"toes_{s}", turned(-min(pose.feet[n], 45) if pose.feet[n] > 0 else 0, 0, 0))
    return {name: (turn[name], place[name]) for name in BONES}


#: Left and right exchanged is a mirror at the middle: the turn of a bone is mirrored with it.
MIRROR = np.diag((-1.0, 1.0, 1.0))


def turned_over(bones):
    """The same moment for an imp whose heavy arm is the left one."""
    other = {"_l": "_r", "_r": "_l"}
    out = {}
    for name, (turn, place) in bones.items():
        out[name[:-2] + other[name[-2:]] if name[-2:] in other else name] = (MIRROR @ turn @ MIRROR, MIRROR @ place)
    return {name: out[name] for name in BONES}


def moved(corners, share, bones):
    """Where the corners go in a pose, as the game works it out: each bone moves them, and what they get is the mean by their shares."""
    out = np.zeros_like(corners)
    for k, name in enumerate(BONES):
        mine = np.flatnonzero(share[:, k])
        if len(mine):
            turn, place = bones[name]
            out[mine] += share[mine, k][:, None] * ((corners[mine] - JOINTS[name]) @ turn.T + place)
    return out


# the movements ----------------------------------------------------------------------------------------------------------

STAND = Pose()
BOUND, TROT = 0.42, 0.46
#: When in a bound each limb lands, how far it is carried along the floor, over which place, and how high it is thrown: the heavy hand first, the light
#: one after it, then both hind feet nearly together, ahead of where the hands stood.
RUNS = {"hand_r": (0.00, 74.0, (-27.0, -30.0), 20.0), "hand_l": (0.13, 58.0, (23.0, -28.0), 20.0), "foot_r": (0.44, 70.0, (-18.0, 11.0), 8.0), "foot_l": (0.52, 74.0, (20.0, 8.0), 11.0)}


#: In a bound the elbows and knees point further outward, because the limbs swing past where they point otherwise.
OUTWARD = {f"{upper}_{s}": np.array((x * out, along, up)) for s, x in SIDES for upper, out, along, up in (("upperarm", 1.0, 0.25, 0.65), ("thigh", 0.8, -0.8, 0.5))}


def run(t):
    """A bound on all fours: caught by the heavy hand, the hind legs swing through under the body and throw it forward; for a moment nothing touches the floor."""
    share = t / BOUND % 1.0
    at, up = {}, {}
    for name, (lands, reach, under, high) in RUNS.items():
        at[name], up[name] = stepping(share, lands, reach, under, high, RUN_SPEED * BOUND)
    a = 2 * np.pi * share
    # LONG in the leap (0.90), drawn together when the hind feet land (0.47).
    long = np.cos(a - 2 * np.pi * 0.90)
    tips = np.sin(a - 2 * np.pi * 0.85)  # nose down while the hands stand, up while the feet push
    side = np.sin(a + 0.9)
    lean = 47 + 12 * tips
    back = 14 - 24 * long
    return Pose(body=(1.8 * side, 13 - 2 * long, 46 + 5.5 * np.cos(a - 2 * np.pi * 0.86) + 2 * np.cos(2 * a - 1.0)), lean=(lean, -7 * side, 4 * side), back=(back, -3 * side, -5 * side),
                head=(-0.86 * (lean + back) + 14 + 5 * np.sin(a - 1.4), 5 * side, 3 * side), jaw=9 + 7 * np.sin(a - 0.6),
                hand_l=tuple(at["hand_l"]), hand_r=tuple(at["hand_r"]), foot_l=tuple(at["foot_l"]), foot_r=tuple(at["foot_r"]),
                hands=(-48 + 88 * up["hand_l"], -52 + 82 * up["hand_r"]), claws=(38 * up["hand_l"], 30 * up["hand_r"]),
                feet=tuple(pushes(share, *RUNS[name][:2]) for name in ("foot_l", "foot_r")), more=OUTWARD)


def pushes(share, lands, reach):
    """The heel comes up while a standing foot is left behind, and stays up through the throw."""
    down = reach / (RUN_SPEED * BOUND)
    p = (share - lands) % 1.0
    if p < down:
        return 6 + 54 * float(ease((p / down - 0.35) / 0.65))
    q = (p - down) / (1 - down)
    return 60 * float(1 - ease(q / 0.62)) + 6 * float(ease(q / 0.62))


def swipe_light(t, blow=0.242):
    """A quick rake with the light hand from outside to inside; the body stays low and hangs on the heavy arm."""
    drawn = changed(STAND, body=(-5, 22, 44), lean=(32, -7, 15), back=(8, -5, 16), head=(-24, 0, -26), jaw=12, hand_l=(60, -12, 42), hands=(-10, -56), rolls=(-62, 0), claws=(-22, 0), feet=(0, 14))
    hits = changed(STAND, body=(-2, 8, 41), lean=(42, 7, -13), back=(12, 6, -18), head=(-30, -4, 22), jaw=26, hand_l=(16, -84, 34), hands=(-62, -56), rolls=(40, 0), claws=(16, 0), feet=(26, 20))
    after = changed(STAND, body=(-3, 6, 39), lean=(45, 9, -19), back=(12, 7, -22), head=(-30, -6, 30), jaw=18, hand_l=(-30, -60, 22), hands=(-34, -56), rolls=(66, 0), claws=(42, 0), feet=(32, 20))
    back = changed(STAND, body=(-2, 12, 42), lean=(38, 4, -8), head=(-26, 0, 12), jaw=10, hand_l=(4, -44, 12), hands=(-20, -56), rolls=(20, 0), claws=(24, 0), feet=(10, 12))
    return along([(0.0, STAND), (blow - 0.095, drawn), (blow, hits), (blow + 0.075, after), (blow + 0.26, back), (0.8, STAND)], t)


def swipe_heavy(t, blow=0.276):
    """The heavy arm is thrown over the shoulder and comes down; its weight pulls the body half a step after it."""
    drawn = changed(STAND, body=(3, 24, 52), lean=(2, 9, -16), back=(-14, 8, -20), head=(6, -8, 26), jaw=20, hand_r=(-38, 8, 92), hands=(-52, -122), rolls=(0, -10), claws=(0, -18),
                    hand_l=(34, -26, 36), foot_l=(18, 0, 0), foot_r=(-17, 22, 0), feet=(0, 16), more={"upperarm_r": np.array((-0.9, 0.2, 0.7))})
    comes = changed(STAND, body=(0, 8, 54), lean=(26, 0, 0), back=(4, 0, 0), head=(-18, 0, 4), jaw=30, hand_r=(-26, -62, 66), hands=(-52, -78), claws=(0, -8), hand_l=(32, -36, 26), foot_r=(-17, 22, 0), feet=(14, 44),
                    more={"upperarm_r": np.array((-1.0, 0.3, 0.5))})
    hits = changed(STAND, body=(-2, -4, 41), lean=(56, -8, 8), back=(24, -6, 10), head=(-46, 4, -8), jaw=30, hand_r=(-14, -86, 0), hands=(-52, -30), claws=(0, 16), hand_l=(30, -34, 0), foot_r=(-17, 22, 0), feet=(30, 58))
    sinks = changed(hits, body=(-2, -8, 35), lean=(60, -10, 8), head=(-50, 4, -10), jaw=16, claws=(0, 30), foot_r=(-18, 2, 6), feet=(34, 40))
    drags = changed(STAND, body=(0, 6, 42), lean=(42, -4, 4), head=(-30, 0, 0), hand_r=(-24, -58, 0), hands=(-52, -44), claws=(0, 24), foot_r=(-17, 4, 0), feet=(16, 10))
    return along([(0.0, STAND), (blow - 0.115, drawn), (blow - 0.045, comes), (blow, hits), (blow + 0.07, sinks), (blow + 0.29, drags), (0.8, STAND)], t)


def swipe_both(t, blow=0.308):
    """A short jump on the spot and both hands down on what stands there, the jaw open; it lands on them."""
    low = changed(STAND, body=(0, 24, 34), lean=(30, 0, 0), back=(20, 0, 0), head=(-30, 0, 0), jaw=8, hand_l=(27, -26, 0), feet=(20, 24))
    up = changed(STAND, body=(0, 12, 76), lean=(-4, 4, 0), back=(-18, 0, 0), head=(2, 0, 0), jaw=30, hand_l=(34, -12, 122), hand_r=(-38, -6, 112), hands=(-120, -122), claws=(-20, -18), foot_l=(17, 10, 20), foot_r=(-17, 24, 15),
                 feet=(62, 66), more={"upperarm_l": np.array((0.9, 0.1, 0.7)), "upperarm_r": np.array((-0.9, 0.1, 0.7))})
    hits = changed(STAND, body=(0, 2, 52), lean=(54, -5, 0), back=(26, 0, 0), head=(-52, 0, 0), jaw=34, hand_l=(18, -82, 0), hand_r=(-17, -88, 0), hands=(-30, -30), claws=(18, 16), foot_l=(18, 6, 8), foot_r=(-17, 26, 14), feet=(44, 56))
    sinks = changed(hits, body=(0, -2, 38), lean=(60, -7, 0), jaw=20, hand_l=(18, -80, 0), claws=(34, 30), foot_l=(18, 2, 0), foot_r=(-17, 14, 0), feet=(14, 28))
    drags = changed(STAND, body=(0, 8, 41), lean=(44, 0, 0), head=(-32, 0, 0), jaw=8, hand_l=(22, -52, 0), hand_r=(-24, -58, 0), claws=(16, 20), foot_l=(18, 2, 0), foot_r=(-17, 14, 0))
    return along([(0.0, STAND), (0.085, low), (blow - 0.095, up), (blow, hits), (blow + 0.08, sinks), (blow + 0.29, drags), (0.8, STAND)], t)


def climbing(t, whole=0.9):
    """The light claws grip the edge, the heavy hand slams down beside them, the head comes up between, it hauls itself out and shakes once."""
    under = changed(STAND, body=(0, 26, -74), lean=(6, 0, 0), back=(0, 0, 0), head=(0, 0, 0), hand_l=(18, -4, -34), hand_r=(-22, 0, -44), hands=(-60, -60), foot_l=(12, 22, -128), foot_r=(-12, 26, -128), feet=(40, 40), jaw=4)
    light = changed(under, hand_l=(24, -38, 0), hands=(-34, -70), claws=(18, 0), body=(5, 22, -62), lean=(8, 10, 0))
    lifted = changed(light, hand_r=(-30, -20, 44), hands=(-34, -100), body=(5, 20, -52), lean=(8, 12, 0), head=(-12, 0, 0))
    heavy = changed(light, hand_r=(-32, -46, 0), hands=(-34, -44), claws=(22, 10), body=(0, 16, -40), lean=(18, -4, 0), head=(-24, 0, 8), jaw=16)
    hauls = changed(heavy, body=(-2, 2, 10), lean=(48, -8, 6), back=(18, 0, 0), head=(-52, 6, 0), jaw=32, claws=(28, 22), foot_l=(17, 14, -44), foot_r=(-14, 26, -58), feet=(30, 40))
    over = changed(STAND, body=(0, -4, 40), lean=(44, 6, -4), head=(-34, 0, 0), jaw=20, hand_l=(24, -46, 0), hand_r=(-32, -46, 0), foot_l=(19, -8, 0), foot_r=(-16, 14, 14), feet=(8, 52), claws=(8, 8))
    end = changed(STAND, body=(0, -2, 45), hand_l=(25, -46, 0), hand_r=(-31, -50, 0), foot_l=(17, -12, 0), foot_r=(-17, 1, 0))
    pose = along([(0.0, under), (0.10, light), (0.20, lifted), (0.28, heavy), (0.48, hauls), (0.64, over), (whole, end)], t)
    # IT SHAKES ONCE: from the head down the back, and earth falls off it.
    shakes = swell(t, (0.60, 0.68), 0.76, whole) * np.sin(2 * np.pi * (t - 0.60) / 0.13)
    late = swell(t, (0.62, 0.70), 0.78, whole) * np.sin(2 * np.pi * (t - 0.635) / 0.13)
    return changed(pose, head=(pose.head[0], pose.head[1] + 15 * shakes, pose.head[2] + 12 * shakes), back=(pose.back[0], pose.back[1] + 9 * late, pose.back[2] - 5 * late))


#: Every movement: what makes it, how long it is in seconds, whether it goes round, and pictures a second.
CLIPS = {
    "Run": (run, BOUND, True, 60),
    "Swipe_1": (swipe_light, 0.8, False, 60),
    "Swipe_2": (swipe_heavy, 0.8, False, 60),
    "Swipe_3": (swipe_both, 0.8, False, 60),
    "Climb": (climbing, 0.9, False, 60),
}
