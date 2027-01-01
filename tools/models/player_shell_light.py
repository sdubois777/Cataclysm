"""Shell and thorns' light meshes: what the game draws, cut out of the fine pieces (`player_shell_worn.build`) so that a bake lies on it place for place.

    nets(parts, trousers)          [Net, ...]: every light piece on the middle body (`player_robes_light.Net`, whose picture's layout is used as it is)
    carried(some, old, new, ...)   their points on another body of the same sex, in one smooth field of the skin's own steps
    weights_of(body, some)         {piece: weights}

EVERY FINE PIECE IS A GRID, so its light net is some of its rows and columns. A SHELL keeps its real outline, chips and all: every point of its border is a
point of the fine one's. Round the border go two strips more, over the edge's outermost line to its inner side: that is the shell's
thickness. What the fine shell turns in under itself is left out: nobody sees it, and the test that asks for skin takes it for the shell. Ribs, rims, furrows and blotches are in the pictures. A THORN, a pincer and a sting is a round of six to eight sides, closed at its point.
Laces and the hair between the wing cases have no net: they are in the jerkin's pictures.

ONE BODY IS BUILT, THE MIDDLE ONE. To the four ends every piece goes with the skin under it, all layers in one field, so that none goes through another;
what is stiff and stands out (a thorn, a clasp, a spur) goes as one thing with its root.

Runs inside Blender and outside it. Lengths are centimetres, front -Y, left +X.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import player_both_sliders as both  # noqa: E402
from player_robes_light import SOFT, SOLID, Chart, Net, shape_of  # noqa: E402
from player_shell import calmed, eased  # noqa: E402

MOST = 38308                    # triangles of a whole person: the first set's
RINGS = 8                       # the rings of a shell's edge in the fine model: the first five go round it, the last three under it
SOLIDS = ("shell", "horn", "bronze")
#: {how a shell's name begins: (rows, columns of its face, picture points against the others')}
SHELLS = {"wing": (22, 12, 1.0), "breast": (14, 12, 1.0), "band": (4, 27, 0.9), "armband": (4, 15, 0.9), "shoulder0": (14, 21, 1.0), "shoulder1": (8, 19, 1.0),
          "shoulder2": (7, 17, 1.0), "forearm": (14, 8, 1.0), "hip": (12, 11, 0.9), "knee": (9, 9, 1.0), "shin": (16, 9, 0.9), "toe": (8, 8, 0.9),
          "shield": (16, 45, 1.3), "nape": (4, 15, 1.2)}
#: what is round and comes to a point: (rows, sides)
ROUND = {"pincertooth": (5, 6), "pincer": (17, 8), "sting": (5, 5), "spur": (7, 7), "shoulder0_spike": (9, 7), "shoulder1_spike": (8, 7), "tooth": (3, 5), "jaw": (12, 6)}
#: every other piece: (rows, columns, points against the others'); a strap's columns are its five
SHEETS = {"jerkin": (15, 38, 0.55), "neckcloth": (11, 42, 0.9), "sleeve": (20, 15, 0.7), "holder": (12, 0, 0.5), "lining0": (23, 8, 0.5), "lining1": (6, 13, 0.5), "glove": (11, 16, 0.8),
          "thumb": (9, 8, 0.8), "index": (9, 8, 0.8), "middle": (9, 8, 0.8), "ring": (9, 8, 0.8), "pinky": (9, 8, 0.8), "wrap": (15, 16, 0.8), "forestrap": (19, 0, 0.7), "belt": (6, 46, 1.0), "slant": (24, 0, 0.9),
          "plate": (4, 16, 0.7), "hang": (6, 0, 0.6), "shoe": (25, 18, 0.8), "sole": (4, 26, 0.6), "shaft": (20, 15, 0.8), "shinstrap": (19, 0, 0.7)}
#: what has no net of its own: it is in the pictures of the piece it lies on, or the game does not need it
LAID_IN = {"jerkin": ("jerkin", "lace", "hair")}
LEFT_OUT = ("lace", "hair", "shirt")
#: what is laced or lapped shut down its front: a light net is one cloth there, or the two edges part where the body grows
SHUT = ("jerkin", "neckcloth")
#: one thing each, that is never bent: it goes with the place its root stands on
STANDS = ("shoulder0_spike", "shoulder1_spike", "sting", "spur", "jaw", "tooth", "plate")


def begins(name, table):
    """The longest key of `table` that `name` begins with, or None."""
    return max((key for key in table if name.startswith(key)), key=len, default=None)


def even(count, many):
    """`many` of the numbers 0 to `count` - 1, evenly, both ends among them."""
    return np.unique(np.round(np.linspace(0, count - 1, many)).astype(int))


def runs(faces, grid):
    """Whether the fine faces run from a place to the next column's, then to the next row's: as `player_robes_light.corners_of` lays them."""
    k = len(grid) // 2
    a, b, c = grid[k, 0], grid[k, 1], grid[k + 1, 0]
    face = faces[(faces == a).any(1) & (faces == b).any(1) & (faces == c).any(1)][0].tolist()
    return face.index(b) == (face.index(a) + 1) % 4


def shell_net(name, part, rows, columns, share):
    points, first = part["points"], part["faces"][0]
    wide = int(np.sort(first)[2])
    tall = (len(points) - 16 * wide + 32) // (wide + 16)
    grid, loop = np.arange(tall * wide).reshape(tall, wide), 2 * (tall + wide) - 4
    r, c = even(tall, rows), even(wide, columns)
    soft = _calm(points[grid], 5)          # no single pit or rib is taken for the shell's own height
    soft[[0, -1]], soft[:, [0, -1]] = points[grid][[0, -1]], points[grid][:, [0, -1]]
    face = np.arange(len(r) * len(c)).reshape(len(r), len(c))
    new = [soft[r][:, c].reshape(-1, 3)]
    # the border as the fine one's rings run: along the top, down the right, back along the bottom, up the left
    border = np.concatenate([face[0], face[1:, -1], face[-1, -2::-1], face[-2:0:-1, 0]])
    at = np.concatenate([c, r[1:] + wide - 1, 2 * (wide - 1) + tall - 1 - c[-2::-1], 2 * (wide - 1) + 2 * (tall - 1) - r[-2:0:-1]])
    strip, count = [border], face.size
    for ring in (2, 5):
        new.append(points[tall * wide + ring * loop + at])
        strip.append(np.arange(len(at)) + count)
        count += len(at)
    edge = np.stack(strip)
    edge = np.column_stack([edge, edge[:, 0]])
    return np.vstack(new), [Chart(name, face, share), Chart(f"{name}_edge", edge, share)], runs(part["faces"], grid)


def _calm(grid, turns):
    return np.stack([calmed(grid[..., k], turns) for k in range(3)], -1)


def sheet_net(name, part, rows, columns, share, pointed=False):
    """A light net of any other grid. `pointed`: its last row becomes one point. One that closes on itself is closed here too."""
    points, faces = np.asarray(part["points"], float), part["faces"]
    if name.startswith("shoe"):                     # its two ends are one point each
        wide = int(np.sort(faces[0])[2] - 1)
        grid = np.vstack([np.zeros(wide, int), np.arange(1, len(points) - 1).reshape(-1, wide), np.full(wide, len(points) - 1)])
        tall, closed = len(grid), True
    else:
        tall, wide, closed = shape_of(points, faces)
        grid = np.arange(tall * wide).reshape(tall, wide)
    flat = points[grid]
    seam = not closed and np.linalg.norm(flat[:, 0] - flat[:, -1], axis=1).max() < 1e-3         # laid once round, its last column on its first
    r = even(tall, rows)
    c = np.arange(wide) if not columns else np.unique(np.round(np.arange(columns) * wide / columns).astype(int)) if closed else even(wide, columns)
    if not pointed and columns and tall > 60:
        held = flat[[0, -1]].copy()
        ring = np.concatenate([flat[:, -7:-1] if seam else flat[:, -6:], flat, flat[:, 1:7] if seam else flat[:, :6]], 1) if closed or seam else flat
        ring = _calm(ring, 4)
        flat = ring[:, 6:-6] if closed or seam else ring
        flat[[0, -1]] = held
    new = flat[r][:, c]
    n = np.arange(new.shape[0] * new.shape[1]).reshape(new.shape[:2])
    if name in SHUT and not closed and not seam:
        new[:, 0] = new[:, -1] = (new[:, 0] + new[:, -1]) / 2
        seam = True
    if seam:
        n[:, -1] = n[:, 0]
    if name.startswith("shoe"):
        n[0], n[-1] = n[0, 0], n[-1, 0]
    if pointed:
        new[-1] = new[-1].mean(0)
        n[-1] = n[-1, 0]
    if closed:
        n = np.column_stack([n, n[:, 0]])
    return new.reshape(-1, 3), [Chart(name, n, share)], runs(faces, grid)


def trousers_net(points, told):
    """The trousers by their rings: the seat and the two legs are three rectangles of one net."""
    charts = []
    for key in ("ring", "left", "right"):
        grid = told[f"trousers_{key}"]
        grid = np.column_stack([grid, grid[:, 0]])
        grid = grid[even(len(grid), {"ring": 9}.get(key, 25))][:, ::2]
        charts.append((key, grid if runs(told["trousers_faces"], told[f"trousers_{key}"]) else grid[:, ::-1]))
    own = np.unique(np.concatenate([g.ravel() for _, g in charts]))
    number = np.full(len(points), -1)
    number[own] = np.arange(len(own))
    return points[own], [Chart(f"trousers_{k}", number[g], 0.8) for k, g in charts], True


def nets(parts, told):
    """Every light piece on the body the `parts` were built on, and {piece: whether its faces run as `player_robes_light.corners_of` lays them}."""
    out, ways = [], {}
    for name, part in parts.items():
        if name.startswith(LEFT_OUT):
            continue
        material = SOLID if part["kind"] in SOLIDS else SOFT
        if name == "trousers":
            points, charts, way = trousers_net(np.asarray(part["points"], float), told)
        elif part["kind"] in SOLIDS and (key := begins(name, ROUND)):
            points, charts, way = sheet_net(name, part, *ROUND[key], 1.0, pointed=True)
        elif part["kind"] == "shell":
            points, charts, way = shell_net(name, part, *SHELLS[begins(name, SHELLS)])
        else:
            points, charts, way = sheet_net(name, part, *SHEETS[begins(name, SHEETS)], pointed=name.startswith(("thumb", "index", "middle", "ring", "pinky")))
        out.append(Net(name, part["slot"].capitalize(), material, points, charts, LAID_IN.get(name, (name,))))
        ways[name] = bool(way)
    return out, ways


#: cloth that lies close on the skin, and how far off it each lies at the least, cm: the sleeve under the jerkin, the jerkin under the neck cloth. Where a light net cuts a round off,
#: it is laid out of the skin again.
CLOSE = {"jerkin": 0.3, "sleeve": 0.1, "neckcloth": 0.45, "glove": 0.2, "thumb": 0.15, "index": 0.15, "middle": 0.15, "ring": 0.15, "pinky": 0.15, "wrap": 0.25, "shaft": 0.25, "shoe": 0.2, "trousers": 0.2}


def shirt_of(some, ways, skin, faces, bare, below=1.5):
    """THE SHIRT UNDER THE CARAPACE: (which points of the skin it has, its triangles). Between jerkin and sleeve, and where a slack jerkin stands off, one looks in on
    the shoulder tops, and they are the head's skin, which no row of the figure can leave out or draw in linen. So that skin has a linen of its own, its very triangles
    a hair further out: it moves as the skin does, whatever the sliders and the bones do. `bare`: the triangles of skin no row hides or covers. Inside the collar, from
    `below` cm under its edge on, the neck stays seen."""
    from player_robes_light import corners_of

    own = [net for net in some if net.name.startswith(("jerkin", "neckcloth", "sleeve"))]
    start = np.cumsum([0] + [len(net.points) for net in own])
    corners = np.vstack([corners_of(net)[0][:, ::1 if ways[net.name] else -1] + first for net, first in zip(own, start, strict=False)])
    points, skin = np.vstack([net.points for net in own]), np.asarray(skin, float)
    between = both.Between({which: points for which in (both.MIDDLE, *both.ENDS)}, corners, {which: skin for which in (both.MIDDLE, *both.ENDS)}, faces)
    between.covered = np.ones(len(skin), bool)
    gap = between.skin_gaps({both.MIDDLE: points}, {both.MIDDLE: skin}, ())[0]
    collar = next(net for net in own if net.name == "neckcloth")
    rings = collar.points[collar.charts[0].grid]
    edge = rings[0] if rings[0, :, 2].mean() > rings[-1, :, 2].mean() else rings[-1]
    lies = ~np.isnan(gap) & (skin[:, 2] < edge[:, 2].min() - below)
    for _ in range(2):                                            # and two rows of triangles round that
        touched = np.unique(bare[lies[bare].any(1)])
        lies[touched[skin[touched, 2] < edge[:, 2].min() - below]] = True
    corners = bare[lies[bare].all(1)]
    held, corners = np.unique(corners, return_inverse=True)
    return held, corners.reshape(-1, 3)


def shut_below(points, loop):
    """(the triangles that close a sole's lower loop, looking down; each corner's place across and along it, 0 to 1). `loop`: the numbers of its points in turn."""
    at = points[loop]
    loop = np.roll(loop, -int(at[:, 1].argmin()))                 # from the toe back along both sides
    half = len(loop) // 2
    rows = [row for i in range(half) for row in ((loop[i], loop[i + 1], loop[-i % len(loop)]), (loop[i + 1], loop[-(i + 1)], loop[-i % len(loop)]))]
    faces = np.array([row for row in rows if len(set(row)) == 3])
    if np.cross(points[faces[:, 1]] - points[faces[:, 0]], points[faces[:, 2]] - points[faces[:, 0]])[:, 2].sum() > 0:
        faces = faces[:, ::-1]
    low, size = at[:, :2].min(0), np.ptp(at[:, :2], axis=0)
    return faces, (points[faces][:, :, :2] - low) / size


def turned_in(points, ways, corners, deep=0.3, on=0.12):
    """The shirt's points with its open edge carried on and in under the skin's, so that from the side no line of skin is seen along it; the edge's own numbers as well:
    (points, the number of the point each new one hangs on, triangles)."""
    sides = np.concatenate([corners[:, [k, (k + 1) % 3]] for k in range(3)])
    there = {(a, b) for a, b in sides.tolist()}
    rim = np.array([(a, b) for a, b in sides.tolist() if (b, a) not in there])
    held = np.unique(rim)
    number = np.full(len(points), -1)
    number[held] = np.arange(len(held)) + len(points)
    off = np.zeros((len(points), 3))
    along = points[rim[:, 1]] - points[rim[:, 0]]
    for k in (0, 1):                                              # away from the cloth: across the edge, in the surface
        np.add.at(off, rim[:, k], np.cross(along, ways[rim[:, k]]))
    off = off[held] / (np.linalg.norm(off[held], axis=1)[:, None] + 1e-9)
    a, b = rim.T
    more = np.vstack([np.column_stack([b, a, number[a]]), np.column_stack([b, number[a], number[b]])])
    return np.vstack([points, points[held] - deep * ways[held] + on * off]), held, np.vstack([corners, more])


def off_the_heads(some, heads, middle, least=0.06, wide=7.0):
    """The casque widened, all its layers as one, where the light net lies in one of the `heads` (each head's points): straight out from the `middle` of the head,
    softly over `wide` degrees. Nothing sinks into a forehead. Answers how deep it lay."""
    own = [net for net in some if net.slot == "Head"]
    points = np.vstack([net.points for net in own])
    far = np.linalg.norm(points - middle, axis=1)
    ways, lacks = (points - middle) / far[:, None], np.zeros(len(points))
    for head in heads:
        its = np.linalg.norm(head - middle, axis=1)
        looks = (head - middle) / its[:, None]
        for lo in range(0, len(points), 400):
            near = np.argpartition(-(ways[lo:lo + 400] @ looks.T), 5, axis=1)[:, :5]
            lacks[lo:lo + 400] = np.maximum(lacks[lo:lo + 400], its[near].max(1) + least - far[lo:lo + 400])
    lacks[(lacks < 0) | (lacks > 0.9)] = 0.0                       # further in than that it is the inside of something, or a pincer's tooth
    told = np.zeros(len(points))
    for lo in range(0, len(points), 400):
        turned = np.degrees(np.arccos(np.clip(ways[lo:lo + 400] @ ways.T, -1, 1)))
        told[lo:lo + 400] = (lacks * np.exp(-((turned / wide) ** 2))).max(1)
    at = 0
    for net in own:
        here = slice(at, at + len(net.points))
        at += len(net.points)
        if begins(net.name, ROUND):
            net.points = net.points + (ways[here] * told[here][:, None]).mean(0)
        else:
            net.points = net.points + ways[here] * told[here][:, None]
    return float(lacks.max())


def out_of_the_skin(some, ways, skin, faces, rounds=12, wide=2.2, near=None, asked=None):
    """The close cloth moved so that no skin stands out of the outermost of it on the middle body; answers how far skin stood out before and after. WHAT IS MOVED IS MOVED
    SOFTLY, with all of its net that lies within `wide` cm: moved point by point a net folds over. `ways`: whether each net's triangles look out as they are.
    `near`: {how the names of the nets begin: cm off the skin}; `asked`: which points of the skin."""
    from player_robes_light import corners_of

    near = CLOSE if near is None else near
    named = [net for net in some if net.name.startswith(tuple(near))]
    start = np.cumsum([0] + [len(net.points) for net in named])
    corners = [corners_of(net)[0][:, ::1 if ways[net.name] else -1] for net in named]
    whose = np.concatenate([np.full(len(one), n) for n, one in enumerate(corners)])
    points, every = np.vstack([net.points for net in named]).astype(float), np.vstack([one + first for one, first in zip(corners, start, strict=False)])
    told = {which: np.asarray(skin, float) for which in (both.MIDDLE, *both.ENDS)}
    between = both.Between({which: points for which in told}, every, told, faces)
    between.covered = np.ones(len(skin), bool) if asked is None else asked
    looks, stood = both.normals_of(told[both.MIDDLE], between.skin_triangles), []
    off = np.array([near[begins(net.name, near)] for net in named])
    for _ in range(rounds + 1):
        gap, face, _ = between.skin_gaps({which: points for which in told}, told, ())
        out = off[whose[face]]
        short = np.flatnonzero((gap < 0.5 * out) & (gap > -1.8))
        stood.append(max(0.0, float(-gap[short].min(initial=0.0))))
        if not len(short) or len(stood) > rounds:
            break
        own, moved = both.normals_of(points, every), points.copy()
        for n in np.unique(whose[face[short]]):
            here, there = slice(start[n], start[n + 1]), short[whose[face[short]] == n]
            share = np.exp(-(((points[here][:, None] - told[both.MIDDLE][there][None]) / wide) ** 2).sum(2))
            share *= np.clip(3 * (own[here] @ looks[there].T), 0, 1)                       # not the other side of a finger
            way = share @ looks[there]
            moved[here] += way / (np.linalg.norm(way, axis=1)[:, None] + 1e-6) * (share * (out[there] - gap[there])[None]).max(1)[:, None]
        points = moved
    for n, net in enumerate(named):
        net.points = points[start[n]:start[n + 1]]
    return stood[0], stood[-1]


#: what lies round the head, cm off the skin of every face
ROUND_THE_FACE = {"lining": 0.04, "shield": 0.04, "nape": 0.04, "neckcloth": 0.06}


def out_of_the_faces(some, ways, skins, faces, of_head):
    """The casque's layers and the collar moved out where the skin of one of the faces stands out of them at rest: an ear's upper root, a chin. `skins`: each face's skin, the
    points from `of_head` on its head's. The back of an ear is not asked. Answers the most before and after."""
    most, collar = np.zeros(2), next(net for net in some if net.name == "neckcloth").points[:, 2].max()
    for skin in skins:
        asked = (np.arange(len(skin)) >= of_head) & (skin[:, 2] > collar - 4) & (np.abs(skin[:, 0]) < 11)          # further down other cloth lies over it
        behind = np.flatnonzero(asked)
        asked[behind[both.folded(behind, skin, both.normals_of(skin, both.triangles_of(faces)), both.triangles_of(faces))]] = False
        most = np.maximum(most, out_of_the_skin(some, ways, skin, faces, 12, 1.4, ROUND_THE_FACE, asked))
    return most


#: the shells that begin inside the shoulder, under the neck cloth, and what stands on them: worn without that cloth their edge must lie on the skin and not in it
OFF = ("shoulder0",)


def off_the_skin(some, skin, faces, out=0.35, wide=2.5):
    """Those shells lifted off the skin where they lie in it, softly from there out, with their thickness and with what stands on them; answers how deep they lay."""
    points, deep = np.asarray(skin, float), 0.0
    ways, flat = both.normals_of(points, faces), np.asarray(faces)
    a, b, c = (points[flat[:, k]] for k in range(3))
    across, middle = np.cross(b - a, c - a), (a + b + c) / 3
    across /= np.linalg.norm(across, axis=1)[:, None] + 1e-9
    for side in ("_1", "_-1"):
        own = [net for net in some if net.name.startswith(OFF) and net.name.endswith(side)]
        shell = next(net for net in own if "spike" not in net.name)
        lacks, goes = np.zeros(len(shell.points)), np.zeros((len(shell.points), 3))
        for n, point in enumerate(shell.points):
            near = np.argpartition(((middle - point) ** 2).sum(1), 24)[:24]
            share = both.closest(np.repeat(point[None], 24, 0), a[near], b[near], c[near])
            foot = (share[:, :, None] * np.stack([a[near], b[near], c[near]], 1)).sum(1)
            best = np.linalg.norm(foot - point, axis=1).argmin()
            lacks[n] = out - (point - foot[best]) @ across[near[best]]
            goes[n] = ways[flat[near[best]]].mean(0)
        deep = max(deep, float(lacks.max() - out))
        lacks = np.clip(lacks, 0, None)
        way = (goes * lacks[:, None]).sum(0)
        way /= np.linalg.norm(way) + 1e-9
        for net in own:
            far = np.linalg.norm(net.points[:, None] - shell.points[None], axis=2)
            if net is not shell:
                far = np.repeat(far[[far.min(1).argmin()]], len(far), 0)          # a thorn goes as one
            net.points = net.points + (lacks * np.exp(-((far / wide) ** 2))).max(1)[:, None] * way
    return deep


def stiffly(before, after):
    """`before` turned and shifted, without bending it, as nearly to `after` as that goes: (the turn, the shift)."""
    a, b = before.mean(0), after.mean(0)
    u, _, v = np.linalg.svd((before - a).T @ (after - b))
    turn = v.T @ np.diag([1.0, 1.0, np.sign(np.linalg.det(v.T @ u.T))]) @ u.T
    return turn, b - turn @ a


def carried(some, skin, faces, ends, hands):
    """{which: {piece: its points}} for every body in `ends` ({which: its skin}); `skin` is the middle one's, `hands` says which of its points are hands'.
    What is worn on the head is not carried here: the head is the same on all bodies of a sex."""
    out = {}
    for which, new in ends.items():
        out[which] = {}
        for soft, own in ((0.6, True), (2.2, False)):           # fingers lie beside each other: there only the nearest skin is asked
            named = [net for net in some if net.slot != "Head" and (net.slot == "Hands" and not net.name.startswith(("wrap", "forearm", "forestrap"))) == own]
            if not named:
                continue
            start = np.cumsum([0] + [len(net.points) for net in named])
            whole = np.vstack([net.points for net in named])
            moved = both.following({which: whole}, {which: skin}, {which: new}, faces[hands[faces].all(1)] if own else faces, full=7.0, fade=8.0, soft=soft)[which]
            for k, net in enumerate(named):
                points = moved[start[k]:start[k + 1]]
                if net.name.startswith(STANDS):
                    root = net.charts[0].grid[:2].ravel() if not net.name.startswith(("plate", "jaw")) else np.arange(len(points))
                    turn, shift = stiffly(net.points[root], points[root])
                    points = net.points @ turn.T + shift
                out[which][net.name] = points
        out[which] |= {net.name: net.points.copy() for net in some if net.slot == "Head"}
    return out


def weights_of(body, some):
    """{piece: weights [its points, the body's bones]}, at most four bones a point (the export sees to it).

    CLOTH AND LEATHER go as the skin under them. A SHELL is stiff: of one mean for all its points. THREE THAT LIE ACROSS A JOINT bend a little, as the skin does: a wing
    case by height alone along the spine, the large shoulder shell from collar bone to upper arm, the upper hip shell from hip to thigh."""
    import player_clothes_worn as pw
    from player_robes_worn import KD

    bone = {b: i for i, b in enumerate(body.bones)}
    eye, out = np.eye(len(body.bones)), {}
    arms = body.arm > 0.5
    legs = body.held(("thigh", "calf", "foot", "ball")) > 0.5
    spine = [i for b, i in bone.items() if b.startswith(("spine", "pelvis"))]
    trunk = ~arms & (np.abs(body.corners[:, 0]) < 14) & (body.corners[:, 2] > 88)
    heights = np.arange(90.0, 150.0, 2.0)
    by_height = np.zeros((len(heights), len(bone)))
    for k, z in enumerate(heights):
        near = trunk & (np.abs(body.corners[:, 2] - z) < 4.0)
        by_height[k, spine] = body.weights[near][:, spine].mean(0)
    by_height /= by_height.sum(1, keepdims=True)

    def at_height(z):
        return np.stack([np.interp(z, heights, by_height[:, k]) for k in range(len(bone))], -1)
    near = {"all": KD(body.corners, body.weights), "arm": KD(body.corners[arms], body.weights[arms]), "leg": KD(body.corners[legs], body.weights[legs])}
    for net in some:
        p, name = net.points, net.name
        side = "_l" if p[:, 0].mean() > 0 else "_r"
        if net.slot == "Head":
            out[name] = eye[np.full(len(p), bone["head"])]
        elif name.startswith("wing"):
            out[name] = at_height(p[:, 2])
        elif name.startswith("breast"):                       # its upper outer corner gives with the shoulder, or the cloth comes through it with the arm up
            w = np.mean([near["all"](p + 1.5 * np.array(step)) for step in ((1, 0, 0), (-1, 0, 0), (0, 0, 1), (0, 0, -1), (0, 0, 0))], 0)
            pulled = w[:, [bone[f"{b}{side}"] for b in ("clavicle", "upperarm")]].sum(1)
            share = eased(pulled, 0.02, 0.28)[:, None]
            out[name] = (1 - share) * at_height(np.array([p[:, 2].mean()])) + share * w
        elif name.startswith("band"):
            out[name] = np.repeat(at_height(np.array([p[:, 2].mean()])), len(p), 0)
        elif name.startswith(("belt", "slant", "jaw", "tooth", "plate")):
            out[name] = eye[np.full(len(p), bone["pelvis"])]
        elif name.startswith("shoulder"):
            joint, along = body.at[f"upperarm{side}"], body.at[f"lowerarm{side}"] - body.at[f"upperarm{side}"]
            far = (p - joint) @ (along / np.linalg.norm(along))
            arm = {"0": 0.10 + 0.55 * eased(far, -6.0, 9.0), "1": np.full(len(p), 0.75), "2": np.full(len(p), 0.95)}[name[8]]
            if "spike" in name:
                arm = np.full(len(p), arm[net.charts[0].grid[0]].mean())
            out[name] = (1 - arm)[:, None] * eye[bone[f"clavicle{side}"]] + arm[:, None] * eye[bone[f"upperarm{side}"]]
        elif name.startswith(("armband", "forearm", "sting", "knee", "shin_", "toe", "spur", "hip1", "sole")):
            told = near["arm" if name.startswith(("armband", "forearm", "sting")) else "leg"]
            if name.startswith("sole"):
                out[name] = told(p)
            else:
                out[name] = np.repeat(told(p).mean(0)[None], len(p), 0)
        elif name.startswith(("hip0", "hang")):
            share = eased(body.at[f"thigh{side}"][2] + 3.0 - p[:, 2], 0.0, 13.0)[:, None]
            out[name] = (1 - share) * eye[bone["pelvis"]] + share * eye[bone[f"thigh{side}"]]
        else:
            told = near["arm" if name.startswith(("sleeve", "wrap", "forestrap")) or net.slot == "Hands" else "leg" if net.slot == "Boots" else "all"]
            w = told(p)
            if name not in ("neckcloth", "jerkin") and net.slot != "Hands":
                out[name] = w
                continue
            f = np.vstack([np.stack([g.grid[:-1, :-1], g.grid[:-1, 1:], g.grid[1:, 1:], g.grid[1:, :-1]], -1).reshape(-1, 4) for g in net.charts])
            out[name] = pw.evened(w, f, 2)
    return {name: pw.fewest(w) for name, w in out.items()}
