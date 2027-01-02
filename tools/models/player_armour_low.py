"""The rest of the first set: the cloth of the chest piece (arming sleeves, the short skirt), the belt, the leg plates and
the iron boots. `measure` reads what they lie on off a body and what it wears under them; `add` makes them from those
places alone, every net with the same counts on every body.

WHAT LIES UNDER THEM: the linen trousers and the wraps round the shins (`player_clothes.py`) stay on under gear, so a
figure with one piece on is finished at that piece's edge. A PLATE LIES ON THE LEG, NOT ON THE FOLDS: it is made to the
skin's measure with room for cloth pressed flat, and the cloth under it is pressed flat (`under_plates`). Over draped
folds the thigh plates were barrels. So the leg plates bring their own trousers: the linen's net, dyed and pressed.
The foot of the iron boot is measured with the wraps on.

SLOTS: the sleeves and the skirt belong to the CHEST; the belt is the CINCH; the thigh plate, the knee and its lame are
the GREAVES and end on the shin line; the shin plate and the foot are the SABATONS, whose top stands above the wraps' top.

A limb's table is its reach from its bone's line: [places along the bone, `TURNS` directions round it], the first
direction to the front on a leg and away from the trunk on an arm.
"""

from __future__ import annotations

import math

import numpy as np

import player_armour as pa
import player_armour_arms as pa_arms
import player_body

SLOTS = ("CINCH", "GREAVES", "SABATONS")
TURNS = 24
THIGH, SHIN, FORE = np.linspace(0.14, 1.0, 12), np.linspace(0.0, 1.04, 12), np.linspace(0.0, 1.0, 10)
HIP_ROWS, HIP_TURNS = 13, 48
SKIRT_TURNS, SKIRT_FOLDS = 96, 9       # the skirt's strands round, and the folds it hangs in
SOLE = (1.5, 0.45, 2.4, 0.8)           # the iron boot's sole: its height and how far it stands out; and the heel's
FAR = 13.0
FRONT, UP = np.array((0.0, -1.0, 0.0)), np.array((0.0, 0.0, 1.0))
SKIRT_ENDS = 18.0           # the skirt's hem lies this far under the crotch, cm
SLEEVE_OVER, SLEEVE_HIDDEN = 0.7, 7.0     # the arming sleeve lies this far over the arm; it ends this far above the wrist, under the cuff
CUISSE = (0.36, 0.85, -72.0, 112.0, 1.5)       # the thigh plate: from and to along the thigh, from and to round it (degrees from the front, outwards), its room over the trousers
KNEE = (7.5, 2.0, 1.4)     # the knee's plate: it reaches this far above and below the joint; its room; how far its dome stands out of that
SHIN_TOP = 43.6             # the iron boot's top, cm over the floor: above the wraps' top (42.6), under the knee's lame
SABATON_OVER = 1.0          # the iron boot's foot lies this far over the wrapped foot
SHIN_OVER = 1.7             # and its shin this far over the skin: the wraps and the trousers' ends lie pressed under it
CUISSE_PICTURE, KNEE_PICTURE = (40.0, 27.0), (36.0, 20.5)      # the thigh plate's and the knee's etched pictures, cm
PRESSED = 0.4               # cloth under a plate lies this far under it


def leg_frame(a, b):
    """A leg bone's directions: (along it, to the front, outwards on the left leg)."""
    along = pa.unit(np.asarray(b, dtype=float) - np.asarray(a, dtype=float))
    front = pa.unit(FRONT - along * (FRONT @ along))
    return along, front, np.cross(front, along)


def filled(reach):
    """A table without holes: where a line met nothing, what its neighbours round the limb met."""
    reach, index = np.array(reach, dtype=float), np.arange(reach.shape[1])
    for row in reach:
        known = np.isfinite(row)
        if known.any() and not known.all():
            row[~known] = np.interp(index[~known], index[known], row[known], period=len(row))
    for column in reach.T:              # a whole row that met nothing takes the next row's
        known = np.isfinite(column)
        if known.any() and not known.all():
            column[~known] = np.interp(np.where(~known)[0], np.where(known)[0], column[known])
    return reach


def rounds(cast, a, frame, long, shares, far=FAR, own_side=False):
    """A limb's table: its reach from the line a + along * share * long. `own_side`: no line crosses the body's middle."""
    along, u, v = frame
    turns = 2 * np.pi * np.arange(TURNS) / TURNS
    ways = np.tile(u[None, :] * np.cos(turns)[:, None] + v[None, :] * np.sin(turns)[:, None], (len(shares), 1))
    origins = np.repeat(np.asarray(a, dtype=float)[None, :] + along[None, :] * (np.asarray(shares) * long)[:, None], TURNS, axis=0)
    limits = np.full(len(origins), far)
    if own_side:
        inward = ways[:, 0] < -1e-6
        limits[inward] = np.minimum(far, (origins[inward, 0] - 0.3) / -ways[inward, 0])
    return filled(cast(origins, ways, np.maximum(limits, 0.5), farthest=True).reshape(len(shares), TURNS))


def measure(corners, faces, joints, m, cloth=()) -> dict:
    """What the lower pieces and the sleeves lie on. `cloth` are (corners, faces) of what is worn under them."""
    corners = np.asarray(corners, dtype=float)
    every, count = [corners], len(corners)
    all_faces = [list(face) for face in faces]
    for points, their in cloth:
        all_faces += [[int(i) + count for i in face] for face in their]
        every.append(np.asarray(points, dtype=float))
        count += len(points)
    every = np.vstack(every)
    crotch, waist = float(m["crotch"]), float(m["waist"])
    hip, knee, ankle = (np.asarray(joints[name], dtype=float) for name in ("thigh_l", "calf_l", "foot_l"))
    elbow, wrist = np.asarray(m["elbow"], dtype=float), np.asarray(m["wrist"], dtype=float)
    low = [face for face in all_faces if every[face, 2].max() < crotch + 16.0 and every[face, 0].max() > 0.0]
    cast = player_body.caster(every, low)
    found = {"thigh_reach": rounds(cast, hip, leg_frame(hip, knee), float(np.linalg.norm(knee - hip)), THIGH, own_side=True),
             "shin_reach": rounds(cast, knee, leg_frame(knee, ankle), float(np.linalg.norm(ankle - knee)), SHIN, 11.0, own_side=True)}
    bare = player_body.caster(corners, [list(face) for face in faces if corners[face, 2].max() < crotch + 16.0 and corners[face, 0].max() > 0.0])
    found["thigh_skin"] = rounds(bare, hip, leg_frame(hip, knee), float(np.linalg.norm(knee - hip)), THIGH, own_side=True)
    found["shin_skin"] = rounds(bare, knee, leg_frame(knee, ankle), float(np.linalg.norm(ankle - knee)), SHIN, 11.0, own_side=True)
    arm = [list(face) for face in faces if corners[face, 0].min() > elbow[0] - 9.0]
    found["fore_reach"] = rounds(player_body.caster(np.asarray(corners, dtype=float), arm), elbow, player_body.arm_frame(elbow, wrist),
                                 float(np.linalg.norm(wrist - elbow)), FORE, 9.0)
    # THE HIPS: the outline of trunk and both legs together at each height, as a round nothing of them pokes through
    middle_part = [face for face in all_faces if crotch - SKIRT_ENDS - 6.0 < every[face, 2].mean() < waist + 4.0]
    cut = player_body.cutter(every, middle_part)
    zs = np.linspace(waist - 6.0, crotch - SKIRT_ENDS - 2.0, HIP_ROWS)
    turns = 2 * np.pi * np.arange(HIP_TURNS) / HIP_TURNS
    ways = np.stack((np.sin(turns), -np.cos(turns), np.zeros(HIP_TURNS)), 1)
    ys, reach = np.zeros(HIP_ROWS), np.zeros((HIP_ROWS, HIP_TURNS))
    for k, z in enumerate(zs):
        points = cut(UP, z)
        limit = np.interp(z, m["trunk_z"], m["trunk_right"]) + 0.6 if z > crotch + 3.0 else m["thigh"][0] + m["thigh_thick"] + 5.0
        points = points[np.abs(points[:, 0]) < limit + 2.4]            # what is worn lies outside the body
        ys[k] = 0.5 * (points[:, 1].min() + points[:, 1].max())
        reach[k] = ((points - np.array((0.0, ys[k], z))) @ ways.T).max(axis=0)
    found.update(hip_z=zs, hip_y=ys, hip_reach=reach)
    # THE FOOT: its sides and its top at ten places from the toes to the heel
    foot = every[(every[:, 2] < ankle[2] + 3.0) & (every[:, 0] > 0.0)]
    heel, toe = float(foot[:, 1].max()), float(foot[:, 1].min())
    ys = np.linspace(toe, heel, 10)
    rows = np.zeros((10, 3))
    for j, y in enumerate(ys):
        near = foot[np.abs(foot[:, 1] - min(max(y, toe + 1.5), heel - 1.5)) < 1.6]
        rows[j] = near[:, 0].min(), near[:, 0].max(), min(near[:, 2].max(), ankle[2] + 3.0)
    found.update(foot_y=ys, foot_rows=rows)
    return found


class Limb:
    """A limb as measured: `at(share, turn, room)` is the place `room` over it, `turn` degrees round from its first direction."""

    def __init__(self, a, b, frame, shares, reach) -> None:
        self.a, self.long = np.asarray(a, dtype=float), float(np.linalg.norm(np.asarray(b, dtype=float) - np.asarray(a, dtype=float)))
        (self.along, self.u, self.v), self.shares, self.reach = frame, np.asarray(shares, dtype=float), filled(reach)

    def far(self, share: float, turn: float) -> float:
        column = (turn % 360.0) / 360.0 * self.reach.shape[1]
        first, part = int(column) % self.reach.shape[1], column - int(column)
        row = self.reach[:, first] * (1.0 - part) + self.reach[:, (first + 1) % self.reach.shape[1]] * part
        return float(np.interp(share, self.shares, row))

    def way(self, turn: float):
        return self.u * math.cos(math.radians(turn)) + self.v * math.sin(math.radians(turn))

    def at(self, share: float, turn: float, room: float = 0.0):
        return self.a + self.along * share * self.long + self.way(turn) * (self.far(share, turn) + room)


def limbs(m) -> dict:
    bones = {name: np.asarray(place, dtype=float) for name, place in m["bones"].items()}
    shoulder, elbow, wrist = (np.asarray(m[name], dtype=float) for name in ("shoulder", "elbow", "wrist"))
    return {"thigh": Limb(bones["thigh_l"], bones["calf_l"], leg_frame(bones["thigh_l"], bones["calf_l"]), THIGH, m["thigh_skin"]),
            "shin": Limb(bones["calf_l"], bones["foot_l"], leg_frame(bones["calf_l"], bones["foot_l"]), SHIN, m["shin_skin"]),
            "upper": Limb(shoulder, elbow, player_body.arm_frame(shoulder, elbow), player_body.SLEEVE_SHARES, m["sleeve_reach"]),
            "fore": Limb(elbow, wrist, player_body.arm_frame(elbow, wrist), FORE, m["fore_reach"])}


def hip_at(m, z: float, turn: float, room: float):
    """A place `room` outside the hips' round at a height, `turn` degrees round from the front over the left side."""
    column = (turn % 360.0) / 360.0 * HIP_TURNS
    first, part = int(column) % HIP_TURNS, column - int(column)
    reach = np.asarray(m["hip_reach"], dtype=float)
    row = reach[:, first] * (1.0 - part) + reach[:, (first + 1) % HIP_TURNS] * part
    zs = np.asarray(m["hip_z"], dtype=float)                       # they fall: `np.interp` wants them rising
    far, y = float(np.interp(z, zs[::-1], row[::-1])), float(np.interp(z, zs[::-1], np.asarray(m["hip_y"], dtype=float)[::-1]))
    a = math.radians(turn)
    return np.array((0.0, y, z)) + np.array((math.sin(a), -math.cos(a), 0.0)) * (far + room)


# ------------------------------------------------------------------ the chest piece's cloth
def sleeve_net(m, limb):
    """The left arming sleeve [24 round, 10 down]: from under the mail at the elbow down to under the gauntlet's cuff. Its first strand lies on
    the arm's outer side. IT IS HEAVY WOOL: three soft rings of slack under the elbow's steel, deepest behind, where a sleeve sags."""
    fore = limb["fore"]
    first, end = (pa_arms.MAIL_LOW - 2.2) / fore.long, 1.0 - SLEEVE_HIDDEN / fore.long
    net = np.zeros((TURNS, 10, 3))
    for i in range(TURNS):
        turn = 360.0 * i / TURNS
        for j in range(10):
            share = j / 9.0
            slack = 0.0 if j < 2 else 0.34 * math.sin(math.pi * (1.5 * j + 0.35 * math.sin(math.radians(turn + 40.0)))) * (1.0 - 0.45 * share) * (0.7 - 0.3 * math.sin(math.radians(turn)))
            net[i, j] = fore.at(first + (end - first) * share, turn, 0.35 if j == 0 else 0.45 if j == 1 else SLEEVE_OVER + 0.2 + slack)
    return net


def sleeve(s: pa.Set, m, limb) -> None:
    net = sleeve_net(m, limb)
    s.put("arming sleeve left", "cloth", pa.SKIN, *pa.grid(net, True), inside=np.asarray(m["elbow"], dtype=float))


def skirt_net(m):
    """The short skirt [96 round, 8 down], from under the waist's lames to mid-thigh, open at both sides from the hips down:
    its two halves hang as two cloths, and a leg that steps out comes through the opening and not through the cloth.
    IT HANGS IN FOLDS (`SKIRT_FOLDS` round, unevenly wide), flat under the lames and deepest at the hem, which is uneven:
    a fold's ridge hangs lower than its valley. The folds are laid by rule and not by a simulation, so they are the same
    folds on every body and mix between the ends without tearing."""
    waist, crotch = float(m["waist"]), float(m["crotch"])
    rows = ((waist - 9.0, 1.3, 0.0), (waist - 14.5, 1.7, 0.3), (crotch + 7.0, 2.3, 1.2), (crotch - 1.0, 2.8, 2.1), (crotch - 7.0, 3.3, 2.9),
            (crotch - 12.0, 3.7, 3.5), (crotch - 15.5, 4.0, 3.9), (crotch - SKIRT_ENDS, 4.2, 4.2))
    net = np.zeros((SKIRT_TURNS, len(rows), 3))
    for i in range(SKIRT_TURNS):
        turn = 360.0 * i / SKIRT_TURNS
        a = math.radians(turn)
        for j, (z, room, deep) in enumerate(rows):
            # HEAVY WOOL: few broad folds of unlike depth, which lean a little to one side as they go down; a small one dies out half way up
            lean = 0.35 * (j / 7.0) * math.sin(2 * a + 1.9)
            fold = math.sin(SKIRT_FOLDS * a + 1.3 * math.sin(2 * a + 0.6) + 0.6 * math.sin(5 * a + 2.0) + lean)
            fold *= (1.5 - 0.5 * fold * fold) * (1.05 + 0.40 * math.sin(3 * a + 1.3) * math.cos(a + 0.4))
            fold += 0.22 * (j / 7.0) ** 2 * math.sin(2 * SKIRT_FOLDS * a + 2.4 * math.sin(3 * a))
            hem = -0.9 * fold + 0.5 * math.sin(3 * a + 0.7) + 0.3 * math.sin(13 * a)
            net[i, j] = hip_at(m, z, turn, room + deep * (0.5 * fold - 0.2)) + UP * (hem if j == len(rows) - 1 else 0.0)
    for first in SKIRT_OPEN:                                  # the two openings: their edges hang a little apart
        for j in range(2, len(rows)):
            apart = 0.9 * (j - 1) / (len(rows) - 2)
            for i, sign in ((first, -1.0), (first + 1, 1.0)):
                a = math.radians(360.0 * i / SKIRT_TURNS)
                net[i, j] += np.array((math.cos(a), math.sin(a), 0.0)) * sign * apart
    return net


SKIRT_OPEN = (SKIRT_TURNS // 4, 3 * SKIRT_TURNS // 4 - 1)       # the strand before each opening: at the left side and at the right


GORE = 0.7                  # how far inside the skirt the gore behind an opening hangs at the hem, cm
SKIRT_UNDER = 0.6           # where the skirt lies behind the waist's lames it lies at least this far under them, cm
SKIRT_HELD = 1.0            # a row less than this far under the lowest lame's rim is held under that rim as well, cm


def under_lames(m, net, pieces):
    """The skirt's upper rows as they lie UNDER the waist's lames: a point that stands nearer than `SKIRT_UNDER` behind a
    lame, or outside it, is drawn in towards the hips' middle line at its own height, and not into the hips where the lame leaves room. On the man the first row lay in the
    lowest lame's own sheet in front, and the cloth stood through it as a torn patch over the belt's buckle (the owner's
    picture of 2026-12-31). Answers (the net, how many points were drawn in, by how much the furthest)."""
    lames = [piece for piece in pieces if piece["kind"] == "plate" and piece["name"].startswith("fauld lame")]
    if not lames:
        return net, 0, 0.0
    cast = player_body.caster(*pa.joined([(piece["corners"], piece["faces"]) for piece in lames]))
    rim = min(float(piece["corners"][:, 2].min()) for piece in lames)
    net, count, most = np.array(net, dtype=float), 0, 0.0
    zs, ys = np.asarray(m["hip_z"], dtype=float)[::-1], np.asarray(m["hip_y"], dtype=float)[::-1]
    for j in range(net.shape[1]):
        if float(net[:, j, 2].max()) < rim - SKIRT_HELD:
            continue
        asked = np.maximum(net[:, j, 2], rim + 0.3)                 # a row just under the rim is asked at the rim
        axis = np.stack((np.zeros(len(asked)), np.interp(asked, zs, ys), asked), 1)
        off = (net[:, j] - axis) * np.array((1.0, 1.0, 0.0))
        far = np.linalg.norm(off, axis=1)
        way = off / far[:, None]
        met = cast(axis, way, far + 8.0)
        drawn = np.isfinite(met) & (far > met - SKIRT_UNDER)
        # NOT INTO WHAT IS WORN UNDER IT, where the lame leaves room for that: 0.2 over the hips' round, and 0.3 under the lame at the least
        hips = np.array([np.linalg.norm((hip_at(m, float(z), 360.0 * i / len(asked), 0.2) - at)[:2]) for i, (z, at) in enumerate(zip(asked, axis, strict=True))])
        to = np.maximum(met - SKIRT_UNDER, np.minimum(hips, met - 0.3))
        net[drawn, j, :2] = (axis + way * to[:, None])[drawn, :2]
        count, most = count + int(drawn.sum()), max(most, float((far - to)[drawn].max()) if drawn.any() else 0.0)
    return net, count, most


def skirt(s: pa.Set, m) -> None:
    net = under_lames(m, skirt_net(m), s.pieces)[0]
    holes = {(first, j) for first in SKIRT_OPEN for j in range(2, net.shape[1] - 1)}
    s.put("skirt", "cloth", pa.SKIN, *pa.grid(net, True, holes), inside=np.array((0.0, float(m["hip_y"][0]), float(m["crotch"]))))
    # BEHIND EACH OPENING HANGS A GORE OF THE SAME CLOTH, a hand wide: without it the slit showed what is darkest, the shade between skirt and leg, as a black
    # stripe. It hangs on the skin like the skirt, so it opens with the step and no leg stands in the slit
    for side, first in zip(("left", "right"), SKIRT_OPEN, strict=True):
        strands = [(first + k) % SKIRT_TURNS for k in (-3, -1, 0, 1, 2, 4)]
        gore = net[strands, 1:].copy()
        gore[2:4] = 0.5 * (gore[1:2] + gore[4:5]) + np.array((-0.15, 0.15))[:, None, None] * (gore[4:5] - gore[1:2])       # straight across, whatever the edges beside it do
        middle = np.array((0.0, float(m["hip_y"][0]), 0.0))
        away = pa.unit((gore - middle) * np.array((1.0, 1.0, 0.0)))
        gore = gore - away * np.linspace(0.25, GORE, gore.shape[1])[None, :, None]
        gore[:, -1, 2] += 0.8                                            # a little shorter than the skirt
        s.put(f"skirt gore {side}", "cloth", pa.SKIN, *pa.grid(gore), inside=np.array((0.0, float(m["hip_y"][0]), float(m["crotch"]))))


# ------------------------------------------------------------------ the belt
def belt(s: pa.Set, m) -> None:
    """A broad belt under the waist's lames, slanting a little, and its buckle cast as the ring the beast bites."""
    at = float(m["waist"]) - 17.0
    ring = np.zeros((HIP_TURNS, 3, 3))
    girth = 0.0
    for i in range(HIP_TURNS):
        turn = 360.0 * i / HIP_TURNS
        slant = -2.4 * math.sin(math.radians(turn))
        for j, (z, room) in enumerate(((at - 2.4, 2.75), (at, 3.05), (at + 2.4, 2.75))):
            ring[i, j] = hip_at(m, z + slant, turn, room)
    girth = float(np.linalg.norm(np.roll(ring[:, 1], -1, axis=0) - ring[:, 1], axis=1).sum())
    turns = round(girth / 24.0)                                # the belt picture is 24 cm long and comes again
    middle = np.array((0.0, float(np.interp(at, np.asarray(m["hip_z"])[::-1], np.asarray(m["hip_y"])[::-1])), at))
    s.put("belt", "strap", "pelvis", *pa.grid(ring, True), inside=middle, picture="belt", round_=float(turns),
          uv=np.stack(np.broadcast_arrays((np.arange(HIP_TURNS) / HIP_TURNS * turns)[:, None], np.array((0.0, 0.5, 1.0))[None, :]), -1))
    turn = -28.0
    out = np.array((math.sin(math.radians(turn)), -math.cos(math.radians(turn)), 0.0))
    seat = hip_at(m, at - 2.4 * math.sin(math.radians(turn)), turn, 3.3)
    twisted, faces, places = pa.ring_of_rope(seat, out, 2.9, 0.5, around=20)
    around = twisted - seat                                     # the ring's own faces look away from its middle line, not into it
    line = np.array([seat + 2.9 * pa.unit(a - out * float(a @ out)) for a in around])
    if sum(float(np.cross(twisted[b] - twisted[a], twisted[c] - twisted[a]) @ (twisted[a] - line[a])) for a, b, c, *_ in faces) < 0:
        faces = [tuple(reversed(face)) for face in faces]
    s.put("belt buckle", "gilt", "pelvis", twisted, faces, picture="cord", uv=places)
    beside = np.cross(UP, out)
    prong = pa.tube(np.array([seat - beside * 3.3 + out * 0.5, seat + out * 0.75, seat + beside * 3.3 + out * 0.5]), 0.24, 5, first=out)
    s.put("belt buckle prong", "gilt", "pelvis", *pa._tube(prong, False))


# ------------------------------------------------------------------ the leg plates
def round_strap(s: pa.Set, name, bone, limb, share, start, end, room=0.45) -> None:
    """A strap round the back of a limb, from one edge of its plate to the other."""
    turns = np.linspace(start, end, 13)
    line = np.array([limb.at(share, turn, room) for turn in turns])
    out = np.array([limb.way(turn) for turn in turns])
    corners, faces, uv = pa.strap(line, out, wide=1.8)
    s.put(name, "strap", bone, corners, faces, picture="strap", uv=uv)


def cuisse_net(limb):
    """The left thigh's plate [13 across, 8 down]: over the front and the outer side of the thigh, its upper edge higher on
    the outer side, a low ridge down its middle."""
    first, last, low, high, room = CUISSE
    thigh, net = limb["thigh"], np.zeros((13, 8, 3))
    for i, turn in enumerate(np.linspace(low, high, 13)):
        side = (turn - low) / (high - low)                         # 0 on the inner edge, 1 on the outer
        top = first + 0.07 * (1.0 - math.sin(math.pi * min(1.0, 1.25 * side)) ** 0.8) - 0.05 * side
        ridge = 0.4 * max(0.0, 1.0 - abs(turn - 15.0) / 12.0)
        for j in range(8):
            share = top + (last - top) * j / 7.0
            net[i, j] = thigh.at(share, turn, room + ridge + 0.25 * math.sin(math.pi * j / 7.0))
    return net


def knee_net(limb):
    """The left knee's plate [13 across, 7 down]: a dome over the kneecap that goes further round on the outer side."""
    reach, room, dome = KNEE
    thigh, shin, net = limb["thigh"], limb["shin"], np.zeros((13, 7, 3))
    for i, turn in enumerate(np.linspace(-82.0, 104.0, 13)):
        for j, off in enumerate(np.linspace(-reach, reach, 7)):
            rise = room + dome * math.cos(0.5 * math.pi * off / (reach + 1.5)) * max(0.0, math.cos(math.radians(turn - 10.0))) ** 1.5
            net[i, j] = thigh.at(1.0 + off / thigh.long, turn, rise) if off < 0 else shin.at(off / shin.long, turn, rise)
    return net


def knee_lame_net(m, limb):
    """The lame under the knee [13 across, 3 down]: it ends on the shin's line, over the iron boot's top."""
    shin, net = limb["shin"], np.zeros((13, 3, 3))
    line = float(np.asarray(m["bones"]["calf_l"])[2]) - player_body.SHIN_UNDER
    last = (float(shin.a[2]) - line) / (shin.long * -shin.along[2])
    for i, turn in enumerate(np.linspace(-76.0, 96.0, 13)):
        for j, share in enumerate(np.linspace(KNEE[0] / shin.long - 0.04, last, 3)):       # under the knee's edge, over the boot's rim
            net[i, j] = shin.at(share, turn, (1.8, 2.75, 2.55)[j])
    return net


def moved_off(net, row: int, limb, more: float) -> None:
    """One row of a plate [across, rows, 3] moved away from a limb's own line, cm."""
    away = net[:, row] - limb.a - np.outer((net[:, row] - limb.a) @ limb.along, limb.along)
    net[:, row] = net[:, row] + away / np.linalg.norm(away, axis=1, keepdims=True) * more


def greaves(s: pa.Set, m, limb) -> None:
    thigh, shin = limb["thigh"], limb["shin"]
    inside = thigh.a + thigh.along * 0.6 * thigh.long
    plate = pa.forged(m, "cuisse left", lambda m: cuisse_net(limbs(m)))
    for row, more in ((-3, 0.15), (-2, 0.4), (-1, 0.45)):          # clear of the trousers under it, which stood through its lower part
        moved_off(plate, row, thigh, more)
    s.plate("cuisse left", "thigh_l", plate, inside, rolled=("low", "high"), rivets=[(1, 1), (11, 1), (1, 6), (11, 6)], picture="cuisse", **pa_arms.centred(plate, CUISSE_PICTURE))
    for k, share in enumerate((CUISSE[0] + 0.1, CUISSE[1] - 0.09)):
        round_strap(s, f"cuisse left strap {k + 1}", "thigh_l", thigh, share, CUISSE[3] - 4.0, 360.0 + CUISSE[2] + 4.0)
    knee = thigh.a + thigh.along * thigh.long
    plate, lame = pa.forged(m, "knee left", lambda m: knee_net(limbs(m))), pa.forged(m, "knee left lame", lambda m: knee_lame_net(m, limbs(m)))
    # THREE PLATES LIE OVER EACH OTHER HERE, and each needs its thickness: the lame over the boot's rolled rim, the knee's edge over the lame
    for row, more in ((0, 0.25), (1, 0.45), (2, 0.35)):
        moved_off(lame, row, shin, more)
    for row, more in ((0, 0.55), (1, 0.5), (2, 0.3)):
        moved_off(plate, row, thigh, more)
    for row, more in ((4, 0.25), (5, 0.7), (6, 1.15)):
        moved_off(plate, row, shin, more)
    s.plate("knee left", "calf_l", plate, knee, rolled=("low", "high"), picture="knee", **pa_arms.centred(plate, KNEE_PICTURE))
    s.plate("knee left lame", "calf_l", lame, knee + shin.along * 8.0, rolled=("high",), rivets=[(1, 1), (11, 1)], picture="cannon", **pa.strip_places(lame, pa_arms.CANNON_PICTURE, start=5.0))
    round_strap(s, "knee left strap", "calf_l", shin, (KNEE[0] - 2.0) / shin.long, 92.0, 360.0 - 72.0)


# ------------------------------------------------------------------ the iron boots
def shin_net(m, limb):
    """The left iron boot's shin [24 round, 9 down], closed all round: from `SHIN_TOP` down over the ankle; a ridge in front."""
    shin, net = limb["shin"], np.zeros((TURNS, 9, 3))
    first = (float(shin.a[2]) - SHIN_TOP) / (shin.long * -shin.along[2])
    for i in range(TURNS):
        turn = 360.0 * i / TURNS
        ridge = 0.35 * max(0.0, 1.0 - min(turn, 360.0 - turn) / 20.0)
        for j, share in enumerate(np.linspace(first, 1.02, 9)):
            net[i, j] = shin.at(share, turn, SHIN_OVER + ridge + (0.35 if j == 0 else 0.0))       # its upper rim stands a little off: the trousers go in
    return net


def foot_net(m):
    """The left iron boot's foot [9 over, 12 along]: over the foot from the toes to the heel, its toe closed and blunt."""
    ys, rows = np.asarray(m["foot_y"], dtype=float), np.asarray(m["foot_rows"], dtype=float)
    along = np.concatenate(([ys[0] - 1.6], ys, [ys[-1] + 1.0]))
    net = np.zeros((9, len(along), 3))
    for j, y in enumerate(along):
        low, high, tall = rows[min(max(j - 1, 0), len(rows) - 1)]
        close = (0.5, 0.86)[j] if j < 2 else (0.6 if j == len(along) - 1 else 1.0)
        lower = (0.62, 0.85, 0.95, 1.0, 1.0, 1.0, 1.0, 1.0, 0.95, 0.8, 0.64, 0.5)[j]      # low over the toes, highest over the instep, lower again at the heel
        low, high, tall = low - SABATON_OVER, high + SABATON_OVER, (tall + SABATON_OVER) * lower
        for i, turn in enumerate(np.linspace(0.0, math.pi, 9)):
            net[i, j] = (0.5 * (low + high) - 0.5 * (high - low) * close * math.cos(turn), y, max(0.0, tall * math.sin(turn) ** 0.9))
    return net


def sabatons(s: pa.Set, m, limb) -> None:
    shin = limb["shin"]
    s.plate("sabaton left shin", "calf_l", pa.forged(m, "sabaton left shin", lambda m: shin_net(m, limbs(m))), shin.a + shin.along * 0.5 * shin.long, wrap=True, rolled=("low",))
    net = pa.forged(m, "sabaton left foot", foot_net)
    corners, faces = pa.grid(net)
    # Closed at the toe and at the heel, each looking out of the shoe, as the net between them does: the two in opposite orders of corners.
    faces += [tuple(i * net.shape[1] for i in reversed(range(9))), tuple(i * net.shape[1] + net.shape[1] - 1 for i in range(9))]
    inside = np.array((float(net[:, :, 0].mean()), float(net[:, :, 1].mean()), 2.5))
    s.put("sabaton left foot", "plate", "foot_l", corners, faces, inside=inside)
    out = pa.normals(net, False, inside)
    line = np.vstack((net[0], net[-1][::-1]))                 # the foot's outline on the floor: down its inner side, back up its outer
    heel = np.concatenate((np.arange(net.shape[1]) >= net.shape[1] - 3, (np.arange(net.shape[1]) >= net.shape[1] - 3)[::-1]))
    away = pa.unit((line - inside) * np.array((1.0, 1.0, 0.0)))
    tall, far = np.where(heel, SOLE[2], SOLE[0])[:, None], np.where(heel, SOLE[3], SOLE[1])[:, None]
    floor = line * np.array((1.0, 1.0, 0.0))
    ring = np.stack((floor + away * far, floor + away * far + UP * tall, floor - away * 0.2 + UP * tall), 1)
    corners, faces = pa.grid(ring, True)
    faces = pa.facing(corners, faces, inside) + [tuple(i * 3 for i in range(len(line)))]       # and what it stands on
    s.put("sabaton left sole", "rim", "foot_l", corners, faces)
    for k, j in enumerate((2, 3, 4, 5, 6)):                    # six narrow lames in all over the foot's back, each lying over the next one towards the toes
        under, over = net[:, j + 1] + out[:, j + 1] * 0.06, net[:, j] + out[:, j] * 0.45
        over = over + (net[:, j - 1] - net[:, j]) * np.minimum(1.0, 0.45 / np.maximum(np.linalg.norm(net[:, j - 1] - net[:, j], axis=1, keepdims=True), 0.1))
        lame = np.stack((under, 0.45 * under + 0.55 * over + 0.06 * out[:, j], over), 1)
        s.put(f"sabaton left foot lame {k + 1}", "plate", "foot_l", *pa.grid(lame), inside=inside)


def under_plates(m, points, pieces):
    """Cloth on the left and right leg as it lies under the leg's plates: a point that stands outside a plate is laid
    `PRESSED` under it, along the line from its bone. `pieces` are the set's; only its plates on the legs press."""
    plates = [piece for piece in pieces if piece["kind"] == "plate" and piece["slot"] in ("GREAVES", "SABATONS")]
    starts = np.cumsum([0] + [len(piece["corners"]) for piece in plates])
    cast = player_body.caster(np.vstack([piece["corners"] for piece in plates]),
                              [[int(i) + int(start) for i in face] for piece, start in zip(plates, starts, strict=False) for face in piece["faces"]])
    bones = {name: np.asarray(place, dtype=float) for name, place in m["bones"].items()}
    points = np.array(points, dtype=float)
    side = np.where(points[:, 0] >= 0.0, 1.0, -1.0)
    left = points * np.stack((side, np.ones(len(points)), np.ones(len(points))), 1)        # every point as if on the left leg
    upper = left[:, 2] > bones["calf_l"][2]
    a = np.where(upper[:, None], bones["thigh_l"][None, :], bones["calf_l"][None, :])
    b = np.where(upper[:, None], bones["calf_l"][None, :], bones["foot_l"][None, :])
    along = pa.unit(b - a)
    off = left - a
    out = off - along * (off * along).sum(axis=1, keepdims=True)
    far = np.linalg.norm(out, axis=1)
    out = out / np.maximum(far, 1e-6)[:, None] * np.stack((side, np.ones(len(points)), np.ones(len(points))), 1)
    deep = cast(points, -out, np.minimum(far, 6.0))                # a plate between the point and its bone: the point stands outside it
    met = np.isfinite(deep)
    points[met] -= out[met] * (deep[met] + PRESSED)[:, None]
    return points, int(met.sum())


def add(s: pa.Set, m) -> None:
    """The rest of the outfit on a body's places that `measure` has added to."""
    limb = limbs(m)
    s.slot = "CHEST"
    skirt(s, m)
    since = len(s.pieces)
    sleeve(s, m, limb)
    s.mirrored(since)
    s.slot = "CINCH"
    belt(s, m)
    s.slot = "GREAVES"
    since = len(s.pieces)
    greaves(s, m, limb)
    s.mirrored(since)
    s.slot = "SABATONS"
    since = len(s.pieces)
    sabatons(s, m, limb)
    s.mirrored(since)
