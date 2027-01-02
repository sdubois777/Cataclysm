"""Hard parts that come out of skin which bends: teeth, claws, spines.

A tooth that hangs on one bone while the skin round it follows four slides through that skin as soon as the bones turn against each other.
`rooted` gives every hard part one row of shares, those of the skin at its foot, and gives the skin round the foot the same row, so that
both move as one. `slips` measures what is left: how far a hard part has moved against the skin at the line where it comes out of it.
Works on the light body (`<name>.npz`) and needs no Blender.
"""

from __future__ import annotations

import heapq
from dataclasses import dataclass

import numpy as np

#: Parts that are not skin and not hard: they hang, they turn in a socket of their own, or they float.
SOFT = ("skin", "collars", "eyes", "strands", "slime", "threads", "splinter")
MOST = 4
#: A hard part may end this far from the light skin and still count as growing out of it, in centimetres.
BESIDE = 14.0


@dataclass
class Foot:
    part: str
    number: int
    corners: np.ndarray                  # the hard part's own corners
    ends: np.ndarray                     # the two corners of each of its edges that go through the skin
    along: np.ndarray                    # where on that edge
    holds: np.ndarray                    # the three corners of the skin's face there
    share: np.ndarray                    # how much each of the three counts
    at: np.ndarray                       # middle of the foot
    thick: float                         # its radius there
    crosses: bool = True                 # it goes through the light skin, and does not end just short of it


def one_skin(parts, skins):
    """The parts, with the first ones, those named in `skins`, taken together as the one skin."""
    n = next((k for k, (name, *_) in enumerate(parts) if name not in skins), len(parts))
    assert not any(name in skins for name, *_ in parts[n:]), "the parts that are skin have to come first"
    return [("skin", sum(int(c) for _, c, _ in parts[:n]), sum(int(f) for *_, f in parts[:n])), *parts[n:]]


def pieces(count, faces, first=0):
    """The separate shapes of a run of corners, each as the numbers of its corners."""
    low = np.arange(first, first + count)
    ends = np.vstack((faces[:, :2], faces[:, 1:])) - first
    group = np.arange(count)
    while True:
        before = group.copy()
        least = np.minimum(group[ends[:, 0]], group[ends[:, 1]])
        np.minimum.at(group, ends[:, 0], least)
        np.minimum.at(group, ends[:, 1], least)
        group = group[group]
        if (before == group).all():
            break
    out = []
    for g in np.unique(group):
        some = low[group == g]
        if len(some) == 1 and out:                                    # the middle of a root that was left open: no face uses it
            out[-1] = np.concatenate((out[-1], some))
        else:
            out.append(some)
    return out


def _crossings(a, b, t0, e1, e2):
    """Where the lines from `a` to `b` go through faces: numbers of line and face, place along the line, shares of the second and third corner."""
    way = (b - a)[:, None]
    p = np.cross(way, e2[None])
    det = np.einsum("fk,lfk->lf", e1, p)
    safe = np.where(np.abs(det) < 1e-9, np.inf, det)
    s = a[:, None] - t0[None]
    u = np.einsum("lfk,lfk->lf", s, p) / safe
    q = np.cross(s, e1[None])
    w = np.einsum("lfk,lfk->lf", np.broadcast_to(way, q.shape), q) / safe
    t = np.einsum("fk,lfk->lf", e2, q) / safe
    line, face = np.nonzero((np.abs(det) > 1e-9) & (u >= 0) & (w >= 0) & (u + w <= 1) & (t >= 0) & (t <= 1))
    return line, face, t[line, face], u[line, face], w[line, face]


def _beside(corners, skin, name, k, piece, edges):
    """The foot of a part that ends just short of the light skin: the corners of its thick end, held by the nearest place of the skin."""
    used = np.unique(edges)
    low, _ = _thick_end(corners, used)
    t = corners[skin]
    holds, share, far = [], [], []
    for c in corners[low]:
        near = _nearest(c, t)
        holds.append(skin[near[0]])
        share.append(near[1])
        far.append(near[2])
    if min(far) > BESIDE:
        return None
    mid = np.einsum("ij,ijk->k", np.array(share), corners[np.array(holds)]) / len(low)
    thick = float(np.linalg.norm(corners[low] - corners[low].mean(0), axis=1).max())
    return Foot(name, k, piece, np.stack((low, low), 1), np.zeros(len(low)), np.array(holds), np.array(share), mid, max(thick, 0.2), False)


def _thick_end(corners, used):
    """The corners at the thick end of a part, and the direction from there to its tip."""
    c = corners[used]
    middle = c.mean(0)
    axis = np.linalg.svd(c - middle, full_matrices=False)[2][0]
    far = (c - middle) @ axis
    beside = np.linalg.norm(c - middle - far[:, None] * axis, axis=1)
    span = np.ptp(far)
    high, low = far >= far.max() - 0.25 * span, far <= far.min() + 0.25 * span
    if beside[high].mean() > beside[low].mean():
        axis, low = -axis, high
    return used[low], axis


def _nearest(c, t):
    """The nearest place on some faces: number of the face, shares of its corners, how far."""
    a, u, w = t[:, 0], t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]
    uu, uw, ww = (u * u).sum(1), (u * w).sum(1), (w * w).sum(1)
    d = c - a
    du, dw = (d * u).sum(1), (d * w).sum(1)
    full = np.maximum(uu * ww - uw * uw, 1e-12)
    x, y = (ww * du - uw * dw) / full, (uu * dw - uw * du) / full
    inside = (x >= 0) & (y >= 0) & (x + y <= 1)
    rows = [np.where(inside[:, None], np.stack((1 - x - y, x, y), 1), (1.0, 0.0, 0.0))]
    for i, j in ((0, 1), (1, 2), (2, 0)):
        e = t[:, j] - t[:, i]
        s = np.clip(((c - t[:, i]) * e).sum(1) / np.maximum((e * e).sum(1), 1e-12), 0, 1)
        row = np.zeros((len(t), 3))
        row[:, i], row[:, j] = 1 - s, s
        rows.append(row)
    rows = np.array(rows)
    far = np.linalg.norm(np.einsum("rfi,fik->rfk", rows, t) - c, axis=2)
    k, f = np.unravel_index(far.argmin(), far.shape)
    return f, rows[k, f], far[k, f]


def without_unused(corners, faces, shares, parts):
    """The same shapes without the corners no face uses: a shape made lighter keeps every corner it had, and the Nexus's skin came out with
    ten times as many corners as it shows. The faces keep their order, so their places in the pictures stay; `parts` gets its new counts."""
    used = np.zeros(len(corners), bool)
    used[np.asarray(faces)] = True
    new = np.cumsum(used) - 1
    ends = np.cumsum([0] + [int(n) for _, n, _ in parts])
    counts = [int(used[a:b].sum()) for a, b in zip(ends[:-1], ends[1:], strict=True)]
    return corners[used], new[np.asarray(faces)], shares[used], [(str(name), count, int(m)) for (name, _, m), count in zip(parts, counts, strict=True)]


def feet(corners, faces, parts, soft=SOFT):
    """Every hard part with the line where it comes out of the skin; and those that float away from all skin."""
    out, loose, first_c, first_f, skin = [], [], 0, 0, None
    for name, n, m in parts:
        n, m = int(n), int(m)
        own = faces[first_f:first_f + m]
        if name == "skin":
            skin = own
        elif name not in soft:
            for k, piece in enumerate(pieces(n, own, first_c)):
                mine = own[np.isin(own[:, 0], piece)]
                if not len(mine):                                     # a corner that no face uses, left behind when the shape was made lighter
                    continue
                edges = np.unique(np.sort(np.vstack((mine[:, :2], mine[:, 1:], mine[:, ::2])), 1), axis=0)
                foot = _foot(corners, skin, str(name), k, piece, edges) or _beside(corners, skin, str(name), k, piece, edges)
                (out if foot else loose).append(foot or (str(name), k, piece))
        first_c, first_f = first_c + n, first_f + m
    return out, loose


def _foot(corners, skin, name, k, piece, edges):
    used = np.unique(edges)
    c = corners[used]
    middle = c.mean(0)
    _, axis = _thick_end(corners, used)                               # it starts at its thick end
    beside = np.linalg.norm(c - middle - ((c - middle) @ axis)[:, None] * axis, axis=1)
    t = corners[skin]
    near = np.flatnonzero((t.max(1) >= c.min(0) - 0.1).all(1) & (t.min(1) <= c.max(0) + 0.1).all(1))
    if not len(near):
        return None
    t = t[near]
    line, face, at, u, w = _crossings(corners[edges[:, 0]], corners[edges[:, 1]], t[:, 0], t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
    if not len(line):
        return None
    p = corners[edges[line, 0]] * (1 - at)[:, None] + corners[edges[line, 1]] * at[:, None]
    deep = (p - middle) @ axis
    order = np.argsort(deep)
    gap = np.flatnonzero(np.diff(deep[order]) > max(beside.max(), 1.0))      # further on it may touch the other lip: that is not its foot
    keep = order[:gap[0] + 1] if len(gap) else order
    touched, kept = skin[near[face]], [keep[0]]                       # and only faces that hang together with the first one it goes through
    while True:
        more = [k for k in keep if k not in kept and np.isin(touched[k], touched[kept]).any()]
        if not more:
            break
        kept += more
    keep = np.array(kept)
    line, face, at, u, w, p = (x[keep] for x in (line, face, at, u, w, p))
    mid = p.mean(0)
    off = p - mid
    thick = float(np.linalg.norm(off - (off @ axis)[:, None] * axis, axis=1).max())
    return Foot(name, k, piece, edges[line], at, skin[near[face]], np.stack((1 - u - w, u, w), 1), mid, max(thick, 0.2))


def least(row):
    """At most four bones for each corner."""
    row = np.array(row, float)
    if row.shape[-1] > MOST:
        row[row < np.sort(row, -1)[..., -MOST][..., None]] = 0
    return row / row.sum(-1, keepdims=True)


def _reach(corners, neighbours, foot):
    """How much each corner of the skin belongs to a foot: 1 up to one and a half times its radius, 0 from three times on, along the skin."""
    held = np.unique(foot.holds)
    out = np.linalg.norm(corners[held] - foot.at, axis=1)
    whole = max(1.5 * foot.thick, out.max())                          # the faces it comes through must move with it as a whole
    end = max(3.0 * foot.thick, 2.0 * whole)
    far = dict(zip(held.tolist(), out.tolist(), strict=True))
    line = [(d, k) for k, d in far.items()]
    heapq.heapify(line)
    while line:
        d, k = heapq.heappop(line)
        if d > far.get(k, np.inf) or d > end:
            continue
        for n in neighbours[k]:
            e = d + float(np.linalg.norm(corners[n] - corners[k]))
            if e < min(far.get(n, np.inf), end):
                far[n] = e
                heapq.heappush(line, (e, n))
    k = np.array(list(far))
    x = np.clip((end - np.array(list(far.values()))) / (end - whole), 0, 1)
    return k, x * x * (3 - 2 * x)


def _neighbours(all_feet, most=3):
    """Two or three hard parts that stand on the same faces of the skin: they move as one. A whole row of teeth does not."""
    group = list(range(len(all_feet)))
    held = [set(f.holds.ravel().tolist()) for f in all_feet]
    for a in range(len(held)):
        for b in range(a):
            if held[a] & held[b] and group[a] != group[b]:
                group = [group[b] if g == group[a] else g for g in group]
    some = [[k for k, g in enumerate(group) if g == n] for n in sorted(set(group))]
    return [s for s in some if 1 < len(s) <= most]


def _calmer(own, near, neighbours, times):
    """The shares of some corners of the skin, spread over a longer way; skin that goes another way gives nothing."""
    own = own.copy()
    pairs = np.array([(a, b) for a in near.tolist() for b in neighbours[a]])
    pairs = pairs[np.minimum(own[pairs[:, 0]], own[pairs[:, 1]]).sum(1) > 0.6]
    for _ in range(times):
        total, count = own.copy(), np.ones(len(own))
        np.add.at(total, pairs[:, 0], own[pairs[:, 1]])
        np.add.at(count, pairs[:, 0], 1)
        own = total / count[:, None]
    return least(own)


def rooted(corners, faces, weights, parts, rounds=16, soft=SOFT, calm=0):
    """The same shares, with every hard part and the skin round its foot moving as one. `calm`: how often the shares of the skin near the
    feet are evened out first, for a long row of teeth on a lip that passes from one bone to the next within a few centimetres."""
    weights = np.array(weights, float)
    all_feet, _ = feet(corners, faces, parts, soft)
    if not all_feet:
        return weights
    skin_faces, first_f = None, 0
    for name, _, m in parts:
        if name == "skin":
            skin_faces = faces[first_f:first_f + int(m)]
        first_f += int(m)
    neighbours = {}
    for a, b, c in skin_faces.tolist():
        for x, y in ((a, b), (b, c), (c, a)):
            neighbours.setdefault(x, set()).add(y)
            neighbours.setdefault(y, set()).add(x)
    own = weights.copy()
    if calm:
        near = np.unique(np.concatenate([k for k, _ in (_reach(corners, neighbours, f) for f in all_feet)]))
        own = _calmer(own, near, neighbours, calm)
        weights = own.copy()
    reach = []
    for f in all_feet:
        k, x = _reach(corners, neighbours, f)
        first = np.einsum("ij,ijb->b", f.share, own[f.holds]) / len(f.share)
        alike = np.clip((np.minimum(own[k], first).sum(1) - 0.25) / 0.30, 0, 1)       # skin that goes another way, like the other half of a mouth, is not taken along
        reach.append((k, x * alike))
    total, most = np.zeros(len(corners)), np.zeros(len(corners))
    pull = [x / (1.001 - x) for _, x in reach]                         # where two feet reach the same skin, the one that holds it wholly decides
    for (k, x), g in zip(reach, pull, strict=True):
        total[k] += g
        most[k] = np.maximum(most[k], x)
    touched = np.flatnonzero(most > 0)
    few = _neighbours(all_feet)

    def rows_now():
        """What each hard part hangs on: the mean of the skin at its foot."""
        rows = [least(np.einsum("ij,ijb->b", f.share, weights[f.holds]) / len(f.share)) for f in all_feet]
        for some in few:
            one = least(np.mean([rows[k] for k in some], 0))
            for k in some:
                rows[k] = one
        return rows

    for _ in range(rounds):
        rows = rows_now()
        new = np.zeros((len(corners), weights.shape[1]))
        for (k, _), g, row in zip(reach, pull, rows, strict=True):
            new[k] += g[:, None] * row
        weights[touched] = least(own[touched] * (1 - most[touched])[:, None] + new[touched] * (most[touched] / total[touched])[:, None])
    for f, row in zip(all_feet, rows_now(), strict=True):
        weights[f.corners] = row
    return weights


def on_its_own_limb(rooted_, before, parts, bones, most=0.05, alike=0.5):
    """The rooted shares, with a limb's skin given back to its own bones, and how many corners were. A limb is a part with bones of its
    own: their names begin with the part's name and an underscore, as `floor_3_4` is a bone of `floor_3`.

    A TOOTH THAT STANDS WHERE TWO TENTACLES LIE AGAINST EACH OTHER, or two coils of one, takes skin of both along, and that skin then follows
    bones it never lay on: when the two part it is drawn out between them like a web, 4 m long in the Nexus's round Smash (2027-01-01). A
    corner of a limb gets the shares it had when the rooting gave it more than `most` of ANOTHER limb's bones than it had, or left it less
    than `alike` of what it had. The tooth stays on the skin that held most of its foot and parts from the other."""
    before, out = np.asarray(before, float), np.array(rooted_, float)
    own = {name: np.array([bone.startswith(f"{name}_") for bone in bones]) for name, *_ in parts}
    of_a_limb = np.any(list(own.values()), axis=0)
    first, back = 0, 0
    for name, count, _ in parts:
        count = int(count)
        if own[name].any():
            mine = slice(first, first + count)
            others = of_a_limb & ~own[name]
            more = out[mine][:, others].sum(1) - before[mine][:, others].sum(1)
            given = np.flatnonzero((more > most) | (np.minimum(out[mine], before[mine]).sum(1) < alike)) + first
            out[given] = before[given]
            back += len(given)
        first += count
    return out, back


def slips(corners, faces, weights, parts, names, places, clips, soft=SOFT):
    """`clips`: name -> pictures, each a table bone -> (turn, place). Answers for every clip, for each picture and
    foot, how far the middle of the foot and its worst edge have moved against the skin there; then the feet, and what floats."""
    all_feet, loose = feet(corners, faces, parts, soft)
    need = np.unique(np.concatenate([np.concatenate((f.ends.ravel(), f.holds.ravel())) for f in all_feet]))
    at = np.full(len(corners), -1)
    at[need] = np.arange(len(need))
    local = [corners[need] - places[n] for n in names]
    out = {}
    for clip, pictures in clips.items():
        far = np.zeros((len(pictures), len(all_feet), 2))
        for i, b in enumerate(pictures):
            x = np.zeros((len(need), 3))
            for j, n in enumerate(names):
                w = weights[need, j]
                on = np.flatnonzero(w)
                if len(on):
                    turn, place = b[n][:2]
                    x[on] += w[on, None] * (local[j][on] @ np.asarray(turn).T + place)
            for k, f in enumerate(all_feet):
                if not f.crosses:                                     # its end moved with the skin beside it, against where it really is
                    rows = np.einsum("ij,ijb->ib", f.share, weights[f.holds])
                    own = corners[f.ends[:, 0]]
                    held = sum(rows[:, j, None] * ((own - places[n]) @ np.asarray(b[n][0]).T + b[n][1]) for j, n in enumerate(names) if rows[:, j].any())
                    off = x[at[f.ends[:, 0]]] - held
                    far[i, k] = np.linalg.norm(off.mean(0)), np.linalg.norm(off, axis=1).max()
                    continue
                hard = x[at[f.ends[:, 0]]] * (1 - f.along)[:, None] + x[at[f.ends[:, 1]]] * f.along[:, None]
                off = hard - np.einsum("ij,ijk->ik", f.share, x[at[f.holds]])
                far[i, k] = np.linalg.norm(off.mean(0)), np.linalg.norm(off, axis=1).max()
        out[clip] = far
    return out, all_feet, loose
