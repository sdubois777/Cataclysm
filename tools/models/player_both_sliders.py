"""Gear that covers the skin wherever BOTH of the creator's sliders stand, and not only at the middle and the four single ends.

    from player_both_sliders import ends_that_cover, riding
    made = ends_that_cover(shapes, faces, skin, skin_faces)            # a cloth
    made = ends_that_cover(shapes, faces, skin, skin_faces, plates=[rows of points, ...])          # plates, each one stiff piece
    made.shapes, made.moved, made.lines                               # the piece again, how far each end moved in cm, what to print

Call it on the light nets right before an export. `shapes` and `skin` are {"Middle", "Weight_Low", "Weight_High", "Muscle_Low",
"Muscle_High"}: (N, 3) each, in cm, the same points in the same order on all five. It needs numpy and nothing else.

WHY. The game ADDS the change of the weight slider and the change of the muscle slider, for the skin and for the gear alike:
figure = Middle + w x (its end of weight - Middle) + m x (its end of muscle - Middle). A cloth is fitted on the five bodies one by one. Where it
lies loose at the middle and close at two ends, the two changes are both too small, and added up they lay it under the skin. The
owner, 2026-12-31, from play: "it seems like the clothes aren't adjusting as you change things."

THE WAY. No fifth morph target and no code in the game: what a corner lacks is laid half onto each of the two ends that make it, outward
along the skin. The middle is never touched. A CORNER is two sliders at their ends together; the four single ends are asked as well.
  WANTED at a corner is `LEAST` cm between skin and gear, or the place's own smallest gap at the middle and at the two ends where that is
  less, but never less than `FLOOR`.
  LOOKED AT are the gear's points, the middles of its edges and faces, AND the skin's own points that the gear covers at the middle:
  each looks out along its own direction for the gear before it. So a skin finer than the gear is seen between the gear's points too.
  A CLOTH takes the push spread softly over `REACH` cm, so that no dent and no bump is seen. A PLATE is moved as one stiff piece, and where a move is
  not enough, because it goes round a limb, it grows evenly from its middle: it is never dented.
What stands on a cloth (a cord, a lace) is not asked by itself: `riding` moves it with the cloth.

GEAR FITTED ON THE MAN AS HE WAS BEFORE 2026-12-31, 17:00, comes along to the man as he is now with `following`, on all five bodies and before
`ends_that_cover`. Until then every man's gear was fitted on ManA's shoulder tops, which stand up to 4 cm from the ones all men have now
(ManC's; `player_slider_ends.SHOULDERS_OF`). `old` and `new` are the skins of `player_clothes_body.Body(<the look's own folder>, "Man", which)` and of
`player_clothes_body.body_now(<that folder>, "Man", which)`. ONE CALL FOR A PIECE, a cloth or a plate or a rim alike:
    leather    shapes = following(shapes, old, new, skin_faces)        # the coat, its collar and its straps, one after the other
    robes      shapes = following(shapes, old, new, skin_faces)        # the robe and its hood; what lies on the head alone stays
    mail       shapes = following(shapes, old, new, skin_faces)        # the mantle before the plates over it: all take the same field
A helm stays with the head, which did not move. Gear fitted on `body_now` from the beginning needs no such call.
"""

from __future__ import annotations

import dataclasses

import numpy as np

MIDDLE = "Middle"
ENDS = ("Weight_Low", "Weight_High", "Muscle_Low", "Muscle_High")
SIDES = {-1: "Low", 1: "High"}
#: Every place of the two sliders that is asked: the four single ends and the four corners, each the ends that make it.
PLACES = tuple(tuple(f"{name}_{SIDES[side]}" for name, side in (("Weight", w), ("Muscle", m)) if side) for w in (-1, 0, 1) for m in (-1, 0, 1) if w or m)
LEAST, FLOOR = 0.25, 0.05        # cm between skin and gear
REACH = 6.0                      # cm a push is spread over on a cloth
ROUNDS = 14
#: How deep under the skin a gear is still looked for, and how far before it: deeper, a thin limb's far side answers.
DEEP, FAR = 2.5, 4.5
#: A skin's point and a face of the gear belong together when they lie within this at the middle: the ends slide a little along the skin.
TOGETHER = 6.0
BESIDE = 2.5


@dataclasses.dataclass
class Made:
    shapes: dict                 # the piece on the five bodies again; the middle is the one that was given
    moved: dict                  # {end: (N,) cm each point moved}
    lacks: list                  # after each round: the most any place still lacked, in cm
    lines: list                  # what to print


def triangles_of(faces: np.ndarray) -> np.ndarray:
    faces = np.asarray(faces, int)
    return faces if faces.shape[1] == 3 else faces[:, [[0, 1, 2], [0, 2, 3]]].reshape(-1, 3)


def normals_of(points: np.ndarray, triangles: np.ndarray) -> np.ndarray:
    a, b, c = (points[triangles[:, k]] for k in range(3))
    across, out = np.cross(b - a, c - a), np.zeros_like(points)
    for k in range(3):
        np.add.at(out, triangles[:, k], across)
    return out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-12)


def mixed(shapes: dict, place: tuple) -> np.ndarray:
    """The figure where the ends of `place` stand full: what the game adds up."""
    return shapes[MIDDLE] + sum(shapes[end] - shapes[MIDDLE] for end in place)


def pairs_within(a: np.ndarray, b: np.ndarray, reach: float) -> tuple:
    """(i, j, distance): every point i of `a` with every point j of `b` nearer than `reach`."""
    if not len(a) or not len(b):
        return np.zeros(0, int), np.zeros(0, int), np.zeros(0)
    low = np.minimum(a.min(0), b.min(0)) - reach
    size = ((np.maximum(a.max(0), b.max(0)) - low) / reach).astype(int) + 2
    cell_a, cell_b = (((p - low) / reach).astype(int) for p in (a, b))
    key = (cell_b * (size[1] * size[2], size[2], 1)).sum(1)
    order = np.argsort(key, kind="stable")
    key, found = key[order], []
    for x in (-1, 0, 1):
        for y in (-1, 0, 1):
            here = ((cell_a + (x, y, -1)) * (size[1] * size[2], size[2], 1)).sum(1)      # three cells in height stand side by side
            first, last = np.searchsorted(key, here, "left"), np.searchsorted(key, here + 2, "right")
            many = last - first
            i = np.repeat(np.arange(len(a)), many)
            j = order[np.arange(many.sum()) - np.repeat(np.cumsum(many) - many, many) + np.repeat(first, many)] if len(i) else np.zeros(0, int)
            far = np.linalg.norm(a[i] - b[j], axis=1)
            near = far < reach
            found.append((i[near], j[near], far[near]))
    return tuple(np.concatenate(k) for k in zip(*found, strict=True))


def closest(q: np.ndarray, a: np.ndarray, b: np.ndarray, c: np.ndarray) -> np.ndarray:
    """(R, 3): the shares of a, b and c in the point of each triangle nearest to each q; rows belong together."""
    ab, ac, aq, bq, cq = b - a, c - a, q - a, q - b, q - c
    d1, d2, d3, d4, d5, d6 = ((x * y).sum(1) for x, y in ((ab, aq), (ac, aq), (ab, bq), (ac, bq), (ab, cq), (ac, cq)))
    va, vb, vc = d3 * d6 - d5 * d4, d5 * d2 - d1 * d6, d1 * d4 - d3 * d2

    def over(x, y):
        return x / np.where(np.abs(y) < 1e-12, 1e-12, y)

    whole = va + vb + vc
    out = np.stack([over(va, whole), over(vb, whole), over(vc, whole)], 1)
    zero = np.zeros(len(q))
    for own, share in (((va <= 0) & (d4 - d3 >= 0) & (d5 - d6 >= 0), (zero, 1 - (t := over(d4 - d3, d4 - d3 + d5 - d6)), t)),
                       ((vb <= 0) & (d2 >= 0) & (d6 <= 0), (1 - (t := over(d2, d2 - d6)), zero, t)),
                       ((vc <= 0) & (d1 >= 0) & (d3 <= 0), (1 - (t := over(d1, d1 - d3)), t, zero)),
                       ((d6 >= 0) & (d5 <= d6), (zero, zero, zero + 1)), ((d3 >= 0) & (d4 <= d3), (zero, zero + 1, zero)), ((d1 <= 0) & (d2 <= 0), (zero + 1, zero, zero))):
        out[own] = np.stack(share, 1)[own]
    return out


def crossing(start: np.ndarray, way: np.ndarray, a: np.ndarray, b: np.ndarray, c: np.ndarray) -> tuple:
    """(how far along `way` each line meets its triangle, not a number where it does not; the shares of a, b, c there)."""
    ab, ac, at = b - a, c - a, start - a
    p = np.cross(way, ac)
    det = (ab * p).sum(1)
    det = np.where(np.abs(det) < 1e-12, np.nan, det)
    q = np.cross(at, ab)
    v, w = (at * p).sum(1) / det, (way * q).sum(1) / det
    far = (ac * q).sum(1) / det
    met = (v >= -1e-6) & (w >= -1e-6) & (v + w <= 1 + 1e-6)
    return np.where(met, far, np.nan), np.stack([1 - v - w, v, w], 1)


def samples_of(faces: np.ndarray, count: int) -> tuple:
    """(corners (S, 4), shares (S, 4)): the gear's points, the middles of its edges, the middles of its faces."""
    faces = np.asarray(faces, int)
    four = faces if faces.shape[1] == 4 else np.column_stack([faces, faces[:, 0]])
    share = (0.25,) * 4 if faces.shape[1] == 4 else (1 / 3, 1 / 3, 1 / 3, 0)
    edges = np.unique(np.sort(np.vstack([faces[:, [k, (k + 1) % faces.shape[1]]] for k in range(faces.shape[1])]), 1), axis=0)
    own = np.arange(count)
    corners = np.vstack([np.column_stack([own] * 4), edges[:, [0, 1, 0, 1]], four])
    shares = np.vstack([np.tile((1.0, 0, 0, 0), (count, 1)), np.tile((0.5, 0.5, 0, 0), (len(edges), 1)), np.tile(share, (len(faces), 1))])
    return corners, shares


class Between:
    """How far the gear lies before the skin: `gear_gaps` asked from the gear's samples, `skin_gaps` from the skin's points."""

    def __init__(self, shapes: dict, faces, skin: dict, skin_faces) -> None:
        self.triangles, self.skin_triangles = triangles_of(faces), triangles_of(skin_faces)
        middle, body = shapes[MIDDLE], skin[MIDDLE]
        self.corners, self.shares = samples_of(faces, len(middle))
        low, high = middle.min(0) - TOGETHER, middle.max(0) + TOGETHER
        centres = body[self.skin_triangles].mean(1)
        self.skin_triangles = self.skin_triangles[((centres > low) & (centres < high)).all(1)]
        own = np.unique(self.skin_triangles)
        i, j, _ = pairs_within(body[own], middle[self.triangles].mean(1), TOGETHER)
        self.skin_pairs = own[i], j
        self.covered = np.zeros(len(body), bool)
        self.covered = self.skin_gaps(shapes, skin, ())[0] > 0
        # THE SKIN THE GEAR BELONGS TO: what it covers and what lies within `BESIDE` cm of that and looks the same way. An arm that hangs
        # beside a shirt, or the other leg beside a trouser leg, does not push the cloth away: it would push it into the body.
        normals, inside = normals_of(body, self.skin_triangles), np.flatnonzero(self.covered)
        i, j, _ = pairs_within(body[own], body[inside], BESIDE)
        self.of_the_gear = self.covered.copy()
        self.of_the_gear[own[i[(normals[own[i]] * normals[inside[j]]).sum(1) > 0.5]]] = True
        self.own_triangle = self.of_the_gear[self.skin_triangles].all(1)

    def sampled(self, gear: np.ndarray) -> np.ndarray:
        return (gear[self.corners] * self.shares[:, :, None]).sum(1)

    def gear_gaps(self, shapes: dict, skin: dict, place: tuple) -> tuple:
        """((S,) each sample's distance from the gear's own skin, below nought under it, not a number where another skin is nearer or none is near;
        (S,) the same from another skin where that is the nearest; (S, 3) the direction out of the nearest skin)."""
        gear, body = self.sampled(mixed(shapes, place)), mixed(skin, place)
        normals = normals_of(body, self.skin_triangles)
        i, j, _ = pairs_within(gear, body[self.skin_triangles].mean(1), DEEP + 1.0)
        t = self.skin_triangles[j]
        share = closest(gear[i], *(body[t[:, k]] for k in range(3)))
        away = gear[i] - (body[t] * share[:, :, None]).sum(1)
        far = np.linalg.norm(away, axis=1)
        order = np.lexsort((far, i))
        first = order[np.concatenate([[True], i[order][1:] != i[order][:-1]])] if len(order) else order
        ways = np.zeros_like(gear)
        ways[i[first]] = (normals[t[first]] * share[first, :, None]).sum(1)
        far, own = np.where((away[first] * ways[i[first]]).sum(1) >= 0, far[first], -far[first]), self.own_triangle[j[first]]
        far = np.where(np.abs(far) > DEEP, np.nan, far)
        out, other = np.full((2, len(gear)), np.nan)
        out[i[first[own]]], other[i[first[~own]]] = far[own], far[~own]
        return out, other, ways / np.maximum(np.linalg.norm(ways, axis=1, keepdims=True), 1e-9)

    def skin_gaps(self, shapes: dict, skin: dict, place: tuple) -> tuple:
        """((P,) how far before each point of the skin the outermost gear lies, below nought: the skin stands out of it; the face and the shares there)."""
        gear, body = mixed(shapes, place), mixed(skin, place)
        normals, (i, j) = normals_of(body, self.skin_triangles), self.skin_pairs
        own = self.covered[i] if self.covered.any() else np.ones(len(i), bool)
        i, j = i[own], j[own]
        a, b, c = (gear[self.triangles[j, k]] for k in range(3))
        far, share = crossing(body[i], normals[i], a, b, c)
        looks = (np.cross(b - a, c - a) * normals[i]).sum(1) > 0            # the outer side only: not a turned-in edge, not the other leg's
        far = np.where(looks & (far > -DEEP) & (far < FAR), far, np.nan)
        met = np.flatnonzero(~np.isnan(far))
        order = met[np.lexsort((-far[met], i[met]))]
        first = order[np.concatenate([[True], i[order][1:] != i[order][:-1]])] if len(order) else order
        out, face, shares = np.full(len(body), np.nan), np.zeros(len(body), int), np.zeros((len(body), 3))
        out[i[first]], face[i[first]], shares[i[first]] = far[first], j[first], share[first]
        return out, face, shares


def beside(points: np.ndarray, body: np.ndarray, normals: np.ndarray, own: np.ndarray, reach: float = 4.0) -> tuple:
    """(i, j, share): which points of the skin stand for the direction out of it at each point of the gear, evened over `reach` cm; skin that
    looks another way than the nearest (the other leg's) does not count. Asked on the middle body, where the gear lies best, and kept."""
    i, j, far = pairs_within(points, body[own], reach)
    j = own[j]
    order = np.lexsort((far, i))
    first = order[np.concatenate([[True], i[order][1:] != i[order][:-1]])] if len(order) else order
    nearest = np.zeros_like(points)
    nearest[i[first]] = normals[j[first]]
    share = (1 - (far / reach) ** 2) ** 2 * np.clip((normals[j] * nearest[i]).sum(1), 0, 1)
    loose = np.setdiff1d(np.arange(len(points)), i)                # further off than that: the nearest skin there is
    at = np.array([own[np.linalg.norm(body[own] - points[k], axis=1).argmin()] for k in loose], int)
    return np.concatenate([i, loose]), np.concatenate([j, at]), np.concatenate([share, np.ones(len(loose))])


def seen_through(pieces: list, skin: dict, skin_faces) -> list:
    """Which of the pieces of one set, each (its five shapes, its faces), skin is seen through at any place of the sliders: the piece that is outermost
    there. WHERE PIECES LIE OVER EACH OTHER the outermost covers, and one that lies over another that covers needs no push of its own."""
    start = np.cumsum([0] + [len(shapes[MIDDLE]) for shapes, _ in pieces])
    whole = {which: np.vstack([shapes[which] for shapes, _ in pieces]) for which in (MIDDLE, *ENDS)}
    between = Between(whole, np.vstack([triangles_of(faces) + first for (_, faces), first in zip(pieces, start, strict=False)]), skin, skin_faces)
    found = set()
    for place in PLACES:
        gap, face, _ = between.skin_gaps(whole, skin, place)
        short = np.flatnonzero(gap < 0)
        found |= set((np.searchsorted(start, between.triangles[face[short], 0], "right") - 1).tolist())
    return sorted(found)


def outward(count: int, told: tuple, normals: np.ndarray) -> np.ndarray:
    """(N, 3): the direction out of the skin at each of `count` points of the gear, from `beside`."""
    i, j, share = told
    out = np.zeros((count, 3))
    np.add.at(out, i, normals[j] * share[:, None])
    return out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-9)


def near_and_alike(points: np.ndarray, ways: np.ndarray) -> tuple:
    """(i, j, share): how much of a push at point j reaches point i of a cloth: less with the distance, nothing at `REACH` cm, and nothing where
    the skin under the two looks different ways (the front and the back of a leg)."""
    i, j, far = pairs_within(points, points, REACH)
    return i, j, (1 - (far / REACH) ** 2) ** 2 * np.clip(2 * (ways[i] * ways[j]).sum(1), 0, 1)


def spread(push: np.ndarray, near: tuple) -> np.ndarray:
    """A push at each point spread softly over its neighbours: the largest that reaches a point counts."""
    i, j, share = near
    out = push.copy()
    np.maximum.at(out, i, push[j] * share)
    return out


def spread_ways(steps: np.ndarray, near: tuple) -> np.ndarray:
    """Steps with ways of their own, spread as `spread` does: every point takes the mean way of those that reach it, as far as the largest."""
    long = np.linalg.norm(steps, axis=1)
    if not long.any():
        return steps
    i, j, share = near
    way = np.zeros_like(steps)
    np.add.at(way, i, steps[j] * share[:, None])
    return way / np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-9) * spread(long, near)[:, None]


def ends_that_cover(shapes: dict, faces, skin: dict, skin_faces, plates=None, least: float = LEAST, apart: bool = True, most_cm: float = np.inf) -> Made:
    """The piece with four ends that cover at the corners as well. `plates`: rows of points, each moved as one stiff piece; without it the
    piece is a cloth. `apart`: a cloth is also moved out of ANOTHER skin than its own (an arm beside a shirt); not for gear that lies in an armpit between
    the two and has nowhere to go. `most_cm`: no end moves any point further than this; what it lacks then stays, and `lacks` says so."""
    shapes, skin = ({which: np.asarray(p, float).copy() for which, p in told.items()} for told in (shapes, skin))
    given = {which: p.copy() for which, p in shapes.items()}
    between = Between(shapes, faces, skin, skin_faces)
    if not between.own_triangle.any():              # it lies before none of the skin it was asked about
        return Made(shapes, {end: np.zeros(len(shapes[MIDDLE])) for end in ENDS}, [0.0], ["covers none of this skin; nothing moved"])
    gear_own, skin_own = {}, {}
    for place in ((), *((end,) for end in ENDS)):
        gear_own[place], skin_own[place] = between.gear_gaps(shapes, skin, place)[0], between.skin_gaps(shapes, skin, place)[0]
    body_points = np.unique(between.skin_triangles[between.own_triangle])
    count, looks = len(shapes[MIDDLE]), {which: normals_of(skin[which], between.skin_triangles) for which in (MIDDLE, *ENDS)}
    told = beside(shapes[MIDDLE], skin[MIDDLE], looks[MIDDLE], body_points)
    ways = {which: outward(count, told, looks[which]) for which in looks}
    near = near_and_alike(shapes[MIDDLE], ways[MIDDLE]) if plates is None else None

    def wanted(own, place):
        told = np.stack([own[()], *(own[(end,)] for end in place)])
        smallest = np.where(np.isnan(told).all(0), least, np.nanmin(np.where(np.isnan(told), np.inf, told), 0))
        return np.clip(smallest, FLOOR, least)

    # A FACE OF THE GEAR THAT CUTS INTO THE SKIN ON THE MIDDLE BODY AS WELL (an edge turned in) may go as deep as there: its points may not.
    tucked = np.where((between.shares.max(1) < 1) & (gear_own[()] < FLOOR), gear_own[()], FLOOR)
    want = {place: (np.minimum(wanted(gear_own, place), np.where(tucked < FLOOR, tucked, np.inf)), wanted(skin_own, place)) for place in PLACES}
    lacks, best = [], None
    while True:
        push, aside, most = {end: np.zeros(count) for end in ENDS}, {end: np.zeros((count, 3)) for end in ENDS}, 0.0
        for place in PLACES:
            lack = np.zeros(count)
            own_gap, other_gap, out = between.gear_gaps(shapes, skin, place)
            # OUT OF ANOTHER SKIN (an arm beside a shirt, the other leg) the gear's points are moved along THAT skin's direction.
            into = np.flatnonzero((other_gap[:count] < 0.0)) if apart else np.zeros(0, int)
            for end in place:
                step = -other_gap[into, None] * out[into] / len(place)
                more = np.linalg.norm(step, axis=1) > np.linalg.norm(aside[end][into], axis=1)
                aside[end][into[more]] = step[more]
            most = max(most, float(-other_gap[into].min(initial=0.0)))
            short = np.nan_to_num(want[place][0] - own_gap, nan=0.0)
            for k in range(4):
                own = (between.shares[:, k] > 0) & (short > 0)
                np.maximum.at(lack, between.corners[own, k], short[own])
            gap, face, _ = between.skin_gaps(shapes, skin, place)
            short = np.nan_to_num(want[place][1] - gap, nan=0.0)
            own = np.flatnonzero(short > 0)
            for k in range(3):
                np.maximum.at(lack, between.triangles[face[own], k], short[own])
            most = max(most, float(lack.max()))
            for end in place:
                push[end] = np.maximum(push[end], lack / len(place))
        if best is None or most < min(lacks):
            best = {which: p.copy() for which, p in shapes.items()}
        lacks.append(most)
        # IT STOPS WHERE A ROUND GAINS NOTHING: between two folds of skin, as in the armpit, there may be no room, and going on would only throw the
        # cloth from one to the other. The best round is given back.
        if most < 0.01 or len(lacks) > ROUNDS or (len(lacks) > 2 and min(lacks[-2:]) > 0.9 * min(lacks[:-2])):
            break
        for end in ENDS:
            if plates is None:
                shapes[end] += spread(push[end], near)[:, None] * ways[end] + spread_ways(aside[end], near)
            elif push[end].any():
                stiffly(shapes[end], plates, push[end], ways[end])
            if np.isfinite(most_cm):
                step = shapes[end] - given[end]
                far = np.linalg.norm(step, axis=1)
                for rows in plates or ():        # a plate stays as stiff as it is: all of it is held back alike
                    far[rows] = far[rows].max()
                shapes[end] = given[end] + step * np.minimum(1.0, most_cm / np.maximum(far, 1e-9))[:, None]
    shapes = best
    moved = {end: np.linalg.norm(shapes[end] - given[end], axis=1) for end in ENDS}
    lines = [f"lacked {lacks[0]:.2f} cm at the most, {min(lacks):.2f} after {int(np.argmin(lacks))} rounds; moved at the most "
             + ", ".join(f"{end} {moved[end].max(initial=0):.2f}" for end in ENDS) + " cm"]
    return Made(shapes, moved, lacks, lines)


def together(shapes: dict, apart: float, chunk: int = 800) -> dict:
    """The same nets with ends that MOVE AS ONE: each point's way from the middle body to an end becomes the mean of the ways round it, whatever layer they are
    of (`apart` cm is the distance at which another point counts 0.6). Every end was draped for itself and has folds of its own; added up, one's fold
    pushes a strap or a panel through the cloth it lies on. This way each body wears the middle one's folds and layers. The middle stays as it is. The
    left and the right half do not pull at each other, but within 1.5 cm of the middle line."""
    middle = np.asarray(shapes[MIDDLE], float)
    ends = [which for which in shapes if which != MIDDLE]
    ways = np.stack([np.asarray(shapes[which], float) - middle for which in ends], 1)
    half = np.where(np.abs(middle[:, 0]) < 1.5, 0.0, np.sign(middle[:, 0]))
    order = np.argsort(middle[:, 2])                            # by height, so that each chunk asks only the points at its own height
    height, out = middle[order, 2], np.empty_like(ways)
    for start in range(0, len(order), chunk):
        mine = order[start:start + chunk]
        low, high = np.searchsorted(height, (middle[mine, 2].min() - 4.0 * apart, middle[mine, 2].max() + 4.0 * apart))
        near = order[low:high]
        far = (middle[mine] ** 2).sum(1)[:, None] + (middle[near] ** 2).sum(1)[None] - 2.0 * middle[mine] @ middle[near].T
        weight = np.exp(-np.maximum(far, 0.0) / (2.0 * apart * apart)) * (half[mine][:, None] * half[near][None] >= 0.0)
        weight /= weight.sum(1, keepdims=True)
        out[mine] = (weight @ ways[near].reshape(len(near), -1)).reshape(len(mine), *ways.shape[1:])
    return {MIDDLE: shapes[MIDDLE], **{which: middle + out[:, n] for n, which in enumerate(ends)}}


def folded(which: np.ndarray, points: np.ndarray, ways: np.ndarray, triangles: np.ndarray, reach: float = 4.0) -> np.ndarray:
    """Whether the skin's own way out of each point of `which`, straight or up to 20 degrees beside it, meets the skin again: the back of an ear, its root, a nostril.
    Nothing is seen of it from outside."""
    a, b, c = (points[triangles[:, k]] for k in range(3))
    middle, out = (a + b + c) / 3, np.zeros(len(which), bool)
    for n, point in enumerate(which):
        near = np.flatnonzero((np.abs(middle - points[point]).max(1) < reach + 1.0) & (triangles != point).all(1))
        aside = np.cross(ways[point], np.eye(3)[np.abs(ways[point]).argmin()])
        aside /= np.linalg.norm(aside) + 1e-9
        for step in (np.zeros(3), aside, -aside, np.cross(ways[point], aside), -np.cross(ways[point], aside)):
            way = ways[point] + 0.364 * step
            far = crossing(np.repeat(points[point][None], len(near), 0), np.repeat((way / np.linalg.norm(way))[None], len(near), 0), a[near], b[near], c[near])[0]
            out[n] |= ((far > 0.02) & (far < reach)).any()
    return out


def last_points_out(shapes: dict, faces, skin: dict, skin_faces, skull: np.ndarray, out: float = 0.1, reach: float = 2.5, most_cm: float = 1.5, deepest: float = 99.0) -> Made:
    """The gentle way: only the points of skin that stand out of the outermost gear are covered, and nothing is moved further than that takes. For gear
    that fits the five bodies and lacks a little at the corners. Only skin that is SEEN is asked, as the engine's test asks it (`Cataclysm.GearFits.`): each such point lifts the
    triangle over it along its own direction, at the ends that make that place, and the gear within `reach` cm with it. `skull`: which points are the head's,
    which are asked where they stand out on the middle body as well. `deepest`: what lies further in than that is another side of
    the gear, met past its edge, and is not asked."""
    shapes = {which: np.asarray(p, float).copy() for which, p in shapes.items()}
    skin = {which: np.asarray(p, float) for which, p in skin.items()}
    given, between, lacks, best = {which: p.copy() for which, p in shapes.items()}, Between(shapes, faces, skin, skin_faces), [], None
    drawn = np.zeros(len(skin[MIDDLE]), bool)
    drawn[np.unique(between.skin_triangles)] = True
    between.covered = np.ones(len(drawn), bool)
    first = between.skin_gaps(shapes, skin, ())[0]
    behind = np.flatnonzero(drawn & skull & (first < 0))           # a helmet lies behind the back of an ear, and no skin stands out of it there
    drawn[behind[folded(behind, skin[MIDDLE], normals_of(skin[MIDDLE], between.skin_triangles), between.skin_triangles)]] = False
    between.covered = drawn & ((first > 0) | (skull & ~np.isnan(first)))
    if not between.covered.any():
        return Made(shapes, {end: np.zeros(len(shapes[MIDDLE])) for end in ENDS}, [0.0], ["covers none of this skin; nothing moved"])
    looks = normals_of(shapes[MIDDLE], between.triangles)
    i, j, far = pairs_within(shapes[MIDDLE], shapes[MIDDLE], reach)
    near = i, j, (1 - (far / reach) ** 2) ** 2 * np.clip(2 * (looks[i] * looks[j]).sum(1), 0, 1)
    while True:
        steps, most = {end: np.zeros_like(shapes[MIDDLE]) for end in ENDS}, 0.0
        for place in PLACES:
            gap, face, _ = between.skin_gaps(shapes, skin, place)
            short = np.flatnonzero((gap < 0) & (gap > -deepest))
            if not len(short):
                continue
            most = max(most, float(-gap[short].min()))
            ways = normals_of(mixed(skin, place), between.skin_triangles)[short] * (out - gap[short])[:, None] / len(place)
            for end in place:
                for k in range(3):
                    at = between.triangles[face[short], k]
                    for point, way in zip(at, ways, strict=True):
                        if np.linalg.norm(way) > np.linalg.norm(steps[end][point]):
                            steps[end][point] = way
        if best is None or most < min(lacks):
            best = {which: p.copy() for which, p in shapes.items()}
        lacks.append(most)
        if most == 0.0 or len(lacks) > ROUNDS:
            break
        for end in ENDS:
            step = shapes[end] + spread_ways(steps[end], near) - given[end]
            shapes[end] = given[end] + step * np.minimum(1.0, most_cm / np.maximum(np.linalg.norm(step, axis=1), 1e-9))[:, None]
    moved = {end: np.linalg.norm(best[end] - given[end], axis=1) for end in ENDS}
    return Made(best, moved, lacks, [f"skin stood {lacks[0]:.2f} cm out at the most, {min(lacks):.2f} after {int(np.argmin(lacks))} rounds; moved at the most "
                                     + ", ".join(f"{end} {moved[end].max(initial=0):.2f}" for end in ENDS) + " cm"])


def halved(triangles: np.ndarray, count: int) -> tuple:
    """((S, 2): the two points each asked place lies halfway between, a point itself first; the triangles, each cut in four)."""
    sides = np.sort(np.concatenate([triangles[:, [k, (k + 1) % 3]] for k in range(3)]), 1)
    pairs, at = np.unique(sides, axis=0, return_inverse=True)
    ab, bc, ca = (at.reshape(-1).reshape(3, -1) + count)
    a, b, c = triangles.T
    return np.vstack([np.column_stack([np.arange(count)] * 2), pairs]), np.vstack([np.column_stack(k) for k in ((a, ab, ca), (ab, b, bc), (ca, bc, c), (ab, bc, ca))])


def ends_that_lie_under(shapes: dict, faces, plates: dict, plate_faces, reach: float = 2.0, least: float = 0.1, most_cm: float = 1.5) -> Made:
    """The other way round: a CLOTH with four ends that stay under the plates over it (`plates`, the five shapes, of one net or of many put together),
    at the single ends and at the corners. For cloth that lies on skin nobody sees: a thigh plate stays where its look has it, and the hose under
    it gives way. Only cloth that a plate covers on the middle body is asked, at its points and at the middles of its edges, for a coarse
    mail comes through between its points; a dent is spread over `reach` cm and no end's is deeper than `most_cm`."""
    shapes, plates = ({which: np.asarray(p, float).copy() for which, p in told.items()} for told in (shapes, plates))
    given, lacks, best = {which: p.copy() for which, p in shapes.items()}, [], None
    ends_of, finer = halved(triangles_of(faces), len(shapes[MIDDLE]))

    def asked() -> dict:
        return {which: p[ends_of].mean(1) for which, p in shapes.items()}

    between = Between(plates, plate_faces, asked(), finer)
    looks = normals_of(shapes[MIDDLE], triangles_of(faces))
    i, j, far = pairs_within(shapes[MIDDLE], shapes[MIDDLE], reach)
    near = i, j, (1 - (far / reach) ** 2) ** 2 * np.clip(2 * (looks[i] * looks[j]).sum(1), 0, 1)
    # THE WAY IN IS THE SAME IN EVERY ROUND, evened over the points near by: along its own newest faces a cloth that is pressed folds into itself.
    ways = {end: outward(len(looks), near, normals_of(shapes[end], triangles_of(faces))) for end in ENDS}
    own = between.skin_gaps(plates, asked(), ())[0]
    want = np.where(np.isnan(own), 0.0, np.clip(own, 0.0, least))
    while True:
        push, now = {end: np.zeros(len(shapes[MIDDLE])) for end in ENDS}, asked()
        for place in PLACES:
            lack = np.where(between.covered, np.nan_to_num(want - between.skin_gaps(plates, now, place)[0], nan=0.0), 0.0).clip(0)
            for end in place:
                for k in range(2):
                    np.maximum.at(push[end], ends_of[:, k], lack / len(place))
        most = max(float(lack.max(initial=0)) for lack in push.values())
        if best is None or most < min(lacks):
            best = {which: p.copy() for which, p in shapes.items()}
        lacks.append(most)
        if most < 0.01 or len(lacks) > ROUNDS:
            break
        for end in ENDS:
            shapes[end] -= spread(push[end], near)[:, None] * ways[end]
            step = shapes[end] - given[end]
            shapes[end] = given[end] + step * np.minimum(1.0, most_cm / np.maximum(np.linalg.norm(step, axis=1), 1e-9))[:, None]
    moved = {end: np.linalg.norm(best[end] - given[end], axis=1) for end in ENDS}
    lines = [f"stood {lacks[0]:.2f} cm out at the most, {min(lacks):.2f} after {int(np.argmin(lacks))} rounds; pressed in at the most "
             + ", ".join(f"{end} {moved[end].max(initial=0):.2f}" for end in ENDS) + " cm"]
    return Made(best, moved, lacks, lines)


def stiffly(points: np.ndarray, plates, push: np.ndarray, ways: np.ndarray) -> None:
    """Moves each plate by the smallest shift that gives every point its push along its way; what no shift can give, because the plate goes
    round a limb, it gets by growing evenly from its middle."""
    for rows in plates:
        need, way = push[rows], ways[rows]
        own = need > 0
        if not own.any():
            continue
        shift = np.zeros(3)
        for _ in range(60):
            short = need[own] - way[own] @ shift
            k = short.argmax()
            if short[k] < 1e-3:
                break
            shift += 0.5 * short[k] * way[own][k]
        left = need[own] - way[own] @ shift
        middle = points[rows].mean(0)
        out = ((points[rows][own] - middle) * way[own]).sum(1)
        more = max(0.0, float((left / np.maximum(out, 2.0)).max())) if left.max() > 1e-3 else 0.0
        points[rows] = middle + (points[rows] - middle) * (1 + more) + shift


def following(shapes: dict, old: dict, new: dict, skin_faces, full: float = 4.0, fade: float = 6.0, soft: float = 1.1) -> dict:
    """The piece on the five bodies `new`, which was fitted on the five bodies `old` (the same points of skin): each of its points moves as the skin
    under it does. ONE SMOOTH FIELD FOR EVERY PIECE, so that a rim stays on its plate and a plate over its mail: the skin's own steps,
    evened over `soft` cm of skin round the nearest place, whole up to `full` cm off the skin and nothing at `full` + `fade` cm."""
    triangles, out = triangles_of(skin_faces), {}
    for which, points in shapes.items():
        step, points = np.asarray(new[which], float) - old[which], np.asarray(points, float)
        a, b, c = (old[which][triangles[:, k]] for k in range(3))
        size = np.zeros(len(step))
        for k in range(3):
            np.add.at(size, triangles[:, k], np.linalg.norm(np.cross(b - a, c - a), axis=1))
        moved = np.zeros_like(points)
        near = np.flatnonzero(((points > old[which][np.abs(step).max(1) > 1e-6].min(0, initial=np.inf) - full - fade)
                               & (points < old[which][np.abs(step).max(1) > 1e-6].max(0, initial=-np.inf) + full + fade)).all(1))
        for rows in np.array_split(near, len(near) // 400 + 1):
            i, j, far = pairs_within(points[rows], old[which], full + fade)
            least = np.full(len(rows), full + fade)
            np.minimum.at(least, i, far)
            share = size[j] * np.exp((least[i] ** 2 - far**2) / (2 * soft**2))
            whole, sum_of = np.bincount(i, share, len(rows)), np.zeros((len(rows), 3))
            np.add.at(sum_of, i, step[j] * share[:, None])
            t = np.clip((least - full) / fade, 0, 1)
            moved[rows] = sum_of / np.maximum(whole, 1e-12)[:, None] * (1 - t * t * (3 - 2 * t))[:, None]
        out[which] = points + moved
    return out


def riding(net: dict, given: dict, made: dict, reach: float = 3.0) -> dict:
    """The five shapes of what stands on a cloth (a cord, a lace), moved with the cloth: `given` and `made` are the cloth's shapes before and after."""
    i, j, far = pairs_within(net[MIDDLE], given[MIDDLE], reach)
    share = 1 / (far + 0.15) ** 2
    whole = np.bincount(i, share, len(net[MIDDLE]))
    out = {MIDDLE: net[MIDDLE]}
    for end in ENDS:
        step = np.zeros_like(net[end])
        np.add.at(step, i, (made[end] - given[end])[j] * share[:, None])
        out[end] = net[end] + step / np.maximum(whole, 1e-9)[:, None]
    return out
