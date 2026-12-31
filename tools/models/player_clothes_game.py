"""The clothes as the game wears them: light nets with their places in one shared picture, and what the picture is painted from.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --geometry --background --factory-startup --python tools/models/player_clothes_game.py --
    B <work folder> [<Sex>_<which> ...]          writes <work folder>/game_<Sex>_<which>.npz, and paint_<Sex>.npz with the middle body

Every point of a light net is a point of the net that fell, or stands beside one (the fringe under the hem, the edge turned
in), so its weights are that point's and the five bodies of a sex have the same points in the same order.

An ISLAND is a piece of cloth laid flat: rows of the net from below upward, columns to the right as it is seen from
outside. The picture is painted by those rows and columns (`player_clothes_paint.py`).
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import player_clothes as pc  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_clothes_laid as laid  # noqa: E402

FRINGE = 1.7                    # cm of loose threads under the hem
TURNED = 0.55, 0.32             # an edge turned in: share of the way to the next point, cm under the cloth


def filled(shape, parts):
    """One grid of point numbers from parts (grid, row, column); -1 where there is no cloth."""
    out = np.full(shape, -1)
    for grid, r, c in parts:
        out[r: r + grid.shape[0], c: c + grid.shape[1]] = grid
    return out


def islands_of(told, f, sex):
    """{piece: [(name, grid of the fine net's point numbers, [(part, row, column)], step of rows, columns of the light net)]}."""
    front, back, ring = told["shirt_front"], told["shirt_back"][:, ::-1], told["shirt_ring"]
    n, half, low, up = ring.shape[1] // 4, front.shape[1] // 2, front.shape[0] - 1 - pc.SLIT * f, ring.shape[0] - 1
    first, slits = len(told["shirt"]) + pc.SLIT * f, pc.SIDE_SLIT[sex] * f
    right = front[:, : half + 1].copy()
    right[low + 1:, half] = np.arange(len(told["shirt"]), len(told["shirt"]) + pc.SLIT * f)
    behind = ring[:, n: 3 * n + 1].copy()
    behind[:slits, 0], behind[:slits, -1] = np.arange(first, first + slits), np.arange(first + slits, first + 2 * slits)
    before = np.column_stack([ring[:, 3 * n:], ring[:, : n + 1]])
    shape = up + front.shape[0], 2 * n + 1
    g = n - half
    out = {"shirt": [("front", [(before, 0, 0), (right, up, g), (front[:, half:], up, g + half)], shape),
                     ("back", [(behind, 0, 0), (back, up, g)], shape)]}
    whole, legs = told["trousers_ring"], []
    h = whole.shape[1] // 2
    for side in ("left", "right"):
        leg = np.column_stack([told[f"trousers_{side}"], told[f"trousers_{side}"][:, 0]])[::-1]
        seat = (whole[:, : h + 1] if side == "left" else np.column_stack([whole[:, 0], whole[:, : h - 1: -1]]))[::-1]
        if side == "right":
            leg, seat = leg[:, ::-1], seat[:, ::-1]
        shape = leg.shape[0] + seat.shape[0] - 1, leg.shape[1]
        legs.append((f"leg {side}", [(leg, 0, 0), (seat, leg.shape[0] - 1, 0 if side == "left" else leg.shape[1] - h - 1)], shape))
    out["trousers"] = legs
    wide = laid.ACROSS * f + 1
    long = len(told["wraps"]) // 2 // wide
    out["wraps"] = []
    for k in range(2):
        grid = np.arange(long * wide).reshape(long, wide).T + k * long * wide
        turn = laid.ROUND * f
        for a in range(0, long - 1, turn):
            part = grid[:, a: a + turn + 1]
            part = part[:, ::-1] if k == 1 else part                    # seen from outside: columns to the right, rows upward
            out["wraps"].append((f"wrap {k} {a // turn}", [(part, 0, 0)], part.shape))
    out["cord"] = []
    at = 0
    for name, count, sides in (("lace 0", 20 * f + 1, 8), ("lace 1", 20 * f + 1, 8), ("loop", 2 * laid.LOOP * f + 1, laid.SIDES * f),
                               ("knot", laid.KNOT * f + 1, laid.SIDES * f), ("end 0", laid.END * f + 1, laid.SIDES * f), ("end 1", laid.END * f + 1, laid.SIDES * f)):
        grid = np.arange(at, at + count * sides).reshape(count, sides)
        at += count * sides
        grid = np.column_stack([grid, grid[:, 0]]).T[::-1]
        cuts = (0, laid.LOOP * f, 2 * laid.LOOP * f) if name == "loop" else (0, count - 1)
        for k, (a, b) in enumerate(zip(cuts[:-1], cuts[1:], strict=True)):
            out["cord"].append((f"{name} {k}" if name == "loop" else name, [(grid[:, a: b + 1], 0, 0)], (sides + 1, b - a + 1)))
    if at != len(told["cord"]):
        raise ValueError(f"the cord has {len(told['cord'])} points, not {at}")
    return out


def rounded(cord, told_islands):
    """The cord with round rings: its strands are painted, and a light ring of a twisted one would be a bent one."""
    out = cord.copy()
    for _name, parts, _shape in told_islands:
        ring = parts[0][0][:-1]
        p = cord[ring]
        mid = p.mean(0, keepdims=True)
        way = p - mid
        r = np.linalg.norm(way, axis=2, keepdims=True)
        out[ring] = mid + way / r * r.mean(0, keepdims=True) * 1.04
    return out


class Light:
    """A light net growing: points (each with the fine point it goes with), faces, and each face's corners in the flat picture."""

    def __init__(self):
        self.points, self.source, self.faces, self.flat, self.known = [], [], [], [], {}

    def point(self, i, p):
        if i not in self.known:
            self.known[i] = len(self.points)
            self.points.append(p[i])
            self.source.append(i)
        return self.known[i]

    def beside(self, i, at):
        self.points.append(at)
        self.source.append(i)
        return len(self.points) - 1

    def face(self, corners, flat):
        self.faces.append(corners)
        self.flat.append(flat)


def steps(piece, count):
    """Which rows of an island the light net keeps."""
    return np.array([0, 1, 3, 6]) if piece == "wraps" else np.arange(0, count, 2)


def drawn_even(points, edges, rounds=5, peaks=None):
    """The points of open edges drawn even along the edge: a sewn edge is one quiet line, not the net's stairs."""
    beside = {}
    for a, b in edges:
        beside.setdefault(a, set()).add(b)
        beside.setdefault(b, set()).add(a)
    inner = [k for k, other in beside.items() if len(other) == 2]
    two = np.array([sorted(beside[k]) for k in inner])
    for _ in range(rounds):
        mid, share = 0.5 * (points[two[:, 0]] + points[two[:, 1]]), np.full(len(inner), 0.5)
        if peaks:                                                       # only points that stand out as a peak
            wide = np.linalg.norm(points[two[:, 0]] - points[two[:, 1]], axis=1)
            share *= np.linalg.norm(points[inner] - mid, axis=1) > peaks * wide
        points[inner] += share[:, None] * (mid - points[inner])


def smoothed_shoulders(points, faces, flat, top, reach=8, rounds=4):
    """The cloth is gathered at the shoulder's seam in folds finer than the light net: there it keeps the shape without them."""
    share = np.zeros(len(points))
    np.maximum.at(share, faces.ravel(), np.clip((flat[..., 1].ravel() - top + reach) / reach, 0, 1))
    e = np.unique(np.sort(np.vstack([faces[:, [k, (k + 1) % 4]] for k in range(4)]), 1), axis=0)
    many = np.maximum(np.bincount(e.ravel(), minlength=len(points)), 1)[:, None]
    for _ in range(rounds):
        total = np.zeros_like(points)
        np.add.at(total, e[:, 0], points[e[:, 1]])
        np.add.at(total, e[:, 1], points[e[:, 0]])
        points += (total / many - points) * 0.6 * share[:, None]


def over_skin(points, faces, tree, least=0.18, rounds=16):
    """A light net's faces are flat between points the fine one went round: where one cuts into the skin it is lifted out."""
    from mathutils import Vector

    shares = np.array([(1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1), (.5, .5, 0, 0), (0, .5, .5, 0), (0, 0, .5, .5), (.5, 0, 0, .5), (.25, .25, .25, .25), (.5, 0, .5, 0), (0, .5, 0, .5)])
    left = 0
    for _ in range(rounds):
        push, left = np.zeros_like(points), 0
        for f in faces:
            for share, q in zip(shares, shares @ points[f], strict=True):
                at, n, _, far = tree.find_nearest(Vector(q), 3.0)
                if at is None:
                    continue
                short = least - (Vector(q) - at).dot(n)
                if short > 0.02 and far < 2.5:
                    left += short > 0.08
                    for k, s in zip(f, share, strict=True):
                        if s and short > np.linalg.norm(push[k]):
                            push[k] = np.array(n) * short
        points += 0.5 * push
        if not left:
            break
    return left


def light_piece(piece, islands, p, normals, first_island, skin=None):
    """The light net of one piece on one body. `flat` places are (island, row, column) of the fine net."""
    net = Light()
    turned, seen = [], {}
    for number, (_name, parts, _shape) in enumerate(islands, first_island):
        for grid, r0, c0 in parts:
            rows = steps(piece, grid.shape[0])
            cols = np.arange(0, grid.shape[1], 2)
            for a, b in zip(rows[:-1], rows[1:], strict=True):
                for c, d in zip(cols[:-1], cols[1:], strict=True):
                    ids = [int(grid[a, c]), int(grid[a, d]), int(grid[b, d]), int(grid[b, c])]
                    flat = [(number, a + r0, c + c0), (number, a + r0, d + c0), (number, b + r0, d + c0), (number, b + r0, c + c0)]
                    if len(set(ids)) < 4:
                        continue
                    net.face([net.point(i, p) for i in ids], flat)
                    if piece == "shirt":
                        for k in range(4):
                            edge = ids[k], ids[(k + 1) % 4]
                            other = seen.pop(edge[::-1], None)
                            if other is None:
                                seen[edge] = (flat[k], flat[(k + 1) % 4], ids[(k + 3) % 4], flat[(k + 3) % 4], ids[(k + 2) % 4], flat[(k + 2) % 4])
            if piece == "shirt" and r0 == 0:                    # the fringe: loose threads under the hem
                down = {}
                for c in cols:
                    i, j = int(grid[0, c]), int(grid[2, c])
                    way = p[i] - p[j]
                    way = way / np.linalg.norm(way) + (0, 0, -0.6)
                    down[c] = net.beside(i, p[i] + way / np.linalg.norm(way) * FRINGE)
                for c, d in zip(cols[:-1], cols[1:], strict=True):
                    net.face([down[c], down[d], net.point(int(grid[0, d]), p), net.point(int(grid[0, c]), p)],
                             [(number, -2, c + c0), (number, -2, d + c0), (number, 0, d + c0), (number, 0, c + c0)])
                turned.append({(int(grid[0, c]), int(grid[0, d])) for c, d in zip(cols[:-1], cols[1:], strict=True)})
    hem = set().union(*turned) if turned else set()
    slits = 0, islands[0][2][1] - 1                                          # her skirt's slits stay a single edge
    seen = {e: s for e, s in seen.items() if e not in hem and not (s[0][2] == s[1][2] and s[0][2] in slits)}
    points, edges = np.array(net.points), [(net.known[i], net.known[j]) for i, j in seen]
    if seen:
        smoothed_shoulders(points, np.array(net.faces), np.array(net.flat, float), islands[0][2][0] - 1)
        drawn_even(points, edges, 8)
    if skin is not None:
        cut = over_skin(points, np.array(net.faces), skin)
        if cut:
            print(f"## {piece}: {cut} places of the light net still in the skin")
    if seen:
        drawn_even(points, edges, 6, 0.2)
    net.points = list(points)
    inner, edge = {}, {}
    for (i, j), (at_i, at_j, next_i, flat_i, next_j, flat_j) in seen.items():       # the open edges are turned in
        both = []
        for k, there, flat_k, flat_there in ((i, next_i, at_i, flat_i), (j, next_j, at_j, flat_j)):
            if k not in inner:
                own, other = points[net.known[k]], points[net.known[there]]
                edge[k] = net.beside(k, own)                                        # its own point, so that the cloth's face is not shaded round the edge
                inner[k] = net.beside(k, own + (other - own) * TURNED[0] - normals[k] * TURNED[1])
            both.append((inner[k], (flat_k[0], *(np.array(flat_k[1:]) + (np.array(flat_there[1:]) - flat_k[1:]) * TURNED[0]))))
        net.face([edge[j], edge[i], both[0][0], both[1][0]], [at_j, at_i, both[0][1], both[1][1]])
    return net


def facing(points, faces, fine, normals, source) -> float:
    """Which share of a light net's faces looks the way the fine net does there; edges turned in and fringe left out."""
    q = points[faces]
    own = np.cross(q[:, 2] - q[:, 0], q[:, 3] - q[:, 1])
    near = np.linalg.norm(points - fine[source], axis=1)[faces].max(1) < 0.3
    return float(((own * normals[source[faces]].sum(1)).sum(1) > 0)[near].mean())


def shaded(points, normals, tree, reach=9.0, rays=40):
    """How open each point lies to the air around it, 0 to 1."""
    from mathutils import Vector

    r = np.random.default_rng(3)
    u, a = r.uniform(0, 1, rays), np.arange(rays) * 2.39996
    disc = np.stack([np.cos(a) * np.sqrt(u), np.sin(a) * np.sqrt(u), np.sqrt(1 - u)], 1)
    out = np.zeros(len(points))
    for i, (p, n) in enumerate(zip(points, normals, strict=True)):
        t = np.cross(n, (0.31, 0.9, 0.21))
        t /= np.linalg.norm(t) + 1e-9
        ways = disc @ np.stack([t, np.cross(n, t), n])
        start = Vector(p + n * 0.12)
        for way in ways:
            hit = tree.ray_cast(start, Vector(way), reach)[3]
            out[i] += 1.0 if hit is None else min(1.0, hit / reach)
    return out / rays


def bent(p, faces, normals):
    """How much a place stands out over the places around it (cm; a fold's crest above 0, its valley under)."""
    total, count = np.zeros_like(p), np.zeros(len(p))
    for k in range(4):
        for a, b in ((faces[:, k], faces[:, (k + 1) % 4]), (faces[:, (k + 1) % 4], faces[:, k])):
            np.add.at(total, a, p[b])
            np.add.at(count, a, 1)
    lap = ((p - total / np.maximum(count, 1)[:, None]) * normals).sum(1)
    e, many = np.unique(np.sort(np.vstack([faces[:, [k, (k + 1) % 4]] for k in range(4)]), 1), axis=0, return_counts=True)
    lap[e[many == 1].ravel()] = 0                                        # an open edge has neighbours on one side only
    for _ in range(3):
        t = np.zeros(len(p))
        for k in range(4):
            np.add.at(t, faces[:, k], lap[faces[:, (k + 1) % 4]] + lap[faces[:, (k + 3) % 4]])
        lap = 0.4 * lap + 0.6 * t / np.maximum(2 * np.bincount(faces.ravel(), minlength=len(p)), 1)
    return lap


def kept_under(points, shirt, faces, room=0.4, rounds=3):
    """The trousers under the shirt's skirt lie `room` inside it, so that nothing of them comes through when a thigh is raised."""
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree

    tree, low, moved = BVHTree.FromPolygons(shirt.tolist(), faces.tolist()), shirt[:, 2].min() + 0.6, set()
    for _ in range(rounds):
        for i in np.flatnonzero(points[:, 2] > low):
            at, n, _, _ = tree.find_nearest(Vector(points[i]), 2.5)
            short = room + (Vector(points[i]) - at).dot(n) if at is not None else 0
            if short > 0.01:
                points[i] -= np.array(n) * min(short, 1.5)
                moved.add(int(i))
    return len(moved)


PIECES = {"shirt": ("shirt_done", "shirt_done_faces"), "cord": ("cord", "cord_faces"), "trousers": ("trousers_done", "trousers_faces"), "wraps": ("wraps", "wraps_faces")}


def main(words):
    from mathutils.bvhtree import BVHTree

    folder = pathlib.Path(words[0])
    names = words[1:] or [f"{s}_{w}" for s in pb.SEXES for w in (pb.MIDDLE, *pb.ENDS)]
    for name in names:
        sex, which = name.split("_", 1)
        told = dict(np.load(folder / "kept" / name / f"clothes_{name}.npz"))
        f = int(told.get("fine", 2))
        if f != 2:
            raise ValueError("the light nets are every second row of a net twice as fine")
        islands = islands_of(told, f, sex)
        told["cord"] = rounded(told["cord"], islands["cord"])
        body = pb.Body(folder, sex, which)
        skin = BVHTree.FromPolygons(body.corners.tolist(), [tuple(x) for x in body.faces])
        out, first, listed, paint = {}, 0, [], {}
        for piece, (points, faces) in PIECES.items():
            p, q = told[points], told[faces]
            normals = pb.normals_of(p, q)
            net = light_piece(piece, islands[piece], p, normals, first, skin if piece in ("shirt", "trousers") else None)
            if piece == "trousers":
                count = kept_under(points := np.array(net.points), out["shirt"], out["shirt_faces"])
                net.points = points
                print(f"## {name}: {count} points of the trousers laid under the skirt")
            first += len(islands[piece])
            listed += [(piece, n, parts, shape) for n, parts, shape in islands[piece]]
            out |= {f"{piece}": np.array(net.points), f"{piece}_source": np.array(net.source), f"{piece}_faces": np.array(net.faces), f"{piece}_flat": np.array(net.flat, float)}
            paint[piece] = p, q, normals
        for piece, (points, faces) in PIECES.items():                    # a face turned in is lit from the wrong side in the game
            turned = facing(out[piece], out[f"{piece}_faces"], told[points], pb.normals_of(told[points], told[faces]), out[f"{piece}_source"])
            if turned < 0.97:
                raise ValueError(f"{name}: only {turned:.0%} of the faces of {piece} look outward")
        out["islands"] = np.array([f"{a}|{b}" for a, b, _c, _d in listed])
        np.savez_compressed(folder / f"game_{name}.npz", **out)
        print(f"## {name}: " + ", ".join(f"{piece} {2 * len(out[piece + '_faces'])}" for piece in PIECES) + " triangles", flush=True)
        if which == pb.MIDDLE:
            corners, faces, count = [body.corners], [tuple(x) for x in body.faces], len(body.corners)
            for p, q, _n in paint.values():
                corners.append(p)
                faces += [tuple(x) for x in (q + count).tolist()]
                count += len(p)
            tree = BVHTree.FromPolygons(np.vstack(corners).tolist(), faces)
            told_all = {"names": out["islands"], "knee": body.at["calf_l"], "cord_at": told.get("cord_at", 107.5)}
            open_air = {piece: shaded(p, n, tree) for piece, (p, _q, n) in paint.items()}
            folds = {piece: bent(p, q, n) for piece, (p, q, n) in paint.items()}
            for k, (piece, _name, parts, shape) in enumerate(listed):
                ids = filled(shape, parts)
                p = paint[piece][0]
                there = ids >= 0
                told_all[f"{k}_place"] = np.where(there[..., None], p[ids], np.nan)
                told_all[f"{k}_air"] = np.where(there, open_air[piece][ids], np.nan)
                told_all[f"{k}_fold"] = np.where(there, folds[piece][ids], np.nan)
            np.savez_compressed(folder / f"paint_{sex}.npz", **told_all)
            print(f"## {sex}: {len(listed)} islands to paint", flush=True)


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1:])
