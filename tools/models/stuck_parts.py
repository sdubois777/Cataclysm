"""Horns, claws, teeth, ribs and spines must stay where they stand in the skin while a creature moves.

A hard part is stiff, so all its corners get the same share of the bones. The skin follows several bones, and round a foot that hangs on one bone it slides past the
part: the owner saw it on the boss of the Void, "shifting through his skin". `held` gives a part the shares of the skin at its foot and the skin round the foot the same
ones, whole within one and a half times the foot's radius and gone at three times. `slides` measures it: how far the skin round each foot leaves the part, and how far
the part bends. Nothing in here needs Blender except the table over whole creatures:

    python blender_slot.py --geometry --background --factory-startup -t 4 --python stuck_parts.py -- <hound|imp|sentinel> [before]
"""

from __future__ import annotations

import heapq
import pathlib
import sys
from dataclasses import dataclass

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
#: The skin moves wholly with the part within the first and not at all with it beyond the second, in radii of the foot.
WHOLE, GONE = 1.5, 3.0
#: A piece of the Sentinel with that many corners is a trunk or a skull, not a horn.
LARGE = 250
#: What may be left, in centimetres and degrees.
SLIDES, BENDS = 1.0, 1.0


@dataclass
class Part:
    """One hard part: its corners' numbers, how many of them make a ring, and its feet: which ring, where, how thick, and the skin's corners round it."""

    corners: np.ndarray
    sides: int
    feet: list

    def middles(self, places):
        rows = len(self.corners) // self.sides
        return places[self.corners[: rows * self.sides]].reshape(rows, self.sides, 3).mean(1)


def split(count, faces):
    """The number of the piece each corner belongs to, by the faces that join them."""
    piece = np.arange(count)
    ends = np.array([(f[0], k) for f in faces for k in f[1:]])
    while True:
        before = piece.copy()
        low = np.minimum(piece[ends[:, 0]], piece[ends[:, 1]])
        np.minimum.at(piece, ends[:, 0], low)
        np.minimum.at(piece, ends[:, 1], low)
        piece = piece[piece]
        if (piece == before).all():
            return piece


def parts(corners, faces, skin=None, share=None):
    """How many corners the skin has (they come first), and every hard part that grows from it. Without `skin` the largest piece is it.

    With `share` every part has ONE foot, at its thick end, and round it counts only skin that is joined to the place where it grows and moves with the part's bone:
    a horn that curves back over a shoulder has no foot there, and an upper tooth none in the lower lip."""
    piece = split(len(corners), faces)
    names, many = np.unique(piece, return_counts=True)
    skin = skin or int(np.flatnonzero(piece == names[many.argmax()]).max()) + 1
    three = np.array([(f[0], f[k], f[k + 1]) for f in faces if max(f) < skin for k in range(1, len(f) - 1)])
    middle = corners[three].mean(1)
    way = np.cross(corners[three[:, 1]] - corners[three[:, 0]], corners[three[:, 2]] - corners[three[:, 0]])
    way /= np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-9)
    joined = neighbours(faces, skin) if share is not None else None
    first = {}
    for f in faces:
        if min(f) >= skin:
            first.setdefault(int(piece[f[0]]), f)
    out = []
    for name, face in sorted(first.items()):
        mine = np.flatnonzero(piece == name)
        one = Part(mine, max(abs(int(face[3]) - int(face[0])), 3) if len(face) > 3 else len(mine), [])
        rings = one.middles(corners)
        thick = np.linalg.norm(corners[mine[: len(rings) * one.sides]].reshape(len(rings), one.sides, 3) - rings[:, None], axis=2).mean(1)
        gap = np.linalg.norm(rings[:, None] - middle[None], axis=2)
        near = np.argsort(gap, 1)[:, :4]
        high = np.mean([((rings - middle[near[:, k]]) * way[near[:, k]]).sum(1) for k in range(4)], 0)
        if share is not None:
            order = range(len(rings) - 1) if thick[0] >= thick[-1] else range(len(rings) - 1, 0, -1)
            step = 1 if thick[0] >= thick[-1] else -1
            root = 0 if step == 1 else len(rings) - 1
            if high[root] <= 0:
                root = next((k + step for k in order if high[k + step] > 0), root)
            one.feet.append(_grows(corners[:skin], three, joined, rings[root], max(float(thick[root]), 0.4), int(root), share[:skin, int(share[mine].mean(0).argmax())]))
            out.append(one)
            continue
        cross = [k + (abs(high[k + 1]) < abs(high[k])) for k in range(len(rings) - 1) if (high[k] > 0) != (high[k + 1] > 0)]
        for k in sorted(set(cross)) or [int(gap.min(1).argmin())]:
            wide = max(float(thick[k]), 0.4)
            near = np.flatnonzero(np.linalg.norm(corners[:skin] - rings[k], axis=1) <= WHOLE * wide)
            one.feet.append((int(k), rings[k], wide, near if len(near) else three[gap[k].argmin()]))
        out.append(one)
    return skin, out


def neighbours(faces, skin):
    """For each corner of the skin the corners it shares an edge with."""
    joined = [set() for _ in range(skin)]
    for f in faces:
        if max(f) < skin:
            for k in range(len(f)):
                joined[f[k]].add(f[(k + 1) % len(f)])
                joined[f[(k + 1) % len(f)]].add(f[k])
    return joined


def _grows(body, three, joined, place, wide, ring, own):
    """The foot of a part at `place`, and the skin that belongs to it. `own`: how much each corner of the skin follows the part's bone."""
    away = np.linalg.norm(body - place, axis=1)
    mine = np.flatnonzero((own > 0.3) & (away <= GONE * wide + 1))
    first = int(mine[away[mine].argmin()]) if len(mine) else int(away.argmin())
    reach = along(body, joined, [first], 3 * WHOLE * wide)
    near = np.flatnonzero((away <= WHOLE * wide) & np.isfinite(reach))
    if not len(near):
        faces = three[(three == first).any(1)]
        near = faces[np.linalg.norm(body[faces].mean(1) - place, axis=1).argmin()]
    return ring, place, wide, near


def along(corners, joined, starts, far):
    """How far each corner lies from the starts when one goes along the skin's edges, up to `far`."""
    out = np.full(len(corners), np.inf)
    out[starts] = 0
    line = [(0.0, int(k)) for k in starts]
    while line:
        at, k = heapq.heappop(line)
        if at > out[k]:
            continue
        for n in joined[k]:
            there = at + float(np.linalg.norm(corners[n] - corners[k]))
            if there < out[n] and there <= far:
                out[n] = there
                heapq.heappush(line, (there, n))
    return out


def held(corners, faces, share, stays=(), turns_with=(), most=4, skin=None, roots=False):
    """The shares once every hard part is stiff and the skin round its feet goes with it. A part that hangs wholly on a bone of `stays` (the numbers of claws, jaw,
    head) keeps it, and only the skin follows. `turns_with`: the bones of the trunk, which turn only a little against each other.
    `skin`, `roots`: see `parts`."""
    skin, found = parts(corners, faces, skin, share if roots else None)
    most = min(most, share.shape[1])
    share, body = share.copy(), corners[:skin]
    joined = neighbours(faces, skin)
    was = share[:skin].copy()
    total, given, pull = np.zeros(skin), np.zeros((skin, share.shape[1])), np.zeros(skin)
    # WHAT SHARES A CORNER OF THE SKIN is one piece: two spines side by side cannot each have it.
    stay = [share[one.corners].mean(0).max() > 0.999 and int(share[one.corners[0]].argmax()) in stays for one in found]
    bone = [int(share[one.corners[0]].argmax()) for one in found]
    zones = [set(np.concatenate([foot[3] for foot in one.feet]).tolist()) for one in found]
    for a in range(len(found)):
        for b in range(a):
            if stay[a] and stay[b] and bone[a] != bone[b] and zones[a] & zones[b]:
                stay[a] = stay[b] = False  # an upper and a lower tooth in the corner of the mouth: both go with the skin there
    group = list(range(len(found)))
    for a in range(len(found)):
        for b in range(a):
            if not stay[a] and not stay[b] and zones[a] & zones[b]:
                group = [group[b] if g == group[a] else g for g in group]
    for k, one in enumerate(found):
        if stay[k]:
            own = share[one.corners].mean(0)
        else:
            own = np.mean([was[foot[3]].mean(0) for n, other in enumerate(found) if group[n] == group[k] for foot in other.feet], 0)
            # Shares of bones that turn far against each other would squeeze a stiff part: it follows the trunk or ONE other bone.
            if turns_with:
                row = np.array([name in turns_with for name in range(len(own))])
                own = own * row if own[row].sum() >= own[~row].max() else np.eye(len(own))[np.where(row, 0, own).argmax()]
            own = np.where((own >= np.sort(own)[-most]) & (own > 0.02), own, 0)
            own = own / own.sum()
        share[one.corners] = own
        for _, place, wide, near in one.feet:
            away = np.linalg.norm(body - place, axis=1) / wide
            reach = along(body, joined, near, 1.6 * GONE * wide)
            # A leg that only passes near a rib is no skin round its foot: one must get there along the skin.
            pulls = np.where(np.isfinite(reach), np.clip((GONE - away) / (GONE - WHOLE), 0, 1), 0)
            pulls[near] = 1
            says = pulls / np.maximum(away, 0.05) ** 8
            says[near] *= 1e9
            total += says
            given += says[:, None] * own
            pull = np.maximum(pull, pulls)
    moved = pull > 0
    new = was[moved] * (1 - pull[moved])[:, None] + pull[moved][:, None] * given[moved] / total[moved][:, None]
    limit = np.sort(new, 1)[:, -most][:, None]
    new = np.where((new >= limit) & (new > 0.004), new, 0)
    share[:skin][moved] = new / new.sum(1, keepdims=True)
    return share


def _stiff(a, b):
    """The turn and the place that carry the points `a` best to `b`."""
    p, q = a.mean(0), b.mean(0)
    u, _, v = np.linalg.svd((a - p).T @ (b - q))
    turn = v.T @ np.diag((1, 1, np.sign(np.linalg.det(v.T @ u.T)))) @ u.T
    return turn, q - turn @ p


def _inside(three, place):
    """How much of each corner of a triangle there is in the place of it that lies nearest."""
    a, b, c = three
    way = np.linalg.lstsq(np.stack((b - a, c - a), 1), place - a, rcond=None)[0]
    out = np.clip((1 - way.sum(), *way), 0, None)
    return out / out.sum()


def _between(a, b):
    return np.degrees(np.arccos(np.clip(a @ b / np.linalg.norm(a) / np.linalg.norm(b), -1, 1)))


def slides(corners, faces, share, names, joints, poses, roots=False, skin=None):
    """For every hard part: on which bone it hangs most, where its foot is and how thick, how far the skin round a
    foot leaves it and in which pose, how far it bends and in which pose, how long it is and how many feet it has."""
    skin, found = parts(corners, faces, skin, share if roots else None)
    rows = []
    for one in found:
        rings = len(one.corners) // one.sides
        near = [foot[3] for foot in one.feet]
        foot = [one.corners[max(k - 1, 0) * one.sides : min(k + 2, rings) * one.sides] for k, *_ in one.feet]
        # Is no corner of the skin that near, the place of the foot itself in the triangle round it is asked.
        shares_of = [_inside(corners[f[3]], f[1]) if np.linalg.norm(corners[f[3]] - f[1], axis=1).min() > WHOLE * f[2] else None for f in one.feet]
        need = np.unique(np.concatenate([one.corners, *near]))
        rest, worst = corners[need], [0.0, None, 0.0, None]
        place = {int(k): n for n, k in enumerate(need)}
        at = [(np.array([place[int(k)] for k in a]), np.array([place[int(k)] for k in b])) for a, b in zip(foot, near, strict=True)]
        mine = np.array([place[int(k)] for k in one.corners[: rings * one.sides]])
        used = [(k, share[need, k][:, None]) for k in np.flatnonzero(share[need].any(0))]
        line = lambda p, mine=mine, rings=rings, sides=one.sides: p[mine].reshape(rings, sides, 3).mean(1)  # noqa: E731
        bend = lambda c: _between(c[len(c) // 2] - c[0], c[-1] - c[len(c) // 2]) if len(c) > 2 else 0.0  # noqa: E731
        straight = bend(line(rest))
        for name, pose in poses:
            now = sum(s * ((rest - joints[names[k]]) @ pose[names[k]][0].T + pose[names[k]][1]) for k, s in used)
            for (a, b), inner in zip(at, shares_of, strict=True):
                turn, move = _stiff(rest[a], now[a])
                gap = rest[b] @ turn.T + move - now[b]
                left = float(np.linalg.norm(gap if inner is None else inner @ gap, axis=-1).max())
                if left > worst[0]:
                    worst[:2] = left, name
            bent = abs(bend(line(now)) - straight)
            if bent > worst[2]:
                worst[2:] = bent, name
        rows.append((names[int(share[one.corners].mean(0).argmax())], one.feet[0][1], one.feet[0][2], *worst, float(np.linalg.norm(np.ptp(corners[one.corners], axis=0))), len(one.feet)))
    return rows


def one_body(flesh, iron):
    """The Sentinel's flesh and its bare skull, which lies with the iron, as one: first all skin and the skull, then what grows from them. Also how many corners are skin,
    and for each corner its number among the flesh's and then the iron's."""
    bare = np.flatnonzero(iron[3][:, 2] > 0.99)
    new = np.full(len(iron[0]), -1)
    new[bare] = np.arange(len(bare)) + len(flesh[0])
    corners, share = np.vstack((flesh[0], iron[0][bare])), np.vstack((flesh[4], iron[4][bare]))
    faces = [tuple(int(k) for k in f) for f in flesh[1]] + [tuple(int(k) for k in new[list(f)]) for f in iron[1] if (new[list(f)] >= 0).all()]
    piece = split(len(corners), faces)
    small = (np.bincount(piece)[piece] < LARGE) & (np.arange(len(corners)) < len(flesh[0]))
    order = np.argsort(small, kind="stable")
    number = np.argsort(order)
    return corners[order], [tuple(int(number[k]) for k in f) for f in faces], share[order], int((~small).sum()), np.concatenate((np.arange(len(flesh[0])), bare + len(flesh[0])))[order]


def on_the_sentinel(flesh, iron, stays):
    """The shares of the flesh and of the iron once horns, claws and teeth are held."""
    corners, faces, share, skin, back = one_body(flesh, iron)
    both = np.vstack((flesh[4], iron[4]))
    both[back] = held(corners, faces, share, stays, skin=skin, roots=True)
    return both[: len(flesh[0])], both[len(flesh[0]) :]


def main():
    import creature_export as export
    import hound_pack
    import stuck_parts  # noqa: F401  the bodies use it under this name

    creature, *rest = sys.argv[sys.argv.index("--") + 1 :]
    if "before" in rest:
        stuck = sys.modules["stuck_parts"]
        stuck.held = lambda corners, faces, share, *_, **__: share
    for shapes in [export.Hound(k) for k in hound_pack.HOUNDS] if creature == "hound" else [{"imp": export.imp_shapes, "sentinel": export.sentinel_shapes}[creature]]:
        poses = [(name, pose) for name, clip in export.all_clips(creature, shapes).items() if not name.endswith("_HeavyL") for pose in export.pictures(*clip)[::2]]
        for body, made in export.all_bodies(creature, shapes).items():
            pieces = [numbers for _, numbers in made()]
            corners, faces, share, skin = one_body(*pieces)[:4] if len(pieces) == 2 else (np.asarray(pieces[0][0]), pieces[0][1], pieces[0][4], None)
            rows = sorted(slides(np.asarray(corners), faces, share, shapes.BONES, shapes.JOINTS, poses, creature != "hound", skin), key=lambda r: -max(r[3] / SLIDES, r[5] / BENDS))
            over = sum(r[3] > SLIDES or r[5] > BENDS for r in rows)
            print(f"SM1 hard {body}: {len(rows)} parts in {len(poses)} pictures, {over} over the limit; slides at most {max(r[3] for r in rows):.2f} cm, bends at most {max(r[5] for r in rows):.2f} degrees", flush=True)
            for bone, foot, thick, far, when, bent, then, long, feet in rows[:8]:
                print(f"SM1 row {body} | {bone} | {np.round(foot).astype(int).tolist()} | {thick:.1f} | {far:.2f} | {when} | {bent:.2f} | {then} | long {long:.0f}, feet {feet}", flush=True)


if __name__ == "__main__":
    main()
