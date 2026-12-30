"""The Pallbearer's movements in numbers. He is slow, broad and bent, and everything he does he does against the weight of the coffin.

`CLIPS`: name to (how he stands at a time, seconds, whether it repeats, pictures for each second). The blow lands when `Coffin_Blow` ends (1.2 s); the fist at 0.55 s.
"""

from __future__ import annotations

from dataclasses import fields, replace

import numpy as np
from bearer_rig import SIDES, Pose, solve
from moving import angles, ease

SPEED, STRIDE = 280.0, 0.74
#: Where the coffin's middle lies after the blow: from 1 m to 3.3 m before him, on its lid.
LANDS, FLAT, BLOW, FIST = np.array((-6.0, -219.0, 31.0)), 220.5, 1.2, 0.55


def as_row(pose):
    return np.concatenate([np.ravel(getattr(pose, f.name)) for f in fields(pose)]).astype(float)


def from_row(row):
    out, k = {}, 0
    for f in fields(Pose):
        long = np.size(f.default)
        out[f.name] = float(row[k]) if long == 1 else tuple(row[k : k + long])
        k += long
    return Pose(**out)


def along(keys, t):
    """Through poses at times, softly and without a stop at each of them: a stop only where the way turns back."""
    times, rows = np.array([k[0] for k in keys], float), np.array([as_row(k[1]) for k in keys])
    if t <= times[0] or t >= times[-1]:
        return from_row(rows[0] if t <= times[0] else rows[-1])
    n = int(np.searchsorted(times, t, side="right")) - 1
    d = np.diff(rows, axis=0) / np.diff(times)[:, None]
    slope = np.zeros_like(rows)
    a, b = d[:-1], d[1:]
    same = a * b > 0
    slope[1:-1][same] = (2 * a * b / np.where(same, a + b, 1))[same]
    h = times[n + 1] - times[n]
    x = (t - times[n]) / h
    row = (2 * x**3 - 3 * x**2 + 1) * rows[n] + (x**3 - 2 * x**2 + x) * h * slope[n] + (3 * x**2 - 2 * x**3) * rows[n + 1] + (x**3 - x**2) * h * slope[n + 1]
    return from_row(row)


def swell(t, start, top, end):
    """Up and down again: at nought at `start` and `end`, whole from `top[0]` to `top[1]`."""
    return float(ease((t - start) / (top[0] - start)) * (1 - ease((t - top[1]) / (end - top[1]))))


def reaching(man, pose, **places):
    """The same pose with the wrists at places given in the room, whatever the chest does."""
    turn, at = solve(man, pose)["chest"]
    for s, place in places.items():
        pose = replace(pose, **{f"hand_{s}": tuple(turn.T @ (np.asarray(place, float) - at) - (man.J[f"hand_{s}"] - man.J["chest"]))})
    return pose


def shifted(pose, **more):
    """The same pose with something added to some of its numbers."""
    return replace(pose, **{k: tuple(np.asarray(getattr(pose, k), float) + v) for k, v in more.items()})


#: How thick he is about each joint: none of them comes nearer to the floor than this.
THICK = {"pelvis": 15.0, "waist": 21.0, "chest": 21.0, "neck": 13.0, "head": 13.0, "upperarm": 9.0, "collar": 12.0, "lowerarm": 6.5, "hand": 5.0, "shin": 8.5, "foot": 6.0}
#: How a foot gives way for a knee that would sink in: back and up, for each cm; and over how many pictures the way is made even.
BACK, UP, EVEN = 0.45, 0.25, 3.0


def _lifts(man, pose, rounds=24):
    """How far a pose has to be lifted so that no joint sinks into the floor: the trunk (up), each foot (back and up, which brings its knee up), each hand (up)."""
    trunk, feet, hands = 0.0, np.zeros((2, 3)), np.zeros(2)
    for _ in range(rounds):
        bones = solve(man, _lifted(man, pose, trunk, feet, hands))
        sunk = {k: THICK[k.split("_")[0]] - bones[k][1][2] for k in bones if k.split("_")[0] in THICK}
        up = max(0.0, *(sunk[k] for k in ("pelvis", "waist", "chest", "neck", "head", "collar_L", "collar_R", "upperarm_L", "upperarm_R")))
        trunk += up
        for k, s in enumerate(SIDES):
            knee, sole = max(0.0, sunk[f"shin_{s}"]), max(0.0, sunk[f"foot_{s}"]) * float(ease(pose.limp / 0.3))
            feet[k] += (0, BACK * knee, UP * knee + 0.9 * sole)
            hands[k] += 0.8 * max(0.0, sunk[f"hand_{s}"], sunk[f"lowerarm_{s}"])
    return np.concatenate(([trunk], feet.ravel(), hands))


def _lifted(man, pose, trunk, feet, hands, coffin=True):
    more = {"body": (0, 0, trunk)}
    if coffin and pose.free > 0:
        more["box"] = (0, 0, trunk * pose.free, 0, 0, 0)
    turn = solve(man, pose)["chest"][0]
    for k, s in enumerate(SIDES):
        more[f"foot_{s}"] = tuple(feet[k])
        more[f"hand_{s}"] = tuple(turn.T @ np.array((0.0, 0.0, hands[k])))
    return shifted(pose, **more)


def kept_up(clip, whole, repeats=False, coffin=True, lifts=_lifts):
    """A movement in which every joint is held above the floor. What that takes (`lifts`) is worked out for the whole movement at once and made even in time, so that nothing jumps."""
    kept = {}

    def at(man, t, *more):
        if id(man) not in kept:
            times = np.linspace(0, whole, round(whole * 60) + 1)
            need = np.array([lifts(man, clip(man, x)) for x in times])
            far, reach = np.arange(-9, 10), 5
            rows = np.arange(len(times))[:, None] + far
            rows = rows % (len(times) - 1) if repeats else np.clip(rows, 0, len(times) - 1)
            near = need[rows]
            most = near[:, np.abs(far) <= reach].max(1)
            share = np.exp(-((far / EVEN) ** 2) / 2)
            kept[id(man)] = times, (most[rows] * share[None, :, None]).sum(1) / share.sum()
        times, even = kept[id(man)]
        row = np.array([np.interp(t, times, v) for v in even.T])
        return _lifted(man, clip(man, t), row[0], row[1:7].reshape(2, 3), row[7:], coffin)

    return at


# waiting and going ---------------------------------------------------------------------------------------------------------


def waiting(man, t, whole=4.0):
    """He breathes hard and sways under the weight; once he dips and hoists the coffin higher on his back."""
    a = 2 * np.pi * t / whole
    breath, sway = np.sin(2 * a), np.sin(a - 0.4)
    dips, hoists = swell(t, 2.35, (2.62, 2.64), 2.86), swell(t, 2.66, (2.86, 2.92), 3.5)
    return Pose(
        body=(4.5 * sway, 1.5 * breath + 3 * dips - 2 * hoists, -1.2 + 1.2 * breath - 8 * dips + 3.5 * hoists),
        lean=(1.5 * breath + 5 * dips - 5 * hoists, -3.0 * sway, 3.5 * np.sin(a - 0.9)),
        waist=(-1.5 * breath + 2 * dips - 3 * hoists, 2.0 * sway, -3.0 * np.sin(a - 0.7)),
        chest=(-3.0 * breath - 4 * hoists, 1.5 * np.sin(a - 0.8), -4.5 * np.sin(a - 0.5)),
        neck=(2.0 * breath + 3 * hoists, 0, 3 * np.sin(a + 0.6)),
        head=(3.0 * np.sin(2 * a - 0.6) + 6 * dips, 4 * np.sin(a + 0.3), 9 * np.sin(a + 0.8)),
        shrug_L=(0, 1.2 * breath + 4 * hoists), shrug_R=(0, 1.2 * breath + 5 * hoists),
        hand_L=(0, 3 * dips - 5 * hoists, -2 * dips - 6 * hoists), hand_R=(0, 3 * dips - 5 * hoists, -2 * dips - 7 * hoists),
        rocked=(1.2 * np.sin(2 * a - 0.9) + 3 * hoists, 1.8 * np.sin(a - 1.2), 1.6 * np.sin(a - 1.4)), slid=(0, -2 * dips - 7 * hoists, 1.5 * dips + 5 * hoists),
    )  # fmt: skip


def _step(man, s, share, stands, speed, whole, high, middle, apart):
    """Where a foot is: it stands for `stands` of the round and is carried back under him, then it swings ahead. How far it stands from where it was built, and its heel."""
    ball, long = man.J[f"toes_{s}"], speed * whole * stands
    share = share % 1.0
    side = (1 if s == "L" else -1) * apart - ball[0]
    if share < stands:
        x = share / stands
        lifts = 34 * float(ease((x - 0.58) / 0.42)) - 8 * (1 - float(ease(x / 0.16)))
        return (side, middle - long / 2 + long * x - ball[1], 0.0), lifts
    x = (share - stands) / (1 - stands)
    # it leaves the floor and comes down again at the speed of the floor under him
    ahead = long / 2 - long * float(x * x * (3 - 2 * x)) + long * (1 - stands) / stands * float(x * (1 - x) * (1 - 2 * x)) * 0.9
    return (side + (3.5 if s == "L" else -3.5) * float(np.sin(np.pi * x)), middle + ahead - ball[1], high * float(np.sin(np.pi * x) ** 1.3)), 34 - 42 * float(ease(x / 0.85))


def walking(man, t, whole=STRIDE, speed=SPEED, stands=0.57, low=-7.0, high=13.0, wild=1.0):
    """Bent, wide and hurried by the weight: the hips go ahead with each leg, the shoulders against them, and the coffin rolls a moment later than he does."""
    q = t / whole
    a = 2 * np.pi * q  # at nought the left foot lands
    (foot_l, heel_l), (foot_r, heel_r) = _step(man, "L", q, stands, speed, whole, high, 4.0, 21), _step(man, "R", q + 0.5, stands, speed, whole, high, 4.0, 21)
    side, twice = np.sin(a - 0.35), np.cos(2 * a - 1.0)
    yaw = -np.cos(a)  # his left hip is ahead when the left foot lands: he is turned to his right
    return Pose(
        body=(4.5 * side * wild, 2.0 * np.sin(2 * a), low - 3.2 * twice),
        lean=(3 + 2.0 * np.sin(2 * a - 0.5), 4.5 * np.sin(a + 0.2), 8.0 * yaw),
        waist=(-1.0 * twice, -4.0 * np.sin(a - 0.1), -8.0 * yaw),
        chest=(-2.5 * np.sin(2 * a - 1.2) * wild, -5.5 * np.sin(a - 0.4), 8.5 * np.cos(a - 0.35)),
        neck=(2 * np.sin(2 * a - 1.6), 0, -3.5 * np.cos(a - 0.35)), head=(-3 + 4.5 * np.sin(2 * a - 2.2) * wild, 4 * np.sin(a - 0.9), -4 * np.cos(a - 0.6)),
        shrug_L=(1.5 * np.cos(a), 1.5 * twice), shrug_R=(-1.5 * np.cos(a), 1.5 * twice),
        hand_L=(0, 6 * np.cos(a - 0.5), -4 * np.sin(2 * a - 1.0)), hand_R=(0, -6 * np.cos(a - 0.5), -4 * np.sin(2 * a - 1.0)),
        foot_L=foot_l, foot_R=foot_r, heels=(heel_l, heel_r), outward=(4, 4),
        rocked=(2.2 * np.sin(2 * a - 2.0) * wild, 4.0 * np.sin(a - 1.4) * wild, 3.5 * np.cos(a - 1.5) * wild), slid=(1.5 * np.sin(a - 1.2), 1.5 * twice, 1.6 + 1.6 * np.sin(2 * a - 1.8)),
    )  # fmt: skip


def afraid(man, t, whole=0.60):
    """He runs from something: deeper, the steps short, the head turned back over his left shoulder again and again; the coffin jumps on his back."""
    a = 2 * np.pi * t / whole
    pose = walking(man, t, whole, SPEED, 0.50, -10.0, 17.0, 1.5)
    return shifted(pose, lean=(4, 0, 0), chest=(-4, 0, 7), neck=(-4, 4, 15 + 4 * np.sin(a)), head=(-5, 8, 22 + 5 * np.sin(a - 0.5)), rocked=(0, 0, 2))


# his blows -------------------------------------------------------------------------------------------------------------------


def fist(man, t, whole=1.2):
    """The right fist from far behind him, the whole trunk turning with it; the coffin comes round late and pulls him on. It lands at 0.55 s."""
    draws = Pose(body=(-6, 9, -9), lean=(3, -4, -15), waist=(-2, -3, -13), chest=(-4, -4, -17), neck=(-3, 0, 20), head=(-4, -4, 18), shrug_R=(-5, 3), hand_R=(-15, 33, 17), hand_L=(0, -4, -4), heels=(0, 6), rocked=(0, -2, 5))
    comes = Pose(body=(2, -8, -11), lean=(7, 0, 8), waist=(3, 2, 6), chest=(2, 3, 6), neck=(0, 0, -4), head=(-6, 0, -5), shrug_R=(4, 3), hand_R=(-16, 2, 20), hand_L=(2, 6, -6), heels=(0, 20), rocked=(0, 3, -9), slip=(0, 1.5))
    lands = Pose(body=(6, -20, -13), lean=(12, 3, 19), waist=(5, 3, 14), chest=(2, 4, 20), neck=(-6, 0, -20), head=(-10, 2, -19), shrug_R=(7, 1), hand_L=(4, 12, -8), wrist_R=(-10, 0, 0), heels=(0, 34), rocked=(0, 5, -10), slip=(0, 5.0))
    past = shifted(lands, body=(3, -2, -2), lean=(3, 1, 4), chest=(3, 2, 7), rocked=(2, -8, 16))
    lands, past = reaching(man, lands, R=(-8, -119, 99)), reaching(man, past, R=(27, -108, 78))
    back = Pose(body=(3, -4, -7), lean=(5, 2, 4), waist=(2, 1, 3), chest=(2, 1, 5), head=(3, 2, -6), hand_R=(-6, -9, -10), heels=(0, 8), rocked=(0, -4, 6), slip=(0, 1.0))
    return along([(0, Pose()), (0.32, draws), (0.46, comes), (FIST, lands), (0.66, past), (0.95, back), (whole, Pose())], t)


def _arc(man, u):
    """The coffin's way over his head: `u` from 0, on his back, to 1, before him on its lid. It turns about his shoulders while the chains let it out."""
    high = max(np.sin(np.pi * u), 0.0)
    pivot = man.touch + (np.array((0, -38.0, -30.0))) * u + np.array((0, 9.0, 46.0)) * high**0.9
    first, last = man.J["coffin"] - man.touch, LANDS - (man.touch + np.array((0, -38.0, -30.0)))
    polar = [(np.hypot(p[1], p[2]), np.degrees(np.arctan2(-p[1], p[2]))) for p in (first, last)]
    turn = np.radians(polar[0][1] + (polar[1][1] - polar[0][1]) * u)
    far = polar[0][0] + (polar[1][0] - polar[0][0]) * u + 34 * high**1.5
    x = first[0] + (LANDS[0] - man.touch[0] - first[0]) * u + 9 * np.sin(np.pi * u)
    return (*(pivot + np.array((x, -np.sin(turn) * far, np.cos(turn) * far))), FLAT * u, 7 * np.sin(np.pi * u), 4 * np.sin(2 * np.pi * u))


def _over(man, u, pose, share=1.0, **more):
    """The coffin on its way, and his fists so far along the chains that these are taut (`share`)."""
    pose = replace(pose, free=1.0, box=tuple(np.asarray(_arc(man, u)) + np.concatenate([more.get("shift", (0, 0, 0)), more.get("tip", (0, 0, 0))])))
    return replace(pose, slip=tuple((1 - share) * own + share * taut for own, taut in zip(pose.slip, _taut(man, pose), strict=True)))


def _taut(man, pose):
    """How many links must have run through each fist for the chain between it and the coffin to hang nearly straight."""
    bones, out = solve(man, pose), []
    for s in ("L", "R"):
        rest = man.links[s]
        spike = bones["coffin"][1] + bones["coffin"][0] @ (rest[0] - man.J["coffin"])
        far = np.linalg.norm(bones[f"hand_{s}"][1] + bones[f"hand_{s}"][0] @ man.fist[s] - spike)
        out.append(float(np.clip(1.03 * far / np.linalg.norm(np.diff(rest, axis=0), axis=1).mean(), 4, len(rest) - 2)) - man.held[s])
    return out


def _bent_to_it(man):
    """How he stands when the coffin has struck: deep in the knees, thrown forward by it, both arms stretched along the chains."""
    pose = Pose(body=(0, -24, -23), lean=(6, 1, 3), waist=(8, 0, -2), chest=(8, 1, -4), neck=(-8, 0, 0), head=(-6, 3, 4), shrug_L=(7, -1), shrug_R=(6, 0), foot_L=(3, -28, 0), heels=(0, 26))
    return reaching(man, pose, L=(26, -104, 68), R=(-32, -99, 65))


def coffin_blow(man, t, whole=BLOW):
    """He sinks under it, throws himself up and back, and brings it over his head on both chains. It lands at 1.2 s, and he is thrown forward with it."""
    sinks = Pose(body=(0, 13, -21), lean=(9, -2, -4), waist=(6, 0, 2), chest=(4, 0, 3), neck=(-5, 0, 0), head=(-8, 0, 0), shrug_L=(2, -2), shrug_R=(2, -2), hand_L=(0, 2, -9), hand_R=(0, 2, -9), heels=(4, 10))
    heaves = reaching(man, Pose(body=(0, 2, 2), lean=(-20, 3, 5), waist=(-16, 0, 2), chest=(-15, 0, 0), neck=(4, 0, 0), head=(8, 0, 0), shrug_L=(1, 6), shrug_R=(1, 6), foot_L=(0, -2, 1)), L=(29, -16, 176), R=(-33, -14, 172))
    top = reaching(man, Pose(body=(0, -5, 7), lean=(-23, 0, 0), waist=(-19, 0, 0), chest=(-18, 0, 0), neck=(-4, 0, 0), head=(-2, 0, 0), shrug_L=(0, 9), shrug_R=(0, 9), foot_L=(2, -10, 13), heels=(0, 14)), L=(27, -42, 186), R=(-33, -40, 182))
    falls = reaching(man, Pose(body=(0, -17, -4), lean=(-6, 0, 2), waist=(-4, 0, 0), chest=(-2, 0, -1), neck=(-6, 0, 0), head=(-6, 0, 2), shrug_L=(6, 5), shrug_R=(6, 5), foot_L=(3, -27, 5), heels=(-6, 22)), L=(27, -92, 152), R=(-33, -88, 148))
    pose = along([(0, Pose()), (0.40, sinks), (0.68, heaves), (0.88, top), (1.06, falls), (whole, _bent_to_it(man))], t)
    u = float(np.interp(t, (0, 0.30, 0.45, 0.60, 0.75, 0.90, 1.0, 1.1, 1.2), (0, -0.01, 0.03, 0.13, 0.27, 0.44, 0.60, 0.79, 1.0)))
    u = float(np.mean([np.interp(np.clip(t + d, 0, whole), (0, 0.30, 0.45, 0.60, 0.75, 0.90, 1.0, 1.1, 1.2), (0, -0.01, 0.03, 0.13, 0.27, 0.44, 0.60, 0.79, 1.0)) for d in np.linspace(-0.05, 0.05, 11)])) if t < whole - 0.05 else u
    share = float(ease((t - 0.36) / 0.10))
    ride = solve(man, pose)["coffin"]
    over = _over(man, u, pose, float(ease((t - 0.42) / 0.16)))
    if share >= 1:
        return over
    # while it still lies on his back it follows his back; then his arms take it over
    return replace(over, box=tuple(np.concatenate((ride[1], angles(ride[0]))) * (1 - share) + np.array(over.box) * share))


def coffin_lies(man, t, whole=2.0):
    """It lies. He hangs in the chains and pants, tears at them twice, and it only shifts."""
    pose = _bent_to_it(man)
    jolt = np.exp(-t / 0.07) * np.sin(2 * np.pi * t / 0.15)
    a = 2 * np.pi * t / 0.95
    pants, pulls = np.sin(a) * swell(t, 0.1, (0.4, 1.6), whole), swell(t, 0.62, (0.80, 0.86), 1.10) + 1.2 * swell(t, 1.32, (1.52, 1.58), 1.86)
    pose = shifted(pose, body=(3 * np.sin(a / 2) * swell(t, 0.1, (0.5, 1.5), whole), 9 * pulls, -4 * jolt - 1.5 * pants - 3 * pulls), lean=(-9 * pulls + 1.5 * pants, 0, 6 * pulls - 9 * swell(t, 1.32, (1.52, 1.58), 1.86) * 1.2), waist=(3 * jolt - 7 * pulls + 1.5 * pants, 0, 0),
                   chest=(4 * jolt - 6 * pulls - 3 * pants, 0, 7 * pulls - 13 * swell(t, 1.32, (1.52, 1.58), 1.86)), neck=(-3 * jolt + 6 * pulls + 2 * pants, 0, 0), head=(-6 * jolt + 9 * pulls + 5 * pants, 4 * pants, -4 * pulls), shrug_L=(-2 * pulls, 2 * pants), shrug_R=(-2 * pulls, 2 * pants))  # fmt: skip
    pose = reaching(man, pose, L=np.array((26, -104, 68)) + np.array((0, 13, 9)) * pulls + (0, 0, -3 * jolt + 1.5 * pants), R=np.array((-32, -99, 65)) + np.array((0, 12, 9)) * pulls + (0, 0, -3 * jolt + 1.5 * pants))
    return _over(man, 1.0, pose, shift=(0, 3.0 * pulls, 5 * max(jolt, 0) + 1.2 * pulls), tip=(-2.5 * max(jolt, 0), 2.5 * jolt, 2.0 * pulls))


def coffin_lift(man, t, whole=0.9):
    """He throws himself back into the chains, it tears loose, goes up over him and drops on his back; his knees give."""
    leans = reaching(man, Pose(body=(0, 12, -20), lean=(-13, 0, 3), waist=(-10, 0, 0), chest=(-8, 0, -2), neck=(3, 0, 0), head=(2, 0, 0), foot_L=(3, -28, 0), heels=(-8, 4)), L=(27, -78, 104), R=(-32, -76, 100))
    top = reaching(man, Pose(body=(0, 6, -3), lean=(-20, 0, 0), waist=(-17, 0, 0), chest=(-16, 0, 0), neck=(3, 0, 0), head=(3, 0, 0), shrug_L=(0, 8), shrug_R=(0, 8), foot_L=(3, -20, 5)), L=(27, -38, 183), R=(-33, -36, 179))
    takes = Pose(body=(0, 14, -17), lean=(4, 2, 3), waist=(5, 0, 0), chest=(4, 0, 0), neck=(8, 0, 0), head=(14, 0, 0), shrug_L=(0, -3), shrug_R=(0, -3), hand_L=(0, 2, 3), hand_R=(0, 2, 3), heels=(8, 4))
    pose = along([(0, _bent_to_it(man)), (0.22, leans), (0.44, top), (0.69, takes), (whole, Pose())], t)
    u = float(np.interp(t, (0, 0.12, 0.25, 0.35, 0.45, 0.55, 0.65), (1.0, 0.985, 0.86, 0.68, 0.44, 0.18, 0.0)))
    share = float(ease((t - 0.56) / 0.10))
    over = _over(man, u, pose, 1 - float(ease((t - 0.48) / 0.16)))
    if share <= 0:
        return over
    ride = solve(man, pose)["coffin"]
    return replace(over, box=tuple(np.array(over.box) * (1 - share) + np.concatenate((ride[1], angles(ride[0]))) * share))


# what is done to him ---------------------------------------------------------------------------------------------------------


def struck(way):
    """Only what is above the hips gives: the shoulder that was struck, then the head, and last the coffin, which goes on when he has stopped."""

    def at(man, t, whole=0.33):
        g, head, late = swell(t, 0, (0.06, 0.08), whole - 0.02), swell(t, 0, (0.08, 0.10), whole), swell(t, 0.02, (0.13, 0.16), whole)
        pitch, roll, yaw = {"front": (-13, 5, 12), "back": (11, -3, -8), "left": (-3, -13, -15), "right": (-3, 13, 15)}[way]
        return Pose(waist=(0.45 * pitch * g, 0.4 * roll * g, 0.4 * yaw * g), chest=(0.75 * pitch * g, 0.7 * roll * g, 0.8 * yaw * g), neck=(-0.3 * pitch * g + 0.6 * pitch * head, 0.3 * roll * head, 0.7 * yaw * head), head=(0.9 * pitch * head, 0.9 * roll * head, 1.2 * yaw * head),
                    shrug_L=(-3 * g * (way in ("front", "left")), 3 * g), shrug_R=(-3 * g * (way == "right"), 3 * g), hand_L=(2 * g, 3 * g, 5 * g), hand_R=(-2 * g, 3 * g, 5 * g), rocked=(-0.35 * pitch * late, -0.45 * roll * late, 0.5 * yaw * late))  # fmt: skip

    return at


def _kneels(man, a):
    """On his right knee, the coffin's foot end on the floor behind him; `a` is where in his swaying he is."""
    return Pose(body=(2 + 3.5 * np.sin(a), 6, -45 + 1.2 * np.cos(2 * a)), lean=(-5, 3 * np.sin(a), 6 + 5 * np.sin(a - 0.3)), waist=(4 + 2 * np.cos(2 * a), -3 * np.sin(a), -4 * np.sin(a - 0.3)), chest=(6, 3 * np.sin(a - 0.6), -7 * np.sin(a - 0.7)),
                neck=(10, 0, 6 * np.sin(a - 0.9)), head=(22 + 5 * np.cos(2 * a - 0.6), 9 * np.sin(a - 1.2), 9 * np.sin(a - 1.1)), shrug_L=(0, -3), shrug_R=(0, -3), hand_L=(-2, 5, -12), hand_R=(4, 6, -14), foot_L=(-2, -3, 0), foot_R=(2, 33, 0), heels=(0, 62), rocked=(9, -1.5 * np.sin(a - 0.8), 2 * np.sin(a - 1.0)), slid=(0, -4, 1))  # fmt: skip


def stunned(man, t, whole=1.6):
    return _kneels(man, 2 * np.pi * t / whole)


def to_his_knee(man, t, whole=0.40):
    gives = Pose(body=(4, 4, -20), lean=(5, 4, 8), waist=(5, 3, 4), chest=(6, 3, 5), neck=(6, 0, 6), head=(10, 6, 8), foot_R=(1, 16, 0), heels=(0, 34), hand_L=(0, 2, -4), hand_R=(0, 3, -6), rocked=(-3, 3, 0))
    return along([(0, Pose()), (0.20, gives), (whole, _kneels(man, 0))], t)


def _under_it(man, lives=0.0, a=0.0):
    """Flat on his face, the coffin across his back; only `lives` moves him."""
    pull, push = lives * np.sin(a), lives * np.sin(a - 1.2)
    pose = Pose(body=(4, -16, -80 + 2.0 * max(push, 0)), lean=(60 + 2 * push, 5 * pull, 7 + 4 * pull), waist=(-15 - 3 * push, 0, -4 * pull), chest=(-12 - 5 * push, -3 * pull, 5 - 5 * pull), neck=(-10 - 5 * push, 0, 10), head=(6 - 9 * push, 14, 26 + 7 * pull), shrug_L=(4, 0), shrug_R=(4, 0),
                foot_L=(12, 143 - 8 * pull, 5), foot_R=(-10, 108 + 8 * pull, 5), heels=(78, 80), outward=(26, 22), limp=0.6, free=1.0, box=(9 + 1.5 * pull, 12, 60 + 3 * max(push, 0), 38 - 2 * push, 11 + 3 * pull, 16 + 2 * pull))  # fmt: skip
    return reaching(man, pose, L=(52, -86 + 9 * pull, 8 + 4 * max(-pull, 0)), R=(-52, -70 - 9 * pull, 8 + 4 * max(pull, 0)))


def falling(man, t, whole=0.6):
    """Knocked over: the knees go, the coffin runs up over his shoulders and carries him down."""
    ride = Pose(body=(3, -4, -30), lean=(22, 5, 6), waist=(8, 3, 2), chest=(6, 3, 3), neck=(-8, 0, 0), head=(-10, 4, 6), foot_R=(0, 26, 2), foot_L=(2, 14, 0), heels=(26, 48), hand_L=(14, -12, 4), hand_R=(-14, -10, 2), rocked=(-5, 4, 6), slid=(0, -9, 9))
    return along([(0, Pose()), (0.24, _worn_as_free(man, ride)), (whole, _under_it(man))] if t > 0.24 else [(0, _worn_as_free(man, Pose())), (0.24, _worn_as_free(man, ride)), (whole, _under_it(man))], t)


def _worn_as_free(man, pose):
    """The same pose, the coffin given as a place in the room, so that it can go on from there."""
    turn, at = solve(man, pose)["coffin"]
    return replace(pose, free=1.0, box=(*at, *angles(turn)))


def lying(man, t, whole=1.8):
    return _under_it(man, 1.0, 2 * np.pi * t / whole)


def getting_up(man, t, whole=0.9):
    """The hands under him, a knee, and he heaves the coffin up with his back."""
    pushes = Pose(body=(3, -2, -56), lean=(24, 3, 5), waist=(-4, 0, 0), chest=(-6, 0, -3), neck=(-14, 0, 0), head=(-12, 6, 8), foot_R=(0, 58, 2), foot_L=(5, 72, 2), heels=(66, 70), rocked=(1, 3, 5), slid=(0, -4, 8))
    pushes = _worn_as_free(man, reaching(man, pushes, L=(40, -76, 19), R=(-46, -66, 19)))
    knee = _worn_as_free(man, Pose(body=(2, 5, -38), lean=(6, 2, 5), waist=(5, 0, 0), chest=(2, 0, 0), neck=(-4, 0, 0), head=(-4, 3, 3), foot_R=(2, 30, 0), heels=(0, 56), hand_L=(4, -8, -10), hand_R=(-3, -4, -12), rocked=(-2, 1, 1), slid=(0, -3, 6)))
    lies = _under_it(man, 1.0, 0)
    # his back comes up first, the coffin with it, and the knees are drawn in after that
    props = from_row(as_row(lies) * 0.45 + as_row(pushes) * 0.55)
    props = replace(props, foot_L=(9, 128, 3), foot_R=(-7, 98, 0), limp=0.2, box=tuple(np.array(props.box) + (0, -6, 10, 8, 0, 0)))
    return along([(0, lies), (0.16, props), (0.34, pushes), (0.60, knee), (whole, _worn_as_free(man, Pose()))], t)


def death_under(man, t, whole=1.5):
    """The coffin kills him: his knees break, it runs over his head and drives him into the floor, and then slides half off him."""
    knees = Pose(body=(5, 2, -44), lean=(8, 6, 6), waist=(8, 4, 3), chest=(8, 4, 4), neck=(10, 0, 0), head=(16, 8, 8), foot_R=(0, 30, 0), foot_L=(4, 34, 0), heels=(58, 60), hand_L=(8, -4, -14), hand_R=(-6, 0, -16), rocked=(-5, 4, 3), slid=(0, -3, 5), shrug_L=(0, -3), shrug_R=(0, -3))
    hangs = shifted(knees, body=(1, -2, -2), lean=(5, 1, 1), head=(6, 3, 3), rocked=(3, 1, 1))
    flat = _under_it(man)
    rest = replace(flat, box=(44, 0, 51, 43.2, 43.5, 7.8), body=(5, -16, -81), head=(10, 18, 30))
    return along([(0, _worn_as_free(man, Pose())), (0.34, _worn_as_free(man, knees)), (0.62, _worn_as_free(man, hangs)), (0.95, flat), (1.04, shifted(flat, body=(0, 0, 2.5), box=(1, 0, 5, 1, 2, 1))), (1.36, rest), (1.43, shifted(rest, box=(0.5, 0, 1.5, 0.5, -2.0, 0))), (whole, rest)], t)


def _on_his_side(man):
    """On his left side, still chained to the coffin, which stands on its long side behind him."""
    pose = Pose(body=(-2, 4, -78), lean=(-4, 82, 12), waist=(-2, -9, -3), chest=(4, -7, -6), neck=(6, 8, 0), head=(14, 10, 10), shrug_L=(9, 5), shrug_R=(3, -3), foot_L=(-88, -14, 3), foot_R=(-28, -8, 12), heels=(20, 34), outward=(-20, 24), limp=0.3)
    ride = _worn_as_free(man, pose).box
    pose = replace(pose, free=1.0, box=(ride[0] - 4, ride[1] + 4, 46.0, 0, 90, 12))
    return reaching(man, pose, L=(98, -52, 8), R=(70, -66, 14))


def death_side(man, t, whole=1.5):
    """The blow turns him round, the coffin goes on when he stops and tears him over to his left; it strikes on its edge, he is dragged after it."""
    reels = Pose(body=(4, 9, -9), lean=(-6, 8, 16), waist=(-5, 5, 8), chest=(-6, 7, 10), neck=(-5, 6, 8), head=(-10, 8, 10), shrug_L=(-2, 2), shrug_R=(4, 3), hand_L=(9, 3, 2), hand_R=(-8, -4, 8), foot_R=(6, -8, 5), heels=(0, 24), rocked=(-2, 9, 10), slid=(3, 0, 1))
    tips = Pose(body=(6, 8, -40), lean=(-5, 42, 20), waist=(-2, 8, 5), chest=(-2, 7, 4), neck=(0, 10, 4), head=(-4, 14, 6), hand_L=(16, -6, -6), hand_R=(-4, -12, 8), foot_L=(-14, 2, 1), foot_R=(-6, -8, 16), heels=(18, 34), outward=(0, 10), limp=0.1, rocked=(2, 10, 3), slid=(4, 0, 2))
    lies = _on_his_side(man)
    hits = shifted(lies, body=(1, 0, 2), chest=(0, 5, 0), head=(-8, 14, 0), box=(4, 0, 3, 0, 5, 1))
    keys = [(0, _worn_as_free(man, Pose())), (0.24, _worn_as_free(man, reels)), (0.52, _worn_as_free(man, tips)), (0.72, hits), (0.88, shifted(lies, head=(5, -10, 4), chest=(2, -3, -2), box=(-1, 0, 0, 0, -1, 0))), (whole, lies)]
    return along(keys, t)


CLIPS = {
    "Wait": (waiting, 4.0, True, 30),
    "Walk": (walking, STRIDE, True, 60),
    "Afraid": (afraid, 0.60, True, 60),
    "Fist": (fist, 1.2, False, 60),
    "Coffin_Blow": (coffin_blow, BLOW, False, 60),
    "Coffin_Lies": (coffin_lies, 2.0, False, 60),
    "Coffin_Lift": (coffin_lift, 0.9, False, 60),
    **{f"Struck_{way.title()}": (struck(way), 0.33, False, 60) for way in ("front", "back", "left", "right")},
    "Stun": (to_his_knee, 0.40, False, 60),
    "Stunned": (stunned, 1.6, True, 30),
    "Fall": (kept_up(falling, 0.6), 0.6, False, 60),
    "Down": (kept_up(lying, 1.8, True), 1.8, True, 30),
    "GetUp": (kept_up(getting_up, 0.9), 0.9, False, 60),
    "Death_Under": (kept_up(death_under, 1.5), 1.5, False, 60),
    "Death_Side": (kept_up(death_side, 1.5, coffin=False), 1.5, False, 60),
}
