"""How Death's servants move: every bone at each moment of their clips, worked out from a few key poses. The Barrow Guard is the first.

Plain Python without Unreal, so a clip can be drawn and tested without the editor. The servants stand on the bones of the player's
skeleton, in the size of the player (180 cm); the game gives each its height (`HEIGHTS`). The arithmetic of a bent body is that of
`own_movements.py`. THESE ARE CLIPS OF THEIR OWN AND NOT OF THE PLAYER, so this file's name does not begin with `own_movements_`.

Everything is in the space of the mesh, in centimetres: +Y is forward, +Z is up, the right hand is on the side of negative X. A turn is
positive to the left, a lean positive forward.

HOW THE DEAD MOVE, the coordinator's word of 2026-12-23: they do not breathe. At rest they stand quite still, and one part at a time moves
with a jolt. They are slow into a blow and still after it. No two steps of a walk are alike.
"""
from __future__ import annotations

import json
import math
from pathlib import Path

from own_movements import SPINE, TO_THE_LEFT, Body, across, add, after, angle_about, back, between, cross, dot, from_to, less, size, times, turn, turned, unit

#: How tall each stands in the game. The bones are the player's, 180 cm.
HEIGHTS = {"BarrowGuard": 205.0, "Husk": 165.0, "BoneReaper": 290.0, "SkeletalMage": 185.0}
#: How fast a servant walks in the game (`docs`: every one of the four), and so how fast its clip has to go in the size of the player.
WALKS_CM_PER_SECOND = 440.0

#: THE BARROW GUARD'S SWORD AND SHIELD ARE PART OF ITS MESH. Which way the sword points, seen from the right hand, and where on the hand the
#: grip is; which way the stone looks and where its crown is, seen from the left forearm. Worked out on 2026-12-23 from the rest pose of the
#: skeleton and `barrow_guard` in `tools/models/death_servant_shapes.py`. The forearm itself runs along (1, 0, 0).
SWORD, GRIP, SWORD_LONG = (-0.1905, -0.1231, 0.9739), (-10.893, 2.655, 3.325), 75.0
STONE_LOOKS, STONE_CROWN = (0.0, 0.2690, 0.9631), (0.0, 0.9631, -0.2690)
#: How far the middle of the stone is before the forearm, and how thick the stone is.
STONE_BEFORE, STONE_THICK = 9.05, 5.5
#: THE BONE REAPER'S SCYTHE hangs on its right hand by the same grip: which way its shaft runs to the blade, and how much of it is on either side
#: of the grip; which way the blade goes from the end of it, and how far. The way of the right hand's fingers and its palm. THE LEFT HAND'S OWN
#: DIRECTIONS ARE THE OPPOSITE ones of all of these.
SHAFT, SHAFT_LONG, SHAFT_BELOW, BLADE, BLADE_LONG = SWORD, 101.0, 50.5, (-0.9763, -0.0800, -0.2011), 74.0
#: THE SKELETAL MAGE'S STAFF, a spine with the pelvis on top, seen from the right hand: where the hand goes round it, how much of it is below that, and the light
#: between the wings of the pelvis. It points as the sword does. Measured by the session that builds the body, 2026-12-23.
STAFF_GRIP, STAFF_BELOW, STAFF_LIGHT = (-8.9, 1.9, 3.3), 109.4, (-26.5, -12.1, 96.7)
#: HIS OPEN MOUTH, where his bolts leave (`docs/Skill_Looks.md`, Bone Choir), seen from the head: (0, 9.4, 160.3) at rest in his 185 cm, `SkeletalMage_places.json`.
MOUTH = (-6.6, 8.5, 0.0)
#: The Barrow Guard's sword lies there too: at `GRIP`, where the scythe is held, the bones of two fingers would run through it.
SWORD_GRIP = STAFF_GRIP
FINGERS, PALM = (-0.9943, -0.1051, 0.0177), (-0.1027, 0.9891, 0.1050)

#: WHERE A LONG WEAPON HANGS. At rest this bone lies exactly on the right hand, so a weapon has the same place seen from either.
WEAPON_BONE = "ik_hand_gun"
#: How far a forearm rolls to each side, in degrees, from where the bent elbow leaves it. A living one goes about as far.
MOST_ROLL = 85.0
#: THE ARMS OF THE CLIPS IN WHICH A WEAPON IS SWUNG. `hold` finds an easy arm for one moment, but in a swing the easy arm of one moment is far from that of the next, and
#: the arm would leap. So for these clips a search over every turn of the hand round the weapon and every place of the elbow has found the smoothest way through that keeps
#: the forearm's roll and the wrist's bend small. {clip: {side: {"from": second, "every": seconds, "fingers": [way], "elbow": [way]}}}
SWUNG = json.loads((Path(__file__).resolve().parent / "own_bodies_death_arms.json").read_text(encoding="utf-8"))

RIGHT_SIDE, FORWARD, UP = (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0)


# ---------------------------------------------------------------------------
# A body from the figures of one moment
# ---------------------------------------------------------------------------


def lay(body: Body, bone, pairs):
    """Turn a bone so that the first direction in it lies along its goal, and the second as nearly as the first lets it."""
    (first, goal), (second, further) = pairs
    body.turn_at(bone, from_to(turned(body.at[bone][1], first), goal))
    along = unit(goal)
    was, then = across(turned(body.at[bone][1], second), along), across(further, along)
    body.turn_at(bone, turn(along, math.degrees(math.atan2(dot(cross(was, then), along), dot(was, then)))))


def close_the_hand(body: Body, side, degrees):
    """Bend the fingers round what the hand holds, each of the three joints by as much."""
    if f"index_01_{side}" not in body.at:
        return
    along = less(body.at[f"index_01_{side}"][0], body.at[f"pinky_01_{side}"][0])
    for finger in ("index", "middle", "ring", "pinky"):
        for joint in ("01", "02", "03"):
            body.turn_at(f"{finger}_{joint}_{side}", turn(along, degrees if side == "l" else -degrees))


def stand(base, parents, whose, now):
    """The whole body from the figures `now` of one moment, a function of their name.

    `pelvis`: from its place at rest. `hips_lean`: how far the hips themselves are laid forward; upright, only the back bends. `hips_turn`, `hips_side`, `chest_turn`, `lean`, `chest_side`: how the trunk is bent; `side` is positive to
    the left. `head_turn`, `nod`, `head_side`: the skull against the room, not against the chest. `foot_l`, `foot_r`: from their places at rest;
    `heel_l`, `heel_r`: how far the heel is up, in degrees, the ball staying where it is. `sunk`: how deep the whole body is in the floor.
    The figures of the arms are those of `whose` body, see `ARMS`. ARMS ARE GIVEN AGAINST THE ROOM, so a shield stays before the body while
    the chest is shaken.
    """
    body = Body(base, parents)
    body.rest, body.pins = base, {side: hinge_of(*(base[f"{bone}_{side}"][0] for bone in ("upperarm", "lowerarm", "hand"))) for side in "lr"}
    rest = {side: (body.at[f"foot_{side}"], body.at[f"ball_{side}"][0]) for side in "lr"}
    body.move("pelvis", now("pelvis"))
    body.turn_at("pelvis", turn(TO_THE_LEFT, now("hips_turn")))
    body.turn_at("pelvis", turn(FORWARD, now("hips_side")))
    body.turn_at("pelvis", turn(RIGHT_SIDE, -now("hips_lean")))
    spine = [bone for bone in SPINE if bone in body.at]
    for bone in spine:
        body.turn_at(bone, turn(TO_THE_LEFT, (now("chest_turn") - now("hips_turn")) / len(spine)))
        body.turn_at(bone, turn(RIGHT_SIDE, -(now("lean") - now("hips_lean")) / len(spine)))
        body.turn_at(bone, turn(FORWARD, (now("chest_side") - now("hips_side")) / len(spine)))
    body.turn_at("neck_01", turn(RIGHT_SIDE, now("lean") - now("nod")))
    body.turn_at("neck_01", turn(FORWARD, now("head_side") - now("chest_side")))
    body.turn_at("neck_01", turn(TO_THE_LEFT, now("head_turn") - now("chest_turn")))
    for side in "lr":
        (place, rotation), ball = rest[side]
        tips = turn(RIGHT_SIDE, -now(f"heel_{side}"))
        goal = add(add(ball, now(f"foot_{side}")), turned(tips, less(place, ball)))
        body.reach(f"thigh_{side}", f"calf_{side}", f"foot_{side}", goal, (0.12 if side == "l" else -0.12, 1.0, -now("hips_lean") / 45.0))
        body.turn_at(f"foot_{side}", after(after(tips, rotation), back(body.at[f"foot_{side}"][1])))
        body.turn_at(f"ball_{side}", turn(RIGHT_SIDE, now(f"heel_{side}")))

    body.at.pop(WEAPON_BONE, None)
    ARMS[whose](body, now)
    body.at.setdefault(WEAPON_BONE, body.at["hand_r"])
    for side in "lr":
        hinge_the_elbow(body, side)
    return sink(body, now("sunk"))


def hinge_of(shoulder, elbow, wrist):
    """The pin a bent elbow turns on, from the three places."""
    return unit(cross(less(shoulder, elbow), less(wrist, elbow)))


def best_elbow(body: Body, side, wrist, seat, toward):
    """To which side the elbow goes when the hand is at `wrist`, turned as `seat`: the one that asks least of the arm. Every place on the circle the elbow can be on is
    weighed: how far the forearm would have to roll, how far the wrist to bend, how far it is from `toward`, the side the key pose names. THE MIDDLE OF THE GOOD ONES and
    not the best one alone, so that the elbow does not leap from one place to another between two pictures."""
    first, second, last = (body.at[f"{bone}_{side}"][0] for bone in ("upperarm", "lowerarm", "hand"))
    upper, lower = size(less(second, first)), size(less(last, second))
    way = less(wrist, first)
    far_ = min(max(size(way), abs(upper - lower) + 0.02), upper + lower - 0.02)
    way = unit(way)
    along = (upper * upper - lower * lower + far_ * far_) / (2.0 * far_)
    out = math.sqrt(max(upper * upper - along * along, 0.0))
    named = unit(across(toward, way))
    rest_along = unit(less(body.rest[f"hand_{side}"][0], body.rest[f"lowerarm_{side}"][0]))
    turns = after(seat, back(body.rest[f"hand_{side}"][1]))
    weighed = []
    for step in range(-12, 13):
        goes = turned(turn(way, step * 10.0), named)
        elbow = add(first, add(times(way, along), times(goes, out)))
        forearm = unit(less(add(first, times(way, far_)), elbow))
        pin = hinge_of(first, elbow, add(first, times(way, far_)))
        points = turned(turns, rest_along)
        bend = math.degrees(math.atan2(size(cross(points, forearm)), dot(points, forearm)))
        level = turned(from_to(points, forearm), turned(turns, body.pins[side]))
        rolls = abs(angle_about(forearm, pin, level))
        weighed.append((max(0.0, rolls - 45.0) ** 2 / 500.0 + max(0.0, bend - 35.0) ** 2 / 300.0 + (step / 7.0) ** 2, goes))
    least = min(cost for cost, _ in weighed)
    middle = (0.0, 0.0, 0.0)
    for cost, goes in weighed:
        middle = add(middle, times(goes, math.exp(least - cost)))
    return middle


def as_far_as_it_rolls(wanted):
    """How far a forearm rolls that should roll by `wanted`. PAST ITS END IT COMES BACK SLOWLY, to nought at half a circle, so that it never flips from one end to the
    other between two pictures."""
    over = abs(wanted) - MOST_ROLL
    return wanted if over <= 0.0 else math.copysign(MOST_ROLL * (1.0 - over / (180.0 - MOST_ROLL)), wanted)


def swung(name, side, second):
    """The way the fingers point and the side the elbow is on, for one arm at one moment of a clip in `SWUNG`; otherwise None."""
    arm = SWUNG.get(name, {}).get(side)
    if arm is None:
        return None
    last = len(arm["fingers"]) - 1
    along = min(max((second - arm["from"]) / arm["every"], 0.0), float(last))
    first = min(int(along), last - 1)
    part = along - first

    def way(kept):
        # A CURVE THROUGH ALL OF THEM, so that nothing stops at each.
        one, two, three, four = (kept[min(max(index, 0), last)] for index in range(first - 1, first + 3))
        return unit(tuple(0.5 * (2.0 * b + (c - a) * part + (2.0 * a - 5.0 * b + 4.0 * c - d) * part ** 2 + (3.0 * b - a - 3.0 * c + d) * part ** 3)
                          for a, b, c, d in zip(one, two, three, four, strict=True)))
    return way(arm["fingers"]), way(arm["elbow"])


def follows_the_elbow(body: Body, side):
    """The upper arm rolls in the shoulder, and the forearm and the hand go with the elbow like a door on its pin: a forearm that is not rolled at all."""
    upper, lower, hand = (f"{bone}_{side}" for bone in ("upperarm", "lowerarm", "hand"))
    wanted = hinge_of(*(body.at[bone][0] for bone in (upper, lower, hand)))
    for bone, further in ((upper, lower), (lower, hand)):
        along = unit(less(body.at[further][0], body.at[bone][0]))
        pin = turned(after(body.at[bone][1], back(body.rest[bone][1])), body.pins[side])
        # THE PLACES ARE RIGHT ALREADY: what hangs from the upper arm does not swing round with it.
        stays = {one: body.at[one] for one in body.below(lower)} if bone == upper else {}
        body.turn_at(bone, turn(along, angle_about(along, pin, wanted)))
        body.at.update(stays)


def hinge_the_elbow(body: Body, side):
    """AN ELBOW ONLY BENDS. The ulna (`lowerarm`) follows the upper arm like a door on its pin; the forearm's roll is taken by the radius, half of it at
    `lowerarm_twist_02`, all of it at `lowerarm_twist_01`, so that the two bones cross as real ones do. THE HAND AND ALL IT HOLDS STAY WHERE THEY ARE. Until
    2026-12-23 the whole forearm rolled as one piece, and real bones came 2.2 cm apart."""
    lower, hand, near, wrist = (f"{bone}_{side}" for bone in ("lowerarm", "hand", "lowerarm_twist_02", "lowerarm_twist_01"))
    if near not in body.at:
        return
    rolled = {bone: body.at[bone] for bone in [lower, *body.below(hand)]}
    follows_the_elbow(body, side)
    along = unit(less(body.at[hand][0], body.at[lower][0]))
    any_way = across(PALM, along)
    rolls = angle_about(along, any_way, turned(after(rolled[lower][1], back(body.at[lower][1])), any_way))
    for bone, share in ((near, 0.5), (wrist, 1.0)):
        place, rotation = body.at[bone]
        body.at[bone] = (place, after(turn(along, rolls * share), rotation))
    del rolled[lower]
    body.at.update(rolled)


def sword_and_stone(body: Body, now):
    """The Barrow Guard. `sword_hand`: seen from the right shoulder. `sword`: the way the blade points. `shrug`: how far the left shoulder is
    pulled up, in degrees. `shield_elbow`: the way from the left shoulder to the elbow. `stone`, `crown`: the way the shield looks and where its
    upper end is."""
    shoulder = body.at["upperarm_r"][0]
    wrist = add(shoulder, now("sword_hand"))
    # THE HAND TAKES THE SWORD FROM WHERE ITS FOREARM COMES. The edge goes with it, and only the way the sword points is the key pose's.
    hold(body, "r", unit(now("sword")), now("sword_elbow"), lambda seat: wrist, grip=SWORD_GRIP, found=now("swung_r"))
    close_the_hand(body, "r", 47.0)

    body.turn_at("clavicle_l", turn(FORWARD, -now("shrug")))
    shoulder, elbow = body.at["upperarm_l"][0], body.at["lowerarm_l"][0]
    body.turn_at("upperarm_l", from_to(less(elbow, shoulder), now("shield_elbow")))
    lay(body, "lowerarm_l", ((STONE_LOOKS, now("stone")), (STONE_CROWN, now("crown"))))
    close_the_hand(body, "l", 34.0)


def staff_and_claw(body: Body, now):
    """The Skeletal Mage. `staff_foot`: where the lower end of the staff is, in the room. `staff`: the way from there to its head. The left hand is a claw."""
    way = unit(now("staff"))
    grip = add(add(now("staff_foot"), times(way, STAFF_BELOW)), (0.0, 0.0, now("sunk")))
    body.turn_at("clavicle_r", turn(FORWARD, now("shrug_r")))
    hold(body, "r", way, now("elbow_r"), lambda seat: less(grip, turned(seat, STAFF_GRIP)), STAFF_GRIP, now("swung_r"))
    close_the_hand(body, "r", now("closed_r"))
    # ITS FACE LOOKS FORWARD, whichever way the hand has gone round it, and down when it is laid forward.
    seat = seat_of(way, turned(from_to(UP, way), FORWARD))
    body.at[WEAPON_BONE] = (less(grip, turned(seat, STAFF_GRIP)), seat)
    claw(body, "l", now)


def two_claws(body: Body, now):
    """The Husk, whose hands are empty."""
    for side in "lr":
        claw(body, side, now)


def claw(body: Body, side, now):
    """`claw`: where the wrist is, seen from the shoulder. `planted`: from nought to one, how far it is instead at `spot`, a place in the room.
    `elbow`: to which side the elbow is. `palm`: the way the palm looks. `wrist`: how far the hand is bent toward the palm, in degrees. `closed`: how
    far each joint of the fingers is bent. `shrug`: how far the shoulder is pulled up."""
    upper, lower, hand = (f"{bone}_{side}" for bone in ("upperarm", "lowerarm", "hand"))
    body.turn_at(f"clavicle_{side}", turn(FORWARD, now(f"shrug_{side}") * (-1.0 if side == "l" else 1.0)))
    goal, held = add(body.at[upper][0], now(f"claw_{side}")), now(f"planted_{side}")
    spot = add(now(f"spot_{side}"), (0.0, 0.0, now("sunk")))
    body.reach(upper, lower, hand, add(times(goal, 1.0 - held), times(spot, held)), now(f"elbow_{side}"))
    along = unit(less(body.at[hand][0], body.at[lower][0]))
    palm = PALM if side == "r" else times(PALM, -1.0)
    # THE FOREARM IS ROLLED, the wrist only bent; and no forearm rolls further than `MOST_ROLL`.
    follows_the_elbow(body, side)
    rolls = angle_about(along, turned(body.at[hand][1], palm), now(f"palm_{side}"))
    body.turn_at(lower, turn(along, as_far_as_it_rolls(rolls)))
    looks = turned(body.at[hand][1], palm)
    body.turn_at(hand, turn(cross(along, looks), now(f"wrist_{side}")))
    close_the_hand(body, side, now(f"closed_{side}"))


def scythe(body: Body, now):
    """The Bone Reaper. `grip`: where the right hand holds the shaft, in the room. `shaft`: the way to the blade's end. `blade`: the way the
    blade goes from there. `sweep`: how far all three are turned round the body, positive to the left. `left_holds`: whether the left hand is on
    the shaft, `left_on` centimetres from the right one toward the blade; otherwise it is a claw. `elbow_r`: as for a claw."""
    swept, axis = turn(TO_THE_LEFT, now("sweep")), (body.at["pelvis"][0][0], body.at["pelvis"][0][1], 0.0)
    shaft, blade = unit(turned(swept, now("shaft"))), turned(swept, now("blade"))
    grip = add(add(axis, turned(swept, less(now("grip"), axis))), (0.0, 0.0, now("sunk")))
    seat = seat_of(shaft, blade)
    body.at[WEAPON_BONE] = (less(grip, turned(seat, GRIP)), seat)
    take_the_shaft(body, "r", grip, shaft, now)
    if now("left_holds"):
        take_the_shaft(body, "l", add(grip, times(shaft, now("left_on"))), shaft, now)
    else:
        claw(body, "l", now)


def seat_of(shaft, blade):
    """How a hand is turned that holds a shaft pointing `shaft`, its fingers as nearly toward `blade` as the shaft lets them."""
    seat = from_to(SHAFT, shaft)
    was, then = across(turned(seat, FINGERS), shaft), across(blade, shaft)
    return after(turn(shaft, math.degrees(math.atan2(dot(cross(was, then), shaft), dot(was, then)))), seat)


def take_the_shaft(body: Body, side, there, shaft, now):
    """The hand takes the shaft at `there` FROM WHERE ITS FOREARM COMES: it is turned round the shaft until the wrist is bent as little as can be. So the weapon
    hangs on `WEAPON_BONE` and not on the hand; while it hung on the hand, the Bone Reaper's wrist was bent by 123 degrees (measured 2026-12-23)."""
    body.turn_at(f"clavicle_{side}", turn(FORWARD, now(f"shrug_{side}") * (-1.0 if side == "l" else 1.0)))
    grip = times(GRIP, 1.0 if side == "r" else -1.0)
    hold(body, side, shaft, now(f"elbow_{side}"), lambda seat: less(there, turned(seat, grip)), found=now(f"swung_{side}"))
    close_the_hand(body, side, now(f"closed_{side}"))


def hold(body: Body, side, points, elbow, wrist_of, grip=GRIP, found=None):
    """The hand holds a thing that `points` somewhere, and is turned round it until the wrist is bent as little as can be. `wrist_of`: where the wrist is when the hand
    is turned so. `elbow`: the side the key pose names for the elbow. `found`: what `swung` says, which goes before both."""
    upper, lower, hand = (f"{bone}_{side}" for bone in ("upperarm", "lowerarm", "hand"))
    own = 1.0 if side == "r" else -1.0
    seat = from_to(times(SHAFT, own), points)
    comes_from = body.at[upper][0]
    for _ in range(1 if found else 5):
        there = add(wrist_of(seat), turned(seat, times(grip, own)))
        was, then = across(turned(seat, times(FINGERS, own)), points), across(found[0] if found else less(there, comes_from), points)
        seat = after(turn(points, math.degrees(math.atan2(dot(cross(was, then), points), dot(was, then)))), seat)
        there = wrist_of(seat)
        if found:
            body.reach(upper, lower, hand, there, found[1])
            break
        body.reach(upper, lower, hand, there, best_elbow(body, side, there, seat, elbow))
        comes_from = times(add(comes_from, body.at[lower][0]), 0.5)
    follows_the_elbow(body, side)
    along = unit(less(body.at[hand][0], body.at[lower][0]))
    palm = times(PALM, own)
    rolls = angle_about(along, turned(body.at[hand][1], palm), turned(seat, palm))
    body.turn_at(lower, turn(along, as_far_as_it_rolls(rolls)))
    body.turn_at(hand, after(seat, back(body.at[hand][1])))


#: What each carries.
ARMS = {"BarrowGuard": sword_and_stone, "Husk": two_claws, "BoneReaper": scythe, "SkeletalMage": staff_and_claw}


def sink(body: Body, deep):
    for bone, (place, rotation) in body.at.items():
        if bone != "root":
            body.at[bone] = (add(place, (0.0, 0.0, -deep)), rotation)
    for bone, follows in (("ik_foot_l", "foot_l"), ("ik_foot_r", "foot_r"), ("ik_hand_l", "hand_l"), ("ik_hand_r", "hand_r")):
        if bone in body.at:
            body.at[bone] = body.at[follows]
    return body.at


# ---------------------------------------------------------------------------
# A walk
# ---------------------------------------------------------------------------


def footfalls(walk, pace):
    """When each foot comes down and how long it stays: {side: (second, seconds on the floor)}, and the length of the whole circle."""
    left, right = walk["steps"]
    return {"l": (0.0, walk["stands"][0]), "r": (right / pace, walk["stands"][1])}, (left + right) / pace


def of_a_walk(walk, pace, second):
    """The figures of a walk at one moment, for `stand`. `steps`: how far the left foot comes down before the right one, and the right before the
    left. `stands`: how long each stays on the floor. `twists`: how far hips and chest turn against each other. `carried`: which figures of the
    arms go with the chest. `drags`: what is added while the right leg stands.

    A FOOT ON THE FLOOR goes back exactly as fast as the body goes forward, so in the game it stays where it was set down."""
    falls, circle = footfalls(walk, pace)
    now = dict(walk["holds"])
    shaken = 0.0
    for side, (down, stays) in falls.items():
        since = (second - down) % circle
        ahead = pace * stays * walk["ahead"]
        x = walk["narrower"] * (-1.0 if side == "l" else 1.0)
        if since <= stays:
            lifted = max(0.0, since / stays - 0.6) / 0.4
            now[f"foot_{side}"], now[f"heel_{side}"] = (x, ahead - pace * since, 0.0), walk["heel"] * lifted * lifted
        else:
            # THROUGH THE AIR it leaves and arrives with the speed of the floor, so nothing jerks.
            part, wide = (since - stays) / (circle - stays), circle - stays
            start = ahead - pace * stays
            y = ((2 * part ** 3 - 3 * part ** 2 + 1) * start + (part ** 3 - 2 * part ** 2 + part) * -pace * wide
                 + (3 * part ** 2 - 2 * part ** 3) * ahead + (part ** 3 - part ** 2) * -pace * wide)
            over = math.sin(math.pi * part) ** 2
            # A STIFF LEG GOES ROUND ON THE OUTSIDE, because it does not bend enough to pass under the body.
            out = walk["swings_out"][side == "r"] * over
            now[f"foot_{side}"] = (x + (out if side == "l" else -out), y, walk["lifts"][side == "r"] * over)
            now[f"heel_{side}"] = walk["heel"] * max(0.0, 1.0 - 2.0 * part) ** 2
        # EACH FOOT COMES DOWN HARD, and that goes up through the bones.
        shaken += walk["shakes"][side == "r"] * (since / 0.035) * math.exp(1.0 - since / 0.035)
    low, side_ = 0.0, 0.0
    for n, side in enumerate("lr"):
        since = (second - falls[side][0]) % circle
        if since < falls[side][1]:
            under = math.sin(math.pi * since / falls[side][1])
            low, side_ = -walk["gives"][n] * under, (1.0 if side == "l" else -1.0) * under
    x, y, z = walk["holds"]["pelvis"]
    now["pelvis"] = (x + 2.0 * side_, y, z + low)
    # THE HIP OF THE LEG IN THE AIR IS PULLED UP, the chest leans over the leg that stands.
    now["hips_side"] = walk["holds"]["hips_side"] + walk["rolls"] * side_
    now["chest_side"] = walk["holds"]["chest_side"] + walk["rolls"] * 0.8 * side_
    now["nod"] = walk["holds"]["nod"] + shaken
    # THE SHOULDERS TURN AGAINST THE HIPS: the hip goes forward with the leg that comes down, the shoulder of that side back.
    since, first = second % circle, falls["r"][0]
    wave = math.cos(math.pi * since / first) if since < first else -math.cos(math.pi * (since - first) / (circle - first))
    hips, chest = walk["twists"]
    now["hips_turn"] = walk["holds"]["hips_turn"] - hips * wave
    now["chest_turn"] = walk["holds"]["chest_turn"] + chest * wave
    carried = turn(TO_THE_LEFT, chest * wave)
    for figure in walk["carried"]:
        now[figure] = turned(carried, now[figure])
    # AND ONCE IN EVERY TWO STEPS what the body carries, or its bad side, drags it over: while it stands on the right leg.
    drags = math.sin(math.pi * (since - first) / (circle - first)) ** 2 if since > first else 0.0
    for figure, by in walk["drags"].items():
        now[figure] = add(now[figure], times(by, drags)) if isinstance(by, tuple) else now[figure] + by * drags
    if "staff" in walk:
        on_a_staff(walk["staff"], now, pace, second, circle)
    return now


def on_a_staff(staff, now, pace, second, circle):
    """ONCE IN EVERY TWO STEPS THE STAFF IS SET DOWN, WITH ONE JOLT, and the body goes past it; then its lower end is dragged along the floor behind, and swung ahead
    again. `down`: when it is set down. `stays`: how long. `drags`: how long it is dragged then. `ahead`: how far before the body it is set down. `out`: how far to
    the side. `hand`: where the body carries the hand. `jolt`: what the setting down adds to the figures for a moment."""
    since = (second - staff["down"]) % circle
    behind, wide = staff["ahead"] - pace * staff["stays"], circle - staff["stays"] - staff["drags"]
    y, z = staff["ahead"] - pace * since, 0.0
    if since > staff["stays"]:
        part = max(0.0, (since - staff["stays"] - staff["drags"]) / wide)
        y = behind + (staff["ahead"] - behind) * part * part * (3.0 - 2.0 * part)
        z = staff["lifts"] * math.sin(math.pi * part) ** 2
    foot = (staff["out"], y, z)
    now["staff_foot"], now["staff"] = foot, less(staff["hand"], foot)
    jolt = (since / 0.05) * math.exp(1.0 - since / 0.05)
    for figure, by in staff["jolt"].items():
        now[figure] = add(now[figure], times(by, jolt)) if isinstance(by, tuple) else now[figure] + by * jolt


# ---------------------------------------------------------------------------
# Falling apart
# ---------------------------------------------------------------------------


def of_a_fall(body: Body, pieces, second, falls_with, sinks_from, sinks_by, ends):
    """The body in pieces at one moment. A piece is a bone with all that hangs from it, except what is a piece of its own.

    THE HEAP LIES FOR A SECOND, then it is in the floor half a second later: one that was gone after a tenth of a second looked like a fault (2026-12-24).

    BONES LEAVE THEIR PLACES HERE, and for most of its bones the player's skeleton may be told to take only the turning out of a clip; then what is left of a
    body has to be shown with that turned off."""
    before = {bone: where for bone, where in body.at.items()}
    whose = {}
    for first in pieces:
        for bone in body.below(first):
            # THE NEAREST PIECE ABOVE a bone has it.
            if bone not in whose or first in body.below(whose[bone]):
                whose[bone] = first
    # THE WEAPON'S BONE HANGS FROM NO PART OF THE BODY. When it is no piece of its own it goes with the right hand.
    whose.setdefault(WEAPON_BONE, whose["hand_r"])
    sunk = sinks_by * max(0.0, (second - sinks_from) / (ends - sinks_from))
    moved = {}
    for first, piece in pieces.items():
        middle = before[first][0]
        goes = max(0.0, second - piece["waits"])
        lies = max(piece["lies"], 0.0)
        takes = (math.sqrt(piece["starts"] ** 2 + 2.0 * falls_with * max(0.0, middle[2] - lies)) - piece["starts"]) / falls_with
        down = min(middle[2] - lies, piece["starts"] * goes + falls_with * goes * goes / 2.0) if middle[2] > lies else 0.0
        part = min(1.0, goes / takes) if takes > 0.0 else 1.0
        moved[first] = (middle, add(middle, (piece["goes"][0] * part, piece["goes"][1] * part, -down)), turn(piece["about"], piece["turns"] * part))
    for bone, first in whose.items():
        middle, there, turns = moved[first]
        place, rotation = before[bone]
        body.at[bone] = (add(there, turned(turns, less(place, middle))), after(turns, rotation))
    return sink(body, sunk)


# ---------------------------------------------------------------------------
# The Barrow Guard
# ---------------------------------------------------------------------------

#: How it stands: broad, the left side and the stone lid toward the enemy, the sword's point toward the floor.
GUARD = {"pelvis": (0.0, -7.0, -21.0), "hips_lean": 8.0, "hips_turn": -14.0, "hips_side": 0.0, "chest_turn": -24.0, "lean": 25.0, "chest_side": 0.0, "head_turn": 0.0, "nod": 0.0,
         "head_side": 0.0, "foot_l": (4.0, 17.0, 0.0), "foot_r": (-7.0, -19.0, 0.0), "heel_l": 0.0, "heel_r": 0.0, "sword_hand": (-14.0, 10.0, -46.0),
         "sword_elbow": (0.76, -0.54, -0.35), "sword": (-0.15, 0.82, -0.55), "shield_elbow": (0.28, 0.70, -0.66), "stone": (0.16, 1.0, 0.06),
         "crown": (0.0, -0.06, 1.0), "shrug": 0.0, "sunk": 0.0}
#: Under the lid, still in the floor.
CROUCHED = {**GUARD, "pelvis": (0.0, -8.0, -42.0), "hips_turn": 0.0, "chest_turn": 0.0, "lean": 34.0, "nod": 34.0, "sword_hand": (-23.8, 14.2, -47.6), "sword": (0.287, 0.406, -0.977),
            "foot_l": (2.0, 10.0, 0.0), "foot_r": (-4.0, -14.0, 0.0), "heel_r": 20.0, "shrug": 30.0, "shield_elbow": (0.34, 0.6, 0.7), "stone": (0.0, 0.06, 1.0), "crown": (0.0, -1.0, 0.06)}

GUARD_RUNS = {
    "steps": (153.6, 129.7), "stands": (0.215, 0.195), "ahead": 0.44, "narrower": 2.0, "lifts": (5.0, 8.0), "swings_out": (15.0, 8.0), "rolls": 7.0,
    "heel": 34.0, "gives": (2.0, 5.0), "shakes": (9.0, 14.0), "twists": (11.0, 13.0), "carried": ("stone", "crown", "shield_elbow", "sword_hand", "sword"),
    # THE LID IS STONE: its side sinks, and the chest goes with it.
    "drags": {"pelvis": (4.0, 0.0, -1.0), "chest_side": 9.0, "head_side": 6.0, "shrug": -12.0, "crown": (0.17, 0.0, 0.0)},
    "holds": {**GUARD, "sword_elbow": (-0.6, -0.7, -0.2), "pelvis": (0.0, 3.0, -8.5), "hips_lean": 0.0, "hips_turn": -8.0, "chest_turn": -20.0, "lean": 17.0, "nod": -3.0, "sword_hand": (-16.0, -16.0, -45.0),
              "sword": (-0.25, -0.75, -0.45), "shield_elbow": (0.28, 0.70, -0.66), "stone": (0.10, 1.0, -0.04), "crown": (0.0, 0.04, 1.0)}}

#: What it comes to pieces in: when each lets go, how fast it is then, how far it goes to the side and forward, how it turns, and how high its joint lies.
GUARD_PIECES = {
    "pelvis": {"waits": 0.0, "starts": 90.0, "goes": (2.0, -8.0), "about": (1.0, 0.0, 0.0), "turns": 62.0, "lies": 9.0},
    "thigh_l": {"waits": 0.0, "starts": 40.0, "goes": (20.0, 6.0), "about": (0.35, 1.0, 0.0), "turns": 84.0, "lies": 6.0},
    "thigh_r": {"waits": 0.0, "starts": 60.0, "goes": (-18.0, 4.0), "about": (0.5, -1.0, 0.0), "turns": 86.0, "lies": 6.0},
    "calf_l": {"waits": 0.0, "starts": 0.0, "goes": (13.0, 16.0), "about": (-1.0, 0.4, 0.0), "turns": 82.0, "lies": 6.0},
    "calf_r": {"waits": 0.0, "starts": 0.0, "goes": (-9.0, -16.0), "about": (1.0, -0.3, 0.0), "turns": 80.0, "lies": 6.0},
    "foot_l": {"waits": 0.05, "starts": 0.0, "goes": (7.0, 5.0), "about": (0.0, 1.0, 0.0), "turns": 40.0, "lies": 5.0},
    "foot_r": {"waits": 0.03, "starts": 0.0, "goes": (-8.0, -3.0), "about": (0.0, 1.0, 0.0), "turns": -50.0, "lies": 5.0},
    # THE CHEST AND THE SKULL GO BACKWARD, away from the stone before them: forward they went through it.
    "spine_01": {"waits": 0.02, "starts": 90.0, "goes": (-4.0, -12.0), "about": (1.0, 0.2, 0.0), "turns": 60.0, "lies": 7.0},
    "spine_03": {"waits": 0.03, "starts": 110.0, "goes": (4.0, -20.0), "about": (1.0, 0.2, 0.1), "turns": 64.0, "lies": 11.0},
    "neck_01": {"waits": 0.02, "starts": 60.0, "goes": (-32.0, -48.0), "about": (1.0, -0.5, 0.0), "turns": 130.0, "lies": 11.0},
    "upperarm_r": {"waits": 0.02, "starts": 80.0, "goes": (-20.0, 2.0), "about": (0.3, -1.0, 0.0), "turns": 70.0, "lies": 6.0},
    "lowerarm_r": {"waits": 0.04, "starts": 60.0, "goes": (-26.0, 8.0), "about": (1.0, 0.5, 0.0), "turns": 66.0, "lies": 5.0},
    "hand_r": {"waits": 0.0, "starts": 40.0, "goes": (-24.0, 16.0), "about": (1.0, 0.0, 0.4), "turns": 58.0, "lies": 5.0},
    "upperarm_l": {"waits": 0.03, "starts": 80.0, "goes": (16.0, 0.0), "about": (0.6, 1.0, 0.0), "turns": 60.0, "lies": 7.0},
    # THE LID COMES DOWN LAST AND FLAT, over the rest.
    "lowerarm_l": {"waits": 0.1, "starts": 40.0, "goes": (2.0, 26.0), "about": (1.0, 0.05, 0.0), "turns": 84.0, "lies": 22.0},
}

# ---------------------------------------------------------------------------
# The Husk
# ---------------------------------------------------------------------------

#: How it stands: bent in the back with the face up, the skull on its left shoulder, the long claws open beside its knees, where they are seen from above. The pose its body
#: was built and accepted in on 2026-12-24.
HUSK = {"pelvis": (0.0, -6.0, -13.0), "hips_lean": 0.0, "hips_turn": 6.0, "hips_side": 0.0, "chest_turn": 10.0, "lean": 44.0, "chest_side": 0.0, "head_turn": 0.0, "nod": -12.0,
        "head_side": 24.0, "foot_l": (3.0, -8.0, 0.0), "foot_r": (-4.0, 10.0, 0.0), "heel_l": 0.0, "heel_r": 0.0, "sunk": 0.0,
        "claw_l": (8.0, 20.0, -48.0), "claw_r": (-9.0, 26.0, -46.0), "planted_l": 0.0, "planted_r": 0.0, "spot_l": (22.0, 34.0, 5.0), "spot_r": (-24.0, 40.0, 5.0),
        "elbow_l": (0.8, -0.6, 0.1), "elbow_r": (-0.8, -0.6, 0.1), "palm_l": (-0.6, 0.2, -0.7), "palm_r": (0.6, 0.2, -0.7), "wrist_l": -15.0, "wrist_r": -15.0,
        "closed_l": 16.0, "closed_r": 20.0, "shrug_l": 0.0, "shrug_r": 6.0}
#: Flat on its face, the legs stretched out behind it.
HUSK_LIES = {"pelvis": (0.0, -36.0, -82.0), "hips_lean": 86.0, "lean": 90.0, "nod": 74.0, "head_side": 0.0, "foot_l": (4.0, -122.0, 0.0), "foot_r": (-6.0, -118.0, 0.0), "heel_l": 86.0, "heel_r": 86.0,
             "claw_l": (6.0, 30.0, 0.0), "claw_r": (-6.0, 32.0, 0.0), "palm_l": (0.0, 1.0, 0.0), "palm_r": (0.0, 1.0, 0.0), "wrist_l": 10.0, "wrist_r": 0.0, "closed_l": 4.0, "closed_r": 2.0}
#: Its weight on the one leg and on the other.
HUSK_LEFT = {"pelvis": (9.0, -6.0, -14.0), "hips_side": -6.0, "chest_side": 13.0, "claw_l": (14.0, 22.0, -46.0), "claw_r": (0.0, 26.0, -47.0)}
HUSK_RIGHT = {"pelvis": (-9.0, -4.0, -15.0), "hips_side": 6.0, "chest_side": -13.0, "claw_l": (0.0, 22.0, -48.0), "claw_r": (-17.0, 28.0, -43.0)}

#: The Effigy: upright for once, the chest thrown out, both arms held open to the sides, the skull back. THE FINGERS OF THE RIGHT HAND ARE SHUT round the crossbow.
EFFIGY = {"pelvis": (0.0, -7.0, -12.0), "hips_turn": 0.0, "chest_turn": 0.0, "lean": 3.0, "nod": -26.0, "head_side": 14.0, "head_turn": 0.0, "claw_l": (46.0, 12.0, 14.0), "claw_r": (-47.0, 12.0, 12.0),
          "elbow_l": (0.3, -0.5, -0.8), "elbow_r": (-0.3, -0.5, -0.8), "palm_l": (0.0, 1.0, 0.2), "palm_r": (0.0, 0.6, -0.8), "wrist_l": -18.0, "wrist_r": 0.0, "closed_l": 6.0, "closed_r": 70.0}

HUSK_LURCHES = {
    "steps": (190.0, 130.0), "stands": (0.15, 0.2), "ahead": 0.47, "narrower": 0.0, "lifts": (8.0, 12.0), "swings_out": (10.0, 4.0), "rolls": 9.0,
    "heel": 40.0, "gives": (1.0, 6.0), "shakes": (6.0, 16.0), "twists": (12.0, 16.0), "carried": ("claw_l", "claw_r", "elbow_l", "elbow_r"),
    # IT THROWS ITSELF ON THE RIGHT LEG, and the claws with it.
    "drags": {"pelvis": (-6.0, 6.0, -7.0), "chest_side": -12.0, "lean": 16.0, "head_side": -14.0, "claw_r": (0.0, 12.0, 14.0), "claw_l": (0.0, -10.0, 4.0)},
    # SEEN FROM ABOVE: the skull in front and up, the spine open to the camera, both hands before it.
    "holds": {**HUSK, "pelvis": (0.0, -8.0, -15.0), "hips_lean": 8.0, "lean": 58.0, "nod": -20.0, "head_side": 8.0, "claw_l": (4.0, 40.0, -34.0), "claw_r": (-2.0, 47.0, -24.0), "palm_l": (-0.5, -0.8, 0.0), "palm_r": (0.5, -0.8, 0.0), "wrist_l": 8.0, "wrist_r": 4.0, "closed_l": 22.0, "closed_r": 26.0}}

#: It falls on its face: the trunk goes over in one piece, because skin holds it together.
HUSK_PIECES = {
    "pelvis": {"waits": 0.0, "starts": 60.0, "goes": (3.0, 16.0), "about": (1.0, 0.12, 0.0), "turns": -46.0, "lies": 11.0},
    "neck_01": {"waits": 0.03, "starts": 60.0, "goes": (10.0, 34.0), "about": (1.0, 0.8, 0.0), "turns": -64.0, "lies": 11.0},
    "thigh_l": {"waits": 0.0, "starts": 40.0, "goes": (13.0, -4.0), "about": (1.0, 0.3, 0.0), "turns": 78.0, "lies": 7.0},
    "thigh_r": {"waits": 0.0, "starts": 40.0, "goes": (-14.0, -2.0), "about": (1.0, -0.4, 0.0), "turns": 70.0, "lies": 7.0},
    "calf_l": {"waits": 0.0, "starts": 0.0, "goes": (8.0, -22.0), "about": (1.0, 0.1, 0.0), "turns": 76.0, "lies": 6.0},
    "calf_r": {"waits": 0.0, "starts": 0.0, "goes": (-9.0, -20.0), "about": (1.0, -0.2, 0.0), "turns": 74.0, "lies": 6.0},
    "upperarm_l": {"waits": 0.02, "starts": 80.0, "goes": (14.0, 14.0), "about": (0.4, 1.0, 0.0), "turns": 74.0, "lies": 6.0},
    "upperarm_r": {"waits": 0.03, "starts": 80.0, "goes": (-15.0, 18.0), "about": (0.4, -1.0, 0.0), "turns": 70.0, "lies": 6.0},
    "lowerarm_l": {"waits": 0.02, "starts": 40.0, "goes": (19.0, 22.0), "about": (-1.0, 0.5, 0.0), "turns": 62.0, "lies": 5.0},
    "lowerarm_r": {"waits": 0.0, "starts": 40.0, "goes": (-20.0, 24.0), "about": (-1.0, -0.4, 0.0), "turns": 58.0, "lies": 5.0},
}

# ---------------------------------------------------------------------------
# The Skeletal Mage
# ---------------------------------------------------------------------------

#: How it stands: bent, leaning on the staff in its right hand, one hip dropped; the left hand hangs before the knee. The stand the body was modelled in.
MAGE = {"pelvis": (-3.5, -9.0, -9.5), "hips_lean": 14.0, "hips_turn": 10.0, "hips_side": -6.0, "chest_turn": -8.0, "lean": 31.0, "chest_side": -7.0, "head_turn": 10.0, "nod": 6.0,
        "head_side": 9.0, "foot_l": (5.0, 17.0, 0.0), "foot_r": (-5.0, -14.0, 0.0), "heel_l": 0.0, "heel_r": 14.0, "sunk": 0.0,
        "staff_foot": (-48.9, 41.4, 0.0), "staff": (0.05, -0.02, 1.0), "elbow_r": (-1.0, -0.2, -0.55), "closed_r": 47.0, "shrug_r": 10.0,
        "claw_l": (14.0, 22.0, -43.0), "planted_l": 0.0, "spot_l": (0.0, 0.0, 0.0), "elbow_l": (0.8, -0.7, -0.1), "palm_l": (-0.7, -0.5, 0.0), "wrist_l": 22.0, "closed_l": 16.0, "shrug_l": 2.0}

#: IT LEANS ON THE STAFF AS IT WALKS: set down once in two steps, and everything above the hips drops onto it.
MAGE_WALKS = {
    "steps": (139.0, 117.9), "stands": (0.19, 0.18), "ahead": 0.48, "narrower": 4.0, "lifts": (12.0, 16.0), "swings_out": (0.0, 0.0), "rolls": 2.0,
    "heel": 44.0, "gives": (0.0, 1.0), "shakes": (0.0, 3.0), "twists": (6.0, 3.0), "carried": (), "drags": {"head_side": 7.0},
    "staff": {"down": 0.0, "stays": 0.18, "drags": 0.14, "ahead": 60.0, "out": -46.0, "lifts": 12.0, "hand": (-40.0, 38.0, 106.0),
              "jolt": {"pelvis": (0.0, 0.0, -4.0), "lean": 7.0, "nod": 9.0, "chest_side": -4.0, "shrug_r": 9.0}},
    "holds": {**MAGE, "pelvis": (0.0, 0.0, -9.0), "hips_lean": 8.0, "hips_turn": 0.0, "hips_side": 0.0, "chest_turn": -4.0, "lean": 30.0, "chest_side": -4.0, "head_turn": 0.0, "nod": 4.0,
              "head_side": 5.0, "claw_l": (15.0, 17.0, -45.0)}}

#: It drops straight down into its own linen, the skull last.
MAGE_PIECES = {
    "pelvis": {"waits": 0.0, "starts": 60.0, "goes": (2.0, 2.0), "about": (1.0, 0.0, 0.0), "turns": 26.0, "lies": 9.0},
    "spine_01": {"waits": 0.02, "starts": 70.0, "goes": (0.0, 4.0), "about": (1.0, 0.0, 0.1), "turns": -36.0, "lies": 9.0},
    "spine_03": {"waits": 0.03, "starts": 90.0, "goes": (-3.0, 10.0), "about": (1.0, 0.3, 0.0), "turns": -52.0, "lies": 13.0},
    "neck_01": {"waits": 0.07, "starts": 40.0, "goes": (4.0, 9.0), "about": (1.0, 0.3, 0.0), "turns": -34.0, "lies": 26.0},
    "thigh_l": {"waits": 0.0, "starts": 40.0, "goes": (12.0, 10.0), "about": (0.9, 0.6, 0.0), "turns": 82.0, "lies": 6.0},
    "thigh_r": {"waits": 0.0, "starts": 40.0, "goes": (-12.0, 8.0), "about": (0.9, -0.6, 0.0), "turns": 80.0, "lies": 6.0},
    "calf_l": {"waits": 0.0, "starts": 0.0, "goes": (8.0, -12.0), "about": (1.0, 0.7, 0.0), "turns": 78.0, "lies": 6.0},
    "calf_r": {"waits": 0.0, "starts": 0.0, "goes": (-9.0, -10.0), "about": (1.0, -0.6, 0.0), "turns": 76.0, "lies": 6.0},
    "upperarm_l": {"waits": 0.02, "starts": 80.0, "goes": (8.0, 2.0), "about": (0.2, 1.0, 0.0), "turns": 58.0, "lies": 6.0},
    "upperarm_r": {"waits": 0.02, "starts": 80.0, "goes": (-8.0, 0.0), "about": (0.2, -1.0, 0.0), "turns": 60.0, "lies": 6.0},
    "lowerarm_l": {"waits": 0.01, "starts": 60.0, "goes": (4.0, 10.0), "about": (-0.6, 1.0, 0.0), "turns": 48.0, "lies": 5.0},
    "lowerarm_r": {"waits": 0.0, "starts": 60.0, "goes": (-6.0, 8.0), "about": (-0.6, -1.0, 0.0), "turns": 50.0, "lies": 5.0},
    # THE STAFF TOPPLES BESIDE IT when nothing holds it any more, and lies there with the rest.
    WEAPON_BONE: {"waits": 0.03, "starts": 90.0, "goes": (-24.0, 12.0), "about": (-0.94, -0.35, 0.0), "turns": 90.0, "lies": 11.0},
}

# /MAGE FIGURES
# ---------------------------------------------------------------------------
# The Bone Reaper
# ---------------------------------------------------------------------------

#: How it stands: bent under its own hump, the scythe in the right hand and its blade on the floor behind it, broad side up; the left hand hangs before the knee.
REAPER = {"pelvis": (0.0, -10.0, -16.0), "hips_lean": 22.0, "hips_turn": -10.0, "hips_side": 0.0, "chest_turn": -16.0, "lean": 60.0, "chest_side": -5.0, "head_turn": 6.0, "nod": 26.0,
          "head_side": 0.0, "foot_l": (3.0, 14.0, 0.0), "foot_r": (-5.0, -14.0, 0.0), "heel_l": 0.0, "heel_r": 0.0, "sunk": 0.0,
          "sweep": -154.0, "grip": (28.5, 3.2, 63.9), "shaft": (0.0, 0.828, -0.56), "blade": (1.0, 0.0, 0.0), "left_holds": 0.0, "left_on": -30.4,
          "elbow_r": (-0.4, -1.0, 0.0), "elbow_l": (0.8, -0.3, -0.4), "closed_r": 62.0, "closed_l": 34.0, "shrug_r": 0.0, "shrug_l": 0.0,
          "claw_l": (8.0, 16.0, -50.0), "planted_l": 0.0, "spot_l": (0.0, 0.0, 0.0), "palm_l": (-0.6, -0.8, 0.0), "wrist_l": 14.0}

#: LONG STEPS ON NEARLY STRAIGHT LEGS, the scythe over the right shoulder, its blade flat behind the back.
REAPER_STRIDES = {
    "steps": (116.0, 102.5), "stands": (0.27, 0.25), "ahead": 0.5, "narrower": 4.0, "lifts": (10.0, 13.0), "swings_out": (9.0, 13.0), "rolls": 5.0,
    "heel": 32.0, "gives": (0.0, 2.0), "shakes": (3.0, 7.0), "twists": (10.0, 9.0), "carried": ("claw_l", "grip", "shaft", "blade"),
    "drags": {"chest_side": -7.0, "head_side": -5.0},
    "holds": {**REAPER, "pelvis": (0.0, 0.0, -8.0), "hips_lean": 6.0, "hips_turn": 0.0, "chest_turn": 0.0, "lean": 32.0, "nod": 16.0, "grip": (-32.0, 38.0, 126.0),
              "shaft": (-0.08, -0.80, 0.60), "blade": (1.0, 0.0, 0.0), "sweep": 0.0, "left_holds": 0.0, "elbow_r": (-1.0, 0.0, -0.3), "elbow_l": (0.5, -0.8, 0.0)}}

REAPER_PIECES = {
    "calf_l": {"waits": 0.0, "starts": 20.0, "goes": (10.0, 10.0), "about": (-1.0, 0.4, 0.0), "turns": 84.0, "lies": 6.0},
    "calf_r": {"waits": 0.0, "starts": 20.0, "goes": (-10.0, -12.0), "about": (1.0, -0.4, 0.0), "turns": 80.0, "lies": 6.0},
    "thigh_l": {"waits": 0.04, "starts": 20.0, "goes": (16.0, 4.0), "about": (0.6, 1.0, 0.0), "turns": 78.0, "lies": 7.0},
    "thigh_r": {"waits": 0.06, "starts": 20.0, "goes": (-14.0, -4.0), "about": (0.6, -1.0, 0.0), "turns": 80.0, "lies": 7.0},
    "pelvis": {"waits": 0.09, "starts": 20.0, "goes": (2.0, -4.0), "about": (1.0, 0.0, 0.2), "turns": 40.0, "lies": 9.0},
    "spine_01": {"waits": 0.14, "starts": 20.0, "goes": (4.0, 6.0), "about": (1.0, 0.2, 0.0), "turns": -44.0, "lies": 9.0},
    "spine_03": {"waits": 0.18, "starts": 20.0, "goes": (8.0, 10.0), "about": (1.0, 0.5, 0.0), "turns": -38.0, "lies": 14.0},
    "upperarm_l": {"waits": 0.17, "starts": 20.0, "goes": (14.0, 2.0), "about": (0.2, 1.0, 0.0), "turns": 50.0, "lies": 6.0},
    "lowerarm_l": {"waits": 0.15, "starts": 20.0, "goes": (10.0, 12.0), "about": (-0.6, 1.0, 0.0), "turns": 46.0, "lies": 5.0},
    "upperarm_r": {"waits": 0.2, "starts": 20.0, "goes": (-10.0, 0.0), "about": (0.2, -1.0, 0.0), "turns": 60.0, "lies": 6.0},
    "lowerarm_r": {"waits": 0.18, "starts": 20.0, "goes": (-6.0, 6.0), "about": (-0.6, -1.0, 0.0), "turns": 40.0, "lies": 5.0},
    "neck_01": {"waits": 0.24, "starts": 20.0, "goes": (6.0, 14.0), "about": (1.0, 0.4, 0.0), "turns": -46.0, "lies": 12.0},
    # THE SCYTHE is a piece of its own and falls flat when nothing holds it any more. The hand goes with its forearm.
    WEAPON_BONE: {"waits": 0.08, "starts": 5.0, "goes": (-8.0, -4.0), "about": (-0.90, 0.44, 0.0), "turns": 31.0, "lies": 5.0},
}

# /REAPER FIGURES
#: `seconds` MUST BE WHOLE THIRTIETHS (see `own_movements.py`). `strike` is the second the blow falls. `loops`: its end is its beginning.
CLIPS = {
    # The stone lid is pushed up out of the floor, flat. Under it the guard stands up, and swings the lid down before its chest.
    "AS_BarrowGuard_Rises": {"body": "BarrowGuard", "seconds": 0.9, "strike": None, "keys": [
        {"at": 0.0, **CROUCHED, "sunk": 148.0},
        {"at": 0.14, "sunk": 134.0},
        {"at": 0.22, "sunk": 132.0},
        {"at": 0.34, "pelvis": (0.0, -8.0, -42.0), "hips_turn": 0.0, "chest_turn": -2.6, "lean": 34.1, "nod": 34.0, "sword_hand": (-24.5, 6.2, -49.1), "sword": (0.29, 0.557, -0.981)},
        {"at": 0.44, "foot_l": (2.0, 10.0, 0.0), "foot_r": (-4.0, -14.0, 0.0), "heel_r": 20.0},
        {"at": 0.5, "shrug": 30.0, "shield_elbow": (0.34, 0.6, 0.7), "stone": (0.0, 0.06, 1.0), "crown": (0.0, -1.0, 0.06), "lean": 24.0, "nod": 45.0},
        {"at": 0.51, "foot_l": (3.0, 14.0, 12.0)},
        {"at": 0.58, "sunk": 0.0, "foot_l": GUARD["foot_l"]},
        {"at": 0.66, "heel_r": 0.0, "foot_r": GUARD["foot_r"]},
        # THE ARM GOES FORWARD AS THE LID TIPS, and the chest back, so that the crown passes 2.5 cm before the helmet with its nose guard.
        {"at": 0.6, "stone": (0.03, 0.49, 0.87), "crown": (0.0, -0.87, 0.49), "shield_elbow": (0.3, 0.79, 0.6), "shrug": 31.0, "nod": 46.0, "lean": 1.0},
        {"at": 0.66, "lean": -10.5, "nod": 31.5},
        {"at": 0.72, "pelvis": (0.0, -1.0, -11.0), "sword": (-0.053, 0.958, -0.458)},
        {"at": 0.74, "shrug": 0.0, "stone": (0.1, 1.0, 0.1), "crown": (0.0, -0.1, 1.0), "shield_elbow": (0.3, 0.9, -0.3)},
        # THE LID GOES A LITTLE TOO FAR and comes back: it is stone.
        {"at": 0.8, "stone": (0.14, 1.0, -0.1), "crown": (0.0, 0.1, 1.0), "shield_elbow": (0.28, 0.70, -0.66), "pelvis": (0.0, 1.0, -13.0), "lean": 14.0},
        {"at": 0.9, **GUARD},
    ]},
    # Quite still. The skull snaps round to the left and back; then the lid slips and is jerked up. THE GAME BEGINS THE LOOP OF EACH GUARD ELSEWHERE.
    "AS_BarrowGuard_Waits": {"body": "BarrowGuard", "seconds": 3.0, "strike": None, "loops": True, "keys": [
        {"at": 0.0, **GUARD},
        {"at": 0.60, "head_turn": 0.0, "head_side": 0.0},
        {"at": 0.70, "head_turn": 46.0, "head_side": 8.0},
        {"at": 1.30, "head_turn": 46.0, "head_side": 8.0},
        {"at": 1.40, "head_turn": 0.0, "head_side": 0.0},
        {"at": 2.10, "shrug": 0.0, "stone": GUARD["stone"], "crown": GUARD["crown"], "chest_side": 0.0, "lean": GUARD["lean"], "shield_elbow": GUARD["shield_elbow"], "nod": GUARD["nod"]},
        # THE LID SLIPS A HAND'S WIDTH, hangs there, and is jerked up again.
        {"at": 2.22, "shrug": -20.0, "stone": (0.16, 1.0, -0.1), "crown": (0.26, 0.10, 1.0), "chest_side": 8.0, "lean": 31.0, "shield_elbow": (0.28, 0.58, -0.78), "nod": 4.0},
        {"at": 2.50, "shrug": -20.0, "stone": (0.16, 1.0, -0.1), "crown": (0.26, 0.10, 1.0), "chest_side": 8.0, "lean": 31.0, "shield_elbow": (0.28, 0.58, -0.78), "nod": 4.0},
        {"at": 2.60, "shrug": 6.0, "stone": (0.16, 1.0, 0.1), "crown": (-0.04, -0.1, 1.0), "chest_side": -2.0, "lean": 24.0, "shield_elbow": (0.28, 0.70, -0.66), "nod": -10.0},
        {"at": 2.70, "shrug": 0.0, "stone": GUARD["stone"], "crown": GUARD["crown"], "chest_side": 0.0, "lean": GUARD["lean"], "shield_elbow": GUARD["shield_elbow"], "nod": GUARD["nod"]},
        {"at": 3.0, **GUARD},
    ]},
    # A heavy run on stiff legs behind the shield. The left leg goes farther than the right, and each landing shakes the skull.
    "AS_BarrowGuard_Runs": {"body": "BarrowGuard", "seconds": 22 / 30, "strike": None, "loops": True, "walk": GUARD_RUNS},
    # The shield is thrown aside to the left, the sword comes down from above the right shoulder, and the shield closes again.
    "AS_BarrowGuard_Strikes": {"body": "BarrowGuard", "seconds": 1.0, "strike": 0.4, "keys": [
        {"at": 0.0, **GUARD},
        {"at": 0.26, "pelvis": (-3.0, -7.0, -7.0), "hips_turn": -26.0, "chest_turn": -52.3, "lean": -15.2, "chest_side": -5.0, "nod": 4.0, "foot_l": GUARD["foot_l"],
         "sword_hand": (-37.3, -7.0, 34.1), "sword_elbow": (-0.8, -0.1, 0.4), "sword": (0.16, -0.623, 0.776), "shield_elbow": (0.72, 0.5, -0.5), "stone": (0.9, 0.55, 0.1),
         "crown": (-0.1, 0.0, 1.0)},
        {"at": 0.33, "foot_l": (5.0, 52.0, 8.0), "heel_r": 0.0, "foot_r": GUARD["foot_r"]},
        {"at": 0.4, "through": True, "pelvis": (0.0, 50.0, -28.0), "hips_turn": 14.0, "chest_turn": 25.5, "lean": 37.5, "chest_side": 4.0, "nod": 8.0, "foot_l": (6.0, 82.0, 0.0), "heel_r": 62.0, "foot_r": GUARD["foot_r"],
         "sword_hand": (12.7, 53.5, 2.2), "sword_elbow": (-0.6, -0.3, -0.7), "sword": (0.266, 0.757, -0.454), "shield_elbow": (0.9, 0.0, -0.42), "stone": (1.0, 0.25, 0.1),
         "crown": (-0.1, 0.0, 1.0)},
        {"at": 0.48, "pelvis": (0.0, 52.0, -31.0), "chest_turn": 44.9, "lean": 37.0, "sword_hand": (22.5, 47.7, -15.9), "sword": (0.105, 0.694, -0.816)},
        {"at": 0.64, "pelvis": (0.0, 52.0, -31.0), "hips_turn": 14.0, "chest_turn": 44.9, "lean": 37.0, "chest_side": 4.0, "foot_l": (6.0, 82.0, 0.0), "heel_r": 62.0, "foot_r": GUARD["foot_r"],
         "sword_hand": (22.5, 47.7, -15.9), "sword_elbow": (-0.6, -0.3, -0.7), "sword": (0.105, 0.694, -0.816), "shield_elbow": (0.9, 0.0, -0.42), "stone": (1.0, 0.25, 0.1),
         "crown": (-0.1, 0.0, 1.0)},
        {"at": 0.74, "sword_hand": (32.1, 36.4, -27.7), "sword": (-0.395, 0.881, -0.52)},
        {"at": 0.82, "foot_l": (5.0, 46.0, 7.0), "heel_r": 0.0, "foot_r": GUARD["foot_r"], "shield_elbow": (0.45, 0.85, -0.45), "stone": (0.4, 1.0, 0.0), "crown": (0.0, 0.0, 1.0)},
        {"at": 1.0, **GUARD},
    ]},
    # The knees give, helmet and skull roll off, ribs and arms drop past each other, the lid falls flat on top, and all of it sinks.
    "AS_BarrowGuard_FallsApart": {"body": "BarrowGuard", "seconds": 2.0, "strike": None, "pieces": GUARD_PIECES, "stands": GUARD, "falls_with": 1700.0,
                                  "sinks_from": 1.5, "sinks_by": 55.0},
    # A BLOW SHAKES IT. The game takes from here only how the trunk, the skull and the arms move away from the first moment, and lays that over whatever the servant does.
    # HEAD AND TRUNK GO ASIDE, across the line of the blow: back along it, nobody sees them move from the game's camera. The far shoulder drops; what the arms carry comes 0.05 s later.
    # EIGHT THIRTIETHS OF A SECOND, because the editor breaks off at a clip that does not end on a thirtieth.
    "AS_BarrowGuard_Flinches": {"body": "BarrowGuard", "seconds": 8 / 30, "strike": None, "keys": [
        {"at": 0.0, **GUARD},
        {"at": 2 / 30, "chest_turn": 4.0, "lean": 18.0, "chest_side": 20.0, "head_turn": 14.0, "nod": -10.0, "head_side": 30.0, "shrug": -10.0, "sword_hand": (-14.0, 4.0, -46.0), "shield_elbow": GUARD["shield_elbow"], "stone": GUARD["stone"], "crown": GUARD["crown"]},
        {"at": 0.11, "chest_turn": 4.0, "lean": 18.0, "chest_side": 20.0, "head_turn": 14.0, "nod": -10.0, "head_side": 30.0, "shrug": -10.0, "sword_hand": (-26.0, 10.0, -42.0)},
        {"at": 0.12, "shield_elbow": (0.62, 0.42, -0.66), "stone": (0.62, 0.8, 0.1), "crown": (0.22, -0.06, 1.0)},
        {"at": 8 / 30, **GUARD},
    ]},
    # THE HUSK
    # It gets up off the ground from lying. It lies flat just under the floor: one claw comes out and hooks into it, then the other, the body comes up between
    # them, pushes itself off, and draws the feet under it. NOTHING IN IT SAYS OUT OF WHAT, because a rule may raise a Husk where nobody fell.
    "AS_Husk_Rises": {"body": "Husk", "seconds": 0.8, "strike": None, "keys": [
        {"at": 0.0, **HUSK, **HUSK_LIES, "sunk": 60.0},
        {"at": 0.1, "claw_r": (-6.0, 24.0, 44.0), "planted_r": 0.0, "palm_r": (0.0, 1.0, 0.0), "closed_r": 2.0, "wrist_r": 0.0, "sunk": 44.0, "claw_l": HUSK_LIES["claw_l"]},
        {"at": 0.18, "planted_r": 1.0, "palm_r": (0.0, 0.2, -1.0), "wrist_r": 26.0, "closed_r": 34.0, "claw_l": (6.0, 20.0, 46.0), "planted_l": 0.0, "palm_l": (0.0, 1.0, 0.0), "wrist_l": 10.0, "closed_l": 4.0},
        {"at": 0.27, "planted_l": 1.0, "palm_l": (0.0, 0.2, -1.0), "wrist_l": 26.0, "closed_l": 34.0, "sunk": 36.0, "pelvis": HUSK_LIES["pelvis"], "hips_lean": HUSK_LIES["hips_lean"], "lean": HUSK_LIES["lean"],
         "nod": HUSK_LIES["nod"], "foot_l": HUSK_LIES["foot_l"], "foot_r": HUSK_LIES["foot_r"], "heel_l": 86.0, "heel_r": 86.0},
        # OVER THE EDGE, PART BY PART: the skull and the shoulders, then the hips, and the feet last.
        {"at": 0.36, "sunk": 32.0, "pelvis": (0.0, -38.0, -88.0), "hips_lean": 52.0, "lean": 48.0, "nod": 6.0, "foot_l": (4.0, -112.0, 0.0), "foot_r": (-6.0, -110.0, 0.0), "heel_l": 84.0, "heel_r": 84.0},
        {"at": 0.46, "sunk": 32.0, "pelvis": (0.0, -30.0, -44.0), "hips_lean": 66.0, "lean": 70.0, "nod": 20.0, "foot_l": (4.0, -88.0, -4.0), "foot_r": (-8.0, -60.0, -2.0), "heel_l": 80.0, "heel_r": 60.0},
        {"at": 0.53, "sunk": 14.0, "planted_l": 1.0, "planted_r": 1.0, "foot_r": (-9.0, -12.0, 28.0), "heel_r": 30.0},
        {"at": 0.57, "sunk": 0.0, "pelvis": (0.0, -22.0, -42.0), "hips_lean": 44.0, "lean": 84.0, "nod": 34.0, "foot_r": HUSK["foot_r"], "heel_r": 0.0, "foot_l": (6.0, -70.0, 8.0), "heel_l": 66.0, "head_side": 16.0,
         "palm_l": (0.0, 0.2, -1.0), "palm_r": (0.0, 0.2, -1.0), "wrist_l": 26.0, "wrist_r": 26.0, "closed_l": 34.0, "closed_r": 34.0, "claw_l": (4.0, 30.0, -44.0), "claw_r": (-5.0, 34.0, -42.0)},
        {"at": 0.63, "planted_l": 0.0, "planted_r": 0.0},
        {"at": 0.68, "foot_l": HUSK["foot_l"], "heel_l": 0.0, "pelvis": (0.0, -10.0, -30.0), "hips_lean": 10.0, "lean": 70.0},
        {"at": 0.8, **HUSK},
    ]},
    # It sways from one foot to the other, each time with a jolt, and the arms come after. Once the skull jerks up from the shoulder.
    "AS_Husk_Waits": {"body": "Husk", "seconds": 2.4, "strike": None, "loops": True, "keys": [
        {"at": 0.0, **HUSK},
        {"at": 0.4, **{figure: HUSK[figure] for figure in HUSK_LEFT}},
        {"at": 0.58, "pelvis": HUSK_LEFT["pelvis"], "hips_side": HUSK_LEFT["hips_side"], "chest_side": HUSK_LEFT["chest_side"]},
        {"at": 0.68, "claw_l": HUSK_LEFT["claw_l"], "claw_r": HUSK_LEFT["claw_r"]},
        {"at": 1.0, "head_side": HUSK["head_side"], "nod": HUSK["nod"], "head_turn": 0.0},
        {"at": 1.08, "head_side": -8.0, "nod": -26.0, "head_turn": -20.0},
        {"at": 1.3, "head_side": -8.0, "nod": -26.0, "head_turn": -20.0},
        {"at": 1.4, "head_side": HUSK["head_side"], "nod": HUSK["nod"], "head_turn": 0.0},
        {"at": 1.7, **HUSK_LEFT},
        {"at": 1.88, "pelvis": HUSK_RIGHT["pelvis"], "hips_side": HUSK_RIGHT["hips_side"], "chest_side": HUSK_RIGHT["chest_side"]},
        {"at": 1.98, "claw_l": HUSK_RIGHT["claw_l"], "claw_r": HUSK_RIGHT["claw_r"]},
        {"at": 2.2, **HUSK_RIGHT},
        {"at": 2.3, **{figure: HUSK[figure] for figure in HUSK_LEFT}},
        {"at": 2.4, **HUSK},
    ]},
    # It throws itself on the right leg and drags the stiff left one after.
    "AS_Husk_Lurches": {"body": "Husk", "seconds": 20 / 30, "strike": None, "loops": True, "walk": HUSK_LURCHES},
    # It rears up, both claws over its head, and tears them down through the enemy before it. ITS TRUNK BENDS BY 45 DEGREES AT MOST and the left elbow stays behind the hand:
    # the cloth hangs on that arm, and with the arm stretched ahead it hid skull, ribs and hands like a curtain (seen in the game's pictures, 2026-12-24).
    "AS_Husk_Strikes": {"body": "Husk", "seconds": 1.1, "strike": 0.5, "keys": [
        {"at": 0.0, **HUSK},
        {"at": 0.3, "pelvis": (0.0, -16.0, -5.0), "hips_turn": 0.0, "chest_turn": 14.0, "lean": -16.0, "nod": -10.0, "head_side": 0.0, "claw_l": (12.0, -10.0, 46.0), "claw_r": (-6.0, -2.0, 51.0),
         "elbow_l": (0.8, 0.3, 0.0), "elbow_r": (-0.7, 0.7, 0.0), "palm_l": (0.0, 1.0, 0.1), "palm_r": (0.0, 1.0, 0.1), "wrist_l": -20.0, "wrist_r": -20.0, "closed_l": 8.0, "closed_r": 8.0,
         "shrug_l": 20.0, "shrug_r": 26.0, "foot_r": (-4.0, 10.0, 0.0), "heel_l": 0.0},
        {"at": 0.4, "pelvis": (0.0, -4.0, -6.0), "lean": -14.0, "chest_turn": 18.0, "claw_l": (14.0, -14.0, 45.0), "claw_r": (-6.0, -6.0, 51.0), "foot_r": (-5.0, 44.0, 14.0), "wrist_l": -24.0, "wrist_r": -24.0},
        {"at": 0.5, "through": True, "pelvis": (0.0, 113.0, -28.0), "chest_turn": 6.0, "lean": 38.0, "nod": -8.0, "claw_l": (25.0, 40.0, -25.0), "claw_r": (-8.0, 42.0, -20.0), "wrist_l": 16.0, "wrist_r": 16.0, "closed_l": 22.0,
         "closed_r": 22.0, "palm_l": (0.0, 0.3, -1.0), "palm_r": (0.0, 0.3, -1.0), "elbow_l": (0.7, -0.7, 0.1), "elbow_r": (-0.9, -0.3, 0.1), "foot_r": (-6.0, 136.0, 0.0), "heel_l": 80.0, "foot_l": HUSK["foot_l"], "shrug_l": 8.0},
        # THROUGH THE ENEMY AND OUT OF HIM AGAIN within a tenth of a second.
        {"at": 0.6, "pelvis": (0.0, 106.0, -34.0), "chest_turn": 12.0, "lean": 45.0, "nod": 2.0, "claw_l": (30.0, 6.0, -46.0), "claw_r": (-22.0, 24.0, -42.0), "wrist_l": 34.0, "wrist_r": 34.0, "closed_l": 36.0, "closed_r": 36.0},
        {"at": 0.74, "pelvis": (0.0, 90.0, -32.0), "lean": 44.0, "nod": -6.0, "head_side": 0.0, "claw_l": (24.0, 10.0, -46.0), "claw_r": (-24.0, 14.0, -44.0), "foot_r": (-6.0, 136.0, 0.0), "heel_l": 80.0,
         "elbow_l": (0.8, -0.6, 0.1), "elbow_r": (-0.8, -0.6, 0.1), "shrug_l": 8.0, "shrug_r": 14.0},
        {"at": 0.92, "foot_r": (-5.0, 58.0, 9.0), "pelvis": (0.0, 34.0, -22.0), "heel_l": 26.0},
        {"at": 1.1, **HUSK},
    ]},
    # It falls forward on its face, and skin and bone lie flat there.
    "AS_Husk_FallsApart": {"body": "Husk", "seconds": 2.0, "strike": None, "pieces": HUSK_PIECES, "stands": HUSK, "falls_with": 1900.0, "sinks_from": 1.5, "sinks_by": 72.0},
    # A BLOW SHAKES IT. The game takes from here only how the trunk, the skull and the arms move away from the first moment, and lays that over whatever the servant does.
    "AS_Husk_Flinches": {"body": "Husk", "seconds": 8 / 30, "strike": None, "keys": [
        {"at": 0.0, **HUSK},
        {"at": 2 / 30, "chest_turn": -14.0, "lean": 34.0, "chest_side": -26.0, "head_turn": -20.0, "nod": -22.0, "head_side": -20.0, "claw_l": (12.0, 16.0, -49.0), "claw_r": (-3.0, 30.0, -45.0), "shrug_l": 6.0, "shrug_r": -14.0},
        {"at": 0.11, "chest_turn": -14.0, "lean": 34.0, "chest_side": -26.0, "head_turn": -20.0, "nod": -22.0, "head_side": -20.0, "shrug_l": 6.0, "shrug_r": -14.0},
        {"at": 0.12, "claw_l": (-2.0, 34.0, -38.0), "claw_r": (-26.0, 22.0, -42.0)},
        {"at": 8 / 30, **HUSK},
    ]},
    # THE EFFIGY (the Crossbow's Special skill) IS THIS BODY TOO: a dried corpse that stands on one spot with its arms open and offers itself to the blows.
    "AS_Husk_Offers": {"body": "Husk", "seconds": 2.4, "strike": None, "loops": True, "keys": [
        {"at": 0.0, **HUSK, **EFFIGY},
        {"at": 0.7, "pelvis": (4.0, -7.0, -11.0), "chest_side": 5.0, "lean": 2.0, "nod": -30.0, "claw_l": (47.0, 14.0, 8.0), "claw_r": (-46.0, 10.0, 18.0)},
        {"at": 1.2, "head_side": 14.0, "head_turn": -14.0},
        {"at": 1.3, "head_side": -10.0, "head_turn": 12.0, "nod": -22.0},
        {"at": 1.8, "pelvis": (-4.0, -6.0, -12.0), "chest_side": -6.0, "lean": 5.0, "claw_l": (45.0, 10.0, 18.0), "claw_r": (-48.0, 14.0, 7.0)},
        {"at": 2.4, **HUSK, **EFFIGY},
    ]},
    # AND WITH AN ENCHANTMENT IT SHOOTS: the right arm comes up stiff, once, and falls open again.
    "AS_Husk_Shoots": {"body": "Husk", "seconds": 0.9, "strike": 0.4, "keys": [
        {"at": 0.0, **HUSK, **EFFIGY},
        {"at": 0.26, "chest_turn": 24.0, "lean": 8.0, "nod": -10.0, "claw_r": (-2.0, 52.0, 6.0), "elbow_r": (-0.6, -0.2, -0.8), "palm_r": (1.0, 0.0, 0.0), "wrist_r": 0.0, "closed_r": 70.0},
        {"at": 0.4, "chest_turn": 25.0, "lean": 8.0, "claw_r": (-2.0, 52.5, 6.0)},
        {"at": 0.48, "chest_turn": 12.0, "lean": -4.0, "claw_r": (-8.0, 46.0, 22.0), "head_side": -6.0},
        {"at": 0.62, "chest_turn": 16.0, "claw_r": (-14.0, 46.0, 14.0), "elbow_r": (-0.6, -0.2, -0.8), "palm_r": (1.0, 0.0, 0.0), "wrist_r": 0.0, "closed_r": 70.0},
        {"at": 0.9, **HUSK, **EFFIGY},
    ]},
    # /THE HUSK
    # THE MAGE
    # Straight up and stiff, as if lifted by the jaw. The feet come out last and are set down one after the other.
    # THE STAFF COMES FIRST: its head breaks the floor, and on it the Mage pulls himself up, hand and shoulder before the skull, bent all the while.
    "AS_SkeletalMage_Rises": {"body": "SkeletalMage", "seconds": 0.8, "strike": None, "keys": [
        {"at": 0.0, **MAGE, "sunk": 228.0, "staff_foot": (-40.0, 34.0, -218.0), "staff": (0.0, 0.02, 1.0), "pelvis": (0.0, -8.0, -4.0), "hips_lean": 4.0, "lean": 14.0, "nod": 20.0, "head_side": 0.0, "head_turn": 0.0,
         "foot_l": (-3.0, 0.0, -5.0), "foot_r": (3.0, -4.0, -6.0), "heel_l": 34.0, "heel_r": 38.0, "shrug_r": 26.0, "claw_l": (8.0, 8.0, -52.0), "chest_side": 8.0},
        {"at": 0.22, "staff_foot": (-40.0, 34.0, -92.0), "sunk": 126.0, "shrug_r": 30.0, "nod": 24.0, "lean": 14.0},
        # IT STOPS THERE FOR A MOMENT, the staff alone and a hand.
        {"at": 0.30, "staff_foot": (-40.0, 34.0, -88.0), "sunk": 122.0, "shrug_r": 30.0},
        {"at": 0.52, "staff_foot": (-44.0, 38.0, 0.0), "sunk": 26.0, "staff": (0.03, 0.10, 1.0), "lean": 44.0, "nod": 30.0, "shrug_r": 34.0, "foot_l": (-3.0, 0.0, -5.0), "heel_l": 34.0, "foot_r": (3.0, -4.0, -6.0), "heel_r": 38.0,
         "claw_l": (14.0, 24.0, -42.0), "chest_side": 8.0},
        {"at": 0.62, "staff_foot": MAGE["staff_foot"], "sunk": 0.0, "pelvis": (-2.0, -9.0, -18.0), "foot_l": MAGE["foot_l"], "heel_l": 0.0, "foot_r": MAGE["foot_r"], "heel_r": 30.0},
        {"at": 0.70, "lean": 42.0, "nod": 24.0},
        {"at": 0.8, **MAGE},
    ]},
    # HE HANGS ON THE STAFF, and it does not move. Once his weight slips onto it with a jolt, and he pulls himself up again; then the skull tips over.
    "AS_SkeletalMage_Waits": {"body": "SkeletalMage", "seconds": 3.0, "strike": None, "loops": True, "keys": [
        {"at": 0.0, **MAGE},
        {"at": 0.6, "pelvis": MAGE["pelvis"], "lean": MAGE["lean"], "chest_side": MAGE["chest_side"], "hips_side": MAGE["hips_side"], "shrug_r": MAGE["shrug_r"], "nod": MAGE["nod"], "closed_l": 16.0, "wrist_l": 22.0, "claw_l": MAGE["claw_l"]},
        {"at": 0.70, "pelvis": (-6.0, -7.0, -14.5), "lean": 39.0, "chest_side": -15.0, "hips_side": -10.0, "shrug_r": 28.0, "nod": 21.0, "closed_l": 58.0, "wrist_l": 34.0, "claw_l": (15.0, 27.0, -40.0)},
        {"at": 1.15, "pelvis": (-6.0, -7.0, -14.5), "lean": 39.0, "chest_side": -15.0, "hips_side": -10.0, "shrug_r": 28.0, "nod": 21.0, "closed_l": 58.0, "wrist_l": 34.0, "claw_l": (15.0, 27.0, -40.0)},
        {"at": 1.40, "pelvis": MAGE["pelvis"], "lean": MAGE["lean"], "chest_side": MAGE["chest_side"], "hips_side": MAGE["hips_side"], "shrug_r": MAGE["shrug_r"], "nod": MAGE["nod"], "closed_l": 16.0, "wrist_l": 22.0, "claw_l": MAGE["claw_l"]},
        {"at": 1.9, "head_side": MAGE["head_side"], "head_turn": MAGE["head_turn"], "nod": MAGE["nod"]},
        {"at": 2.0, "head_side": -28.0, "head_turn": -18.0, "nod": -12.0},
        {"at": 2.5, "head_side": -28.0, "head_turn": -18.0, "nod": -12.0},
        {"at": 2.6, "head_side": MAGE["head_side"], "head_turn": MAGE["head_turn"], "nod": MAGE["nod"]},
        {"at": 3.0, **MAGE},
    ]},
    "AS_SkeletalMage_Walks": {"body": "SkeletalMage", "seconds": 0.6, "strike": None, "loops": True, "walk": MAGE_WALKS},
    # He tears the staff off the floor and back over his shoulder, and thrusts its head forward, the long fingers of the left hand spread: the bolt leaves the staff.
    "AS_SkeletalMage_Throws": {"body": "SkeletalMage", "seconds": 1.2, "strike": 0.6, "keys": [
        {"at": 0.0, **MAGE},
        # HE PULLS AND IT DOES NOT COME YET.
        {"at": 0.16, "staff_foot": MAGE["staff_foot"], "staff": MAGE["staff"], "pelvis": (-4.0, -4.0, -17.0), "lean": 40.0, "nod": 22.0, "chest_turn": -8.0, "shrug_r": 4.0, "claw_l": (15.0, 25.0, -39.0)},
        {"at": 0.40, "staff_foot": (-50.0, 72.0, 44.0), "staff": (0.05, -0.62, 0.78), "pelvis": (0.0, -4.0, -10.0), "hips_lean": 0.0, "hips_turn": -12.0, "chest_turn": -34.0, "lean": -10.0, "chest_side": 0.0, "nod": -8.0, "head_turn": 0.0,
         "head_side": 0.0, "shrug_r": 14.0, "claw_l": (12.0, 40.0, -20.0), "elbow_l": (0.8, -0.2, -0.5), "palm_l": (-0.3, 0.5, -0.8), "wrist_l": -24.0, "closed_l": 30.0, "foot_l": MAGE["foot_l"], "foot_r": MAGE["foot_r"], "heel_r": MAGE["heel_r"]},
        {"at": 0.52, "staff_foot": (-50.0, 72.0, 46.0), "staff": (0.05, -0.68, 0.73), "pelvis": (0.0, -8.0, -12.0), "hips_turn": -14.0, "chest_turn": -38.0, "lean": -14.0, "nod": -12.0, "foot_l": MAGE["foot_l"], "claw_l": (12.0, 42.0, -18.0),
         "closed_l": 30.0},
        {"at": 0.56, "foot_l": (6.0, 30.0, 6.0)},
        {"at": 0.6, "through": True, "staff_foot": (-50.0, -14.0, 48.0), "staff": (0.09, 0.72, 0.69), "pelvis": (0.0, 16.0, -18.0), "hips_turn": 10.0, "chest_turn": 10.0, "elbow_r": (-0.3, 0.3, -1.0), "lean": 32.0, "nod": 2.0, "foot_l": (7.0, 46.0, 0.0), "heel_r": 36.0,
         "claw_l": (34.0, 26.0, -14.0), "wrist_l": -34.0, "closed_l": -10.0},
        {"at": 0.68, "staff_foot": (-50.0, -16.0, 47.0), "staff": (0.06, 0.80, 0.60), "pelvis": (0.0, 19.0, -21.0), "chest_turn": 14.0, "elbow_r": (-0.3, 0.3, -1.0), "lean": 40.0, "nod": 8.0, "claw_l": (38.0, 20.0, -14.0), "closed_l": -10.0},
        {"at": 0.86, "staff_foot": (-50.0, -16.0, 47.0), "staff": (0.06, 0.80, 0.60), "pelvis": (0.0, 19.0, -21.0), "hips_turn": 10.0, "chest_turn": 14.0, "elbow_r": (-0.3, 0.3, -1.0), "lean": 40.0, "nod": 8.0, "foot_l": (7.0, 46.0, 0.0), "heel_r": 36.0,
         "claw_l": (38.0, 20.0, -14.0), "elbow_l": (0.8, -0.2, -0.5), "palm_l": (-0.3, 0.5, -0.8), "wrist_l": -34.0, "closed_l": -10.0},
        {"at": 1.02, "foot_l": (6.0, 30.0, 6.0), "staff_foot": (-50.0, 24.0, 16.0), "staff": (0.06, 0.40, 0.90), "pelvis": (0.0, 2.0, -14.0), "claw_l": (22.0, 21.0, -36.0)},
        # AND IT IS SET DOWN AGAIN, hard.
        {"at": 1.10, "staff_foot": MAGE["staff_foot"], "staff": MAGE["staff"], "foot_l": MAGE["foot_l"], "pelvis": (-3.0, -7.0, -15.0), "lean": 38.0, "nod": 18.0, "heel_r": MAGE["heel_r"]},
        {"at": 1.2, **MAGE},
    ]},
    "AS_SkeletalMage_FallsApart": {"body": "SkeletalMage", "seconds": 2.0, "strike": None, "pieces": MAGE_PIECES, "stands": MAGE, "falls_with": 1700.0, "sinks_from": 1.5, "sinks_by": 64.0},
    # A BLOW SHAKES IT. The game takes from here only how the trunk, the skull and the arms move away from the first moment, and lays that over whatever the servant does.
    "AS_SkeletalMage_Flinches": {"body": "SkeletalMage", "seconds": 8 / 30, "strike": None, "keys": [
        {"at": 0.0, **MAGE},
        {"at": 2 / 30, "chest_turn": 18.0, "lean": 24.0, "chest_side": 15.0, "head_turn": 30.0, "nod": -6.0, "head_side": 32.0, "claw_l": (6.0, 24.0, -44.0), "shrug_l": -8.0, "shrug_r": 14.0},
        {"at": 0.11, "chest_turn": 18.0, "lean": 24.0, "chest_side": 15.0, "head_turn": 30.0, "nod": -6.0, "head_side": 32.0, "shrug_l": -8.0, "shrug_r": 14.0},
        {"at": 0.12, "claw_l": (30.0, 14.0, -40.0)},
        {"at": 8 / 30, **MAGE},
    ]},
    # /THE MAGE
    # THE REAPER
    # The blade comes first, behind it, and its point goes into the floor. On it the long body is pulled up, joint after joint, and the blade is laid down.
    "AS_BoneReaper_Rises": {"body": "BoneReaper", "seconds": 1.2, "strike": None, "keys": [
        {"at": 0.0, **REAPER, "sunk": 190.0, "pelvis": (0.0, -20.0, -6.0), "hips_lean": 0.0, "hips_turn": 0.0, "chest_turn": -16.8, "lean": 4.7, "nod": 6.0, "foot_l": (0.0, -20.0, -4.0), "foot_r": (0.0, -24.0, -4.0),
         "heel_l": 30.0, "heel_r": 30.0, "claw_l": (4.0, 6.0, -52.0), "sweep": -154.0, "grip": (36.5, -4.6, -113.0), "shaft": (0.009, 0.662, 0.574), "blade": (0.8, 0.0, -0.6)},
        {"at": 0.22, "sunk": 176.0, "sweep": -154.0, "grip": (42.3, -10.3, 5.5), "shaft": (-0.119, 0.783, 0.701), "blade": (0.8, 0.0, -0.6)},
        {"at": 0.3, "sunk": 170.0, "sweep": -154.0, "grip": (42.2, -4.1, 13.3), "shaft": (-0.06, 0.699, 0.615), "blade": (0.65, 0.0, -0.76)},
        {"at": 0.38, "sunk": 158.0, "sweep": -154.0, "grip": (47.1, -6.9, -35.1), "shaft": (-0.118, 0.702, 0.69), "blade": (0.55, 0.0, -0.83), "lean": -0.4, "nod": 6.0},
        {"at": 0.66, "sunk": 96.0, "sweep": -154.0, "grip": (41.0, -20.1, -3.0), "shaft": (-0.073, 0.988, 0.453), "blade": (0.55, 0.0, -0.83), "lean": 42.8, "nod": 0.0, "chest_turn": -15.6, "claw_l": (10.0, 26.0, -34.0), "pelvis": (0.0, -20.0, -6.0)},
        {"at": 0.88, "sunk": 34.0, "sweep": -154.0, "grip": (36.4, -47.6, 38.9), "shaft": (0.0, 0.999, -0.05), "blade": (0.55, 0.0, -0.83), "lean": 74.0, "hips_lean": 40.0, "nod": 30.0, "pelvis": (0.0, -28.0, -20.0),
         "foot_l": (0.0, -30.0, -2.0), "foot_r": (0.0, -36.0, -4.0), "heel_l": 44.0, "heel_r": 40.0},
        {"at": 1.0, "sunk": 0.0, "sweep": -154.0, "grip": (33.8, -31.9, 61.4), "shaft": (0.0, 0.954, -0.3), "blade": (0.7, 0.0, -0.7), "lean": 78.0, "hips_lean": 40.0, "nod": 40.0, "pelvis": (0.0, -22.0, -28.0), "chest_turn": -20.0,
         "foot_l": REAPER["foot_l"], "heel_l": 0.0, "foot_r": (-5.0, -40.0, 6.0), "heel_r": 40.0},
        {"at": 1.08, "foot_r": REAPER["foot_r"], "heel_r": 0.0},
        {"at": 1.2, **REAPER},
    ]},
    # Bowed under its load. Once the skull is jerked up and stares ahead, and drops again.
    "AS_BoneReaper_Waits": {"body": "BoneReaper", "seconds": 3.6, "strike": None, "loops": True, "keys": [
        {"at": 0.0, **REAPER},
        {"at": 1.5, "nod": REAPER["nod"], "head_turn": REAPER["head_turn"], "lean": REAPER["lean"], "head_side": 0.0},
        {"at": 1.64, "nod": -22.0, "head_turn": 34.0, "lean": 48.0, "head_side": 0.0},
        {"at": 2.5, "nod": -22.0, "head_turn": 34.0, "lean": 48.0, "head_side": 0.0},
        {"at": 2.62, "nod": 42.0, "head_turn": REAPER["head_turn"], "lean": 63.0, "head_side": -14.0},
        {"at": 2.9, "nod": REAPER["nod"], "head_side": 0.0, "lean": REAPER["lean"]},
        {"at": 3.6, **REAPER},
    ]},
    "AS_BoneReaper_Strides": {"body": "BoneReaper", "seconds": 0.8, "strike": None, "loops": True, "walk": REAPER_STRIDES},
    # IT IS HEAVY. The scythe is dragged up from the floor behind it, late and slowly, and hangs there while the body sinks back under it. Then one swing from right to
    # left. The blade pulls the body down after it, far round to the left, and has to be heaved over the back again.
    "AS_BoneReaper_Strikes": {"body": "BoneReaper", "seconds": 1.6, "strike": 0.9, "keys": [
        {"at": 0.0, **REAPER},
        # The hips go first and the blade stays where it is.
        {"at": 0.16, "sweep": -154.0, "grip": (25.9, 12.1, 60.0), "shaft": (0.0, 0.854, -0.52), "blade": (1.0, 0.0, 0.0), "pelvis": (0.0, -4.0, -20.0), "lean": 62.0, "claw_l": (4.0, 26.0, -44.0)},
        {"at": 0.44, "sweep": -142.8, "grip": (44.8, -3.0, 94.7), "shaft": (-0.099, 1.097, -0.362), "blade": (1.0, 0.0, 0.0), "pelvis": (-1.0, -3.2, -14.8), "lean": 39.9, "chest_turn": -60.7, "hips_turn": -31.5,
         "left_holds": 0.0, "claw_l": (-24.7, 20.6, -3.1), "elbow_l": (0.52, 0.69, 0.5), "palm_l": (0.5, -0.27, -0.82), "wrist_l": 16.0},
        {"at": 0.46, "left_holds": 1.0, "left_on": -30.4, "elbow_l": (0.4, -0.4, 1.0)},
        {"at": 0.62, "sweep": -117.2, "grip": (38.9, -0.5, 94.3), "shaft": (-0.039, 0.751, -0.158), "blade": (1.0, 0.0, 0.0), "hips_turn": -43.8, "chest_turn": -99.3, "lean": 12.4, "hips_lean": 4.0, "nod": 14.0, "head_turn": 6.0,
         "pelvis": (-0.6, -14.7, -14.6), "left_on": -30.4, "foot_l": REAPER["foot_l"], "foot_r": REAPER["foot_r"], "elbow_l": (0.4, -0.4, 1.0), "elbow_r": REAPER["elbow_r"]},
        {"at": 0.79, "sweep": -129.7, "grip": (38.9, -25.4, 94.5), "shaft": (0.006, 1.231, -0.285), "blade": (1.0, 0.0, 0.0), "hips_turn": -43.1, "chest_turn": -104.7, "lean": 28.2, "nod": 14.0, "head_turn": 6.0,
         "pelvis": (-3.5, -22.1, -16.2), "foot_l": REAPER["foot_l"], "left_on": -30.4, "elbow_l": (0.4, -0.4, 1.0)},
        {"at": 0.849, "foot_l": (6.0, 40.0, 7.0)},
        # ROUND HIS RIBS, NOT THROUGH THEM: the shaft's lower end goes by before his belly while he turns. The figures were found by a search with his finished body, 2026-12-24.
        {"at": 0.85, "through": True, "sweep": -101.1, "grip": (52.8, -4.6, 101.9), "shaft": (0.115, 1.088, -0.27), "chest_turn": -91.4, "lean": 46.6, "pelvis": (-4.0, -9.9, -17.0), "left_on": -45.9},
        {"at": 0.875, "through": True, "sweep": -58.6, "grip": (36.3, 74.5, 81.5), "shaft": (0.16, 1.03, -0.142), "chest_turn": -30.5, "lean": 61.5, "left_on": -45.9},
        {"at": 0.9, "through": True, "sweep": -10.5, "grip": (-34.9, 82.1, 88.3), "shaft": (0.206, 0.97, -0.10), "blade": (0.97, -0.25, 0.0), "hips_turn": -6.2, "chest_turn": -62.2, "lean": 55.4, "nod": 20.0, "head_turn": 0.0,
         "pelvis": (-5.4, 19.4, -17.8), "foot_l": (8.0, 62.0, 0.0), "foot_r": REAPER["foot_r"], "heel_r": 24.0, "left_on": -30.4, "elbow_l": (1.0, -0.4, 0.4), "elbow_r": (-0.8, -0.5, 0.0)},
        {"at": 0.99, "sweep": 75.8, "grip": (-57.4, 73.8, 91.0), "shaft": (0.135, 1.079, -0.269), "hips_turn": 20.0, "chest_turn": 51.0, "lean": 31.4, "head_turn": 24.0, "pelvis": (-2.0, 26.2, -26.8), "heel_r": 36.0, "elbow_r": (-0.4, 1.0, 0.0)},
        {"at": 1.16, "sweep": 97.9, "grip": (-60.8, 61.0, 66.7), "shaft": (0.091, 0.982, -0.411), "blade": (1.0, 0.0, 0.0), "hips_turn": 36.8, "chest_turn": 54.4, "lean": 47.2, "head_turn": 30.0, "pelvis": (-0.4, 29.2, -26.6),
         "foot_l": (8.0, 62.0, 0.0), "foot_r": REAPER["foot_r"], "heel_r": 40.0, "left_on": -30.4, "left_holds": 1.0, "elbow_l": (0.8, -0.3, -0.4), "elbow_r": (-0.4, 1.0, 0.0), "nod": 26.0},
        # Upright past its right side, and down again behind it.
        {"at": 1.32, "sweep": 34.4, "grip": (-35.8, 40.6, 107.7), "shaft": (-0.184, 0.369, 0.841), "blade": (1.0, 0.0, 0.0), "lean": 19.1, "hips_turn": -7.9, "chest_turn": -11.0, "pelvis": (-4.8, 7.6, -22.5), "heel_r": 12.0, "foot_l": (6.0, 46.0, 5.0),
         "left_holds": 1.0},
        # THE LEFT HAND LETS GO where it is.
        {"at": 1.34, "left_holds": 0.0, "claw_l": (-23.1, 2.9, -41.3), "elbow_l": (-0.77, -0.5, 0.4), "palm_l": (-1.0, 0.0, 0.02), "wrist_l": 4.0},
        {"at": 1.39, "sweep": -50.0, "grip": (3.8, 50.8, 98.0)},
        {"at": 1.46, "claw_l": (-8.0, 22.0, -47.0), "elbow_l": (0.2, -1.0, 0.0), "palm_l": (-0.9, -0.5, 0.0), "sweep": -111.4, "grip": (23.3, 27.2, 81.0), "shaft": (-0.041, 0.78, 0.538), "blade": (1.0, 0.0, 0.0), "lean": 43.6, "chest_turn": -44.6, "pelvis": (-0.2, 2.0, -12.6), "heel_r": 0.0, "foot_l": REAPER["foot_l"],
         "elbow_r": REAPER["elbow_r"]},
        {"at": 1.6, **REAPER},
    ]},
    "AS_BoneReaper_FallsApart": {"body": "BoneReaper", "seconds": 2.3, "strike": None, "pieces": REAPER_PIECES, "stands": REAPER, "falls_with": 1400.0, "sinks_from": 1.8, "sinks_by": 64.0},
    # A BLOW SHAKES IT. The game takes from here only how the trunk, the skull and the arms move away from the first moment, and lays that over whatever the servant does.
    # THE SCYTHE SWINGS ROUND WITH HIS TRUNK. Held where it was, his elbow went over to its other side, and in the game the whole scythe jumped.
    "AS_BoneReaper_Flinches": {"body": "BoneReaper", "seconds": 8 / 30, "strike": None, "keys": [
        {"at": 0.0, **REAPER},
        {"at": 2 / 30, "chest_turn": 10.0, "lean": 50.0, "chest_side": 12.0, "head_turn": 26.0, "nod": 14.0, "head_side": 26.0, "claw_l": (2.0, 22.0, -49.0), "sweep": -144.0, "grip": (27.0, -4.0, 70.0), "shrug_l": -14.0, "shrug_r": 4.0},
        {"at": 0.11, "chest_turn": 10.0, "lean": 50.0, "chest_side": 12.0, "head_turn": 26.0, "nod": 14.0, "head_side": 26.0, "sweep": -144.0, "grip": (27.0, -4.0, 70.0), "shrug_l": -14.0, "shrug_r": 4.0},
        {"at": 0.12, "claw_l": (28.0, 12.0, -44.0)},
        {"at": 8 / 30, **REAPER},
    ]},
    # /THE REAPER
}


def pace_of(body):
    """How fast the clip of a walk goes, in the size of the player."""
    return WALKS_CM_PER_SECOND * 180.0 / HEIGHTS[body]


def pose(base, parents, name, second):
    """Every bone of a clip at one moment, as {bone: (place, turning)} in the space of the mesh. `base` is the REST pose of the skeleton."""
    clip = CLIPS[name]

    def standing(figure_of):
        return stand(base, parents, clip["body"], lambda figure: swung(name, figure[-1], second) if figure.startswith("swung_") else figure_of(figure))
    if "walk" in clip:
        return standing(of_a_walk(clip["walk"], pace_of(clip["body"]), second).__getitem__)
    if "pieces" in clip:
        body = Body(base, parents)
        body.at = standing(clip["stands"].__getitem__)
        return of_a_fall(body, clip["pieces"], second, clip["falls_with"], clip["sinks_from"], clip["sinks_by"], clip["seconds"])
    return standing(lambda figure: between(clip["keys"], figure, second))


def with_the_weapon(at, parents, there):
    """The same moment with the weapon's bone, and what hangs from it, brought to `there`."""
    place, rotation = at[WEAPON_BONE]
    turns = after(there[1], back(rotation))
    moved = dict(at)
    for bone in at:
        above = bone
        while above is not None and above != WEAPON_BONE:
            above = parents.get(above)
        if above == WEAPON_BONE:
            moved[bone] = (add(there[0], turned(turns, less(at[bone][0], place))), after(turns, at[bone][1]))
    return moved


def as_a_clip_keeps_it(at, base, parents):
    """One moment as it is written into a clip: THE WEAPON'S BONE STANDS WHERE THE WEAPON WOULD BE IF THE RIGHT HAND WERE AT REST. The game puts it into
    the hand after every movement and every blend (`UCataclysmCreatureAnimInstance::LetTheHandKeepItsWeapon`). So a hand never leaves its shaft between two
    movements, though that bone does not hang from the hand, and in a movement that knows nothing of the weapon the hand simply keeps it."""
    (hand, faces), (place, rotation) = at["hand_r"], at[WEAPON_BONE]
    rest_place, rest_faces = base[WEAPON_BONE]
    offset, turning = turned(back(faces), less(place, hand)), after(back(faces), rotation)
    return with_the_weapon(at, parents, (add(rest_place, turned(rest_faces, offset)), after(rest_faces, turning)))


def as_the_game_shows_it(kept, base, parents):
    """The other way round, as the game does it."""
    (hand, faces), (place, rotation) = kept["hand_r"], kept[WEAPON_BONE]
    rest_place, rest_faces = base[WEAPON_BONE]
    offset, turning = turned(back(rest_faces), less(place, rest_place)), after(back(rest_faces), rotation)
    return with_the_weapon(kept, parents, (add(hand, turned(faces, offset)), after(faces, turning)))


def slides_of(base, parents, name):
    """How far a foot moves over the floor while its ball is on it, at most, in centimetres as the game shows it: {side: far}."""
    clip = CLIPS[name]
    pace, big = pace_of(clip["body"]) if "walk" in clip else 0.0, HEIGHTS[clip["body"]] / 180.0
    # TWICE ROUND for a loop, so that a foot that stands at its end is followed on.
    frames = round(clip["seconds"] * 120) * (2 if clip.get("loops") else 1)
    farthest = {}
    for side in "lr":
        stood, most = [], 0.0
        for frame in range(frames + 1):
            second = frame / 120.0
            (x, y, z), _ = pose(base, parents, name, second % clip["seconds"] if clip.get("loops") else second)[f"ball_{side}"]
            if abs(z - base[f"ball_{side}"][0][2]) > 0.3:
                stood = []
                continue
            stood.append((x, y + pace * second, 0.0))
            most = max(most, far(stood[-1], stood[0]))
        farthest[side] = most * big
    return farthest


def sword_of(at):
    """Where the grip and the point of the sword are."""
    place, turns = at["hand_r"]
    grip = add(place, turned(turns, SWORD_GRIP))
    return grip, add(grip, times(turned(turns, SWORD), SWORD_LONG))


def stone_turns(at, base):
    """How the stone is turned, for the directions `STONE_LOOKS` and `STONE_CROWN`. IT HANGS ON THE RADIUS (`lowerarm_twist_01`), because the ulna does not roll."""
    return after(after(at["lowerarm_twist_01_l"][1], back(base["lowerarm_twist_01_l"][1])), base["lowerarm_l"][1])


def shield_of(at, base):
    """The four corners of the stone, the crown first."""
    elbow, wrist = at["lowerarm_l"][0], at["hand_l"][0]
    turns = stone_turns(at, base)
    looks, crown, along = (turned(turns, way) for way in (STONE_LOOKS, STONE_CROWN, (1.0, 0.0, 0.0)))
    middle = add(times(add(elbow, wrist), 0.5), times(looks, STONE_BEFORE))
    return [add(middle, add(times(along, x), times(crown, z))) for x, z in ((-29.0, 38.0), (29.0, 38.0), (29.0, -19.5), (-29.0, -37.0))]


def far(a, b):
    return size(less(a, b))
