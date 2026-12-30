"""The Nailer's movements in numbers. He is long, stiff and dry: his joints catch and let go, and only the arm that throws is quick.

`CLIPS`: name to (how he stands at a time, seconds, whether it repeats, pictures for each second). In `Nails` the three nails stand in the floor at 0.8, 1.4 and 2.0 s,
so each leaves his hand `FLIES` earlier, and between two throws he tears the next one out of his right shoulder. The chains strike at 3.3 s.
"""

from __future__ import annotations

from dataclasses import replace

import numpy as np
from bearer_clips import BACK, UP, _lifted, _step, along, kept_up, reaching, shifted, swell
from bearer_rig import SIDES, Pose, _between, _shortest
from moving import angles, ease, turned
from nailer_rig import solve

SPEED, STRIDE = 300.0, 0.66
STAND_AT, FLIES, PULL = (0.8, 1.4, 2.0), 0.14, 3.3
THROWS = tuple(round(k - FLIES, 3) for k in STAND_AT)
#: When he takes hold of the next nail: after each throw but the last at once, after the last only when the chains have struck.
TAKES = (THROWS[0] + 0.23, THROWS[1] + 0.23, 3.98)
NAILS = 4.6


def stand(**more):
    """How he waits: the nail in his fist beside his face, the other arm hanging by its chain. Every movement begins and ends here."""
    return shifted(Pose(body=(0, 0, -1), hand_L=(-5, -17, -41), wrist_L=(14, 0, 8), elbows=(-18, 0)), **more)


def gripping(man, pose, s, place, rounds=4):
    """The same pose with the middle of a fist, not the wrist, at a place in the room."""
    for _ in range(rounds):
        bones = solve(man, pose)
        pose = reaching(man, pose, **{s: np.asarray(place, float) - bones[f"hand_{s}"][0] @ man.fist[s]})
    return pose


def aiming(man, pose, way, most=48.0):
    """The same pose with the wrist turned so that the nail in the fist points along `way`, as far as a wrist can."""
    fore, way = solve(man, pose)["lowerarm_L"][0], np.asarray(way, float)
    way = fore.T @ (way / np.linalg.norm(way))
    far = np.degrees(np.arccos(np.clip(man.nail["hand"][1] @ way, -1, 1)))
    return replace(pose, wrist_L=angles(_between(np.eye(3), _shortest(man.nail["hand"][1], way), min(1.0, most / max(far, 1e-6)))))


def at_the_nail(man, pose, down=9.0):
    """His left fist round the nail in his right shoulder, `down` below its head."""
    bones = solve(man, pose)
    turn, head = bones["nail_next"]
    return gripping(man, pose, "L", head + turn @ man.nail["next"][1] * down)


def _lifts(man, pose, rounds=24):
    """How far a pose has to be lifted so that no part of him, no nail in his back and not the one in his fist sinks into the floor."""
    trunk, feet, hands = 0.0, np.zeros((2, 3)), np.zeros(2)
    for _ in range(rounds):
        bones = solve(man, _lifted(man, pose, trunk, feet, hands))
        sunk = {k: max(0.0, -float((q @ bones[k][0].T + bones[k][1])[:, 2].min())) for k, q in man.hull.items()}
        trunk += max(sunk[k] for k in sunk if k.split("_")[0] in ("pelvis", "waist", "chest", "neck", "head", "collar", "upperarm", "thigh"))
        for k, s in enumerate(SIDES):
            knee, sole = sunk[f"shin_{s}"], max(sunk[f"foot_{s}"], sunk[f"toes_{s}"]) * float(ease(pose.limp / 0.3))
            feet[k] += (0, BACK * knee, UP * knee + 0.9 * sole)
            hands[k] += 0.8 * max(sunk[f"hand_{s}"], sunk[f"lowerarm_{s}"])
    return np.concatenate(([trunk], feet.ravel(), hands))


def lying_free(clip, whole, repeats=False):
    return kept_up(clip, whole, repeats, lifts=_lifts)


def steps(keys, t, whole, *which):
    """`along` with feet that stand: one is only moved in its own steps (foot, from, to, how high), and between two of them it stays where it is."""
    pose = along(keys, t)
    for s in SIDES:
        name, mine = f"foot_{s}", [k[1:] for k in which if k[0] == s]
        if not mine:
            continue
        place = np.array(getattr(along(keys, 0), name), float)
        for k, (start, end, high) in enumerate(mine):
            if t <= start:
                break
            goal = np.array(getattr(along(keys, mine[k + 1][0] if k + 1 < len(mine) else whole), name), float)
            x = min((t - start) / (end - start), 1.0)
            place = place + (goal - place) * float(ease(x)) + (0, 0, high * float(np.sin(np.pi * x) ** 0.7))
        pose = replace(pose, **{name: tuple(place)})
    return pose


# waiting and going ---------------------------------------------------------------------------------------------------------


def waiting(man, t, whole=4.0):
    """He hardly breathes. His weight goes over from one leg to the other; twice his head jerks to one side, as if a string were pulled, and the fist weighs the nail."""
    a = 2 * np.pi * t / whole
    sway, breath = np.sin(a), np.sin(2 * a)
    jerk, back = swell(t, 1.10, (1.19, 1.24), 1.75), swell(t, 2.95, (3.03, 3.10), 3.60)
    weighs = swell(t, 2.0, (2.25, 2.35), 2.8)
    return stand(
        body=(5.0 * sway, 1.5 * breath, -1.4 - 1.2 * np.cos(2 * a)), lean=(1.5 * breath, -3.5 * sway, 4 * np.sin(a - 0.5)),
        waist=(1.5 * np.sin(2 * a - 0.5), 3.5 * sway, -3 * np.sin(a - 0.4)), chest=(-2.5 * breath + 3 * jerk, 2.5 * np.sin(a - 0.4) + 3 * back, -6 * np.sin(a - 0.5) + 4 * jerk),
        neck=(2 * breath, -7 * jerk + 6 * back, 8 * jerk - 6 * back), head=(3 * np.sin(2 * a - 0.7) + 4 * jerk, -15 * jerk + 13 * back, 6 * np.sin(a + 0.7) + 12 * jerk - 9 * back),
        shrug_L=(0, 1.5 * breath + 2 * weighs), shrug_R=(0, 1.5 * np.sin(2 * a - 0.4) + 4 * jerk),
        hand_L=(2 * np.sin(a - 0.8), 3 * np.sin(a - 0.6), 3 * breath + 11 * weighs), wrist_L=(-16 * weighs + 4 * np.sin(2 * a), 0, 0), hand_R=(3 * np.sin(a - 1.0), 4 * np.sin(a - 1.1), 2 * breath + 3 * jerk), wrist_R=(5 * np.sin(a - 1.4), 6 * jerk, 0),
    )  # fmt: skip


def walking(man, t, whole=STRIDE, speed=SPEED, stands=0.55, low=-8.0, high=9.0, wild=1.0):
    """Stiff in the knees, so that the hips have to swing each leg past the other; the trunk goes against them in one piece and the head drops at every step."""
    q = t / whole
    a = 2 * np.pi * q  # at nought the left foot lands
    (foot_l, heel_l), (foot_r, heel_r) = _step(man, "L", q, stands, speed, whole, high, 3.0, 13), _step(man, "R", q + 0.5, stands, speed, whole, high, 3.0, 13)
    side, twice = np.sin(a - 0.35), np.cos(2 * a - 1.0)
    return stand(
        body=(4.0 * side * wild, -3 + 2.0 * np.sin(2 * a), low - 2.8 * twice), lean=(7 + 2 * np.sin(2 * a - 0.5), 6.0 * np.sin(a + 0.2), -11.0 * np.cos(a)),
        waist=(3 - 1.0 * twice, -5.0 * np.sin(a - 0.1), 10.0 * np.cos(a)), chest=(3 - 3.0 * np.sin(2 * a - 1.2) * wild, -5.0 * np.sin(a - 0.4), 11 * np.cos(a - 0.30)),
        neck=(-4 + 4 * np.sin(2 * a - 1.4), 3 * np.sin(a - 0.6), -6 * np.cos(a - 0.35)), head=(-4 + 7 * np.sin(2 * a - 2.0) * wild, 7 * np.sin(a - 0.9), -6 * np.cos(a - 0.6)),
        shrug_L=(2.5 * np.cos(a), 2 * twice), shrug_R=(-2.5 * np.cos(a), 2 * twice), hand_L=(0, 7 * np.cos(a - 0.4), 5 * np.sin(2 * a - 1.2)), hand_R=(-5, -20 * np.cos(a - 0.45), 5 + 6 * np.abs(np.cos(a - 0.45))),
        wrist_L=(5 * np.sin(2 * a - 1.6), 0, 0), wrist_R=(12 * np.cos(a - 1.0), 0, 0), foot_L=foot_l, foot_R=foot_r, heels=(heel_l, heel_r), outward=(2, 2),
    )  # fmt: skip


def afraid(man, t, whole=0.54):
    """He runs from something: bent forward, his free arm before his chest, the head turned back over his shoulder."""
    a = 2 * np.pi * t / whole
    pose = walking(man, t, whole, SPEED, 0.48, -13.0, 16.0, 1.5)
    return shifted(pose, lean=(8, 0, 0), chest=(3, 0, 8), neck=(-6, 5, 16 + 4 * np.sin(a)), head=(-6, 9, 26 + 6 * np.sin(a - 0.5)), hand_L=(-6, -4, 6), hand_R=(16, -22, 32), shrug_L=(0, 4), shrug_R=(3, 4))


# his nails -------------------------------------------------------------------------------------------------------------------


def _hauling(man, pose, right, left):
    """The same pose with both fists at places seen from his chest: across, ahead (minus) and up, whichever way he leans."""
    turn, at = solve(man, pose)["chest"]
    for s, place in (("R", right), ("L", left)):
        pose = gripping(man, pose, s, at + turn @ np.array(place, float))
    return pose


def _stretched(man, pose, far=0.96):
    """The same pose with both arms stretched out ahead of him and a little down, to where the nails stand."""
    for s, way in (("R", (0.0, -1.0, -0.62)), ("L", (-0.22, -1.0, -0.26))):
        way = np.array(way) / np.linalg.norm(way)
        long = sum(np.linalg.norm(man.J[f"{b}_{s}"] - man.J[f"{a}_{s}"]) for a, b in (("upperarm", "lowerarm"), ("lowerarm", "hand")))
        pose = reaching(man, pose, **{s: solve(man, pose)[f"upperarm_{s}"][1] + way * long * far})
    return pose


#: His feet from the last throw to the next nail: when one leaves the floor, when it stands again, where, how high it goes and how its heel stands.
FEET = {
    "L": ((2.20, 2.44, (5, 15, 0), 6, 4), (PULL + 0.04, 3.56, (8, 42, 0), 8, 6), (3.74, TAKES[2] - 0.03, (0, 0, 0), 9, 0)),
    "R": ((2.44, 2.66, (-2, -1, 0), 5, -6), (3.56, 3.76, (0, -15, 0), 6, 12)),
}


def _footing(pose, t):
    """Every step he makes for the pull is a step: between two of them a foot stays where it is."""
    if not FEET["L"][0][0] <= t <= TAKES[2]:
        return pose
    start = {"L": (np.zeros(3), 4.0), "R": (np.array((0.0, -15.0, 0.0)), 14.0)}
    heels = []
    for s in SIDES:
        place, heel = start[s]
        for go, there, goal, high, tip in FEET[s]:
            x = min(max((t - go) / (there - go), 0.0), 1.0)
            place = place + (np.array(goal, float) - place) * float(ease(x)) + (0, 0, high * float(np.sin(np.pi * x) ** 0.7))
            heel += (tip - heel) * float(ease(x))
        pose = replace(pose, **{f"foot_{s}": tuple(place)})
        heels.append(heel)
    # over the first and the last moments the heels come from the poses before and after
    share = float(min(1, (t - FEET["L"][0][0]) / 0.12, (TAKES[2] - t) / 0.03))
    return replace(pose, heels=tuple((1 - share) * a + share * b for a, b in zip(pose.heels, heels, strict=True)))


def nails(man, t, whole=NAILS):
    """Three throws. Each comes out of the whole body: the hind leg, the hips, then the shoulder, last the wrist. Between them the fist strikes up to his own shoulder and tears out the next nail; that tears his shoulder up and his head aside. Then both hands go into the chain, he sinks back into it with stretched arms, and at 3.3 s he throws his whole weight over backwards, tears both fists to his ribs and has to catch himself with half a step."""
    coil = stand(body=(2, 13, -7), lean=(-7, 3, 13), waist=(-5, 3, 9), chest=(-9, 4, 17), neck=(2, -3, -17), head=(4, -4, -16), shrug_L=(-5, 5), shrug_R=(4, -1), hand_L=(4, 24, 36), wrist_L=(-26, 0, 0), elbows=(12, 0), hand_R=(-10, -26, 18), foot_R=(0, -5, 3), heels=(-3, 6))
    coil = aiming(man, coil, (0.10, -1, 0.30))
    lets = stand(body=(-1, -13, -9), lean=(8, -2, -12), waist=(7, -3, -13), chest=(10, -4, -22), neck=(-5, 2, 16), head=(-9, 3, 15), shrug_L=(8, 2), shrug_R=(-4, 0), wrist_L=(18, 0, 0), elbows=(6, 0), hand_R=(-13, 18, 6), foot_R=(0, -15, 0), heels=(24, -4))
    lets = aiming(man, gripping(man, lets, "L", (10, -78, 196)), (-0.10, -1, -0.10))
    lets = aiming(man, gripping(man, lets, "L", (10, -78, 196)), (-0.10, -1, -0.10))
    ends = shifted(lets, body=(-1, -4, -3), lean=(5, -2, -6), waist=(4, 0, -4), chest=(5, -2, -8), neck=(-3, 0, 5), head=(-6, 4, 5), wrist_L=(26, 0, 0), hand_R=(-3, 10, 4), heels=(10, 0))
    ends = gripping(man, ends, "L", (-14, -70, 134))
    grabs = stand(body=(0, -5, -8), lean=(3, 2, -9), waist=(2, 4, -7), chest=(2, 5, -13), neck=(6, 9, 12), head=(3, 17, 10), shrug_L=(9, 6), shrug_R=(4, 5), wrist_L=(-10, 0, -20), elbows=(-50, 0), hand_R=(-6, 3, -3), foot_R=(0, -15, 0), heels=(12, 0))
    tears = shifted(grabs, body=(3, 5, 3), lean=(-6, -2, 9), waist=(-4, -4, 6), chest=(-7, -8, 11), neck=(-4, 4, -7), head=(-9, 9, -8), shrug_R=(1, 5), wrist_L=(-12, 0, 6), elbows=(26, 0), hand_R=(-4, -6, 7), foot_R=(0, 5, 2), heels=(-8, 4))
    grabs = at_the_nail(man, grabs)
    head = solve(man, tears)["nail_next"]
    tears = gripping(man, tears, "L", head[1] + head[0] @ man.nail["next"][1] * (9 - 19) + (3, -7, 0))
    # the wrist is half on its way to the next throw already, or it would have to snap round
    tears = replace(tears, wrist_L=angles(_between(turned(*tears.wrist_L), turned(*coil.wrist_L), 0.5)))
    # the chain: both fists into it, the arms stretched, and back with the whole weight
    seeks = stand(body=(0, -6, -10), lean=(9, 0, -4), waist=(7, 0, -5), chest=(9, 0, -8), neck=(-5, 0, 4), head=(-4, 0, 3), shrug_L=(7, -1), shrug_R=(5, 0), foot_R=(0, -15, 0), heels=(14, 0), elbows=(-10, 0))
    seeks = gripping(man, gripping(man, seeks, "R", (-17, -52, 126)), "L", (-9, -50, 139))
    # he sinks back into it: arms stretched, hips far behind and low over the hind leg, the front leg straight, the head down
    lays = stand(body=(5, 26, -17), lean=(3, 1, 0), waist=(5, 0, -3), chest=(7, 0, -5), neck=(8, 0, 2), head=(13, 0, 2), shrug_L=(9, 1), shrug_R=(3, -1), elbows=(-10, 0))
    lays = _stretched(man, lays)
    hangs = shifted(lays, body=(1, 9, -7), lean=(-3, 0, 2), chest=(-1, 0, 1), neck=(3, 0, 0), head=(4, 0, 0))
    hangs = _stretched(man, hangs)
    # and all at once his whole weight goes over backwards: trunk back and round, both fists to his ribs, the head flung after
    hauls = stand(body=(9, 42, -21), lean=(-15, 5, 14), waist=(-9, 4, 11), chest=(-9, 5, 14), neck=(-8, -2, -9), head=(-16, -4, -10), shrug_L=(-6, 4), shrug_R=(-5, 5), wrist_L=(-10, 0, 0), elbows=(16, -16))
    hauls = _hauling(man, hauls, (-19, -17, -20), (19, -19, -14))
    flung = shifted(hauls, body=(1, 3, -2), lean=(-3, 0, 2), chest=(-3, 0, 3), neck=(-5, 0, 0), head=(-9, 0, 0))
    flung = _hauling(man, flung, (-21, -14, -18), (21, -16, -11))
    catches = stand(body=(5, 40, -17), lean=(4, 2, 7), waist=(4, 0, 4), chest=(5, 0, 5), neck=(6, 0, -2), head=(8, -4, -2), shrug_L=(2, -2), shrug_R=(1, -3), hand_L=(-6, -8, -14), hand_R=(-8, -10, 8), elbows=(-6, 0))
    rests = stand(body=(3, 14, -12), lean=(5, 2, 3), waist=(6, 0, 3), chest=(8, 0, 4), neck=(8, 0, 0), head=(14, -5, 0), shrug_L=(3, -3), shrug_R=(2, -3), foot_R=(0, -15, 0), hand_L=(-10, -6, -26), elbows=(-14, 0))
    keys = [(0, stand()), (0.40, coil), (THROWS[0] - 0.10, shifted(coil, body=(-1, -5, -1), lean=(3, 0, -8), waist=(2, 0, -8), chest=(1, 0, -6), hand_L=(0, 3, 2)))]
    for k in (0, 1, 2):
        go = THROWS[k]
        keys += [(go, lets), (go + 0.09, ends)]
        if k < 2:
            keys += [(TAKES[k] - 0.01, grabs), (TAKES[k] + 0.04, shifted(grabs, body=(0, 0, -2), shrug_R=(0, -2), head=(4, 3, 0))), (TAKES[k] + 0.11, tears), (THROWS[k + 1] - 0.13, coil)]
    keys += [(2.22, seeks), (2.56, lays), (PULL - 0.10, hangs), (PULL, hauls), (PULL + 0.07, flung), (3.56, catches), (3.76, rests), (TAKES[2] - 0.02, grabs), (TAKES[2] + 0.06, shifted(grabs, body=(0, 0, -2), head=(4, 3, 0))), (TAKES[2] + 0.18, tears), (whole, stand())]
    pose = _footing(along(keys, t), t)
    # he strains: the chain shakes his arms, and the shaking goes down into his back
    strain = swell(t, 2.50, (2.90, PULL - 0.08), PULL)
    shake = np.sin(2 * np.pi * 11 * t) * strain
    return shifted(pose, hand_L=(0.9 * shake, 1.2 * shake, 1.0 * shake), hand_R=(0.9 * shake, 1.2 * shake, -0.8 * shake), chest=(1.0 * shake, 0, 1.2 * np.sin(2 * np.pi * 7 * t) * strain), head=(2.0 * np.sin(2 * np.pi * 9 * t) * strain, 1.5 * shake, 0))


# what is done to him ---------------------------------------------------------------------------------------------------------


def struck(way):
    """Only what is above the hips gives. He is dry and stiff: the trunk goes in one piece, and the head and the arms are flung after it."""

    def at(man, t, whole=0.33):
        g, late = swell(t, 0, (0.05, 0.07), whole - 0.02), swell(t, 0.01, (0.10, 0.12), whole)
        pitch, roll, yaw = {"front": (-16, 5, 14), "back": (14, -3, -10), "left": (-3, -16, -18), "right": (-3, 16, 18)}[way]
        return stand(waist=(0.5 * pitch * g, 0.45 * roll * g, 0.5 * yaw * g), chest=(0.7 * pitch * g, 0.65 * roll * g, 0.8 * yaw * g), neck=(-0.4 * pitch * g + 0.8 * pitch * late, 0.5 * roll * late, 0.7 * yaw * late), head=(1.1 * pitch * late, 1.1 * roll * late, 1.2 * yaw * late),
                     shrug_L=(-3 * g * (way in ("front", "left")), 3 * g), shrug_R=(-3 * g * (way == "right"), 3 * g), hand_L=(5 * late, -6 * late, 7 * late), hand_R=(-9 * late, -9 * late, 9 * late))  # fmt: skip

    return at


def _kneels(man, a):
    """On his right knee; he props himself on the fist with the nail on his other thigh, the free arm hangs."""
    pose = stand(body=(2 + 4 * np.sin(a), 6, -50 + 1.2 * np.cos(2 * a)), lean=(7, 4 * np.sin(a), 6 + 5 * np.sin(a - 0.3)), waist=(9 + 2 * np.cos(2 * a), -3 * np.sin(a), -4 * np.sin(a - 0.3)), chest=(12, 4 * np.sin(a - 0.6), -8 * np.sin(a - 0.7)),
                 neck=(14, 0, 7 * np.sin(a - 0.9)), head=(20 + 6 * np.cos(2 * a - 0.6), 13 * np.sin(a - 1.2), 10 * np.sin(a - 1.1)), shrug_L=(3, 2), shrug_R=(2, -4), hand_R=(3 + 4 * np.sin(a - 1.3), 2, 2), foot_L=(-3, -16, 0), foot_R=(3, 42, 0), heels=(0, 66), elbows=(10, 0))  # fmt: skip
    return gripping(man, pose, "L", (30 + 1.5 * np.sin(a), -40, 78 + 1.0 * np.cos(2 * a)))


def stunned(man, t, whole=1.6):
    return _kneels(man, 2 * np.pi * t / whole)


def to_his_knee(man, t, whole=0.40):
    gives = stand(body=(5, 5, -23), lean=(4, 5, 9), waist=(6, 4, 5), chest=(8, 3, 6), neck=(8, 0, 6), head=(14, 9, 9), foot_R=(1, 22, 1), heels=(0, 40), hand_L=(-4, -6, -22), hand_R=(-6, 6, 4))
    return steps([(0, stand()), (0.20, gives), (whole, _kneels(man, 0))], t, whole, ("L", 0.0, 0.18, 4), ("R", 0.12, 0.38, 9))


def _on_his_back(man, lives=0.0, a=0.0):
    """Knocked over he lies on his right side and half on his back, for the nails in his back hold him up; only `lives` moves him."""
    pull, push = lives * np.sin(a), lives * np.sin(a - 1.2)
    pose = Pose(body=(4, 22, -97), lean=(-66 + 2 * push, -4 + 4 * pull, -14 + 3 * pull), waist=(-2 + 5 * push, 3 * pull, -4 * pull), chest=(3 + 6 * push, 4 * pull, -5 - 5 * pull), neck=(10 + 6 * push, 0, 8), head=(6 + 9 * push, -8, 16 + 9 * pull), shrug_L=(4, 2), shrug_R=(3, 0),
                foot_L=(-4, -74 + 7 * pull, 5 + 6 * lives * abs(np.cos(a))), foot_R=(-9, -38 - 7 * pull, 2 + 6 * lives * abs(np.cos(a))), heels=(-20, -8), outward=(16, 20), limp=0.45, elbows=(14, 0))  # fmt: skip
    pose = reaching(man, pose, L=(47, 66 + 7 * pull, 40 + 6 * push), R=(-56, 52 - 6 * pull, 9))
    # the wrist is set once, for the body at rest: the nail lies on his chest and is only carried by it
    return aiming(man, pose, (0.7, -0.5, 0.6), 75) if not lives else replace(pose, wrist_L=_on_his_back(man).wrist_L)


def falling(man, t, whole=0.6):
    """The feet are taken from under him and he goes over backwards like a board; the arms fly up."""
    goes = stand(body=(2, 12, -14), lean=(-26, -2, -6), waist=(-6, 0, -3), chest=(-6, 0, -4), neck=(12, 0, 4), head=(16, 0, 6), shrug_L=(3, 5), shrug_R=(3, 5), hand_L=(10, -30, 24), hand_R=(-20, -42, 46), foot_L=(0, -26, 12), foot_R=(0, -14, 5), heels=(-26, -14))
    lies = _on_his_back(man)
    return along([(0, stand()), (0.24, goes), (0.46, shifted(lies, body=(0, 0, 2), neck=(-6, 0, 0), head=(-12, 0, 0), foot_L=(0, 0, 14), foot_R=(0, 0, 7))), (whole, lies)], t)


def lying(man, t, whole=1.8):
    return _on_his_back(man, 1.0, 2 * np.pi * t / whole)


def getting_up(man, t, whole=0.9):
    """He sits up with a jerk, as if he were drawn by the chest, gets one leg under him and stands."""
    lies = _on_his_back(man, 1.0, 0)
    sits = reaching(man, Pose(body=(3, 16, -86), lean=(-14, 3, -8), waist=(12, 0, 0), chest=(12, 0, 4), neck=(4, 0, 4), head=(6, -5, 6), foot_L=(-3, -52, 3), foot_R=(-6, -10, 0), heels=(-12, 0), outward=(10, 12), limp=0.2, elbows=(4, 0)), L=(40, -30, 82), R=(-46, 28, 14))
    knee = stand(body=(3, 9, -50), lean=(14, 2, 2), waist=(10, 0, 0), chest=(8, 0, 0), neck=(-4, 0, 0), head=(-2, 3, 3), foot_L=(-2, -14, 0), foot_R=(2, 36, 0), heels=(0, 62), hand_L=(-6, -14, -28), hand_R=(-6, -10, 6))
    return steps([(0, lies), (0.26, sits), (0.56, knee), (whole, stand())], t, whole, ("L", 0.02, 0.26, 7), ("L", 0.28, 0.54, 9), ("R", 0.04, 0.50, 9), ("R", 0.60, 0.86, 9), ("L", 0.70, 0.88, 5))


def death_nailed(man, t, whole=1.6):
    """He looks for the nail in his shoulder and does not find it; the knees break, he sinks on them, stays upright for a moment and falls on his face, where the nails in his back stand up like a fence."""
    seeks = stand(body=(2, 6, -10), lean=(-4, 3, 3), waist=(-4, 3, -3), chest=(-6, 4, -7), neck=(-3, 7, 8), head=(-6, 12, 8), shrug_L=(6, 5), shrug_R=(0, 5), hand_L=(-34, -18, 8), elbows=(-40, 0), hand_R=(-4, 5, 2), foot_R=(0, 6, 1), heels=(0, 14))
    knees = stand(body=(3, -4, -56), lean=(-5, 2, 3), waist=(3, 2, 0), chest=(5, 3, 0), neck=(12, 3, 0), head=(20, 9, 4), shrug_L=(0, -4), shrug_R=(0, -4), hand_L=(4, 6, -48), hand_R=(-2, 6, 0), foot_L=(-4, 36, 0), foot_R=(2, 52, 0), heels=(62, 66), elbows=(18, 0))
    flat = Pose(body=(4, -46, -100), lean=(80, 3, 7), waist=(-4, 0, 2), chest=(-3, -2, 3), neck=(-12, 0, 8), head=(-4, 16, 30), shrug_L=(3, 2), shrug_R=(2, 0), foot_L=(4, 90, 5), foot_R=(-7, 118, 5), heels=(80, 82), outward=(20, 26), limp=0.6)
    flat = reaching(man, flat, L=(52, -116, 8), R=(-46, -40, 8))
    return steps([(0, stand()), (0.28, seeks), (0.62, knees), (0.86, shifted(knees, body=(0, -3, -1), lean=(5, 1, 1), head=(5, 2, 0))), (1.18, flat), (1.27, shifted(flat, body=(0, -1, 2.5), lean=(-2, 0, 0), head=(-6, 0, 0))), (whole, flat)], t, whole, ("R", 0.02, 0.24, 4), ("R", 0.30, 0.58, 9), ("L", 0.36, 0.62, 9))


def death_flung(man, t, whole=1.5):
    """The blow turns him about, one leg catches the other, and he goes down over his left side and half on his face, the arms before him; the nails in his back stand out to one side."""
    reels = stand(body=(5, 9, -12), lean=(-9, 9, 20), waist=(-6, 6, 12), chest=(-7, 8, 16), neck=(-5, 8, 12), head=(-12, 12, 14), shrug_L=(-3, 3), shrug_R=(5, 4), hand_L=(14, 6, 16), hand_R=(-18, -18, 28), foot_R=(10, -14, 6), heels=(0, 26))
    tips = stand(body=(26, 10, -48), lean=(-10, 44, 26), waist=(-3, 10, 7), chest=(-3, 9, 6), neck=(0, 12, 5), head=(-4, 18, 8), hand_L=(22, -8, -4), hand_R=(-10, -24, 24), foot_L=(-10, 14, 2), foot_R=(-2, -14, 15), heels=(22, 30), outward=(0, 12))
    tips = replace(tips, limp=0.15)
    lies = Pose(body=(58, 10, -98), lean=(54, 80, 0), waist=(-3, -6, -4), chest=(2, -5, -8), neck=(6, 12, 0), head=(6, 14, 14), shrug_L=(8, 4), shrug_R=(3, -2), foot_L=(-58, 52, 14), foot_R=(-30, -14, 9), heels=(40, 40), outward=(-18, 22), limp=0.6)
    lies = reaching(man, lies, L=(156, -56, 9), R=(92, -66, 9))
    up = reaching(man, shifted(lies, chest=(-2, 4, 4), head=(-8, 10, 0)), L=(150, -52, 26), R=(94, -62, 24))
    return steps([(0, stand()), (0.22, reels), (0.50, tips), (0.74, up), (0.94, shifted(lies, head=(5, -8, 4), chest=(2, -3, -2))), (whole, lies)], t, whole, ("L", 0.22, 0.60, 8))


#: Which nail is where: when it is thrown and when the next is taken. A movement that is not named keeps the nail in his fist.
HANDS = {"Nails": (THROWS, TAKES)}
#: How fast the floor runs under him, for the chain that lies on it.
FLOOR = {"Walk": (0.0, SPEED), "Afraid": (0.0, SPEED)}

CLIPS = {
    "Wait": (waiting, 4.0, True, 30),
    "Walk": (walking, STRIDE, True, 60),
    "Afraid": (afraid, 0.54, True, 60),
    "Nails": (nails, NAILS, False, 60),
    **{f"Struck_{way.title()}": (struck(way), 0.33, False, 60) for way in ("front", "back", "left", "right")},
    "Stun": (to_his_knee, 0.40, False, 60),
    "Stunned": (stunned, 1.6, True, 30),
    "Fall": (lying_free(falling, 0.6), 0.6, False, 60),
    "Down": (lying_free(lying, 1.8, True), 1.8, True, 30),
    "GetUp": (lying_free(getting_up, 0.9), 0.9, False, 60),
    "Death_Nailed": (lying_free(death_nailed, 1.6), 1.6, False, 60),
    "Death_Flung": (lying_free(death_flung, 1.5), 1.5, False, 60),
}
