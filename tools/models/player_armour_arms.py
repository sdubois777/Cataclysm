"""The steel of the arms, which belongs to the CHEST piece: three lames round the upper arm from under the shoulder's cup down, the
elbow's cup with a small wing on its outer side, and one lame below it; and the mail under them.

THE OWNER, 2026-12-31: "heavy plate should probably cover the arms don't you think". Looked at for it: the garnitures of Henry VIII and of George
Clifford in the Metropolitan Museum (collection 22741 and 23939): narrow lames over the upper arm, a cup for the elbow's point, and a wing that
stands up beside the elbow's bend.

WHERE THE STEEL ENDS: at most 7 cm under the elbow's joint. The forearm below belongs to the gloves of every look.
BONES: the three lames move with the upper arm; the elbow's cup, its wing and the lame below with the forearm, whose bone the elbow's point
belongs to. Nothing is shared between two bones. THE WING IS A ROUND PLATE ACROSS THE ELBOW'S OWN HINGE: when the arm bends it turns in its
own plane and runs into nothing. The plates are open where the arm bends, in front: there, and in the armpit, mail is seen.

Directions round an arm, as `player_body.arm_frame` has them on the left one: 0 away from the trunk, 90 to the front, 180 to the trunk, 270 to
the back, where the elbow's point is. Each net follows the arm of the body it is made for (`player_armour_low.Limb`). Centimetres.
"""

from __future__ import annotations

import math
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import player_armour as pa  # noqa: E402

MAIL_LOW = 5.5              # the mail ends this far under the elbow's joint, under the lame below the cup, cm
STEEL_LOW = 6.8             # the lowest steel, cm under the joint: the forearm's own line lies at 7
CANNON = (0.33, 5.6, 1.45)  # the first lame begins at this share of the upper arm; the last ends this far over the elbow's joint, cm; its room over the skin
LAP = 1.3                   # each lame begins this far under the one above it, cm
ROUND = ((-72.0, 92.0), (-70.0, 104.0), (-112.0, 118.0))      # each of the lames go round the arm from behind over its outer side to the front, degrees; towards the trunk a strap closes them. THE UPPER TWO
                            # LEAVE THE ARMPIT TO THE MAIL: reaching further round they went 2 to 4 cm into the backplate of a man who stood still
CUP = (-146.0, 34.0, 5.4, 4.6)     # the elbow's cup: from and to round the arm, its reach over and under the joint, cm
CUP_ROOM, CUP_DOME = 1.75, 1.5     # its room over the skin, and how far its middle stands further out at the elbow's point
POINT = -78.0               # the elbow's point, degrees: behind and a little outwards
WING = (4.7, 1.0)           # the wing's reach from its middle and how far its edge flares outwards, cm


def _elbow(limbs, off: float, turn: float, room: float):
    """A place over the arm `off` cm past the elbow's joint (under 0: over it), `room` off the skin; the two limbs' own lines are laid together
    round the joint, so that a plate over it has no kink."""
    upper, fore = limbs["upper"], limbs["fore"]
    share = np.clip((off + 2.5) / 5.0, 0.0, 1.0)
    share = share * share * (3.0 - 2.0 * share)
    a = upper.at(min(1.0, 1.0 + off / upper.long), turn, room) + upper.along * max(off, 0.0)
    b = fore.at(max(0.0, off / fore.long), turn, room) + fore.along * min(off, 0.0)
    return a * (1.0 - share) + b * share


def mail_net(m, limbs):
    """The left sleeve of mail [24 round, 11 down]: `player_armour.sleeve_net`'s from the shoulder on, drawn on over the elbow."""
    first, along, long = pa.sleeve_net(m)
    joint, turns = np.asarray(m["shoulder"], dtype=float), first.shape[0]
    net = np.zeros((turns, 11, 3))
    for i in range(turns):
        turn = 360.0 * ((i + turns // 2) % turns) / turns                   # its first strand lies on the arm's inner side
        start = float((first[i, 0] - joint) @ along) / long
        for j in range(7):
            share = start + (1.0 - 3.2 / long - start) * j / 6.0
            net[i, j] = limbs["upper"].at(share, turn, pa.SLEEVE_OVER)
        for j, off in enumerate((-0.9, 1.3, 3.4, MAIL_LOW)):
            net[i, 7 + j] = _elbow(limbs, off, turn, pa.SLEEVE_OVER)
    return net


def cannon_net(limb, k: int):
    """One of the upper arm's three lames [15 round, 4 down], the first is k = 0: each goes in UNDER the one above it, and its lower edge stands a
    little off the next. In front the last one is cut higher, so that the forearm has room when the arm is bent."""
    first, last, room = CANNON
    top, low = first * limb.long, limb.long - last
    tall = (low - top + 2 * LAP) / 3.0
    start = top + k * (tall - LAP)
    net = np.zeros((15, 4, 3))
    for i, turn in enumerate(np.linspace(*ROUND[k], 15)):
        rise = 1.5 * max(0.0, math.sin(math.radians(turn))) ** 2 if k == 2 else 0.0
        end = abs(2.0 * i / 14.0 - 1.0)
        ridge = 0.25 * max(0.0, 1.0 - abs(turn) / 16.0)                     # a low ridge down the arm's outer side, as on the breast
        for j, share in enumerate((0.0, 0.35, 0.75, 1.0)):
            down = start + share * (tall - rise) - 0.5 * max(0.0, end - 0.8) * (share - 0.5)
            net[i, j] = limb.at(down / limb.long, turn, room - 0.14 * k + (-0.28, 0.0, 0.05, 0.16)[j] + ridge)
    return net


def cup_net(limbs):
    """The elbow's cup [13 round, 9 down], round over the elbow's point, with a low keel down it."""
    first, last, over, under = CUP
    net = np.zeros((13, 9, 3))
    for i, turn in enumerate(np.linspace(first, last, 13)):
        beside = math.cos(math.radians(np.clip((turn - POINT) * 1.15, -90.0, 90.0)))
        for j, off in enumerate(np.linspace(-over, under, 9)):
            long = math.cos(0.5 * math.pi * abs(off) / (over if off < 0 else under))
            narrow = 1.0 - 0.16 * (1.0 - long)                              # its ends go less far round: an oval, no sleeve
            at = POINT + (turn - POINT) * narrow
            keel = 0.22 * max(0.0, 1.0 - abs(turn - POINT) / 18.0) * long
            net[i, j] = _elbow(limbs, off, at, CUP_ROOM + CUP_DOME * beside ** 1.5 * long ** 0.8 + keel + 0.25 * (1.0 - long))
    return net


def wing_net(limbs):
    """The wing: a round plate beside the elbow, square to the hinge the arm bends on, cut in behind like a shell where the cup's edge goes under it
    [32 round, 4 out]: from its middle to an edge that flares outwards. Answers (the net, its middle, the way it looks)."""
    fore = limbs["fore"]
    away, front, along = fore.u, fore.v, fore.along
    middle = _elbow(limbs, 0.0, 8.0, CUP_ROOM + 0.55)
    rings = np.zeros((32, 4, 3))
    for i in range(32):
        a = 2 * math.pi * i / 32
        ahead = math.cos(a)                                                 # 1 to the front, over the bend's side
        reach = WING[0] * (1.0 + 0.10 * ahead - 0.13 * max(0.0, -ahead)) * (1.0 - 0.13 * max(0.0, math.cos(2 * a)) * max(0.0, ahead) ** 6)
        for j, share in enumerate((0.16, 0.5, 0.82, 1.0)):
            rings[i, j] = middle + (front * ahead + along * math.sin(a)) * reach * share + away * (0.5 * (1.0 - share) ** 1.5 + WING[1] * share ** 3 * (0.6 + 0.4 * ahead) - 0.25)
    return rings, middle, away


def under_net(limbs):
    """The lame below the elbow's cup [13 round, 4 down], open in front like the cup; its upper edge lies under the cup's."""
    fore, net = limbs["fore"], np.zeros((13, 4, 3))
    for i, turn in enumerate(np.linspace(-158.0, 52.0, 13)):
        for j, off in enumerate((2.9, 4.4, 5.8, STEEL_LOW)):
            net[i, j] = fore.at(off / fore.long, turn, (1.3, 1.6, 1.6, 1.72)[j])
    return net


def arm(s: pa.Set, m, limbs) -> None:
    """The left arm's mail and steel, put into the set."""
    upper, fore = limbs["upper"], limbs["fore"]
    net = mail_net(m, limbs)
    s.put("mail sleeve left", "mail", pa.SKIN, *pa.grid(net, True), inside=upper.a + upper.along * 0.5 * upper.long, picture="mail", **pa.mail_places(net))
    for k in range(3):
        net = cannon_net(upper, k)
        s.plate(f"cannon left lame {k + 1}", "upperarm_l", net, upper.a + upper.along * 0.6 * upper.long, rolled=("low",),
                rivets=[(2, 1), (12, 1)], picture="cannon", **pa.strip_places(net, CANNON_PICTURE, start=3.0, lift=0.0))
    for k, share in enumerate((CANNON[0] + 0.13, 1.0 - (CANNON[1] + 1.7) / upper.long)):
        turns = np.linspace(ROUND[k + 1][1] - 5.0, 360.0 + ROUND[k + 1][0] + 5.0, 9)
        line, out = np.array([upper.at(share, t, 1.25) for t in turns]), np.array([upper.way(t) for t in turns])
        corners, faces, uv = pa.strap(line, out, wide=1.7)
        s.put(f"cannon left strap {k + 1}", "strap", "upperarm_l", corners, faces, picture="strap", uv=uv)
    inside = upper.a + upper.along * upper.long
    net = under_net(limbs)
    s.plate("elbow left lame", "lowerarm_l", net, inside + fore.along * 5.0, rolled=("high",), rivets=[(2, 1), (10, 1)], picture="cannon", **pa.strip_places(net, CANNON_PICTURE, start=30.0))
    net = cup_net(limbs)
    s.plate("elbow left cup", "lowerarm_l", net, inside, rolled=("low", "high"), picture="elbow", **centred(net))
    net, middle, away = wing_net(limbs)
    flat = net - middle
    places = np.stack((flat @ fore.v, flat @ fore.along), -1) / WING_PICTURE + 0.5
    s.plate("elbow left wing", "lowerarm_l", net, middle - away * 30.0, wrap=True, rolled=("high",), gilt=True, picture="wing", uv=places)
    s.put("elbow left rivet", "rivet", "lowerarm_l", *pa.rivet(middle + away * 0.2, away, 0.95))


CANNON_PICTURE = (44.0, 6.4)         # plain dark iron with an etched line over each lame's edge, cm
CUP_PICTURE = (26.0, 14.0)           # the elbow's cup: etched rays from its point
WING_PICTURE = 11.4                  # the wing's picture is a square of this, its middle in the picture's middle


def centred(net, size=CUP_PICTURE) -> dict:
    """A net's places in a picture of `size` cm by its own lengths, its middle in the picture's."""
    i, j = net.shape[0] // 2, net.shape[1] // 2
    along = np.concatenate((np.zeros((net.shape[0], 1)), np.cumsum(np.linalg.norm(np.diff(net, axis=1), axis=2), 1)), 1)
    across = np.concatenate((np.zeros((1, net.shape[1])), np.cumsum(np.linalg.norm(np.diff(net, axis=0), axis=2), 0)), 0)
    across, along = across - across[i:i + 1], along - along[:, j:j + 1]
    return {"uv": np.stack((across / size[0] + 0.5, 0.5 - along / size[1]), -1)}
