"""The cuirass's ornament on the breastplate's own surface: borders, the crest and the wear, as pictures a material reads.

    python tools/models/cuirass_ornament.py <folder outside the repository> [beast|tower|raven ...]

The breastplate is a net of points (`player_armour.breast_net`), and `flat` gives every point its length and width on
the plate in centimetres: the ornament lives there, so it goes along when the plate is laid on another body. The left
half is drawn and mirrored at the middle ridge, as a smith would; the crest and the wear are not mirrored. The folder
must hold `places.json`, the body's places (`player_cuirass_sheet.py -- <folder> places` writes it). Written for each
crest: breast_<crest>_colour.png, _surface.png, _height.png and breast_<crest>.npz (the plate's places in the picture
and the crest's coarse relief as real geometry).
"""

from __future__ import annotations

import json
import math
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import crests  # noqa: E402
import ornament  # noqa: E402
import player_armour  # noqa: E402

ACROSS = 4096            # the breast's picture is this many points wide (the chest may have 4096)
RIM = 0.4                # the rolled edge hides this much of the plate's border, cm
BORDER = 1.8             # the etched border at the neck and the arm openings, cm (3.7 until 2027-01-01: the owner, "everything looks a bit too... cartoony")
LOW = 1.5                # the border along the lower edge
CREST_UNDER = 5.0        # the crest hangs this far under the plate's upper edge in the middle, cm
FRAME = 1.4              # the two bands from the arm openings down to the middle of the waist, which frame the crest
FRAME_AT = 15            # which point of the upper edge, counted from the middle ridge, those bands start under
CREST = "beast"          # THE CREST OF THE PLAYER'S SET: chosen by the project owner on 2026-12-30 ("Horned beast")
SEEDS = {"neck": 11, "low": 37, "frame": 23, "wear": 5}


def flat(points):
    """A net's own coordinates in cm: (u along each row from the middle column, v up each column from the lower edge)."""
    middle = points.shape[0] // 2
    u = np.vstack((np.zeros((1, points.shape[1])), np.cumsum(np.linalg.norm(np.diff(points, axis=0), axis=2), 0)))
    v = np.hstack((np.zeros((points.shape[0], 1)), np.cumsum(np.linalg.norm(np.diff(points, axis=1), axis=2), 1)))
    return u - u[middle], v


def on_plate(points, out, u, v, where, columns=10):
    """Flat places [k, 2] as places on the plate and the outward direction there: ([k, 3], [k, 3])."""
    middle, rows = points.shape[0] // 2, points.shape[1]
    corners = []
    for i in range(middle - columns, middle + columns):
        for j in range(rows - 1):
            corners += [((i, j), (i + 1, j), (i + 1, j + 1)), ((i, j), (i + 1, j + 1), (i, j + 1))]
    index = np.array(corners)                                             # [t, 3, 2]
    flat_ = np.stack((u, v), -1)[index[..., 0], index[..., 1]]            # [t, 3, 2]
    a, e0, e1 = flat_[:, 0], flat_[:, 1] - flat_[:, 0], flat_[:, 2] - flat_[:, 0]
    den = e0[:, 0] * e1[:, 1] - e1[:, 0] * e0[:, 1]
    rel = where[:, None, :] - a[None]
    w1 = (rel[..., 0] * e1[None, :, 1] - e1[None, :, 0] * rel[..., 1]) / den
    w2 = (e0[None, :, 0] * rel[..., 1] - rel[..., 0] * e0[None, :, 1]) / den
    weights = np.stack((1 - w1 - w2, w1, w2), -1)                         # [k, t, 3]
    best = weights.min(-1).argmax(1)
    weights = weights[np.arange(len(where)), best]
    place = (points[index[best][..., 0], index[best][..., 1]] * weights[..., None]).sum(1)
    away = (out[index[best][..., 0], index[best][..., 1]] * weights[..., None]).sum(1)
    return place, away / np.linalg.norm(away, axis=1, keepdims=True)


def boss(sheet, at, size=1.0):
    """Where the two halves of a border meet: a small rose of four leaves on a round, so no slit is left between them."""
    ornament.blob(sheet, at, 1.05 * size, 1.05 * size, 1.3, power=0.2)
    for k in range(8):
        ornament.leaf(sheet, at, k * math.pi / 4 + math.pi / 8, (0.98 if k % 2 == 0 else 0.7) * size, 0.5 * size, 1.5, base=1.2, lobes=0)
    ornament.blob(sheet, at, 0.26 * size, 0.26 * size, 1.6, base=2.2)
    ornament.cut(sheet, np.array(at) + 0.95 * size * np.stack((np.cos(np.linspace(0, 6.3, 50)), np.sin(np.linspace(0, 6.3, 50))), 1), 0.06, 0.5)


def seat(sheet, at, r: float) -> bool:
    """The room a corner's or a round field's own motif stands in: a sunk round inside a gold line and a row of beads. It
    takes its room before a border is laid. False when it lies off the sheet."""
    at = np.asarray(at, dtype=float)
    got = sheet.box(at[0] - r, at[1] - r, at[0] + r, at[1] + r)
    if got is None:
        return False
    part, x, y = got
    inside = np.hypot(x - at[0], y - at[1]) < r
    sheet.h[part] = np.where(inside, -ornament.SUNK, sheet.h[part])
    sheet.ground[part] = np.where(inside, 1.0, sheet.ground[part])
    sheet.gold[part] = np.where(inside, 0.0, sheet.gold[part])
    sheet.taken[part] |= inside
    turn = np.linspace(0, 2 * math.pi, 70)
    ornament.wire(sheet, at + (r - 0.06) * np.stack((np.cos(turn), np.sin(turn)), 1), 0.1, 1.3)
    ornament.beads(sheet, at + (r - 0.3) * np.stack((np.cos(turn), np.sin(turn)), 1), 0.07, 0.24, 0.9)
    return True


#: a broad gilded face turned to the light is far brighter than a wire's: a leaf's lobe is gilded this thinly, a rose's
#: petal, its rim
PETAL_GOLD = (0.62, 0.42, 0.72)


def petal(sheet, foot, angle: float, long: float, wide: float, high: float = 1.5, leaf: bool = True) -> None:
    """A round petal or a leaf's round lobe from its foot: a low dished body inside a raised rolled rim, with a sunk
    middle groove. A LEAF's lobe has three pairs of side veins as well; a rose's petal has none (the coordinator,
    2026-12-30: "a heraldic rose's petal has one middle groove and a rolled rim") and is gilded more thinly still, to the
    old gold of the scrolls beside it. NOT ONE SMOOTH ROUND MASS: a gilded egg has no groove for the dark to lie in, the wear makes
    all of it a worn crest, and it stood on the plate as pale as ivory beside the old gold of the scrolls."""
    out, across = np.array((math.cos(angle), math.sin(angle))), np.array((-math.sin(angle), math.cos(angle)))
    middle = foot + 0.5 * long * out
    ornament.blob(sheet, middle, 0.5 * long, 0.5 * wide, 0.55 * high, angle=angle, power=0.25, gold=PETAL_GOLD[0 if leaf else 1])
    turn = np.linspace(0, 2 * math.pi, 48)
    rim = middle + 0.5 * (long - 0.16 * wide) * np.cos(turn)[:, None] * out + 0.42 * wide * np.sin(turn)[:, None] * across
    ornament.wire(sheet, rim, 0.08 * wide, 0.6 * high, base=0.4 * high, gold=1.0 if leaf else PETAL_GOLD[2])
    ornament.cut(sheet, foot + np.linspace(0.2, 0.8, 12)[:, None] * long * out, 0.1 * wide, 0.5)
    for share in (0.36, 0.52, 0.68) if leaf else ():
        for side in (-1.0, 1.0):
            vein = math.cos(0.9) * out + side * math.sin(0.9) * across
            ornament.cut(sheet, foot + share * long * out + np.linspace(0.02, 0.26, 6)[:, None] * wide * vein, 0.07 * wide, 0.4)


def acanthus(sheet, at, toward, size=1.0):
    """A corner's own motif, where a border turns and its leaves would be stretched: one broad leaf of three ROUND lobes
    over two scrolls, on a sunk round inside a gold line. Until 2026-12-30 a fan of seven pointed leaves stood here, and
    everybody read a cannabis leaf in it (the coordinator, 22:19): no fan of narrow pointed leaves from one foot."""
    at = np.asarray(at, dtype=float)
    if not seat(sheet, at, 2.05 * size):
        return
    way = math.atan2(toward[1], toward[0])
    foot = at - 1.05 * size * np.array((math.cos(way), math.sin(way)))
    for lean, long, wide in ((0.95, 1.85, 1.3), (-0.95, 1.85, 1.3), (0.0, 2.5, 1.55)):       # the middle lobe lies over the two beside it
        petal(sheet, foot, way + lean, long * size, wide * size)
    for side in (-1.0, 1.0):                                              # the two scrolls the leaf stands on
        phi = np.linspace(0.0, 3.6 * math.pi, 60)
        centre = foot + 0.52 * size * np.array((math.cos(way + side * 2.2), math.sin(way + side * 2.2)))
        spiral = centre + (0.42 * size * (1 - 0.8 * phi / phi[-1]))[:, None] * np.stack((np.cos(way + side * (0.6 - phi)), np.sin(way + side * (0.6 - phi))), 1)
        ornament.wire(sheet, spiral, np.linspace(0.11, 0.05, 60), 1.4)
    ornament.blob(sheet, foot, 0.3 * size, 0.3 * size, 2.0)


def rose(sheet, at, size=1.0):
    """A round field's own motif: a rosette of eight ROUND petals round a raised boss, on a sunk round inside a gold line.
    A ram's head seen from the side was tried in its place on 2026-12-30: near it read, but from the game's camera, where
    the field is 14 points across, it was a hook, and the rosette is still a flower there."""
    at, r = np.asarray(at, dtype=float), 2.05 * size
    if not seat(sheet, at, r):
        return
    for k in range(8):
        out = np.array((math.cos(k * math.pi / 4), math.sin(k * math.pi / 4)))
        petal(sheet, at + 0.2 * r * out, k * math.pi / 4, 0.67 * r, 0.44 * r, leaf=False)
    turn = np.linspace(0, 2 * math.pi, 50)
    ornament.blob(sheet, at, 0.27 * r, 0.27 * r, 1.2, power=0.2)          # the boss's foot: no slit between the petals' roots
    ornament.wire(sheet, at + 0.25 * r * np.stack((np.cos(turn), np.sin(turn)), 1), 0.035 * r, 1.0, base=1.0, twist=0.12 * r)
    ornament.blob(sheet, at, 0.2 * r, 0.2 * r, 1.6, base=1.2)
    for k in range(8):                                                    # the boss is chased: eight grooves from its middle
        out = np.array((math.cos((k + 0.5) * math.pi / 4), math.sin((k + 0.5) * math.pi / 4)))
        ornament.cut(sheet, at + np.linspace(0.05, 0.17, 6)[:, None] * r * out, 0.025 * r, 0.45)


def corner_of(line):
    """Where a line turns most sharply: (the point, the direction to the right of the way it runs there)."""
    way = np.diff(line, axis=0)
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    k = int(np.argmax(1.0 - (way[:-3] * way[3:]).sum(1))) + 2          # the turn over three steps: a rounded corner has no single kink
    along = line[k + 1] - line[k - 1]
    along /= np.linalg.norm(along)
    return line[k], np.array((along[1], -along[0]))


def half_sheet(u, v, step, frame: bool, seed: int = 0):
    """A plate's left half with its borders: (field, the plate's own area in it)."""
    middle = u.shape[0] // 2
    sheet = ornament.Field(float(u.max()) + 0.3, float(v.max()) + 0.3, step)
    top = np.stack((u[middle:, -1], v[middle:, -1]), 1)
    low = np.stack((u[middle:, 0], v[middle:, 0]), 1)
    side = np.stack((u[-1], v[-1]), 1)
    outline = np.vstack(([(-0.5, 0.0)], low, side[1:], top[::-1][1:], [(-0.5, top[0, 1])]))
    area = ornament.Field(sheet.wide, sheet.tall, step)
    ornament.shape(area, outline, 1.0, step, gold=1.0)
    if frame:                                                             # the breast: the border turns at the shoulder, and has a motif of its own there
        corner, inward = corner_of(top)
        acanthus(sheet, corner + inward * (RIM + 0.5 * BORDER + 0.35), -inward, 0.62)
    for line, wide, name, inner, inset in ((top, BORDER, "neck", -1.0, RIM), (low, LOW, "low", 1.0, 0.12)):
        long = float(np.hypot(*np.diff(line, axis=0).T).sum())
        ornament.lay(sheet, ornament.etched(long, wide, SEEDS[name] + seed, step=step), crests.curve(line, 2), inner=inner, inset=inset)      # its corners cut round
    if frame:
        line = np.array(((0.0, 0.6), top[FRAME_AT] - (0.0, RIM)))        # they rise out of the lower border, clear of the crest's bed
        ornament.lay(sheet, ornament.etched(float(np.hypot(*(line[1] - line[0]))), FRAME, SEEDS["frame"] + seed, step=step), line, inner=1.0)
    return sheet, area.gold > 0.5


#: the breast's emblem: its middle stands this much further out than its relief, cm; its gold is this much lighter where
#: its relief is higher than these shares of its highest point
CREST_OUT, CREST_LIGHTER, CREST_RAISED = 0.7, 0.25, (0.2, 0.5)
SEAM = 0.17     # a laid border begins this far from the plate's middle line, cm: what lies there is drawn on from beside it


def bedded(sheet, crest, corner, rng):
    """The crest's bed: a sunk, blackened, punched field that follows its outline, inside a thin raised line of gold."""
    r0, c0 = int(round(corner[1] / sheet.step)), int(round(corner[0] / sheet.step))
    here = np.zeros(sheet.h.shape, np.float32)
    here[r0:r0 + crest.h.shape[0], c0:c0 + crest.h.shape[1]] = crest.gold > 0.3
    near = ornament.blur(here, 0.42 / sheet.step)
    bed, line = near > 0.1, ornament.step(0.035, 0.065, near) * (1.0 - ornament.step(0.085, 0.115, near))
    dots = ornament.blur((ornament.grain(sheet.h.shape, 2.2, rng) > 1.15).astype(np.float32), 1)
    sheet.h = np.where(bed, -ornament.SUNK - 0.14 * dots, np.where(line > 0, np.maximum(sheet.h, 0.0) * (1 - line) + 1.0 * line, sheet.h))
    sheet.ground = np.where(bed, 1.0, sheet.ground * (1 - line)).astype(np.float32)
    sheet.gold = np.where(bed, 0.0, np.maximum(sheet.gold * (1 - line), line)).astype(np.float32)
    sheet.taken |= bed | (line > 0)


def plate(points, out, name, folder: pathlib.Path, across: int, crest=None, frame=False, rivets=(), seed=0) -> dict:
    """One plate of the trunk: its pictures and, in <name>.npz, its places in them and the crest's relief."""
    u, v = flat(points)
    wide, tall = float(u.max()) + 0.3, float(v.max()) + 0.3
    step = 2 * wide / across
    middle = u.shape[0] // 2
    half, area = half_sheet(u, v, step, frame, seed)
    sheet, inside = half.mirrored(), np.hstack((area[:, ::-1], area))
    seam, near = sheet.h.shape[1] // 2, math.ceil(SEAM / step)             # a border's two halves meet without a slit across its bead and its rope
    for layer in (sheet.h, sheet.gold, sheet.ground, sheet.taken):
        layer[:, seam - near:seam] = layer[:, seam - near - 1:seam - near]
        layer[:, seam:seam + near] = layer[:, seam + near:seam + near + 1]
    top = float(v[middle, -1])
    boss(sheet, (wide, top - RIM - 0.5 * BORDER - 0.1), 0.62)
    boss(sheet, (wide, 0.12 + 0.5 * LOW), 0.55)
    size = np.array((2 * wide, tall))
    kept = {"uv": (np.stack((u, v), -1) + (wide, 0.0)) / size}
    said = {}
    if crest:
        made = crests.CRESTS[crest](step=step)
        low = top - CREST_UNDER - made.tall
        corner = (wide - 0.5 * made.wide, low)
        bedded(sheet, made, corner, np.random.default_rng(SEEDS["wear"] + seed))
        # the crest: its coarse form is real geometry, its fine form stays in the height
        lattice, high, keep = crests.relief(made, like=crests.CRESTS[crest]())      # the same net on every body
        rows, cols = np.mgrid[0:made.h.shape[0], 0:made.h.shape[1]].astype(np.float32)
        cell_y, cell_x = made.tall / (high.shape[0] - 1), made.wide / (high.shape[1] - 1)
        at_r, at_c = (rows + 0.5) * step / cell_y, (cols + 0.5) * step / cell_x
        used = np.zeros(high.shape, bool)
        for part in ((slice(None, -1), slice(None, -1)), (slice(1, None), slice(None, -1)), (slice(None, -1), slice(1, None)), (slice(1, None), slice(1, None))):
            used[part] |= keep
        # what the net shows is ROUNDED by its smooth shading, so the height keeps the difference to a rounded net: no plaid of cells
        coarse = ornament.blur(ornament.sample(np.where(used, high, 0.0).astype(np.float32), at_r, at_c), 0.5 * cell_x / step)
        fine = ornament.Field(made.wide, made.tall, step)
        fine.h, fine.gold, fine.ground = made.h - coarse, made.gold, made.ground
        ornament.set_in(sheet, fine, corner)
        where = lattice.reshape(-1, 2) + (-0.5 * made.wide, low)
        place, away = on_plate(points, out, u, v, where)
        columns = high.shape[1]
        faces = [(r * columns + c, r * columns + c + 1, (r + 1) * columns + c + 1, (r + 1) * columns + c) for r, c in zip(*np.where(keep), strict=True)]
        # THE EMBLEM'S MIDDLE STANDS `CREST_OUT` FURTHER OUT than its own relief has it, falling to nothing at its outline: from
        # the game's camera at 8 m it nearly vanished on the breast (the coordinator, 2026-12-30 22:19). Its size is unchanged
        across, down = np.linspace(-1.0, 1.0, high.shape[1])[None, :], np.linspace(-1.0, 1.0, high.shape[0])[:, None]
        dome = CREST_OUT * ornament.step(0.5, 0.95, ornament.blur(used.astype(np.float32), 2.0)) * (1.0 - 0.45 * across ** 2) * (1.0 - 0.45 * down ** 2)
        kept.update(crest=place + away * ((high + 10.0 * dome).reshape(-1, 1) / 10.0 + 0.04), crest_uv=(where + (wide, 0.0)) / size, faces=np.array(faces))
        said.update({"crest cm": (round(made.wide, 1), round(made.tall, 1)), "crest triangles": 2 * len(faces), "crest highest mm": round(float(made.h.max()), 1)})
    spots = [(u[i, j] + wide, v[i, j]) for i, j in rivets]
    layers = ornament.worn(sheet, SEEDS["wear"] + seed, inside, spots=spots)
    if crest:                                                             # its gold is one step lighter on its raised parts
        r0, c0 = int(round(corner[1] / step)), int(round(corner[0] / step))
        part = (slice(r0, r0 + made.h.shape[0]), slice(c0, c0 + made.h.shape[1]))
        raised = ornament.step(*CREST_RAISED, made.h / float(made.h.max())) * layers["gold"][part]
        layers["colour"][part] = np.clip(layers["colour"][part] * (1.0 + CREST_LIGHTER * raised)[..., None], 0.0, 1.0)
        said["crest's middle further out, mm"] = round(10.0 * float(dome.max()), 1)
    scale = ornament.pictures(layers, folder, name)
    seen = inside & (np.abs(np.arange(inside.shape[1]) * step - wide) < 0.62 * wide)[None, :]      # the front, without what the arms hide
    said.update({"gold share of the plate": round(float(layers["gold"][inside].mean()), 3), "of its front": round(float(layers["gold"][seen].mean()), 3),
                 "gold drawn, before wear": round(float(sheet.gold[seen].mean()), 3), "rust share": round(float(layers["rust"][inside].mean()), 3),
                 "picture": layers["metal"].shape[::-1], "mm a point": round(step * 10, 3)})
    np.savez(folder / f"{name}.npz", low=scale["low"], high=scale["high"], **kept)
    return said


def lames(folder: pathlib.Path, count: int = 3) -> None:
    """The waist's rings: dark iron, one engraved line each, worn. 120 cm round and 5.4 cm high, half a millimetre a point."""
    for k in range(count):
        ring = ornament.Field(120.0, 5.4, 0.05)
        ornament.cut(ring, [(0.0, 1.9), (120.0, 1.9)], 0.12, 0.5)
        ornament.pictures(ornament.worn(ring, 31 + k, dents=7, scratches=90, spots=[(x, 3.6) for x in (9.0, 51.0, 69.0, 111.0)]), folder, f"lame_{k + 1}")


def cuirass(m, folder: pathlib.Path, crest: str = CREST) -> dict:
    inside = player_armour.trunk_inside(m)
    breast, back = player_armour.breast_net(m), player_armour.back_net(m)
    said = {"breast": plate(breast, player_armour.normals(breast, False, inside), f"breast_{crest}", folder, ACROSS, crest, True, [(6, 1), (42, 1)])}
    if crest == CREST:
        said["back"] = plate(back, player_armour.normals(back, False, inside), "back", folder, 2048, rivets=[(4, 1), (28, 1)], seed=100)
        lames(folder)
    return said


def places(folder: pathlib.Path) -> dict:
    import player_body

    return player_body.places_of(json.loads((folder / "places.json").read_text()))


if __name__ == "__main__":
    work = pathlib.Path(sys.argv[1])
    for crest_name in sys.argv[2:] or [CREST]:
        for plate_name, facts in cuirass(places(work), work, crest_name).items():
            print(crest_name, plate_name, facts)
