"""Mail and wool ("the tower guard"), look 4 of the worn gear: the mail coat and its hip panels, cut and FALLEN as heavy cloth.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --geometry --background --factory-startup --python tools/models/player_mail.py --
    B fall <bodies' folder> <the robes' work folder> <work folder> <Sex>_<which> [only=coat,panels] [tag=_a]

HOW: the coat is cut by `player_robes.coat_cut` (trunk, shoulders and sleeves in one net) and then made mail's: it lies over eight
millimetres of padding, falls straight from the breast, hangs over the belt's upper edge in one heavy overhang (`over_the_belt`), and its
sleeves are a seventh wider than the padded arm (`close_sleeve`) and end under the elbow. It is held only at the belt's upper edge and at the shoulder seam. Mail pulls
taut, but pushes together and is heavy: `MAIL` gives the cloth those numbers. The four panels (`PANELS`) are grids of their own that hang from
the belt over the trousers: wool before and behind, mail on the hips. Everything on the man is fitted on `player_clothes_body.NEW_MAN`.

WHERE THE RINGS LIE (`rings_of`): every corner of every face gets a place on the mail in centimetres, rows running round the body on the
trunk and round the arm on the sleeve, so many rings that they close; at the armhole the rows turn, as they do in a real one.

Lengths are centimetres, front -Y, left +X. What is written lies outside git (`mail_<Sex>_<which><tag>.npz`).
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import mail_rings as mr  # noqa: E402
import player_clothes as pc  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_robes as pr  # noqa: E402

MAIL = {"quality": 14, "mass": 1.0, "stiff": 70, "press": 8, "shear": 4, "bend": 2.4, "gap": 0.002, "self": 0.002, "friction": 12.0}
PADDING = 1.0                       # the padded coat under the mail, and air
PAST_ELBOW = 6.5                    # the sleeve ends this far below the elbow
WIDER = 0.15                        # the sleeve is this much wider than the arm in its padding
ELBOW = (2, 5.0, 1.15)              # the folds at the elbow: how many, how long each is, how far they stand out at the outside of the bend
BELT_AT = {"Man": 103.0, "Woman": 113.0}        # the belt's middle; hers lies at her waist
BELT = (3.0, 0.45, 1.05)            # half its height, and how far its inner and outer side stand off what it is tied round
OVERHANG = {"Man": (16.0, 3.4, 0.9), "Woman": (8.0, 3.0, 0.9)}         # the mail over the belt: where it begins to stand out, how far out it ends, how far it sinks under the belt's upper edge
STRAIGHT = {"Man": 0.42, "Woman": 0.08}        # how much of the way back from the breast to the waist the mail bridges: hers follows the waist
FOLDS = {"Man": (3.6, 1.5), "Woman": (3.6, 0.3)}         # broad folds on each side of the trunk, and how deep they are over the belt: hers is even all round
#: the four panels: what they are of, where they hang (shares of the way round, from the front's middle over the left), the hem, the folds' seed
PANELS = {"front": ("wool", -0.108, 0.108, 60.0, 41), "left": ("mail", 0.158, 0.345, 62.5, 43), "back": ("wool", 0.390, 0.610, 59.0, 47), "right": ("mail", 0.655, 0.842, 62.0, 53)}
ROWS, COLUMNS, TOP, FLARE = 46, 44, -1.0, 0.16
WOOL = {"mass": 0.45, "bend": 2.0, "press": 20}
FRAMES = 100


def trunk_and(body, legs):
    """What the belt is tied round: the trunk's own skin and the trousers."""
    return np.vstack([body.corners[body.trunk & (np.abs(body.corners[:, 0]) < 26)], legs["trousers"]])


class Waist:
    """What the woman's belt is tied round: her own waist, a tape's outline and not the oval round hips and trousers. Under the belt it widens
    within `WIDENS` cm into what her panels hang over. The belt's inner side is 7 cm longer round than her skin: padding, wool and mail."""

    WIDENS, ROOM = 13.0, 7.0 / (2 * np.pi) - 0.45

    def __init__(self, b, over, belt):
        self.hips, self.belt, self.rows = pr.Hang(b, over, belt), belt, {}
        self.cut = lambda z: pr.both_sides(b.cut(z, b.trunk))

    def own(self, z):
        if z not in self.rows:
            line, way, _ = pr.outline(self.cut(z), self.ROOM)
            q = pc.along(line, way, np.arange(192) / 192)
            for _ in range(6):
                q = 0.25 * np.roll(q, 1, 0) + 0.5 * q + 0.25 * np.roll(q, -1, 0)
            self.rows[z] = np.vstack([q, q[:1]])
        return self.rows[z]

    def at(self, z):
        if abs(z - self.belt) < BELT[0] + 0.1:                          # the belt is stiff: one line from its lower to its upper edge
            return self.own(self.belt)
        down = float(pc.smooth(self.belt - 2.0 - z, 0.0, self.WIDENS))
        if down <= 0:
            return self.own(z)
        hips = self.hips.at(z)
        return (1 - down) * self.own(max(z, self.belt - 2.0 - self.WIDENS)) + down * pc.along(hips, pr.way_of(hips), np.arange(193) / 192 % 1.0)


def tied(b, over, belt):
    return (Waist if b.sex == "Woman" else pr.Hang)(b, over, belt)


def belt_ring(hang, z, room, count=144):
    """The belt's line at the height `z`, `room` off what it is tied round, from the front's middle over the left: (count, 3)."""
    line = hang.at(z)
    p = pc.along(line, pr.way_of(line), np.arange(count) / count)
    off = p - p.mean(0)
    return np.column_stack([p + off / np.linalg.norm(off, axis=1, keepdims=True) * room, np.full(count, z)])


def belt_body(hang, belt):
    """The belt as the thing the mail sinks on: a closed band, its faces outward."""
    half, inner, outer = BELT
    rows = [belt_ring(hang, belt + up * half, room) for up, room in ((-1, inner), (-1, outer), (1, outer), (1, inner))]
    k = np.arange(4 * 144).reshape(4, 144)
    o, u = np.roll(k, -1, 1), np.roll(k, -1, 0)
    return np.vstack(rows), np.stack([k, o, np.roll(o, -1, 0), u], -1).reshape(-1, 4)


def over_the_belt(p, ring, zs, top, hang, over, folds):
    """Lays the trunk's rows anew: from the belt's upper edge outward over it, round the overhang's foot, and up to the row under the arms. The
    folds are broad, lie at the sides, begin under the arms and are deepest over the belt; the front's and the back's middle hang nearly smooth."""
    around, rows = ring.shape[1], len(ring)
    q = p[ring]
    middle = np.array([r[:, :2].mean(0) for r in q])
    way = q[..., :2] - middle[:, None]
    far = np.linalg.norm(way, axis=2)
    way = way / far[..., None]
    share = np.arange(around) / around
    side = np.minimum(share, 1 - share) * 4                         # 0 in front, 1 at the side, 2 behind
    lies = pc.smooth(side, 0.42, 0.75) * pc.smooth(1.72 - side, 0.0, 0.32)
    warp = side + 0.10 * pc.waves(19, around, (1, 2, 3))
    fold = 0.5 + 0.5 * np.cos(2 * np.pi * folds[0] * warp / 2 + np.where(share < 0.5, 0.0, 1.1))
    lift = lies * fold + 0.12 * pc.waves(29, around, (2, 3)) * (folds[1] > 1)
    line = hang.at(top)
    belt = np.linalg.norm(line - middle[0], axis=1)
    turns = np.arctan2(line[:, 0] - middle[0, 0], -(line[:, 1] - middle[0, 1])) % (2 * np.pi)
    order = np.argsort(turns)
    out = np.zeros_like(q)
    for i in range(around):
        turn = np.arctan2(way[0, i, 0], -way[0, i, 1]) % (2 * np.pi)
        tied = float(np.interp(turn, turns[order], belt[order], period=2 * np.pi))
        high = np.linspace(top + 2.0, zs[-1], 40)
        fall = np.interp(high, zs, far[:, i])
        bag = pc.smooth((top + over[0] - high) / (over[0] - 2.0))
        begin = max(tied + BELT[2] - 0.35, fall[0])
        fall = np.maximum(fall, begin * bag) + bag * (over[1] - 1.0 + folds[1] * lift[i])
        low = top - over[2] - 0.5 * lift[i]
        foot = [(tied + 0.55, top + 0.35), (tied + BELT[2] + 0.35, top + 0.45), (tied + BELT[2] + 0.9, low + 0.5), (0.5 * (tied + BELT[2] + 0.9 + fall[0]), low), (fall[0] - 0.1, low + 0.8)]
        line_ = np.array(foot + list(zip(fall, high, strict=True)))
        at = pc.along(line_, pr.way_of(line_), np.linspace(0, 1, rows))
        for _ in range(2):
            at[1:-1] = 0.25 * at[:-2] + 0.5 * at[1:-1] + 0.25 * at[2:]
        mid = np.stack([np.interp(at[:, 1], zs, middle[:, k]) for k in (0, 1)], 1)
        ways = np.stack([np.interp(at[:, 1], zs, way[:, i, k]) for k in (0, 1)], 1)
        out[:, i] = np.column_stack([mid + ways * at[:, :1], at[:, 1]])
    out[-1] = q[-1]
    p[ring] = out


def close_sleeve(m, p, grid, arm, side):
    """A sleeve near the arm: as long round as the arm in its padding and `WIDER` more, with two broad folds where the elbow bends."""
    from mathutils import Vector

    line, axes, long, elbow = arm
    rows = len(grid) - 1
    turn = np.arange(36) / 36 * 2 * np.pi
    girth = np.zeros(rows + 1)
    for r in range(1, rows + 1):
        e1 = np.array([0, -1.0, 0]) - axes[r] * -axes[r][1]
        e1 /= np.linalg.norm(e1)
        way = np.outer(np.cos(turn), e1) + np.outer(np.sin(turn), np.cross(axes[r], e1))
        hits = [m.tree.ray_cast(Vector(line[r]), Vector(w)) for w in way]
        far = np.array([h[3] if h[0] is not None else np.nan for h in hits])
        far = np.clip(np.where(np.isnan(far), np.nanmedian(far), far), 2.2, 8.0)
        girth[r] = pr.round_of(line[r] + way * far[:, None])
    for _ in range(6):
        girth[2:-1] = 0.25 * girth[1:-2] + 0.5 * girth[2:-1] + 0.25 * girth[3:]
    many, wide, high = ELBOW
    for r in range(1, rows + 1):
        q = p[grid[r]]
        middle, t = q.mean(0), r / rows
        way = q - middle
        want = (girth[r] + 2 * np.pi * (PADDING - 0.1)) * (1 + WIDER)
        by = float(pc.smooth(t, 0.06, 0.30))
        now = pr.round_of(q)
        q = middle + way * (1 + by * (want / now - 1))
        way = way / np.linalg.norm(way, axis=1, keepdims=True)
        back = way[:, 1] * 0.5 + 0.5                                    # the outside of the bend lies behind
        down = (t - elbow) * long + 0.9 * way[:, 1] + 0.5 * side * way[:, 0]
        inside = np.abs(down) < many * wide / 2
        q += way * (by * high * (0.45 + 0.55 * back) * inside * 0.5 * (1 - np.cos(2 * np.pi * down / wide)))[:, None]
        p[grid[r]] = q
    print(f"## sleeve {side}: arm {girth[rows]:.1f} round at the hem, cut {pr.round_of(p[grid[rows]]):.1f}", flush=True)


def coat_cut(m, b, f, over):
    """The mail coat's net at its start, the points held, how much each grows, and its places."""
    kept, belt = (pr.arm_line, pr.tails, pr.SASH_AT), BELT_AT[b.sex]
    elbow, hand = b.at["lowerarm_l"], b.at["hand_l"]

    def arm_line(body, rows):
        true = body.at["hand_l"]
        body.at["hand_l"] = elbow + (hand - elbow) / np.linalg.norm(hand - elbow) * (PAST_ELBOW + 4.0)
        try:
            return kept[0](body, rows)
        finally:
            body.at["hand_l"] = true
    pr.arm_line, pr.tails, pr.SASH_AT = arm_line, lambda *_: {}, BELT_AT
    try:
        net, _, grows, places = pr.coat_cut(m, b, f, over)
    finally:
        pr.arm_line, pr.tails, pr.SASH_AT = kept
    p = net.points
    ring, zs = places["ring"], places["rows"]
    chest = p[ring[-1]]
    for j, z in enumerate(zs):                              # straight from the breast
        q = p[ring[j]]
        middle = q[:, :2].mean(0)
        way = q[:, :2] - middle
        way /= np.linalg.norm(way, axis=1, keepdims=True)
        behind = np.clip((way * [0, 1]).sum(1), 0, 1)
        reach = np.linalg.norm(chest[:, :2] - middle, axis=1) - np.linalg.norm(q[:, :2] - middle, axis=1)
        straight = np.clip(reach, 0, 5.0) * STRAIGHT[b.sex] * (1 - 0.35 * behind) * pc.smooth(z - zs[0], 0, 6)
        p[ring[j], :2] += way * (PADDING + straight)[:, None]
    over_the_belt(p, ring, zs, belt + BELT[0], tied(b, over, belt), OVERHANG[b.sex], FOLDS[b.sex])
    places_ = arm_line(b, len(places["sleeve_left"]) - 1)
    for side, name in ((1, "sleeve_left"), (-1, "sleeve_right")):
        close_sleeve(m, p, places[name], places_, side)
    held = np.unique(np.concatenate([ring[0], places["front"][-1], places["back"][-1]]))
    few = {k: 0.25 * v for k, v in grows.items()}
    return net, held, few, places


def panel_cut(b, over, belt, first, last, hem, seed):
    """One panel at its start: a grid (rows down from the belt, columns from `first` to `last`, shares of the way round)."""
    rows, columns = ROWS, COLUMNS
    hang = tied(b, over, belt)
    line = hang.at(belt)
    share = np.linspace(first, last, columns + 1) % 1.0
    top = pc.along(line, pr.way_of(line), share)
    away = top - line.mean(0)
    away /= np.linalg.norm(away, axis=1, keepdims=True)
    along = np.gradient(top, axis=0)
    along /= np.linalg.norm(along, axis=1, keepdims=True)
    u = np.linspace(-1, 1, columns + 1)
    half = 0.5 * pr.way_of(top)[-1]
    out = np.zeros((rows + 1, columns + 1, 3))
    least = np.zeros(columns + 1)
    for j, z in enumerate(np.linspace(belt + TOP, hem, rows + 1)):
        t = j / rows
        here = hang.at(max(z, 62.0))
        at = pc.along(here, pr.way_of(here), share)
        least = np.maximum(least, ((at - top) * away).sum(1) * 0.9)           # straight down from the widest place above
        wave = 1.7 * pc.smooth(t, 0.05, 0.6) * (1 + pc.waves(seed, columns + 1, (1, 2, 3), closed=False))
        q = top + away * (0.1 + least + wave)[:, None] + along * (u * half * FLARE * t)[:, None]
        out[j] = np.column_stack([q, np.full(columns + 1, z)])
    k = np.arange((rows + 1) * (columns + 1)).reshape(rows + 1, columns + 1)
    faces = np.stack([k[1:, :-1], k[1:, 1:], k[:-1, 1:], k[:-1, :-1]], -1).reshape(-1, 4)
    p = out.reshape(-1, 3)
    n = pb.normals_of(p, faces)
    if (n * np.column_stack([np.tile(away, (rows + 1, 1)), np.zeros(len(p))])).sum() < 0:
        faces = faces[:, ::-1]
    return p, faces, k


def lengths(p, grid, closed):
    """(how long the grid's rows are on average, and how far down each row lies)"""
    q = p[grid]
    along = np.linalg.norm(np.diff(np.concatenate([q, q[:, :1]], 1) if closed else q, axis=1), axis=2).sum(1).mean()
    return along, np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=2).mean(1))])


def whole(length):
    """The nearest length that whole tiles of rings fill."""
    return max(round(length / mr.TILE), 1) * mr.TILE


def rings_of(p, faces, places):
    """For every corner of every face its place on the mail, cm: (faces, 4, 2)."""
    out = np.full((*faces.shape, 2), np.nan)
    ring = places["ring"]
    around = ring.shape[1]
    long, down = lengths(p, ring, True)
    long = whole(long)

    def lay(grid, across, high, wrap=0):
        """`across` and `high`: the place of each column and row; a face belongs to the grid that holds all four corners."""
        where = np.full(len(p), -1)
        where[grid.ravel()] = np.arange(grid.size)
        own = (where[faces] >= 0).all(1) & np.isnan(out[..., 0]).any(1)
        r, c = np.divmod(where[faces[own]], grid.shape[1])
        x = across[c].copy()
        if wrap:
            x += wrap * ((c.max(1) - c.min(1) > grid.shape[1] // 2)[:, None] & (c < grid.shape[1] // 2))
        out[own] = np.stack([x, high[r]], -1)
    lay(ring, np.arange(around) / around * long, down, long)
    half = places["front"].shape[1] // 2
    for name, turn, begin in (("front", 1, 0), ("back", -1, around // 2)):
        _, up = lengths(p, places[name], False)
        lay(places[name], (begin + turn * np.arange(-half, half + 1)) / around * long, down[-1] + up)
    for name in ("sleeve_left", "sleeve_right"):
        wide, up = lengths(p, places[name][1:], True)
        wide = whole(wide)
        count = places[name].shape[1]
        lay(places[name], np.arange(count) / count * wide, np.concatenate([[0], up + 1.0]), wide)
    return np.nan_to_num(out)


def fall(bodies, robes, work, name, only=(), tag="", f=2, frames=FRAMES, **cloth):
    from mathutils.bvhtree import BVHTree

    sex, which = name.split("_", 1)
    body = pb.body_now(pathlib.Path(bodies), sex, which)
    m = pc.Measure(body)
    skin = pb.Body(pb.NEW_MAN if sex == "Man" else pathlib.Path(bodies), sex, which, corners=pr.apart(body))
    tree = BVHTree.FromPolygons(skin.corners.tolist(), skin.faces.tolist())
    legs = dict(np.load(pathlib.Path(robes) / f"robe_{name}_k.npz"))
    file = pathlib.Path(work) / f"mail_{name}{tag}.npz"
    told = dict(np.load(file)) if file.is_file() else {}
    numbers, over, belt = MAIL | cloth, trunk_and(skin, legs), BELT_AT[sex]
    if not only or "coat" in only:
        net, held, grows, places = coat_cut(m, skin, f, over)
        grow = np.zeros(len(net.points))
        grow[list(grows)] = list(grows.values())
        start = pc.pushed(net.points, tree, PADDING)
        p = pr.drape("coat", start, net.faces, held, grow, [(skin.corners, skin.faces, PADDING - 0.1), (*belt_body(tied(skin, over, belt), belt), 0.1)], frames, **numbers)
        more = pr.stretched(p, start, net.faces)
        print(f"## coat: edges longer by {np.percentile(more, [1, 5, 50, 95, 99]).round(3)}; inside {pr.inside(p, tree)}", flush=True)
        told |= {"coat": p, "coat_start": start, "coat_faces": net.faces, "coat_rings": rings_of(start, net.faces, places)} | {f"coat_{k}": v for k, v in places.items()}
    under = [(skin.corners, skin.faces, 0.3), (pr.tubes(legs), legs["trousers_faces"], 0.5)]
    for which_, (stuff, first, last, hem, seed) in PANELS.items():
        if only and "panels" not in only and which_ not in only:
            continue
        start, faces, grid = panel_cut(skin, over, belt, first, last, hem, seed)
        its = numbers | ({"mass": 0.8 * numbers["mass"]} if stuff == "mail" else WOOL)
        p = pr.drape(which_, start, faces, grid[:3].ravel(), np.zeros(len(start)), under, frames, **its)
        long, down = lengths(start, grid, False)
        r, c = np.divmod(faces, grid.shape[1])
        told |= {f"panel_{which_}": p, f"panel_{which_}_faces": faces, f"panel_{which_}_grid": grid, f"panel_{which_}_rings": np.stack([c / (grid.shape[1] - 1) * long, -down[r]], -1)}
        print(f"## panel {which_}: edges longer by {np.percentile(pr.stretched(p, start, faces), [1, 50, 99]).round(3)}", flush=True)
    file.parent.mkdir(parents=True, exist_ok=True)
    np.savez_compressed(file, **told)
    print(f"## written {file}", flush=True)


if __name__ == "__main__" and "--" in sys.argv:
    words = sys.argv[sys.argv.index("--") + 1:]
    options = dict(w.split("=", 1) for w in words if "=" in w)
    plain = [w for w in words if "=" not in w]
    for who in plain[4:]:
        fall(*plain[1:4], who, tuple(options["only"].split(",")) if "only" in options else (), options.get("tag", ""), int(options.get("fine", 2)),
             int(options.get("frames", FRAMES)), **{k: float(v) for k, v in options.items() if k in MAIL})
