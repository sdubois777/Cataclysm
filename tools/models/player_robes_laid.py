"""What is laid on the fallen coat and not draped: the standing collar, the wrapped edge, the borders of the tails.

Every part is a grid of points with constant counts, placed by rows and columns of the net that fell (`Sheet`), so it is the same part
on every body. Runs inside Blender and outside it. Lengths are centimetres.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import player_clothes_body as pb  # noqa: E402

CLOTH = 0.32                    # how thick the wool is seen: `player_robes_look.KIND`
TAILS = ("front_left", "back_left", "back_right", "front_right")


def eased(x, low, high):
    t = np.clip((np.asarray(x, float) - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def grid_faces(rows, columns, closed=False, turned=False):
    n = np.arange(rows * columns).reshape(rows, columns)
    if closed:
        n = np.column_stack([n, n[:, 0]])
    q = np.stack([n[:-1, :-1], n[:-1, 1:], n[1:, 1:], n[1:, :-1]], -1).reshape(-1, 4)
    return q[:, ::-1] if turned else q


class Sheet:
    """A piece of the fallen net as a surface: place and way outward at any (row, column), rows and columns of the net that fell."""

    def __init__(self, points, normals, grid):
        self.p, self.n = points[grid], normals[grid]

    def at(self, rows, columns):
        r = np.clip(np.asarray(rows, float), 0, self.p.shape[0] - 1.001)
        c = np.clip(np.asarray(columns, float), 0, self.p.shape[1] - 1.001)
        r, c = np.broadcast_arrays(r, c)
        a, b = r.astype(int), c.astype(int)
        u, v = (r - a)[..., None], (c - b)[..., None]
        def mean(q):
            return (q[a, b] * (1 - v) + q[a, b + 1] * v) * (1 - u) + (q[a + 1, b] * (1 - v) + q[a + 1, b + 1] * v) * u
        return mean(self.p), unit(mean(self.n))


def slab(place, out, thick, edge=0.12):
    """A strip with a rounded edge: a grid of places lifted by `thick`, closed down to the cloth at both long sides. Rows run along it."""
    side = lambda k, low: place[:, k] + out[:, k] * low  # noqa: E731
    rows = [side(0, -edge)] + [place[:, k] + out[:, k] * thick * (0.75 if k in (0, place.shape[1] - 1) else 1.0) for k in range(place.shape[1])] + [side(-1, -edge)]
    return np.stack(rows, 1)


def trunk(told):
    """The coat's front from the sash to the neck as one grid; its middle column is the front's middle."""
    ring, front = told["coat_ring"], told["coat_front"]
    half = front.shape[1] // 2
    around = ring.shape[1]
    return np.vstack([ring[:-1][:, np.arange(-half, half + 1) % around], front])


def back_of(told):
    """The coat's back from the sash to the neck; columns run from its left over the middle to its right as seen from behind."""
    ring, back = told["coat_ring"], told["coat_back"]
    half, around = back.shape[1] // 2, ring.shape[1]
    grid = np.vstack([ring[:-1][:, (around // 2 - np.arange(-half, half + 1)) % around], back])
    return grid[:, ::-1]


def collar(told, neck_at, f, high=5.0):
    """A stiff standing collar of `high` cm round the neck, open in front by three to four cm."""
    p = told["coat"]
    front, back = told["coat_front"][-1], told["coat_back"][-1]
    half, k = len(front) // 2, 7 * f
    ring = np.concatenate([front[half - k: half + k], back[half + k: half - k: -1]])
    base = p[ring]
    count = len(ring)
    at = np.arange(k + f, k + count - f + 1)                                    # from left of the front's middle round to right of it
    foot = base[at % count]
    for _ in range(3 * f):
        foot[1:-1] = 0.25 * foot[:-2] + 0.5 * foot[1:-1] + 0.25 * foot[2:]
    s = np.minimum(np.arange(len(at)), np.arange(len(at))[::-1]) / f            # columns from the nearer end
    corner = np.exp(-s / 1.6)
    rows = 5 * f
    place, out = np.zeros((len(at), rows + 1, 3)), np.zeros((len(at), rows + 1, 3))
    for r in range(rows + 1):
        v = r / rows
        z = foot[:, 2] + v * (high - 0.5 * corner)
        mid, far = neck_at(z)
        away = foot[:, :2] - mid
        angle = np.arctan2(away[:, 0], -away[:, 1])
        neck = mid + np.column_stack([np.sin(angle), -np.cos(angle)]) * (far(angle) + 1.15 + 0.45 * v)[:, None]
        blend = eased(v, 0.0, 0.40)[..., None]
        place[:, r, :2] = foot[:, :2] * (1 - blend) + neck * blend
        place[:, r, 2] = z
    out[..., 0] = np.sin(angle)[:, None]
    out[..., 1] = -np.cos(angle)[:, None]
    place += out * (0.30 + 0.35 * corner[:, None] * np.linspace(0, 1, rows + 1))[..., None]
    return place, out


def under_collar(place, neck_at, high=3.6):
    """The linen shirt's collar inside the coat's: a wrapped band round the neck, closed in front where the coat's stands open. `place` is
    the standing collar's grid."""
    turn = np.linspace(0, 2 * np.pi, 241)
    foot = place[:, 0]
    mid, _ = neck_at(foot[:, 2])
    a = np.arctan2(foot[:, 0] - mid[0], -(foot[:, 1] - mid[1])) % (2 * np.pi)
    order = np.argsort(a)
    z0 = np.interp(turn, a[order], foot[order, 2], period=2 * np.pi)
    reach = np.interp(turn, a[order], np.linalg.norm(foot[:, :2] - mid, axis=1)[order], period=2 * np.pi)
    rows = []
    for v in np.linspace(-0.35, 1, 34):
        z = z0 + v * high + 0.25 * np.sin(turn - 0.6)
        _, far = neck_at(z)
        fold = 0.10 * np.sin(2 * np.pi * (v * 2.2 + 0.35 * np.sin(turn + 0.5) + 0.2 * np.sin(3 * turn))) + 0.45 - 0.25 * eased(v, 0.9, 1.0)
        r = far((turn + np.pi) % (2 * np.pi) - np.pi) + fold
        r = r + (np.maximum(r, reach - 0.2) - r) * eased(-v, 0.0, 0.35)                 # below it goes in under the coat
        rows.append(np.column_stack([mid[0] + np.sin(turn) * r, mid[1] - np.cos(turn) * r, z]))
    grid = np.stack(rows, 1)
    first = grid[:, :1] - unit(grid[:, :1] - np.append(mid, 0) - grid[:, :1] * (0, 0, 1)) * 0.3
    last = grid[:, -1:] - unit(grid[:, -1:] - np.append(mid, 0) - grid[:, -1:] * (0, 0, 1)) * 0.45
    return np.concatenate([first, grid, last], 1)


def cuff(told, side, wide=9.0, count=240):
    """The sleeve's end turned back: `wide` cm of doubled wool that stands 1 to 1.5 cm off the sleeve, two cords at its edge: grid, gold."""
    q = told["coat"][told[f"coat_sleeve_{side}"]][::-1]                         # from the wrist up
    mid = q.mean(1)
    way = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(mid, axis=0), axis=1))])
    axis = unit(mid[np.searchsorted(way, wide)] - mid[0])
    e1 = unit(np.cross(axis, (0, 1.0, 0)))
    e2 = np.cross(axis, e1)
    turn = np.linspace(0, 2 * np.pi, count, endpoint=False)
    own = q[way < wide + 1.5].reshape(-1, 3) - mid[0]
    along = own @ axis
    centre = [np.array([own[np.abs(along - s) < 1.2] @ e for e in (e1, e2)]).mean(1) for s in (0.5, wide)]
    far = []
    for s in np.linspace(0, wide, 7):
        c = centre[0] + (centre[1] - centre[0]) * s / wide
        near = np.abs(along - s) < 1.3
        x, y = own[near] @ e1 - c[0], own[near] @ e2 - c[1]
        k = np.round(np.arctan2(y, x) / (2 * np.pi) * 40).astype(int) % 40
        r = np.zeros(40)
        np.maximum.at(r, k, np.hypot(x, y))
        r = np.interp(np.arange(40), np.nonzero(r)[0], r[r > 0], period=40)
        for _ in range(6):
            r = np.maximum(r, 0.5 * (np.roll(r, 1) + np.roll(r, -1)))
            r = 0.25 * np.roll(r, 1) + 0.5 * r + 0.25 * np.roll(r, -1)
        far.append(np.interp(turn, np.arange(40) * np.pi / 20, r, period=2 * np.pi))
    far = np.array(far)
    far = np.maximum.accumulate(far, 0)                                         # it opens toward the elbow and never pinches
    up = np.concatenate([[0.6, 0.0, -0.25, -0.2, 0.1], np.linspace(0.5, wide - 0.15, 60), [wide, wide - 0.05, wide - 0.4, wide - 2.5]])
    off = np.concatenate([[-0.1, 0.05, 0.35, 0.75, 1.0], np.linspace(1.05, 1.5, 60), [1.40, 1.15, 1.0, 0.8]])
    grid = np.zeros((len(up), count, 3))
    gold = np.zeros((*grid.shape[:2], 2))
    gold[..., 1] = np.outer(np.ones(len(up)), turn * 6.0 / 0.12)
    for i, (s, o) in enumerate(zip(up, off, strict=True)):
        t = np.clip(s / wide, 0, 1)
        c = centre[0] + (centre[1] - centre[0]) * t
        r = np.array([np.interp(t * 6, np.arange(7), far[:, j]) for j in range(count)]) + o
        cord = max(1 - ((s - wide + 0.55) / 0.30) ** 2, 1 - ((s - wide + 1.45) / 0.18) ** 2, 0.0) if 5 <= i < 65 else 0.0
        r = r + 0.10 * np.sin(2 * turn + 0.4 * s) + 0.05 * np.sin(5 * turn - 0.7 * s) + 0.20 * np.sqrt(cord) * (0.8 + 0.2 * np.sin(turn * 70 + 6 * s))
        gold[i, :, 0] = min(1.0, 3 * cord)
        gold[i, :, 1] += s * 5.0
        grid[i] = mid[0] + axis * s + np.outer(c[0] + np.cos(turn) * r, e1) + np.outer(c[1] + np.sin(turn) * r, e2)
    return grid, gold


def along_path(sheet, path, wide, lift, count, across=5):
    """A strip laid on a sheet along a path of (row, column), `wide` cm broad."""
    path = np.asarray(path, float)
    q, _ = sheet.at(path[:, 0], path[:, 1])
    way = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))])
    t = np.linspace(0, way[-1], count)
    rc = np.column_stack([np.interp(t, way, path[:, k]) for k in (0, 1)])
    here, out = sheet.at(rc[:, 0], rc[:, 1])
    ahead = unit(np.gradient(here, axis=0))
    side = unit(np.cross(ahead, out))
    step = 0.5
    gr, gc = (sheet.at(rc[:, 0] + a * step, rc[:, 1] + b * step)[0] - here for a, b in ((1, 0), (0, 1)))
    place, ways = [], []
    for u in np.linspace(-0.5, 0.5, across):
        want = side * u * wide
        m = np.stack([gr / step, gc / step], -1)                            # how far a row and a column lead
        s = np.stack([np.linalg.lstsq(m[i], want[i], rcond=None)[0] for i in range(count)]).clip(-4 * wide, 4 * wide)          # where the net's cells narrow to nothing a step would lead far away
        a, n = sheet.at(rc[:, 0] + s[:, 0], rc[:, 1] + s[:, 1])
        place.append(a + n * lift)
        ways.append(n)
    return np.stack(place, 1), np.stack(ways, 1)


def edge_strip(sheet, rows, columns, wide, lift, from_low, along_rows, across=5):
    """A border of `wide` cm along one edge of a tail: at each place along the edge the strip goes inward by its own width."""
    place, ways = [], []
    for r in (rows if along_rows else columns):
        line, out = sheet.at(np.full(len(columns), r), columns) if along_rows else sheet.at(rows, np.full(len(rows), r))
        if not from_low:
            line, out = line[::-1], out[::-1]
        way = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))])
        t = np.linspace(0, min(wide, way[-1]), across)
        place.append(np.stack([np.interp(t, way, line[:, k]) for k in range(3)], 1))
        ways.append(unit(np.stack([np.interp(t, way, out[:, k]) for k in range(3)], 1)))
    place, ways = np.array(place), np.array(ways)
    return place + ways * lift, ways


def neck_of(body):
    """The bare neck: at heights z its middle, and how far the skin lies from it at an angle (0 in front, over +X)."""
    zs = np.arange(142.0, 162.0, 1.0)
    turn = np.linspace(-np.pi, np.pi, 73)
    mids, reach = [], []
    for z in zs:
        c = body.cut(z, body.trunk)
        c = c[np.hypot(c[:, 0], c[:, 1] - body.at["neck_01"][1]) < 11]
        mid = np.array([0.0, body.at["neck_01"][1] - 1.0])
        way = np.arctan2(c[:, 0], -(c[:, 1] - mid[1]))
        order = np.argsort(way)
        far = np.interp(turn, way[order], np.linalg.norm(c - mid, axis=1)[order], period=2 * np.pi)
        for _ in range(3):
            far = np.maximum(far, 0.5 * (np.roll(far, 1) + np.roll(far, -1)))
        mids.append(mid)
        reach.append(np.minimum(far, 8.6))
    reach = np.array(reach)

    def at(z):
        def far(angle):
            r, a = np.clip(np.interp(z, zs, np.arange(len(zs))), 0, len(zs) - 1.001), np.interp(angle, turn, np.arange(73))
            i, j = r.astype(int), np.minimum(a.astype(int), 71)
            u, v = r - i, a - j
            return (reach[i, j] * (1 - v) + reach[i, j + 1] * v) * (1 - u) + (reach[i + 1, j] * (1 - v) + reach[i + 1, j + 1] * v) * u
        return mids[0], far
    return at


def embroidered(place, ways, wide, seed, thick=0.10, start=0.0):
    """A border on its strip: the pattern of `player_robes_worn.border` as relief, with a rounded edge down to the cloth: grid, gold."""
    from player_robes_worn import border, rimmed

    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(place.mean(1), axis=0), axis=1))]) + start
    u = np.linspace(0, wide, place.shape[1])
    h, gold = border(*np.meshgrid(s, u, indexing="ij"), wide, seed)
    top = place + ways * (thick + h)[..., None]
    grid = np.concatenate([place[:, :1] - ways[:, :1] * 0.12, top, place[:, -1:] - ways[:, -1:] * 0.12], 1)
    return grid, rimmed(gold, ((0, 0), (1, 1)))


def dressing(told, body, f, gold=False):
    """All parts laid on the coat: {name: (points, faces, kind, gold)}; with `gold` the borders are embroidered, else plain."""
    p = told["coat"]
    normals = pb.normals_of(p, told["coat_faces"])
    parts = {}

    def put(name, grid, kind, gold=None):
        out = grid[:, 1] - grid[:, 0]                           # from the cloth up to the strip's edge: outward all along it
        ahead, across = np.gradient(grid, axis=0)[:, 1:-1].mean(1), grid[:, -2] - grid[:, 1]
        turned = (np.cross(across, ahead) * out).sum() < 0
        parts[name] = (grid.reshape(-1, 3), grid_faces(*grid.shape[:2], turned=turned), kind, None if gold is None else gold.reshape(-1, 2))

    place, out = collar(told, neck_of(body), f)
    if gold:                                                # the collar is border all over: finer places, the same pattern
        s, u = np.linspace(0, place.shape[0] - 1, 620), np.linspace(0, place.shape[1] - 1, 53)
        fine = Sheet(place.reshape(-1, 3), out.reshape(-1, 3), np.arange(place.shape[0] * place.shape[1]).reshape(place.shape[:2])).at(*np.meshgrid(s, u, indexing="ij"))
        grid_, thread_ = embroidered(*fine, 4.6, 77, 0.28)
        put("collar", grid_, "coat", thread_)
    else:
        put("collar", slab(place, out, 0.30, 0.25), "coat")
    put("undercollar", under_collar(place, neck_of(body)), "linen")
    chest = Sheet(p, normals, trunk(told))
    half, high = told["coat_front"].shape[1] // 2, chest.p.shape[0] - 1
    t = np.linspace(0, 1, 30)
    path = np.column_stack([(high - 1.5 * f) * (1 - t), half + f * (-6.0 + 19.2 * t ** 0.9)])          # at a slant from the right side of the neck to the left hip
    if gold:
        put("wrap", *(lambda g: (g[0], "coat", g[1]))(embroidered(*along_path(chest, path, 3.8, CLOTH, 480, 45), 3.8, 11)))
    else:
        put("wrap", slab(*along_path(chest, path, 3.6, CLOTH, 45 * f), 0.22), "border")
    n, down = told["coat_front_left"].shape[1] - 1, told["coat_front_left"].shape[0] - 1
    whole = {("front", 1): (told["coat_front_left"][:, : half + 1], trunk(told)[:, half:]), ("front", -1): (told["coat_front_right"][:, n - half:], trunk(told)[:, : half + 1]),
             ("back", 1): (told["coat_back_left"][:, n - half:], back_of(told)[:, : half + 1]), ("back", -1): (told["coat_back_right"][:, : half + 1], back_of(told)[:, half:])}
    for (which, side), (tail, body_) in whole.items():       # the panels' seams run from the shoulder over the waist to the hem: one coat, not a jacket and a skirt
        sheet = Sheet(p, normals, np.vstack([tail[:0:-1], body_]))
        rows = np.linspace(0.6 * f, sheet.p.shape[0] - 1, 70)
        v = (rows - down) / high
        above = np.clip(v, 0, 1)
        away = (5.6 + 2.2 * above + 1.6 * np.sin(np.pi * above)) if which == "front" else (4.6 + 2.6 * above + 2.4 * np.sin(np.pi * above))
        away = f * (away + 2.6 * np.clip(-v, 0, 2) * (which == "front"))
        middle_at_start = (which == "front") == (side == 1)
        put(f"seam_{which}{side}", slab(*along_path(sheet, np.column_stack([rows, away if middle_at_start else half - away]), 0.8, CLOTH, 150 * f, 3), 0.12), "coat")
    slit = int(np.nonzero((told["coat_back_left"][:, -1] == told["coat_back_right"][:, 0]))[0].max())
    middle_ = np.hstack([told["coat_back_left"][:slit, n - 6:], told["coat_back_right"][:slit, 1:7]])
    sheet = Sheet(p, normals, np.vstack([middle_[:0:-1], back_of(told)[:, half - 6: half + 7]]))
    put("seam_back", slab(*along_path(sheet, np.column_stack([np.linspace(0, sheet.p.shape[0] - 1, 40), np.full(40, 6.0)]), 0.8, CLOTH, 90 * f, 3), 0.12), "coat")
    for side in ("left", "right"):
        grid, thread_ = cuff(told, side)
        k = np.arange(grid.shape[0] * grid.shape[1]).reshape(grid.shape[:2])
        faces = np.stack([k[:-1], np.roll(k, -1, 1)[:-1], np.roll(k, -1, 1)[1:], k[1:]], -1).reshape(-1, 4)
        q, mid = grid.reshape(-1, 3), grid[30].mean(0)
        t = faces[30 * grid.shape[1]]
        faces = faces if np.cross(q[t[2]] - q[t[0]], q[t[3]] - q[t[1]]) @ (q[t[0]] - mid) > 0 else faces[:, ::-1]
        parts[f"cuff_{side}"] = (q, faces, "coat" if gold else "border", thread_.reshape(-1, 2) if gold else None)
    for name in TAILS:
        grid = told[f"coat_{name}"]
        sheet = Sheet(p, normals, grid)
        seed = TAILS.index(name) * 10
        rows, columns = np.linspace(0, grid.shape[0] - 1, 620 if gold else 30 * f + 1), np.linspace(0, grid.shape[1] - 1, 340 if gold else 18 * f + 1)
        hem = edge_strip(sheet, rows, columns, 4.2, CLOTH, False, False, 49 if gold else 5)
        edge = edge_strip(sheet, rows, columns, 4.2, CLOTH + 0.03, name.endswith("left"), True, 49 if gold else 5) if "front" in name else None
        for what, strip in (("hem", hem), ("edge", edge)):
            if strip is None:
                continue
            if gold:
                grid_, thread_ = embroidered(*strip, 4.2, seed + (what == "hem"))
                put(f"{what}_{name}", grid_, "coat", thread_)
            else:
                put(f"{what}_{name}", slab(*strip, 0.2), "border")
    if "trousers" in told:                                  # two rows of dark stitching down the outside of each leg, over the seam
        q = told["trousers"]
        around = pb.normals_of(q, told["trousers_faces"])
        for side in ("left", "right"):
            legs = told[f"trousers_{side}"]
            wide = legs.shape[1]
            outer = int(np.abs(q[legs[: legs.shape[0] // 3], 0]).mean(0).argmax())
            sheet = Sheet(q, around, legs[:, (np.arange(-4 * f, 4 * f + 1) + outer) % wide])
            down = np.linspace(0.5, legs.shape[0] - 2, 60)
            for k in (-1, 1):
                put(f"stitch_{side}{k}", slab(*along_path(sheet, np.column_stack([down, np.full(60, 4.0 * f + k * 0.35 * f)]), 0.32, 0.30, 150 * f, 3), 0.09), "leather")
    return parts
