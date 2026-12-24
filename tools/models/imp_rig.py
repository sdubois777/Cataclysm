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
    #: How far the tail's three bones are raised, and how far they are swung to the left: against straight behind the hips.
    tail: tuple = (0.0, 0.0, 0.0, 0.0, 0.0, 0.0)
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


#: The tail's bones, where each ends (the last at the longest tail's tip), and how high that end lies on the floor.
TAIL = ("tail_1", "tail_2", "tail_3")
TAIL_ENDS = (JOINTS["tail_2"], JOINTS["tail_3"], np.array((-2.0, 68.0, 15.0)))
LIES = (4.5, 3.5, 2.5)


def kept_up(start, turn, bone, lies):
    """The turn, raised just so far that the bone's end is not under the floor."""
    way = turn @ bone
    long, flat = np.linalg.norm(way), np.hypot(*way[:2])
    least = np.clip((lies - start[2]) / long, -0.98, 0.98)
    if way[2] / long >= least or flat < 1e-6:
        return turn
    more = np.arcsin(least) - np.arctan2(way[2], flat)
    x, y, z = np.array((way[1], -way[0], 0.0)) / flat
    cross = np.array(((0, -z, y), (z, 0, -x), (-y, x, 0)))
    return (np.eye(3) + np.sin(more) * cross + (1 - np.cos(more)) * cross @ cross) @ turn


#: How much later than the hips each bone of the tail moves, in seconds.
LATER = (0.035, 0.075, 0.125)


def dragged(movement, whole, repeats):
    """The same movement with the tail behind it: each bone still points where the hips were a little earlier."""

    def before(t):
        return movement(t % whole if repeats else max(t, 0.0))

    def at(t):
        pose = before(t)
        tail = np.array(pose.tail, float)
        for k, late in enumerate(LATER):
            old = before(t - late)
            tail[k] += 2.2 * np.clip(old.body[2] - pose.body[2], -14, 14)
            tail[3 + k] += 1.3 * (old.lean[2] - pose.lean[2]) + 2.0 * np.clip(old.body[0] - pose.body[0], -14, 14) * (1 if k else 0.5)
        return changed(pose, tail=tuple(tail))

    return at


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
    # THE TAIL hangs behind the hips by its own weight and lies on the floor where it reaches it.
    for k, name in enumerate(TAIL):
        hang(name, np.eye(3))
        own = turned(0, 0, pose.lean[2] + pose.tail[3 + k]) @ turned(0.5 * float(np.clip(pose.lean[0], -10, 60)) + pose.tail[k], 0, 0) @ turned(0, 0.4 * pose.lean[1], 0)
        turn[name] = kept_up(place[name], own, TAIL_ENDS[k] - JOINTS[name], LIES[k])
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
    long = np.cos(a - 2 * np.pi * 0.92)
    # THE HEAD STAYS CALM (11 cm up and down, it was 31): the trunk tips a little earlier, so that it lifts the chest while the back's bend lowers it.
    tips = np.sin(a - 2 * np.pi * 0.725)
    side = np.sin(a + 0.9)
    lean = 47 + 13.3 * tips
    back = 14 - 22.6 * long
    return Pose(body=(1.8 * side, 13 - 2 * long, 46 + 4.5 * np.cos(a - 2 * np.pi * 0.90) + 1.9 * np.cos(2 * a - 1.0)), lean=(lean, -7 * side, 5 * side), back=(back, -3 * side, -7 * side),
                head=(-0.86 * (lean + back) + 14 + 5 * np.sin(a - 1.4), 5 * side, 3 * side), jaw=9 + 7 * np.sin(a - 0.6),
                hand_l=tuple(at["hand_l"]), hand_r=tuple(at["hand_r"]), foot_l=tuple(at["foot_l"]), foot_r=tuple(at["foot_r"]),
                hands=(-48 + 88 * up["hand_l"], -52 + 82 * up["hand_r"]), claws=(38 * up["hand_l"], 30 * up["hand_r"]),
                feet=tuple(pushes(share, *RUNS[name][:2]) for name in ("foot_l", "foot_r")), more=OUTWARD)


def pushes(share, lands, reach, distance=RUN_SPEED * BOUND):
    """The heel comes up while a standing foot is left behind, and stays up through the throw."""
    down = reach / distance
    p = (share - lands) % 1.0
    if p < down:
        return 6 + 54 * float(ease((p / down - 0.35) / 0.65))
    q = (p - down) / (1 - down)
    return 60 * float(1 - ease(q / 0.62)) + 6 * float(ease(q / 0.62))


def swipe_light(t, blow=0.242):
    """A rake with the light hand in one wide bow: it is drawn far out beside the body, the whole back and the shoulder turn with it, and it ends past the target
    on the other side. The body hangs on the heavy arm."""
    out, over = np.array((1.0, 0.2, 0.4)), np.array((0.7, 0.4, 0.9))
    drawn = changed(STAND, body=(-6, 24, 46), lean=(24, -12, 26), back=(4, -8, 34), head=(-18, 4, -50), jaw=16, hand_l=(72, 6, 62), hands=(-10, -56), rolls=(-70, 0), claws=(-30, 0), foot_l=(18, 2, 0), feet=(0, 18), more={"upperarm_l": out})
    comes = changed(STAND, body=(-4, 14, 44), lean=(33, -4, 8), back=(8, -2, 8), head=(-24, 2, -14), jaw=28, hand_l=(66, -50, 56), hands=(-40, -56), rolls=(-20, 0), claws=(-24, 0), feet=(14, 24), more={"upperarm_l": over})
    hits = changed(STAND, body=(-2, 2, 42), lean=(41, 7, -16), back=(12, 6, -24), head=(-30, -4, 32), jaw=32, hand_l=(20, -96, 42), hands=(-60, -56), rolls=(34, 0), claws=(4, 0), feet=(34, 30), more={"upperarm_l": over})
    after = changed(STAND, body=(-4, 2, 38), lean=(44, 13, -28), back=(12, 10, -36), head=(-30, -8, 52), jaw=22, hand_l=(-52, -72, 26), hands=(-34, -56), rolls=(72, 0), claws=(44, 0), feet=(40, 26), more={"upperarm_l": over})
    back = changed(STAND, body=(-2, 11, 42), lean=(38, 5, -9), back=(10, 3, -10), head=(-26, 0, 14), jaw=10, hand_l=(4, -46, 14), hands=(-20, -56), rolls=(20, 0), claws=(24, 0), feet=(12, 12))
    return along([(0.0, STAND), (blow - 0.090, drawn), (blow - 0.040, comes), (blow, hits), (blow + 0.080, after), (blow + 0.28, back), (0.8, STAND)], t)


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


def waiting(t, whole=2.6):
    """On three limbs, breathing fast and shallow; the head jerks to one side, holds, jerks back; the light hand scratches the floor once."""
    a = 2 * np.pi * t / whole
    breath = np.sin(6 * a)
    jerk = swell(t, (0.55, 0.62), 1.22, 1.30) - 0.75 * swell(t, (1.62, 1.68), 1.96, 2.10)
    lifted = swell(t, (0.95, 1.12), 1.62, 1.86)
    scratch = swell(t, (1.10, 1.16), 1.55, 1.70) * np.sin(2 * np.pi * (t - 1.12) / 0.17)
    return changed(STAND, body=(-2.5 * lifted + 0.8 * np.sin(a), 18, 46 + 0.7 * breath), lean=(36 + 0.8 * breath, -3 * lifted + 1.5 * np.sin(a), 0), back=(10 + 1.8 * breath, 0, 3 * jerk),
                   head=(-26 - 2 * breath - 5 * abs(jerk), 12 * jerk, 40 * jerk), jaw=6 + 4 * breath + 5 * abs(jerk), hand_l=(25 - 2 * lifted, -30 - 7 * lifted + 6 * scratch, 1.5 * lifted * (1 + scratch)),
                   hands=(-52 + 26 * lifted + 9 * scratch, -56), claws=(14 * lifted, 0))


#: On two legs: when each foot lands, how far it is carried and over which place.
STEPS = {"foot_r": (0.0, 70.0, (-14.0, 4.0), 13.0), "foot_l": (0.5, 74.0, (15.0, 3.0), 17.0)}


def trot(t):
    """The player's own: on its hind legs, bent low, the heavy hand dragged behind, the light one held before the chest."""
    share, at, up = t / TROT % 1.0, {}, {}
    for name, (lands, reach, under, high) in STEPS.items():
        at[name], up[name] = stepping(share, lands, reach, under, high, TROT_SPEED * TROT)
    a = 2 * np.pi * share
    bob = np.cos(2 * a - 2 * np.pi * 0.42)
    return Pose(body=(-2.5 * np.cos(a - 1.0), 12, 47 + 2.6 * bob), lean=(20 + 2 * bob, -6 * np.cos(a - 1.0) - 3, 9 * np.sin(a + 0.6)), back=(20 - 3 * bob, 3 * np.cos(a - 1.0), -15 * np.sin(a + 0.6) - 6),
                head=(-34, 3 * np.cos(a), 6 * np.sin(a + 0.6) + 6), jaw=8 + 3 * bob, hand_r=(-36 - 2 * np.sin(a), 26 + 6 * np.sin(a + 0.6), 0.4 + 1.2 * float(ease(np.sin(2 * a)))), hands=(-8 + 14 * np.sin(a), 62 + 6 * np.sin(a)),
                hand_l=(24, -34 + 9 * np.sin(a + 0.6), 26 + 3 * bob), claws=(22, 12), foot_l=tuple(at["foot_l"]), foot_r=tuple(at["foot_r"]),
                feet=tuple(pushes(share, *STEPS[name][:2], TROT_SPEED * TROT) for name in ("foot_l", "foot_r")), more=OUTWARD | {"upperarm_r": np.array((-0.9, 0.7, 0.4))})


def afraid(t):
    """The same bound pressed low, the head turned back over the shoulder, the jaw open."""
    pose = run(t)
    a = 2 * np.pi * t / BOUND
    return changed(pose, body=(pose.body[0], pose.body[1], pose.body[2] - 3), lean=(pose.lean[0] + 4, pose.lean[1], pose.lean[2]), head=(pose.head[0] - 6, pose.head[1] + 14, 68 + 9 * np.sin(a)), jaw=24 + 5 * np.sin(a))


def struck(way, whole=0.33):
    """The struck side is thrown away from the blow, the head last; the hands and feet stay where they stand."""
    dx, dy, pitch, roll, yaw = {"front": (0, 11, -20, 0, 0), "back": (0, -10, 14, 0, 0), "left": (-10, 2, -2, -17, -12), "right": (9, 2, -2, 15, 12)}[way]

    def at(t):
        gone = swell(t, (0.0, 0.06), 0.08, whole)
        head = swell(t, (0.02, 0.11), 0.12, whole)
        return changed(STAND, body=(dx * gone, 18 + dy * gone, 46 - 4 * gone), lean=(36 + pitch * gone, roll * gone, 0.5 * yaw * gone), back=(10 + 0.4 * pitch * gone, 0.4 * roll * gone, 0.5 * yaw * gone),
                       head=(-26 - 1.4 * pitch * gone + 1.5 * pitch * head, -1.4 * roll * gone + 2.4 * roll * head, -yaw * gone + 3.2 * yaw * head), jaw=6 + 20 * head,
                       # WHERE THE BODY IS THROWN BACK, a hand is torn from the floor with it.
                       **{name: (stood[0] + 0.7 * dx * gone, stood[1] + (1.1 * dy if way == "front" else 0) * gone, lifts * gone) for name, stood, lifts in (("hand_l", STAND.hand_l, 9 * (way in ("front", "left"))), ("hand_r", STAND.hand_r, 7 * (way in ("front", "right"))))})

    return at


KNEELS = Pose(body=(4, 20, 32), lean=(30, 6, -6), back=(22, 4, 0), head=(6, 0, 0), jaw=16, hand_l=(36, 6, 1), hand_r=(-30, -30, 8), foot_l=(15, 47, 4.5), foot_r=(-19, -4, 0), hands=(35, -22), claws=(16, 48), feet=(72, 0),
              more={"thigh_l": np.array((0.45, -0.7, -1.0))})


def stunned(t, whole=1.4):
    """On one knee, on the side of the light arm; the heavy fist props it up, the head hangs and swings slowly."""
    a = 2 * np.pi * t / whole
    return changed(KNEELS, body=(4 + 2.5 * np.sin(a), 20 + np.cos(a), 32 + 0.8 * np.cos(2 * a)), lean=(30, 6 + 4 * np.sin(a), -6), back=(22 + 2 * np.cos(a), 4, 3 * np.sin(a)), head=(6 + 5 * np.cos(2 * a), 14 * np.sin(a - 0.6), 16 * np.sin(a - 0.5)),
                   jaw=16 + 4 * np.sin(a), hand_l=(36, 6 + 3 * np.sin(a), 1))


def to_its_knee(t, whole=0.25):
    return along([(0.0, STAND), (0.12, changed(KNEELS, body=(2, 18, 40), lean=(18, 10, -4), head=(-20, 14, 20), foot_l=(17, 26, 4), more={"thigh_l": np.array((0.55, -0.9, -0.3))})), (whole, stunned(0.0))], t)


#: On its back: the elbows point outward, the knees up.
BACK_BENDS = {"upperarm_l": np.array((1.0, 0.2, 0.1)), "upperarm_r": np.array((-1.0, -0.2, 0.3)), "thigh_l": np.array((1.0, 0.5, 0.7)), "thigh_r": np.array((-1.0, 0.5, 0.7))}
ON_ITS_BACK = Pose(body=(0, 14, 20), lean=(-112, 4, 6), back=(-2, 0, 0), head=(46, 0, -14), jaw=20, tail=(0, 0, 0, 118, 132, 150), hand_l=(44, 30, 44), hand_r=(-62, 62, 0), hands=(60, 104), foot_l=(22, -22, 34), foot_r=(-20, -30, 22), feet=(-50, -40), claws=(24, 10), more=BACK_BENDS)


def lying(t, whole=1.2):
    """On its back: the light limbs kick, the heavy arm lies flat and holds it down."""
    a = 2 * np.pi * t / whole
    p = ON_ITS_BACK
    return changed(p, body=(1.2 * np.sin(2 * a), 14, 20 + 0.8 * np.sin(4 * a)), lean=(-112 + 3 * np.sin(2 * a), 4 + 6 * np.sin(2 * a), 6 + 3 * np.sin(a)), head=(46 + 9 * np.sin(2 * a), 8 * np.sin(a), -14 + 12 * np.sin(2 * a + 1)), jaw=20 + 8 * np.sin(4 * a),
                   hand_l=(42 + 9 * np.cos(2 * a), 28 + 15 * np.sin(2 * a), 46 + 12 * np.sin(2 * a + 1)), hands=(60 + 30 * np.sin(2 * a), 104), claws=(24 + 16 * np.sin(4 * a), 10 + 8 * np.sin(2 * a)),
                   foot_l=(22, -24 + 11 * np.sin(4 * a), 34 + 10 * np.cos(4 * a)), foot_r=(-20, -30 + 10 * np.sin(2 * a + 2), 24 + 9 * np.cos(2 * a + 2)))


def falling(t, whole=0.35):
    flung = changed(STAND, body=(0, 26, 44), lean=(-46, 5, 0), back=(-14, 0, 0), head=(20, 0, 0), jaw=30, hand_l=(40, -26, 66), hand_r=(-48, -10, 50), hands=(-50, -20), foot_l=(20, -10, 10), foot_r=(-19, -6, 4), feet=(-30, -20))
    lands = changed(ON_ITS_BACK, body=(0, 18, 19), lean=(-119, 4, 4), head=(60, 0, -10), hand_l=(56, 40, 26), foot_l=(24, -14, 52), foot_r=(-22, -20, 44))
    return along([(0.0, STAND), (0.13, flung), (0.25, lands), (whole, lying(0.0))], t)


def getting_up(t, whole=0.45):
    """It rolls over the heavy arm and is on its feet."""
    side = changed(STAND, body=(-8, 16, 27), lean=(-26, -52, -10), back=(18, -8, 0), head=(-20, 20, 10), jaw=16, hand_l=(16, -26, 26), hand_r=(-48, -4, 0), hands=(-40, 10), foot_l=(16, -8, 14), foot_r=(-25, -13, 2), feet=(4, 0),
                   more={"thigh_l": np.array((0.9, 0.5, 0.2)), "thigh_r": np.array((-0.8, 0.5, 0.6))})
    up = changed(STAND, body=(-4, 17, 38), lean=(30, -12, -4), head=(-30, 6, 6), hand_l=(24, -32, 6), hand_r=(-36, -28, 0), hands=(-52, -40), foot_l=(17, 1, 3), foot_r=(-21, 3, 4), feet=(12, 14), more={"thigh_l": np.array((0.75, -0.5, 0.3)), "thigh_r": np.array((-0.9, -0.4, 0.5))})
    return along([(0.0, lying(0.0)), (0.17, side), (0.31, up), (whole, STAND)], t)


#: Dead on its chest, half over the heavy arm; and dead on its side.
ON_ITS_CHEST = Pose(tail=(-10, -5, 0, -12, -28, -50), body=(4, 14, 18), lean=(54, -14, 8), back=(-6, -4, 0), head=(-60, -24, -22), jaw=8, hand_l=(48, -36, 0), hand_r=(-16, -52, 0), hands=(-84, -86), foot_l=(26, 48, 5), foot_r=(-22, 56, 6), feet=(74, 80), claws=(8, 20),
                    more={"upperarm_l": np.array((1.0, 0.3, 0.6)), "upperarm_r": np.array((-1.0, 0.3, 0.5)), "thigh_l": np.array((1.0, -0.5, 0.2)), "thigh_r": np.array((-1.0, -0.4, 0.2))})
ON_ITS_SIDE = Pose(body=(6, 18, 19), lean=(18, -76, 24), back=(24, 0, 0), head=(-30, 6, 0), jaw=20, tail=(-10, 0, 0, 20, 45, 70), hand_l=(6, -44, 0), hand_r=(-58, -30, 0), hands=(-70, -84), foot_l=(-14, -22, 8), foot_r=(-26, 6, 0), feet=(20, 60), claws=(10, 26),
                   more={"upperarm_l": np.array((0.3, -0.2, 1.0)), "upperarm_r": np.array((-0.4, 0.2, 0.8)), "thigh_l": np.array((-0.2, -0.8, 0.8)), "thigh_r": np.array((-0.6, -1.0, 0.2))})


def burns_out(t, whole=1.2):
    """It stops in the middle of a step and stands stiff while the glow dies; then the knees give and it falls together over the heavy arm."""
    stiff = changed(STAND, body=(0, 6, 46), lean=(27, 4, 6), back=(-8, 0, 8), head=(-34, 8, 14), jaw=34, hand_l=(34, -44, 30), hand_r=(-31, -34, 0), hands=(-30, -50), claws=(-20, 0), foot_r=(-17, 26, 0), feet=(4, 46))
    shakes = swell(t, (0.12, 0.2), 0.44, 0.58) * np.sin(2 * np.pi * t / 0.075)
    gives = changed(STAND, body=(2, 8, 30), lean=(44, -6, 6), back=(20, 0, 0), head=(0, -6, 0), jaw=14, hand_l=(34, -40, 8), hand_r=(-26, -48, 0), hands=(-50, -52), foot_l=(20, 22, 0), foot_r=(-19, 38, 0), feet=(50, 66),
                    more={"thigh_l": np.array((0.9, -0.8, -0.3)), "thigh_r": np.array((-0.9, -0.8, -0.3))})
    settled = changed(ON_ITS_CHEST, body=(4, 14, 19.5), head=(-54, -18, -18))
    pose = along([(0.0, STAND), (0.14, stiff), (0.48, changed(stiff, head=(-30, 2, 8), body=(0, 7, 45))), (0.72, gives), (0.90, ON_ITS_CHEST), (0.98, settled), (whole, ON_ITS_CHEST)], t)
    return changed(pose, head=(pose.head[0], pose.head[1] + 4 * shakes, pose.head[2] + 5 * shakes), back=(pose.back[0], pose.back[1], pose.back[2] + 2.5 * shakes))


def thrown(t, whole=1.0):
    """Thrown backward, turned over the heavy arm once, on its side; the light hand closes."""
    flung = changed(STAND, body=(2, 34, 50), lean=(-52, 6, -6), back=(-18, 0, 0), head=(30, 10, 0), jaw=34, hand_l=(44, -8, 78), hand_r=(-46, -2, 56), hands=(-40, -10), foot_l=(20, 0, 16), foot_r=(-19, 6, 10), feet=(-36, -30))
    back = changed(ON_ITS_BACK, body=(0, 56, 21), lean=(-116, -10, 0), hand_l=(50, 74, 24), hand_r=(-58, 84, 0), foot_l=(20, 26, 50), foot_r=(-18, 20, 42))

    def there(pose, y):
        moved_ = {name: (getattr(pose, name)[0], getattr(pose, name)[1] + y, getattr(pose, name)[2]) for name in ("body", "hand_l", "hand_r", "foot_l", "foot_r")}
        return changed(pose, **moved_)

    lies = there(ON_ITS_SIDE, 52)
    rolls = changed(there(ON_ITS_SIDE, 54), body=(-6, 70, 26), lean=(-44, -58, 14), head=(-10, 10, 0), hand_l=(14, 16, 26), foot_l=(-2, 24, 26))
    return along([(0.0, STAND), (0.13, flung), (0.30, back), (0.46, rolls), (0.62, lies), (0.74, lies), (0.90, changed(lies, claws=(66, 34))), (whole, changed(lies, claws=(62, 34)))], t)


def crawls(t, whole=1.6):
    """It falls on its chest, drags itself forward once with the light hand, and the head drops."""
    falls = changed(STAND, body=(-2, 12, 30), lean=(54, -8, 0), head=(-46, 0, 0), jaw=28, hand_l=(30, -54, 6), hand_r=(-30, -50, 0), foot_l=(19, 30, 0), foot_r=(-19, 40, 0), feet=(52, 62))
    down = changed(ON_ITS_CHEST, head=(-64, -6, 0), hand_l=(28, -52, 0), hands=(-60, -84), jaw=12)
    reaches = changed(down, body=(2, 13, 18), lean=(50, -10, -10), head=(-74, 0, 6), hand_l=(16, -78, 0), claws=(-14, 20), jaw=22, foot_l=(30, 24, 2))
    pulls = changed(down, body=(4, -10, 18.5), lean=(54, -10, 6), head=(-70, 0, -4), hand_l=(16, -78, 0), claws=(28, 20), jaw=24, hand_r=(-22, -50, 0), foot_l=(30, 24, 2), foot_r=(-22, 38, 3))
    drops = changed(pulls, body=(4, -10, 17.5), head=(-60, -26, -26), claws=(6, 14), jaw=8)
    return along([(0.0, STAND), (0.16, falls), (0.32, down), (0.44, down), (0.72, reaches), (0.80, reaches), (1.16, pulls), (1.24, pulls), (1.42, drops), (whole, drops)], t)


#: Every movement: what makes it, how long it is in seconds, whether it goes round, and pictures a second.
CLIPS = {
    "Run": (run, BOUND, True, 60),
    "Swipe_1": (swipe_light, 0.8, False, 60),
    "Swipe_2": (swipe_heavy, 0.8, False, 60),
    "Swipe_3": (swipe_both, 0.8, False, 60),
    "Climb": (climbing, 0.9, False, 60),
    "Wait": (waiting, 2.6, True, 30),
    "Trot": (trot, TROT, True, 60),
    "Afraid": (afraid, BOUND, True, 60),
    **{f"Struck_{way.title()}": (struck(way), 0.33, False, 60) for way in ("front", "back", "left", "right")},
    "Stun": (to_its_knee, 0.25, False, 60),
    "Stunned": (stunned, 1.4, True, 30),
    "Fall": (falling, 0.35, False, 60),
    "Down": (lying, 1.2, True, 30),
    "GetUp": (getting_up, 0.45, False, 60),
    "Death_BurntOut": (burns_out, 1.2, False, 60),
    "Death_Thrown": (thrown, 1.0, False, 60),
    "Death_Crawls": (crawls, 1.6, False, 60),
}
CLIPS = {name: (dragged(make, whole, repeats), whole, repeats, pictures) for name, (make, whole, repeats, pictures) in CLIPS.items()}
