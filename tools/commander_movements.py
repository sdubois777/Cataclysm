"""The Siege Commander's own movements, worked out from a skeleton that is handed in (`docs/Enemy_Looks.md`, War).

Nothing here comes from a pack. `tools/generate_commander_clips.py` hands in the bones of the body he wears, at rest, and writes the clips where git does not look.
A body is {bone: (place, rotation)} in the space of its mesh, with +Y ahead, -X right and +Z up, in cm, and each bone's parent. The names are those of Unreal's mannequin.

HOW A KEY READS. `hand_r` and `hand_l` are where the wrist is, seen from its own shoulder: 1 is the arm stretched. `aims` is where the barrel in his right hand points,
`over` what its sights face. Feet and hips are moved from where they are at rest, in cm of a person of `PERSON` and larger with the body. `toe_r` lifts the toes.
"""
from __future__ import annotations

import math

import own_movements as own

#: A person's thigh and shin together, in cm.
PERSON = 86.0
AHEAD, UP, RIGHT = (0.0, 1.0, 0.0), (0.0, 0.0, 1.0), (-1.0, 0.0, 0.0)
#: Around this a positive turn bends the body forward.
FORWARD = (-1.0, 0.0, 0.0)
NEEDS = ("pelvis", "spine_01", "neck_01", "head", "index_01_r", "middle_01_r", "pinky_01_r",
         *(f"{bone}_{side}" for bone in ("thigh", "calf", "foot", "upperarm", "lowerarm", "hand") for side in "lr"))

#: He stands as one who is used to being watched: weight on the right leg, chest out, the pistol hanging, the other hand on his back.
STAND = {"pelvis": (-2.5, 0.0, -2.5), "hips_turn": 12.0, "chest_turn": 7.0, "lean": -3.0, "chest_side": 0.0, "nod": 4.0, "head_turn": 0.0, "foot_l": (5.0, 13.0, 0.0), "foot_r": (-3.0, -9.0, 0.0), "toe_r": 0.0,
         "hand_r": (-0.30, 0.14, -0.90), "elbow_r": (-0.7, -0.8, 0.0), "aims": (-0.10, 0.42, -0.90), "over": (0.0, 0.9, 0.42),
         "hand_l": (-0.34, -0.50, -0.62), "elbow_l": (1.0, -0.5, 0.0)}


def _key(at, **new):
    return {"at": at, **new}


def _from_the_stand(seconds, *keys):
    return [{"at": 0.0, **STAND}, *keys, {"at": seconds, **STAND}]


#: `strike` is the moment the order goes out, in seconds of the clip; `loops` has no end.
CLIPS = {
    "Commander_Stands": {"seconds": 3.6, "strike": None, "loops": True, "keys": [
        {"at": 0.0, **STAND},
        _key(1.8, pelvis=(-3.2, 0.0, -3.1), chest_turn=9.5, lean=-5.0, nod=6.0, hand_r=(-0.31, 0.16, -0.89), hand_l=(-0.33, -0.51, -0.61)),
        {"at": 3.6, **STAND}]},
    # THE SIGNAL: down a little, then the pistol straight up over him, and he looks after the ball.
    "Commander_Signal": {"seconds": 1.6, "strike": 0.5, "keys": _from_the_stand(
        1.6,
        _key(0.16, pelvis=(-2.0, -2.0, -9.0), lean=7.0, nod=8.0, hand_r=(-0.42, 0.46, -0.55), elbow_r=(-1.0, -0.2, -0.3), aims=(0.0, 0.8, 0.2), over=(0.0, -0.2, 0.9), hand_l=(0.20, 0.10, -0.90)),
        _key(0.42, pelvis=(-2.0, -3.0, 0.5), chest_turn=18.0, lean=-10.0, chest_side=-5.0, nod=-26.0, hand_r=(-0.10, 0.10, 0.97), elbow_r=(-1.0, 0.2, 0.0), aims=(0.02, 0.10, 1.0), over=(0.0, -1.0, 0.1),
             hand_l=(0.72, -0.18, -0.55), elbow_l=(0.3, -1.0, 0.0)),
        _key(0.50, lean=-10.0, hand_r=(-0.10, 0.10, 0.97), aims=(0.02, 0.10, 1.0), pelvis=(-2.0, -3.0, 0.5)),
        _key(0.57, pelvis=(-2.0, -4.0, -6.5), lean=-5.0, hand_r=(-0.24, 0.10, 0.74), aims=(-0.05, -0.22, 1.0)),
        _key(0.80, pelvis=(-2.0, -3.0, -2.0), lean=-9.0, nod=-28.0, chest_turn=16.0, chest_side=-4.0, hand_r=(-0.14, 0.08, 0.93), elbow_r=(-1.0, 0.2, 0.0), aims=(0.02, 0.06, 1.0), over=(0.0, -1.0, 0.1),
             hand_l=(0.66, -0.16, -0.60), elbow_l=(0.3, -1.0, 0.0)),
        _key(1.08, nod=-24.0, hand_r=(-0.15, 0.10, 0.91)),
        _key(1.34, hand_r=(-0.50, 0.55, -0.35), elbow_r=(-1.0, -0.4, -0.2), aims=(-0.1, 0.9, -0.2), over=(0.0, 0.2, 0.9), nod=0.0))},
    # FORWARD: the free arm is swung over his head from behind and points down the strip, and he steps into it.
    "Commander_Forward": {"seconds": 1.9, "strike": 0.6, "keys": _from_the_stand(
        1.9,
        _key(0.26, pelvis=(-5.0, -8.0, -6.0), hips_turn=24.0, chest_turn=44.0, lean=-9.0, nod=0.0, foot_l=(5.0, 13.0, 0.0), hand_l=(0.50, -0.58, 0.45), elbow_l=(1.0, -0.2, -0.5), hand_r=(-0.42, 0.20, -0.78)),
        _key(0.44, hand_l=(0.28, 0.10, 0.93), chest_turn=14.0, lean=0.0),
        _key(0.60, pelvis=(0.0, 16.0, -11.0), hips_turn=-12.0, chest_turn=-32.0, lean=15.0, nod=-6.0, foot_l=(4.0, 46.0, 0.0), hand_l=(-0.06, 0.97, 0.06), elbow_l=(0.8, 0.0, -0.8),
             hand_r=(-0.52, -0.38, -0.66), elbow_r=(-1.0, -0.6, 0.0), aims=(-0.2, -0.3, -0.9), over=(0.0, 0.9, -0.3)),
        _key(0.70, pelvis=(0.0, 18.0, -13.0), lean=18.0, hand_l=(-0.06, 0.96, -0.06)),
        _key(1.25, pelvis=(0.0, 16.0, -11.0), lean=14.0, chest_turn=-30.0, hips_turn=-12.0, nod=-6.0, foot_l=(4.0, 46.0, 0.0), hand_l=(-0.06, 0.97, 0.02), elbow_l=(0.8, 0.0, -0.8), hand_r=(-0.50, -0.34, -0.68)),
        _key(1.60, hand_l=(0.50, 0.30, -0.70), elbow_l=(1.0, -0.5, 0.0), pelvis=(-1.0, 6.0, -5.0)))},
    # THE PISTOL as in a duel: side on, the barrel up, then level and quite still, and thrown up by the shot.
    "Commander_Pistol": {"seconds": 1.9, "strike": 1.0, "keys": _from_the_stand(
        1.9,
        _key(0.22, foot_r=(6.0, 24.0, 0.0), foot_l=STAND["foot_l"], hips_turn=30.0),
        _key(0.38, pelvis=(1.0, -5.0, -5.0), hips_turn=48.0, chest_turn=62.0, lean=-4.0, nod=0.0, hand_r=(-0.06, 0.42, 0.30), elbow_r=(-0.5, 0.6, -0.8),
             aims=(0.0, 0.12, 1.0), over=(0.0, -1.0, 0.1), hand_l=(-0.28, -0.52, -0.62)),
        _key(0.50, foot_l=(4.0, -12.0, 0.0)),
        _key(0.62, pelvis=(0.0, 3.0, -7.0), hips_turn=50.0, chest_turn=66.0, lean=2.0, nod=2.0, hand_r=(0.06, 0.97, 0.10), elbow_r=(-0.5, 0.0, -1.0), aims=(0.0, 1.0, 0.0), over=(0.0, 0.0, 1.0)),
        _key(1.00, pelvis=(0.0, 3.0, -7.0), lean=2.0, hand_r=(0.06, 0.97, 0.10), aims=(0.0, 1.0, 0.0), over=(0.0, 0.0, 1.0)),
        _key(1.06, pelvis=(0.0, -3.0, -6.0), lean=-9.0, hand_r=(0.02, 0.72, 0.46), aims=(0.0, 0.50, 0.87), over=(0.0, -0.87, 0.50), nod=-4.0),
        _key(1.30, pelvis=(0.0, 1.0, -6.0), hips_turn=46.0, chest_turn=58.0, lean=0.0, nod=2.0, hand_r=(0.02, 0.92, 0.18), aims=(0.0, 0.97, 0.20), over=(0.0, -0.2, 1.0), foot_r=(6.0, 24.0, 0.0), foot_l=(4.0, -12.0, 0.0)),
        _key(1.60, foot_r=(6.0, 24.0, 0.0), foot_l=STAND["foot_l"], hand_r=(-0.26, 0.55, -0.60), elbow_r=(-0.8, -0.5, -0.3)))},
    # THE KICK: he sinks, draws the knee to his chest and drives the sole out flat, the body thrown back against it.
    "Commander_Kick": {"seconds": 2.1, "strike": 1.3, "keys": _from_the_stand(
        2.1,
        _key(0.45, pelvis=(2.0, -4.0, -13.0), hips_turn=-8.0, chest_turn=-14.0, lean=16.0, nod=-8.0, foot_r=(-3.0, -9.0, 0.0), hand_r=(-0.62, 0.10, -0.60), elbow_r=(-0.8, -0.8, 0.0), hand_l=(0.45, 0.40, -0.50),
             elbow_l=(1.0, -0.3, -0.3)),
        _key(0.95, pelvis=(7.0, -4.0, -6.0), hips_turn=0.0, chest_turn=6.0, lean=10.0, nod=-4.0, foot_r=(4.0, 14.0, 48.0), toe_r=-12.0, hand_r=(-0.80, 0.08, -0.22), hand_l=(0.74, 0.30, -0.25)),
        _key(1.17, pelvis=(7.0, -7.0, -5.0), lean=2.0, foot_r=(5.0, 20.0, 66.0), toe_r=18.0, hand_r=(-0.78, 0.22, 0.02), hand_l=(0.76, 0.28, -0.05)),
        _key(1.30, pelvis=(7.0, 5.0, -5.0), hips_turn=12.0, chest_turn=22.0, lean=-24.0, nod=16.0, foot_r=(6.0, 84.0, 62.0), toe_r=26.0, hand_r=(-0.78, -0.38, -0.20), hand_l=(0.62, 0.55, 0.10), elbow_l=(0.8, 0.0, -0.8)),
        _key(1.38, pelvis=(7.0, 7.0, -6.0), lean=-22.0, foot_r=(6.0, 85.0, 58.0), toe_r=26.0),
        _key(1.62, pelvis=(3.0, 16.0, -12.0), hips_turn=10.0, chest_turn=12.0, lean=10.0, nod=-2.0, foot_r=(0.0, 42.0, 2.0), toe_r=0.0, hand_r=(-0.60, 0.20, -0.62), hand_l=(0.55, 0.10, -0.66)),
        _key(1.86, pelvis=(0.0, 6.0, -5.0)))},
    # HALF HEALTH: he takes the map from his back, holds it before him, tears it in two and lets his half drop. `strike` is the tear.
    "Commander_Tears": {"seconds": 2.0, "strike": 1.15, "keys": _from_the_stand(
        2.0,
        _key(0.38, pelvis=(-2.0, 0.0, -6.0), hips_turn=4.0, chest_turn=22.0, lean=12.0, nod=14.0, hand_l=(-0.02, -0.34, 0.44), elbow_l=(0.7, 0.7, 0.6), hand_r=(-0.22, 0.30, -0.80)),
        _key(0.78, pelvis=(-1.0, 0.0, -5.0), chest_turn=0.0, hips_turn=4.0, lean=14.0, nod=14.0, hand_l=(-0.20, 0.62, -0.16), elbow_l=(1.0, 0.0, -0.5), hand_r=(0.20, 0.62, -0.20), elbow_r=(-1.0, 0.0, -0.5),
             aims=(0.3, 0.8, 0.5), over=(0.0, -0.5, 0.8)),
        _key(1.02, lean=18.0, nod=18.0, pelvis=(-1.0, -2.0, -11.0), hand_l=(-0.22, 0.56, -0.24), hand_r=(0.22, 0.56, -0.28)),
        _key(1.15, lean=-12.0, nod=-12.0, pelvis=(-1.0, 3.0, -2.0), hand_l=(0.80, 0.34, 0.24), elbow_l=(0.6, -0.8, -0.5), hand_r=(-0.80, 0.34, 0.24), elbow_r=(-0.6, -0.8, -0.5), aims=(-0.5, 0.4, 0.8), over=(0.0, -0.8, 0.5)),
        _key(1.46, lean=-10.0, nod=-10.0, hand_l=(0.82, 0.30, 0.16), hand_r=(-0.82, 0.30, 0.18), aims=(-0.5, 0.4, 0.8), over=(0.0, -0.8, 0.5)),
        _key(1.68, lean=6.0, nod=4.0, hand_l=(0.50, 0.40, -0.66), elbow_l=(1.0, -0.4, 0.0), hand_r=(-0.50, 0.30, -0.66), elbow_r=(-0.8, -0.8, 0.0)))},
    # THE GREAT WEAPON: he turns half round, points back at it over the hill, and brings the arm down before him.
    "Commander_Weapon": {"seconds": 1.9, "strike": 0.8, "keys": _from_the_stand(
        1.9,
        _key(0.30, foot_l=STAND["foot_l"], pelvis=(-4.0, -5.0, -4.0), hips_turn=38.0, chest_turn=72.0, lean=-8.0, nod=-8.0, head_turn=34.0, hand_l=(0.30, -0.74, 0.55), elbow_l=(0.8, 0.0, -0.8), hand_r=(-0.34, 0.26, -0.80)),
        _key(0.52, foot_l=STAND["foot_l"], chest_turn=74.0, hips_turn=38.0, hand_l=(0.28, -0.75, 0.57), head_turn=34.0, lean=-8.0),
        _key(0.68, chest_turn=26.0, head_turn=0.0, hand_l=(0.24, 0.05, 0.94)),
        _key(0.80, pelvis=(0.0, 13.0, -13.0), hips_turn=-10.0, chest_turn=-26.0, lean=20.0, nod=-8.0, head_turn=0.0, foot_l=(4.0, 42.0, 0.0), hand_l=(0.02, 0.90, -0.34), elbow_l=(0.8, 0.0, -0.8), hand_r=(-0.52, -0.36, -0.66)),
        _key(1.25, pelvis=(0.0, 11.0, -11.0), lean=16.0, hips_turn=-10.0, chest_turn=-24.0, nod=-6.0, foot_l=(4.0, 42.0, 0.0), hand_l=(0.04, 0.88, -0.36), hand_r=(-0.50, -0.30, -0.70)),
        _key(1.58, hand_l=(0.52, 0.20, -0.72), elbow_l=(1.0, -0.5, 0.0), pelvis=(-1.0, 5.0, -5.0)))},
}
#: What he walks with: the legs are a bought run's, slowed; the arms are these, and swing little.
WALK = "Commander_Walks"


def frame_of(ahead, over):
    """The turn that lays +X along `ahead` and +Z as near to `over` as it goes."""
    x = own.unit(ahead)
    z = own.unit(own.across(over, x))
    first = own.from_to((1.0, 0.0, 0.0), x)
    return own.after(own.turn(x, own.angle_about(x, own.turned(first, (0.0, 0.0, 1.0)), z)), first)


def barrel_of(at):
    """Where a pistol in the right hand of this pose points, and where its top faces: along the hand to the knuckles, and to the thumb's side."""
    ahead = own.unit(own.less(at["middle_01_r"][0], at["hand_r"][0]))
    return ahead, own.unit(own.across(own.less(at["index_01_r"][0], at["pinky_01_r"][0]), ahead))


def larger(base):
    """How much longer the legs are than those the figures were written for."""
    hip, knee, foot = (base[f"{bone}_l"][0] for bone in ("thigh", "calf", "foot"))
    return (own.size(own.less(knee, hip)) + own.size(own.less(foot, knee))) / PERSON


def arms(body, key):
    """Both arms as the key says, and the barrel where it aims."""
    for side in "rl":
        shoulder, elbow, wrist = (body.at[f"{bone}_{side}"][0] for bone in ("upperarm", "lowerarm", "hand"))
        long = own.size(own.less(elbow, shoulder)) + own.size(own.less(wrist, elbow))
        goal = own.add(shoulder, own.times(key(f"hand_{side}"), long))
        body.reach(f"upperarm_{side}", f"lowerarm_{side}", f"hand_{side}", goal, own.unit(key(f"elbow_{side}")))
    now, wanted = barrel_of(body.at), own.unit(key("aims"))
    hand = own.after(frame_of(wanted, key("over")), own.back(frame_of(*now)))
    body.turn_at("hand_r", hand)


def spine_of(body):
    return [bone for bone in own.SPINE if bone in body.at]


def finish(body):
    for bone, follows in (("ik_foot_l", "foot_l"), ("ik_foot_r", "foot_r"), ("ik_hand_l", "hand_l"), ("ik_hand_r", "hand_r"), ("ik_hand_gun", "hand_r")):
        if bone in body.at:
            body.at[bone] = body.at[follows]
    return body.at


def steps(keys, name, second):
    """Where a foot is, as `own.between` has it, but it is LIFTED BEFORE IT GOES AND SET DOWN AFTER IT HAS COME: a foot on the floor does not slide."""
    named = [(key["at"], key[name]) for key in keys if name in key]
    for (at, was), (until, then) in zip(named, named[1:], strict=False):
        if at <= second <= until:
            part = (second - at) / (until - at)
            goes = math.hypot(then[0] - was[0], then[1] - was[1])
            if goes < 0.5:
                break
            starts, ends = was[2] < 1.0, then[2] < 1.0
            first, last = 0.16 if starts else 0.0, 0.84 if ends else 1.0
            over = _eased((part - first) / (last - first))
            high = _eased(part / 0.55 if starts and not ends else (part - 0.45) / 0.55 if ends and not starts else part)
            z = was[2] + (then[2] - was[2]) * high
            if starts and ends:
                z += min(3.0 + 0.22 * goes, 11.0) * math.sin(math.pi * part)
            return was[0] + (then[0] - was[0]) * over, was[1] + (then[1] - was[1]) * over, z
    return own.between(keys, name, second)


def _eased(part):
    part = min(max(part, 0.0), 1.0)
    return part * part * (3.0 - 2.0 * part)


def pose(base, parents, name, second):
    """The whole body at one moment of a clip."""
    keys = CLIPS[name]["keys"]

    def key(what):
        return own.between(keys, what, second) if any(what in one for one in keys) else 0.0

    body, grown = own.Body(base, parents), larger(base)
    feet = {side: body.at[f"foot_{side}"] for side in "lr"}
    body.move("pelvis", own.times(key("pelvis"), grown))
    body.turn_at("pelvis", own.turn(own.TO_THE_LEFT, key("hips_turn")))
    spine = spine_of(body)
    for bone in spine:
        body.turn_at(bone, own.turn(own.TO_THE_LEFT, (key("chest_turn") - key("hips_turn")) / len(spine)))
        body.turn_at(bone, own.turn(FORWARD, key("lean") / len(spine)))
        body.turn_at(bone, own.turn(AHEAD, key("chest_side") / len(spine)))
    # HE LOOKS AHEAD whatever the chest does, unless the key says otherwise.
    body.turn_at("neck_01", own.turn(FORWARD, -0.7 * key("lean") + 0.5 * key("nod")))
    body.turn_at("neck_01", own.turn(own.TO_THE_LEFT, -0.45 * key("chest_turn") + 0.5 * key("head_turn")))
    body.turn_at("head", own.turn(FORWARD, 0.5 * key("nod")))
    body.turn_at("head", own.turn(own.TO_THE_LEFT, -0.45 * key("chest_turn") + 0.5 * key("head_turn")))
    for side in "lr":
        place, rotation = feet[side]
        out = 0.22 if side == "l" else -0.22
        body.reach(f"thigh_{side}", f"calf_{side}", f"foot_{side}", own.add(place, own.times(steps(keys, f"foot_{side}", second), grown)), own.unit((out, 1.0, 0.25)))
        body.turn_at(f"foot_{side}", own.after(rotation, own.back(body.at[f"foot_{side}"][1])))
        if side == "r" and key("toe_r"):
            body.turn_at("foot_r", own.turn(FORWARD, -key("toe_r")))
    arms(body, key)
    return finish(body)


def walks(bought, parents, share):
    """One moment of a bought run with his own arms and a straighter back; `share` of the loop is over."""
    body, swing = own.Body(bought, parents), math.sin(2.0 * math.pi * share)
    way = own.less(body.at["neck_01"][0], body.at["pelvis"][0])
    leans = math.degrees(math.atan2(way[1], way[2]))
    spine = spine_of(body)
    for bone in spine:
        body.turn_at(bone, own.turn(FORWARD, (4.0 - leans) / len(spine)))
    body.turn_at("neck_01", own.turn(FORWARD, 0.8 * (leans - 4.0)))
    now = {**STAND, "hand_r": own.add(STAND["hand_r"], (0.0, 0.10 * swing, 0.0)), "hand_l": own.add(STAND["hand_l"], (0.0, 0.03 * swing, 0.0))}
    arms(body, now.__getitem__)
    return finish(body)
