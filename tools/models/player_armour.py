"""The player's first plate set as numbers: helm, cuirass, shoulders, gauntlets, each plate one stiff piece.

Every plate is made from the places `player_body.landmarks` reads off a body, so the set can be laid on another build:
there a plate is PLACED AND SCALED AS A WHOLE and never bent (`forged`). Nothing here needs Blender. Centimetres, the
front at -Y, the body's left at +X. A piece is (kind, bone, corners, faces): the kinds are `plate` (dark iron, with a
thickness), `rim` (the rolled edge), `gilt` (anything gilded: a rolled edge, a buckle, a relief), `rivet`, `strap`
(leather) and `mail`. A piece may name a `picture` its material reads, with `uv`, each corner's place in it (0 to 1).

HOW IT IS WORN (the decided way, 2026-12-30): every piece names the `slot` it belongs to (`SLOTS`: the mail sleeves
and the standing collar are the CHEST's), its `material`, one of the two a worn mesh may have (`SOLID`, `SOFT`), and
the `bone` it will be bound to. Mail takes its weights from the skin under it (`SKIN`); `held` names the corners of
a soft piece that lie under a plate and take that plate's bone. The binding itself is not made here.
"""

from __future__ import annotations

import math

import numpy as np

import gear_fit
import player_body

SLOTS = ("HEAD", "CHEST", "SHOULDERS", "HANDS")      # the four slots of the first set; each must look finished when its neighbours are missing
SOLID, SOFT = "Gear_Solid", "Gear_Soft"              # the two material places a worn mesh may have, by these names in every look
MATERIALS = {"hose": "Gear_Soft", "plate": SOLID, "rim": SOLID, "gilt": SOLID, "rivet": SOLID, "shadow": SOLID, "strap": SOFT, "mail": SOFT, "cloth": SOFT}
CHEST_BONE = "spine_04"      # the ONE spine bone of breastplate, backplate and collar (the pose test tries spine_03, _04 and _05)
SKIN = "skin"                # in place of a bone: weights from the skin under the piece, at most four bones a point
FAULD_BONES = ("spine_03", "spine_02", "spine_01")      # the waist's three lames hang from the cuirass, each on the next bone down: a twist is shared out among them
SHOULDER_BONE = "clavicle_out_l"      # the shoulder's helper bone: a child of the collar bone at the joint that takes half the upper arm's turn
PLATE = 0.22          # the plate's thickness; real plate is thinner, and thinner than this is not seen at 8 m
ROLL = 0.42           # the radius of a rolled edge
UP = np.array((0.0, 0.0, 1.0))


def unit(a):
    return a / np.linalg.norm(a, axis=-1, keepdims=True)


def grid(points, wrap=False, holes=()):
    """Corners and four-sided faces of a net of points [across, along, 3]; `holes` are (across, along) cells left out."""
    n, m = points.shape[:2]
    faces = [(i * m + j, ((i + 1) % n) * m + j, ((i + 1) % n) * m + j + 1, i * m + j + 1)
             for i in range(n if wrap else n - 1) for j in range(m - 1) if (i, j) not in holes]
    return points.reshape(-1, 3).copy(), faces


def normals(points, wrap, inside):
    """The outward direction at every point of a net: away from the point `inside`."""
    across = np.roll(points, -1, 0) - np.roll(points, 1, 0) if wrap else np.gradient(points, axis=0)
    out = unit(np.cross(across, np.gradient(points, axis=1)) + 1e-9)
    return out if ((points - inside) * out).sum() > 0 else -out


def thick(corners, faces, out, depth=PLATE):
    """A sheet given its inner side and the edge between: what is seen from below is iron too."""
    count = len(corners)
    inner = corners - out.reshape(-1, 3) * depth
    edges = {}
    for face in faces:
        for a, b in zip(face, face[1:] + face[:1], strict=True):
            edges[(a, b)] = (b, a) not in edges and edges.setdefault((a, b), True)
            if (b, a) in edges:
                edges[(b, a)] = False
    border = [(a, b, b + count, a + count) for (a, b), open_ in edges.items() if open_]
    return np.vstack((corners, inner)), list(faces) + [tuple(i + count for i in reversed(f)) for f in faces] + border


def facing(corners, faces, inside):
    """Faces turned so that they look away from `inside`."""
    total = 0.0
    for face in faces[:: max(1, len(faces) // 40)]:
        a, b, c = corners[face[0]], corners[face[1]], corners[face[2]]
        total += float(np.cross(b - a, c - a) @ (0.5 * (a + c) - inside))
    return faces if total >= 0 else [tuple(reversed(face)) for face in faces]


def roll(line, out, closed, radius=ROLL, sides=4):
    """A rolled edge along a line of points: a tube that sits outside the sheet's edge."""
    line, out = np.asarray(line), unit(np.asarray(out))
    along = unit(np.roll(line, -1, 0) - np.roll(line, 1, 0) if closed else np.gradient(line, axis=0))
    beside = unit(np.cross(along, out))
    ring = [line + out * radius * (0.55 + math.cos(a)) + beside * radius * math.sin(a)
            for a in np.linspace(0, 2 * math.pi, sides, endpoint=False)]
    return _tube(np.stack(ring, 1), closed)


BEAD = {False: (0.6, 0.34), True: (0.75, 0.46)}     # a gilded edge forged on the plate, (width, height) cm: plain, and roped
ROPE = (12.0, 0.5)     # the cord picture's length and one turn of its rope, cm


def border(n: int, m: int):
    """A net's border as one ring: the two index lists (across, along)."""
    ring = [(i, 0) for i in range(n)] + [(n - 1, j) for j in range(1, m)] + [(i, m - 1) for i in range(n - 2, -1, -1)] + [(0, j) for j in range(m - 2, 0, -1)]
    return np.array(ring).T


def bead(line, out, inner, closed, rope=False):
    """An edge as it is forged on a plate: a half-round bead that follows the edge exactly and lies ON the plate, never a
    pipe beside it; plain, or a rope where `rope` says so (the brow, the visor's lower edge, a cup's rim, the breast's
    neck). `inner` are the plate's points next inside the edge. Answers (corners, faces, places in its picture)."""
    line, out, inner = np.asarray(line, dtype=float), unit(np.asarray(out, dtype=float)), np.asarray(inner, dtype=float)
    if closed:                                                             # the ring's first point once more: its picture has no seam
        line, out, inner = (np.vstack((a, a[:1])) for a in (line, out, inner))
    inward = inner - line
    inward = unit(inward - out * (inward * out).sum(axis=1, keepdims=True) + 1e-9)
    wide, high = BEAD[rope]
    shape = ((-0.06, -0.06), (0.2, 0.92), (0.8, 0.92), (1.06, -0.06))        # four points, shaded round: half a millimetre off the half round
    rings = np.stack([line + inward * wide * w + out * high * h for w, h in shape], 1)
    run = np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))))
    if closed:
        run *= max(1, round(run[-1] / ROPE[1])) * ROPE[1] / run[-1]        # a whole number of the rope's turns round it
    uv = np.stack(np.broadcast_arrays((run / ROPE[0])[:, None], np.array((0.0, 0.14, 0.36, 0.5))[None, :]), -1)
    count = len(line)
    faces = [(i * 4 + j, i * 4 + j + 1, (i + 1) * 4 + j + 1, (i + 1) * 4 + j) for i in range(count - 1) for j in range(3)]
    # IT LOOKS THE WAY THE PLATE LOOKS. Half of all edges were wound the other way (the line runs round one plate with the sun and round the next against
    # it): what asks a face for its own direction, the baked shadow first of all, saw them from inside, and the pauldrons' gold rope became a brown cord
    corners = rings.reshape(-1, 3).copy()
    tops = [(i * 4 + 1, i * 4 + 2, (i + 1) * 4 + 2) for i in range(count - 1)]
    if sum(float(np.cross(corners[b] - corners[a], corners[c] - corners[a]) @ out[a // 4]) for a, b, c in tops) < 0:
        faces = [tuple(reversed(face)) for face in faces]
    return corners, faces, uv


def _tube(rings, closed):
    count, sides = rings.shape[:2]
    faces = [(i * sides + j, i * sides + (j + 1) % sides, ((i + 1) % count) * sides + (j + 1) % sides, ((i + 1) % count) * sides + j)
             for i in range(count if closed else count - 1) for j in range(sides)]
    return rings.reshape(-1, 3).copy(), faces


def rivet(at, out, radius=0.38):
    """A round head set on the sheet, of eight sides in two rings and a crown: at 8 m a point of light, near it a rivet."""
    out = unit(out)
    side = unit(np.cross(out, UP if abs(out[2]) < 0.9 else np.array((1.0, 0.0, 0.0))))
    other = np.cross(out, side)
    turns = np.linspace(0, 2 * math.pi, 8, endpoint=False)
    rings = [at + out * radius * lift + (side * math.cos(a) + other * math.sin(a)) * radius * share
             for share, lift in ((1.0, -0.05), (0.74, 0.4)) for a in turns]
    corners = np.vstack((rings, at + out * radius * 0.62))
    return corners, [(j, (j + 1) % 8, 8 + (j + 1) % 8, 8 + j) for j in range(8)] + [(8 + j, 8 + (j + 1) % 8, 16) for j in range(8)]


def band(line, out, wide, deep=0.28):
    """A leather strap along a line of points, as wide as given, lying on the plates."""
    line, out = np.asarray(line, dtype=float), unit(np.asarray(out, dtype=float))
    beside = unit(np.cross(np.gradient(line, axis=0), out))
    rings = np.stack([line + out * h + beside * w for h, w in ((0, -wide / 2), (deep, -wide / 2), (deep, wide / 2), (0, wide / 2))], 1)
    corners, faces = _tube(rings, False)
    # ITS FACES LOOK AWAY FROM ITS OWN MIDDLE LINE, on every body alike. `facing` from a point inside the trunk is a near
    # tie for a thin closed band: ManHeavy's side straps came out wound the other way than the other five bodies', and a
    # piece whose faces depend on the body cannot be mixed between bodies
    middle = line + out * 0.5 * deep
    total = sum(float(np.cross(corners[b] - corners[a], corners[c] - corners[a]) @ (0.5 * (corners[a] + corners[c]) - middle[min(a, b, c) // 4])) for a, b, c, *_ in faces)
    return corners, (faces if total >= 0 else [tuple(reversed(face)) for face in faces])


STRAP = (2.2, 0.3, 24.0)      # a strap's width and thickness, and the length of the strap picture, cm


def strap(line, out, start=0.0, wide=STRAP[0], deep=STRAP[1]):
    """A strap of 2.2 cm by 3 mm with its places in the strap picture (stitched edges, three holes from 2.4 cm on):
    `start` is how far along the picture its first point lies. Answers (corners, faces, uv)."""
    corners, faces = band(line, out, wide, deep)
    run = start + np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(np.asarray(line, dtype=float), axis=0), axis=1))))
    uv = np.stack((np.repeat(run / STRAP[2], 4), np.tile((0.0, 0.04, 0.96, 1.0), len(run))), 1)
    return corners, faces, uv


def buckle(at, out, along, wide=STRAP[0]):
    """A cast buckle for a strap: a rounded frame 3.5 cm across, the prong that lies over it, and a keeper loop behind it
    that holds the strap's end. `at` is the middle of the frame, on the strap; gilded."""
    out = unit(out)
    along = unit(along - out * float(along @ out))      # the frame lies flat, whatever way it was asked to point
    beside = np.cross(out, along)
    turns = np.linspace(0, 2 * math.pi, 12, endpoint=False)
    frame = np.array([at + out * 0.3 + along * 1.25 * math.copysign(abs(math.cos(a)) ** 0.55, math.cos(a))
                      + beside * (0.5 * wide + 0.65) * math.copysign(abs(math.sin(a)) ** 0.55, math.sin(a)) for a in turns])
    corners, faces = roll(frame, np.tile(out, (12, 1)), True, radius=0.2, sides=5)
    prong = np.array([at + out * 0.38 - along * 1.25, at + out * 0.62, at + out * 0.66 + along * 1.4])
    rings = np.stack([prong + (beside * math.cos(a) + out * math.sin(a)) * np.array((0.15, 0.13, 0.06))[:, None] for a in np.linspace(0, 2 * math.pi, 4, endpoint=False)], 1)
    parts = [(corners, faces), _tube(rings, False)]
    loop = np.array([at + along * 2.5 + beside * b * (0.5 * wide + 0.18) + out * h for b, h in ((-1, 0.0), (1, 0.0), (1, 0.5), (-1, 0.5))])
    parts.append(roll(loop, unit(loop - loop.mean(axis=0)), True, radius=0.1, sides=4))
    return joined(parts)


def joined(parts):
    """Several (corners, faces) as one."""
    corners, faces, count = [], [], 0
    for some, their in parts:
        corners.append(np.asarray(some, dtype=float))
        faces += [tuple(int(i) + count for i in face) for face in their]
        count += len(some)
    return np.vstack(corners), faces


class Set:
    """The pieces of one set, gathered: `add` takes a net of points and gives it thickness, a rolled edge and its bone."""

    def __init__(self, both_sides: bool = False) -> None:
        self.pieces, self.both_sides, self.slot = [], both_sides, None        # `slot`: what is put from now on belongs to it

    def put(self, name, kind, bone, corners, faces, inside=None, picture=None, uv=None, marks=None, round_=None, rims=None, held=None):
        """`marks` are the piece's own measures that its picture is drawn by (centimetres on its surface). `round_` is how
        far its picture's first coordinate goes once round a piece that closes on itself (one number, or one for each
        corner): the faces that close it read the picture on from there, so the picture's join is a line and not a face.
        `rims` names the corners at which the piece ends at the neck, an armhole, the waist or a wrist: {name: corners}.
        `held` {bone: corners} are a soft piece's corners that lie under a plate and take that plate's bone."""
        faces = [tuple(int(i) for i in face) for face in faces]
        if inside is not None:
            faces = facing(corners, faces, np.asarray(inside, dtype=float))
        self.pieces.append({"name": name, "kind": kind, "bone": bone, "corners": np.asarray(corners, dtype=float), "faces": faces,
                            "picture": picture, "uv": None if uv is None else np.asarray(uv, dtype=float).reshape(-1, 2), "marks": marks,
                            "round": None if round_ is None else np.broadcast_to(np.asarray(round_, dtype=float).reshape(-1), (len(corners),)).copy(),
                            "rims": rims, "slot": self.slot, "material": MATERIALS[kind], "held": held})

    def plate(self, name, bone, points, inside, wrap=False, holes=(), rolled=(), rivets=(), gilt=False, picture=None, uv=None, marks=None, out=None, rope=(), round_=None, rims=None):
        """`rims` {name: (across, along)} are the net's points that end at the neck, an armhole, the waist or a wrist. `rolled`: which borders get a bead forged on, of "low", "high" (along), "first", "last" (across), or "all";
        `gilt` gilds them, and those named in `rope` are roped. `uv` [across, along, 2] are the net's places in `picture`; `out` is
        the net's outward direction where it is known better than from the net itself."""
        out = normals(points, wrap, np.asarray(inside, dtype=float)) if out is None else out
        corners, faces = grid(points, wrap, holes)
        if self.both_sides:
            self.put(name, "plate", bone, *thick(corners, faces, out), inside=None)
        else:       # one sheet, drawn from both sides by its material: half the triangles, and the rolled edge shows the thickness
            self.put(name, "plate", bone, corners, faces, inside=inside, picture=picture, uv=uv, marks=marks,
                     round_=None if round_ is None else np.broadcast_to(np.asarray(round_, dtype=float), points.shape[:2]),
                     rims=None if rims is None else {rim: np.asarray(i) * points.shape[1] + np.asarray(j) for rim, (i, j) in rims.items()})
        n, m = points.shape[:2]
        lines = {"low": (points[:, 0], out[:, 0], points[:, 1], wrap), "high": (points[:, -1], out[:, -1], points[:, -2], wrap),
                 "first": (points[0], out[0], points[1], False), "last": (points[-1], out[-1], points[-2], False)}
        if "all" in rolled:
            i, j = border(n, m)
            lines, rolled = {"all": (points[i, j], out[i, j], points[np.clip(i, 1, n - 2), np.clip(j, 1, m - 2)], True)}, ("all",)
        for side in rolled:
            line, line_out, inner, closed = lines[side]
            corners, faces, places = bead(line, line_out, inner, closed, side in rope)
            self.put(f"{name} rolled edge {side}", "gilt" if gilt else "rim", bone, corners, faces, inside=None,
                     picture=("cord" if side in rope else "bead") if gilt else None, uv=places if gilt else None)
        for i, j in rivets:
            self.put(f"{name} rivet", "rivet", bone, *rivet(points[i % len(points), j], out[i % len(points), j]), inside=None)
        return out

    def mirrored(self, since: int) -> None:
        """The pieces added since a count, once more for the body's right side."""
        for piece in list(self.pieces[since:]):
            corners = piece["corners"] * np.array((-1.0, 1.0, 1.0))
            self.put(piece["name"].replace("left", "right"), piece["kind"], right(piece["bone"]),
                     corners, [tuple(reversed(face)) for face in piece["faces"]], picture=piece["picture"], uv=piece["uv"], marks=piece["marks"], round_=piece["round"], rims=piece["rims"],
                     held=None if piece["held"] is None else {right(bone): some for bone, some in piece["held"].items()})
            self.pieces[-1]["slot"] = piece["slot"]

    def triangles(self) -> int:
        return sum(len(face) - 2 for piece in self.pieces for face in piece["faces"])


def right(bone: str) -> str:
    """A left bone's name on the body's right side."""
    return bone[:-2] + "_r" if bone.endswith("_l") else bone


def squared(alpha):
    """The cosine of a squarer round: a trunk is squarer than an ellipse."""
    return math.copysign(abs(math.cos(alpha)) ** 0.6, math.cos(alpha))


def section(m):
    """The trunk's half width, front and back at a height, between the places measured."""
    pec = m["armpit"] + 0.35 * (m["shoulder_top"] - m["armpit"])
    heights = [m["hip"] - 8.0, m["hip"], m["waist"], 0.5 * (m["armpit"] + m["waist"]), m["armpit"] - 4.0, pec, m["shoulder_top"] - 3.0]
    half = [m["hip_half"] * 0.97, m["hip_half"], m["waist_half"], 0.5 * (m["waist_half"] + m["chest_half"]), m["chest_half"], m["chest_half"] * 0.99,
            m["chest_half"] * 0.93]
    front = [m["hip_front"], m["hip_front"], m["waist_front"], m["under_chest_front"], m["chest_front"], m["pec_front"], m["collar_front"]]
    back = [m["hip_back"], m["hip_back"], m["waist_back"], m["under_chest_back"], m["chest_back"], m["pec_back"], m["collar_back"]]
    return lambda z: (np.interp(z, heights, half), np.interp(z, heights, front), np.interp(z, heights, back))


#: the helm's bowl: its rows in degrees down from the top (the filigree band round the brow lies between 60 and 80), the
#: wall's rows below it as shares of its drop, and the beast's horn as (degrees round from the front, degrees down from the top)
DOME, WALL, TURNS = (0.0, 12.0, 24.0, 36.0, 48.0, 60.0, 70.0, 80.0, 90.0), (0.25, 0.5, 0.75, 1.0), 48
HORN_AT = (60.0, 57.0)       # a horn's root on the skull, degrees round from the front and down from the top: at the temple, on the brow band's upper edge, over the rosette
HORN_AT_FITTED = (74.0, 47.0)   # and on a helm that follows its head: higher and further back, out of the skull itself
HORN_TURN = (170.0, -130.0)  # its turn seen from the side, degrees from the back towards the top: from the root up and back, down and forward again
HORN_COIL = (5.6, 8.2)       # the turn's radius at the root and at the point, cm (the middle line): the turn is 17 to 19 cm across its outside
HORN_DRIFT = (3.0, 2.5)      # the turn leans: by its point it has moved this far forward and down, cm
HORN_REACH = 8.0             # how far the turn swings outwards on its way, cm: its outermost point lies 11 to 13 cm from the skull
HORN_TIP = 3.0               # the point stands this far out from the visor, beside the breathing slots
MAIL = 6.0                   # the mail picture's tile, cm
HORN_UNDER = 6.0             # a horn begins this far inside the skull, cm: no open end is seen
HORN_RIBS = 53               # the rings a ram's horn grows, from its collar to its point
HORN_RIB = (1.2, 0.4)        # a ring's width at the root and near the point, cm: they narrow as the horn does
HORN_REAL = 8                # the first rings from the collar are real relief; the narrower ones after them are in the horn's picture alone
EARS = (2.5, 0.6)                   # the ears lie this far behind the head's middle; the wall clears them by this much, cm
HELM_ROOM = (2.0, 1.25, 1.2, 2.0)    # a fitted helm lies this far over the skull, over the jaw at the chin, before the face, behind the nape, cm
CREST = (2.5, 4.0, 1.5, 0.6)        # a fitted helm's comb: its height over the brow and over the crown, its foot's and its top edge's width, cm
BACK_THICK, BACK_SEAM = 0.3, 87.0   # the plates of its back stand this far off each other, cm; the seam at the ears' height lies this far down from the top, degrees
TAIL = (64.0, 54.0)                 # its two tail plates at the nape reach this far round to each side, degrees
VISOR = (76.0, 2.2, 4.0, 0.9)       # a fitted helm's visor: its pivots lie this far round from the front, degrees; it is this tall there; its ridge lies this far before the nose; its point this far over the chin's underside, cm
PIVOT = 0.85                        # a fitted helm's visor swings on two plain round iron heads of this radius, cm: no rosette, no gold
#: A FITTED HELM'S ONE GOLD EDGE lies round the sight: the filigree band over it is this high, cm, and with the gilded bead on the visor's
#: upper edge under the sight 2.4 cm of gold; it reaches this far round from the front to each side, degrees (to the visor's pivots);
#: each of its ends narrows to a point over this length, cm
HELM_GOLD = (1.8, 80.0, 3.0)
BACK_PICTURE, BACK_LINES = (80.0, 13.0), (1.15, 1.5)     # the picture its three back plates share, cm round and up from a plate's lower edge: an etched double line this far over that edge
BREATHS = ((6.6, 3.25), (4, 5, 4, 5, 4), 0.95, 0.21)     # the visor's breath holes, on the wearer's right alone: the field's middle in the visor's net (across, down); holes in each row; from hole to hole and a hole's radius, cm
COLLAR_PICTURE, COLLAR_GOLD = (66.0, 10.0), 1.9          # the standing collar's picture, cm round and down from its upper rim; its ONE gold edge at that rim is this wide with its bead (at most 2.5)
SLOPE_PICTURE, SLOPE_LINES = (110.0, 8.0), (1.0,)        # the picture the collar's two plates on the slope share: one fine etched line this far over a plate's lower edge
IRON_PICTURE = (40.0, 12.0)                              # plain worn iron in the cuff's own dark, for small plates without ornament: the helm's tail, the finger plates
COLLAR_SIDE = 0.6                                # beside the neck its rim has risen by this share of its way up to the nape: under the helm's edge there, not in its wall
COLLAR_ROUND = (4, 6, 0.35)                      # the waves left round its upper rim and round its plates; a plate may lie this far nearer the body than `COLLAR_OVER`, cm
COLLAR_OVER, COLLAR_END = 1.05, (45.0, 7.0)      # the chest piece's collar lies this far over the body; it ends this far down from straight up (and so much more in front), degrees
HORN_THICK, HORN_PICTURE, COMB = (3.25, 2.0, 0.5), 50.0, 4.2      # the horn's radius at its root, halfway and at its point; the length of its picture; the comb's height
HORN_ROOT = HORN_THICK[0]
HORN_SIDES, HORN_STEP = 16, 1.2    # a helm's horn has this many sides, and no two of its rings lie further apart than this, cm: it is round, not a prism
HORN_RELIEF = 0.12                 # a rib stands this far over the horn's skin and its groove lies this far under it, cm
COLLAR = (2.5, 0.45, 0.08)         # the iron collar round a horn's root: its width, its thickness, and its room outside the horn's ribs, cm: the horn fills it
SLEEVE_OVER, MANTLE_OVER = 0.7, 0.9      # how far the mail lies over the skin, cm: the sleeve, and the mantle that lies over the sleeve's upper end
SLEEVE_ENDS = 9.0                  # the sleeve ends a hand's width above the elbow, cm
MAIL_UNDER = 0.5                    # under a plate of the collar the mail lies at least this far under the plate's rings, cm
MANTLE_ROWS, MANTLE_END = 9, 102.0  # the mantle's rows from the neck outwards, and how far down from straight up its last row lies, degrees


class Bowl:
    """The helm's skull as a form: a point for every direction, so that what lies ON it (the horns, the comb) and what is
    drawn on it (the picture) are the same places."""

    def __init__(self, m) -> None:
        self.fitted = "head_zs" in m
        self.horn_at = HORN_AT_FITTED if self.fitted else HORN_AT
        if self.fitted:                     # a head that was measured: the helm follows it and narrows with its jaw
            self.follow(m)
            return
        low, high = np.asarray(m["head_low"], dtype=float), np.asarray(m["head_high"], dtype=float)
        self.wide, self.deep = 0.5 * (high[0] - low[0]) + 2.4, 0.5 * (high[1] - low[1]) + 1.2
        self.tall = float(m.get("helm_tall", 1.0))      # a helm made wider for a larger head is made taller with it: it stays the same helm
        self.centre = np.array((0.0, 0.5 * (low[1] + high[1]) + 1.2, high[2] - 10.3 * self.tall))
        self.rise = 12.6 * self.tall

    def follow(self, m) -> None:
        """The helm of a measured head (`player_set_bodies.head_shape`): the skull lies `HELM_ROOM[0]` cm over the head, the
        wall below the eyes narrows with the jaw to the chin, at the nape it goes in to the neck. The sight lies at the
        eyes' height: the bowl's widest ring (its `centre`) lies so far under them."""
        zs, half, front, back = (np.asarray(m[name], dtype=float) for name in ("head_zs", "head_half", "head_front", "head_back"))
        eye, chin, crown = float(m["head_eye"]), float(m["head_chin"]), float(zs[-1])
        sight = math.cos(math.radians(85.0))                     # the sight is the ring between 80 and 90 degrees down
        level = (eye - sight * (crown + HELM_ROOM[0])) / (1.0 - sight)
        middle = 0.5 * (float(front.min()) + float(back.max())) + EARS[0]      # its widest place lies where the ears are, behind the head's middle
        self.tall, self.rise, self.centre = 1.0, crown + HELM_ROOM[0] - level, np.array((0.0, middle, level))
        jaw = int(np.searchsorted(zs, chin))                     # under the chin the wall keeps the chin's own measures
        more = float(m.get("helm_more", 0.0))                    # room for faces not measured yet: at the cheeks and the chin alone
        wide = half + np.interp(zs, [chin, eye - 4.0], [HELM_ROOM[1] + more, HELM_ROOM[0]])
        if "head_ears" in m:                                     # the ears lie under the wall, not in it
            ears = np.asarray(m["head_ears"], dtype=float)
            ears = np.max([np.roll(ears, turn) for turn in (-2, -1, 0, 1, 2)], axis=0)      # an ear's widest place within a centimetre up and down
            wide = np.where(zs > chin + 4.0, np.maximum(wide, ears + EARS[1]), wide)
        fore = middle - front + np.interp(zs, [level - 3.0, level], [HELM_ROOM[2] + more, HELM_ROOM[0]])
        aft = back - middle + HELM_ROOM[3]
        wide[:jaw], fore[:jaw] = wide[jaw], fore[jaw]
        self.zs, self.walls = zs, (wide, fore, aft)
        self.wide, self.fore, self.aft = (float(np.interp(level, zs, one)) for one in self.walls)
        self.deep = 0.5 * (self.fore + self.aft)
        self.low = (chin - 2.6, chin + 0.5, chin + 1.0)          # the wall's lower edge: under the chin, along the jaw, at the nape
        self.tail = float(m["shoulder_top"]) + 2.0
        face = (zs > chin + 3.0) & (zs < eye - 1.0)             # the nose: the face's foremost place under the eyes
        self.nose = (float(zs[face][np.argmin(front[face])]), float(front[face].min()))
        self.chin = chin

    def reach(self, cos, fore=None, aft=None):
        """How far the bowl reaches from its middle towards the front (cos 1) and the back (cos -1)."""
        if not self.fitted:
            return self.deep + 0.4 * np.maximum(0.0, cos) + 1.6 * np.maximum(0.0, -cos)
        fore, aft = (self.fore if fore is None else fore), (self.aft if aft is None else aft)
        return 0.5 * (fore + aft) + 0.5 * (fore - aft) * cos

    def level(self, theta, z):
        """A fitted helm's wall at a height."""
        wide, fore, aft = (float(np.interp(z, self.zs, one)) for one in self.walls)
        cos = math.cos(theta)
        return np.array((wide * math.sin(theta), self.centre[1] - self.reach(cos, fore, aft) * cos, z))

    def at(self, theta, phi):
        """The bowl at `theta` round from the front (towards the body's left) and `phi` down from the top, both in radians."""
        theta, phi = np.broadcast_arrays(np.asarray(theta, dtype=float), np.asarray(phi, dtype=float))
        cos = np.cos(theta)
        reach = self.reach(cos)
        return self.centre + np.stack((self.wide * np.sin(phi) * np.sin(theta), -reach * np.sin(phi) * cos, self.rise * np.cos(phi)), -1)

    def out(self, theta, phi, small=1e-3):
        """The outward direction there."""
        theta, phi = np.asarray(theta, dtype=float), np.maximum(np.asarray(phi, dtype=float), 0.02)
        away = np.cross(self.at(theta + small, phi) - self.at(theta - small, phi), self.at(theta, phi + small) - self.at(theta, phi - small))
        away = unit(away)
        return away * np.sign((away * (self.at(theta, phi) - self.centre)).sum(-1, keepdims=True))

    def onto(self, points):
        """The bowl's own points under points in space near it, and the outward direction there."""
        off = np.asarray(points, dtype=float) - self.centre
        theta = np.arctan2(off[..., 0] / self.wide, -off[..., 1] / self.deep)
        for _ in range(3):                                   # the bowl reaches further at the brow and at the nape
            reach = self.reach(np.cos(theta))
            theta = np.arctan2(off[..., 0] / self.wide, -off[..., 1] / reach)
        phi = np.arctan2(np.hypot(off[..., 0] / self.wide, off[..., 1] / reach), off[..., 2] / self.rise)
        return self.at(theta, phi), self.out(theta, phi)

    def wall(self, theta, share):
        """The wall below the bowl: `share` of its drop, which is deepest at the nape, where it also flares into a tail."""
        if self.fitted:
            return self.level(theta, self.centre[2] - self.drop(theta) * share)
        cos, back = math.cos(theta), max(0.0, -math.cos(theta))
        reach = self.deep + 0.4 * max(0.0, cos) + 1.6 * back
        flare = 1.0 + (0.03 + 0.42 * back ** 2) * share ** 2
        return self.centre + np.array((self.wide * math.sin(theta) * flare, -reach * cos * flare, -self.drop(theta) * share))

    def drop(self, theta):
        if self.fitted:
            cos = math.cos(theta)
            front, side, back = (self.centre[2] - low for low in self.low)
            return side + (front - side) * max(0.0, cos) ** 2 + (back - side) * max(0.0, -cos) ** 2
        return (8.3 + 1.4 * max(0.0, math.cos(theta)) ** 2 + 4.2 * max(0.0, -math.cos(theta)) ** 2) * self.tall


def horn_radius(share, thick=HORN_THICK):
    """How thick a ram's horn is along its length: thickest at the root, thinner from the first centimetre."""
    return np.interp(np.asarray(share, dtype=float), (0.0, 0.5, 1.0), thick)


def keeled(sides: int):
    """A horn's section, as shares of its radius round it: a rounded triangle with a keel along its outer side."""
    turn = np.linspace(0, 2 * math.pi, sides, endpoint=False) - 1.5 * math.pi
    turn = (turn + math.pi) % (2 * math.pi) - math.pi
    return 0.88 + 0.07 * np.cos(3 * turn) + 0.13 * np.exp(-(turn / 0.4) ** 2)


def three_sided(sides: int):
    """A helm's horn in section: round with three soft sides and no keel, so that no corner runs along it."""
    turn = np.linspace(0, 2 * math.pi, sides, endpoint=False) - 1.5 * math.pi
    return 0.93 + 0.05 * np.cos(3 * turn)


def horn_rings(bowl):
    """Where the left horn's rings lie, as shares of its length, and how each stands to its skin (+1 a rib's crest, -1 a
    groove, between them on the flat way down from the crest, 0 where the ribs are too narrow to be relief and live in
    the picture alone). Besides the ribs' own rings there are as many as keep every step under `HORN_STEP`: a horn that
    turns as tightly as a ram's showed as a prism with fewer."""
    ribs = horn_ribs()
    fine = np.linspace(0.0, 1.0, 240)
    way = horn_line(bowl, fine)[2][1:]                                         # how far along the horn each share lies, cm
    ends = np.concatenate((ribs[1:], [1.0]))
    real = np.arange(len(ribs)) < HORN_REAL
    crest = (ribs + 0.22 * (ends - ribs))[real]
    knots = np.unique(np.concatenate((ribs[real], crest, ends[real][-1:], [1.0])))
    stand = np.where(np.isin(knots, crest), 1.0, np.where(np.isin(knots, ribs[real]), -1.0, 0.0))
    shares = [knots[:1]]
    for a, b in zip(knots, knots[1:], strict=False):
        from_, to = float(np.interp(a, fine, way)), float(np.interp(b, fine, way))
        more = max(1, math.ceil((to - from_) / (HORN_STEP - 0.02)))
        shares.append(np.interp(from_ + (to - from_) * np.arange(1, more + 1) / more, way, fine))      # even along the horn's way, not along its shares
    shares = np.concatenate(shares)
    shares[-1] = 1.0
    return shares, np.interp(shares, knots, stand)


def horn_collar(bowl):
    """The seat of the left horn: ONE plain iron collar round its root, `COLLAR` wide and thick. It follows the horn's
    own line and its own section, its inner side `COLLAR[2]` outside the horn's ribs all the way, so it narrows as the
    horn does and nothing of the horn comes through it; its foot follows the skull and lies a little inside it. Answers
    (its net [sides, 6, 3]: four rows up its outside, its upper edge's inner corner, and one row down its inside; the
    horn's line there)."""
    wide, thick, room = COLLAR
    middle, radius, _ = horn_line(bowl, np.linspace(0.0, 1.0, 201))
    ways = tube(middle, 1.0, HORN_SIDES, first=np.array((1.0, 0.0, 0.0))) - middle[:, None, :]      # the horn's own sides: carried along its whole line, as its skin is
    middle, radius, ways = middle[:46], radius[:46], ways[:46]
    inner = radius[:, None] * three_sided(HORN_SIDES)[None, :] + HORN_RELIEF + room
    outside, inside = middle[:, None, :] + ways * (inner + thick)[..., None], middle[:, None, :] + ways * inner[..., None]
    on, away = bowl.onto(outside)
    over = ((outside - on) * away).sum(-1)                                   # how far each point stands outside the skull
    net = np.zeros((HORN_SIDES, 6, 3))
    for j in range(HORN_SIDES):
        way = np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(outside[:, j], axis=0), axis=1))))
        k = int(np.argmax(over[:, j] > 0.0))
        foot = way[k - 1] + (way[k] - way[k - 1]) * (0.0 - over[k - 1, j]) / (over[k, j] - over[k - 1, j])

        def at(skin, far, j=j, way=way):
            return np.array([np.interp(far, way, skin[:, j, axis]) for axis in range(3)])

        net[j] = [at(outside, foot - 0.4), at(outside, foot + wide / 3), at(outside, foot + 2 * wide / 3), at(outside, foot + wide),
                  at(inside, foot + wide), at(inside, foot + wide - 1.2)]
    return net, middle


def horn_ribs():
    """Where a horn's rings begin, as shares of its length: one pattern from the collar to the point, a little unequal,
    each ring narrower than the one before as the horn is (`HORN_RIB`)."""
    rng = np.random.default_rng(11)
    steps = (1.0 + 0.18 * rng.uniform(-1, 1, HORN_RIBS)) * np.linspace(*HORN_RIB, HORN_RIBS)
    return np.concatenate(([0.0], np.cumsum(steps)[:-1])) / steps.sum()


def horn_line(bowl, shares):
    """The left ram's horn's middle line at shares of its length, and its radius there: it leaves the skull at the temple
    outwards and up, turns back and down and comes forward again beside the visor, its point outwards. The first point lies
    inside the skull, so that no open end is seen. Answers (middle, radius, the way along it from that first point)."""
    share = np.asarray(shares, dtype=float)
    root = bowl.at(*np.radians(bowl.horn_at))
    turn = np.radians(HORN_TURN[0] + (HORN_TURN[1] - HORN_TURN[0]) * share)
    coil = HORN_COIL[0] + (HORN_COIL[1] - HORN_COIL[0]) * share
    back, first = np.array((0.0, 1.0, 0.0)), math.radians(HORN_TURN[0])
    middle_of_turn = root - HORN_COIL[0] * (math.cos(first) * back + math.sin(first) * UP)
    lean = -back * HORN_DRIFT[0] - UP * HORN_DRIFT[1]
    flat = middle_of_turn + coil[:, None] * (np.cos(turn)[:, None] * back + np.sin(turn)[:, None] * UP) + lean * (share ** 2)[:, None]
    last = middle_of_turn + HORN_COIL[1] * (math.cos(math.radians(HORN_TURN[1])) * back + math.sin(math.radians(HORN_TURN[1])) * UP) + lean
    side = bowl.wide * math.sin(math.acos(float(np.clip(-(last[1] - bowl.centre[1]) / bowl.deep, -1.0, 1.0)))) + 1.0      # the visor's side there
    out = HORN_REACH * np.sin(math.pi * share) + (side + HORN_TIP - root[0]) * share
    middle = flat + np.array((1.0, 0.0, 0.0)) * out[:, None]
    middle = np.vstack((middle[0] - unit(middle[1] - middle[0]) * HORN_UNDER, middle))
    radius = np.concatenate(([HORN_THICK[0]], horn_radius(share)))
    return middle, radius, np.concatenate(([0.0], HORN_UNDER + np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(middle[1:], axis=0), axis=1))))))


def horn_outer(bowl, count: int = 240):
    """Where the helm's horn has its outer bend, the side that is knocked and rubbed first: (the way along the horn,
    the place round it as a share of the whole turn, as the horn's picture has it)."""
    line, _, run = horn_line(bowl, np.linspace(0.0, 1.0, count))
    along = unit(np.gradient(line, axis=0))
    beside = np.zeros_like(line)                                      # carried along as `tube` carries its rings
    beside[-1] = unit(np.cross(along[-1], np.array((1.0, 0.0, 0.0))))
    for k in range(len(line) - 2, -1, -1):
        beside[k] = unit(beside[k + 1] - along[k] * float(beside[k + 1] @ along[k]))
    other = np.cross(along, beside)
    outwards = -np.gradient(along, axis=0)                            # away from the middle of the turn
    return run, (np.arctan2((outwards * other).sum(1), (outwards * beside).sum(1)) / (2 * math.pi)) % 1.0


def tube(line, radius, sides, first=None, shape=None):
    """A closed tube along a line in space, its rings carried along without twisting: (rings [count, sides, 3]). `shape`
    are shares of the radius round it (`keeled`); without it the tube is round."""
    line = np.asarray(line, dtype=float)
    along = unit(np.gradient(line, axis=0))
    beside = np.zeros_like(line)
    beside[-1] = unit(np.cross(along[-1], UP if first is None else first))
    for k in range(len(line) - 2, -1, -1):                                    # from the far end back to the root
        beside[k] = unit(beside[k + 1] - along[k] * float(beside[k + 1] @ along[k]))
    other = np.cross(along, beside)
    radius = np.broadcast_to(np.asarray(radius, dtype=float), (len(line),))
    shape = np.ones(sides) if shape is None else shape
    return np.stack([line + (beside * math.cos(a) + other * math.sin(a)) * (radius * share)[:, None]
                     for a, share in zip(np.linspace(0, 2 * math.pi, sides, endpoint=False), shape, strict=True)], 1)


def ring_of_rope(at, out, radius, rope, around=16, sides=6, long=1.0, way=None):
    """A bar laid in a ring flat on a surface, with its places in the cord picture: (corners, faces, uv). With `long`
    and `way` it is an oval, longer that many times along that direction."""
    out = unit(out)
    side = unit(np.cross(out, UP if abs(out[2]) < 0.9 else np.array((1.0, 0.0, 0.0)))) if way is None else unit(way - out * float(np.dot(way, out)))
    other = np.cross(out, side)
    turns = np.linspace(0, 2 * math.pi, around, endpoint=False)
    rings = np.stack([np.stack([at + (side * long * math.cos(a) + other * math.sin(a)) * (radius + rope * math.cos(b)) + out * rope * math.sin(b)
                                for b in np.linspace(0, 2 * math.pi, sides, endpoint=False)]) for a in turns])
    corners, faces = _tube(rings, True)
    whole = max(1, round(2 * math.pi * radius / ROPE[1])) * ROPE[1] / ROPE[0]      # a whole number of the rope's turns round the ring
    uv = np.stack(np.broadcast_arrays((np.arange(around) / around * whole)[:, None], (np.arange(sides) / sides)[None, :]), -1)
    return corners, faces, uv


def rosette(at, out, up, radius=2.25, petals=8):
    """The visor's pivot: a rosette of eight petals round a rivet, 4.5 cm. Its outline is the petals' own, its picture
    (`rosette`) their veins. Answers (corners, faces, places in the picture)."""
    out = unit(out)
    side = unit(np.cross(up, out))
    other = np.cross(out, side)
    count = 4 * petals
    turns = np.linspace(0, 2 * math.pi, count, endpoint=False)
    lobe = 0.82 + 0.18 * np.abs(np.cos(0.5 * petals * turns)) ** 0.6
    shape = ((1.0, 0.0, lobe), (0.62, 0.5, 0.5 + 0.5 * lobe), (0.2, 0.42, 1.0))
    flat = np.vstack([np.stack((np.cos(turns), np.sin(turns)), 1) * (share * shaped * np.ones(count))[:, None] for share, _, shaped in shape] + [np.zeros((1, 2))])
    lift = np.concatenate([np.full(count, high) for _, high, _ in shape] + [[0.85]])
    corners = at + radius * (flat[:, :1] * side + flat[:, 1:] * other) + out * lift[:, None]
    faces = [(r * count + j, r * count + (j + 1) % count, (r + 1) * count + (j + 1) % count, (r + 1) * count + j) for r in range(len(shape) - 1) for j in range(count)]
    last = (len(shape) - 1) * count
    return corners, faces + [(last + j, last + (j + 1) % count, last + count) for j in range(count)], 0.5 + 0.5 * flat


def around(net):
    """A closed net's rows measured round: (each point's way along its own row from the row's first point [n, rows], each
    row's whole length [rows]), cm."""
    steps = np.linalg.norm(np.diff(np.concatenate((net, net[:1]), axis=0), axis=0), axis=2)
    return np.concatenate((np.zeros((1, net.shape[1])), np.cumsum(steps, axis=0)[:-1]), axis=0), steps.sum(axis=0)


def mail_places(net):
    """A closed net of mail's places in the mail picture, as `Set.put` takes them. MAIL IS NEVER STRETCHED: every row is
    measured round by its own length and every strand down by its own, so a ring is as wide as it is high wherever the
    net is wider or narrower. The net's first strand is where the picture joins (laid at the back, or on an arm's inner
    side); the picture is the same to both sides of the strand opposite."""
    way, girth = around(net)
    hang = np.concatenate((np.zeros((net.shape[0], 1)), np.cumsum(np.linalg.norm(np.diff(net, axis=1), axis=2), axis=1)), axis=1)
    return {"uv": np.stack(((way - 0.5 * girth[None, :]) / MAIL, hang / MAIL), -1), "round_": np.broadcast_to(girth[None, :] / MAIL, net.shape[:2])}


def strip_places(net, size, start: float = 0.0, top: bool = False, ring: bool = False, lift: float = 0.0, turned: bool = False) -> dict:
    """A strip of plate's places in a picture of `size` cm (along, high), as `Set.plate` takes them: along the plate by
    the length of its middle row from `start` cm on, across it IN TRUE CENTIMETRES up from its last row (its lower edge),
    or with `top` down from its first row at the picture's top, so that a line drawn at a height in the picture lies
    that far from the plate's edge wherever the plate is taller or shorter. `lift` cm moves it up the picture. A `ring`
    closes on itself: the picture's join lies opposite its first strand (at the back of a ring that begins in front);
    `turned` reads the picture the other way round the ring, so two rings beside each other do not show the same wear."""
    rows = np.concatenate((np.zeros((net.shape[0], 1)), np.cumsum(np.linalg.norm(np.diff(net, axis=1), axis=2), axis=1)), axis=1)
    high = 1.0 - rows / size[1] if top else (rows[:, -1:] - rows + lift) / size[1]
    middle = net[:, net.shape[1] // 2]
    if not ring:
        way = np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(middle, axis=0), axis=1))))
        return {"uv": np.stack(np.broadcast_arrays(((start + way) / size[0])[:, None], high), -1)}
    way, girth = around(middle[:, None, :])
    way = (way[:, 0] - way[len(net) // 2, 0]) % girth[0]
    way = girth[0] - way if turned else way
    return {"uv": np.stack(np.broadcast_arrays(((start + way) / size[0])[:, None], high), -1), "round_": girth[0] / size[0]}


def neck_guard(s: Set, m, bowl) -> None:
    """The first helm's neck: three lames round under the bowl's edge and a hood of mail under them. A helm that follows
    its head has none of it (`nape_tail`): its neck is the chest piece's standing collar (`collar`)."""
    centre = bowl.centre
    # the neck guard: three lames all the way round under the bowl's edge, and under them the mail hood, down over the collar
    # and the backplate's upper edge: no dark hole from behind, no bare neck from the front
    back = math.pi + 2 * math.pi * np.arange(40) / 40                     # from the nape round: there a ring's picture begins and ends
    edge = np.array([bowl.wall(a, 1.0) for a in back])
    flare = unit((edge - centre) * np.array((1.0, 1.0, 0.0)))
    # towards the throat the lames hang lower, so that little mail is seen there: down to `throat` where a body's places
    # name it. A lame's lower half keeps its height (its gilded strip is there); the plain iron above it grows.
    # At the nape the same, down to `nape`: from behind one looks under the lowest lame onto mail in its shadow.
    deepest = float(np.clip(edge[len(edge) // 2, 2] - 7.0 - m["throat"], 2.0, 11.0)) if "throat" in m else 4.5
    behind = float(np.clip(edge[0, 2] - 7.0 - m["nape"], 0.0, 9.0)) if "nape" in m else 0.0
    fall = ((0.5 + 0.5 * np.cos(back)) ** 2 * deepest + (0.5 - 0.5 * np.cos(back)) ** 2 * behind)[:, None] * UP[None, :] / 3.0
    for k, rows_ in enumerate((((-0.4, 1.0), (0.9, -1.6), (2.0, -3.0)), ((1.2, -1.9), (2.4, -3.8), (3.6, -5.0)), ((2.8, -3.9), (4.0, -5.8), (5.2, -7.0)))):
        lame = np.stack([edge + flare * off + UP * drop - fall * (k if j == 0 else k + 1) for j, (off, drop) in enumerate(rows_)], 1)      # all the way round: under the visor too
        arc, girth = around(lame[:, 1:2])
        s.plate(f"neck lame {k + 1}", "head", lame, centre - UP * 6.0, wrap=True, rolled=("high",), gilt=True, picture="lame", round_=girth[0] / LAME[0],
                uv=np.stack(np.broadcast_arrays((arc[:, 0] / LAME[0] + 0.37 * k)[:, None], np.array((1.0, 0.45, 0.0))[None, :]), -1))
    hood = np.zeros((32, 4, 3))
    low_middle = 0.5 * (m["neck_low_front"] + m["neck_low_back"])
    for i in range(32):
        a = math.pi + 2 * math.pi * i / 32
        front = 0.5 + 0.5 * math.cos(a)
        rim = bowl.wall(a, 1.0)
        deep = (low_middle - m["neck_low_front"] if math.cos(a) > 0 else m["neck_low_back"] - low_middle) + 4.4
        low = np.array(((m["neck_low_half"] + 4.4) * math.sin(a), low_middle - deep * math.cos(a), m["shoulder_top"] + 0.5 - 5.0 * front))      # in front it hangs over the breastplate's neck: no bare neck
        hood[i, 0] = centre + (rim - centre) * np.array((0.93, 0.93, 1.0)) + UP * 1.2
        hood[i, 1] = centre + (rim - centre) * np.array((0.95, 0.95, 1.0)) - UP * 0.8
        hood[i, 2] = hood[i, 1] * 0.45 + low * 0.55 + unit((low - centre) * np.array((1.0, 1.0, 0.0))) * 0.5      # it hangs with a little belly
        hood[i, 3] = low
    s.put("mail hood", "mail", "head", *grid(hood, True), inside=centre - UP * 8.0, picture="mail", **mail_places(hood))


def fitted_visor(bowl):
    """The visor of a helm that follows its head, as an armet's: from the sight it comes forward to a ridge before the
    nose and goes back to a point at the chin; its lower edge runs from each pivot down along the jaw to that point, it
    is not a straight cut. Under it lie the helm's own cheeks. Answers its net [25, 6, 3]."""
    reach, arm, ridge, over = math.radians(VISOR[0]), VISOR[1], VISOR[2], VISOR[3]
    centre, (nose, front) = bowl.centre, bowl.nose
    point = bowl.low[0] + over
    peak = bowl.level(0.0, nose)[1] - (front - ridge) - 0.95        # the ridge stands this far off the wall under it
    visor = np.zeros((25, 6, 3))
    for i, a in enumerate(np.linspace(-reach, reach, 25)):
        side = abs(a) / reach
        top = centre[2] + 0.3 + 1.3 * side ** 3
        low = point + (top - arm - point) * side ** 1.35
        at_nose = float(np.clip((top - nose) / (top - low), 0.22, 0.6))
        for j, share in enumerate((0.0, 0.5 * at_nose, at_nose, at_nose + (1.0 - at_nose) / 3.0, at_nose + (1.0 - at_nose) * 2.0 / 3.0, 1.0)):
            z = top + (low - top) * share
            foot = bowl.level(a, z)
            away = unit((foot - centre) * np.array((1.0, 1.0, 0.0)))
            rise = share / at_nose if share < at_nose else (1.0 - share) / (1.0 - at_nose)
            snout = peak * rise ** 0.85 * (0.6 * math.exp(-(a / 0.5) ** 2) + 0.4 * math.exp(-(a / 0.2) ** 2))
            visor[i, j] = foot + away * (0.95 + snout)
    return visor


def nape_tail(s: Set, bowl) -> None:
    """A fitted helm's tail: two narrow plates that follow the neck from the wall's lower edge at the nape and stop above
    the shoulders. Nothing hangs out over the back."""
    foot, end = bowl.low[2], bowl.tail
    for k in range(2):
        turns = math.pi + np.radians(np.linspace(-TAIL[k], TAIL[k], 9))
        net = np.zeros((len(turns), 3, 3))
        for i, a in enumerate(turns):
            ends = end + (foot - end) * 0.8 * (abs(a - math.pi) / math.radians(TAIL[0])) ** 2          # its lower edge is round: it rises to the sides
            heights = foot - (foot - ends) * np.array(((0.0, 0.3, 0.56), (0.48, 0.78, 1.0))[k]) + (0.7 if k == 0 else 0.0)
            for j, z in enumerate(heights):
                at = bowl.level(a, z)
                net[i, j] = at + unit((at - bowl.centre) * np.array((1.0, 1.0, 0.0))) * (0.8 + 0.7 * k + (0.2 if k == 1 and j == 2 else 0.0))      # off the nape: a heavy man's is thicker than the head's the helm was made on (0.3 and 0.05 until 2026-12-31: his skin stood 1.4 cm through)
        s.plate(f"helm tail {k + 1}", "head", net, bowl.centre - UP * 8.0, rolled=("high",), picture="iron", **strip_places(net, IRON_PICTURE, 20.0 * k))


def first_comb(s: Set, bowl) -> None:
    centre = bowl.centre
    # the comb: a blade from the brow over the top to the nape, and the roped edge on it
    stations = np.linspace(-1.0, 1.0, 25)
    blade, cord = np.zeros((5, len(stations), 3)), []
    for k, q in enumerate(stations):
        theta_, phi_ = (0.0 if q < 0 else math.pi), math.radians(60.0) * abs(q)
        foot_, away = bowl.at(theta_, phi_), bowl.out(theta_, max(phi_, 0.02))
        if abs(q) < 1e-9:
            away = UP
        tall_ = COMB * bowl.tall * (1.0 - abs(q) ** 3.5) ** 0.5
        for n, (beside, lift) in enumerate(((-0.95, -0.4), (-0.42, 0.55 * tall_), (0.0, tall_), (0.42, 0.55 * tall_), (0.95, -0.4))):
            blade[n, k] = foot_ + away * lift + np.array((beside, 0.0, 0.0))
        cord.append((foot_ + away * (tall_ + 0.15), away))
    line = np.array([place for place, _ in cord])
    ring = np.stack([line + np.array([away for _, away in cord]) * 0.5 * math.cos(a) + np.array((0.5 * math.sin(a), 0.0, 0.0)) for a in np.linspace(0, 2 * math.pi, 6, endpoint=False)], 1)
    along_ = np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))))
    blade = blade * np.array((bowl.tall, 1.0, 1.0))                        # a larger helm's comb is as much thicker as it is taller
    s.plate("helm comb", "head", blade, centre, picture="comb", marks={"wide": float(along_[-1]), "tall": COMB * bowl.tall},
            uv=np.stack(np.broadcast_arrays(np.zeros((5, 1)) + (along_ / along_[-1])[None, :], np.array((0.0, 0.55, 1.0, 0.55, 0.0))[:, None]), -1))
    s.put("helm comb cord", "gilt", "head", *_tube(ring, False), picture="cord",
          uv=np.stack(np.broadcast_arrays((along_ / 12.0)[:, None], (np.arange(6) / 6.0)[None, :]), -1))


def fitted_comb(s: Set, bowl) -> None:
    """A fitted helm's comb, as a real helm's: it begins just over the brow edge of the sight, runs over the crown and
    down to the nape, `CREST[0]` high over the brow, `CREST[1]` over the crown, and runs out to nothing at the nape. Its
    foot is `CREST[2]` wide and grows out of the bowl in a hollow curve; its top edge is `CREST[3]` wide and rolled."""
    feet = [(bowl.at(0.0, math.radians(phi)), UP if phi < 1.0 else bowl.out(0.0, math.radians(phi))) for phi in np.linspace(72.0, 0.0, 9)]
    feet += [(bowl.at(math.pi, math.radians(phi)), bowl.out(math.pi, math.radians(phi))) for phi in np.linspace(0.0, 90.0, 11)[1:]]
    for share in np.linspace(0.0, 0.75, 7)[1:]:
        foot = bowl.wall(math.pi, share)
        feet.append((foot, unit((foot - bowl.centre) * np.array((1.0, 1.0, 0.0)))))
    line = np.array([foot for foot, _ in feet])
    along = np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))))
    high = np.interp(along, [along[0], along[1], along[8], along[12], along[-1]], [0.25, CREST[0], CREST[1], CREST[1], 0.0])
    blade = np.zeros((8, len(feet), 3))
    for k, ((foot, away), tall) in enumerate(zip(feet, high, strict=True)):
        for n, (side, share) in enumerate(((-1, 0.0), (-1, 0.15), (-1, 0.45), (-1, 1.0), (1, 1.0), (1, 0.45), (1, 0.15), (1, 0.0))):
            wide = 0.5 * CREST[3] + 0.5 * (CREST[2] - CREST[3]) * (1.0 - share) ** 2.5          # the hollow curve from the foot up
            blade[n, k] = foot + away * (share * tall if share else -0.3) + np.array((side * wide, 0.0, 0.0))
    s.plate("helm comb", "head", blade, bowl.centre, picture="comb", marks={"wide": float(along[-1]), "tall": CREST[1]},
            uv=np.stack(np.broadcast_arrays(np.zeros((8, 1)) + (along / along[-1])[None, :], np.array((0.0, 0.15, 0.45, 1.0, 1.0, 0.45, 0.15, 0.0))[:, None]), -1))
    thick = 0.5 * CREST[3] * np.minimum(1.0, high / 1.0)                                         # the rolled top edge: one line, thinner where the comb runs out
    top = line + np.array([away for _, away in feet]) * (high + 0.1)[:, None]
    ring = np.stack([top + np.array([away for _, away in feet]) * (thick * math.cos(a))[:, None] + np.array((1.0, 0.0, 0.0)) * (thick * math.sin(a))[:, None]
                     for a in np.linspace(0, 2 * math.pi, 6, endpoint=False)], 1)
    s.put("helm comb cord", "gilt", "head", *_tube(ring, False), picture="bead",       # the comb's one gold: its ridge, a plain rolled edge
          uv=np.stack(np.broadcast_arrays((along / 12.0)[:, None], (np.arange(6) / 6.0)[None, :]), -1))


def back_plates(s: Set, bowl) -> None:
    """The back of a fitted helm is made of three plates that lie over each other from the crown's middle down to the
    neck: each lower edge follows the skull's curve, stands `BACK_THICK` off the plate under it and is rolled. The second
    one's lower edge is the seam that runs from one hinge of the visor round the back to the other, at the ears' height.
    No gold: an etched double line follows each lower edge (`BACK_LINES`, in the picture `helm_back` they share)."""
    def across(reach, count):
        return math.pi + np.radians(np.linspace(-reach, reach, count))

    def crown(theta, share):
        phi = math.radians(14.0 + 38.0 * share)
        return bowl.at(theta, phi), bowl.out(theta, phi)

    def skull(theta, share):
        beside = min(1.0, max(0.0, (abs(math.degrees(theta) - 180.0) - 55.0) / 47.0))
        first = 49.0 + 23.0 * beside * beside * (3.0 - 2.0 * beside)                # beside the horns' seats it begins lower
        phi = math.radians(first + (BACK_SEAM - first) * share)
        return bowl.at(theta, phi), bowl.out(theta, phi)

    def nape(theta, share):
        if share == 0.0:                                 # its upper edge lies under the seam, on the skull
            return bowl.at(theta, math.radians(BACK_SEAM - 4.0)), bowl.out(theta, math.radians(BACK_SEAM - 4.0))
        foot = bowl.wall(theta, 0.02 + 0.88 * share)
        return foot, unit((foot - bowl.centre) * np.array((1.0, 1.0, 0.0)))

    # their corners lie on the bowl's own lines round (every 7.5 degrees), so that no facet of the bowl comes through a plate
    for (name, where, turns), start in zip((("helm back plate 1", crown, across(67.5, 19)), ("helm back plate 2", skull, across(97.5, 27)),
                                            ("helm back plate 3", nape, across(67.5, 19))), (0.0, 15.0, 54.0), strict=True):
        net = np.zeros((len(turns), 3, 3))
        for i, theta in enumerate(turns):
            ends = min(1.0, min(i, len(turns) - 1 - i) / 2.0)                        # at its two ends a plate runs into the bowl
            for j, share in enumerate((0.0, 0.5, 1.0)):
                foot, away = where(theta, share)
                net[i, j] = foot + away * ((0.14, 0.26, 0.1 + BACK_THICK)[j] * ends - 0.06 * (1.0 - ends))
        s.plate(name, "head", net, bowl.centre, rolled=("high",), picture="helm_back", **strip_places(net, BACK_PICTURE, start))


def helm(s: Set, m) -> None:
    """The helm: a bowl with a filigree band round the brow, a high comb with a roped gilded edge from front to back, the
    beast's two horns in high relief, each growing out of a rope collar on the brow band and lying along the skull to the
    nape, a visor of its own on two round pivots with a sight above it, and a tail over the nape. Its pictures: `helm`
    (bowl and wall), `visor`, `horn`, `cord`, `comb`.

    A HELM THAT FOLLOWS ITS HEAD HAS ONE GOLD EDGE, round the sight (`HELM_GOLD`): the filigree band and the roped bead
    over it and a plain gilded bead on the visor's upper edge under it. Its comb is gilded along its ridge alone, the
    horns stay the beast's. Its lower edge, the visor's other edges and pivots, the back plates and the tail are iron."""
    bowl = Bowl(m)
    centre = bowl.centre
    rows = len(DOME) + len(WALL)
    points = np.zeros((TURNS, rows, 3))
    for i in range(TURNS):
        theta = 2 * math.pi * i / TURNS
        for j, phi in enumerate(DOME):
            points[i, j] = bowl.at(theta, math.radians(phi))
        for k, share in enumerate(WALL):
            points[i, len(DOME) + k] = bowl.wall(theta, share)
    # the picture: its width is the bowl's girth at the brow, its height the mean way down from the top; the front is its middle
    girth = float(np.linalg.norm(np.diff(np.vstack((points[:, 8], points[:1, 8])), axis=0), axis=1).sum())
    down = np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(points, axis=1), axis=2).mean(axis=0))))
    tall = float(down[-1])
    uv = np.stack(np.broadcast_arrays((np.arange(TURNS)[:, None] / TURNS + 0.5), (1.0 - down / tall)[None, :]), -1)
    marks = {"wide": girth, "tall": tall, "rows": tall - down, "brow": (float(tall - down[7]), float(tall - down[5]))}
    sight = {(i % TURNS, 7) for i in range(-6, 6) if i not in (-1, 0)}      # the sight: a slit over the visor, a bar left at the nose
    s.plate("helm", "head", points, centre, wrap=True, holes=sight, rolled=("high",), gilt=not bowl.fitted, picture="helm", uv=uv, marks=marks)
    turns = np.radians(np.linspace(-64, 64, 29))                           # the bead over the sight: it ends under the visor's two pivots
    brow = np.array([bowl.at(a, math.radians(80.0)) for a in turns])
    corners, faces, places = bead(brow, [bowl.out(a, math.radians(80.0)) for a in turns], [bowl.at(a, math.radians(75.0)) for a in turns], False, True)
    s.put("helm brow moulding", "gilt", "head", corners, faces, picture="cord", uv=places)
    # behind the sight is only deep shadow: a black lining a little inside the bowl
    lining = np.array([[centre + (bowl.at(a, math.radians(phi)) - centre) * 0.9 for phi in (74.0, 96.0)] for a in np.radians(np.linspace(-56, 56, 9))])
    s.put("helm lining", "shadow", "head", *grid(lining))

    if bowl.fitted:
        nape_tail(s, bowl)
    else:
        neck_guard(s, m, bowl)

    # the visor: a plate of its own over the face, drawn out to a blunt point; its rear edge runs up to the pivot in a curve
    shares = (0.0, 0.14, 0.36, 0.6, 0.84, 1.0)
    visor = np.zeros((25, len(shares), 3))
    if bowl.fitted:
        visor = fitted_visor(bowl)
    for j, share_ in enumerate(() if bowl.fitted else shares):
        reach = math.radians(48.0 + 18.0 * (1.0 - share_) ** 2.4)             # the rear edge leaves the pivot and swings forward in a curve
        for i, a in enumerate(np.linspace(-reach, reach, 25)):
            top, low = centre[2] + 0.3 + 1.3 * (abs(a) / math.radians(66.0)) ** 3, centre[2] - bowl.drop(a) - 0.9
            z = top + (low - top) * share_
            foot_ = bowl.wall(a, max(0.0, (centre[2] - z) / bowl.drop(a)))
            away = unit((foot_ - centre) * np.array((1.0, 1.0, 0.0)))
            snout = 3.0 * math.exp(-(a / 0.42) ** 2) * math.sin(math.pi * min(1.0, share_ * 1.05)) ** 0.7 + 0.5 * math.exp(-(a / 0.16) ** 2)
            visor[i, j] = np.array((foot_[0], foot_[1], z)) + away * (0.95 + snout)       # it stands off the bowl: a dark gap behind its edge
    across = np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(visor, axis=0), axis=2).mean(axis=1))))
    high = np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(visor, axis=1), axis=2).mean(axis=0))))
    v_uv = np.stack(np.broadcast_arrays((across / across[-1])[:, None], (1.0 - high / high[-1])[None, :]), -1)
    if bowl.fitted:                                                        # a quiet visor: iron edges, the breath holes in its picture
        out_v = s.plate("helm visor", "head", visor, centre, rolled=("first", "last", "high"), picture="visor", uv=v_uv,
                        marks={"wide": float(across[-1]), "tall": float(high[-1]), "net": visor, "across": across, "down": high})
        corners, faces, places = bead(visor[:, 0], out_v[:, 0], visor[:, 1], False)      # the helm's gold edge, under the sight
        s.put("helm visor rolled edge low", "gilt", "head", corners, faces, picture="bead", uv=places)
        for i in (0, 24):                                                  # the pivots it swings on: a plain round iron head each
            s.put("helm visor pivot", "rivet", "head", *rivet(visor[i, 0] * 0.4 + visor[i, 1] * 0.6 + out_v[i, 1] * 0.1, out_v[i, 1], PIVOT))
    else:
        out_v = s.plate("helm visor", "head", visor, centre, rolled=("low", "first", "last", "high"), rope=("high",), gilt=True, picture="visor", uv=v_uv,
                        marks={"wide": float(across[-1]), "tall": float(high[-1])})
        for i in (0, 24):                                                  # the pivots the visor swings on: a rosette of eight petals each
            corners, faces, places = rosette(visor[i, 0] * 0.4 + visor[i, 1] * 0.6 + out_v[i, 1] * 0.3, out_v[i, 1], UP)
            s.put("helm visor pivot", "gilt", "head", corners, faces, picture="rosette", uv=places)

    if bowl.fitted:
        fitted_comb(s, bowl)
        back_plates(s, bowl)
    else:
        first_comb(s, bowl)

    # the beast's horns: a ram's, at the sides, round all the way from the root. Each ring it has grown is real relief:
    # a groove, then steeply up to its crest and flatly down to the next groove
    since = len(s.pieces)
    sides = HORN_SIDES
    shares, stand = horn_rings(bowl)
    middle, radius, run = horn_line(bowl, shares)
    relief = np.minimum(HORN_RELIEF, 0.2 * radius)
    radius = radius + np.concatenate(([0.0], stand * relief[1:]))
    rings = tube(middle, radius, sides, first=np.array((1.0, 0.0, 0.0)), shape=three_sided(sides))
    corners, faces = _tube(rings, False)
    corners = np.vstack((corners, middle[-1] + unit(middle[-1] - middle[-2]) * 0.6))        # closed in a blunt point
    faces += [((len(middle) - 1) * sides + j, (len(middle) - 1) * sides + (j + 1) % sides, len(middle) * sides) for j in range(sides)]
    places = np.stack(np.broadcast_arrays((run / HORN_PICTURE)[:, None], (np.arange(sides) / sides)[None, :]), -1).reshape(-1, 2)
    s.put("helm horn left", "gilt", "head", corners, faces, picture="horn", uv=np.vstack((places, [[run[-1] / HORN_PICTURE, 0.5]])))
    # its seat: one plain iron collar round the root, with a rope bead of iron at its upper edge
    collar, line = horn_collar(bowl)
    s.put("helm horn left seat", "rim", "head", *grid(collar, True), inside=line[len(line) // 2])
    corners, faces, places = bead(collar[:, 3], collar[:, 3] - collar[:, 4], collar[:, 2], True, True)
    s.put("helm horn left seat bead", "rim", "head", corners, faces, picture="cord_iron", uv=places)
    s.mirrored(since)


def rounded(knots, values, soft=7.0, steps=9):
    """A line through knots with its corners rounded: the mean of the straight line over `soft` degrees to each side."""
    return lambda degrees: float(np.mean(np.interp(np.abs(degrees + np.linspace(-soft, soft, steps)), knots, values)))


def trunk_net(m, front: bool, across: int, rows: int, top):
    """One half of the cuirass as a net [across, rows, 3]: from the body's right side round to its left, waist to the edge `top`."""
    sec = section(m)
    waist, armpit = m["waist"], m["armpit"]
    pec = armpit + 0.35 * (m["shoulder_top"] - armpit)

    def over(z):
        """How far the plate stands off the body: close at the waist, so the waist is seen, and roomy over the chest."""
        return float(np.interp(z, [waist - 1.0, waist + 7.0, armpit - 4.0], [1.7, 2.3, 2.9]))

    points = np.zeros((across, rows, 3))
    for i, alpha in enumerate(np.linspace(-math.radians(100 if front else 96), math.radians(100 if front else 96), across)):
        high = top(math.degrees(alpha))
        for j in range(rows):
            z = waist - 1.0 + (high - waist + 1.0) * j / (rows - 1)
            wide, y_front, y_back = sec(z)
            middle = 0.5 * (y_front + y_back)
            share = min(1.0, max(0.0, (z - waist) / (pec - waist)))
            swell = 2.7 * math.sin(math.pi * share ** 1.36)          # deepest at the lower third of the breast, none at the waist
            forward = max(0.0, math.cos(alpha))
            if m.get("woman") and front:                             # a woman's: ONE bulge, higher and rounder, never two cups
                swell, forward = WOMAN[0] * math.sin(math.pi * min(1.0, share) ** WOMAN[1]) ** 1.25, forward ** WOMAN[2]
            if front:
                keel = 0.55 * max(0.0, 1.0 - abs(math.degrees(alpha)) / 9.0)      # the middle ridge, a real fold in the plate
                y = middle - (middle - y_front + over(z) + 0.3 + swell * forward + 0.9 * forward ** 6 + keel) * squared(alpha)
            else:                                                    # the backplate's armhole stands off the shoulder's back: a flared edge
                flare = FLARE * min(1.0, max(0.0, (abs(math.degrees(alpha)) - 46.0) / 14.0)) * min(1.0, max(0.0, (z - armpit + 12.0) / 7.0))
                y = middle + (y_back - middle + over(z) + flare + 0.4 * swell * forward) * squared(alpha)
            points[i, j] = ((wide + over(z) + (0.3 if front else flare)) * math.sin(alpha), y, z)
    return points


def trunk_inside(m):
    return np.array((0.0, 0.5 * (m["chest_front"] + m["chest_back"]), 0.5 * (m["waist"] + m["armpit"])))


FLARE = 1.6                  # how far the backplate's armhole edge stands further off than the plate does, cm
WOMAN = (3.0, 1.8, 1.1)      # a woman's breastplate: how far its one bulge stands out, cm; how high it lies (2.1: at seven tenths of the way
                             # from the waist to the collar bone, a man's at six tenths); how quickly it falls away to the sides
#: the breastplate's net: 49 across (the middle ridge is column 24), 16 up; the backplate's
BREAST, BACK = (49, 16), (33, 12)


#: the plates `forged` makes from a master: the trunk's from the body the set was first made on, the hand's from the first hand with a skeleton
HAND_FORGED = ("gauntlet left hand plate", *(f"gauntlet left finger {number + 1} plate {bone + 1}" for number in range(4) for bone in range(3)),
               "gauntlet left thumb plate 1", "gauntlet left thumb plate 2")
FORGED = ("breastplate", "backplate", "fauld lame 1", "fauld lame 2", "fauld lame 3", "gauntlet left cuff", *HAND_FORGED)
LOW_FORGED = ("cuisse left", "knee left", "knee left lame", "sabaton left shin", "sabaton left foot")      # the legs' plates (`player_armour_low`)
HAND_OVER, FINGER_OVER = 0.5, 0.4       # how far the hand's plates lie over the skin of a body whose hand is measured, cm
FINGER_WRAP, FINGER_OUTER = 78.0, 104.0 # a finger's plate goes this far round from the middle of the finger's back, degrees; on the hand's outer side this far
FINGER_ROOT = 0.6                       # at the knuckle a finger's first plate goes this share as far round
ROOM_SHARE = 0.4                        # and of the room beside a finger a plate takes this share at most: two plates never meet


def over(room, most: float):
    return np.maximum(0.04, np.minimum(most, ROOM_SHARE * room))


def hand_net(m):
    """The plate over the back of a measured hand [15, 6, 3]: it lies `HAND_OVER` over the skin from the wrist to the knuckles."""
    def made(m):
        wrist, along, back = m["hand_axis"]
        beside, net = np.cross(along, back), np.zeros((15, 6, 3))
        for j, t in enumerate(m["hand_stations"]):
            for i, beta in enumerate(player_body.HAND_TURNS):
                net[i, j] = wrist + along * t + (back * math.cos(beta) + beside * math.sin(beta)) * (m["hand_reach"][j, i] + over(m["hand_room"][j, i], HAND_OVER))
        return net
    return forged(m, "gauntlet left hand plate", made, "hand_master")


def finger_net(m, number: int, bone: int):
    """One of a measured finger's three plates [turns, 4, 3]: it lies on its own bone of the finger, `FINGER_OVER` over
    the skin, its lower edge lifted over the next plate and rounded. IT IS AS WIDE AS THE FINGER: it goes round the
    finger's back to `FINGER_WRAP` degrees on each side, and ON THE HAND'S TWO OUTER FINGERS ROUND THE OUTER SIDE AS
    WELL (`FINGER_OUTER`): a hanging hand is seen from its first finger's side, and a plate on the back alone was a
    narrow strip there and read as a bare finger bone. Between two fingers there is no room for more, and the first
    plate of a finger does not go round: there the finger's side is the hand's own edge. Each plate begins where its
    finger was measured, just beyond the joint: begun on the joint, the knuckle stood through it. A FINGER'S FIRST
    PLATE BEGINS NARROW (`FINGER_ROOT` of its width): at the knuckle the finger has not left the hand yet, and a
    plate as wide as the finger stood in the web between two fingers there."""
    def made(m):
        (a, b), back = m["finger_axis"][number, bone], m["finger_back"][number, bone]
        outer = 0.0 if number in (1, 2) or bone == 0 else float(np.sign((a - m["finger_axis"][1 if number == 0 else 2, bone, 0]) @ np.cross(unit(b - a), back)))      # the side no finger lies on
        offs = m.get("finger_centre")
        return digit_net(a, b, back, m["finger_reach"][number, bone], m["finger_room"][number, bone], None if offs is None else offs[number, bone], outer, bone == 0)
    return forged(m, f"gauntlet left finger {number + 1} plate {bone + 1}", made, "hand_master")


def digit_net(a, b, back, reaches, rooms, offs, outer: float, root: bool):
    """A plate on one bone of a finger or of the thumb, from a to b [turns, 4, 3]: `reaches` and `rooms` are the skin and
    the room over it at four places along the bone, round it (`player_body.FINGER_TURNS`); `offs` is where the digit's
    middle lies beside those places; `outer` is the side it goes further round on (the sign of that side, or 0)."""
    way = unit(b - a)
    long, beside = float(np.linalg.norm(b - a)), np.cross(way, back)
    degrees = np.degrees(player_body.FINGER_TURNS)
    turns = [i for i, turn in enumerate(degrees) if abs(turn) <= FINGER_WRAP + 1e-6 or (turn * outer > 0 and abs(turn) <= FINGER_OUTER + 1e-6)]
    net = np.zeros((len(turns), 4, 3))
    for j, (t, lift) in enumerate(((0.1, 0.0), (0.5 * long, 0.0), (long - 0.15, 0.12), (long + 0.15, 0.2))):
        for i, turn in enumerate(turns):
            beta = player_body.FINGER_TURNS[turn] * (FINGER_ROOT if root and j == 0 else 1.0)
            here = t + (0.45 * math.cos(beta) ** 2 if j == 3 else 0.0)
            reach, free = (float(np.interp(beta, player_body.FINGER_TURNS, values[j])) for values in (reaches, rooms))
            room = over(free, FINGER_OVER + lift + (0.09 if abs(beta) < 1e-6 else 0.0))       # a low ridge along its middle
            middle = a + way * here + (0.0 if offs is None else offs[j])
            net[i, j] = middle + (back * math.cos(beta) + beside * math.sin(beta)) * (reach + room)
    return net


def thumb_net(m, bone: int):
    """One of the thumb's two plates, on its two free bones as the fingers' lie on theirs: round the thumb's back to
    `FINGER_WRAP` degrees, and further round the side that looks away from the first finger. The plate on its first
    free bone begins narrow, as a finger's first plate does: there the thumb has not left the hand."""
    def made(m):
        (a, b), back = m["thumb_axis"][bone], m["thumb_back"][bone]
        outer = float(np.sign((a - m["finger_axis"][0, 0, 0]) @ np.cross(unit(b - a), back)))
        return digit_net(a, b, back, m["thumb_reach"][bone], m["thumb_room"][bone], m["thumb_centre"][bone], outer, bone == 0)
    return forged(m, f"gauntlet left thumb plate {bone + 1}", made, "hand_master")


def can_grow(name: str) -> bool:
    """Whether the smith may enlarge this piece for a body the skin comes through (`m["forge"]`)."""
    name = name.replace("right", "left")
    return name in FORGED or name in LOW_FORGED or name == "collar plate 1" or (name.startswith("pauldron") and " lame " in name)


def forged(m, name: str, net_of, master: str = "master"):
    """A plate for the body whose places are `m`. Places that name a master (`m["master"]`: the places of the body the
    set was first made on) get THE MASTER'S OWN PLATE, moved, turned and scaled to where this body's places would put
    it, its three directions differing by `gear_fit.SPREAD` at most: a plate is forged larger or smaller, never bent
    round another body. `m["forge"]` may name what the smith then gave it so that no skin comes through: {name: (how
    much larger, moved by x, y, z)}. Places without a master get the plate as its own numbers make it."""
    if master not in m:           # made to this body's own measure; what the smith gave it (`forge`) still holds
        made = net_of(m)
        if name not in m.get("forge", {}):
            return made
        grow, *moved = m["forge"][name]
        middle = made.reshape(-1, 3).mean(axis=0)
        return middle + (made - middle) * grow + np.asarray(moved, dtype=float)
    wanted = net_of(dict(m, woman=False))       # where this body's places put a plate: her breast is in them already
    made = gear_fit.scaled_copy(net_of(dict(m[master], woman=m.get("woman", False))), wanted)[0]
    grow, *moved = m.get("forge", {}).get(name, (1.0, 0.0, 0.0, 0.0))
    middle = made.mean(axis=0)
    return (middle + (made - middle) * grow + np.asarray(moved, dtype=float)).reshape(wanted.shape)


def breast_net(m):
    """The breastplate: its neck and arm openings are one rounded line, so a border can run along it."""
    def made(m):
        collar, armpit = m["shoulder_top"] - 3.0, m["armpit"]
        top = rounded([0, 22, 38, 52, 76, 100], [collar - 3.5, collar - 2.2, collar + 1.0, collar - 2.0, armpit - 4.5, armpit - 7.0])
        return trunk_net(m, True, *BREAST, top)
    return forged(m, "breastplate", made)


def back_net(m):
    def made(m):
        collar, armpit = m["shoulder_top"] - 3.0, m["armpit"]
        knots, values = [0, 25, 40, 55, 78, 96], [collar + 0.5, collar + 1.0, collar + 1.5, collar - 1.5, armpit - 4.0, armpit - 8.5]
        return trunk_net(m, False, *BACK, lambda degrees: float(np.interp(abs(degrees), knots, values)))
    return forged(m, "backplate", made)


def fauld_net(m, k: int):
    """One lame of the fauld, a ring [40, 3, 3] below the waist: each a little wider than the one above."""
    def made(m):
        sec, waist, ring = section(m), m["waist"], np.zeros((40, 3, 3))
        for i in range(40):
            alpha = 2 * math.pi * i / 40
            for j, z in enumerate((waist - 1.0 - 4.4 * (k + 1), waist - 3.0 - 4.4 * k, waist + 0.4 - 4.4 * k)):
                wide, y_front, y_back = sec(z)
                middle = 0.5 * (y_front + y_back)
                grow = 1.5 + 0.8 * k + (1.0, 0.45, 0.0)[j]
                deep = (middle - y_front if math.cos(alpha) > 0 else y_back - middle) + grow
                ring[i, j] = ((wide + grow) * math.sin(alpha), middle - deep * squared(alpha), z)
        return ring
    return forged(m, f"fauld lame {k + 1}", made)


def cuirass(s: Set, m) -> None:
    inside = trunk_inside(m)
    breast = breast_net(m)
    back = back_net(m)
    across = np.abs(np.degrees(np.linspace(-math.radians(100), math.radians(100), BREAST[0])))       # each column's turn from the front
    behind = np.abs(np.degrees(np.linspace(-math.radians(96), math.radians(96), BACK[0])))
    out_b = s.plate("breastplate", CHEST_BONE, breast, inside, rolled=("high",), rope=("high",), rivets=[(6, 1), (42, 1)], gilt=True,
                    rims={"neck": (np.where(across < 30)[0], np.full((across < 30).sum(), BREAST[1] - 1)),
                          "armhole": (np.where(across > 60)[0], np.full((across > 60).sum(), BREAST[1] - 1))})
    out_k = s.plate("backplate", CHEST_BONE, back, inside, rolled=("high",), rivets=[(4, 1), (28, 1)], gilt=True,
                    rims={"neck": (np.where(behind < 30)[0], np.full((behind < 30).sum(), BACK[1] - 1)),
                          "armhole": (np.where(behind > 62)[0], np.full((behind > 62).sum(), BACK[1] - 1))})
    for side, i_b, i_k in (("left", 35, 9), ("right", 13, 23)):       # over the shoulder, and at the waist: straps that hold the halves
        a, b = breast[i_b, -1], back[i_k, -1]
        arc = [a + (b - a) * t + UP * (1.6 * math.sin(math.pi * t) + 0.5) for t in np.linspace(0.0, 1.0, 11)]
        # the strap comes out from BEHIND the plate's edge, so neither it nor its buckle lies on the gold border
        arc = np.array([a - UP * 1.8 - out_b[i_b, -1] * 0.5, a - out_b[i_b, -1] * 0.45, *arc[1:-1], b - out_k[i_k, -1] * 0.45, b - UP * 1.8 - out_k[i_k, -1] * 0.5])
        over = unit(np.tile(UP, (len(arc), 1)) + unit(arc - inside) * 0.4)
        s.put(f"shoulder strap {side}", "strap", CHEST_BONE, *strap(arc, over, start=-4.6)[:2], picture="strap", uv=strap(arc, over, start=-4.6)[2])
        s.put(f"shoulder buckle {side}", "gilt", CHEST_BONE, *buckle(arc[4] + over[4] * 0.3, over[4], arc[5] - arc[3]))
        e_b, e_k = (48, 0) if side == "left" else (0, 32)
        a, b = breast[e_b - (4 if side == "left" else -4), 3], back[e_k + (3 if side == "left" else -3), 2]
        mid = 0.5 * (a + b) + unit(0.5 * (a + b) - inside) * np.array((0.8, 0.0, 0.0))
        line = np.array([a, 0.5 * (a + mid) + unit(mid - inside) * 0.3, mid, 0.5 * (b + mid) + unit(mid - inside) * 0.3, b])
        flat = unit((line - inside) * np.array((1.0, 1.0, 0.0)))
        s.put(f"side strap {side}", "strap", CHEST_BONE, *strap(line, flat, start=-1.0)[:2], picture="strap", uv=strap(line, flat, start=-1.0)[2])
        s.put(f"side buckle {side}", "gilt", CHEST_BONE, *buckle(a + out_b[e_b, 3] * 0.45 + unit(b - a) * 1.6, out_b[e_b, 3], unit(b - a)))      # flat on the side
    for k in range(3):                                               # the fauld: three lames below the waist
        s.plate(f"fauld lame {k + 1}", FAULD_BONES[k], fauld_net(m, k), inside - (0, 0, 20), wrap=True, rolled=("low",) if k == 2 else (),
                rivets=[(i, 1) for i in (3, 17, 23, 37)], gilt=True, rims={"waist": (np.arange(40), np.full(40, 2))} if k == 0 else None)


def collar(s: Set, m) -> None:
    """The neck belongs to the chest piece: a standing plate close round the neck, from three centimetres under the chin
    (`collar_reach`: where a rim stands clear of the neck there, `player_set_bodies.neck_shape`) down to the neck's base, and two
    plates that follow the slope of neck and shoulders as the mail under them does (`mantle_reach`) and end UNDER the
    breastplate's and the backplate's neck edges: a gorget is worn under the cuirass. ONE GOLD EDGE IN ALL, at the
    standing plate's upper rim: a roped bead and under it a narrow gilt strip in its picture, `COLLAR_GOLD` cm together.
    The two plates on the slope bear one fine etched line each and no gold."""
    if "collar_reach" not in m or "mantle_reach" not in m:
        return
    axis, rings, heights = (np.asarray(m[name], dtype=float) for name in ("collar_axis", "collar_reach", "collar_heights"))
    at = axis[0]
    pivot, turns = player_body.mantle_pivot(m), rings.shape[1]
    slope = np.zeros((turns, 5, 3))
    far, leans = collar_slope(m)
    for i in range(turns):
        a = 2 * math.pi * i / turns
        for j in range(5):
            lean = leans[i, j]
            slope[i, j] = pivot + np.array((math.sin(a) * math.sin(lean), -math.cos(a) * math.sin(lean), math.cos(lean))) * far[i, j]
    rings = np.array([broad_waves(ring, COLLAR_ROUND[0], 0.25) for ring in rings])
    top = np.zeros((turns, 3))                                        # its upper rim: three centimetres under the chin, higher beside and behind the neck
    for i, a in enumerate(2 * math.pi * np.arange(turns) / turns):
        z = heights[0] + (heights[-1] - heights[0]) * (COLLAR_SIDE * (1.0 - math.cos(a) ** 2) if math.cos(a) > 0 else COLLAR_SIDE + (1.0 - COLLAR_SIDE) * math.cos(a) ** 2)
        middle = np.array([np.interp(z, heights, axis[:, n]) for n in range(3)])
        top[i] = middle + np.array((math.sin(a), -math.cos(a), 0.0)) * float(np.interp(z, heights, rings[:, i]))
    off = unit(slope - pivot)                                         # away from the body, on the slope
    foot = slope[:, 0] + (slope[:, 1] - slope[:, 0]) * 0.45 + off[:, 0] * 0.5                 # its foot lies over the plate below
    stand = np.stack((top, 0.45 * top + 0.55 * slope[:, 0] + off[:, 0] * 0.1, foot), 1)
    def worked(net):          # what the smith gave the standing plate holds for all three: they stay one collar
        if "collar plate 1" not in m.get("forge", {}):
            return net
        grow, *moved = m["forge"]["collar plate 1"]
        middle = stand.reshape(-1, 3).mean(axis=0)
        return middle + (net - middle) * grow + np.asarray(moved, dtype=float)

    s.plate("collar plate 1", CHEST_BONE, worked(stand), at - UP * 12.0, wrap=True, rolled=("low",), rope=("low",), gilt=True, rims={"collar": (np.arange(turns), np.zeros(turns, int))},
            picture="collar", **strip_places(stand, COLLAR_PICTURE, top=True, ring=True))
    # the second plate begins at the neck's base UNDER the standing plate. Begun a fifth of the way up the neck, it came
    # out through the standing plate over that plate's foot: a ragged line across the throat
    second = np.stack((slope[:, 0] - off[:, 0] * 0.25, slope[:, 1] + off[:, 1] * 0.2, slope[:, 2] + (slope[:, 3] - slope[:, 2]) * 0.4 + off[:, 2] * 0.45), 1)
    third = np.stack((slope[:, 2] - off[:, 2] * 0.15, slope[:, 3], slope[:, 4]), 1)      # each plate's upper edge lies under the plate above
    # THE ARMING COLLAR: a padded edge of dark wool stands out of the plate and lies against the neck, so that no skin shows between iron and throat
    edge, every = worked(stand)[:, 0], slice(None, None, 2)
    inward = -unit((edge - edge.mean(axis=0)) * (1.0, 1.0, 0.0))
    lining = np.stack([edge + inward * far + UP * up for up, far in ((-1.6, 0.35), (0.1, 0.4), (0.9, 0.75), (0.75, 1.5))], 1)[every]
    s.put("collar lining", "hose", CHEST_BONE, *grid(lining, True), inside=edge.mean(axis=0))
    s.plate("collar plate 2", CHEST_BONE, worked(second), pivot, wrap=True, picture="collar_low", **strip_places(second, SLOPE_PICTURE, ring=True))
    s.plate("collar plate 3", CHEST_BONE, worked(third), pivot, wrap=True, picture="collar_low", **strip_places(third, SLOPE_PICTURE, ring=True, turned=True))


def collar_slope(m):
    """The collar's five rings down the slope of neck and shoulders, from the neck's base, as (how far each lies from the
    mantle's pivot [round, 5], how far down from straight up it leans, radians): `COLLAR_OVER` over the body, smoothed
    round the neck. The first strand lies in front."""
    rings = np.asarray(m["collar_reach"], dtype=float)
    reach, falls = np.asarray(m["mantle_reach"], dtype=float), player_body.MANTLE_FALLS
    pivot, turns = player_body.mantle_pivot(m), rings.shape[1]
    rise = m["shoulder_top"] + 2.5 - pivot[2]
    far, leans = np.zeros((turns, 5)), np.zeros((turns, 5))
    for i in range(turns):
        a = 2 * math.pi * i / turns                                   # from the front, towards the body's left
        deep = (pivot[1] - m["neck_low_front"] if math.cos(a) > 0 else m["neck_low_back"] - pivot[1]) + 1.5
        neck = 1.0 / math.hypot(math.sin(a) / (m["neck_low_half"] + 1.5), math.cos(a) / deep)
        start = math.degrees(math.atan2(neck, rise))
        end = COLLAR_END[0] + COLLAR_END[1] * max(0.0, math.cos(a)) ** 2
        mine = reach[(i + turns // 2) % turns]                        # the mail's first strand lies at the back
        known = np.isfinite(mine)
        for j, share in enumerate((0.0, 0.3, 0.55, 0.78, 1.0)):
            leans[i, j] = math.radians(start + (end - start) * share)
            far[i, j] = float(np.interp(math.degrees(leans[i, j]), falls[known], mine[known])) + COLLAR_OVER
    for j in range(5):                                                # a plate is smooth: it does not follow every sinew and bone under it
        far[:, j], leans[:, j] = broad_waves(far[:, j], COLLAR_ROUND[1], COLLAR_ROUND[2]), broad_waves(leans[:, j], COLLAR_ROUND[1], 0.0, False)
    return far, leans


def broad_waves(values, most, under, clear=True):
    """A ring of values with only its `most` broadest waves left; with `clear`, moved out until it lies nowhere more than
    `under` inside the ring it was."""
    waves = np.fft.rfft(np.asarray(values, dtype=float))
    waves[most + 1:] = 0.0
    smooth = np.fft.irfft(waves, len(values))
    return smooth + max(0.0, float((values - smooth).max()) - under) if clear else smooth


def tent(x):
    return max(0.0, 1.0 - abs(x))


CUP = 13.5            # the radius of the left shoulder's cup, cm: round in both directions
CUP_ARM, CUP_FITS = 14.1, (0.88, 1.06)      # the arm the cup was made for (its radius and 8 cm), and how far the cup follows another arm
HEAD = 23.0           # the beast's face on the left shoulder as `crests.beast` makes it without horns, cm: its ring is 9 cm; with its horns it spans 22
HEAD_OUT = 50.0       # mm the face stands out of the cup: the highest relief of the set
HEAD_LOOKS = (45.0, 30.0)                                # where it looks: degrees up, degrees to the front
#: a horn of the head, in cm on the head's own plane (beside its middle, above it) and how far it stands free of the cup
HEAD_HORN = ((1.2, 4.4, 0.2), (2.7, 5.9, 2.4), (4.6, 6.9, 3.2), (6.4, 7.5, 3.4), (7.8, 8.3, 3.5), (8.5, 9.3, 3.6), (8.7, 10.2, 3.6))      # it begins under the brow
HEAD_HORN_THICK = (1.6, 1.0, 0.3)                            # its radius at the root and at the point
LAME_RIM, LAME_PITCH, LAME_TUCK, LAME_RIVET = (-10.0, 190.0), 1.3, 2.5, 3      # a shoulder lame: from where to where it follows the cup's rim, degrees round the cup (90 is the arm's outer side); how far each shows below the one above, cm; how far its ends go in under the cup; its rivets stand this many strands from its ends
LAME = (60.0, 4.6)    # the picture all shoulder lames share: its length round the arm and a lame's height, cm


class Cup:
    """A shoulder's cup as a form: part of a ball over the joint, so its picture and what stands on it know the same
    places. A point is named by (x, y), cm from the crown as the picture has them: x to the front, y outwards and down."""

    def __init__(self, m, size: float = 1.0) -> None:
        joint = np.asarray(m["shoulder"], dtype=float)
        least = size * (CUP_FITS[0] if "bones" in m else 1.0)      # the smallest cup a body of the game's gets: what stands on a cup stays within it
        if "bones" in m:                # on a body of the game's: the cup is forged for the arm it sits on, a little smaller or larger as a whole
            size = size * float(np.clip((m["arm_thick"] + 8.0) / CUP_ARM, *CUP_FITS))
        self.radius = CUP * size
        self.least = CUP * least
        # its highest point 3.5 cm above the line of the neck's base, its outer edge 8 cm outside the upper arm
        self.centre = np.array((joint[0] + m["arm_thick"] + 8.0 - self.radius, joint[1], m["shoulder_top"] + 3.5 - self.radius))
        self.axis = unit(np.array((0.55, 0.0, 0.83)))                    # the crown looks up and outwards
        self.fore = np.array((0.0, -1.0, 0.0))
        self.down = np.cross(self.axis, self.fore)
        self.half = self.radius * math.radians(80.0)                     # the picture is a square of twice this

    def edge(self, turn):
        """How far the cup reaches from its crown, as an angle: 44 degrees towards the neck, 70 outwards, 78 as the
        round wings in front and behind."""
        return np.radians(57.0 + 13.0 * np.sin(turn) + 21.0 * np.cos(turn) ** 2)

    def way(self, x, y):
        far = np.maximum(np.hypot(x, y), 1e-9)
        angle = far / self.radius
        return (self.axis * np.cos(angle)[..., None] + (self.fore * (x / far)[..., None] + self.down * (y / far)[..., None]) * np.sin(angle)[..., None])

    def at(self, x, y):
        x, y = np.broadcast_arrays(np.asarray(x, dtype=float), np.asarray(y, dtype=float))
        return self.centre + self.radius * self.way(x, y)

    def place(self, points):
        """The picture's (x, y) of points in space, read along the line from the ball's middle."""
        off = unit(np.asarray(points, dtype=float) - self.centre)
        angle = np.arccos(np.clip(off @ self.axis, -1.0, 1.0))
        x, y = off @ self.fore, off @ self.down
        far = np.maximum(np.hypot(x, y), 1e-9)
        return np.stack((x / far * angle * self.radius, y / far * angle * self.radius), -1)

    def net(self, count: int = 17):
        """The cup as a net [count, count, 3] with a round outline: a square laid on a disc. (points, their (x, y))."""
        a, b = np.meshgrid(np.linspace(-1, 1, count), np.linspace(-1, 1, count), indexing="ij")
        dx, dy = a * np.sqrt(1 - b * b / 2), b * np.sqrt(1 - a * a / 2)
        turn = np.arctan2(dy, dx)
        far = np.hypot(dx, dy) * self.edge(turn) * self.radius
        x, y = far * np.cos(turn), far * np.sin(turn)
        return self.at(x, y), np.stack((x, y), -1)

    def head(self):
        """Where the beast's head sits and looks: (its middle on the cup, the way it looks, its right, its up)."""
        up, front = (math.radians(d) for d in HEAD_LOOKS)
        looks = np.array((math.cos(up) * math.cos(front), -math.cos(up) * math.sin(front), math.sin(up)))
        top = unit(UP - looks * looks[2])
        return self.centre + self.radius * looks, looks, np.cross(top, looks), top

    def under(self, beside, above):
        """The cup's point under a point of the head's plane, along the way the head looks (a seal pressed on)."""
        _, looks, side, top = self.head()
        off = np.asarray(beside)[..., None] * side + np.asarray(above)[..., None] * top
        deep = np.sqrt(np.clip(self.radius ** 2 - (off * off).sum(-1), 0.0, None))
        return self.centre + self.radius * unit(off + looks * deep[..., None])       # past the ball's rim: the rim itself


def lame_net(m, size: float, k: int):
    """One of the three lames under a shoulder's cup [25, 3, 3], the first is k = 0. IT FOLLOWS THE CUP'S RIM round the
    outer half of the arm (`LAME_RIM`: 200 degrees of the rim), parallel to it: its lower edge lies `LAME_PITCH` cm
    further down the arm than the edge above it, all the way. Its upper edge lies 2 cm under the cup or the lame above.
    Its two ends are rounded and go in under the cup (`LAME_TUCK`). On the arm's outer side the three lie close over
    the mail, each a quarter centimetre inside the one above: a dark gap.

    Until 2026-12-30 they were rings square to the arm that ended at the middle of the upper arm, where a cup of 13.5
    cm ends as well: 2 mm of each showed, and their cut ends stood out in front and behind like broken pieces."""
    cup, joint = Cup(m, size), np.asarray(m["shoulder"], dtype=float)
    along = unit(m.get("upper_along", m["arm_along"]))
    turns = np.radians(np.linspace(*LAME_RIM, 25))
    rim = cup.at(cup.radius * cup.edge(turns) * np.cos(turns), cup.radius * cup.edge(turns) * np.sin(turns)) - joint
    down = rim @ along                                        # the rim's place down the arm, and how far it stands off the arm's line
    out = rim - down[:, None] * along
    far = np.linalg.norm(out, axis=1)
    out = out / far[:, None]
    end = np.abs(np.degrees(turns) - 90.0) / (0.5 * (LAME_RIM[1] - LAME_RIM[0]))      # 0 on the arm's outer side, 1 at the lame's two ends
    round_ = np.maximum(0.12, np.sqrt(np.clip(1.0 - (np.clip(end - 0.72, 0.0, None) / 0.28) ** 2, 0.0, 1.0)))      # a rounded end: the lower edge comes up to the upper one
    high, lame = LAME_PITCH * k - 2.0, np.zeros((len(turns), 3, 3))
    for j, (drop, wider) in enumerate(((high, -0.35), (LAME_PITCH * (k + 0.5), 0.0), (LAME_PITCH * (k + 1.0), 0.05))):
        t = down + high + (drop - high) * round_
        r = far + 0.2 - LAME_TUCK * end ** 2 - (0.25 + 0.65 * end) * k + wider
        lame[:, j] = joint + along * t[:, None] + out * r[:, None]
    return lame


def pauldron(s: Set, m, size: float, show: bool) -> None:
    """A shoulder, made on the left: a round cup over the joint with a roped bead round its edge; three lames under it
    that follow its rim round the outer half of the arm (`lame_net`); towards the neck an upright guard that curves outwards. With `show` it is the set's
    show piece: the beast's head on its crown (its face is made with the picture, `set_ornament.shoulder`) with two
    real horns that stand free of the cup. Its bones: the cup, what stands on it and the first lame move with the
    shoulder's helper bone (`SHOULDER_BONE`), the second and third lame with the upper arm, the neck guard with the
    collar bone. The mail sleeve under it is the chest piece's (`sleeve`)."""
    cup = Cup(m, size)
    name = "pauldron left" if show else "pauldron left small"        # the small one is laid over to the right
    net, flat = cup.net()
    out = unit(net - cup.centre)
    s.plate(name, SHOULDER_BONE, net, cup.centre, picture="shoulder_left" if show else "shoulder_right",
            uv=(flat + cup.half) / (2 * cup.half), marks={"wide": 2 * cup.half, "tall": 2 * cup.half, "size": size}, out=out)
    i, j = border(*net.shape[:2])                           # the rope round its rim: on the edge all the way, and it closes
    corners, faces, places = bead(net[i, j], out[i, j], cup.at(0.9 * flat[i, j, 0], 0.9 * flat[i, j, 1]), True, True)
    s.put(f"{name} rolled edge all", "gilt", SHOULDER_BONE, corners, faces, picture="cord", uv=places)
    # the lames: each follows the cup's rim round the outer half of the arm; on another body each is the first body's lame, forged
    for k in range(3):
        lame = forged(m, f"{name} lame {k + 1}", lambda m, k=k: lame_net(m, size, k))
        arc = np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(lame[:, 1], axis=0), axis=1))))
        uv = np.stack(np.broadcast_arrays((arc / LAME[0] + 0.23 * k)[:, None], np.array((1.0, 0.45, 0.0))[None, :]), -1).copy()      # its gilded strip along the whole lower edge
        s.plate(f"{name} lame {k + 1}", SHOULDER_BONE if k == 0 else "upperarm_l", lame, cup.centre - cup.axis * 6.0, rivets=[(LAME_RIVET, 1), (len(lame) - 1 - LAME_RIVET, 1)],
                picture="lame", uv=uv)
    # the neck guard: it stands on the cup towards the neck, 5.5 cm, and its top curves outwards
    span = np.radians(np.linspace(-140.0, -40.0, 13))
    stand = np.zeros((len(span), 4, 3))
    for n, turn in enumerate(span):
        far = cup.radius * (cup.edge(turn) - math.radians(7.0))
        foot = cup.at(far * math.cos(turn), far * math.sin(turn))
        tall = 5.5 * size * (1.0 - 0.5 * ((n - 6) / 6.0) ** 2)
        for j, share in enumerate((0.0, 0.4, 0.75, 1.0)):
            stand[n, j] = foot + UP * tall * share + np.array((1.0, 0.0, 0.0)) * (1.5 * share ** 2.5 - 0.5 * share)
    far = np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(stand[:, 3], axis=0), axis=1))))
    s.plate(f"{name} neck guard", "clavicle_l", stand, cup.centre + np.array((-30.0, 0.0, 10.0)), rolled=("all",), gilt=True, picture="lame",
            uv=np.stack(np.broadcast_arrays((far / LAME[0] + 0.61)[:, None], np.array((1.0, 0.6, 0.25, 0.0))[None, :]), -1))      # the lame's gilded strip along its top
    if show:                                                # the head's two horns: round, ribbed, free of the cup
        _, looks, side, top = cup.head()
        for which, sign in (("left", 1.0), ("right", -1.0)):
            knots, count, sides = np.array(HEAD_HORN), 14, 10
            share = np.linspace(0.0, 1.0, count)
            beside, above, free = (np.interp(share, np.linspace(0, 1, len(knots)), knots[:, k]) for k in range(3))
            foot = cup.under(sign * beside, above)
            middle = foot + unit(foot - cup.centre) * free[:, None]
            rings = tube(middle, horn_radius(share, HEAD_HORN_THICK), sides, first=looks, shape=keeled(sides))
            corners, faces = _tube(rings, False)
            corners = np.vstack((corners, middle[-1] + unit(middle[-1] - middle[-2]) * 0.5))
            faces += [((count - 1) * sides + j, (count - 1) * sides + (j + 1) % sides, count * sides) for j in range(sides)]
            run = np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(middle, axis=0), axis=1))))
            places = np.stack(np.broadcast_arrays((2.0 * run / HORN_PICTURE)[:, None], (np.arange(sides) / sides)[None, :]), -1).reshape(-1, 2)
            s.put(f"{name} head horn {which}", "gilt", SHOULDER_BONE, corners, faces, picture="horn", uv=np.vstack((places, [[2.0 * run[-1] / HORN_PICTURE, 0.5]])))



def with_mail(m) -> dict:
    """A body's places with those the mail lies on (`player_body.landmarks` reads them: `sleeve_reach`, `mantle_reach`).
    Places that lack them, as the trial's do, get a plain round arm and a plain round of shoulders: for trying only."""
    if "sleeve_reach" in m and "mantle_reach" in m:
        return m
    m = dict(m)
    m["sleeve_reach"] = np.full((len(player_body.SLEEVE_SHARES), player_body.SLEEVE_TURNS), float(m["upper_arm_thick"]))
    m["mantle_reach"] = np.full((player_body.MANTLE_TURNS, len(player_body.MANTLE_FALLS)), float(m["shoulder_top"] - m["armpit"]) + 2.0)
    return m


def sleeve_net(m):
    """The left sleeve of mail as a net [round, 6 down, 3]: all the way round the upper arm, `SLEEVE_OVER` outside it
    wherever the arm is thicker or thinner (`sleeve_reach` is the arm itself, read off the body), from under the shoulder's
    plates to a hand's width above the elbow. Towards the trunk it begins where the arm comes free of it. Its first
    strand lies on the arm's inner side: there the mail's picture joins. Answers (the net, the arm's line, its length)."""
    joint, elbow = np.asarray(m["shoulder"], dtype=float), np.asarray(m["elbow"], dtype=float)
    along, away, fore = player_body.arm_frame(joint, elbow)
    long = float(np.linalg.norm(elbow - joint))
    reach, shares, turns = np.asarray(m["sleeve_reach"], dtype=float), player_body.SLEEVE_SHARES, player_body.SLEEVE_TURNS
    end = 1.0 - SLEEVE_ENDS / long
    net = np.zeros((turns, 6, 3))
    for i in range(turns):
        column = (i + turns // 2) % turns                                  # the first strand on the inner side
        beta = 2 * math.pi * column / turns
        known = np.isfinite(reach[:, column])
        shut = np.where(~known & (shares < end))[0]                        # above here the arm is one with the trunk in this direction
        start = max(0.22, shares[min(shut.max() + 1, len(shares) - 1)] + 0.02) if len(shut) else 0.22
        for j in range(6):
            share = start + (end - start) * j / 5.0
            far = float(np.interp(share, shares[known], reach[known, column])) + SLEEVE_OVER
            net[i, j] = joint + along * share * long + (away * math.cos(beta) + fore * math.sin(beta)) * far
    return net, along, long


def sleeve(s: Set, m) -> None:
    """The mail sleeve of the left arm, and its hem of tooled leather. IT BELONGS TO THE CHEST PIECE: without shoulder
    plates the arm is not bare, and the mantle lies over its upper end. It moves with the upper arm; its uppermost ring
    lies under the shoulder's cup and takes that plate's bone (`held`)."""
    net, along, long = sleeve_net(m)
    joint = np.asarray(m["shoulder"], dtype=float)
    s.put("mail sleeve left", "mail", "upperarm_l", *grid(net, True), inside=joint + along * 0.5 * long, picture="mail", **mail_places(net),
          held={SHOULDER_BONE: np.arange(net.shape[0]) * net.shape[1]})
    low = net[:, 5]
    off = low - joint
    out = unit(off - along * (off @ along)[:, None])
    hem = np.stack((low + out * 0.25, low + along * 1.8 + out * 0.25), 1)
    way, girth = around(hem[:, :1])
    s.put("mail sleeve left hem", "strap", "upperarm_l", *grid(hem, True), inside=joint + along * long, picture="belt", round_=girth[0] / 24.0,
          uv=np.stack(np.broadcast_arrays((way[:, 0] / 24.0)[:, None], np.array((0.0, 0.45))[None, :]), -1))


def mantle_net(m):
    """The mantle of mail as a net [round, rows outwards, 3]: from the neck's base under the hood out over both
    shoulders to under their plates, and down the breast and the back to under the breastplate and the backplate,
    `MANTLE_OVER` over the body wherever it lies (`mantle_reach` is the body itself, read off it). Over the shoulders
    it ends under their cups, where the sleeves have begun. Its first strand lies in the middle of the back.
    UNDER THE COLLAR'S PLATES THE MAIL IS PRESSED FLAT (`MAIL_UNDER` under them): a plate is smooth and the mail follows
    every bone, and over the ends of the collar bones two points of mail stood out through the lowest plate."""
    reach, falls = np.asarray(m["mantle_reach"], dtype=float), player_body.MANTLE_FALLS
    pivot, ways_at = player_body.mantle_pivot(m), 2 * math.pi / player_body.MANTLE_TURNS
    rise = m["shoulder_top"] + 2.5 - pivot[2]
    net = np.zeros((player_body.MANTLE_TURNS, MANTLE_ROWS, 3))
    plates = collar_slope(m) if "collar_reach" in m else None
    for i in range(player_body.MANTLE_TURNS):
        a = math.pi + ways_at * i
        deep = (pivot[1] - m["neck_low_front"] if math.cos(a) > 0 else m["neck_low_back"] - pivot[1]) + 1.5
        neck = 1.0 / math.hypot(math.sin(a) / (m["neck_low_half"] + 1.5), math.cos(a) / deep)
        start = math.degrees(math.atan2(neck, rise))
        known = np.isfinite(reach[i])
        for j in range(MANTLE_ROWS):
            fall = start + (MANTLE_END - 22.0 * math.sin(a) ** 4 - start) * j / (MANTLE_ROWS - 1.0)
            far = float(np.interp(fall, falls[known], reach[i, known])) + MANTLE_OVER
            lean = math.radians(fall)
            if plates is not None:
                over, leans = (ring[(i + player_body.MANTLE_TURNS // 2) % player_body.MANTLE_TURNS] for ring in plates)      # the collar's first strand lies in front
                if lean <= leans[-1] + math.radians(2.0):
                    far = min(far, float(np.interp(lean, leans, over)) - MAIL_UNDER)
            net[i, j] = pivot + np.array((math.sin(a) * math.sin(lean), -math.cos(a) * math.sin(lean), math.cos(lean))) * far
    return net


def mantle(s: Set, m) -> None:
    net = mantle_net(m)
    s.put("mail mantle", "mail", SKIN, *grid(net, True), inside=player_body.mantle_pivot(m), picture="mail", **mail_places(net))


def gauntlet(s: Set, m) -> None:
    """The left hand: a flared cuff with a point and a gilded border, a plate over the back of the hand with the beast's
    head and a gilded ridge at the knuckles, three small plates on each finger and two on the thumb, which move with it. The glove of leather under it is the hand's own skin, laid over it."""
    wrist, along, back = m["wrist"], unit(m.get("hand_along", m["arm_along"])), unit(m["hand_back"])
    back = unit(back - along * (back @ along))
    beside = np.cross(along, back)
    fore = unit(m.get("fore_along", m["arm_along"]))                       # the cuff lies on the forearm, the plates on the hand
    fore_back = unit(back - fore * (back @ fore))
    fore_beside = np.cross(fore, fore_back)
    hand = float(np.linalg.norm(m["finger_tip"] - wrist))
    thin, stout = max(m["wrist_thick"] + 1.4, m.get("wrist_far", 0.0) + 0.8), m["fore_arm_thick"] + 3.4      # a wrist is wider than it is thick: clear of its widest

    def made(m):
        back = unit(m["hand_back"])
        fore = unit(m.get("fore_along", m["arm_along"]))
        back = unit(back - fore * (back @ fore))
        beside, cuff = np.cross(fore, back), np.zeros((24, 7, 3))
        thin, stout = max(m["wrist_thick"] + 1.4, m.get("wrist_far", 0.0) + 0.8), m["fore_arm_thick"] + 3.4
        for i in range(24):
            beta = 2 * math.pi * i / 24
            start = -13.0 - 3.4 * max(0.0, math.cos(beta)) ** 3
            for j in range(7):
                t = start + (-0.4 - start) * j / 6
                r = thin + (stout - thin) * (min(1.0, -t / 13.0)) ** 1.7
                cuff[i, j] = m["wrist"] + fore * t + (back * math.cos(beta) + beside * math.sin(beta)) * r
        return cuff
    cuff = forged(m, "gauntlet left cuff", made)
    turn = (np.arange(24) / 24.0 + 0.5) % 1.0                              # the cuff picture's seam lies on the palm's side
    s.plate("gauntlet left cuff", "lowerarm_l", cuff, wrist - fore * 6.0, wrap=True, rolled=("low",), rivets=[(6, 5), (18, 5), (0, 2)], gilt=True,
            rims={"wrist": (np.arange(24), np.full(24, 6))},
            picture="cuff", uv=np.stack(np.broadcast_arrays(turn[:, None], (np.arange(7) / 6.0)[None, :]), -1), marks={"wide": 2 * math.pi * stout, "tall": 13.0})
    knuckle = 0.47 * hand
    half_wide = m["wrist_thick"] * 1.55 + 0.9
    plate = np.zeros((15, 6, 3))
    for j, t in enumerate(np.linspace(-1.2, knuckle, 6)):
        wide = half_wide * (1.0 + 0.28 * max(0.0, t) / knuckle)
        deep = m["wrist_thick"] * 0.78 + 1.0
        for i, beta in enumerate(np.linspace(-math.radians(98), math.radians(98), 15)):
            plate[i, j] = wrist + along * t + back * deep * math.cos(beta) + beside * wide * math.sin(beta)
    if "hand_reach" in m:                                                  # a hand that is measured: the plate lies on it
        plate = hand_net(m)
    inside = wrist + along * 4.0 - back * 1.0
    x = np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(plate, axis=1), axis=2).mean(axis=0))))
    y = np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(plate, axis=0), axis=2).mean(axis=1))))
    flat_x, flat_y = np.broadcast_arrays(x[None, :], y[:, None])
    marks = {"wide": float(x[-1]), "tall": float(y[-1]), "net": plate, "out": normals(plate, False, inside), "x": flat_x, "y": flat_y}
    s.plate("gauntlet left hand plate", "hand_l", plate, inside, rolled=("all",), rivets=[(1, 1), (13, 1)], gilt=True, picture="hand",
            uv=np.stack((flat_x / x[-1], flat_y / y[-1]), -1), marks=marks)       # a gilded bead round it: at the knuckles it is their ridge
    # the fingers: three plates each, lying ON the finger as the body has it (`finger_backs`), each lapping over the next
    backs, places, (low, high) = m["finger_backs"], m["finger_at"], m["finger_span"]
    lane = (high - low) / 4.0
    for number in range(4):
        if "finger_reach" in m:                                            # measured fingers: each plate on its own bone of its finger
            for joint_ in range(3):
                lame = finger_net(m, number, joint_)
                s.plate(f"gauntlet left finger {number + 1} plate {joint_ + 1}", f"{player_body.FINGERS[number]}_0{joint_ + 1}_l", lame,
                        lame.mean(axis=(0, 1)) - m["finger_back"][number, joint_] * 2.0, picture="iron",      # the cuff's own dark iron
                        **strip_places(lame, IRON_PICTURE, 3.3 * (3 * number + joint_), lift=6.0))
            continue
        known = np.isfinite(backs[number])
        if known.sum() < 4:
            continue
        ends = np.linspace(places[known][0] - 0.3, places[known][-1] + 0.2, 4)
        for joint_ in range(3):
            lame = np.zeros((7, 4, 3))
            turns = np.linspace(-math.radians(105), math.radians(105), 7)
            for j, (t, grow, lift) in enumerate(((ends[joint_] - 0.25, 0.95, 0.0), (0.5 * (ends[joint_] + ends[joint_ + 1]), 1.0, 0.0),
                                                 (ends[joint_ + 1] - 0.15, 1.04, 0.12), (ends[joint_ + 1] + 0.2, 1.06, 0.2))):
                r = (0.5 * lane - 0.05) * (1.0 - 0.05 * joint_) * grow                  # its lower edge stands over the next plate: a dark gap
                for i, beta in enumerate(turns):
                    here = t + (0.45 * math.cos(beta) ** 2 if j == 3 else 0.0)          # that edge is rounded: longest over the finger's middle
                    middle = wrist + along * here + beside * (low + lane * (number + 0.5)) + back * (float(np.interp(here, places[known], backs[number][known])) - r + 0.3 + lift)
                    lame[i, j] = middle + (back * math.cos(beta) + beside * math.sin(beta)) * (r + (0.09 if i == 3 else 0.0))      # a low ridge along its middle
            s.plate(f"gauntlet left finger {number + 1} plate {joint_ + 1}", "hand_l", lame, lame[3, 1] - back * 2.0)
    if "thumb_reach" in m:                                                 # a measured thumb: two plates on its back, like the fingers'
        for bone in range(2):
            lame = thumb_net(m, bone)
            s.plate(f"gauntlet left thumb plate {bone + 1}", f"thumb_0{bone + 2}_l", lame, lame.mean(axis=(0, 1)) - m["thumb_back"][bone] * 2.0, picture="iron",
                    **strip_places(lame, IRON_PICTURE, 3.3 * (12 + bone), lift=6.0))
    line = np.array([wrist - fore * 1.5 + (fore_back * math.cos(b) + fore_beside * math.sin(b)) * (thin + 0.25) for b in np.linspace(-2.6, 2.6, 13)])
    round_ = unit(line - (wrist - fore * 1.5))
    s.put("gauntlet left wrist strap", "strap", "lowerarm_l", *strap(line, round_, wide=1.6)[:2], picture="strap", uv=strap(line, round_, wide=1.6)[2])
    s.put("gauntlet left wrist buckle", "gilt", "lowerarm_l", *buckle(line[9] + round_[9] * 0.3, round_[9], unit(line[10] - line[8]), 1.6))


LEFT_SHOULDER, RIGHT_SHOULDER = 1.0, 12.0 / 13.5  # the left one is turned to the enemy and is the larger: the right cup is 12 cm


def whole(m) -> Set:
    """The set of four on a body's places, slot by slot (`SLOTS`): the helm; the chest piece, which is cuirass, waist
    lames, the mantle and the sleeves of mail and the standing collar; the shoulders; the gauntlets."""
    s, m = Set(), with_mail(m)
    s.slot = "HEAD"
    helm(s, m)
    s.slot = "CHEST"
    cuirass(s, m)
    mantle(s, m)
    collar(s, m)
    since = len(s.pieces)
    if "fore_reach" in m:              # a body measured for the rest of the outfit: its arms are covered with steel, and the mail goes on under it
        import player_armour_arms
        import player_armour_low

        player_armour_arms.arm(s, m, player_armour_low.limbs(m))
    else:
        sleeve(s, m)
    s.mirrored(since)
    s.slot = "SHOULDERS"
    pauldron(s, m, LEFT_SHOULDER, True)
    since = len(s.pieces)
    pauldron(s, m, RIGHT_SHOULDER, False)  # made on the left at its own size, then laid over to the right
    made = s.pieces[since:]
    del s.pieces[since:]
    since = len(s.pieces)
    s.pieces += made
    s.slot = "HANDS"
    gauntlet(s, m)
    s.mirrored(since)
    del s.pieces[since:since + len(made)]
    if "thigh_reach" in m:             # a body measured for the rest of the outfit (`player_armour_low.measure`)
        import player_armour_low

        player_armour_low.add(s, m)
    return s


#: Places of a man of 178 cm with his arms hanging away from the trunk: only for trying the shapes without a body.
TRIAL_PLACES = {
    "tall": 178.0, "crotch": 82.0, "armpit": 132.0, "waist": 108.0, "waist_half": 14.5, "hip": 92.0, "hip_half": 17.5, "chest_half": 16.5,
    "arm_along": np.array((0.5, 0.0, -0.866)), "finger_tip": np.array((56.0, 0.0, 78.0)), "arm_thick": 5.0, "shoulder": np.array((19.0, 1.0, 144.0)),
    "shoulder_top": 150.0, "arm_long": 76.0, "elbow": np.array((35.0, 1.0, 116.0)), "wrist": np.array((47.5, 1.0, 94.5)),
    "upper_arm_thick": 4.8, "fore_arm_thick": 4.2, "wrist_thick": 2.9, "neck": 153.0, "neck_half": 6.0, "neck_front": -5.0, "neck_back": 7.0,
    "neck_low_half": 6.5, "neck_low_front": -5.5, "neck_low_back": 7.5,
    "head_low": np.array((-7.8, -11.0, 156.0)), "head_high": np.array((7.8, 9.5, 178.0)), "hand_back": np.array((0.9, 0.3, 0.3)),
    "chest_front": -11.5, "chest_back": 11.0, "under_chest_front": -11.0, "under_chest_back": 9.5, "waist_front": -10.0, "waist_back": 8.5,
    "hip_front": -10.5, "hip_back": 11.5, "pec_front": -12.5, "pec_back": 11.5, "collar_front": -7.5, "collar_back": 9.5,
}
TRIAL_PLACES.update({"finger_backs": np.full((4, 12), 1.2), "finger_at": np.linspace(8.5, 18.0, 12), "finger_span": np.array((-4.0, 4.0))})


if __name__ == "__main__":
    made = whole(TRIAL_PLACES)
    for piece in made.pieces:
        assert np.isfinite(piece["corners"]).all(), piece["name"]
        assert max(max(face) for face in piece["faces"]) < len(piece["corners"]), piece["name"]
    print(f"{len(made.pieces)} pieces, {made.triangles()} triangles; plates {sum(p['kind'] == 'plate' for p in made.pieces)}")
