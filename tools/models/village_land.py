"""Death's silent village: the land of a floor, where every piece stands on it, and how many triangles one camera view holds. Numbers only.

    python tools/models/village_land.py <seed> [floor] [outline]      the triangles in the fullest and in the median view of that floor

WHERE ONE WALKS THE LAND IS LEVEL, because the game needs that: every walked cell lies at 0, to its very sides. Beside the ways it rises and
falls softly, and never along the straight sides of cells: its shape follows `Plan.far`, the smoothed distance to the ways, and noise. A bank
or a ditch runs beside a way here and there; the gardens roll; under the chapel of the outline "mound" lies its mound; the pond is a hollow
with ice in it; outside the way that runs round the village the land breaks off into the mist. Under a house, a shed, a cart, the well and an
open grave it is level again.

`village_draw.py` draws this land, and `in_views` counts what the game would have to draw from every walked cell: a piece counts whole as
soon as its box touches the camera's picture, as an engine culls it; tufts of grass count within 30 m only, and a tree farther than 25 m
counts with its lighter step.
"""

from __future__ import annotations

import dataclasses
import sys

import numpy as np
import village_plan as vp

#: The land's own grid: a point every half metre
STEP = 0.5
SIDE = int(vp.CELLS * vp.CELL / STEP) + 1
#: How deep the land lies where it has broken off, and how deep the pond is, in metres; the ice lies at `ICE`
BRINK, POND, ICE = 12.0, 1.1, -0.42
#: The game culls the ground in pieces of this side, in metres, and has a point of it every `GAME_STEP`: it reads where the land is trodden
#: and dug from a picture of the floor, where the drawing carries that in the points of a finer grid.
SECTION, GAME_STEP = 16.0, 1.0
#: Tufts of grass exist within so many metres of the camera only; a tree farther than `TREE_NEAR` is its lighter step
TUFT_REACH, TREE_NEAR, TUFT_TRIANGLES = 30.0, 25.0, 10
#: The game's camera: its arm, what it looks at above the player's feet, 60 degrees down, 90 degrees wide on a screen of 2560 x 1080
ARM, LOOKS_AT, DOWN, HALF = 8.0, 0.9, np.radians(60.0), (1.0, 1080 / 2560)


@dataclasses.dataclass
class Land:
    #: metres above the ways at every point of the grid
    z: np.ndarray
    #: 1 where earth is trodden, 0 where it is not, torn at its edge
    way: np.ndarray
    #: 1 where earth has been dug
    fresh: np.ndarray
    #: for the road's picture: metres along the road, metres to its side, and how much of the road lies here
    lane: np.ndarray
    #: how high the chapel stands
    mound: float
    #: for every metre: whether something is built there (a house, a shed, the chapel, the pond, an open grave)
    built: np.ndarray

    def high(self, p):
        return sample(self.z, p, STEP, 0.0)


def sample(grid, p, step, first):
    """A grid's value between its points; its point k lies at (k + first) * step."""
    q = np.asarray(p, float) / step - first
    i = np.clip(np.floor(q).astype(int), 0, np.array(grid.shape[:2]) - 2)
    s = np.clip(q - i, 0, 1)
    a, b, c, d = grid[i[..., 0], i[..., 1]], grid[i[..., 0] + 1, i[..., 1]], grid[i[..., 0], i[..., 1] + 1], grid[i[..., 0] + 1, i[..., 1] + 1]
    return (a * (1 - s[..., 0]) + b * s[..., 0]) * (1 - s[..., 1]) + (c * (1 - s[..., 0]) + d * s[..., 0]) * s[..., 1]


def own_of(x, y, turn, p):
    """Places of the plan in a piece's own measure: what `village_plan.set_down` undoes."""
    a = np.radians(turn)
    dx, dy = p[..., 0] - x, p[..., 1] - y
    return np.stack((np.sin(a) * dx + np.cos(a) * dy, np.cos(a) * dx - np.sin(a) * dy), -1)


def stamp(grid, places):
    inside = (places >= 0).all(-1) & (places < len(grid)).all(-1)
    grid[tuple(places[inside].astype(int).T)] = 1.0


def land(plan):
    seed = plan.seed * 31 + plan.floor
    axis = np.arange(SIDE) * STEP
    p = np.stack(np.meshgrid(axis, axis, indexing="ij"), -1)
    per = int(vp.CELL / STEP)
    padded = np.pad(np.repeat(np.repeat(plan.walked, per, 0), per, 1), 1)
    # A point of the grid is walked on when one of the four half metres round it is.
    on_way = padded[:-1, :-1] | padded[1:, :-1] | padded[:-1, 1:] | padded[1:, 1:]
    near = vp.away_from(on_way, 12) * STEP
    far = sample(plan.far, p, vp.CELL / vp.FINE, 0.5)

    # WHAT IS BUILT stands level: houses, sheds, carts, the well and the chapel.
    level, built = np.zeros((vp.CELLS * vp.FINE,) * 2), np.zeros((vp.CELLS * vp.FINE,) * 2)
    for house in plan.houses:
        stamp(level, vp.set_down(house.x, house.y, house.turn, vp.inside_of(*vp.house_box(house, 2.5), 0.5)))
        stamp(built, vp.set_down(house.x, house.y, house.turn, vp.inside_of(*vp.house_box(house, 0.2), 0.5)))
    for thing in plan.things:
        if thing.name in vp.SHEDS:
            long, behind, before, _ = vp.SHEDS[thing.name]
            stamp(level, vp.set_down(thing.x, thing.y, thing.turn, vp.inside_of(-long / 2 - 1.5, long / 2 + 1.5, -before - 0.5, behind + 1.5, 0.5)))
            stamp(built, vp.set_down(thing.x, thing.y, thing.turn, vp.inside_of(-long / 2, long / 2, -behind, behind, 0.5)))
        elif thing.kind == "large":
            stamp(level, vp.set_down(thing.x, thing.y, thing.turn, vp.inside_of(-4.5, 4.5, -3.0, 3.0, 0.5)))
    x0, x1, half = vp.CHAPEL_BOX
    box = vp.set_down(*plan.chapel, vp.inside_of(x0 - 1, x1 + 1, -half - 1, half + 1, 0.5))
    stamp(level, vp.set_down(*plan.chapel, vp.inside_of(x0 - 3, x1 + 3, -half - 3, half + 3, 0.5)))
    stamp(built, vp.set_down(*plan.chapel, vp.inside_of(x0, x1, -half, half, 0.5)))
    level = sample(np.clip(vp.blurred(level, 1.3), 0, 1), p, 1.0, 0.5)

    # THE GARDENS ROLL, and a bank or a ditch runs beside a way here and there.
    rise = vp.smooth((far - 1.5) / 8)
    along = vp.noise(p, 38, seed + 3)
    relief = rise * (0.50 * vp.noise(p, 23, seed + 1) + 0.22 * vp.noise(p, 9.5, seed + 2))
    relief += 0.50 * np.exp(-(((far - 3.4) / 1.5) ** 2)) * vp.smooth(2.2 * along - 0.1) - 0.45 * np.exp(-(((far - 2.6) / 1.1) ** 2)) * vp.smooth(-2.2 * along - 0.3)
    relief *= 1 - level

    # THE POND: a hollow, level round its shore.
    if plan.pond:
        apart = np.linalg.norm(p - plan.pond[:2], axis=-1)
        relief = relief * vp.smooth((apart - plan.pond[2] - 1) / 5) - POND * vp.smooth(1 - apart / (plan.pond[2] + 1.5)) ** 0.7
        stamp(built, plan.pond[:2] + vp.inside_of(-plan.pond[2], plan.pond[2], -plan.pond[2], plan.pond[2], 0.5)[np.linalg.norm(vp.inside_of(-plan.pond[2], plan.pond[2], -plan.pond[2], plan.pond[2], 0.5), axis=1) < plan.pond[2] + 0.5])

    # THE MOUND under the chapel: as high as the land may rise at the corner of the chapel that is nearest a way, and level under it.
    up = vp.smooth((far - 0.5) / 6)
    least = float(sample(up, box, STEP, 0.0).min())
    mound = plan.mound * least
    if mound > 0:
        own = own_of(*plan.chapel, p)
        out = np.hypot(np.maximum(np.maximum(x0 - own[..., 0], own[..., 0] - x1), 0), np.maximum(np.abs(own[..., 1]) - half, 0))
        block = plan.block[tuple((np.array(plan.chapel[:2]) // vp.CELL).astype(int))]
        mine = sample(vp.blurred(np.repeat(np.repeat(plan.block == block, 4, 0), 4, 1).astype(float), 2.0), p, 1.0, 0.5)
        relief += mound * np.minimum(1, up / least) * vp.smooth(1 - (out - 1) / 15) * vp.smooth(2 * mine)

    # THE BRINK INTO THE MIST, outside the way that runs round the village; behind the wood it lies farther out.
    outside = sample(vp.blurred(np.repeat(np.repeat((plan.block == 0) & ~plan.walked, 4, 0), 4, 1).astype(float), 2.0), p, 1.0, 0.5)
    edge = 5 + 4.5 * (1 + vp.noise(p, 55, seed + 4))
    wood = vp.smooth((vp.in_wood(plan.mirror, p) + 0.5) / 0.25) if plan.outline == "wood" else 0.0
    drop = (1 - wood) * vp.smooth((far - edge) / 8) ** 1.5 + wood * vp.smooth((far - 31) / 8)
    z = (relief - BRINK * drop * vp.smooth(2 * outside - 0.4)) * vp.smooth((near - 0.25) / 1.5)

    # AN OPEN GRAVE has its own strip of ground, 4 by 2 m: the land is level under it and dug round it.
    fresh, strips = np.zeros_like(z), []
    for x, y, opened, *_ in plan.graves:
        if opened:
            i, j = int(x / STEP), int(y / STEP)
            part = (slice(max(i - 9, 0), i + 10), slice(max(j - 7, 0), j + 8))
            out = np.hypot(np.maximum(np.abs(p[part][..., 0] - x) - vp.STRIP[0] / 2, 0), np.maximum(np.abs(p[part][..., 1] - y) - vp.STRIP[1] / 2, 0))
            strips.append((part, out, float(z[i, j])))
            fresh[part] = np.maximum(fresh[part], 0.6 * vp.smooth(1 - out / 1.1))
            stamp(built, (x, y) + vp.inside_of(-vp.STRIP[0] / 2, vp.STRIP[0] / 2 - 0.5, -vp.STRIP[1] / 2, vp.STRIP[1] / 2 - 0.5, 0.5))
    for part, out, high in strips:
        share = vp.smooth(1 - out / 1.5)
        z[part] = z[part] * (1 - share) + share * high
    for part, out, high in strips:
        # Two strips never touch, so each is exactly level, also where the land round its neighbour was drawn to another height.
        z[part] = np.where(out <= 0, high, z[part])
    z[on_way] = 0.0
    # TRODDEN EARTH follows the ways' smoothed middle and not the sides of their cells: frosted earth reaches into their corners.
    way = vp.smooth((vp.blurred(on_way.astype(float), 4.0) - 0.40) / 0.30 + 0.30 * vp.noise(p, 3.1, seed + 7) + 0.22 * vp.noise(p, 9.0, seed + 8))
    return Land(z, way, fresh, lane(plan.road, p), mound, built > 0)


def lane(road, p):
    """For every point of the grid: metres along the road, metres to its side (to the right as one walks it), and the road's share there."""
    best = np.full(p.shape[:2], np.inf)
    out = np.zeros(p.shape[:2] + (3,))
    out[..., 1] = 9.0
    far = 0.0
    for a, b in zip(road, road[1:], strict=False):
        long = float(np.linalg.norm(b - a))
        if long < 1e-6:
            continue
        way = (b - a) / long
        low, high = ((np.minimum(a, b) - 3.4) / STEP).astype(int), ((np.maximum(a, b) + 3.4) / STEP).astype(int) + 2
        part = (slice(max(low[0], 0), high[0]), slice(max(low[1], 0), high[1]))
        q = p[part] - a
        t = np.clip(q @ way, 0, long)
        off = q - t[..., None] * way
        apart = np.linalg.norm(off, axis=-1)
        new = apart < best[part]
        best[part] = np.where(new, apart, best[part])
        out[part] = np.where(new[..., None], np.stack((far + t, off[..., 1] * way[0] - off[..., 0] * way[1], np.zeros_like(t)), -1), out[part])
        far += long
    out[..., 2] = vp.smooth((2.5 - np.abs(out[..., 1])) / 0.8) * vp.smooth(out[..., 0] / 4) * vp.smooth((far - out[..., 0]) / 4) * np.isfinite(best)
    return out


def placed(plan, ground):
    """Every piece of the floor: its name in `village_pieces.CATALOGUE`, x, y, height in metres, turn on the screen, size."""
    out = [(h.name, h.x, h.y, float(ground.high((h.x, h.y))), h.turn, 1.0) for h in plan.houses]
    out.append(("chapel", plan.chapel[0], plan.chapel[1], ground.mound, plan.chapel[2], 1.0))
    out += [(t.name, t.x, t.y, float(ground.high((t.x, t.y))), t.turn, 1.0) for t in plan.things]
    for x, y, opened, kind, make, turn in plan.graves:
        out.append((f"grave_{'open' if opened else 'stone'}_{kind}_{make}", x, y, float(ground.high((x, y))), turn, 1.0))
    for x, y, size, which in plan.trees:
        out.append((f"tree_{which + 1}", x, y, float(ground.high((x, y))) - 0.12, float((x * 73.1 + y * 41.7) % 360), size))
    return out


def tufts(plan, ground):
    """Tufts of dead grass on the land that is not walked on: x, y, height of the land in metres, and how high the tuft is in cm."""
    rng = np.random.default_rng([plan.seed, plan.floor, 5])
    axis = np.arange(0.3, vp.CELLS * vp.CELL - 0.3, 0.6)
    p = np.stack(np.meshgrid(axis, axis, indexing="ij"), -1).reshape(-1, 2) + rng.uniform(-0.3, 0.3, (len(axis) ** 2, 2))
    z = ground.high(p)
    keep = (sample(ground.way, p, STEP, 0.0) < 0.12) & (z > -2.5) & ~ground.built[tuple(p.astype(int).T)]
    keep &= rng.random(len(p)) < np.clip(0.30 + 0.55 * vp.noise(p, 6.0, 21), 0.03, 0.9)
    return np.c_[p[keep], z[keep], rng.uniform(16, 46, int(keep.sum()))]


# what one view holds ------------------------------------------------------------------------------------------------------------------


def eye(player, high=0.0):
    """Where the game's camera is when the player stands at `player` (x, y in metres)."""
    return np.array((player[0] - ARM * np.cos(DOWN), player[1], high + LOOKS_AT + ARM * np.sin(DOWN)))


def sides():
    """The four sides of the camera's picture: a place lies inside when it is on the plus side of each (measured from the eye)."""
    ahead, right, up = np.array((np.cos(DOWN), 0, -np.sin(DOWN))), np.array((0.0, 1.0, 0.0)), np.array((np.sin(DOWN), 0, np.cos(DOWN)))
    return np.array((HALF[0] * ahead - right, HALF[0] * ahead + right, HALF[1] * ahead - up, HALF[1] * ahead + up))


def measures():
    """Every piece's triangles and its box in metres (low corner, high corner)."""
    import village_pieces as pieces

    out = {}
    for name in pieces.CATALOGUE:
        piece = pieces.piece(name)
        low, high = piece.box()
        if piece.ground:
            low, high = np.minimum(low, piece.ground[0].min(0)), np.maximum(high, piece.ground[0].max(0))
        out[name] = (piece.triangles(), low / 100, high / 100)
    return out


def boxes(pieces, measure):
    """The eight corners of every placed piece's box, as x, y, z of the plan in metres: (pieces, 8, 3)."""
    out = np.empty((len(pieces), 8, 3))
    for k, (name, x, y, z, turn, size) in enumerate(pieces):
        _, low, high = measure[name]
        own = np.array([(a, b, c) for a in (low[0], high[0]) for b in (low[1], high[1]) for c in (low[2], high[2])]) * size
        out[k] = np.c_[vp.set_down(x, y, turn, own[:, :2]), z + own[:, 2]]
    return out


def in_views(plan, ground, pieces=None, grass=None, measure=None):
    """For every walked cell, the player standing in its middle: the triangles the game has to draw, by kind. Returns the cells and a dict."""
    pieces = placed(plan, ground) if pieces is None else pieces
    grass = tufts(plan, ground) if grass is None else grass
    measure = measure or measures()
    corners, planes = boxes(pieces, measure), sides()
    names = [name for name, *_ in pieces]
    kind = np.array(["houses" if n.startswith(("house", "shed")) else "chapel" if n == "chapel" else "graves" if n.startswith("grave") else "trees" if n.startswith("tree") else "things" for n in names])
    full = np.array([measure[n][0] for n in names])
    light = np.array([measure[n.replace("tree_", "tree_far_")][0] if n.startswith("tree") else measure[n][0] for n in names])
    middle = corners.mean(1)
    # THE GROUND in pieces of 16 m: two triangles for every square metre.
    per = int(SECTION / STEP)
    parts = []
    for i in range(0, SIDE - 1, per):
        for j in range(0, SIDE - 1, per):
            z = ground.z[i : i + per + 1, j : j + per + 1]
            x0, y0, x1, y1 = i * STEP, j * STEP, min(i + per, SIDE - 1) * STEP, min(j + per, SIDE - 1) * STEP
            parts.append([(x, y, h) for x in (x0, x1) for y in (y0, y1) for h in (z.min(), z.max())])
    parts = np.array(parts)
    in_part = 2 * int(SECTION / GAME_STEP) ** 2
    cells = np.argwhere(plan.walked)
    out = {k: np.zeros(len(cells), int) for k in ("houses", "chapel", "graves", "things", "trees", "grass", "ground")}
    for n, cell in enumerate(cells):
        at = eye((cell + 0.5) * vp.CELL)
        seen = ~((corners - at) @ planes.T < 0).all(1).any(1)
        costs = np.where(np.linalg.norm(middle - at, axis=1) > TREE_NEAR, light, full)
        for k in ("houses", "chapel", "graves", "things", "trees"):
            out[k][n] = costs[seen & (kind == k)].sum()
        blades = grass[:, :3] - at
        out["grass"][n] = TUFT_TRIANGLES * int((((blades @ planes.T) >= 0).all(1) & (np.linalg.norm(blades, axis=1) <= TUFT_REACH)).sum())
        out["ground"][n] = in_part * int((~((parts - at) @ planes.T < 0).all(1).any(1)).sum())
    out["all"] = sum(out.values())
    return cells, out


def told(plan, cells, counts):
    order = np.argsort(counts["all"])
    lines = []
    for word, n in (("fullest", order[-1]), ("median", order[len(order) // 2]), ("emptiest", order[0])):
        lines.append(f"{word} view, from cell {tuple(int(v) for v in cells[n])}: {counts['all'][n]:,} triangles (" + ", ".join(f"{k} {counts[k][n]:,}" for k in counts if k != "all") + ")")
    return f"seed {plan.seed} floor {plan.floor}, {plan.outline}: {len(cells)} views\n  " + "\n  ".join(lines)


def main():
    seed, floor = int(sys.argv[1]), int(sys.argv[2]) if len(sys.argv) > 2 else 1
    plan = vp.make(seed, floor, outline=sys.argv[3] if len(sys.argv) > 3 else None)
    ground = land(plan)
    pieces, grass = placed(plan, ground), tufts(plan, ground)
    print(f"the land: {ground.z.min():+.1f} to {ground.z.max():+.1f} m, the chapel at {ground.mound:+.2f} m; {len(pieces)} pieces, {len(grass)} tufts of grass on the whole floor")
    print(told(plan, *in_views(plan, ground, pieces, grass)))


if __name__ == "__main__":
    main()
