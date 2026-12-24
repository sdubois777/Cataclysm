"""The Voidling's own skeleton and every movement it makes, worked out here from nothing: no clip and no bone of an art pack.

Lengths are centimetres before the game makes the creature 0.7 of its size; the front is towards minus y and z is up.

HOW A MOVEMENT IS MADE. A `Pose` says where the body is, how it bends, where the hands and feet STAND and how far the mouth is shut.
`solve` finds the arms and legs that reach there, so a foot that stands does not slide. A movement is a function from the time to a Pose.
`CLIPS` names them all, with their length, and whether they go round.

THE MOUTH is twelve bones: six round the lip with the two outer rings of teeth, six deeper with the others. They draw together to shut it, the
deeper ones a moment later. THE TENTACLES hang on eight rows of three bones on the back and four of two at the hips. A movement only says how
they are held; that they stay behind when the body turns is the game's work, because only the game knows how it turns.
"""

from __future__ import annotations

from dataclasses import dataclass, field

import numpy as np

SIZE_IN_GAME = 0.7
#: It runs 6.5 metres a second in the game, on a body of 0.7: this many centimetres of its own.
RUN_SPEED = 650.0 / SIZE_IN_GAME
SIDES = (("l", 1), ("r", -1))
#: Which arm is always the strong one and which leg the thin one: the movements lean on the one and drag the other.
STRONG_ARM, THIN_LEG = "r", "r"

MIDDLE = {"root": (None, (0, 0, 0)), "pelvis": ("root", (0, 3, 80)), "spine_01": ("pelvis", (0, 4, 92)), "spine_02": ("spine_01", (0, 5, 104)),
          "spine_03": ("spine_02", (0, 6, 116)), "neck_01": ("spine_03", (0, 4, 129)), "head": ("neck_01", (0, 1, 137))}
SIDE = {"clavicle": ("spine_03", (6, 3, 126)), "upperarm": ("clavicle", (33, 4, 121)), "lowerarm": ("upperarm", (50, 7, 89)),
        "hand": ("lowerarm", (60, -4, 52)), "fingers_1": ("hand", (62, -10, 40)), "fingers_2": ("fingers_1", (61, -14, 27)),
        "thigh": ("pelvis", (9, 2, 80)), "calf": ("thigh", (15, -3, 45)), "foot": ("calf", (16, 5, 9)), "ball": ("foot", (17, -4, 2))}

#: The fingers of the left hand, seen from its wrist: thin and tentacled, so they share the two finger bones of their hand.
FINGERS = {"thumb": ((-7, -7, -5), (-11, -10, -12)), "index": ((-1, -10, -12), (-1, -11, -19), (0, -13, -25)), "middle": ((2, -6, -13), (2, -7, -20), (1, -9, -27)),
           "ring": ((4, -1, -12), (4, -2, -19), (3, -4, -26)), "little": ((4, 5, -11), (4, 5, -17), (3, 3, -22))}

MOUTH_MIDDLE = np.array((0.0, -7.0, 138.0))
MOUTH_TILT = 44.0
MOUTH_WIDE, MOUTH_HIGH = 23.0, 15.5
PETALS, DEPTHS = 6, (0.0, 12.0)
BACK, HIPS = 8, 4
#: From the last finger bone to about the end of the fingers, and how high a finger's middle lies when it lies on the floor.
FINGER_END, ON_THE_FLOOR = np.array((0.0, -3.0, -16.0)), 2.0
#: Where round the creature each row of tentacle bones begins: 0 is straight behind it, above that to its left.
BACK_TURNS, HIP_TURNS = np.linspace(-112, 112, BACK), np.linspace(-135, 135, HIPS)


def turned(pitch=0.0, roll=0.0, yaw=0.0):
    """Degrees to a matrix. Pitch above nought leans forward, roll above nought leans to its left (plus x), yaw turns to its left."""
    a, b, c = np.radians((pitch, roll, yaw))
    x = np.array(((1, 0, 0), (0, np.cos(a), -np.sin(a)), (0, np.sin(a), np.cos(a))))
    y = np.array(((np.cos(b), 0, np.sin(b)), (0, 1, 0), (-np.sin(b), 0, np.cos(b))))
    z = np.array(((np.cos(c), -np.sin(c), 0), (np.sin(c), np.cos(c), 0), (0, 0, 1)))
    return z @ x @ y


def about(axis, degrees):
    """A turn about any line."""
    axis = np.asarray(axis, float) / np.linalg.norm(axis)
    a = np.radians(degrees)
    k = np.array(((0, -axis[2], axis[1]), (axis[2], 0, -axis[0]), (-axis[1], axis[0], 0)))
    return np.eye(3) + np.sin(a) * k + (1 - np.cos(a)) * (k @ k)


def mouth_axes():
    """Where the mouth looks, the direction to its upper lip, and its side."""
    t = np.radians(MOUTH_TILT)
    return np.array((0, -np.sin(t), np.cos(t))), np.array((0, np.cos(t), np.sin(t))), np.array((1.0, 0, 0))


def _tentacle_rows():
    """The middle line of each row of tentacle bones, by plain rule: round the hump, outward, up a little and then down."""
    rows = {}
    for k in range(BACK):
        turn = np.radians(BACK_TURNS[k])
        way = np.array((np.sin(turn), np.cos(turn), 0.0))
        root = np.array((0, 7, 122)) + way * (23, 16, 0) + (0, 0, 5)
        rows[f"back_{k + 1}"] = [root, root + way * 15 + (0, 0, 9), root + way * 32 + (0, 0, 8)]
    for k in range(HIPS):
        turn = np.radians(HIP_TURNS[k])
        way = np.array((np.sin(turn), np.cos(turn), 0.0))
        root = np.array((0, 3, 80)) + way * (15, 11, 0)
        rows[f"hip_{k + 1}"] = [root, root + way * 9 + (0, 0, -16)]
    return rows


def _joints():
    out = {name: (parent, np.array(at, float)) for name, (parent, at) in MIDDLE.items()}
    for s, x in SIDES:
        for name, (parent, at) in SIDE.items():
            out[f"{name}_{s}"] = (parent if parent in MIDDLE else f"{parent}_{s}", np.array((x * at[0], at[1], at[2]), float))
    for name, row in _tentacle_rows().items():
        above = "spine_03" if name.startswith("back") else "pelvis"
        for k, at in enumerate(row):
            out[f"{name}_{k + 1}"] = (above, np.asarray(at, float))
            above = f"{name}_{k + 1}"
    away, back, side = mouth_axes()
    for d, deep in enumerate(DEPTHS):
        for k in range(PETALS):
            turn = 2 * np.pi * k / PETALS
            share = 1.0 if d == 0 else 0.62
            at = MOUTH_MIDDLE + share * (MOUTH_WIDE * np.cos(turn) * side + MOUTH_HIGH * np.sin(turn) * back) - deep * away
            out[f"mouth_{d + 1}_{k + 1}"] = ("head", at)
    return out


#: Every bone: what it hangs on, and where it begins. No bone is turned at rest, so a turn means the same for each of them.
JOINTS = _joints()
NAMES = tuple(JOINTS)
PLACE = {name: at for name, (_, at) in JOINTS.items()}
PARENT = {name: parent for name, (parent, _) in JOINTS.items()}


@dataclass
class Pose:
    """How the creature stands at one moment. Every angle is in degrees and is added to the straight stand it was built in."""

    #: The middle of the hips, and how it leans; then how much each part of the back bends on from there: pitch, roll, yaw.
    body: tuple = (0.0, 24.0, 60.0)
    lean: tuple = (42.0, 0.0, 0.0)
    back: tuple = (14.0, 0.0, 0.0)
    head: tuple = (-26.0, 0.0, 0.0)
    #: Where the wrist and the ankle are, and how the hand and the foot are turned; the elbow points outward and back.
    hand_l: tuple = (44.0, -26.0, 20.0)
    hand_r: tuple = (-44.0, -30.0, 20.0)
    foot_l: tuple = (20.0, 14.0, 9.0)
    foot_r: tuple = (-19.0, 24.0, 9.0)
    hands: tuple = (0.0, 0.0)
    feet: tuple = (0.0, 0.0)
    #: How far the fingers bend at each of their two joints: below nought forward along the floor, above it they close.
    fingers: tuple = (-34.0, -34.0)
    #: 0 is open as it was built, 1 is shut, below 0 is torn open: the outer six bones and the deeper six.
    mouth: tuple = (0.3, 0.3)
    #: The tentacles: how far they are laid back along the body (0 to 1; below 0 they come forward over the head), how much each curls up, and a slow wave through them.
    laid: float = 0.0
    curl: float = 0.0
    wave: float = 0.0
    spread: float = 0.0
    #: Whether there is a floor at nought which the fingers must not go through.
    floor: bool = True
    #: Which way an elbow or a knee points, where that is not `BENDS`.
    more: dict = field(default_factory=dict)


#: Which way the elbows and the knees point: outward and back, and forward.
BENDS = {f"{upper}_{s}": np.array((x * out, along_y, up)) for s, x in (("l", 1), ("r", -1)) for upper, out, along_y, up in (("upperarm", 0.75, 0.75, 0.25), ("thigh", 0.45, -1.0, 0.25))}


def mixed(a: Pose, b: Pose, share: float) -> Pose:
    """Between two poses."""
    out = {}
    for name in Pose.__dataclass_fields__:
        x, y = getattr(a, name), getattr(b, name)
        if name == "floor":
            out[name] = x and y
        elif name == "more":
            out[name] = {limb: np.asarray(x.get(limb, BENDS[limb])) * (1 - share) + np.asarray(y.get(limb, BENDS[limb])) * share for limb in {*x, *y}}
        else:
            out[name] = tuple(np.asarray(x, float) * (1 - share) + np.asarray(y, float) * share) if isinstance(x, tuple) else x * (1 - share) + y * share
    return Pose(**out)


def changed(pose: Pose, **new) -> Pose:
    """The same pose with some of it said anew."""
    return Pose(**{name: new.get(name, getattr(pose, name)) for name in Pose.__dataclass_fields__})


def _frame(way, aside):
    way = way / np.linalg.norm(way)
    n = np.cross(way, aside)
    n /= np.linalg.norm(n)
    return np.stack((way, n, np.cross(way, n)), 1)


def limb(start, target, upper, lower, points):
    """The turn of a limb's two bones so that its end is at `target` and its middle joint points along `points`."""
    a, b = np.linalg.norm(upper), np.linalg.norm(lower)
    way = np.asarray(target, float) - start
    far = np.clip(np.linalg.norm(way), abs(a - b) + 1, (a + b) * 0.995)
    way = way / np.linalg.norm(way)
    out = np.asarray(points, float) - way * (way @ points)
    out /= np.linalg.norm(out)
    along = (a * a - b * b + far * far) / (2 * far)
    middle = start + way * along + out * np.sqrt(max(a * a - along * along, 0))
    rest = _rest_bend(upper, lower)
    return _frame(middle - start, -out) @ _frame(upper, -rest).T, _frame(start + way * far - middle, -out) @ _frame(lower, -rest).T


def _rest_bend(upper, lower):
    """Which way the middle joint already points in the stand the body was built in."""
    whole = upper + lower
    whole = whole / np.linalg.norm(whole)
    bend = upper - whole * (upper @ whole)
    return bend / np.linalg.norm(bend)


def solve(pose: Pose):
    """The place and the turn of every bone, of the whole creature: name to (3x3, place)."""
    turn, place = {"root": np.eye(3)}, {"root": np.zeros(3)}

    def hang(name, own):
        above = PARENT[name]
        turn[name] = turn[above] @ own
        place[name] = place[above] + turn[above] @ (PLACE[name] - PLACE[above])

    turn["pelvis"], place["pelvis"] = turned(*pose.lean), np.asarray(pose.body, float)
    third = np.asarray(pose.back, float) / 3
    for name in ("spine_01", "spine_02", "spine_03"):
        hang(name, turned(*third))
    hang("neck_01", turned(*(0.4 * np.asarray(pose.head))))
    hang("head", turned(*(0.6 * np.asarray(pose.head))))
    for n, (s, x) in enumerate(SIDES):
        target = np.asarray(getattr(pose, f"hand_{s}"), float)
        # THE SHOULDER GOES A LITTLE TO WHERE THE HAND REACHES.
        hang(f"clavicle_{s}", np.eye(3))
        shoulder = place[f"clavicle_{s}"] + turn[f"clavicle_{s}"] @ (PLACE[f"upperarm_{s}"] - PLACE[f"clavicle_{s}"])
        gives = np.clip((target[1] - shoulder[1]) * 0.22, -16, 12)
        turn[f"clavicle_{s}"] = about((0, 0, 1), x * gives) @ turn[f"clavicle_{s}"]
        for upper, lower, end in (("upperarm", "lowerarm", "hand"), ("thigh", "calf", "foot")):
            u, w, e = f"{upper}_{s}", f"{lower}_{s}", f"{end}_{s}"
            hang(u, np.eye(3))
            goal = target if upper == "upperarm" else np.asarray(getattr(pose, f"foot_{s}"), float)
            turn[u], turn[w] = limb(place[u], goal, PLACE[w] - PLACE[u], PLACE[e] - PLACE[w], np.asarray(pose.more.get(u, BENDS[u])))
            place[w] = place[u] + turn[u] @ (PLACE[w] - PLACE[u])
            place[e] = place[w] + turn[w] @ (PLACE[e] - PLACE[w])
        yaw = turned(0, 0, pose.lean[2])
        turn[f"hand_{s}"] = yaw @ turned(pose.hands[n], 0, 0) @ turned(0, x * 18, 0)
        turn[f"foot_{s}"] = yaw @ turned(pose.feet[n], 0, 0)
        hang(f"ball_{s}", turned(-min(pose.feet[n], 40) * 0.7, 0, 0))
        for k, to_next in ((1, PLACE[f"fingers_2_{s}"] - PLACE[f"fingers_1_{s}"]), (2, FINGER_END)):
            hang(f"fingers_{k}_{s}", turned(pose.fingers[n], 0, 0))
            if pose.floor:
                _off_the_floor(f"fingers_{k}_{s}", to_next, -1 if pose.fingers[n] <= 0 else 1, turn, place)
    _hold_the_tentacles(pose, hang, turn, place)
    _shut_the_mouth(pose, turn, place)
    return {name: (turn[name], place[name]) for name in NAMES}


def _off_the_floor(name, to_next, way, turn, place):
    """Bend a finger bone further, forward or closed as it already bends, until its other end no longer goes into the floor."""
    def end(more):
        return place[name][2] + (turned(way * more, 0, 0) @ turn[name] @ to_next)[2] - ON_THE_FLOOR

    if end(0) >= 0:
        return
    low, high = 0.0, next((d for d in range(5, 181, 5) if end(d) >= 0), 90)
    for _ in range(20):
        middle = (low + high) / 2
        low, high = (low, middle) if end(middle) >= 0 else (middle, high)
    turn[name] = turned(way * high, 0, 0) @ turn[name]


def _lies_on_the_floor(name, to_next, turn, place):
    """A tentacle which would go into the floor is laid along it: raised about its own root, no further than it needs."""
    way = turn[name] @ to_next
    lowest = min(4.0, place[name][2])
    if place[name][2] + way[2] >= lowest:
        return
    long, over = np.linalg.norm(way), np.hypot(way[0], way[1])
    raised = np.arcsin(np.clip((lowest - place[name][2]) / long, -1, 1)) - np.arctan2(way[2], over)
    aside = np.array((way[1], -way[0], 0)) / over if over > 0.1 else np.array((1.0, 0, 0))
    turn[name] = about(aside, np.degrees(raised)) @ turn[name]


def _hold_the_tentacles(pose, hang, turns, place):
    for k in range(BACK):
        way = PLACE[f"back_{k + 1}_2"] - PLACE[f"back_{k + 1}_1"]
        flat = np.array((way[0], way[1], 0)) / np.hypot(way[0], way[1])
        lift = np.cross((0, 0, 1.0), flat)
        for n in range(3):
            swing = pose.wave * 11 * np.sin(1.9 * k + 1.3 * n)
            turn = about(lift, (22, 12, 0)[n] + (52, 16, 0)[n] * pose.laid - pose.curl * (12 + 9 * n)) @ about((0, 0, 1), swing)
            # LAID BACK: those at its sides turn to the rear, for the back's own lean brings that along the ground.
            aside = np.degrees(np.arctan2(flat[0], flat[1]))
            if n == 0:
                turn = about((0, 0, 1), 0.75 * aside * max(pose.laid, 0) - 0.3 * aside * pose.spread) @ turn
            name = f"back_{k + 1}_{n + 1}"
            hang(name, turn)
            if pose.floor:
                _lies_on_the_floor(name, PLACE[f"back_{k + 1}_{n + 2}"] - PLACE[name] if n < 2 else 0.8 * way, turns, place)
    for k in range(HIPS):
        for n in range(2):
            hang(f"hip_{k + 1}_{n + 1}", turned((0 if n else -0.75 * pose.lean[0]) + 26 * pose.laid - 8 * pose.curl + 7 * pose.wave * np.sin(2.3 * k + n), 5 * pose.wave * np.cos(1.7 * k + n), 0))


def _shut_the_mouth(pose, turn, place):
    away, back, side = mouth_axes()
    for d in range(len(DEPTHS)):
        shut = pose.mouth[d]
        for k in range(PETALS):
            a = 2 * np.pi * k / PETALS
            name = f"mouth_{d + 1}_{k + 1}"
            inward = -(MOUTH_WIDE * np.cos(a) * side + MOUTH_HIGH * np.sin(a) * back) * (1.0 if d == 0 else 0.62)
            # DRAWN TOGETHER, and pushed out a little like a sack's opening; torn open, it goes the other way and the teeth stand up.
            goes = inward * 0.60 * shut + away * (2.5 * shut if d == 0 else 1.5 * shut)
            tangent = np.cross(away, -inward)
            turn[name] = turn["head"] @ about(tangent, -26 * shut)
            place[name] = place["head"] + turn["head"] @ (PLACE[name] + goes - PLACE["head"])


# the movements ----------------------------------------------------------------------------------------------------------


def ease(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)


def swell(t, rises, holds, falls):
    """0, up to 1 between the first two times, there until the third is over, and back."""
    return float(ease((t - rises[0]) / max(rises[1] - rises[0], 1e-6)) * (1 - ease((t - holds) / max(falls - holds, 1e-6))))


def along(keys, t):
    """Between poses at set times, each reached softly: [(time, pose), ...]."""
    if t <= keys[0][0]:
        return keys[0][1]
    for (a, first), (b, then) in zip(keys, keys[1:], strict=False):
        if t < b:
            return mixed(first, then, float(ease((t - a) / (b - a))))
    return keys[-1][1]


STAND = Pose()


def idle(t, whole=4.0):
    """It hangs between its arms and breathes; the rings of teeth work, the inner ones a moment later; once it goes still and listens."""
    a = 2 * np.pi * t / whole
    listens = swell(t / whole, (0.52, 0.60), 0.80, 0.90)
    breath, works = np.sin(2 * a), 1 - 0.85 * listens
    rings = [0.34 + 0.30 * works * np.sin(3 * a - late) + 0.10 * listens for late in (0.0, 0.85)]
    return changed(STAND, body=(2.0 * np.sin(a) * works, 24 + 0.8 * breath, 59 + 1.6 * breath * works), lean=(42 + 1.6 * breath, 2.2 * np.sin(a) * works, 0),
                   back=(14 - 1.5 * breath, 0, 5 * listens), head=(-26 - 2 * breath - 7 * listens, 9 * listens, 3 * np.sin(a) * works + 27 * listens),
                   mouth=tuple(rings), wave=float(np.sin(a) * works), curl=0.25 + 0.15 * float(np.sin(a + 1)) + 0.3 * listens, fingers=(-34 + 5 * np.sin(2 * a + 1), -34 + 5 * np.sin(2 * a)))


#: When in a stride each limb lands, as a share of it, and how far before its joint: both feet together, then the weak arm, then the strong one.
STRIDE = 1.0 / 3.0
LANDS = {"foot_l": 0.00, "foot_r": 0.10, "hand_l": 0.43, "hand_r": 0.55}
#: How far a limb is carried along the ground, in cm: the strong arm reaches further, the thin leg is late and short.
REACHES = {"foot_l": 84.0, "foot_r": 66.0, "hand_l": 70.0, "hand_r": 86.0}
UNDER = {"foot_l": (17.0, 16.0, 9.0), "foot_r": (-16.0, 24.0, 9.0), "hand_l": (36.0, -17.0, 20.0), "hand_r": (-38.0, -25.0, 20.0)}
HIGH = {"foot_l": 24.0, "foot_r": 11.0, "hand_l": 24.0, "hand_r": 32.0}


def step(name, share, speed=RUN_SPEED, stride=STRIDE):
    """Where a hand or a foot is: on the ground it goes back exactly as fast as the creature runs, then it is thrown forward."""
    x, y, z = UNDER[name]
    reach = REACHES[name]
    down = reach / (speed * stride)
    p = (share - LANDS[name]) % 1.0
    if p < down:
        return np.array((x, y - reach / 2 + speed * stride * p, z)), 0.0
    q = (p - down) / (1 - down)
    # THE SPEED IS THE SAME at both ends of the throw, so the limb neither stops nor jumps where it leaves the ground and lands.
    rate = speed * stride * (1 - down)
    h = ((1 + 2 * q) * (1 - q) ** 2, q * (1 - q) ** 2, q * q * (3 - 2 * q), q * q * (q - 1))
    forward = h[0] * (y + reach / 2) + h[1] * rate + h[2] * (y - reach / 2) + h[3] * rate
    return np.array((x * (1 - 0.12 * np.sin(np.pi * q)), forward, z + HIGH[name] * np.sin(np.pi * q) ** 1.2)), float(np.sin(np.pi * q))


def run(t, afraid=0.0):
    """A gallop on all fours, three strides a second and uneven: it is thrown forward by the hind legs and caught by the strong arm."""
    share = t / STRIDE % 1.0
    a = 2 * np.pi * share
    at, up = {}, {}
    for name in LANDS:
        at[name], up[name] = step(name, share)
    # STRETCHED after the hind legs have pushed (0.3), drawn together after the arms have (0.85).
    stretch = np.cos(a - 2 * np.pi * 0.30)
    height = 58 + 6.5 * np.cos(2 * (a - 2 * np.pi * 0.33)) + 2.0 * np.sin(a)
    mouth = [0.10 + 0.22 * np.sin(a + 0.6 - late) for late in (0.0, 0.9)]
    return Pose(body=(2.4 * np.sin(a + 2.2), 20 + 5 * stretch, height), lean=(47 + 13 * np.sin(a - 0.5), -7 * np.sin(a + 2.6), 3.5 * np.sin(a + 2.6)),
                back=(12 - 20 * stretch, 0, -4 * np.sin(a + 2.6)), head=(-30 - 10 * np.sin(a - 0.9) + 7 * stretch - 6 * afraid, 0, 0),
                hand_l=tuple(at["hand_l"]), hand_r=tuple(at["hand_r"]), foot_l=tuple(at["foot_l"]), foot_r=tuple(at["foot_r"]),
                hands=(62 * up["hand_l"], 72 * up["hand_r"]), feet=(46 * up["foot_l"], 58 * up["foot_r"]), fingers=(-30 + 66 * up["hand_l"], -30 + 72 * up["hand_r"]),
                mouth=tuple(m * (1 - afraid) + 0.8 * afraid for m in mouth), laid=0.55 + 0.45 * afraid + 0.10 * float(stretch), curl=0.15 * (1 - afraid), wave=0.5 * float(np.sin(a)) * (1 - 0.6 * afraid))


def rake(strike, kind):
    """Gnaw: the strong arm is drawn back, tears across what stands before it, and the mouth follows; `kind` says from where."""
    # drawn back, at the blow, after it: the strong hand; the body's place; its lean; the back; the head.
    ways = {
        "across": (((-66, 4, 74), (-20, -82, 40), (34, -58, 30)), ((-5, 30, 58), (4, 4, 56)), ((40, -9, -16), (50, 8, 16))),
        "down": (((-40, -8, 122), (-22, -84, 34), (-16, -52, 22)), ((-2, 32, 64), (0, 2, 52)), ((28, -4, -7), (58, 3, 6))),
        "both": (((-60, -4, 88), (-24, -80, 44), (4, -50, 26)), ((0, 32, 62), (0, -2, 54)), ((32, 0, 0), (56, 0, 0))),
    }
    (drawn, hits, ends), (back, front), (one, two) = ways[kind]
    left = {"both": ((60, -4, 88), (24, -80, 44), (-2, -52, 26))}.get(kind, (STAND.hand_l,) * 3)

    def at(t):
        keys = [(0.0, STAND),
                (strike * 0.62, changed(STAND, body=back, lean=one, head=(-30, 0, 6), hand_r=drawn, hand_l=left[0], hands=(20 if kind == "both" else 0, 40), fingers=(-34, -24), mouth=(-0.10, 0.10), curl=0.8)),
                (strike, changed(STAND, body=front, lean=two, head=(-34, 0, -6), hand_r=hits, hand_l=left[1], hands=(30 if kind == "both" else 0, 34), fingers=(-34, 34), mouth=(-0.32, -0.22), laid=0.35)),
                (strike + 0.13, changed(STAND, body=front, lean=two, back=(18, 0, 6), head=(-22, 0, -4), hand_r=ends, hand_l=left[2], hands=(20 if kind == "both" else 0, 16), fingers=(-30, 44), mouth=(0.80, 0.35), laid=0.2)),
                (strike + 0.24, changed(STAND, body=front, lean=two, back=(16, 0, 2), head=(-20, 0, 0), hand_r=ends, hand_l=left[2], hands=(0, 6), mouth=(0.55, 0.85))),
                (0.8, STAND)]
        return along(keys, t)

    return at


FLAT = Pose(body=(0, 22, 19), lean=(74, 0, 0), back=(8, 0, 0), head=(-18, 6, 14), hand_l=(66, -34, 7), hand_r=(-70, -22, 7), foot_l=(34, 46, 9), foot_r=(-30, 62, 9),
            hands=(-72, -80), feet=(40, 60), fingers=(-8, -4), mouth=(0.9, 0.9), laid=1.0)
ON_ITS_SIDE = Pose(body=(8, 20, 26), lean=(70, 84, 30), back=(20, 0, 0), head=(14, 12, 10), hand_l=(84, -36, 8), hand_r=(34, -66, 8), foot_l=(34, 66, 9), foot_r=(-6, 62, 14),
                   hands=(-76, -74), feet=(62, 66), fingers=(10, 8), mouth=(0.85, 0.85), laid=0.5, curl=0.3, more={"upperarm_r": (-0.2, -1.0, 0.5), "thigh_r": (-0.6, -0.8, 0.0), "thigh_l": (0.6, -0.8, 0.0)})
ON_ITS_BACK = Pose(body=(-4, 16, 24), lean=(-74, -8, 0), back=(2, 0, 0), head=(12, 0, -10), hand_l=(74, 22, 8), hand_r=(-72, 12, 8), foot_l=(34, -34, 10), foot_r=(-30, -26, 9),
                   hands=(-80, -70), feet=(-50, -40), fingers=(16, 30), mouth=(0.8, 0.8), curl=1.0, more={"upperarm_l": (0.6, 0.8, 0.0), "upperarm_r": (-0.6, 0.8, 0.0)})


def dying(kind):
    """Down within half a second. The mouth shuts ring by ring, and the tentacles twitch for a second longer."""
    first, last = {
        # the arms give way and the body falls between them
        "arms": (changed(STAND, body=(0, 20, 48), lean=(56, 0, 0), head=(-44, 0, 0), hand_l=(58, -30, 18), hand_r=(-62, -26, 18), mouth=(-0.35, -0.25), curl=1.0), FLAT),
        # the thin leg breaks away and it falls on its side, drawn together
        "side": (changed(STAND, body=(8, 24, 46), lean=(48, 30, 8), head=(-36, 0, -14), hand_r=(-24, -46, 44), mouth=(-0.35, -0.1), curl=0.9), ON_ITS_SIDE),
        # thrown back
        "back": (changed(STAND, body=(0, 34, 62), lean=(4, -4, 0), head=(-10, 0, 10), hand_l=(56, -36, 74), hand_r=(-60, -28, 84), foot_l=(20, 2, 9), mouth=(-0.35, -0.3), spread=1.0), ON_ITS_BACK),
    }[kind]

    def at(t):
        pose = along([(0.0, STAND), (0.16, first), (0.42, last), (0.52, changed(last, body=tuple(np.asarray(last.body) + (0, 0, 2.5)))), (0.62, last)], t)
        shut = [-0.3 + 1.25 * float(ease((t - begins) / 0.35)) if t > 0.16 else m for begins, m in zip((0.30, 0.55), pose.mouth, strict=True)]
        dies = np.clip(1 - (t - 0.5) / 1.0, 0, 1) if t > 0.5 else 0.0
        return changed(pose, mouth=tuple(shut), wave=float(dies * np.sin(t * 34) * 0.9), curl=pose.curl + 0.4 * float(dies * np.sin(t * 27)))

    return at


def climbing(t, whole=1.5):
    """Out of the ground: the strong hand, then the other, then the body is hauled up between them and the legs follow."""
    deep = changed(STAND, floor=False, body=(0, 34, -78), lean=(8, 0, 0), head=(-30, 0, 0), hand_l=(30, -6, -30), hand_r=(-30, -8, -30), foot_l=(16, 34, -140), foot_r=(-16, 34, -140), mouth=(0.8, 0.8), laid=1.0)
    keys = [(0.0, deep), (0.16, changed(deep, hand_r=(-30, -30, 46), hands=(0, 60), fingers=(20, -20))), (0.28, changed(deep, hand_r=(-38, -46, 20), body=(0, 34, -70))),
            (0.44, changed(deep, hand_r=(-38, -46, 20), hand_l=(32, -28, 44), hands=(60, 0), body=(-4, 34, -58), lean=(12, -8, 0))),
            (0.54, changed(deep, hand_r=(-38, -46, 20), hand_l=(40, -40, 20), body=(-4, 32, -48), lean=(16, -6, 0), mouth=(-0.2, 0.2))),
            (0.95, changed(STAND, body=(-3, 14, 30), lean=(52, -8, 4), head=(-40, 0, 0), hand_r=(-38, -46, 20), hand_l=(40, -40, 20), foot_l=(20, 30, -20), foot_r=(-18, 36, -34), mouth=(-0.35, -0.25), laid=0.5)),
            (1.18, changed(STAND, body=(0, 20, 50), lean=(46, 4, 0), hand_r=(-40, -40, 20), foot_l=(22, 6, 9), foot_r=(-18, 36, 4), feet=(0, 30), mouth=(0.1, -0.1))), (whole, STAND)]
    return along(keys, t)


def struck(way):
    """A short push away from where the blow came from; the body gives and the hands stay on the ground."""
    dx, dy, roll, pitch, yaw = {"front": (0, 13, 0, -17, 0), "back": (0, -12, 0, 13, 0), "left": (-12, 2, -17, 0, -14), "right": (12, 2, 17, 0, 14)}[way]

    def at(t):
        gone = ease(t / 0.07) * (1 - ease((t - 0.09) / 0.26))
        return changed(STAND, body=(dx * gone, 24 + dy * gone, 60 - 5 * gone), lean=(42 + pitch * gone, roll * gone, yaw * gone * 0.4),
                       head=(-26 - 1.3 * pitch * gone, -0.8 * roll * gone, -yaw * gone), mouth=(0.3 - 0.55 * gone, 0.3 - 0.5 * ease((t - 0.03) / 0.08) * (1 - ease((t - 0.13) / 0.24))), curl=0.9 * gone, spread=0.6 * gone)

    return at


def stunned(t, whole=1.6):
    """It sways on its arms and does not know where it is; the mouth hangs open."""
    a = 2 * np.pi * t / whole
    return changed(STAND, body=(6 * np.sin(a), 24 + 2 * np.cos(a), 50 + 1.5 * np.cos(2 * a)), lean=(50, 7 * np.sin(a), 0), head=(2 + 6 * np.cos(a), 16 * np.sin(a + 0.6), 14 * np.sin(a + 0.4)),
                   hand_l=(52, -24, 18), hand_r=(-54, -28, 18), mouth=(-0.12 + 0.06 * np.sin(a), -0.05 + 0.06 * np.sin(a - 1)), curl=-0.5, wave=0.4 * float(np.sin(a)))


def knocked_down(t, whole=0.9):
    """On its back, the limbs beating the air."""
    a = 2 * np.pi * t / whole
    p = ON_ITS_BACK
    return changed(p, more={}, body=(p.body[0], p.body[1], p.body[2] + 1.5 * np.sin(2 * a)), lean=(-66 + 3 * np.sin(2 * a), -10 + 9 * np.sin(a), 0), hand_l=(50 + 9 * np.cos(a), 6 + 16 * np.sin(a), 56 + 12 * np.sin(a + 1)),
                   hand_r=(-54 - 8 * np.sin(a), 10 - 18 * np.sin(a), 60 + 14 * np.cos(a)), foot_l=(24, -26 + 10 * np.sin(2 * a), 40 + 9 * np.cos(2 * a)), foot_r=(-20, -28 - 9 * np.sin(2 * a), 36 + 8 * np.sin(2 * a + 1)),
                   mouth=(0.25 + 0.4 * np.sin(2 * a), 0.25 + 0.4 * np.sin(2 * a - 0.8)), curl=0.9, wave=float(np.sin(a)))


def dragged(t, whole=0.6):
    """Pulled forward against its will: the body lies back, all four scrape over the floor before it."""
    a = 2 * np.pi * t / whole
    return Pose(body=(1.5 * np.sin(2 * a), 34, 40 + 1.2 * np.sin(4 * a)), lean=(24 + 3 * np.sin(2 * a), 4 * np.sin(a), 5 * np.sin(a)), back=(26, 0, 0), head=(-30, 0, 12 * np.sin(a)),
                hand_l=(40, -34 + 6 * np.sin(2 * a), 18), hand_r=(-44, -40 + 6 * np.sin(2 * a + 1.5), 18), foot_l=(24, -14 + 4 * np.sin(2 * a + 2), 9), foot_r=(-22, -6 + 4 * np.sin(2 * a + 3), 9),
                hands=(-24, -28), feet=(-22, -26), fingers=(-10, -14), mouth=(-0.2, -0.1), spread=0.9, curl=0.4, wave=0.8 * float(np.sin(2 * a)))


# HOW IT CLINGS. Its middle is at nought and what it holds lies along z before it, as thick as a thigh at the size it is drawn there.
HOLDS = Pose(floor=False, body=(0, 30, -24), lean=(12, 0, 0), back=(30, 0, 0), head=(18, 0, 0), hand_l=(16, -40, 18), hand_r=(-14, -44, 6), foot_l=(17, -22, -52), foot_r=(-16, -26, -58),
             hands=(20, 20), feet=(-50, -50), fingers=(62, 66), mouth=(0.05, 0.2), laid=-1.7, curl=-1.0, spread=0.3, more={"thigh_l": np.array((1, -0.3, 0.6)), "thigh_r": np.array((-1, -0.3, 0.6))})


def springing(t, whole=0.25):
    """At the player, mouth first: the body stretches, the tentacles come forward, and it takes hold."""
    flies = Pose(floor=False, body=(0, 26, -8), lean=(66, 0, 0), back=(-10, 0, 0), head=(-34, 0, 0), hand_l=(38, -62, 4), hand_r=(-42, -70, 8), foot_l=(20, 86, -10), foot_r=(-18, 92, -16), hands=(-50, -56), feet=(80, 84),
                 fingers=(-18, -22), mouth=(-0.40, -0.35), spread=0.6, laid=-1.9)
    out = along([(0.0, changed(flies, hand_l=(40, -20, -20), hand_r=(-42, -18, -20), mouth=(0.1, 0.1))), (0.10, flies), (whole, changed(HOLDS, more={}))], t)
    return changed(out, more={name: np.asarray((s * 0.45, -1.0, 0.25)) * (1 - t / whole) + HOLDS.more[name] * (t / whole) for name, s in (("thigh_l", 1), ("thigh_r", -1))})


def clinging(t, whole=1.2):
    """Holding on and gnawing slowly: shut, torn, shut again, the deeper teeth a moment after the outer ones."""
    a = 2 * np.pi * t / whole
    bites = [0.30 + 0.45 * np.sin(a - late) for late in (0.0, 0.9)]
    return changed(HOLDS, head=(18 + 7 * np.sin(a), 5 * np.sin(a), 0), back=(30 + 3 * np.sin(a), 0, 0), mouth=tuple(bites), wave=0.35 * float(np.sin(a)), fingers=(62 + 5 * np.sin(a), 66 - 5 * np.sin(a)))


def letting_go(t, whole=0.7):
    """In the light it lets go, draws together and falls: the game turns it grey and lets it fall apart."""
    ball = Pose(floor=False, body=(0, 34, -20), lean=(70, 0, 0), back=(66, 0, 0), head=(24, 0, 0), hand_l=(20, -6, -12), hand_r=(-20, -8, -16), foot_l=(14, 0, -34), foot_r=(-13, 4, -38), hands=(70, 70), feet=(40, 40), fingers=(70, 70), mouth=(1.0, 1.0), curl=1.8)
    torn = changed(HOLDS, body=(0, 42, -20), lean=(-6, 0, 0), head=(-16, 0, 0), hand_l=(46, -20, 26), hand_r=(-48, -16, 30), mouth=(-0.4, -0.35), spread=1.0, laid=-0.4, curl=1.0, more={})
    return along([(0.0, changed(HOLDS, more={})), (0.12, torn), (0.45, ball), (whole, ball)], t)


RAKES = ((0.242, "across"), (0.276, "down"), (0.276, "both"), (0.278, "across"), (0.308, "down"))
#: Every movement: what makes it, how long it is in seconds, whether it goes round, and pictures a second.
CLIPS = {
    "Idle": (idle, 4.0, True, 30), "Run": (run, STRIDE, True, 60), "Run_Afraid": (lambda t: run(t, 1.0), STRIDE, True, 60),
    # EACH STRIKES WHEN THE SWING IT STANDS FOR DID, the five of `ACataclysmImpCharacter`: the blow falls by those times.
    **{f"Rake_{k + 1}": (rake(strike, kind), 0.8, False, 30) for k, (strike, kind) in enumerate(RAKES)},
    "Death_Arms": (dying("arms"), 1.7, False, 30), "Death_Side": (dying("side"), 1.7, False, 30), "Death_Back": (dying("back"), 1.7, False, 30),
    "Climb": (climbing, 1.5, False, 30), "Struck_Front": (struck("front"), 0.36, False, 30), "Struck_Back": (struck("back"), 0.36, False, 30),
    "Struck_Left": (struck("left"), 0.36, False, 30), "Struck_Right": (struck("right"), 0.36, False, 30), "Stunned": (stunned, 1.6, True, 30),
    "Down": (knocked_down, 0.9, True, 30), "Dragged": (dragged, 0.6, True, 30), "Cling_Spring": (springing, 0.25, False, 60),
    "Cling": (clinging, 1.2, True, 30), "Cling_LetGo": (letting_go, 0.7, False, 30),
}


def pictures_of(name):
    """The poses of a movement, one for each picture of it, the last one included; one that goes round ends as it began."""
    make, long, goes_round, rate = CLIPS[name]
    count = round(long * rate)
    return [solve(make(0.0 if goes_round and k == count else long * k / count)) for k in range(count + 1)]


# what hangs on which bone ----------------------------------------------------------------------------------------------


def mouth_shares(points):
    """How much of each point hangs on each mouth bone: (names, points x bones). Nought far from the mouth."""
    away, back, side = mouth_axes()
    off = np.asarray(points, float) - MOUTH_MIDDLE
    deep = -(off @ away)
    x, y = off @ side / MOUTH_WIDE, off @ back / MOUTH_HIGH
    far = np.hypot(x, y)
    # ALL OF THE LIP and of the hollow below it, and less of the skin the further it lies outside; nothing of the creature's back.
    whole = (1 - ease((far - 1.12) / 0.55)) * (1 - ease((deep - 24) / 10)) * (1 - ease((-deep - 14) / 8))
    turn = (np.arctan2(y, x) / (2 * np.pi) * PETALS) % PETALS
    first = np.floor(turn).astype(int) % PETALS
    part = ease(turn - np.floor(turn))
    lower = ease((deep - 3) / 8)
    out = np.zeros((len(off), PETALS * len(DEPTHS)))
    rows = np.arange(len(off))
    for d, much in ((0, 1 - lower), (1, lower)):
        out[rows, d * PETALS + first] += whole * much * (1 - part)
        out[rows, d * PETALS + (first + 1) % PETALS] += whole * much * part
    return [f"mouth_{d + 1}_{k + 1}" for d in range(len(DEPTHS)) for k in range(PETALS)], out


def row_for(point, kind="back"):
    """Which row of tentacle bones a tentacle that begins at this point hangs on: the one that begins nearest."""
    count = BACK if kind == "back" else HIPS
    return min((f"{kind}_{k + 1}" for k in range(count)), key=lambda name: float(np.linalg.norm(PLACE[f"{name}_1"] - point)))


def row_shares(name, along_it):
    """How a tentacle's points, `along_it` from 0 at its root to 1 at its end, hang on the bones of its row; the rest hangs on the body."""
    count = 3 if name.startswith("back") else 2
    ends = (0.02, 0.34, 0.64)[:count] if count == 3 else (0.02, 0.45)
    reached = np.stack([ease((np.asarray(along_it, float) - at) / 0.16) for at in ends], 1)
    out = reached.copy()
    out[:, :-1] -= reached[:, 1:]
    return [f"{name}_{k + 1}" for k in range(count)], out


def moved(points, shares, names, bones):
    """Where points go in a pose, as the game works it out: each bone moves them, and what they get is the mean by their shares."""
    points, out = np.asarray(points, float), 0.0
    for k, name in enumerate(names):
        if shares[:, k].any():
            turn, place = bones[name]
            out = out + shares[:, k : k + 1] * ((points - PLACE[name]) @ turn.T + place)
    return out
