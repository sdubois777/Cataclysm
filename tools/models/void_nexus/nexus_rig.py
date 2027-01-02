"""The Void Nexus's own skeleton and every movement it makes, worked out here from nothing.

Lengths are those of `void_nexus.py`; `IN_GAME` brings them to centimetres in the game. The front is towards minus y, z is up.

It stands in the floor and never walks. A `Pose` says how its trunk bends, where its two wrists are, how far the mouth is shut and
where its tentacles go; `solve` answers the place and the turn of every bone. A TENTACLE IS A LINE that is worked out anew for each
moment and always has the same length, and its bones are laid along it, so none of them goes through the floor.
"""

from __future__ import annotations

from dataclasses import dataclass

import numpy as np
from field import Ball, Tube
from voidling_rig import about, ease, limb, swell, turned

IN_GAME = 720.0 / 422.0
#: How near the player's middle can come to its own, and the edge of a Smash's mark, in its own lengths.
NOBODY_STANDS, MARK = 216.0 / IN_GAME, 600.0 / IN_GAME
FLOOR = 350.0 / IN_GAME

TILT = np.radians(40)
OUT, BACK, SIDE = np.array((0, -np.cos(TILT), np.sin(TILT))), np.array((0, np.sin(TILT), np.cos(TILT))), np.array((1.0, 0, 0))
MOUTH, WIDE, HIGH = np.array((0, -74, 228.0)), 92.0, 70.0
LEFT_ARM = ((112, 40, 292), (184, 30, 280), (208, -10, 190), (146, -72, 104), (106, -90, 58))
RIGHT_ARM = ((-112, 42, 288), (-170, 42, 252), (-188, 8, 166), (-136, -54, 92), (-104, -76, 52))
ARMS = {"l": (LEFT_ARM, 1.12), "r": (RIGHT_ARM, 0.90)}
PETALS, DEPTHS = 8, (0.0, 44.0)
FLOORS, BACKS, LIPS = 15, 17, 9
BONES_IN = {"floor": 5, "back": 4, "lip": 3}
FINGERS = (-1.05, -0.38, 0.30, 0.98)


def lip(turn, scale=1.0, sink=0.0):
    turn = np.asarray(turn, float)[..., None]
    uneven = 1 + 0.07 * np.sin(3 * turn + 0.7) + 0.05 * np.sin(5 * turn)
    return MOUTH + scale * uneven * (WIDE * np.cos(turn) * SIDE + HIGH * np.sin(turn) * BACK) + OUT * (7 * np.sin(turn * 4 + 1) - sink)


def on_the_body(start, towards):
    """Where a line from outside first meets the chest, the hump or an arm."""
    shapes = [Ball((0, 46, 232), (136, 112, 122)), Ball((16, 80, 308), (112, 88, 80), (14, 8, 0)), Tube(LEFT_ARM, (52, 50, 44, 34, 30)), Tube(RIGHT_ARM, (42, 36, 29, 23, 21))]
    p = np.array(start, float)
    for _ in range(200):
        d = min(float(s(p[None])[0]) for s in shapes)
        if d < 0.1:
            break
        p = p + towards * max(d * 0.7, 0.1)
    return p


# the tentacles -----------------------------------------------------------------------------------------------------------


@dataclass
class Row:
    """One tentacle: where it leaves the body, which way, how long and thick, and its own numbers between 0 and 1."""

    kind: str
    root: np.ndarray
    way: np.ndarray
    long: float
    thick: float
    luck: np.ndarray
    side: float = 1.0
    turn: float = 0.0


def _rows():
    rng, rows = np.random.default_rng(4), []
    for k in range(FLOORS):
        a = np.pi * 2 * (k + rng.uniform(-0.25, 0.25)) / FLOORS
        way = np.array((np.sin(a), np.cos(a), 0))
        rows.append(Row("floor", way * 58 + (0, 8, 74), way, rng.uniform(150, 215), rng.uniform(13, 20), rng.random(4), rng.choice((-1.0, 1.0)), a))
    for k in range(BACKS):
        a = np.radians(np.interp(k, (0, BACKS - 1), (58, 302)) + rng.uniform(-6, 6))
        way, high = np.array((np.sin(a), -np.cos(a), 0)), np.radians(rng.uniform(5, 40))
        towards = way * np.cos(high) + np.array((0, 0, np.sin(high)))
        long = rng.uniform(100, 175)
        rows.append(Row("back", on_the_body(np.array((12, 68, 272)) + towards * 260, -towards) - towards * 14, towards, long + 14, 5 + long * 0.030, rng.random(4), rng.uniform(-1, 1), a))
    for turn in np.linspace(np.pi * 1.12, np.pi * 1.88, LIPS):
        long = rng.uniform(60, 120)
        rows.append(Row("lip", lip(turn, 1.10, 6) + BACK * 6, OUT.copy(), long, rng.uniform(5, 8), rng.random(4), 1.0, turn))
    return rows


ROWS = _rows()


#: ONE ROUND OF GRIPS TURNS IT THIS FAR, in degrees. The floor tentacles go in three groups; each holds the floor for two thirds of a round and is
#: put forward in the last third, so two groups of three always hold.
A_ROUND = 36.0
HOLDS = 2 / 3


def grip(at, side):
    """How far a thing that holds the floor is turned against the body (degrees), and how high it is lifted (0 to 1), at a time of its own round."""
    at, back = at % 1.0, A_ROUND * HOLDS / 2
    if at < HOLDS:
        return side * (back - A_ROUND * at), 0.0
    s = (at - HOLDS) / (1 - HOLDS)
    slope = -A_ROUND * (1 - HOLDS)
    # IT LEAVES THE FLOOR AND COMES DOWN AT THE BODY'S OWN SPEED, so it does not jerk at either end.
    goes = back * (2 * ease(s) - 1) + slope * (s - 3 * s * s + 2 * s**3)
    return side * goes, float(np.sin(np.pi * s) ** 2)


def _floor_line(row, reach, lift, stretch, sway, count=26):
    """Out from the trunk to `reach` from the middle and from there round it. The way it goes round is its own."""
    long = row.long * stretch
    knee = row.way * 90 + (0, 8, 40)
    line = [row.root, (row.root + knee) / 2 + row.way * 4 + (0, 0, 3), knee]
    r, a, step = 92.0, row.turn, long / count
    for n in range(count):
        s = (n + 1) / count
        out = np.clip((reach - r) / 26.0, -0.8, 0.985)
        r += out * step
        a += (row.side * np.sqrt(1 - out * out) + sway * 0.5 * np.sin(5 * s + 6.28 * row.luck[0])) * step / r
        ground = row.thick * (1 - 0.8 * s) + 1
        high = ground + (39 - ground) * np.exp(-n * step / 16.0) + lift * (0.55 + 0.45 * row.luck[1]) * s**1.3
        line.append(np.array((r * np.sin(a), r * np.cos(a) + 8 * (1 - s), high)))
    return np.array(line)


def _back_line(row, up, to_mouth, wave, phase, count=18):
    """In the hump's own place: outward, a little up and down again; `up` holds it up, `to_mouth` draws it over the head."""
    line, go, step = [row.root], row.way + (0, 0, 0.30), row.long / count
    here = np.array(row.root)
    across = np.array((np.cos(row.turn), np.sin(row.turn), 0))
    for n in range(count):
        s = n / (count - 1)
        moves = wave * 0.55 * np.sin(phase + 6.28 * row.luck[2] - 3.0 * s)
        go = go + 0.5 * (across * (row.side * 0.30 * np.sin(4 * s + 9 * row.luck[0]) + moves) + np.array((0, 0, 0.10 - 0.62 * s + up * (0.22 + 0.45 * s))))
        if to_mouth:
            pull = MOUTH + OUT * 70 - here
            go = go + to_mouth * 0.55 * s * pull / np.linalg.norm(pull)
        go = go / np.linalg.norm(go)
        here = here + go * step
        if not to_mouth and up <= 0:
            here[2] = min(here[2], 411)
        line.append(here)
    return np.array(line)


def _lip_line(row, root, forth, wave, phase, sideways, count=12):
    line, here, step = [root], np.array(root, float), row.long / count
    for n in range(count):
        s = n / (count - 1)
        fall = np.array((0.35 * np.sin(phase + 6 * row.luck[0] - 2 * s) * wave + (row.luck[1] - 0.5) * 0.3 + sideways, 0, -1.0))
        go = forth * (1.1 if forth > 0 else 0.4) * OUT + max(0, 0.9 - 2.6 * s) * OUT + fall * min(1, 0.25 + 1.3 * s) * (1 - 0.75 * max(forth, 0))
        go = go / np.linalg.norm(go)
        # WHERE THE FLOOR IS IN ITS WAY it turns along the floor and keeps its length, away from the body and a little to its own side.
        least = min((4 - here[2]) / step, 0.95)
        if go[2] < least:
            along = np.array((go[0] + (row.luck[1] - 0.5) * 0.8, go[1] - 0.35, 0))
            go = along / np.linalg.norm(along) * np.sqrt(1 - least * least) + (0, 0, least) if least > -1 else go
        here = here + step * go
        line.append(here)
    return np.array(line)


def points_on(line, shares):
    far = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    return np.stack([np.interp(np.asarray(shares) * far[-1], far, line[:, k]) for k in range(3)], 1)


def shares_of(kind):
    """Where along a tentacle its bones begin, and its end."""
    return np.r_[np.linspace(0, 1, BONES_IN[kind] + 1) ** 0.9]


# the bones ---------------------------------------------------------------------------------------------------------------


def _hand(side):
    """The wrist, and for each finger its knuckle, where its claw begins and where that points, as they rest on the floor."""
    arm, big = ARMS[side]
    wrist, way = np.array(arm[-1], float), np.array(arm[-1], float) - arm[-2]
    flat = np.array((wrist[0], wrist[1] * 1.6, 0)) + 40 * np.array((way[0], way[1], 0)) / np.hypot(*way[:2])
    flat /= np.linalg.norm(flat)
    aside = np.array((flat[1], -flat[0], 0))
    out = []
    for spread in FINGERS:
        go = flat * np.cos(spread) + aside * np.sin(spread)
        out.append((wrist + go * 13 * big + (0, 0, 11 * big), wrist + go * 32 * big + (0, 0, -6 * big), go))
    return wrist, out


def _joints():
    out = {"root": (None, (0, 0, 0)), "turn": ("root", (0, 0, 2)), "trunk_1": ("turn", (0, 12, 34)), "trunk_2": ("trunk_1", (0, 16, 92)), "trunk_3": ("trunk_2", (0, 26, 150)),
           "chest": ("trunk_3", (0, 40, 205)), "hump": ("chest", (12, 66, 278))}
    for d, deep in enumerate(DEPTHS):
        for k in range(PETALS):
            a, share = 2 * np.pi * k / PETALS, (1.0, 0.66)[d]
            out[f"mouth_{d + 1}_{k + 1}"] = ("chest", MOUTH + share * (WIDE * np.cos(a) * SIDE + HIGH * np.sin(a) * BACK) - deep * OUT)
    for s, (arm, _) in ARMS.items():
        p = np.array(arm, float)
        out[f"upperarm_{s}"], out[f"lowerarm_{s}"] = ("chest", p[0]), (f"upperarm_{s}", p[2])
        wrist, fingers = _hand(s)
        out[f"hand_{s}"] = (f"lowerarm_{s}", wrist)
        for k, (knuckle, claw, _) in enumerate(fingers):
            out[f"finger_{k + 1}_1_{s}"], out[f"finger_{k + 1}_2_{s}"] = (f"hand_{s}", knuckle), (f"finger_{k + 1}_1_{s}", claw)
    for n, row in enumerate(ROWS):
        above = {"floor": "trunk_1", "back": "hump"}.get(row.kind) or f"mouth_1_{round(row.turn / (2 * np.pi) * PETALS) % PETALS + 1}"
        for k, at in enumerate(points_on(REST_LINES[n], shares_of(row.kind))[:-1]):
            out[f"{row.kind}_{n + 1}_{k + 1}"] = (above, at)
            above = f"{row.kind}_{n + 1}_{k + 1}"
    return {name: (parent, np.array(at, float)) for name, (parent, at) in out.items()}


def rest_reach(row):
    return FLOOR * (0.80 + 0.17 * row.luck[2]) - row.thick


def _rest_line(row):
    if row.kind == "floor":
        return _floor_line(row, rest_reach(row), 0, 1, 0)
    return _back_line(row, 0, 0, 0, 0) if row.kind == "back" else _lip_line(row, row.root, 0, 0.4, 0, 0)


REST_LINES = [_rest_line(row) for row in ROWS]
JOINTS = _joints()
NAMES = tuple(JOINTS)
PLACE = {name: at for name, (_, at) in JOINTS.items()}
PARENT = {name: parent for name, (parent, _) in JOINTS.items()}
ENDS = {n: points_on(REST_LINES[n], (1.0,))[0] for n in range(len(ROWS))}


@dataclass
class Pose:
    """How it stands at one moment. Angles are in degrees and added to the stand it was built in: pitch (forward), roll (to its left), yaw (to its left)."""

    trunk: tuple = (0.0, 0.0, 0.0)
    chest: tuple = (0.0, 0.0, 0.0)
    hump: tuple = (0.0, 0.0, 0.0)
    #: How much higher the chest is than at rest; below nought the trunk sinks into itself.
    rise: float = 0.0
    #: How far the chest is thrown forward of its place, toward the player; what stands on the floor stays, so the trunk leans out over it.
    forward: float = 0.0
    #: The whole creature turned on its place, in degrees.
    spin: float = 0.0
    hand_l: tuple = LEFT_ARM[-1]
    hand_r: tuple = RIGHT_ARM[-1]
    #: How a hand is tipped (above nought its fingers go down and back) and how far the fingers close.
    hands: tuple = (0.0, 0.0)
    fingers: tuple = (0.0, 0.0)
    #: How far the elbows are turned out to the sides: 0 as it was built, 1 straight out.
    elbows: float = 0.0
    #: 0 open as it was built, 1 shut, below 0 torn open: the lip with its two outer rings, and the deeper three.
    mouth: tuple = (0.0, 0.0)
    #: The floor tentacles: 0 as they rest, minus 1 drawn in to where nobody can stand, 1 out to the edge of a Smash's mark; how high their ends are, and how much they crawl.
    reach: float = 0.0
    lift: float = 0.0
    crawl: float = 0.0
    #: While it turns on its place: how far through one round of grips it is (0 to 1), and to which side (1 its left, minus 1 its right, 0 not at all).
    round: float = 0.0
    turns: float = 0.0
    #: Those on its back: held up, drawn to the mouth, and moving. Those of its lip: blown out (or, below 0, drawn in) and moving.
    up: float = 0.0
    to_mouth: float = 0.0
    wave: float = 0.0
    phase: float = 0.0
    lips: float = 0.0
    #: How open and bright the great eye and the others are, and how bright the throat is.
    eyes: tuple = (1.0, 1.0)
    throat: float = 1.0


def changed(pose, **new):
    return Pose(**{name: new.get(name, getattr(pose, name)) for name in Pose.__dataclass_fields__})


def mixed(a, b, share):
    return Pose(**{name: tuple(np.asarray(getattr(a, name), float) * (1 - share) + np.asarray(getattr(b, name), float) * share) if isinstance(getattr(a, name), tuple)
                   else getattr(a, name) * (1 - share) + getattr(b, name) * share for name in Pose.__dataclass_fields__})


def between(keys, t):
    """Between poses at set times, each reached softly."""
    if t <= keys[0][0]:
        return keys[0][1]
    for (a, first), (b, then) in zip(keys, keys[1:], strict=False):
        if t < b:
            return mixed(first, then, float(ease((t - a) / (b - a))))
    return keys[-1][1]


#: Which way each elbow points: outward, back and up.
ELBOWS = {"l": np.array((0.9, 0.35, 0.35)), "r": np.array((-0.9, 0.35, 0.35))}


def onto(was, now):
    """The smallest turn that brings one direction onto another."""
    a, b = was / np.linalg.norm(was), now / np.linalg.norm(now)
    axis = np.cross(a, b)
    long = np.linalg.norm(axis)
    if long < 1e-6:
        return np.eye(3)
    return about(axis, np.degrees(np.arctan2(long, a @ b)))


def solve(pose: Pose):
    turn, place = {"root": np.eye(3), "turn": np.eye(3)}, {"root": np.zeros(3), "turn": PLACE["turn"].copy()}

    def hang(name, own, shift=0.0):
        above = PARENT[name]
        turn[name] = turn[above] @ own
        place[name] = place[above] + turn[above] @ (PLACE[name] - PLACE[above]) + shift

    bend = np.asarray(pose.trunk, float)
    for name, share, rises in (("trunk_1", 0.10, 0.05), ("trunk_2", 0.35, 0.30), ("trunk_3", 0.35, 0.35), ("chest", 0.20, 0.30)):
        own = share * bend + (np.asarray(pose.chest) if name == "chest" else 0)
        hang(name, turned(*own), np.array((0, 0, rises * pose.rise)))
    hang("hump", turned(*pose.hump))
    for d in range(2):
        for k in range(PETALS):
            a, name = 2 * np.pi * k / PETALS, f"mouth_{d + 1}_{k + 1}"
            inward = -(WIDE * np.cos(a) * SIDE + HIGH * np.sin(a) * BACK) * (1.0, 0.66)[d]
            shut = pose.mouth[d]
            goes = inward * 0.62 * shut + OUT * (12 * shut if d == 0 else 8 * shut)
            turn[name] = turn["chest"] @ about(np.cross(OUT, -inward), -24 * shut)
            place[name] = place["chest"] + turn["chest"] @ (PLACE[name] + goes - PLACE["chest"])
    for n, s in enumerate("lr"):
        u, w, h = f"upperarm_{s}", f"lowerarm_{s}", f"hand_{s}"
        hang(u, np.eye(3))
        turn[u], turn[w] = limb(place[u], np.asarray(getattr(pose, h), float), PLACE[w] - PLACE[u], PLACE[h] - PLACE[w], turn["chest"] @ ELBOWS[s])
        place[w] = place[u] + turn[u] @ (PLACE[w] - PLACE[u])
        place[h] = place[w] + turn[w] @ (PLACE[h] - PLACE[w])
        turn[h] = turned(0, 0, 0.7 * (pose.trunk[2] + pose.chest[2])) @ turned(pose.hands[n], 0, 0)
        for k, (_, _, go) in enumerate(_hand(s)[1]):
            closes = about(np.cross((0, 0, 1.0), go), pose.fingers[n])
            hang(f"finger_{k + 1}_1_{s}", closes)
            hang(f"finger_{k + 1}_2_{s}", closes)
    _lay_the_tentacles(pose, turn, place)
    spin = turned(0, 0, pose.spin)
    return {name: (np.eye(3), np.zeros(3)) if name == "root" else (spin @ turn[name], spin @ place[name]) for name in NAMES}


def reach_of(row, reach):
    rest = rest_reach(row)
    return rest + (NOBODY_STANDS - row.thick - 2 - rest) * -reach if reach < 0 else rest + (MARK * 0.97 - rest) * reach


def _lay_the_tentacles(pose, turn, place):
    for n, row in enumerate(ROWS):
        stretch = 1.0
        if row.kind == "floor":
            stretch = 1 + max(pose.reach, 0) * ((MARK * 0.97 - 88) / row.long - 1)
            goes, up = grip(pose.round + (n % 3) / 3, pose.turns) if pose.turns else (0.0, 0.0)
            line = _floor_line(row, reach_of(row, pose.reach - 0.30 * up), pose.lift + 34 * up, stretch, pose.crawl * np.sin(pose.phase + 6.28 * row.luck[3]))
            if pose.turns:
                # ITS ROOT GOES WITH THE BODY, what lies on the floor stays where it is.
                share = ease(np.arange(len(line)) / 6.0)
                line = np.stack([turned(0, 0, goes * one) @ p for one, p in zip(share, line, strict=False)])
            line[:3] = [place["trunk_1"] + turn["trunk_1"] @ (p - PLACE["trunk_1"]) for p in line[:3]]
        elif row.kind == "back":
            line = _back_line(row, pose.up, pose.to_mouth, pose.wave, pose.phase)
            line = place["hump"] + (line - PLACE["hump"]) @ turn["hump"].T
        else:
            petal = PARENT[f"lip_{n + 1}_1"]
            root = place[petal] + turn[petal] @ (row.root - PLACE[petal])
            line = _lip_line(row, root, pose.lips, 0.4 + pose.wave, pose.phase, 0)
        joints = points_on(line, shares_of(row.kind))
        count = BONES_IN[row.kind]
        rest = [PLACE[f"{row.kind}_{n + 1}_{k + 1}"] for k in range(count)] + [ENDS[n]]
        for k in range(count):
            name = f"{row.kind}_{n + 1}_{k + 1}"
            turn[name], place[name] = onto(rest[k + 1] - rest[k], joints[k + 1] - joints[k]), joints[k]


# the movements -----------------------------------------------------------------------------------------------------------

STAND = Pose()
GONE_IN = dict(reach=-1.0, lift=34.0)


def idle(t, whole=5.0):
    """It breathes slowly; the throat works, the inner rings a moment later; the tentacles crawl."""
    a = 2 * np.pi * t / whole
    breath = np.sin(a)
    blink = 1 - swell(t, (3.3, 3.42), 3.46, 3.62)
    return Pose(trunk=(1.6 * np.sin(a - 0.5), 2.2 * np.sin(a + 1), 4 * np.sin(a)), chest=(-2.2 * breath, 0, 0), rise=5 * breath, mouth=(0.05 + 0.13 * np.sin(2 * a), 0.10 + 0.20 * np.sin(2 * a - 0.9)),
                crawl=1.0, wave=0.8, phase=a, eyes=(blink, 1.0), throat=0.8 + 0.3 * breath, up=0.10 * breath)


def turning(side):
    """
    The base works round in small grips. ITS TIME IS THE ANGLE, NOT THE CLOCK: the whole clip is one round of `A_ROUND` degrees, and the game sets
    its place in it from how far the creature has turned. So what holds the floor stays where it is at every speed, and stands still when it does.
    """
    def at(t, whole=1.0):
        now = t / whole
        a = 2 * np.pi * now
        hands = {}
        for s, late in (("l", 0.0), ("r", 0.5)):
            goes, up = grip(now + late, side)
            hands[f"hand_{s}"] = tuple(turned(0, 0, goes) @ np.array(getattr(STAND, f"hand_{s}")) + (0, 0, 30 * up))
        heaves = np.sin(3 * a)
        return Pose(trunk=(2 + 0.8 * heaves, 2.5 * np.sin(a), side * 5), chest=(0, 1.5 * np.sin(a + 0.8), side * 8), hump=(0, 0, side * 3), rise=1.5 * heaves, round=now, turns=side, wave=0.7, phase=a, mouth=(0.05 * np.cos(a), 0.1 * np.sin(a)), **hands)

    return at


FOLDED = Pose(trunk=(30, 0, 0), chest=(26, 0, 0), rise=-52, hand_l=(84, -120, 60), hand_r=(-80, -112, 54), mouth=(0.95, 0.95), reach=-0.5, up=-0.5, eyes=(0, 0), throat=0.0, lips=-0.3)


def waking(t, whole=2.0):
    """Folded, with its eyes shut; the great one opens first, then it rises and tears the mouth open."""
    looks = changed(FOLDED, eyes=(1, 0), chest=(10, 0, 6))
    high = Pose(trunk=(-8, 0, 0), chest=(-12, 0, 0), rise=26, hand_l=(120, -96, 74), hand_r=(-116, -84, 70), mouth=(-0.45, -0.35), up=0.9, lips=0.4, wave=0.6, throat=1.6)
    return changed(between([(0, FOLDED), (0.25, FOLDED), (0.5, looks), (0.75, looks), (1.35, high), (1.55, high), (whole, STAND)], t), phase=6 * t, eyes=(float(ease((t - 0.3) / 0.15)), float(ease((t - 0.75) / 0.4))))


def smash(t, whole=2.2, blow=1.1):
    """Both arms over its head, a moment's hold, and down side by side."""
    lifted = Pose(trunk=(-6, 0, 0), chest=(-8, 0, 0), rise=12, hand_l=(150, -70, 330), hand_r=(-146, -64, 320), hands=(-40, -40), fingers=(10, 10), mouth=(-0.15, -0.1), up=0.4, **GONE_IN)
    high = Pose(trunk=(-12, 0, 0), chest=(-12, 0, 0), rise=24, hand_l=(78, -48, 520), hand_r=(-74, -40, 505), hands=(-95, -95), fingers=(24, 24), mouth=(-0.35, -0.25), up=0.9, wave=0.5, **GONE_IN)
    down = Pose(trunk=(26, 0, 0), chest=(8, 0, 0), rise=-26, hand_l=(66, -222, 48), hand_r=(-62, -218, 44), hands=(6, 6), fingers=(-6, -6), mouth=(0.5, 0.3), reach=-0.9, lift=60, up=-0.4, lips=0.5)
    return changed(between([(0, STAND), (0.40, lifted), (0.74, high), (0.90, high), (blow, down), (blow + 0.09, changed(down, rise=-16, trunk=(23, 0, 0))), (blow + 0.20, down), (1.65, changed(down, trunk=(18, 0, 0), rise=-14, reach=-0.5, lift=10, mouth=(0.1, 0.1))), (whole, STAND)], t), phase=5 * t)


def smash_round(t, whole=2.8, blow=1.6):
    """Wound up to one side; then it whirls round once on its place, the strong arm and every floor tentacle out to the mark's edge."""
    wound = Pose(trunk=(-4, -8, 52), chest=(-4, 0, 26), rise=8, hand_l=(150, 150, 210), hand_r=(-60, -110, 190), hands=(-20, -10), mouth=(-0.25, -0.2), up=0.6, wave=0.5, **GONE_IN)
    out = Pose(trunk=(8, 14, -14), chest=(4, 0, -10), rise=-24, hand_l=(292, -110, 66), hand_r=(-150, 60, 120), hands=(-10, 0), fingers=(-14, 10), mouth=(-0.45, -0.3), reach=1.0, lift=8, up=0.2, wave=0.4, lips=0.3)
    pose = between([(0, STAND), (0.55, changed(wound, trunk=(-2, -4, 34))), (1.10, wound), (1.46, changed(wound, trunk=(-4, -8, 60))), (blow + 0.08, out), (blow + 0.5, out), (whole, STAND)], t)
    return changed(pose, spin=-360 * float(ease((t - 1.40) / 0.66)), phase=5 * t)


def black_shot(t, whole=1.9, blow=1.0):
    """KNOWN BY ITS OUTLINE BEFORE THERE IS A BALL (2027-01-01). The mouth shuts wholly, teeth between teeth, the throat goes dark and the eyes
    narrow, while the trunk rears up and back and both hands press down with the elbows out. Then the trunk is thrown forward past where it
    stands and the mouth torn open to its widest within a tenth of a second; the jaw hangs, eyes wide, and it sinks back."""
    rears = Pose(trunk=(-20, 0, 0), chest=(-13, 0, 0), rise=36, forward=-52, hand_l=(150, -50, 46), hand_r=(-146, -40, 42), elbows=0.85, hands=(-26, -26), fingers=(-14, -14), mouth=(1.0, 1.0), up=0.7, lips=-0.8,
                 eyes=(0.28, 0.35), throat=0.0, **GONE_IN)
    wound = changed(rears, trunk=(-23, 0, 0), rise=42, forward=-58, hand_l=(154, -46, 42), hand_r=(-150, -36, 38), elbows=1.0, eyes=(0.2, 0.3))
    throws = Pose(trunk=(22, 0, 0), chest=(14, 0, 0), rise=-14, forward=84, hand_l=(132, -120, 52), hand_r=(-128, -108, 48), hands=(10, 10), fingers=(-18, -18), mouth=(-1.1, -1.0), up=-0.5, lips=1.0,
                  eyes=(1.3, 1.0), throat=0.3, reach=-0.9, lift=24)
    hangs = changed(throws, trunk=(19, 0, 0), rise=-18, forward=76, mouth=(-1.0, -0.9), lips=0.6, throat=0.6)
    pose = between([(0, STAND), (0.58, rears), (blow - 0.10, wound), (blow, throws), (blow + 0.30, hangs), (whole, STAND)], t)
    return changed(pose, phase=6 * t, wave=0.4 * swell(t, (0, 0.3), whole - 0.5, whole))


def erase(t, whole=2.4, blow=1.5):
    """One arm goes up, draws a line outward through the air, and the hand presses down."""
    begins = Pose(trunk=(-6, 6, -14), chest=(-6, 4, -8), rise=16, hand_l=(104, -62, 96), hand_r=(-190, -60, 500), hands=(0, -85), fingers=(0, 6), mouth=(0.2, 0.1), up=0.4, **GONE_IN)
    near = changed(begins, trunk=(4, -2, 2), chest=(0, 0, 0), hand_r=(-150, -170, 330), hands=(0, -40), fingers=(0, -10))
    far = changed(begins, trunk=(14, 0, 14), chest=(4, 0, 6), rise=2, hand_r=(-30, -290, 210), hands=(0, -30), fingers=(0, -14), mouth=(-0.2, -0.1))
    down = changed(far, trunk=(24, 0, 10), rise=-18, hand_r=(-14, -226, 44), hands=(0, 4), fingers=(0, -8), mouth=(-0.45, -0.3))
    return changed(between([(0, STAND), (0.50, begins), (0.66, begins), (0.90, near), (1.25, far), (1.36, changed(far, hand_r=(-30, -270, 240))), (blow, down), (1.85, down), (whole, STAND)], t), phase=5 * t, wave=0.4 * swell(t, (0, 0.3), whole - 0.5, whole))


WIDE_OPEN = Pose(trunk=(-6, 0, 0), chest=(-10, 0, 0), rise=22, hand_l=(150, -84, 62), hand_r=(-146, -72, 56), hands=(-6, -6), mouth=(-0.85, -0.75), reach=-0.2, up=0.8, wave=0.7, lips=0.3, throat=1.9)


def devour_in(t, whole=5.0):
    """Wider than ever, every ring standing up; it swells with each breath and braces on its arms."""
    a = 2 * np.pi * t / 1.25
    full = ease(t / 1.1)
    pose = mixed(STAND, WIDE_OPEN, float(full))
    shakes = float(full) * (0.4 + 0.6 * t / whole)
    return changed(pose, rise=pose.rise + 7 * shakes * np.sin(a), trunk=(pose.trunk[0] + 2 * shakes * np.sin(a), 1.2 * shakes * np.sin(9 * t), 0), mouth=(pose.mouth[0] - 0.10 * shakes * np.sin(a), pose.mouth[1] - 0.16 * shakes * np.sin(a - 0.8)),
                   phase=a, crawl=1.2 * float(full), throat=1 + 0.9 * float(full) + 0.4 * shakes * np.sin(a))


DRAWN = Pose(trunk=(4, 0, 0), chest=(-6, 0, 0), rise=8, hand_l=(118, -178, 262), hand_r=(-114, -172, 256), hands=(-70, -70), fingers=(30, 30), mouth=(-1.0, -0.9), reach=-1.0, lift=95, up=0.2, to_mouth=1.0, wave=0.5, lips=-0.8, throat=2.4)
SNAPPED = Pose(trunk=(20, 0, 0), chest=(12, 0, 0), rise=-22, hand_l=(120, -120, 120), hand_r=(-116, -112, 114), hands=(10, 10), mouth=(1.05, 1.0), reach=-1.0, lift=30, up=-0.3, to_mouth=0.2, lips=0.2, throat=0.2)


def devour_pull(t, whole=2.0):
    """All its limbs are drawn to the mouth, and at the end it snaps shut."""
    a = 2 * np.pi * t / 0.5
    pose = between([(0, WIDE_OPEN), (0.7, DRAWN), (1.80, changed(DRAWN, chest=(-14, 0, 0), rise=20, mouth=(-1.1, -1.0))), (whole, SNAPPED)], t)
    return changed(pose, phase=a, crawl=1.2 * float(1 - ease(t / 0.4)), trunk=(pose.trunk[0], 1.5 * np.sin(17 * t) * (t < 1.8), 0))


SPENT = Pose(trunk=(27, 5, 0), chest=(14, 4, 0), rise=-60, hand_l=(140, -118, 34), hand_r=(-138, -112, 32), hands=(-14, -14), fingers=(-16, -16), mouth=(-0.15, 0.1), reach=0.0, up=-0.9, lips=-0.1, eyes=(0.45, 0.0), throat=0.25)


def exhausted(t, whole=3.0):
    """It sags, the arms lie on the floor, the mouth hangs open and most of its eyes are shut."""
    pants = np.sin(2 * np.pi * t / 0.75)
    pose = between([(0, SNAPPED), (0.45, SPENT), (2.35, SPENT), (whole, STAND)], t)
    much = swell(t, (0.3, 0.6), 2.2, 2.6)
    return changed(pose, rise=pose.rise + 6 * much * pants, chest=(pose.chest[0] - 3 * much * pants, pose.chest[1], 0), mouth=(pose.mouth[0] + 0.12 * much * pants, pose.mouth[1] + 0.15 * much * pants), phase=2 * t, wave=0.25 * swell(t, (0, 0.4), whole - 0.6, whole))


def roar(t, whole=2.5):
    high = Pose(trunk=(-14, 0, 0), chest=(-18, 0, 0), rise=40, hand_l=(196, -96, 150), hand_r=(-190, -84, 140), hands=(-46, -46), fingers=(-14, -14), mouth=(-0.75, -0.6), reach=0.1, lift=46, up=1.3, wave=0.7, lips=0.8, eyes=(1.4, 1.4), throat=2.2)
    low = Pose(trunk=(10, 0, 0), chest=(8, 0, 0), rise=-18, mouth=(0.6, 0.6), up=-0.3, hand_l=(110, -100, 58), hand_r=(-108, -86, 52))
    pose = between([(0, STAND), (0.35, low), (0.70, high), (1.95, high), (whole, STAND)], t)
    much = swell(t, (0.6, 0.8), 1.8, 2.1)
    return changed(pose, phase=9 * t, chest=(pose.chest[0] + 1.6 * much * np.sin(38 * t), 1.6 * much * np.sin(31 * t), 9 * much * np.sin(4.5 * t)), mouth=(pose.mouth[0] + 0.05 * much * np.sin(41 * t), pose.mouth[1] + 0.09 * much * np.sin(37 * t)))


def struck(way):
    """
    A jerk of the skin and one eye that shuts, the great one. The chest gives way first, the hump after it and further, and both go a little past
    their place on the way back. ARMS AND FLOOR TENTACLES DO NOT TAKE PART: the game adds this to whatever it does, so it never stops a blow.
    """
    pitch, roll, yaw = {"front": (-1, 0, 0), "back": (1, 0, 0), "left": (0, -1, -0.7), "right": (0, 1, 0.7)}[way]

    def jerk(t):
        return float(ease(t / 0.05) * (1 - ease((t - 0.06) / 0.12)) - 0.35 * swell(t, (0.12, 0.20), 0.20, 0.34))

    def at(t):
        first, then = jerk(t), jerk(t - 0.035)
        turn = np.array((pitch, roll, yaw))
        eye = 1 - swell(t, (0.0, 0.05), 0.20, 0.36)
        return changed(STAND, trunk=tuple(2.0 * turn * first), chest=tuple(7.0 * turn * first), hump=tuple(9.0 * turn * then), rise=-5 * first, mouth=(0.30 * first, 0.22 * then), up=0.6 * max(first, 0), lips=0.35 * max(then, 0), eyes=(eye, 1.0))

    return at


def dying(t, whole=4.0):
    """The mouth tears open, the arms give way, the trunk sinks into itself and into the floor, and its light goes out eye by eye."""
    torn = Pose(trunk=(-10, 6, 8), chest=(-20, 0, 10), rise=34, hand_l=(170, -40, 250), hand_r=(-150, -90, 280), hands=(-60, -50), fingers=(20, 30), mouth=(-1.0, -0.9), up=1.2, wave=0.8, lips=0.7, throat=2.6, reach=-0.4, lift=50)
    falls = Pose(trunk=(20, -8, -6), chest=(14, -4, 0), rise=-60, hand_l=(180, -110, 34), hand_r=(-176, -80, 30), hands=(-14, -16), fingers=(-12, -14), mouth=(-0.5, -0.2), up=-0.8, eyes=(1, 0.5), throat=0.9)
    sinks = Pose(trunk=(38, -10, -6), chest=(26, -8, 0), rise=-150, hand_l=(176, -130, 26), hand_r=(-172, -104, 24), hands=(-20, -20), fingers=(-14, -14), mouth=(0.6, 0.8), up=-1.4, eyes=(0.0, 0.0), throat=0.0)
    pose = between([(0, STAND), (0.45, torn), (1.05, changed(torn, chest=(-24, 4, -8), trunk=(-12, -6, -6))), (1.55, falls), (1.75, changed(falls, rise=-50)), (1.95, falls), (3.6, sinks), (whole, sinks)], t)
    dies = float(np.clip(1 - (t - 1.5) / 2.2, 0, 1))
    return changed(pose, phase=(9 * t), wave=pose.wave + 0.5 * dies * (t > 1.3), eyes=(float(1 - ease((t - 2.6) / 0.7)), float(1 - ease((t - 1.3) / 1.4))))


#: Every movement: what makes it, how long it is, whether it goes round, pictures a second, and when its blow falls.
CLIPS = {
    "Idle": (idle, 5.0, True, 30, None), "Turn_Left": (turning(1), 1.0, True, 30, None), "Turn_Right": (turning(-1), 1.0, True, 30, None), "Wake": (waking, 2.0, False, 30, None), "Smash": (smash, 2.2, False, 30, 1.1), "Smash_Round": (smash_round, 2.8, False, 60, 1.6),
    "Shot": (black_shot, 1.9, False, 30, 1.0), "Erase": (erase, 2.4, False, 30, 1.5), "Devour_In": (devour_in, 5.0, False, 30, None), "Devour_Pull": (devour_pull, 2.0, False, 30, 2.0), "Spent": (exhausted, 3.0, False, 30, None),
    "Roar": (roar, 2.5, False, 30, None), "Death": (dying, 4.0, False, 30, None), **{f"Struck_{w.title()}": (struck(w), 0.4, False, 30, None) for w in ("front", "back", "left", "right")},
}


#: What follows the body late, and over how many seconds: its tentacles are soft.
LATE = {"up": 0.36, "to_mouth": 0.24, "wave": 0.3, "lips": 0.12}


def pose_at(name, t):
    """The pose of a movement at a time, its soft parts a little behind the rest."""
    make, long, goes_round, *_ = CLIPS[name]
    now, late = make(t), {}
    for what, over in LATE.items():
        times = t - over * (np.arange(9) + 0.5) / 9
        late[what] = float(np.mean([getattr(make(x % long if goes_round else max(x, 0.0)), what) for x in times]))
        if not goes_round:
            # A MOVEMENT THAT ENDS HAS TO END WHERE THE NEXT ONE BEGINS.
            late[what] += (getattr(now, what) - late[what]) * float(ease((t - long + 0.3) / 0.3))
    return changed(now, **late)


def pictures_of(name):
    _, long, goes_round, rate, _ = CLIPS[name]
    count = round(long * rate)
    return [pose_at(name, 0.0 if goes_round and k == count else long * k / count) for k in range(count + 1)]


# what hangs on which bone -----------------------------------------------------------------------------------------------


def mouth_shares(points):
    """How much of each point hangs on each mouth bone. Nought far from the mouth."""
    off = np.asarray(points, float) - MOUTH
    deep, x, y = -(off @ OUT), off @ SIDE / WIDE, off @ BACK / HIGH
    far = np.hypot(x, y)
    whole = (1 - ease((far - 1.10) / 0.40)) * (1 - ease((deep - 105) / 35)) * (1 - ease((-deep - 40) / 25))
    turn = (np.arctan2(y, x) / (2 * np.pi) * PETALS) % PETALS
    first = np.floor(turn).astype(int) % PETALS
    part, lower = ease(turn - np.floor(turn)), ease((deep - 14) / 34)
    out, rows = np.zeros((len(off), PETALS * 2)), np.arange(len(off))
    for d, much in ((0, 1 - lower), (1, lower)):
        out[rows, d * PETALS + first] += whole * much * (1 - part)
        out[rows, d * PETALS + (first + 1) % PETALS] += whole * much * part
    return [f"mouth_{d + 1}_{k + 1}" for d in range(2) for k in range(PETALS)], out


def row_shares(n, along_it):
    """How the points of tentacle `n`, from 0 at its root to 1 at its end, hang on its own bones."""
    kind = ROWS[n].kind
    ends = shares_of(kind)[:-1]
    reached = np.stack([np.ones(len(along_it)), *(ease((np.asarray(along_it, float) - at) / 0.20 + 0.5) for at in ends[1:])], 1)
    out = reached.copy()
    out[:, :-1] -= reached[:, 1:]
    return [f"{kind}_{n + 1}_{k + 1}" for k in range(len(ends))], np.clip(out, 0, 1)


def moved(points, shares, bones):
    """Where points go in a pose: each bone moves them, and what they get is the mean by their shares."""
    turn, place = np.stack([bones[n][0] for n in NAMES]), np.stack([bones[n][1] - bones[n][0] @ PLACE[n] for n in NAMES])
    return np.einsum("pij,pj->pi", np.einsum("pb,bij->pij", shares, turn), points) + shares @ place
