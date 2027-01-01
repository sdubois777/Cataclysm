"""War's trenches: what holds their sides, lies on their bottom, crosses them and stands on their bank.

THE CELL: all pieces of a trench share one origin, the middle of the trench's cell of 4 m on the walked ground. x runs along the trench, y into the
picture, from the near brim at -200: trench to +70, then the bank of dug earth to +200. Its bottom lies at -235, the water at -209. Exceptions: baskets
and stakes stand on the bank (43 cm high at y +122), so their origin is their own foot; `boards_in_earth` and `bridge` lie over the cell.

    python war_piece_trench.py                counts triangles and says how high and wide each piece is
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from field import noise  # noqa: E402
from war_piece_body import Body, basket, board, clod, earth, hurdle, trunk, turn  # noqa: E402

FOOT, WATER = 235.0, -209.0
FAR, NEAR_SIDE, POST = 55.0, -183.0, 9.0
#: The near side's boards and rods stand so much lower than the far one's: the ragged brim hides them and only the posts' ends show (coordinator, 2027-01-01).
NEAR_LOWER = 17.0
UPRIGHT = turn(np.pi / 2)            # a board's broad side looks to -y
BACK = turn(-np.pi / 2)              # and to +y


def muddy(top=0.16, foot=0.95, reach=110.0):
    """Mud as it splashes up a trench's side: thick over the water, drops at the top."""
    return lambda p: top + (foot - top) * np.exp(-np.clip(p[:, 2] + FOOT, 0, None) / reach)


def posts(body, places, lean=3.0, high=(-4, 12), r=(6.2, 8.4)):
    for x in places:
        h = body.rng.uniform(*high)
        trunk(body, "post", (x, FAR - POST, -FOOT - 8), (x + body.rng.normal(0, lean), FAR - POST + body.rng.normal(0, lean), h), body.rng.uniform(*r), 8, 2, ends=(False, True), soil=muddy())


def near_top(body, kind, places):
    """Of the near side one sees its upper edge alone, and the earth between it and the brim."""
    rng = body.rng
    x = np.linspace(-200, 200, 11)
    rows = [np.c_[x, np.full(11, y) + rng.normal(0, 1.2, 11), np.full(11, z) + rng.normal(0, 1.0, 11)] for y, z in ((-226, -13), (-205, -4.5), (NEAR_SIDE - 1, -5.0))]
    rows[2] += np.c_[0 * x, rng.normal(0, 3.2, 11), rng.normal(0, 1.6, 11)]
    earth(body, "ledge", np.stack(rows, 1), 0.15)
    if kind == "boards":
        cut = rng.uniform(-50, 50)
        for a, b in ((-200, cut), (cut, 200)):
            lean = turn(0, rng.normal(0, 0.012))
            board(body, "near", ((a + b) / 2, NEAR_SIDE + 3.6, -NEAR_LOWER - 4 + rng.normal(0, 1.5)), ((b - a) / 2 - 1, 11.6, 3.2), BACK @ lean, 2, 1, soil=0.22)
    else:
        x = np.linspace(-200, 200, 13)
        for k in range(2):
            p = [(a, NEAR_SIDE + 3 + 3.4 * (-1) ** (i + k), 3.5 - NEAR_LOWER - 5.5 * k + rng.normal(0, 1.2)) for i, a in enumerate(x)]
            for a, b in zip(p[:-1], p[1:], strict=True):
                trunk(body, "near", a, b, 2.9, 4, 1, ends=(False, False), soil=0.2, thinner=0.0, tone=0.55)
    for x in places:
        trunk(body, "near", (x, NEAR_SIDE + POST + 4, -80), (x + rng.normal(0, 3), NEAR_SIDE + POST + 4 + rng.normal(0, 2), rng.uniform(-2, 12)), rng.uniform(6.6, 8.4), 8, 1, ends=(False, True), soil=0.2)


def side_boards(seed, gone=(), slipped=()):
    body = Body(seed)
    rng = body.rng
    joint = rng.choice((-64.0, 62.0))
    for k, z in enumerate(np.arange(-FOOT + 14, -9, 25.0)):
        cut = joint if k % 3 else rng.choice((-64.0, 62.0))
        for j, (a, b) in enumerate(((-200, cut), (cut, 200))):
            if (k, j) in gone:
                continue
            lean = rng.normal(0, 0.010) + (0.10 if (k, j) in slipped else 0)
            at = (a + b) / 2, FAR + rng.uniform(-2, 2), z + rng.normal(0, 1.2) - (9 if (k, j) in slipped else 0)
            board(body, "boards", at, ((b - a) / 2 + rng.uniform(-3, 2), 11.7, 2.6), UPRIGHT @ turn(rng.normal(0, 0.05), 0) @ turn(0, 0, lean), 3, 2, soil=muddy(), torn=(1, 1))
    posts(body, (-188 + rng.normal(0, 3), -64, 62, 186 + rng.normal(0, 3)))
    near_top(body, "boards", (-180 + rng.normal(0, 8), -66, 60 + rng.normal(0, 6), 178))
    _crumbs(body, 5)
    return body


def _crumbs(body, many, x=(-190, 190)):
    """Earth that has run over the edge from the bank and lies on the top boards and at their foot."""
    for _ in range(many):
        s = body.rng.uniform(4, 9)
        up = body.rng.random() < 0.6
        clod(body, "clod", (body.rng.uniform(*x), FAR + (6 if up else -14), (-7 if up else -FOOT + 20) + s * 0.3), s, 0.3)


def side_wicker(seed, sag=0.0):
    body = Body(seed)
    hurdle(body, "hurdle", -200, 200, -FOOT + 6, FAR, muddy(0.10), first=int(body.rng.integers(12)) * 2, wander=4.0 + sag)
    posts(body, (-186 + body.rng.normal(0, 4), -4 + body.rng.normal(0, 10), 184 + body.rng.normal(0, 4)))
    near_top(body, "wicker", (-150 + body.rng.normal(0, 10), 10 + body.rng.normal(0, 10), 160))
    _crumbs(body, 4)
    return body


def side_slid():
    """A part of the side has come down: the earth lies over its boards, one post leans."""
    body = Body(31)
    rng = body.rng
    for k, z in enumerate(np.arange(-FOOT + 14, -9, 25.0)):
        for s, far in ((-1, 196 - 10 * k), (1, 168 - 13 * k)):
            long = 200 - max(66, far * 0.62) + rng.uniform(-6, 10)
            board(body, "boards", (s * (200 - long / 2), FAR + rng.uniform(-2, 2), z + rng.normal(0, 1.5)), (long / 2, 11.7, 2.6), UPRIGHT @ turn(0, 0, rng.normal(0, 0.02)), 2, 2, soil=muddy(),
                  torn=(8 if s > 0 else 1, 8 if s < 0 else 1))
    posts(body, (-188, 186))
    # THE SLUMP: from behind the brim down to the boards on the bottom, widest below.
    t, across = np.linspace(0, 1, 10), np.linspace(-1, 1, 12)
    wide = 88 + 66 * t[None] ** 1.2
    x = across[:, None] * wide * (1 + 0.06 * np.sin(7 * t + 2))[None]
    round_ = np.clip(1 - np.abs(across[:, None]) ** 2.4, 0, 1)
    y = FAR + 24 - (26 + 86 * t[None] ** 1.35) * (0.16 + 0.84 * round_)
    z = np.broadcast_to(3 - (FOOT + 3) * t[None] ** 0.85, y.shape)
    p = np.stack((x, y, z), -1)
    lump = (9 * noise(p + 70, 75, 3) + 5 * noise(p, 34, 4)) * (0.3 + 0.7 * round_)
    p = p + lump[..., None] * (0, -0.75, 0.5)
    earth(body, "slump", p[::-1].transpose(0, 1, 2), lambda q: 0.08 + 0.70 * np.exp(-np.clip(q[:, 2] + FOOT, 0, None) / 45))
    trunk(body, "post", (-34, 22, -FOOT - 6), (-58, -52, -46), 7.2, 8, 2, soil=muddy(0.3), ends=(False, True))
    for x, y, z, half, a, b, c in ((24, -28, -150, 92, 0.75, 0.20, 0.42), (66, -10, -112, 78, 0.9, -0.34, -0.50), (-48, -36, -186, 84, 0.40, 0.10, -0.25), (30, -62, -196, 70, 0.1, 0.05, 0.9)):
        board(body, "fallen", (x, y, z), (half, 11.3, 2.5), turn(a, b, c), 3, 2, soil=muddy(0.22), torn=(9, 2), tone=0.34)
    for _ in range(9):
        s, q = rng.uniform(5, 14), rng.uniform(-1, 1)
        clod(body, "clod", (q * 130, rng.uniform(-62, 0), -FOOT + 24 + s * 0.3), s, 0.45)
    near_top(body, "boards", (-175, 64, 176))
    return body


def floor_boards(seed, gone=0.07, loose=0.02):
    """The way along the bottom: short boards on two runners, a hand above the water."""
    body = Body(seed)
    rng = body.rng
    for s in (-1, 1):
        trunk(body, "runner", (-200, -24 + 30 * s, WATER + 0.5), (200, -24 + 30 * s, WATER + 0.5), 4.6, 6, 1, ends=(False, False), soil=0.75, thinner=0.0)
    for x in np.arange(-192.25, 200, 15.5):
        if rng.random() < gone:
            continue
        yaw = rng.normal(0, 0.035) + (rng.normal(0, 0.22) if rng.random() < loose * 4 else 0)
        board(body, "duckboard", (x, -24 + rng.normal(0, 2), WATER + 7 + rng.normal(0, 0.8)), (rng.uniform(43, 48), rng.uniform(5.7, 6.9), 1.7), turn(0, 0, np.pi / 2 + yaw) @ turn(rng.normal(0, 0.03), rng.normal(0, 0.03)), 1, 2, tone=rng.uniform(0.27, 0.42),
              soil=lambda p: 0.34 + 0.16 * np.cos((p[:, 1] + 24) / 24), torn=(1.2, 1.2))
    return body


def strut(seed):
    """Holds the two sides apart, over a head's height from the bottom; its far end stands on a cleat of the post."""
    body = Body(seed)
    rng = body.rng
    z = -36 + rng.normal(0, 4)
    off = rng.normal(0, 9)
    trunk(body, "strut", (0, FAR - POST + 1, z), (off, NEAR_SIDE + 8, z - 4 + rng.normal(0, 6)), 6.8, 8, 3, soil=0.14)
    board(body, "cleat", (0, FAR - POST - 8, z - 12), (9, 5.0, 3.5), UPRIGHT, 1, 1, soil=0.2)
    return body


def cheek(seed, hand, woven):
    """Closes the trench where a filled way begins. `hand` +1: the trench lies to its right (+x). Its own line is x = 0."""
    body = Body(seed)
    rng = body.rng
    # Its board's broad side looks along `hand` x, its length runs along y.
    at = np.array(((0, 0, hand), (hand, 0, 0), (0, 1, 0)), float)
    for k, z in enumerate(np.arange(-FOOT + 14, -14, 25.0)):
        if woven and k > 5:
            continue
        long = 246 + rng.uniform(-6, 6)
        board(body, "boards", (rng.uniform(-1.5, 1.5), -64 + rng.normal(0, 3), z + rng.normal(0, 1.3)), (long / 2, 11.7, 2.6), at @ turn(0, 0, rng.normal(0, 0.012)), 3, 2, soil=muddy(0.3), torn=(2, 2))
    for y in (-150, -62, 30):
        trunk(body, "post", (hand * 9.5, y, -FOOT - 6), (hand * (9.5 + rng.normal(0, 2)), y + rng.normal(0, 4), rng.uniform(-12, 6) - 45 * woven * (y < -100)), rng.uniform(6.4, 8.2), 8, 2, ends=(False, True), soil=muddy(0.25))
    # THE WAY'S EARTH bulges over the top and has run down between the posts.
    u, t = np.linspace(-196, 66, 12), np.linspace(0, 1, 6)
    low = (60 if woven else 15) * (1 + 0.5 * np.sin(u / 31.0) + 0.3 * np.sin(u / 13.0 + 1)) + 6
    out = (-34 + 52 * np.sin(t * np.pi * 0.62)[None] + rng.normal(0, 1.6, (12, 6))) * hand
    z = 1.5 - (t[None] ** 1.7) * low[:, None] + rng.normal(0, 0.8, (12, 6))
    p = np.stack((out, np.broadcast_to(u[:, None], out.shape), z), -1)
    earth(body, "lip", p[:, ::1] if hand < 0 else p[:, ::-1], 0.12)
    for _ in range(7):
        s = rng.uniform(4, 10)
        clod(body, "clod", (hand * rng.uniform(8, 34), rng.uniform(-150, 40), -FOOT + 24 + 0.3 * s), s, 0.5)
    return body


def bridge(seed, gone, short, broken=None):
    """Boards on four logs, 2.7 m wide; three of them lie side by side over a trench. They reach 64 cm onto the near ground."""
    body = Body(seed)
    rng = body.rng
    half, v = 128.5, -64.0
    for s in (-0.76, -0.26, 0.24, 0.76):
        trunk(body, "log", (s * half, v - 205, -3), (s * half + rng.normal(0, 5), v + 205, -3), rng.uniform(10, 12), 8, 2, soil=0.35)
    y, k = v - 186.0, 0
    worn = lambda p: 0.22 + 0.16 * np.exp(-((p[:, 0] / 70) ** 2))  # noqa: E731
    while y < v + 186:
        w = rng.uniform(17, 27)
        if k not in gone:
            less = short.get(k, 0.0)
            side = np.sign(less) or 1
            long = (1 - abs(less)) * half + rng.uniform(-9, 6)
            at = (rng.normal(0, 5) + less * half, y + w / 2, 10.6 + rng.normal(0, 0.8))
            tip = turn(np.clip(rng.normal(0, 0.018), -0.03, 0.03), np.clip(rng.normal(0, 0.010), -0.014, 0.014), rng.normal(0, 0.028))
            board(body, "plank", at, (long, w / 2 - 0.8, 2.6), tip, 4, 3, soil=worn, tone=rng.uniform(0.22, 0.42), torn=(9, 1.5) if less and side > 0 else (1.5, 9) if less else (2.2, 2.2))
            if k == broken:
                board(body, "plank", (at[0] + 20, at[1] - 3, at[2] - 24), (half * 0.55, w / 2 - 1, 2.5), turn(0.25, 0.42, 0.06), 3, 3, soil=0.4, torn=(10, 2))
        y, k = y + w, k + 1
    for s in (-1, 1):
        trunk(body, "rail", (s * (half - 8), v - 176, 16.0), (s * (half - 8), v + 172, 16.3), 4.7, 8, 3, soil=0.16, bent=0.001)
    return body


def boards_in_earth(seed, loose=0):
    """Boards trodden into the earth of a filled way, 4 m wide and 4.6 m deep: they lie over the cell and 90 cm beyond its near brim."""
    body = Body(seed)
    rng = body.rng
    y = -294.0
    sunk = lambda p: 0.30 + 0.40 * np.clip(np.abs(p[:, 0]) / 200, 0, 1) ** 3 + 0.25 * np.clip(0.3 + noise(p * (1, 1, 0), 70, 5), 0, 1)  # noqa: E731
    while y < 168:
        w = rng.uniform(17, 25)
        r, e = rng.random(), lambda: rng.uniform(135, 196)
        runs = [(-e(), e())] if r < 0.55 else [(-e(), (m := rng.uniform(-70, 70)) - rng.uniform(3, 14)), (m + 3, e())] if r < 0.80 else [(-rng.uniform(10, 120), e())] if r < 0.9 else [(-e(), rng.uniform(10, 120))]
        for a, b in runs:
            at = ((a + b) / 2, y + w / 2, rng.uniform(-0.6, 2.2))
            board(body, "road board", at, ((b - a) / 2, w / 2, 2.6), turn(rng.normal(0, 0.03), np.clip(rng.normal(0, 0.008), -0.014, 0.014), rng.normal(0, 0.035)), 3, 2, soil=sunk, torn=(3, 3), tone=rng.uniform(0.27, 0.48))
        y += w + rng.uniform(1, 11) + (rng.uniform(10, 20) if rng.random() < 0.15 else 0)
    for _ in range(loose):
        board(body, "road board", (rng.uniform(-90, 90), rng.uniform(-240, 120), 5.5), (rng.uniform(50, 90), 9, 2.2), turn(0.02, 0.03, rng.uniform(-0.9, 0.9)), 3, 3, soil=0.35, torn=(8, 3))
    return body


def one_basket(seed, **more):
    body = Body(seed)
    basket(body, (0, 0, -10), **more)
    return body


def stakes(seed, many, low=1, fallen=0):
    """A row of sharpened trunks, 4 m long, that lean away from the trench. Origin on the ground in the middle of the row's foot."""
    body = Body(seed)
    rng = body.rng
    x = (np.arange(many) + 0.5) * 400 / many - 200 + rng.normal(0, 7, many)
    down = lambda p: np.clip(0.85 - p[:, 2] / 60, 0.06, 0.85)  # noqa: E731
    for k, a in enumerate(x):
        r = rng.uniform(5.6, 8.0)
        foot, top = np.array((a, rng.normal(0, 7), -32.0)), np.array((a + rng.normal(0, 9), 50 + rng.normal(0, 8), rng.uniform(70, 94)))
        if k < fallen:
            clod_at = foot + (0, 6, 34)
            trunk(body, "stake", (a - 30, 10, 6), (a + 62, 46, 9), r, 8, 3, pointed=30, soil=0.5)
            clod(body, "clod", clod_at, 9, 0.3)
            continue
        trunk(body, "stake", foot, top, r, 8, 3, pointed=rng.uniform(26, 36), ends=(False, True), soil=down)
    for _ in range(low * 3):
        clod(body, "clod", (x[int(rng.integers(many))] + rng.normal(0, 9), rng.normal(0, 9), 2), rng.uniform(5, 9), 0.3)
    return body


CATALOGUE = {
    "side_boards_1": lambda: side_boards(11, gone=((6, 0),)), "side_boards_2": lambda: side_boards(12, gone=((3, 1), (8, 0)), slipped=((7, 0),)), "side_boards_3": lambda: side_boards(13, slipped=((5, 1),)),
    "side_wicker_1": lambda: side_wicker(21), "side_wicker_2": lambda: side_wicker(22, 3.0), "side_slid": side_slid,
    "floor_boards_1": lambda: floor_boards(41), "floor_boards_2": lambda: floor_boards(42, 0.16, 0.05), "floor_boards_3": lambda: floor_boards(43, 0.03),
    "strut_1": lambda: strut(51), "strut_2": lambda: strut(52),
    "cheek_right": lambda: cheek(61, 1, False), "cheek_left": lambda: cheek(62, -1, True),
    "bridge_1": lambda: bridge(71, (3, 12), {7: 0.3}), "bridge_2": lambda: bridge(72, (10,), {5: -0.35}, 5), "bridge_3": lambda: bridge(73, (13, 5), {8: 0.25, 2: -0.2}),
    "boards_in_earth_1": lambda: boards_in_earth(81), "boards_in_earth_2": lambda: boards_in_earth(82, 2),
    "basket_1": lambda: one_basket(91), "basket_2": lambda: one_basket(92, r=34, high=82, lean=(0.05, -0.06), tone=0.44), "basket_3": lambda: one_basket(93, r=32, high=86, lean=(-0.03, 0.05), torn=0.9, fill=0.8, tone=0.56),
    "stakes_1": lambda: stakes(101, 6), "stakes_2": lambda: stakes(102, 5, 2, 1), "stakes_3": lambda: stakes(103, 6, 2),
}


def piece(name) -> Body:
    return CATALOGUE[name]()


if __name__ == "__main__":
    whole = 0
    for name in CATALOGUE:
        body = piece(name)
        corners, _, _, _, laid = body.all()
        whole += body.triangles()
        outside = int(((laid < 0) | (laid > 819.2)).any(-1).sum())
        print(f"{name:18s} {body.triangles():6,}  x {corners[:, 0].min():5.0f} {corners[:, 0].max():5.0f}  y {corners[:, 1].min():5.0f} {corners[:, 1].max():5.0f}  z {corners[:, 2].min():5.0f} {corners[:, 2].max():5.0f}  off the pictures {outside}"
              f"  {dict(body.count)}")
    print(f"{len(CATALOGUE)} pieces, {whole:,} triangles")
