"""The four servants of Death that share one skeleton, dressed: numbers only, no Blender in here.

    BarrowGuard      broad, in rusted iron, half a grave lid as its shield; the earth of its barrow and old swords still in its back
    Husk             a dried corpse, bent low, its ribs sprung open beside a row of pale vertebrae, a rusted bell round its neck
    BoneReaper       a giant put together from many dead, a hump of skulls on its back, with a long rusted scythe
    SkeletalMage     narrow, in torn grey linen, its jaw wide open, a broken row of hollow bones behind its neck like the pipes of an organ

ALL FOUR STAND ON THE SAME JOINTS and are made in the size of the player's body; the game gives each its height (`HEIGHTS`). What a corner
knows stands in `death_body_shapes.py`. They wear a set of pictures of their own, `BOXES`, because skin, stone and sheet iron have no room
in that of `death_shapes.py`: what was made for that one is moved over by `moved`.
"""

from __future__ import annotations

import death_grave_shapes as graves
import death_servant_masses as masses
import death_shapes as shapes
import numpy as np
from death_body_shapes import BONES, SKULL, at, back_bone, foot, hand, hips, hung, jaw_hinge, limbs, spine_line
from death_body_shapes import head as body_head
from death_shapes import TAU, _open_grid, hose, long_bone, numbered, placed, sheet, skull_place
from field import noise, ridges, spline
from skill_shapes import Body, join, step

BOXES = {
    "shaft": (0.0, 0.875, 1.0, 0.125),
    "iron": (0.0, 0.75, 0.5, 0.125),
    "horn": (0.5, 0.8125, 0.5, 0.0625),
    "rope": (0.5, 0.75, 0.5, 0.0625),
    "skull": (0.0, 0.5, 0.25, 0.25),
    "teeth": (0.25, 0.5, 0.25, 0.125),
    "marrow": (0.25, 0.625, 0.125, 0.125),
    "wood": (0.5, 0.625, 0.25, 0.125),
    "earth": (0.5, 0.5, 0.25, 0.125),
    "linen": (0.75, 0.25, 0.25, 0.5),
    "hide": (0.0, 0.0, 0.5, 0.25),
    "bone": (0.0, 0.25, 0.5, 0.25),
    "plate": (0.5, 0.25, 0.25, 0.25),
    "stone": (0.5, 0.0, 0.25, 0.25),
    "blade": (0.75, 0.0, 0.25, 0.25),
}
#: How tall each stands in the game, in centimetres. The player's body is 180.
HEIGHTS = {"BarrowGuard": 205, "Husk": 165, "BoneReaper": 290, "SkeletalMage": 185}
#: By how many degrees the scythe's blade is tilted about its own length. The game's camera looks down on it: with 0 it sees only the edge.
BLADE_TILT = 40


def moved(one: Body) -> Body:
    """The same thing with its picture places in this set."""
    out = []
    for places in one.places:
        u, v = np.array(places).T
        for name, (x, y, w, h) in shapes.BOXES.items():
            if name in BOXES and x - 1e-9 <= u.min() and u.max() <= x + w + 1e-9 and y - 1e-9 <= v.min() and v.max() <= y + h + 1e-9:
                a, b, c, d = BOXES[name]
                out.append(tuple(zip((a + (u - x) / w * c).tolist(), (b + (v - y) / h * d).tolist(), strict=True)))
                break
        else:
            raise ValueError("a face lies in no picture that the servants have too")
    one.places = out
    return one


def only(one: Body, keep) -> Body:
    """The part of a thing whose corners are all wanted."""
    from skill_shapes import ALONE

    keep = np.asarray(keep, bool)
    new = np.cumsum(keep) - 1
    pairs = [(tuple(int(new[k]) for k in f), p) for f, p in zip(one.faces, one.places, strict=True) if keep[list(f)].all()]
    row = {name: getattr(one, name)[keep] for name in (*ALONE, "root")}
    return Body(one.open[keep], one.shut[keep], [f for f, _ in pairs], [p for _, p in pairs], **row)


def shared(one: Body, first, second, share) -> Body:
    """Hang every corner on two bones: `share` of it on the second."""
    count = len(one.open)
    one.part[:] = [BONES.index(b) for b in np.broadcast_to(first, count)]
    one.late[:] = [BONES.index(b) for b in np.broadcast_to(second, count)]
    one.sway[:] = share
    return one


def shell(grid, middle, thick, box, u=(0.02, 0.98), v=(0.02, 0.98)) -> Body:
    """A bent plate: rows and columns of points, its front away from `middle`, with sharp edges. `v` is two numbers, or one for each point."""
    grid = np.asarray(grid, float)
    r, c = np.gradient(grid, axis=0), np.gradient(grid, axis=1)
    away = np.cross(r, c)
    away /= np.linalg.norm(away, axis=-1, keepdims=True) + 1e-9
    if ((grid - middle) * away).sum() < 0:
        away = -away
    back = grid - away * thick
    us = np.linspace(*u, grid.shape[1])
    vs = np.repeat(np.linspace(*v, grid.shape[0])[:, None], grid.shape[1], 1) if np.ndim(v) == 1 else np.asarray(v)
    way = away.mean((0, 1))
    middle_of = grid.mean((0, 1))
    parts = [graves.facing(grid, us[None], vs, BOXES[box], way) if np.linalg.norm(way) > 0.2 else sheet(grid, us[None], vs, BOXES[box])]
    # THE FRONT decides: when it was laid the wrong way round, so is everything.
    if np.einsum("ijk,ijk", _faces(parts[0]), _near(parts[0], grid, away)) < 0:
        parts[0] = sheet(grid, us[None], vs, BOXES[box], flip=True)
    front = parts[0].faces[0]
    flip = _turn(parts[0].open, front) @ away[0, 0] > 0
    other = sheet(back, us[None], vs, BOXES[box])
    if _turn(other.open, other.faces[0]) @ away[0, 0] > 0:
        other = sheet(back, us[None], vs, BOXES[box], flip=True)
    parts.append(other)
    assert flip
    for row in (0, -1):
        parts.append(graves.facing(np.stack((grid[row], back[row])), us[None], np.stack((vs[row], np.clip(vs[row] + (0.06 if vs[row].mean() < 0.5 else -0.06), 0, 1))), BOXES[box], grid[row].mean(0) - middle_of))
        parts.append(graves.facing(np.stack((grid[:, row], back[:, row]), 1), np.array((us[row], us[row] + (0.06 if row == 0 else -0.06)))[None], vs[:, [row]], BOXES[box], grid[:, row].mean(0) - middle_of))
    return join(parts)


def _turn(points, face):
    a, b, c = (points[k] for k in face[:3])
    return np.cross(b - a, c - a)


def _faces(one):
    return np.array([[_turn(one.open, f)] for f in one.faces])


def _near(one, grid, away):
    """For each face of a sheet the way out at its first corner."""
    flat = away.reshape(-1, 3)
    return np.array([[flat[f[0]]] for f in one.faces])


#: How the linen's picture is shared: from the left a piece of cloth, `CLOTH` of its breadth, and then a narrow torn strip.
CLOTH = 0.70
#: The cloth in the picture, in centimetres: how broad and how long. Its lower end is the frayed one.
CLOTH_SIZE = (35.0, 100.0)


def cloth(top, fall, out, rng, first, second, share, folds=2.5, deep=2.6, rows=8, sway=(0.0, 0.0)) -> Body:
    """Linen with weight: it hangs from the line `top`, each place as long as `fall` says, in folds that grow deeper toward its hem.

    `out` is the way it bulges. `share` is how much of its lowest corner goes with the second bone. Its hem is black with earth.
    """
    top, out = np.asarray(top, float), np.asarray(out, float)
    out = np.broadcast_to(out / np.linalg.norm(out, axis=-1, keepdims=True), top.shape)
    fall = np.broadcast_to(np.asarray(fall, float), (len(top),))
    u, t = np.linspace(0, 1, len(top)), np.linspace(0, 1, rows)[:, None]
    wave = TAU * (folds * u + 0.16 * np.sin(TAU * u + rng.uniform(0, 6))) + rng.uniform(0, 6)
    lift = deep * t**0.7 * (np.sin(wave) + 0.45 * np.sin(2.3 * wave + 4 * t)) + 2.4 * np.sin(np.pi * np.clip(t * 0.9, 0, 1))
    drift = np.stack(np.broadcast_arrays(sway[0] * t**1.5 + 0.35 * deep * np.cos(wave) * t, sway[1] * t**1.5, -fall * t), -1)
    corners = top + drift + lift[..., None] * out
    along = np.r_[0, np.cumsum(np.linalg.norm(np.diff(top, axis=0), axis=1))]
    broad = CLOTH * (0.01 + 0.98 * along / max(along[-1], CLOTH_SIZE[0] * 0.98))
    long = 0.012 + np.clip(fall * (1 - t) / CLOTH_SIZE[1], 0, 0.97)
    grown = np.broadcast_to(t, long.shape).ravel()
    one = sheet(corners, broad[None], long, BOXES["linen"], along=np.broadcast_to(t, long.shape))
    hollow = np.broadcast_to(np.clip(-np.sin(wave), 0, 1) * t**0.5, long.shape).ravel()
    one.fold[:] = np.clip(0.10 + 0.42 * hollow + 0.62 * grown**2.2, 0, 0.9)
    return shared(one, first, second, np.broadcast_to(np.asarray(share) * t**1.3, long.shape).ravel())


def laid_cloth(joints, solid, left, right, top, fall, rng, folds=2.2, deep=1.1, rows=9) -> Body:
    """Linen that lies on a back and goes with it when the back bends: from above it is what fills the body.

    `left` and `right` are its two edges from the top down, `top` and `fall` its height and length from the left to the right.
    """
    top, fall = np.broadcast_arrays(np.asarray(top, float), np.asarray(fall, float))
    u, t = np.linspace(0, 1, len(top)), np.linspace(0, 1, rows)[:, None]
    ends = [np.interp(t[:, 0], np.linspace(0, 1, len(edge)), edge)[:, None] for edge in (left, right)]
    x = ends[0] + (ends[1] - ends[0]) * u + 0.7 * np.sin(5 * t + 9 * u)
    z = top - fall * t
    wave = TAU * (folds * u + 0.14 * np.sin(TAU * u + rng.uniform(0, 6)) + 0.12 * np.sin(4 * t)) + rng.uniform(0, 6)
    y = masses.behind(solid, x, z)
    # CLOTH DOES NOT SINK INTO EVERY HOLLOW: it lies from one high place to the next.
    for _ in range(2):
        wide = np.pad(y, 1, mode="edge")
        near = np.stack([wide[1 + a : wide.shape[0] - 1 + a, 1 + b : wide.shape[1] - 1 + b] for a in (-1, 0, 1) for b in (-1, 0, 1)])
        y = 0.55 * near.max(0) + 0.45 * near.mean(0)
    y = y + 0.9 + deep * (0.35 + 0.65 * t) * (0.6 + 0.5 * np.sin(wave) + 0.2 * np.sin(2.4 * wave + 3 * t))
    along = CLOTH * (0.01 + 0.98 * u * min(1.0, np.abs(ends[1] - ends[0]).max() / CLOTH_SIZE[0]))
    long = 0.012 + np.clip(fall * (1 - t) / CLOTH_SIZE[1], 0, 0.97)
    one = sheet(np.stack((x, y, z), -1), along[None], long, BOXES["linen"], along=np.broadcast_to(0.5 * t**2, long.shape))
    hollow = np.clip(-np.sin(wave), 0, 1) * np.ones_like(long)
    one.fold[:] = np.clip(0.16 + 0.40 * hollow + 0.5 * t**2.0 + 0.16 * noise(np.stack((x, y, z), -1), 9, 77), 0, 0.9).ravel()
    first, second, share = zip(*(_spine_share(joints, p) for p in z.ravel()), strict=True)
    return shared(one, np.array(first), np.array(second), np.array(share))


def snapped(one: Body, line, sides, thick, rng) -> Body:
    """The last ring of a tube along `line` becomes a break: long splinters at one side, short ones at the other, and a hollow between them."""
    rows, way = len(line), line[-1] - line[-2]
    way = way / np.linalg.norm(way)
    ring = slice((rows - 1) * sides, rows * sides)
    a = TAU * np.arange(sides) / sides + rng.uniform(0, TAU)
    one.open[ring] += (thick * (1.5 * np.cos(a) + rng.uniform(-0.5, 1.1, sides)))[:, None] * way
    one.open[-1] = line[-1] - 1.1 * thick * way
    one.shut = one.open
    return one


def shoulder_cloth(solid, side, reach, behind, ahead, rng) -> Body:
    """Thin wet linen over one shoulder: it lies on the body from behind over the top to the front, and hangs on the bones of the skin under it.

    `reach` are its two edges, from the neck outward. `behind` and `ahead` say how far down it goes at each of its places, in degrees:
    0 is straight ahead, 90 the top and 180 straight behind.
    """
    behind, ahead = np.asarray(behind, float), np.asarray(ahead, float)
    u, t = np.linspace(0, 1, len(behind)), np.linspace(0, 1, 10)[:, None]
    a = np.radians(behind + (ahead - behind) * t)
    x = side * (reach[0] + (reach[1] - reach[0]) * u) + 0.6 * np.sin(4 * t + 7 * u)
    middle = np.stack(np.broadcast_arrays(x, -1.0 + 0 * t, 140.5 - 2.0 * u), -1)
    ways = np.stack((0 * a, -np.cos(a), np.sin(a)), -1)
    far = masses.outermost(solid, middle, ways)
    # WET CLOTH spans the small hollows and sinks into the large ones.
    wide = np.pad(far, 1, mode="edge")
    near = np.stack([wide[1 + k : wide.shape[0] - 1 + k, 1 + n : wide.shape[1] - 1 + n] for k in (-1, 0, 1) for n in (-1, 0, 1)])
    crease = np.sin(TAU * (1.9 * u + 0.22 * np.sin(3 * t)) + rng.uniform(0, 6)) + 0.4 * np.sin(TAU * 4.3 * u + 5 * t)
    far = 0.75 * near.max(0) + 0.25 * near.mean(0) + 0.75 + 0.45 * crease
    corners = middle + ways * far[..., None]
    broad = (reach[1] - reach[0]) / CLOTH_SIZE[0]
    down = np.r_[np.zeros((1, len(u))), np.cumsum(np.linalg.norm(np.diff(corners, axis=0), axis=2), axis=0)] / CLOTH_SIZE[1]
    # BOTH ITS ENDS ARE TORN HEMS: the picture runs from its own hem up to the middle and back down.
    long = 0.012 + np.minimum(down, down[-1] - down)
    one = sheet(corners, CLOTH * (0.03 + 0.94 * u * min(1.0, broad))[None], long, BOXES["linen"])
    edge = np.clip(1 - np.minimum(down, down[-1] - down) / 0.07, 0, 1)
    one.fold[:] = np.clip(0.24 - 0.22 * crease + 0.42 * edge + 0.18 * noise(corners, 7, 91), 0.05, 0.85).ravel()
    first, second, share = solid[0].hung(one.open)
    return shared(one, np.array(BONES)[first], np.array(BONES)[second], share)


def knobbed(one: Body, sides, broken=False) -> Body:
    """The ends of a long bone made round: its last rings drawn in and its tips pushed out. A broken one has only its first."""
    for ring, tip, way in ((slice(0, sides), -2, -1), (slice(-2 - sides, -2), -1, 1))[: 1 if broken else 2]:
        middle = one.open[ring].mean(0)
        one.open[ring] = middle + (one.open[ring] - middle) * (1, 0.74, 0.74)
        one.open[tip] = middle + np.array((4.2 * way, 0, 0))
    one.shut = one.open
    return one


def bundle(start, end, many, ring, thick, bone, rng, long=26.0, over=0.10, snap=-1) -> list[Body]:
    """The thigh bones of several dead tied into one limb: each is as long as a man's is on the grown Reaper, half of them sit high and half low.

    `snap` is the one that broke off short; the one after it lies across the others.
    """
    start, end = np.asarray(start, float), np.asarray(end, float)
    way = end - start
    whole = np.linalg.norm(way)
    way /= whole
    one = np.cross(way, (0.3, 0.5, 0.8))
    one /= np.linalg.norm(one)
    two, parts = np.cross(way, one), []
    whole_share = min(long / whole, 1.0 + over)
    for k in range(many):
        share = whole_share * rng.uniform(0.80, 1.0)
        cross = 0.95 if snap >= 0 and k == snap + 1 else 0.0
        a = TAU * (k * 0.5 + 0.5 * (k // 2) / max(many // 2, 1)) + rng.uniform(-0.35, 0.35)
        low = (-over if k % 2 else 1 + over - share) + rng.uniform(-0.05, 0.05)
        ends = []
        for at_, lean in ((low, rng.uniform(-0.4, 0.4) - cross), (low + share, rng.uniform(-0.4, 0.4) + cross)):
            narrow = ring * (1.0 + 0.45 * (cross > 0) - 0.18 * rng.random())
            ends.append(start + way * whole * at_ + narrow * (np.cos(a + lean) * one + np.sin(a + lean) * two))
        if rng.random() < 0.5:
            ends = ends[::-1]
        stops = (-4.0, 2.0, 10, 28, 46, 66) if k == snap else (-4.0, 2.0, 10, 28, 74, 88, 96, 102.5)
        shaft = graves.between(knobbed(long_bone(k % 3, 5, stops), 5, k == snap), *ends, thick * rng.uniform(0.9, 1.1), np.cos(a) * one + np.sin(a) * two)
        if k == snap:
            snapped(shaft, np.array(ends[0]) + (np.array(ends[1]) - ends[0]) * np.array((0.46, 0.66))[:, None], 5, 3.1 * thick, rng)
        parts.append(hung(moved(shaft), bone))
        # NO TWO BONES ARE OF ONE TONE: they come from different graves.
        parts[-1].fold[:] = (0.30, 0.60, 0.44, 0.76, 0.52)[(k * 2 + many) % 5] + rng.uniform(-0.06, 0.06)
    middle = start + way * whole * np.linspace(-0.03, 1.03, 6)[:, None]
    core = hose(middle, ring * rng.uniform(0.86, 1.22, (6, 7)), 7, BOXES["hide"], np.linspace(0.05, 0.75, 6), v=(0.05, 0.75))
    core.fold[:] = 0.50
    parts.append(hung(core, bone))
    for near in (0.22, 0.74):
        c = np.linspace(0, TAU * 1.9, 13)
        around_ = ring + 1.05 * thick / 0.5 + 0.25 * np.sin(3 * c + near * 9)
        line = start + way * whole * (near + rng.uniform(-0.04, 0.04)) + around_[:, None] * (np.cos(c)[:, None] * one + np.sin(c)[:, None] * two) + np.linspace(-0.95, 0.95, 13)[:, None] * way
        parts.append(hung(hose(line, np.full(13, 0.95), 3, BOXES["rope"], np.linspace(0.1, 0.8, 13)), bone))
        parts[-1].fold[:] = 0.25
    return parts


def grime(one: Body) -> None:
    """Hands that dug themselves out: brown in the joints and between the bones, pale only on the knuckles' backs. Not evenly."""
    hands = np.isin(one.part, [k for k, b in enumerate(BONES) if b.startswith(("hand", "thumb", "index", "middle", "ring", "pinky"))])
    stain = 0.34 + 0.55 * noise(one.open, 2.6, 41) + 0.35 * noise(one.open, 9.0, 43)
    one.fold[hands] = np.maximum(one.fold[hands], np.clip(stain, 0.04, 0.8)[hands])


def dead_skull(place, looks, size, bone, fine=(10, 6), roll=0.0, top=(0, 0, 1.0), dirt=0.2) -> Body:
    """A skull without its jaw: where it is, where it looks, how large, and where its crown points."""
    round_, up = np.linspace(-180, 180, fine[0], endpoint=False), np.linspace(-60, 62, fine[1])
    corners, _ = skull_place(round_[None], up[:, None])
    one = moved(sheet(corners, (np.r_[round_, 180.0] + 180)[None] / 360, (up[:, None] + 90) / 180, "skull", True, [skull_place(0.0, k)[0] for k in (-89.0, 89.0)]))
    y, z = one.open[:, 1], one.open[:, 2]
    holes = 1.4 * np.exp(-(((np.abs(y) - 3.2) / 1.9) ** 2) - ((z + 1.2) / 1.8) ** 2) * (one.open[:, 0] > 2)
    one.fold[:] = np.clip(np.maximum(holes, dirt + 0.4 * step(-z, 2.0, 8.0)), 0, 1)
    ahead = np.asarray(looks, float) / np.linalg.norm(looks)
    side = np.cross(top, ahead)
    side /= np.linalg.norm(side)
    above = np.cross(ahead, side)
    a = np.radians(roll)
    side, above = np.cos(a) * side + np.sin(a) * above, np.cos(a) * above - np.sin(a) * side
    return hung(placed(one, np.stack((ahead, side, above), 1) * size, place), bone)


def root_of(line, thick, bone) -> Body:
    """A root of the ground it lay in, thin and crooked."""
    one = hose(np.asarray(line, float), np.linspace(thick, 0.18, len(line)), 3, BOXES["wood"], np.linspace(0.1, 0.8, len(line)), v=(0.05, 0.3))
    one.fold[:] = 0.45
    return hung(one, bone)


def strip(line, side, wide, piece, rng, bones, share, second, rows=(0.0, 1.0)) -> Body:
    """Torn linen that hangs down a line: `piece` is one of the picture's three, `rows` which part of its length. It is seen from both sides."""
    line = np.asarray(line, float)
    t = np.linspace(0, 1, len(line))
    across = np.array((-0.5, 0.0, 0.5))
    side = np.broadcast_to(np.asarray(side, float), line.shape)
    belly = np.cross(np.gradient(line, axis=0), side)
    belly /= np.linalg.norm(belly, axis=1, keepdims=True) + 1e-9
    wide = np.broadcast_to(np.asarray(wide, float), t.shape)
    corners = line[:, None] + (across[None] * wide[:, None])[..., None] * side[:, None] + (0.10 * wide * np.sin(t * 7 + rng.uniform(0, 6)))[:, None, None] * np.array((1.0, -0.6, 1.0))[None, :, None] * belly[:, None]
    down = 1 - (rows[0] + (rows[1] - rows[0]) * t)
    edge = (0.03 + 0.94 * (across[None] + 0.5)) if piece % 2 else (0.97 - 0.94 * (across[None] + 0.5))
    one = sheet(corners, CLOTH + (1 - CLOTH) * edge, down[:, None], BOXES["linen"], along=t)
    one.fold[:] = np.repeat(0.12 + 0.5 * t**2, 3)
    return shared(one, bones, second, np.repeat(np.broadcast_to(share, t.shape), 3))


def lump(place, size, rng, bone, box="earth") -> Body:
    """A clod: uneven, with few corners."""
    x = np.array((-0.85, -0.3, 0.35, 0.85)) * size
    middle = np.stack((x, rng.uniform(-0.12, 0.12, 4) * size, rng.uniform(-0.12, 0.12, 4) * size), 1)
    one = hose(middle, np.array((0.5, 0.95, 0.9, 0.45))[:, None] * size * rng.uniform(0.72, 1.15, (4, 6)), 6, BOXES[box], np.linspace(0.1, 0.5, 4) + rng.uniform(0, 0.4), 0.8)
    a, b = rng.uniform(0, TAU, 2)
    turn = np.array(((np.cos(a), -np.sin(a), 0), (np.sin(a), np.cos(a), 0), (0, 0, 1))) @ np.array(((1, 0, 0), (0, np.cos(b), -np.sin(b)), (0, np.sin(b), np.cos(b))))
    return hung(placed(one, turn, place), bone)


def slab_ways(joints):
    """The Guard's slab at its left forearm: which way it is broad, which way it looks and where its top is."""
    a, b = joints["lowerarm_l"], joints["hand_l"]
    way = (b - a) / np.linalg.norm(b - a)
    look = at(1.0, 0.55, 0.35)
    look = look - (look @ way) * way
    look = look / np.linalg.norm(look)
    up = np.cross(look, way)
    return way, look, up * np.sign(up[2])


def sword(where, way, out, long, bone, handle=False) -> list[Body]:
    """A broad rusted sword: its grip at `where`, its blade toward `way`, its edges toward `out`. With `handle` it sticks in something: only the grip,
    the crossbar and `long` centimetres of the blade under them are there, and `way` is where the grip points."""
    where, way, out = (np.asarray(k, float) for k in (where, way, out))
    way = way / np.linalg.norm(way)
    out = out - (out @ way) * way
    out = out / np.linalg.norm(out)
    if handle:
        where, way = where + way * (long + 6.0), -way
    parts = [hung(hose(where + np.array((-9.6, -8.2, -6.4, -5.2, 2.0, 9.0))[:, None] * way, np.array((1.1, 2.4, 2.3, 1.2, 1.25, 1.35)), 6, BOXES["iron"], np.array((0.05, 0.1, 0.16, 0.22, 0.32, 0.42))), bone)]
    parts.append(hung(hose(where + 9.6 * way + np.array((-9.0, 0.0, 8.0))[:, None] * out, np.array((1.1, 1.5, 1.0)), 5, BOXES["iron"], np.array((0.1, 0.3, 0.5)), 0.7), bone))
    x = np.array((10.0, 20, 32, 44, 55, 64, 71, 75))
    half = np.array((3.5, 3.4, 3.0, 3.4, 3.1, 2.9, 1.9, 0.15))
    chips = np.array((0, 0.2, -0.5, 0.1, -0.7, 0.2, 0, 0))
    if handle:
        x, half, chips = np.array((10.0, 10.0 + long / 2, 12.0 + long)), half[:3], chips[:3]
    flat = np.cross(way, out)
    blade = where + x[:, None] * way
    edge_a, edge_b = blade + (half + chips)[:, None] * out, blade - half[:, None] * out
    faces = [graves.facing(np.stack((edge_a, blade + sign * 0.55 * flat * np.linspace(1, 0.3, len(x))[:, None], edge_b), 1), np.array((0.02, 0.5, 0.98))[None], (0.05 + 0.9 * (x - 10) / 65)[:, None], BOXES["plate"], sign * flat) for sign in (1, -1)]
    parts.append(hung(join(faces), bone))
    return parts


def grip(joints):
    """Where the right hand holds a shaft, the way the shaft runs (toward the thumb), and the way the knuckles look."""
    j = joints
    where = (j["middle_02_r"] + j["thumb_03_r"]) / 2
    way = j["index_01_r"] - j["pinky_01_r"]
    way /= np.linalg.norm(way)
    out = j["middle_01_r"] - j["hand_r"]
    out -= (out @ way) * way
    return where, way, out / np.linalg.norm(out)


def around(joints, z, turn, more=1.2):
    """A point just outside the ribs, by height and by degrees from the front toward the left."""
    z, turn = np.broadcast_arrays(np.asarray(z, float), np.radians(np.asarray(turn, float)))
    top = joints["spine_05"][2] + 7.5
    t = np.clip((top - z) / 30.5, -0.2, 1.15)
    wide = 7.8 + 8.0 * np.sin(np.pi * np.clip(0.13 + 0.62 * t, 0.04, 1))
    middle = -spine_line(joints, z)[..., 1] + 9.2
    return at((wide + more) * np.sin(turn), middle + (10.0 + more) * np.cos(turn), z)


def sockets(joints) -> dict[str, dict]:
    """Where the eyes, the mouth and the neck are in the standing pose, as Unreal counts: +Y in front, the left at +X, centimetres."""
    middle = joints["head"] + at(*SKULL)
    spots = {"eye_l": ("head", middle + at(3.2, 6.6, -1.2)), "eye_r": ("head", middle + at(-3.2, 6.6, -1.2)), "mouth": ("head", middle + at(0, 6.5, -9.5)), "neck": ("neck_01", joints["neck_01"] + at(0, 2.0, 1.0))}
    return {name: {"bone": bone, "at": [round(float(k), 3) for k in where * (1, -1, 1)]} for name, (bone, where) in spots.items()}


# the four -------------------------------------------------------------------------------------------------------------------------------


def barrow_guard(joints) -> Body:
    rng = np.random.default_rng(4101)
    j, bare = joints, np.random.default_rng(4001)
    feet = {"l": (1.0, 0.8, 1.1, 0.0), "r": (0.8, 1.1, 0.7, 1.0)}
    pieces = [*body_head(j, bare, 7.0, -4.0), *(piece for s in "lr" for piece in (*foot(j, s, bare, 1.45, feet[s]), *hand(j, s, 1.42, 1.25 if s == "l" else 1.12)))]
    parts = [moved(join([numbered(one, k, rng) for k, one in enumerate(pieces)]))]
    parts[0].along[:] = 0
    grime(parts[0])
    low = np.isin(parts[0].part, [BONES.index(f"{b}_{s}") for b in ("foot", "ball") for s in "lr"])
    parts[0].fold[low] = np.maximum(parts[0].fold[low], 0.42)
    # THE LIMBS: tied from the bones of several dead. The left arm, which holds the slab up, is the heavy one.
    for s in "lr":
        heavy = 1.36 if s == "l" else 0.98
        parts += bundle(j[f"upperarm_{s}"], j[f"lowerarm_{s}"], 6 if s == "l" else 4, 3.1 * heavy, 0.54, f"upperarm_{s}", rng, 27.0, 0.10)
        parts += bundle(j[f"lowerarm_{s}"], j[f"hand_{s}"], 5 if s == "l" else 3, 2.6 * heavy, 0.48, f"lowerarm_{s}", rng, 26.0, 0.04)
        parts += bundle(j[f"thigh_{s}"] + at(0, 0, 1.0), j[f"calf_{s}"], 6, 5.6, 0.70, f"thigh_{s}", rng, 36.0, 0.04, 1 if s == "l" else 3)
        parts += bundle(j[f"calf_{s}"], j[f"foot_{s}"] + at(0, 0, 1.0), 4, 4.3, 0.64, f"calf_{s}", rng, 36.0, 0.03)
        for bone, off, size in (("lowerarm", (0, 0, 0), 5.0 * heavy), ("calf", (0, 1.5, 0), 6.6), ("foot", (0, 0.5, -1.5), 6.0)):
            parts.append(lump(j[f"{bone}_{s}"] + at(*off), size, rng, f"{bone}_{s}"))
    # STONES of the barrow in the earth on its back, roots that held them, and what it was killed with: two swords and a broken spear.
    for x, ahead, z, size in ((14.0, -14.0, 154.0, 7.4), (-7.0, -17.0, 146.0, 8.6), (3.0, -21.0, 139.0, 7.0), (-15.5, -10.0, 139.0, 5.6)):
        parts.append(lump(at(x, ahead, z), size, rng, "spine_05", "stone"))
        parts[-1].fold[:] = np.clip(0.30 + 0.35 * noise(parts[-1].open, 5, 17), 0.05, 0.7)
    for x, ahead, z, down in ((15, -19, 152, 34), (-3, -23, 147, 30), (-14, -14, 145, 26), (7, -22, 138, 24), (20, -9, 152, 28)):
        t = np.linspace(0, 1, 7)
        parts.append(root_of(at(x + 2.6 * np.sin(t * 6 + x), ahead + 2.6 * np.sin(np.pi * t) + 1.2 * np.sin(t * 5 + z), z - down * t), 0.85, "spine_05"))
    parts += sword(at(2.0, -15.0, 152.0), at(0.34, -0.56, 0.76), at(0.8, 0.5, 0.0), 17.0, "spine_05", handle=True)
    parts += sword(at(-9.0, -13.0, 146.0), at(-0.42, -0.72, 0.55), at(0.5, -0.8, 0.3), 12.0, "spine_05", handle=True)
    line = at(np.array((9.5, 13.0, 16.0, 19.5)), np.array((-12.0, -21.0, -29.0, -38.0)), np.array((148.0, 157.0, 166.0, 174.5)))
    parts.append(hung(snapped(hose(line, np.array((1.35, 1.3, 1.25, 1.2)), 6, BOXES["wood"], np.linspace(0.05, 0.7, 4), v=(0.1, 0.8)), line, 6, 1.7, rng), "spine_05"))
    # THE HELMET: a dome of iron, dented, its rim, and the bar over the nose. A piece is broken out over the right brow.
    middle = j["head"] + at(*SKULL)
    turn, up = np.linspace(-180, 180, 15), np.array((14.0, 30.0, 50.0, 70.0, 86.0))
    face, _ = skull_place(turn[None], np.maximum(up, 14)[:, None])
    way = face / np.linalg.norm(face, axis=-1, keepdims=True)
    r = 1 / np.linalg.norm(way / np.array((10.6, 8.3, 9.4)), axis=-1)
    dome = way * (r * (1 + 0.03 * np.sin(np.radians(turn) * 3 + 1)))[..., None]
    dome[0, :, 2] += 3.2 * np.exp(-(((turn + 42) / 26) ** 2)) - 1.6 * step(np.abs(turn), 80, 150)
    to_front = np.array(((0, 1.0, 0), (-1.0, 0, 0), (0, 0, 1.0)))
    dome = dome @ to_front.T + middle
    parts.append(hung(shell(dome, middle, 0.5, "plate"), "head"))
    parts.append(hung(placed(hose(dome[0], np.full(15, 0.75), 5, BOXES["iron"], 0.05 + 0.85 * (1 - np.abs(np.linspace(-1, 1, 15))), tips=False)), "head"))
    parts.append(hung(hose([middle + at(0.2, 10.2, 5.6), middle + at(0.2, 10.9, 1.5), middle + at(0.1, 11.2, -3.6)], np.array((0.9, 0.75, 1.1)), 5, BOXES["iron"], np.array((0.1, 0.2, 0.3))), "head"))
    ridge = [middle + at(0, 10.4 * np.cos(a), 9.6 * np.sin(a)) for a in np.radians((20, 45, 75, 105, 135, 160))]
    parts.append(hung(hose(ridge, np.array((0.7, 1.0, 1.1, 1.1, 1.0, 0.7)), 4, BOXES["iron"], np.linspace(0.1, 0.6, 6)), "head"))
    # THE BREASTPLATE, rusted through: most of it still hangs on the left side.
    zs, turns = np.linspace(0, 1, 6), np.linspace(-34, 88, 8)
    low = np.array((131.0, 127.5, 122.0, 118.5, 120.5, 118.0, 121.0, 126.0))
    top = np.array((139.0, 144.5, 146.0, 145.0, 146.5, 147.0, 143.0, 137.0))
    parts.append(hung(shell(around(j, top[None] + (low - top)[None] * zs[:, None], turns[None], 2.2 + 0.7 * np.sin(zs * np.pi)[:, None]), at(0, 0, 132), 0.6, "plate"), "spine_05"))
    parts.append(hung(shell(around(j, np.array((141.0, 134.0, 125.0))[:, None] + np.array((1.0, -1.5, 2.0, -3.0))[None], np.array((-178.0, -150.0, -122.0, -98.0))[None], 2.4), at(0, 0, 132), 0.6, "plate"), "spine_05"))
    # SHOULDERS: three plates over each other on the left, one bent one on the right.
    for s, side, many in (("l", 1, 3), ("r", -1, 2)):
        ball, elbow = j[f"upperarm_{s}"], j[f"lowerarm_{s}"]
        down = (elbow - ball) / np.linalg.norm(elbow - ball)
        front = at(0, 1, 0) - (at(0, 1, 0) @ down) * down
        front /= np.linalg.norm(front)
        out = np.cross(down, front)
        out *= np.sign(out[0] * side)
        for k in range(many):
            a = np.radians(np.linspace(-82, 84, 6) + rng.uniform(-6, 6))
            t = np.array((-4.4, 0.6, 5.6)) + 5.2 * k
            big = (9.4 - 0.9 * k) * np.array((0.55 if k == 0 else 0.86, 0.98, 1.10))
            grid = ball + down * t[:, None, None] + big[:, None, None] * (np.sin(a)[None, :, None] * front + np.cos(a)[None, :, None] * out)
            grid[-1] += down * rng.uniform(-1.3, 1.3, 6)[:, None]
            parts.append(hung(shell(grid, ball + down * 4, 0.55, "plate", (0.05, 0.75), (0.1 + 0.25 * k, 0.4 + 0.25 * k)), f"upperarm_{s}" if k else f"clavicle_{s}"))
    # A SPLINT on the right forearm and one on the left shin.
    for first, last, bone, wide, look in (("lowerarm_r", "hand_r", "lowerarm_r", 4.6, at(-1, 0.4, 0.3)), ("calf_l", "foot_l", "calf_l", 6.0, at(0.1, 1, 0)), ("calf_r", "foot_r", "calf_r", 6.0, at(0.1, 1, 0))):
        a, b = j[first], j[last]
        way = (b - a) / np.linalg.norm(b - a)
        look = look - (look @ way) * way
        look = look / np.linalg.norm(look)
        beside = np.cross(way, look)
        turn = np.radians(np.linspace(-95, 95, 6))
        t = np.array((0.16, 0.5, 0.88)) if bone != "calf_r" else np.array((0.42, 0.62, 0.9))
        grid = a + (b - a) * t[:, None, None] + (wide * np.array((1.08, 0.92, 0.80)))[:, None, None] * (np.cos(turn)[None, :, None] * look + np.sin(turn)[None, :, None] * beside)
        grid[0] += way * rng.uniform(-2.0, 2.0, 6)[:, None]
        parts.append(hung(shell(grid, (a + b) / 2, 0.5, "plate", (0.1, 0.7), (0.1, 0.8)), bone))
        for near in (t[0] + 0.12, t[2] - 0.1):
            c = np.linspace(0, TAU, 9)
            ring = a + (b - a) * near + wide * (1.12 - 0.22 * near) * (np.cos(c)[:, None] * look + np.sin(c)[:, None] * beside)
            parts.append(hung(hose(ring, np.full(9, 0.42), 4, BOXES["rope"], np.linspace(0.1, 0.4, 9), tips=False), bone))
    # A BELT with plates hanging from it, some lost.
    hips = j["pelvis"]
    c = np.linspace(0, TAU, 15)
    belt = at(13.6 * np.sin(c), -spine_line(j, hips[2])[1] + 6.2 + 10.6 * np.cos(c), hips[2] + 9.0 + 1.2 * np.cos(c * 2 + 1))
    parts.append(hung(hose(belt, np.full(15, 1.15), 5, BOXES["iron"], 0.05 + 0.85 * (1 - np.abs(np.linspace(-1, 1, 15))), 0.6, tips=False), "pelvis"))
    for k, turn in enumerate((-64, -33, -3, 29, 62, 98, 150, 205)):
        a = np.radians(turn + np.array((-13.0, 0.0, 13.0)))
        far = np.array((1.03, 1.10, 1.19))[:, None]
        long = rng.uniform(13, 21)
        grid = at(13.8 * np.sin(a)[None] * far, -spine_line(j, hips[2])[1] + 6.2 + 10.8 * np.cos(a)[None] * far, hips[2] + 8.4 - long * np.array((0.0, 0.5, 1.0))[:, None] + np.array((-1.0, 0.6, -1.0))[None] * np.array((0, 0, 1.2))[:, None])
        side = "l" if turn % 360 < 180 else "r"
        one = shell(grid, hips, 0.5, "plate", (0.1 + 0.08 * k, 0.32 + 0.08 * k), (0.2, 0.6))
        parts.append(shared(one, "pelvis", f"thigh_{side}", np.clip((hips[2] + 8 - one.open[:, 2]) / 40, 0, 0.45)))
    # THE SHIELD: half a grave lid, broken across, held along the left forearm.
    a, b = j["lowerarm_l"], j["hand_l"]
    way, look, up = slab_ways(j)
    columns = np.array((-1, -0.86, -0.72, -0.55, -0.42, -0.22, -0.05, 0.10, 0.28, 0.45, 0.60, 0.80, 1.0))
    broken = np.array((-34.0, -37.0, -31.0, -33.5, -28.0, -26.0, -29.5, -21.0, -23.5, -13.0, -16.0, -11.0, -18.0))
    crown = 44 - 9.0 * np.abs(columns) ** 3
    grid = (a + b) / 2 + look * 7.8 + np.linspace(0, 1, 6)[:, None, None] * 0 + (columns * 29)[None, :, None] * way + (crown[None] + (broken - crown)[None] * np.linspace(0, 1, 6)[:, None])[..., None] * up
    grid += look * (0.9 * noise(grid.reshape(-1, 3), 13, 19).reshape(grid.shape[:2])[..., None])
    parts.append(hung(shell(grid, (a + b) / 2 - look * 30, 6.0, "stone", v=0.02 + 0.96 * (crown[None] + (broken - crown)[None] * np.linspace(0, 1, 6)[:, None] + 37) / 81), "lowerarm_l"))
    # IT STOOD IN THE GROUND: black at its broken end and up along one side, and roots hang over its upper edge.
    slab = parts[-1].open - (a + b) / 2
    parts[-1].fold[:] = np.clip(0.95 - (slab @ up + 34) / 30 + 0.5 * noise(parts[-1].open, 9, 23), 0, 0.85) + np.clip(0.35 - (28 - np.abs(slab @ way)) / 14, 0, 0.35) * 0.8
    parts[-1].fold[:] = np.clip(parts[-1].fold, 0.04, 0.9)
    for along_, long in ((-19.0, 38.0), (-12.5, 22.0), (9.0, 30.0), (20.0, 47.0)):
        t = np.linspace(0, 1, 8)
        high = np.interp(along_ / 29, columns, crown)
        over = (a + b) / 2 + look * (np.interp(t, (0, 0.12, 0.2, 1), (0.5, 7.0, 9.4, 8.6)) + 0.5)[:, None] + (along_ + 2.4 * np.sin(t * 7 + along_))[:, None] * way + (high + 1.2 - long * np.clip(t - 0.12, 0, 1) - 2.0 * (t == 0))[:, None] * up
        parts.append(root_of(over, 1.0, "lowerarm_l"))
    for near in (0.2, 0.75):
        c = np.linspace(0, TAU, 9)
        ring = a + (b - a) * near + look * 1.6 + 4.6 * (np.cos(c)[:, None] * look + np.sin(c)[:, None] * up)
        parts.append(hung(hose(ring, np.full(9, 0.8), 4, BOXES["rope"], np.linspace(0.1, 0.45, 9), tips=False), "lowerarm_l"))
    # THE SWORD: broad, short and eaten by rust.
    where, way, out = grip(j)
    parts += sword(where, way, out, 75.0, "hand_r")
    return _finished(parts, rng)


def husk(joints) -> Body:
    """Starved, burned dry and risen. Its body is one volume, `death_servant_masses.py`; here is what is bare bone, and what hangs on it."""
    rng = np.random.default_rng(4102)
    j, bare = joints, np.random.default_rng(4002)
    skull = body_head(j, bare, 16.0)
    # THE JAW HANGS on one side only.
    low, a = skull[1], np.radians(11)
    hinge = jaw_hinge(j) + at(-4.0, 0, 0)
    skull[1] = placed(low, np.array(((np.cos(a), 0, -np.sin(a)), (0, 1, 0), (np.sin(a), 0, np.cos(a)))), hinge - np.array(((np.cos(a), 0, -np.sin(a)), (0, 1, 0), (np.sin(a), 0, np.cos(a)))) @ hinge)
    arm = [one for one in limbs(j, bare, 1.0) if np.isin(one.part, [BONES.index(b) for b in ("lowerarm_l", "thigh_r", "calf_r")]).all()]
    parts = [moved(join([numbered(one, k, rng) for k, one in enumerate([*skull, *(piece for s in "lr" for piece in (*foot(j, s, bare), *(hand(j, s, 1.0, 1.05, ("ring",), 0.20) if s == "r" else hand(j, s, 1.0, 1.0, ("pinky",), 0.12)))), *arm])]))]
    parts[0].along[:] = 0
    grime(parts[0])
    parts[0].fold[:] = np.maximum(parts[0].fold, np.where(np.isin(parts[0].part, [BONES.index(f"{b}_{s}") for b in ("foot", "ball") for s in "lr"]), 0.40, 0.05))
    # A ROW OF PALE VERTEBRAE has come through the skin from the neck to the hips: from above this is what one sees of it.
    z = 97.5
    while z < 156:
        size = np.interp(z, (97, 118, 142, 156), (1.55, 1.62, 1.50, 1.0)) * rng.uniform(0.94, 1.06)
        ahead = spine_line(j, z + 1) - spine_line(j, z - 1)
        ahead /= np.linalg.norm(ahead)
        back = np.cross(ahead, (1.0, 0, 0))
        stand = np.interp(z, (97, 108, 125, 142, 156), (1.6, 2.2, 1.8, 1.6, 1.0))
        turn = masses.turned(0, 0, rng.uniform(-9, 9))
        one = placed(moved(back_bone(size, rng)), turn @ np.stack((ahead, np.cross(back, ahead), back), 1), spine_line(j, z) + back * stand + at(rng.uniform(-0.5, 0.5), 0, 0))
        one.fold[:] = np.clip(0.34 - 0.18 * ((one.open - spine_line(j, z)) @ back - stand) / size, 0, 0.5)
        parts.append(hung(one, masses.of_height(j, z)))
        z += 4.05 * size / 1.35
    # THE RIBS OF ITS LEFT SIDE have sprung out of its back and stand open like the fingers of a hand: from above, its largest points.
    # THOSE OF THE RIGHT are broken off short, each at another length, before the linen begins.
    sprung = ((144.0, 0.80, 5.0, 5), (138.5, 1.05, 3.5, 5), (132.5, 1.18, 1.0, 5), (126.5, 0.62, -1.0, 4), (120.5, 0.92, -4.0, 5))
    broken = ((145.5, 0.95, 3.0, 3), (140.0, 0.72, 2.0, 3), (134.0, 1.10, 0.0, 3), (128.0, 0.66, -1.0, 3), (122.0, 0.98, -3.0, 3))
    for side, ribs in ((1, sprung), (-1, broken)):
        for z, long, high, many in ribs:
            root = spine_line(j, z)
            points = (at(2.6, -1.0, 0), at(9.5, -4.0, 0.3 * high) * long, at(17.0, -10.0, 0.8 * high) * long, at(20.5, -19.0, 1.4 * high) * long, at(18.0, -28.0, 2.2 * high) * long)[:many]
            rows = 8 if side > 0 else 5
            line = spline([root + k * (side, 1, 1) for k in points], rows)
            thick = np.interp(np.linspace(0, 1, rows), (0, 0.14, 0.45, 0.7, 0.86, 1), (2.0, 1.75, 1.75, 1.4, 1.05, 0.35)) if many == 5 else np.linspace(1.9, 1.35, rows) * rng.uniform(0.9, 1.1, rows)
            # A BROKEN END is slanted and hollow: dark marrow in a sharp rim.
            one = hose(line, thick, 5, BOXES["shaft"], np.linspace(0.12, 0.62, rows) + rng.uniform(0, 0.3), 0.72)
            parts.append(hung(one if many == 5 else snapped(one, line, 5, thick[-1], rng), masses.of_height(j, z)))
            parts[-1].fold[:] = np.repeat(np.linspace(0.66, 0.05, rows), 5).tolist() + [0.6, 0.3 if many == 5 else 0.95]
    # WIRE holds the bare bones of its left arm together.
    a_, b_ = j["lowerarm_l"], j["hand_l"]
    way = (b_ - a_) / np.linalg.norm(b_ - a_)
    one = np.cross(way, (0.3, 0.5, 0.8))
    one /= np.linalg.norm(one)
    for near in (0.12, 0.55, 0.86):
        c = np.linspace(0, TAU * 2.4, 15)
        parts.append(hung(hose(a_ + (b_ - a_) * near + (2.5 + 0.3 * np.sin(2 * c + near))[:, None] * (np.cos(c)[:, None] * one + np.sin(c)[:, None] * np.cross(way, one)) + np.linspace(-1.4, 1.4, 15)[:, None] * way, np.full(15, 0.27), 3, BOXES["iron"], np.linspace(0.1, 0.8, 15)), "lowerarm_l"))
    # A FEW STRANDS OF HAIR and earth: nothing on it is clean.
    for k in range(7):
        a = rng.uniform(80, 280)
        way = at(np.sin(np.radians(a)), np.cos(np.radians(a)), 0)
        root = j["head"] + at(*SKULL) + way * 6.7 + at(0, 0, 4.5)
        line = [root, root + way * 2.4 + at(0, 0, -5), root + way * 2.6 + at(0, 0, -12), root + way * rng.uniform(1.5, 4) + at(0, 0, -rng.uniform(16, 24))]
        parts.append(strip(line, np.cross(way, (0, 0, 1.0)), (2.4, 2.2, 1.8, 1.0), k, rng, "head", 0.0, "head", (0.55, 1.0)))
        parts[-1].fold[:] = 0.55
    for bone, place, size in (("clavicle_r", at(-13, -4, 149.0), 5.4), ("clavicle_l", at(15, -2, 148.0), 3.8), ("pelvis", at(-8, -6, 102), 5.0), ("pelvis", at(9, -5, 98), 3.8), ("foot_r", at(-15.0, 3.0, 6.5), 4.6), ("foot_l", at(14.5, 3, 6.5), 3.8), ("lowerarm_l", j["lowerarm_l"], 3.4), ("lowerarm_r", at(-35.5, -2.5, 120.5), 3.0)):
        parts.append(lump(place, size, rng, bone))
    # THE BELL on a rope round its neck: why enemies turn on it. Small, dented, hung askew, and brown with earth and age.
    neck = j["neck_01"]
    c = np.linspace(0, TAU, 17)
    fore = 0.5 + 0.5 * np.cos(c)
    chest = 13.0
    rope = at(8.0 * np.sin(c) + 2.6 * fore**2, -neck[1] - 6.5 + (chest + neck[1] + 6.5) * fore**0.9, neck[2] + 2.0 - (neck[2] + 2.0 - 139.0) * fore**1.6)
    parts.append(hung(hose(rope, np.full(17, 0.7), 5, BOXES["rope"], 0.05 + 0.85 * (1 - np.abs(np.linspace(-1, 1, 17))), tips=False), "neck_01"))
    parts[-1].fold[:] = 0.35
    bell = moved(graves.bell())
    bell.open = bell.open * (0.50, 0.42, 0.56)
    bell.fold[:] = np.clip(0.62 + 0.25 * noise(bell.open, 2.0, 5), 0.3, 0.85)
    parts.append(hung(placed(bell, masses.turned(20, -18, 14), rope[0] + at(0, 0.6, -0.4)), "spine_05"))
    # EARTH AND ROOTS hang torn under its chest, where the belly was.
    for x, ahead, z, size in ((-2.5, 9.0, 121.0, 5.6), (3.4, 8.4, 117.5, 4.4), (-0.5, 7.4, 113.5, 3.6)):
        parts.append(lump(at(x, ahead, z), size, rng, "spine_04"))
    for x, ahead, z, long in ((-4.0, 10.5, 119, 15), (0.6, 11.0, 116, 21), (4.2, 10.0, 118, 11), (-1.6, 9.5, 113, 17)):
        s_ = np.linspace(0, 1, 6)
        parts.append(root_of(at(x + 1.8 * np.sin(5 * s_ + x), ahead + 1.2 * np.sin(4 * s_ + z), z - long * s_), 0.55, "spine_04"))
    # ITS BURIAL LINEN, torn open along the backbone: thin and wet, it lies on the shoulders as the skin does, and moves with it.
    solid = masses.husk_masses(j)
    parts.append(shoulder_cloth(solid, 1, (6.0, 20.5), (205, 188, 214, 196, 182, 200, 190, 176, 184), (-24, -46, -12, -38, -52, -20, -44, -8, -30), rng))
    parts.append(shoulder_cloth(solid, -1, (7.0, 21.0), (212, 224, 206, 232, 218, 208, 226, 204, 196), (-40, -14, -50, -30, -4, -36, -18, -48, -10), rng))
    inner, outer = -np.array((9.0, 10.6, 9.4, 12.5)), -np.array((19.5, 19.5, 17.5, 15.0))
    parts.append(laid_cloth(j, solid, outer, inner, (146.0, 146.5, 146.8, 146.6, 146.0, 145.0, 144.0), (24, 40, 54, 48, 30, 38, 22), rng, 2.0, 0.7))
    # AND A RAG at the hips: long at the left, nothing at the right.
    back = -spine_line(j, 100.0)[1]
    a = np.radians(np.linspace(-35, 150, 13))
    top = at(13.2 * np.sin(a), back + 5.6 + 9.6 * np.cos(a), 101.5 + 1.5 * np.sin(a * 2))
    parts.append(cloth(top, np.interp(np.linspace(0, 1, 13), (0, 0.2, 0.35, 0.5, 0.7, 1), (12, 27, 18, 46, 58, 30)), top - at(0, back + 5.6, 0) * (1, 1, 0) - (0, 0, 101.5), rng, "pelvis", "thigh_l", 0.8, 2.6, 2.4, 8))
    c = np.linspace(0, TAU, 13)
    belt = at(13.4 * np.sin(c), back + 5.6 + 9.9 * np.cos(c), 101.6 + 1.6 * np.sin(2 * c))
    parts.append(hung(hose(belt, np.full(13, 0.9), 5, BOXES["rope"], 0.05 + 0.85 * (1 - np.abs(np.linspace(-1, 1, 13))), tips=False), "pelvis"))
    return _finished(parts, rng)


def shaft_line(joints, x):
    """The middle of the scythe's crooked shaft, `x` centimetres from the right hand toward the blade."""
    where, way, out = grip(joints)
    x = np.asarray(x, float)

    def bow(x):
        return 5.0 * np.sin((x + 58) / 159 * TAU) + 1.2 * np.sin(x / 9)

    return where + x[..., None] * way + (bow(x) - bow(0.0))[..., None] * out


def scythe_places(joints) -> dict[str, list[float]]:
    """For who draws its movements, in the standing pose as Unreal counts: where the hands go, where the shaft runs and how the blade lies."""
    _, way, out = grip(joints)
    side, tilt = np.cross(way, out), np.radians(BLADE_TILT)
    spots = {"right_hand": shaft_line(joints, 0.0), "left_hand_wide": shaft_line(joints, 44.0), "left_hand_near": shaft_line(joints, 26.0), "handle_below": shaft_line(joints, -36.0) + 11 * out + 2 * way, "blade_root": shaft_line(joints, 101.0) - 3 * way}
    ways = {"shaft_toward_blade": way, "blade_root_to_tip": out, "blade_cuts_toward": -(np.cos(tilt) * way + np.sin(tilt) * side), "blade_flat_side_up": np.sin(tilt) * way - np.cos(tilt) * side}
    return {name: [round(float(k), 3) for k in value * (1, -1, 1)] for name, value in (spots | ways).items()}


#: How much of the blade one half of its picture shows, in centimetres: the half at the root lies below, the half at the tip above it.
BLADE_HALF = 42.0


#: How thick the blade's back is at its root, in centimetres of the body of 180: 3.5 on the Reaper in the game.
BACK = 2.2


def blade_outline():
    """Where the blade's rows lie, as shares of its reach; how far along its bent back each is, in centimetres; how broad it is there."""
    t = np.array((0, 0.06, 0.14, 0.22, 0.30, 0.375, 0.395, 0.425, 0.49, 0.55, 0.66, 0.715, 0.73, 0.87, 0.95, 1))
    rise = 8 + 13 * np.sin(np.pi * t * 0.62) - 27 * t**2
    along = np.r_[0, np.cumsum(np.hypot(np.diff(74 * t), np.diff(rise)))]
    wide = np.interp(t, (0, 0.06, 0.16, 0.4, 0.7, 0.92, 1), (7.0, 15.5, 17.5, 15.0, 10.0, 4.4, 0.2))
    wide -= np.array((0, 0, 0.3, 0, 1.5, 0, 2.7, 0.6, 0.1, 0, 0.4, 0, 1.9, 0.5, 0, 0))  # what stones and bones broke out of it
    return t, rise, along, wide


def scythe(joints) -> list[Body]:
    """In the right hand, 2.6 metres when the body is 2.9 tall: a crooked shaft with a handle, a broad blade eaten by rust and ground pale at its edge."""
    _, way, out = grip(joints)
    parts = []
    x = np.array((-58.0, -36, -12, 10, 34, 60, 84, 101))
    line = shaft_line(joints, x)
    parts.append(hung(hose(line, np.array((1.5, 1.6, 1.45, 1.5, 1.6, 1.5, 1.7, 1.9)), 7, BOXES["wood"], np.linspace(0.02, 0.98, 8), v=(0.05, 0.4)), "hand_r"))
    parts.append(hung(hose(np.array((line[1], line[1] + 6 * out + 1.5 * way, line[1] + 11 * out + 2 * way)), np.array((1.2, 1.0, 1.3)), 5, BOXES["horn"], np.array((0.1, 0.3, 0.5))), "hand_r"))
    head, side = line[-1] - 3 * way, np.cross(way, out)
    tilt = np.radians(BLADE_TILT)
    up, flat = np.cos(tilt) * way + np.sin(tilt) * side, np.cos(tilt) * side - np.sin(tilt) * way
    t, rise, along, wide = blade_outline()
    back = head + (74 * t)[:, None] * out + rise[:, None] * up
    ahead = np.gradient(back, t, axis=0)
    ahead /= np.linalg.norm(ahead, axis=1, keepdims=True)
    inward = np.cross(ahead, flat)
    inward *= np.sign(inward[4] @ -up)
    half = int(np.flatnonzero(along <= BLADE_HALF - 0.5)[-1])
    for sign in (1, -1):
        across = np.stack((0 * wide, 0.16 * wide, wide - 3.2 * np.minimum(1, wide / 7), wide), 1)
        thick = BACK / 2 * (1.0 - 0.72 * t)[:, None] * np.array((1.0, 0.92, 0.70, 0))
        grid = back[:, None] + across[..., None] * inward[:, None] + (sign * thick)[..., None] * flat
        # A DOT OF THE PICTURE is as long as it is broad: both ways are measured in centimetres of the blade.
        for part, start, row in ((slice(0, half + 1), 0.0, 0.0), (slice(half, None), along[half], 0.5)):
            parts.append(hung(graves.facing(grid[part], (along[part] - start + 0.4)[:, None] / BLADE_HALF, row + (across[part] + 0.4) / BLADE_HALF, BOXES["blade"], sign * flat), "hand_r"))
    # THE BACK of the blade: as thick as a thumb, so it was forged and not cut from sheet.
    thick = BACK / 2 * (1.0 - 0.72 * t)[:, None, None] * np.array((-1.0, 1.0))[None, :, None] * flat
    for part, start, row in ((slice(0, half + 1), 0.0, 0.0), (slice(half, None), along[half], 0.5)):
        parts.append(hung(graves.facing((back[:, None] + thick)[part], (along[part] - start + 0.4)[:, None] / BLADE_HALF, row + (0.4 + BACK * (1.0 - 0.72 * t[part])[:, None] * np.array((0.0, 1.0))) / BLADE_HALF, BOXES["blade"], up), "hand_r"))
    # ITS SOCKET: a sleeve of iron round the shaft, and the blade's root running into it.
    parts.append(hung(hose(line[-1] + np.array((-17.0, -14.0, -6.0, 0.0, 3.0))[:, None] * way, np.array((2.3, 2.9, 2.8, 3.3, 2.6)), 7, BOXES["iron"], np.linspace(0.05, 0.5, 5)), "hand_r"))
    parts.append(hung(hose(np.array((head - 4 * way - 1.5 * out, head + 2 * way + 1.0 * out, back[1] + 4.0 * inward[1], back[2] + 3.0 * inward[2] + 2 * out)), np.array((1.9, 2.5, 2.1, 0.9)), 6, BOXES["iron"], np.linspace(0.1, 0.6, 4), 0.8), "hand_r"))
    c = np.linspace(0, TAU * 2.6, 19)
    parts.append(hung(hose(head - 15 * way + np.linspace(-2, 6, 19)[:, None] * way + 2.7 * (np.cos(c)[:, None] * out + np.sin(c)[:, None] * side), np.full(19, 0.6), 4, BOXES["rope"], np.linspace(0.05, 0.9, 19)), "hand_r"))
    return parts


def bone_reaper(joints) -> Body:
    """Put together from many dead. Its chests, its two backbones and the earth in them are volumes: `death_servant_masses.py`."""
    rng = np.random.default_rng(4103)
    j, bare = joints, np.random.default_rng(4003)
    skull = body_head(j, bare, 6.0, 7.0)
    for one in skull:
        one.fold[:] = np.maximum(one.fold, 0.12)
    parts = [moved(join([numbered(one, k, rng) for k, one in enumerate([*skull, *(piece for s in "lr" for piece in (*foot(j, s, bare, 1.35, (0.75, 1.15, 0.0, 1.05) if s == "l" else (1.05, 0.6, 1.2, 0.8)), *hand(j, s, 1.0, 1.45 if s == "r" else 1.15)))])]))]
    parts[0].along[:] = 0
    grime(parts[0])
    low = np.isin(parts[0].part, [BONES.index(f"{b}_{s}") for b in ("foot", "ball") for s in "lr"])
    parts[0].fold[low] = np.maximum(parts[0].fold[low], 0.38)
    # THE LIMBS. The right arm, which swings the scythe, is the heavier one.
    for s, side in (("l", 1), ("r", -1)):
        heavy = 1.42 if s == "r" else 0.92
        parts += bundle(j[f"upperarm_{s}"] + at(-side * 1.0, 0, 0.5), j[f"lowerarm_{s}"], 7 if s == "r" else 4, 3.1 * heavy, 0.52, f"upperarm_{s}", rng, 21.0, 0.16)
        parts += bundle(j[f"lowerarm_{s}"], j[f"hand_{s}"], 6 if s == "r" else 3, 2.5 * heavy, 0.48, f"lowerarm_{s}", rng, 21.0, 0.10)
        parts += bundle(j[f"thigh_{s}"] + at(0, 0, 1.0), j[f"calf_{s}"], 7, 6.6 if s == "r" else 5.6, 0.68, f"thigh_{s}", rng, 29.0, 0.06, 2 if s == "l" else 4)
        parts += bundle(j[f"calf_{s}"], j[f"foot_{s}"] + at(0, 0, 1.0), 5, 4.3 if s == "r" else 5.0, 0.66, f"calf_{s}", rng, 26.0, 0.05)
        parts.append(lump(j[f"lowerarm_{s}"], 5.6 * heavy, rng, f"lowerarm_{s}"))
        for ahead, up, size in ((0.5, -1.5, 6.4), (6.0, -4.6, 4.2)):
            parts.append(lump(j[f"foot_{s}"] + at(side * 0.8, ahead, up), size, rng, f"foot_{s}"))
    # A SKULL FOR A KNEECAP on the left, earth in the right knee.
    parts.append(dead_skull(j["calf_l"] + at(0.8, 4.6, 1.0), at(0.25, 1, 0.12), 0.62, "calf_l", roll=9))
    parts.append(lump(j["calf_r"] + at(0, 1.5, 0), 8.0, rng, "calf_r"))
    # THE HUMP: heads in the earth behind its left shoulder. Their faces are turned up, for it goes bent and is seen from above.
    middle = at(*masses.HUMP)
    for (side, ahead, up), (a, b), size, roll, dirt in (((0.62, 0.62, 0.62), (0.30, 0.12), 0.92, -16, 0.16), ((-0.42, 0.10, 1.0), (-0.22, -0.18), 1.02, 21, 0.30), ((0.55, -0.72, 0.62), (0.24, -0.48), 0.96, -30, 0.40), ((-0.62, -0.95, 0.42), (-0.30, -0.62), 0.90, 44, 0.48)):
        way = at(side, ahead, up)
        way = way / np.linalg.norm(way)
        parts.append(dead_skull(middle + way * (8.6 + rng.uniform(-0.5, 0.8)), at(a, b, 1.0), size, "spine_05", (14, 8), roll, (0, 1.0, 0), dirt))
    # A FEW LARGE POINTS break its outline: ribs of something greater than a man, broken off, all on the one side but one.
    for line, thick in (((at(13, -13, 142), at(23, -23, 153), at(30, -26, 169), at(29, -21, 186)), 2.5), ((at(8, -15, 138), at(12, -28, 147), at(14, -36, 160), at(11, -37, 171)), 2.2), ((at(17, -8, 137), at(30, -14, 143), at(39, -15, 153)), 1.9), ((at(-9, -11, 138), at(-15, -21, 145), at(-19, -25, 155)), 1.9)):
        points = spline(line, 7)
        parts.append(hung(hose(points, thick * np.array((1.0, 1.05, 0.95, 0.85, 0.70, 0.50, 0.16)), 6, BOXES["horn"], np.linspace(0.04, 0.94, 7), 0.75), "spine_05"))
        parts[-1].fold[:] = np.clip(np.repeat(np.linspace(0.62, 0.06, 7), 6).tolist() + [0.6, 0.1], 0, 1)
    # ANOTHER MAN'S HIP BONES lie over its right shoulder like a plate of armour.
    bones = hips(j, np.random.default_rng(4), 1.1, 1.0)
    plate = placed(moved(join([bones[k] for k in (0, 1, 2, 5, 6, 7, 10)])), np.eye(3), -(j["pelvis"] + at(0, 6.0, 0)))
    parts.append(hung(placed(plate, masses.turned(-64, -58, 10) * 0.92, j["upperarm_r"] + at(-1.5, -1.0, 5.0)), "clavicle_r"))
    parts[-1].fold[:] = 0.30
    # ROPE round its middle, three times and never level, and what it carries there.
    c = np.linspace(0, TAU, 13)
    back = -spine_line(j, 104.0)[1]
    for k, (z, wide, deep, tilt) in enumerate(((106.5, 8.6, 8.2, 2.2), (109.0, 8.0, 7.8, -1.6), (102.8, 13.4, 10.6, 1.5))):
        line = at(wide * np.sin(c), back + 3.8 + deep * np.cos(c), z + tilt * np.sin(c + 1.3 * k))
        parts.append(hung(hose(line, np.full(13, 0.95), 4, BOXES["rope"], 0.05 + 0.85 * (1 - np.abs(np.linspace(-1, 1, 13))), tips=False), "pelvis" if k == 2 else "spine_02"))
        parts[-1].fold[:] = 0.2
    # THE SHROUD: from the right hip across the front, long over the left leg and torn off over the right; and one behind.
    a = np.radians(np.linspace(-62, 84, 13))
    top = at(13.6 * np.sin(a), back + 4.4 + 11.0 * np.cos(a), 103.5 + 1.6 * np.sin(a * 2))
    parts.append(cloth(top, np.interp(np.linspace(0, 1, 13), (0, 0.18, 0.34, 0.48, 0.62, 0.80, 1), (21, 34, 19, 44, 63, 70, 46)), top - at(0, back + 4.4, 0) * (1, 1, 0) - (0, 0, 103.5), rng, "pelvis", "thigh_l", 0.8, 2.6, 2.8, 9, (3.0, -1.5)))
    a = np.radians(np.linspace(128, 252, 10))
    top = at(13.4 * np.sin(a), back + 4.4 + 11.0 * np.cos(a), 104.0 + 1.2 * np.cos(a * 3))
    parts.append(cloth(top, np.interp(np.linspace(0, 1, 10), (0, 0.25, 0.5, 0.7, 1), (30, 52, 40, 24, 33)), top - at(0, back + 4.4, 0) * (1, 1, 0) - (0, 0, 104.0), rng, "pelvis", "thigh_r", 0.5, 2.0, 2.6, 7))
    # AND ONE that lies on its back from the hump down to the hips.
    solid = masses.reaper_masses(j)
    parts.append(laid_cloth(j, solid, (14, 10, 5, 8), (-14, -15, -12, -6), (138, 140, 141, 141, 142, 142, 141, 139, 137), (24, 40, 52, 36, 44, 28, 46, 30, 18), rng, 2.4, 1.5))
    for x, y, z, down in ((17, -8, 144, 30), (4, 9, 122, 17), (-7, 6, 119, 22), (22, -14, 150, 26), (-13, -9, 136, 19)):
        t = np.linspace(0, 1, 6)
        parts.append(root_of(at(x + 2.4 * np.sin(t * 6 + x), y + 2.0 * np.sin(t * 5 + z), z - down * t), 0.6, "spine_05"))
    parts += scythe(j)
    return _finished(parts, rng)


def skeletal_mage(joints) -> Body:
    """One dried, narrow body in the rest of its shroud, its jaw wide open, and a broken row of hollow bones behind its neck: what the choir sings with."""
    rng = np.random.default_rng(4104)
    j, bare = joints, np.random.default_rng(4004)
    arm_ = [one for one in limbs(j, bare, 0.92) if np.isin(one.part, [BONES.index(b) for b in ("upperarm_r", "lowerarm_r", "thigh_r", "calf_r")]).all()]
    feet = {"l": (0.0, 1.0, 0.8, 1.1), "r": (1.1, 0.9, 1.15, 0.7)}
    pieces = [*body_head(j, bare, 34.0, 5.0), *(piece for s in "lr" for piece in (*foot(j, s, bare, 1.0, feet[s]), *hand(j, s, 1.0, 1.15, ("pinky",) if s == "l" else (), 0.12))), *arm_]
    parts = [moved(join([numbered(one, k, rng) for k, one in enumerate(pieces)]))]
    parts[0].along[:] = 0
    grime(parts[0])
    # ITS BACKBONE stands out behind the skin, as far as the linen leaves it bare.
    for z in np.arange(104.0, 146.0, 4.2):
        root = spine_line(j, z)
        line = np.array([root + at(0, -1.5, 0), root + at(rng.uniform(-0.4, 0.4), -6.0, -1.0), root + at(rng.uniform(-0.6, 0.6), -9.0, -2.8)])
        parts.append(hung(hose(line, np.array((1.9, 1.5, 0.5)), 5, BOXES["horn"], np.array((0.1, 0.4, 0.8)), 0.6), masses.of_height(j, z)))
        parts[-1].fold[:] = np.repeat((0.7, 0.35, 0.08), 5).tolist() + [0.7, 0.1]
    # THE PIPES: long hollow bones behind its neck, tall at the left and broken off toward the right.
    way, foot_ = [], []
    for k, (x, long, lean, back) in enumerate(((13.5, 25.0, 0.60, 0.70), (10.0, 44.0, 0.40, 0.62), (5.8, 55.0, 0.20, 0.72), (1.6, 40.0, 0.03, 0.64), (-2.6, 47.0, -0.14, 0.76), (-6.8, 23.0, -0.34, 0.66), (-10.0, 13.0, -0.62, 0.72))):
        up = at(lean, -back, 1.0)
        up = up / np.linalg.norm(up)
        base = at(x, -8.5 - 0.6 * (k % 2), 141.0 + 3.0 * np.cos(x / 7))
        thick = (1.7, 2.0, 2.3, 1.8, 2.1, 1.9, 1.6)[k]
        line = base + up * long * np.array((-0.10, 0.06, 0.45, 0.88, 1.0))[:, None] + at(0.7 * np.sin(k + np.arange(5)), 0, 0)
        one = hose(line, thick * np.array((1.5, 1.15, 0.9, 1.05, 1.15)), 6, BOXES["shaft"], np.array((0.05, 0.14, 0.42, 0.66, 0.74)) + 0.03 * k)
        one = snapped(one, line, 6, thick * (0.5 if k % 3 else 1.0), rng)
        one.fold[:] = np.repeat((0.85, 0.62, 0.30, 0.14, 0.10), 6).tolist() + [0.9, 1.0]
        parts.append(hung(one, "spine_05"))
        way.append(up), foot_.append(base)
    for high in (8.0, 10.5):
        line = np.array([foot_[k] + way[k] * (high + 0.8 * np.sin(k)) + at(0, 2.6 * (-1) ** k, 0) for k in range(7)])
        parts.append(hung(hose(line, np.full(7, 0.8), 4, BOXES["rope"], np.linspace(0.1, 0.8, 7)), "spine_05"))
        parts[-1].fold[:] = 0.35
    for x, ahead, z, size in ((8.0, -9.0, 141.0, 6.0), (-1.0, -10.5, 140.0, 5.4), (-9.0, -9.0, 139.5, 4.4)):
        parts.append(lump(at(x, ahead, z), size, rng, "spine_05"))
    # ITS SHROUD hangs from the left shoulder and the left hip. Over both shoulders it lies as a wet skin.
    solid = masses.mage_masses(j)
    parts.append(shoulder_cloth(solid, 1, (4.5, 17.5), (176, 190, 172, 186, 168, 180, 162, 174, 160), (4, -10, 12, -14, 2, -8, 14, -4, 10), rng))
    parts.append(shoulder_cloth(solid, -1, (5.5, 16.5), (150, 168, 158, 174, 150, 164, 148, 156, 140), (38, 12, 30, 4, 26, 8, 34, 20, 40), rng))
    top = np.array([at(*p) for p in ((15.5, 4.5, 146.0), (13.0, 10.0, 143.0), (9.0, 13.2, 138.0), (4.0, 14.6, 131.5), (-1.5, 14.4, 125.0), (-6.5, 12.6, 118.0), (-10.0, 10.0, 111.5), (-12.6, 6.0, 106.0))])
    fall = np.interp(np.linspace(0, 1, 19), np.linspace(0, 1, 10), (72, 60, 88, 80, 58, 70, 46, 52, 26, 34)) + rng.uniform(-3, 3, 19)
    front = cloth(spline(top, 19), fall, at(0.15, 1.0, 0.1), rng, "spine_04", "pelvis", 0.95, 3.1, 1.7, 12, (-1.0, -1.5))
    front.fold *= 0.55
    parts.append(_with_the_legs(j, front))
    a = np.radians(np.linspace(20, 196, 14))
    middle = -spine_line(j, 104.0)[1] + 4.4
    top = at(13.0 * np.sin(a), middle + 10.4 * np.cos(a), 104.5 + 1.2 * np.cos(a * 3))
    parts.append(_with_the_legs(j, cloth(top, np.interp(np.linspace(0, 1, 14), (0, 0.2, 0.4, 0.55, 0.75, 1), (50, 78, 66, 88, 72, 38)), top - at(0, middle, 0) * (1, 1, 0) - (0, 0, 104.5), rng, "pelvis", "pelvis", 0.0, 3.2, 2.6, 9, (2.0, 3.0))))
    parts.append(laid_cloth(j, solid, (-3.5, -4.5, -3.5, -5.0), (-14, -14.5, -12.5, -11), (139, 140, 141, 141, 140, 139, 137), (30, 44, 36, 50, 40, 26, 34), rng, 1.8, 1.0))
    parts.append(laid_cloth(j, solid, (15, 14.5, 12.5, 11), (3.5, 4.5, 4.0, 5.0), (139, 140, 140, 141, 140, 140, 138), (40, 52, 46, 38, 54, 42, 48), rng, 1.8, 1.0))
    # THE LEFT SLEEVE: a heavy sheet over the whole arm. On the right arm only rags are left.
    a, b = j["lowerarm_l"], j["hand_l"]
    line = np.concatenate((j["upperarm_l"] + (a - j["upperarm_l"]) * np.array((0.45, 0.75))[:, None], a + (b - a) * np.array((0.05, 0.3, 0.55, 0.8, 0.96))[:, None]))
    along = (b - a) / np.linalg.norm(b - a)
    for ahead, fall in ((3.4, (15, 26, 38, 47, 36, 44, 22)), (-3.4, (18, 22, 44, 39, 48, 30, 26))):
        beside = at(0, 1, 0) - (at(0, 1, 0) @ along) * along
        out = beside / np.linalg.norm(beside) * np.sign(ahead)
        one = cloth(line + out * abs(ahead) + at(0, 0, 1.4), fall, out, rng, "lowerarm_l", "lowerarm_l", 0.0, 2.2, 1.7, 7)
        first = np.where(np.tile(np.arange(7), 7) < 2, "upperarm_l", "lowerarm_l")
        parts.append(shared(one, first, first, 0.0))
    parts.append(hung(hose(line + at(0, 0, 1.8), np.array((3.6, 4.2, 4.6, 4.4, 4.2, 3.8, 3.2)), 7, BOXES["linen"], np.linspace(0.05, 0.6, 7), tips=False, v=(0.45, 0.95)), np.repeat(["upperarm_l"] * 2 + ["lowerarm_l"] * 5, 7).tolist()))
    parts[-1].fold[:] = np.clip(0.28 + 0.35 * noise(parts[-1].open, 4, 13), 0.05, 0.7)
    a, b = j["lowerarm_r"], j["hand_r"]
    for start, end, bone, near, thick in ((a, b, "lowerarm_r", (0.62, 0.68, 0.76, 0.84, 0.90), 2.7), (j["upperarm_r"], a, "upperarm_r", (0.30, 0.36, 0.44, 0.54, 0.60), 2.9), (j["calf_r"], j["foot_r"], "calf_r", (0.52, 0.58, 0.70, 0.82, 0.88), 3.5)):
        t = np.array(near)
        parts.append(hung(hose(start + (end - start) * t[:, None], thick * np.array((0.6, 1.1, 0.86, 1.12, 0.6))[:, None] * rng.uniform(0.84, 1.16, (5, 7)), 7, BOXES["linen"], np.linspace(0.04, 0.40, 5), tips=False, v=(0.45, 0.95)), bone))
        parts[-1].fold[:] = 0.30
    for near, long, k in ((0.66, 34.0, 0), (0.86, 21.0, 1)):
        t = np.linspace(0, 1, 6)
        root = a + (b - a) * near
        parts.append(strip(root + at(1.8 * np.sin(t * 3 + k), 1.5 * np.sin(t * 4 + 2 * k), -long * t), at(1, 0.2, 0), (4.0, 5.5, 5.5, 5.0, 4.4, 3.2), k, rng, "lowerarm_r", 0.0, "lowerarm_r"))
    # ROPE round its waist, twice and never level.
    c = np.linspace(0, TAU, 13)
    for k, (z, wide, deep, tilt) in enumerate(((106.0, 12.6, 10.0, 1.8), (108.5, 11.6, 9.4, -1.4))):
        line = at(wide * np.sin(c), middle + deep * np.cos(c), z + tilt * np.sin(c + 1.3 * k))
        parts.append(hung(hose(line, np.full(13, 0.9), 4, BOXES["rope"], 0.05 + 0.85 * (1 - np.abs(np.linspace(-1, 1, 13))), tips=False), "pelvis"))
        parts[-1].fold[:] = 0.2
    # A BAND about the brow, slipped to the left, whose ends hang down beside the open mouth and behind.
    head = j["head"] + at(*SKULL)
    turn = np.linspace(-180, 180, 15)
    band = np.stack([skull_place(turn, height, 0.5)[0] for height in (20.0, 42.0)])
    band[..., 2] += (2.6 * np.sin(np.radians(turn) + 2.6))[None]
    to_front = np.array(((0, 1.0, 0), (-1.0, 0, 0), (0, 0, 1.0)))
    parts.append(hung(placed(sheet(band, np.array((0.04, 0.29))[:, None], np.linspace(0.36, 0.95, 15)[None], BOXES["linen"]), to_front, head), "head"))
    parts[-1].fold[:] = np.clip(0.3 + 0.3 * np.sin(np.arange(30) * 1.7), 0, 0.7)
    for k, (x, ahead, long) in enumerate(((8.2, 1.0, 30.0), (7.4, -4.5, 38.0), (-2.5, -9.6, 26.0))):
        t = np.linspace(0, 1, 6)
        line = head + at(x + 1.5 * np.sin(t * 4 + k), ahead - 1.5 * np.sin(t * 2.6), 3.0 - long * t)
        parts.append(strip(line, at(0.3, 1, 0) if k < 2 else at(1, 0, 0), (4.5, 5.0, 5.0, 4.6, 4.0, 3.0), k, rng, "head", np.clip(t * 0.5, 0, 0.4), "neck_01", (0.3, 1.0)))
    for x, ahead, z, down in ((9, -8, 143, 34), (-6, 9, 121, 20), (4, 10, 119, 16), (13, 3, 108, 30)):
        t = np.linspace(0, 1, 6)
        parts.append(root_of(at(x + 2.0 * np.sin(t * 6 + x), ahead + 1.6 * np.sin(t * 5 + z), z - down * t), 0.55, masses.of_height(j, z)))
    return _finished(parts, rng)


def _with_the_legs(joints, one: Body) -> Body:
    """What of a long cloth hangs below the hips goes with the leg beside it, the more the lower it hangs."""
    hips_, z = joints["pelvis"][2], one.open[:, 2]
    low = np.clip((hips_ + 3 - z) / 58, 0, 0.8)
    mine = z < hips_ + 3
    leg = np.where(one.open[:, 0] > 0, BONES.index("thigh_l"), BONES.index("thigh_r"))
    # NEAR THE MIDDLE both legs pull at it, so there it goes with neither.
    one.part[mine], one.late[mine] = BONES.index("pelvis"), leg[mine]
    one.sway[mine] = (low * np.clip(np.abs(one.open[:, 0]) / 9, 0.25, 1))[mine]
    return one


def _spine_share(joints, z):
    """The two bones of the back a height lies between, and how far it is toward the upper one."""
    names = ("pelvis", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01")
    middle = [joints[n][2] + 3 for n in names]
    k = int(np.clip(np.searchsorted(middle, z) - 1, 0, len(names) - 2))
    return names[k], names[k + 1], float(np.clip((z - middle[k]) / (middle[k + 1] - middle[k]), 0, 1))


def _finished(parts, rng) -> Body:
    """The bones keep their numbers, and everything put on them gets the next ones: so all of it can fall apart."""
    last = int(np.floor(parts[0].phase.max())) + 1
    one = join([parts[0], *(numbered(one, last + k, rng) for k, one in enumerate(parts[1:]))])
    # BONE AND IRON do not wave: only linen, hair and rope know how far along they are.
    hard = [BOXES[k] for k in ("shaft", "skull", "teeth", "horn", "iron", "blade")]
    for face, places in zip(one.faces, one.places, strict=True):
        u, v = np.mean(places, axis=0)
        if any(x <= u <= x + w and y <= v <= y + h for x, y, w, h in hard):
            one.along[list(face)] = 0
    return one


#: Of one servant with its solid pieces. What each volume may have of it stands in `death_servant_masses.py`.
MOST_TRIANGLES = 15000
MODELS = {"BarrowGuard": barrow_guard, "Husk": husk, "BoneReaper": bone_reaper, "SkeletalMage": skeletal_mage}


# what is photographed -------------------------------------------------------------------------------------------------------------------


def flat_skin(box, wide, high, across=8, up=8) -> Body:
    x, y = np.linspace(-wide / 2, wide / 2, across), np.linspace(-high / 2, high / 2, up)
    corners = np.stack(np.broadcast_arrays(x[:, None], y[None], 0.0), -1)
    return graves.facing(corners, (x[:, None] + wide / 2) / wide, (y[None] + high / 2) / high, BOXES[box], (0, 0, 1))


#: Three directions at right angles, none along an axis: noise laid along its own grid shows as small squares.
ASLANT = np.linalg.qr(np.array(((0.62, 0.35, 0.70), (-0.51, 0.86, 0.12), (0.33, -0.44, 0.83))))[0]


def _flat(wide, high, many, more):
    u, v = (k.ravel() for k in np.meshgrid(np.linspace(0, 1, many), np.linspace(0, 1, more), indexing="ij"))
    return u, v, np.stack((u * wide, v * high, 0 * u), -1), _open_grid(many, more)


#: The dried skin and the buried bone lie in the picture as flat pieces of this many centimetres.
TILE = (57.0, 28.5)


def fine_hide(across=1200, up=600):
    """Dried skin: drawn into cords over what lies under it, split, hard as leather."""
    _, _, at_, faces = _flat(*TILE, across, up)
    lie = at_ @ ASLANT
    cords = ridges(at_ * (0.42, 1, 1) @ ASLANT + 0.8 * noise(lie, 5, 410)[:, None], 3.0, 411, 3)
    fine = ridges(lie, 0.8, 412, 2)
    split = step(ridges(at_ * (0.35, 1, 1) @ ASLANT, 7.5, 413, 1), 0.955, 0.99) * step(noise(lie, 7, 414), -0.1, 0.25)
    knots = np.clip(noise(lie, 1.7, 415), 0, 1)
    lift = 0.62 * (cords - 0.6) + 0.13 * fine + 0.24 * knots - 0.6 * split
    corners = at_ + np.stack((0 * lift - TILE[0] / 2, 0 * lift - TILE[1] / 2, lift), -1)
    return corners, faces, {"open": np.clip(1 - 1.7 * np.clip(0.55 - cords, 0, 1) - 0.95 * split, 0, 1), "rim": np.clip(step(cords, 0.70, 0.93) + 0.5 * knots, 0, 1), "wet": step(noise(lie, 9, 416) + 0.4 * noise(lie, 3, 417), 0.0, 0.5), "inside": split}


def fine_buried_bone(across=1200, up=600):
    """Old bone with no beginning and no end: pits full of black earth, long cracks, flakes gone, small roots grown fast to it."""
    _, _, at_, faces = _flat(*TILE, across, up)
    lie = at_ @ ASLANT
    grain = ridges(at_ * (0.16, 1, 1) @ ASLANT, 0.9, 481, 3)
    crack = step(ridges(at_ * (0.30, 1, 1) @ ASLANT + 0.5 * noise(lie, 4, 482)[:, None], 5.5, 483, 2), 0.90, 0.975) * step(noise(lie, 9, 484), -0.2, 0.15)
    pits = np.clip(noise(lie, 0.9, 485) + 0.55 * noise(lie, 0.42, 486) - 0.22, 0, 1) * step(noise(lie, 6, 487), -0.35, 0.3)
    flaked = step(noise(at_ * (0.5, 1, 1) @ ASLANT, 4.6, 488) + 0.35 * noise(lie, 1.1, 489), 0.30, 0.37)
    roots = step(ridges(lie + 1.4 * noise(lie, 4, 490)[:, None], 6.5, 491, 1), 0.972, 0.993) * step(noise(lie, 8, 492), 0.05, 0.3)
    earth = step(noise(lie, 5.2, 493) + 0.55 * noise(lie, 1.9, 494) + 0.25 * noise(lie, 0.7, 495), 0.12, 0.42)
    lift = 0.10 * (grain - 0.6) - 0.45 * crack - 0.42 * pits - 0.13 * flaked + 0.20 * roots + 0.16 * noise(lie, 3.2, 496) + 0.10 * earth
    corners = at_ + np.stack((0 * lift - TILE[0] / 2, 0 * lift - TILE[1] / 2, lift), -1)
    return corners, faces, {"open": np.clip(1 - 1.3 * crack - 1.3 * pits, 0, 1), "rim": step(grain, 0.62, 0.9), "wet": np.clip(earth + roots, 0, 1), "inside": flaked}


def shroud_cover(x, down):
    """Where the servants' linen is, above nought: `x` centimetres from the left of all of it, `down` from its upper end."""
    here = np.stack((x, down, 0 * x), -1)
    wide = CLOTH_SIZE[0] / CLOTH
    border = CLOTH * wide
    left, right = np.where(x < border, x, x - border - 0.7), np.where(x < border, border - 0.7 - x, wide - x)
    rag = 1.0 + 1.0 * noise(np.stack((0 * x + 9 * (x < border), down, 0 * x), -1), 8, 21) + 0.6 * noise(np.stack((0 * x, down, 0 * x), -1), 2.2, 22)
    sides = np.minimum(left, right) - np.where(x < border, 0.35 * rag, 0.9 * rag)
    # THE HEM: gone in large bites, and long slits run up from it.
    bite = 4.0 + 7.0 * np.clip(noise(here * (1, 0, 0), 8.0, 23) + 0.35, 0, 1) + 2.5 * np.abs(noise(here * (1, 0, 0), 2.4, 24)) + 2.0 * np.abs(noise(here * (1, 0, 0), 0.7, 25))
    cover = np.minimum(sides, (CLOTH_SIZE[1] - bite - down) * 0.6)
    for k, (where, long, broad) in enumerate(((5.5, 31, 1.6), (12.5, 18, 2.6), (18.5, 44, 1.3), (25.5, 24, 2.4), (31.0, 13, 1.7), (42.5, 26, 1.2))):
        up = down - (CLOTH_SIZE[1] - long)
        aside = np.abs(x - where - 1.5 * noise(here, 9, 30 + k) - 0.4 * noise(here, 1.6, 40 + k))
        cover = np.where(up > 0, np.minimum(cover, aside - broad * np.clip(up / long, 0, 1) ** 0.8), cover)
    lie = shapes.frayed(here * (1, 0.6, 1), 3.4)
    holes = noise(lie, 5.0, 27) + 0.45 * noise(lie, 1.6, 28)
    cover = np.minimum(cover, (0.80 - holes) * 4)
    thread = 0.10 - np.abs((x * 1.15 + 0.5 * noise(here * (0, 1, 0), 8, 29)) % 1.0 - 0.5)
    kept = (sides > -0.2) & (cover > -2.6 * np.abs(noise(here * (1, 0.1, 0), 1.0, 31)))
    return np.maximum(cover, np.where(kept, thread * 3, -1))


def fine_shroud(across=900, down=1800):
    """The servants' linen: a broad piece and a narrow one beside it, coarse, stained where it lay on the dead, black toward its hem."""
    v, u = (k.ravel() for k in np.meshgrid(np.linspace(0, 1, down), np.linspace(0, 1, across), indexing="ij"))
    wide = CLOTH_SIZE[0] / CLOTH
    x, far = u * wide, (1 - v) * CLOTH_SIZE[1]
    here = np.stack((x, far, 0 * x), -1)
    cover = shroud_cover(x, far)
    weave = 0.5 * np.sin(x * TAU / 0.62 + 0.8 * noise(here, 3, 121)) + 0.5 * np.sin(far * TAU / 0.75 + 0.8 * noise(here, 3, 122))
    crease = ridges(here * (1, 0.30, 1) @ ASLANT, 4.6, 123, 3)
    slub = np.clip(noise(here * (0.12, 1, 1), 0.6, 124), 0, 1) + np.clip(noise(here * (1, 0.12, 1), 0.6, 125), 0, 1)
    corners = np.stack((x - wide / 2, 0.55 * (crease - 0.6) + 0.03 * weave + 0.08 * slub, -far), -1)
    frayed = np.exp(-np.clip(cover, 0, 9) / 0.5)
    stain = np.clip(step(noise(here, 13, 126) + 0.5 * noise(here, 4, 127), 0.0, 0.45) + step(far + 9 * noise(here, 8, 128), 66, 98), 0, 1)
    return corners, _open_grid(down, across), {"open": np.clip(1 - 1.2 * np.clip(0.55 - crease, 0, 1) + 0.05 * weave, 0, 1), "rim": np.clip(0.8 * step(crease, 0.7, 0.95) + 0.4 * frayed, 0, 1), "wet": stain, "edge": np.clip(0.5 + 2.5 * cover, 0, 1)}


def shroud_skin() -> Body:
    """Seen from +y, where the fine one's front is."""
    wide = CLOTH_SIZE[0] / CLOTH
    x, z = np.linspace(-wide / 2, wide / 2, 5), np.linspace(-CLOTH_SIZE[1], 0, 9)
    corners = np.stack(np.broadcast_arrays(x[None], 0.0, z[:, None]), -1)
    return sheet(corners, (x[None] + wide / 2) / wide, (z[:, None] + CLOTH_SIZE[1]) / CLOTH_SIZE[1], BOXES["linen"], flip=True)


def fine_plate(many=900):
    """Sheet iron, 40 cm each way: beaten, eaten through in places, rust standing off in scales."""
    u, v, at_, faces = _flat(40, 40, many, many)
    lie = at_ @ ASLANT
    dents = noise(lie, 5.5, 421) + 0.4 * noise(lie, 2.2, 422)
    scale = step(noise(lie, 3.4, 423) + 0.5 * noise(lie, 1.2, 424) + 0.25 * noise(lie, 0.5, 425), -0.12, 0.08)
    pits = np.clip(noise(lie, 0.8, 426) + 0.4 * noise(lie, 0.4, 427) - 0.35, 0, 1)
    scratch = step(ridges(at_ @ np.array(((0.9, 0.4, 0), (-0.4, 0.9, 0), (0, 0, 1.0))) * (0.06, 1, 1) @ ASLANT, 1.8, 428, 2), 0.93, 0.99)
    corners = at_ + np.stack((0 * u - 20, 0 * u - 20, 0.24 * dents + 0.09 * scale - 0.30 * pits - 0.05 * scratch), -1)
    return corners, faces, {"open": np.clip(1 - 1.4 * pits, 0, 1), "rim": np.maximum(step(dents, 0.25, 0.8) * (1 - scale), 0.7 * scratch * (1 - scale)), "iron": scale, "wet": 0 * u}


def fine_blade(many=1000):
    """Both halves of the scythe's blade above each other: black iron with pits, rust in patches, and an edge ground on a stone where it is still whole."""
    u, v, at_, faces = _flat(BLADE_HALF, BLADE_HALF, many, many)
    _, _, along, wide = blade_outline()
    half = along[np.flatnonzero(along <= BLADE_HALF - 0.5)[-1]]
    far = u * BLADE_HALF - 0.4 + (v > 0.5) * half
    deep = (v % 0.5) * BLADE_HALF - 0.4
    lie = np.stack((far, deep, 0 * u), 1) @ ASLANT
    fine = 0.6 * noise(lie, 1.0, 461) + 0.4 * noise(lie, 0.45, 462)
    from_edge = np.interp(far, along, wide) - deep
    band = 0.62 + 0.55 * noise(np.stack((far, 0 * far, 0 * far), 1) @ ASLANT, 3.6, 463) + 0.30 * fine
    ground = step(band - from_edge, -0.12, 0.12) * step(noise(lie, 4.4, 464) + 0.4 * noise(lie, 1.3, 465), -0.42, -0.22)
    rust = step(noise(lie, 6.5, 466) + 0.55 * noise(lie, 2.3, 467) + 0.75 * fine, 0.02, 0.62) * (1 - ground)
    pits = np.clip(noise(lie, 0.75, 468) + 0.5 * noise(lie, 1.8, 469) - 0.42, 0, 1)
    beaten = noise(lie, 4.0, 470)
    strokes = ridges(np.stack((far * 0.9 + deep * 0.5, 3 * deep, 0 * u), 1) @ ASLANT, 0.8, 471, 2)
    lift = 0.10 * beaten + 0.10 * rust * (0.6 + fine) - 0.28 * pits * (1 - ground) - 0.05 * ground + 0.02 * strokes * ground
    corners = at_ + np.stack((0 * u - BLADE_HALF / 2, 0 * u - BLADE_HALF / 2, lift), -1)
    return corners, faces, {"open": np.clip(1 - 1.3 * pits * (1 - ground), 0, 1), "rim": ground * np.clip(0.55 + 0.6 * strokes - 0.3, 0.2, 1), "iron": rust, "edge": ground, "wet": step(beaten + fine, 0.1, 0.8)}


def fine_stone(many=1000):
    """The lid of a grave, 60 by 90 cm: a worn border, lines that were letters once, cracks, lichen."""
    u, v, at_, faces = _flat(60, 60, many, many)
    lie = at_ * (1, 1.5, 1) @ ASLANT
    rough = noise(lie, 7, 431) + 0.5 * noise(lie, 2.4, 432) + 0.3 * noise(lie, 0.8, 433)
    crack = step(ridges(lie + 2.2 * noise(lie, 8, 434)[:, None], 21, 435, 1), 0.965, 0.993)
    near = np.minimum(np.minimum(u, 1 - u) * 60, np.minimum(v, 1 - v) * 90) + 0.5 * noise(lie, 5, 436)
    border = np.exp(-(((near - 6.0) / 0.55) ** 2)) + 0.6 * np.exp(-(((near - 7.8) / 0.4) ** 2))
    # LETTERS that nobody can read any more: short strokes, each at a slant of its own, in rows.
    row, place = np.floor(v * 11), u * 26
    slot = np.floor(place)
    lean = np.sin(slot * 12.9898 + row * 78.233) * 43758.5453 % 1.0
    stroke = np.abs(place - slot - 0.5 - (lean - 0.5) * 1.1 * ((v * 11) % 1 - 0.5)) - 0.10
    letters = step(-stroke, -0.06, 0.02) * step(-np.abs((v * 11) % 1 - 0.5), -0.34, -0.26) * (lean > 0.30) * (u > 0.22) * (u < 0.78) * (v > 0.28) * (v < 0.84)
    worn = step(noise(lie, 15, 438), -0.3, 0.4)
    lift = 0.35 * rough - 1.0 * crack - 0.7 * border * worn - 0.5 * letters * worn
    corners = at_ + np.stack((0 * u - 30, 0 * u - 30, lift), -1)
    return corners, faces, {"open": np.clip(1 - 0.9 * crack - 0.6 * border * worn - 0.55 * letters * worn, 0, 1), "rim": step(rough, 0.3, 0.9), "wet": step(noise(lie, 10, 439) + 0.6 * noise(lie, 2.2, 440), 0.25, 0.65), "inside": 0 * u}


def fine_earth(across=900, up=450):
    """Black grave earth with small stones and roots, 40 by 20 cm."""
    u, v, at_, faces = _flat(40, 20, across, up)
    lie = at_ @ ASLANT
    clods = ridges(lie, 3.0, 441, 3)
    grains = noise(lie, 0.7, 442) + 0.5 * noise(lie, 0.35, 443)
    stones = step(noise(lie, 1.5, 444), 0.55, 0.68)
    roots = step(ridges(lie + 1.5 * noise(lie, 5, 445)[:, None], 5.5, 446, 1), 0.975, 0.995)
    corners = at_ + np.stack((0 * u - 20, 0 * u - 10, 0.8 * (0.6 - clods) + 0.18 * grains + 0.3 * stones + 0.18 * roots), -1)
    return corners, faces, {"open": np.clip(1.15 - 0.9 * clods, 0, 1), "rim": np.maximum(stones, roots), "wet": 0 * u, "inside": 0 * u}
