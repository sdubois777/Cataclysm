"""Mail and wool ("the tower guard"), look 4 of the worn gear: everything that is laid on the fallen mail, piece by piece.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --geometry --background --factory-startup --python tools/models/player_mail_laid.py --
    B <bodies' folder> <the robes' work folder> <work folder> <Sex>_<which> ... [tag=_d]

THE SEVEN PIECES and what each is made of (`Kit.add`): HEAD (iron mask, mail over a padded cap that falls free from the brow band),
SHOULDERS (three small lames a side on a wool pad), CHEST (the mail coat, its padded edges, the broad wool stripe before and behind with the
tower, the sleeve under the mail), HANDS (splints on leather, mail on the back of the hand, leather fingers), BELT, PANTS (four panels and
the trousers), BOOTS (leather, splints on the shin, narrow lames on the instep).

Every part is a surface that looks outward; a renderer or the game's net gives it its thickness inward. What lies behind the eye slits and
the breaths is a part of its own, `void`, and never gets a material. Lengths are centimetres, front -Y, left +X. What is written
(`laid_<Sex>_<which><tag>.npz`) lies outside git.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import player_clothes as pc  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_mail as pm  # noqa: E402
import player_mail_real as real  # noqa: E402
import player_robes as pr  # noqa: E402
import player_robes_laid as laid  # noqa: E402
import player_robes_worn as worn  # noqa: E402

try:
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
except ImportError:
    Vector = BVHTree = None

SLOTS = ("HEAD", "SHOULDERS", "CHEST", "HANDS", "BELT", "PANTS", "BOOTS")
STRIPE = 13.0                       # half the wool stripe's width
CAP = {"up": (-14.0, 86.0), "round": 56.0, "lames": ((-14.0, 36.0), (31.0, 62.0), (57.0, 86.0))}      # a shoulder cap, degrees: over the shoulder, to each side, and its three lames
BOOT_TOP = 42.0
SPLINTS = (-118.0, -78.0, -39.0, 0.0, 39.0, 78.0, 118.0)            # where the splints lie round the forearm, degrees from the back of the hand
UP = np.array([0.0, 0.0, 1.0])
unit = laid.unit


def smooth(x, low=0.0, high=1.0):
    return pc.smooth(np.asarray(x, float), low, high)


class Kit:
    def __init__(self):
        self.parts = {}

    def add(self, slot, name, kind, points, faces, thick=0.0, rings=None, fine=1):
        """`thick`: how far the surface goes inward; `rings`: each face corner's place on the mail, cm; `fine`: how often a renderer rounds it."""
        assert slot in SLOTS, slot
        self.parts[name] = {"slot": slot, "kind": kind, "points": np.asarray(points, float), "faces": np.asarray(faces, int), "thick": thick, "rings": rings, "fine": fine}


def outward(points, faces, away):
    """`faces` turned so that they look along `away` (one way for each point, or one for all)."""
    return faces if (pb.normals_of(points, faces) * away).sum() >= 0 else faces[:, ::-1]


def sheet(grid, closed=False, away=None):
    """A grid of points as a surface; `away`: the ways outward, otherwise away from each row's middle."""
    p = grid.reshape(-1, 3)
    way = grid - grid.mean(1, keepdims=True) if away is None else np.broadcast_to(away, grid.shape)
    return p, outward(p, laid.grid_faces(*grid.shape[:2], closed=closed), way.reshape(-1, 3))


def places_of(grid, closed=False):
    """The mail's rings on a grid of its own, rows running along the grid's rows: (faces, 4, 2)."""
    rows, columns = grid.shape[:2]
    long, down = pm.lengths(grid.reshape(-1, 3), np.arange(rows * columns).reshape(rows, columns), closed)
    long = pm.whole(long) if closed else long
    faces = laid.grid_faces(rows, columns, closed=closed)
    r, c = np.divmod(faces, columns)
    c = c + columns * (closed & (c.max(1, keepdims=True) - c.min(1, keepdims=True) > columns // 2) & (c == 0))
    return np.stack([c / (columns if closed else columns - 1) * long, down[r]], -1)


def mail_sheet(grid, closed=False, away=None):
    """(points, faces, rings): `sheet` with the mail's places turned with the faces."""
    p, f = sheet(grid, closed, away)
    places = places_of(grid, closed)
    return p, f, places if np.array_equal(f, laid.grid_faces(*grid.shape[:2], closed=closed)) else places[:, ::-1]


def tree_of(*meshes):
    return worn.Under.tree(*meshes)


def near(tree, p, lift, most=30.0):
    """Points laid on the surface nearest to them, `lift` off it on the side they are on."""
    out = np.array(p, float)
    for i, q in enumerate(out):
        at, n, _, _ = tree.find_nearest(Vector(q), most)
        if at is not None:
            out[i] = np.array(at) + np.array(n) * (lift if np.isscalar(lift) else lift[i])
    return out


def rod(line, radius, closed=False, sides=8):
    """A round edge along a line of points: (points, faces)."""
    line = np.asarray(line, float)
    along = unit(np.roll(line, -1, 0) - np.roll(line, 1, 0) if closed else np.gradient(line, axis=0))
    e1 = unit(np.cross(along, np.array([0.31, 0.22, 0.92])))
    e2 = np.cross(along, e1)
    turn = np.arange(sides) / sides * 2 * np.pi
    radius = np.broadcast_to(radius, len(line))[:, None, None]
    ring = line[:, None] + radius * (np.cos(turn)[None, :, None] * e1[:, None] + np.sin(turn)[None, :, None] * e2[:, None])
    grid = np.concatenate([ring, ring[:1]]) if closed else ring
    p = grid.reshape(-1, 3)
    return p, outward(p, laid.grid_faces(*grid.shape[:2], closed=True), (grid - (np.concatenate([line, line[:1]]) if closed else line)[:, None]).reshape(-1, 3))


def heads(places, outs, radius=0.38):
    """Rivets: half round heads standing on a surface. (points, faces)"""
    points, faces, n = [], [], 0
    turn = np.arange(10) / 10 * 2 * np.pi
    for at, out in zip(places, unit(outs), strict=True):
        a = unit(np.cross(out, [0.3, 0.5, 0.8]))
        b = np.cross(out, a)
        rows = [at + radius * (np.cos(up) * (np.cos(turn)[:, None] * a + np.sin(turn)[:, None] * b) + (0.75 * np.sin(up) - 0.1) * out) for up in np.radians([0, 35, 65, 89])]
        p, f = sheet(np.array(rows), True)
        points.append(p)
        faces.append(f + n)
        n += len(p)
    return np.vstack(points), np.vstack(faces)


def strap(line, outs, wide, lift, thick=0.22, closed=False):
    """A strap along a line, `lift` off it: a grid five points wide, its edges a little down."""
    along = unit(np.roll(line, -1, 0) - np.roll(line, 1, 0) if closed else np.gradient(line, axis=0))
    outs = unit(outs - (outs * along).sum(1, keepdims=True) * along)
    beside = np.cross(along, outs)
    w = np.linspace(-0.5, 0.5, 5)
    grid = line[:, None] + beside[:, None] * (w * wide)[None, :, None] + outs[:, None] * (lift + thick - 0.07 * (np.abs(w) > 0.4))[None, :, None]
    if closed:
        grid = np.concatenate([grid, grid[:1]])
        outs = np.concatenate([outs, outs[:1]])
    return sheet(grid, away=outs[:, None])


def frame(at, out, along, long, wide, bar=0.42):
    """A buckle's frame, its corners round: (points, faces)."""
    out = unit(np.asarray(out, float))
    along = unit(along - (along @ out) * out)
    beside = np.cross(out, along)
    t = np.linspace(0, 2 * np.pi, 40, endpoint=False)
    c, s = np.cos(t), np.sin(t)
    line = at + (np.sign(c) * np.abs(c) ** 0.35 * long / 2)[:, None] * along + (np.sign(s) * np.abs(s) ** 0.35 * wide / 2)[:, None] * beside
    return rod(line, bar / 2, True)


def holed(x, y, place, away):
    """A surface with holes cut clean: `x`, `y` the plane's places (rows, columns), `place(x, y)` the point there, `away(x, y)` under 0 inside a
    hole. Faces inside go; the corners on the edge are moved onto it. Answers the grid's points and the faces kept (they look along -Y)."""
    d = away(x, y)
    faces = laid.grid_faces(*x.shape)
    kept = faces[d.ravel()[faces].mean(1) > 0]
    gone = faces[d.ravel()[faces].mean(1) <= 0]
    edge = np.intersect1d(np.unique(kept), np.unique(gone)) if len(gone) else np.zeros(0, int)
    fx, fy, e = x.ravel().copy(), y.ravel().copy(), 1e-3
    for _ in range(4):
        gx, gy = (away(fx[edge] + e, fy[edge]) - away(fx[edge] - e, fy[edge])) / (2 * e), (away(fx[edge], fy[edge] + e) - away(fx[edge], fy[edge] - e)) / (2 * e)
        step = away(fx[edge], fy[edge]) / np.maximum(gx ** 2 + gy ** 2, 0.05)
        fx[edge] -= np.clip(step * gx, -0.1, 0.1)
        fy[edge] -= np.clip(step * gy, -0.1, 0.1)
    p = place(fx, fy)
    return p, outward(p, kept, np.array([0.0, -1.0, 0.0]))


def slot_away(x, y, at, half, turn=0.0):
    """How far a place lies outside a long round-ended hole."""
    c, s = np.cos(turn), np.sin(turn)
    u, v = (x - at[0]) * c + (y - at[1]) * s, -(x - at[0]) * s + (y - at[1]) * c
    return np.hypot(np.maximum(np.abs(u) - half[0] + half[1], 0), v) - half[1]


# ------------------------------------------------------------------ the tower: our own sign of the Pillar


def tower(x, y):
    """How high the tower stands at a place of its field (-0.5 to 0.5 each way, y up): 0 outside, 1 on its walls."""
    wide = 0.15 + 0.07 * smooth(-y, -0.1, 0.42)
    body = (np.abs(x) < wide) & (y > -0.40) & (y < 0.18)
    foot = (np.abs(x) < 0.29) & (y > -0.48) & (y <= -0.38)
    head = (np.abs(x) < 0.235) & (y >= 0.16) & (y < 0.30)
    teeth = (np.abs(x) < 0.235) & (y >= 0.28) & (y < 0.43) & (np.abs((np.abs(x) + 0.0) % 0.188) < 0.052) | (np.abs(np.abs(x) - 0.198) < 0.037) & (y >= 0.28) & (y < 0.43)
    gate = (np.abs(x) < 0.062) & (y > -0.40) & (y < -0.20) | (np.hypot(x, y + 0.20) < 0.062)
    slit = (np.abs(x) < 0.022) & (y > -0.04) & (y < 0.10)
    joint = np.minimum(np.abs(y + 0.10), np.abs(y - 0.16)) < 0.012
    rays = np.zeros_like(body)
    for a in (-62, -38, 38, 62):                                       # broken rays behind it
        u, v = x * np.sin(np.radians(a)) + (y + 0.02) * np.cos(np.radians(a)), x * np.cos(np.radians(a)) - (y + 0.02) * np.sin(np.radians(a))
        rays |= (np.abs(v) < 0.020 * (1.25 - u)) & (u > 0.30) & (u < 0.47 - 0.05 * (abs(a) < 50)) & (np.abs(u - 0.385) > 0.012)
    return np.where((body | foot | head | teeth) & ~gate & ~slit, np.where(joint, 0.45, 1.0), np.where(rays, 0.7, 0.0))


def emblem(at_place, size, high, count=110):
    """The tower laid on a surface: `at_place(x, y)` in cm gives a point and the way outward there."""
    t = np.linspace(-0.5, 0.5, count)
    y, x = np.meshgrid(t, t, indexing="ij")
    h = sum(tower(x + a / count, y + b / count) for a in (-0.3, 0.3) for b in (-0.3, 0.3)) / 4
    soft = h.copy()
    for _ in range(1):
        soft[1:-1, 1:-1] = 0.5 * soft[1:-1, 1:-1] + 0.125 * (soft[:-2, 1:-1] + soft[2:, 1:-1] + soft[1:-1, :-2] + soft[1:-1, 2:])
    p, n = at_place((x * size).ravel(), (y * size).ravel())
    faces = laid.grid_faces(count, count)
    own = soft.ravel()[faces].max(1) > 0.05
    q = p + n * (high * soft.ravel() - 0.02)[:, None]
    return q, outward(q, faces[own], n)


# ------------------------------------------------------------------ CHEST


def rows_of(told, which):
    """The coat's front or back as one grid of points and ways outward, from the overhang up, columns from the right to the left (x rising)."""
    grid = (laid.trunk if which == "front" else laid.back_of)({"coat_ring": told["coat_ring"], "coat_front": told["coat_front"], "coat_back": told["coat_back"]})
    p = told["coat"][grid]
    n = pb.normals_of(told["coat"], told["coat_faces"])[grid]
    return (p[:, ::-1], n[:, ::-1]) if p[len(p) // 2, 0, 0] > p[len(p) // 2, -1, 0] else (p, n)


#: the stripe's folds: where each lies at the shoulder and at the belt, how high and how wide it is, and from where to where it runs (shares of the way up)
STRIPE_FOLDS = {"front": ((10.0, 4.6, 1.5, 1.5, -0.1, 1.1), (-9.6, -6.4, 1.3, 1.7, -0.1, 1.1), (-1.5, -0.6, 0.85, 1.4, -0.1, 0.50)),
                "back": ((9.4, 6.2, 1.3, 1.6, -0.1, 1.1), (-10.2, -3.4, 1.5, 1.5, -0.1, 1.1), (1.6, 1.0, 0.80, 1.4, -0.1, 0.55))}


def stripe_folds(which, x, t, calm=0.0):
    """How far the wool stands off at a place: soft ridges down from the shoulders, each with a dip on its outer side. `calm`: 1 where it lies taut."""
    out = np.zeros(np.broadcast(x, t).shape)
    for k, (high, low, up, wide, first, last) in enumerate(STRIPE_FOLDS[which]):
        line = low + (high - low) * np.clip(t, 0, 1) ** 1.3 + 0.35 * np.sin(5 * t + 2 * k)
        broad = wide * (1.25 - 0.35 * t)
        ridge = np.exp(-((x - line) / broad) ** 2) - 0.35 * np.exp(-((x - line - 2.1 * broad * np.sign(line)) / broad) ** 2)
        out = out + up * ridge * smooth(t, first, first + 0.15) * (1 - smooth(t, last - 0.25, last))
    return out * (1 - calm)


def stripe(told, which, lift=0.55, columns=57, half=STRIPE, waist=None):
    """The wool stripe on the mail: soft folds fall from the shoulders, it bags over the belt as the mail does, lies on what stands out and bridges
    what lies back. `waist`: (height, share) where it is that much narrower, for her."""
    p, n = rows_of(told, which)
    rows = len(p)
    x = np.linspace(-half, half, columns)
    grid, outs = np.zeros((rows, columns, 3)), np.zeros((rows, columns, 3))
    mid = p.shape[1] // 2
    for r in range(rows):
        q = p[r, :, 0].copy()
        q[mid:] = np.maximum.accumulate(q[mid:]) + np.arange(len(q) - mid) * 1e-4
        q[:mid + 1] = np.minimum.accumulate(q[:mid + 1][::-1])[::-1] - np.arange(mid, -1, -1) * 1e-4
        for k in range(3):
            at = x * (1 - (1 - waist[1]) * smooth(waist[0] + 12 - p[r, mid, 2], 0, 12)) if waist else x
            grid[r, :, k], outs[r, :, k] = np.interp(at, q, p[r, :, k]), np.interp(at, q, n[r, :, k])
    neck = rows - 1 - 3.4 * np.sqrt(np.clip(1 - (x / 9.0) ** 2, 0, 1))              # its own neck is cut wider than the mail's: the mail shows there
    at = np.linspace(0, 1, 2 * rows)[:, None] * neck
    low = np.minimum(at.astype(int), rows - 2)
    part, c = (at - low)[..., None], np.arange(columns)
    grid, outs = grid[low, c] * (1 - part) + grid[low + 1, c] * part, unit(outs[low, c] * (1 - part) + outs[low + 1, c] * part)
    grid = grid + outs * lift
    first = 14                                                        # the overhang's own rows keep their round
    for _ in range(60):
        q = grid.copy()
        q[1:-1, 1:-1] = 0.25 * (grid[:-2, 1:-1] + grid[2:, 1:-1] + grid[1:-1, :-2] + grid[1:-1, 2:])
        q[1:-1, [0, -1]] = 0.5 * (grid[:-2, [0, -1]] + grid[2:, [0, -1]])
        move = ((q - grid) * outs).sum(2)
        by = np.where(move > 0, 1.0, 0.0) * smooth(np.arange(len(grid)), first, first + 8)[:, None]
        grid = grid + outs * (move * by)[..., None]
    t = np.linspace(0, 1, len(grid))[:, None]
    calm = 0.6 * np.exp(-((grid[..., 2] - waist[0] - 17.0) / 7.0) ** 2) * (which == "front") if waist else 0.0           # over the breast it lies in one smooth curve
    soft = stripe_folds(which, x[None], t, calm)
    row = np.arange(len(grid))[:, None]
    bag = smooth(row, 0, 5) * (1 - smooth(row, 8, 20))                # over the belt: a second, softer bag on the mail's, its foot uneven
    soft = np.maximum(soft, -0.35) + 0.35 * bag
    grid[..., 2] -= bag * (0.35 + 0.35 * np.sin(0.21 * x + (0.8 if which == "front" else 2.6)) + 0.20 * np.sin(0.47 * x + 1.0) + 0.15 * soft)
    edge = np.minimum(x + half, half - x)
    sewn = 0.10 * np.exp(-((edge - 1.5) / 0.16) ** 2) - 0.08 * np.exp(-((edge - 1.15) / 0.14) ** 2)
    return grid + outs * (soft + sewn)[..., None], outs


def collar(kit, told, body):
    """The padded coat's standing edge at the neck, paler than all of it: 3 cm high, close to the neck."""
    f, b = told["coat_front"][-1], told["coat_back"][-1]
    half, k = len(f) // 2, pr.NECK * 2
    loop = np.concatenate([f[half - k: half + k + 1], b[half - k: half + k + 1][::-1][1:-1]])
    line = told["coat"][loop]
    line = pc.along(np.vstack([line, line[:1]]), pr.way_of(np.vstack([line, line[:1]])), np.arange(144) / 144)
    at = laid.neck_of(body)
    mid = at(150.0)[0]
    turn = np.arctan2(line[:, 0], -(line[:, 1] - mid[1]))
    far = np.linalg.norm(line[:, :2] - mid, axis=1)
    rows = []
    for t in np.linspace(-0.25, 1, 12):
        z = line[:, 2] + 3.2 * t
        close = np.array([at(float(h))[1](a) for h, a in zip(z, turn, strict=True)]) + 1.15
        reach = far * (1 - smooth(t, 0.0, 0.7)) + np.minimum(close, far) * smooth(t, 0.0, 0.7)
        reach = reach + 0.5 * (t < 0) * -t * 4 + 0.07 * np.cos(36 * turn) * smooth(t, 0, 0.3) * (1 - smooth(t, 0.8, 1.0))
        rows.append(np.column_stack([mid[0] + np.sin(turn) * reach, mid[1] - np.cos(turn) * reach, z]))
    rows = np.array(rows)
    for _ in range(4):
        rows = 0.25 * np.roll(rows, 1, 1) + 0.5 * rows + 0.25 * np.roll(rows, -1, 1)
    kit.add("CHEST", "collar", "padding", *sheet(rows, True), thick=0.7)


def chest(kit, told, body):
    coat, faces = told["coat"], told["coat_faces"]
    kit.add("CHEST", "mail", "mail", coat, faces, thick=0.12, rings=told["coat_rings"], fine=2)
    for which in ("front", "back"):
        grid, outs = stripe(told, which, waist=(pm.BELT_AT["Woman"] + pm.BELT[0], 0.77) if body.sex == "Woman" else None)
        kit.add("CHEST", f"stripe_{which}", "wool", *sheet(grid, away=outs), thick=0.45)
        kit.stripe = {**getattr(kit, "stripe", {}), which: grid}
    collar(kit, told, body)
    front = tree_of((kit.parts["stripe_front"]["points"], kit.parts["stripe_front"]["faces"]))
    high = body.at["spine_05"][2] - (8.0 if body.sex == "Man" else 5.0)

    def on_breast(x, y):
        hits = [front.ray_cast(Vector((a, -60.0, high + b)), Vector((0, 1, 0))) for a, b in zip(x, y, strict=True)]
        return np.array([h[0] for h in hits]), np.array([-np.array(h[1]) if h[1][1] > 0 else np.array(h[1]) for h in hits])
    kit.add("CHEST", "tower", "brass", *emblem(on_breast, 12.5, 0.22), fine=0)
    n = pb.normals_of(coat, faces)
    for side, name in ((1, "left"), (-1, "right")):
        sleeve = told[f"coat_sleeve_{name}"]
        edge = coat[sleeve[-1]]
        kit.add("CHEST", f"hem_{name}", "links", *real.hem_rings(edge, edge - coat[sleeve[-3]], n[sleeve[-1]], seed=5 + side), fine=0)
        kit.add("CHEST", f"edge_{name}", "padding", *real.padded(coat, sleeve[-5:], n, closed=True), thick=0.65)
        rows = forearm(body, side, np.linspace(-0.10, 0.985, 30), 48)[0]
        kit.add("CHEST", f"under_{name}", "charcoal", *sheet(rows(0.32), True), thick=0.15)
    low = coat[told["coat_ring"][0]]                                  # behind the belt the mail goes on for a hand's width: without a belt nobody looks under it
    mid = low.mean(0)
    rows = np.array([low + (0, 0, -t) - (low - mid) * (1, 1, 0) * 0.07 * min(t / 0.8, 1) for t in np.linspace(0, 2 * pm.BELT[0], 6)])
    p, f, rings = mail_sheet(rows, True)
    kit.add("CHEST", "mail_under_the_belt", "mail", p, f, thick=0.12, rings=rings)


# ------------------------------------------------------------------ arms


def back_of_hand(body, side):
    tail = "_l" if side > 0 else "_r"
    way = unit(body.at[f"middle_01{tail}"] - body.at[f"hand{tail}"])
    out = unit(np.cross(way, body.at[f"index_01{tail}"] - body.at[f"pinky_01{tail}"]))
    return out if out @ np.array([side, 0, 0.3]) > 0 else -out


def round_limb(tree, bases, axis, e1, columns, most, calm=2):
    """How far the skin lies from a limb's middle line, and the ways: (rows, columns), (rows, columns, 3). Angle 0 is `e1`."""
    turn = np.arange(columns) / columns * 2 * np.pi
    far, ways = np.zeros((len(bases), columns)), np.zeros((len(bases), columns, 3))
    for j, base in enumerate(bases):
        a = axis[j] if np.ndim(axis) > 1 else axis
        u = unit(e1 - (e1 @ a) * a)
        ways[j] = np.cos(turn)[:, None] * u + np.sin(turn)[:, None] * np.cross(a, u)
        for i, way in enumerate(ways[j]):
            hit = tree.ray_cast(Vector(base), Vector(way), most)
            far[j, i] = hit[3] if hit[0] is not None else np.nan
    far = np.where(np.isnan(far), np.nanmedian(far, 1)[:, None], far)
    for _ in range(3):
        far = np.maximum(far, 0.5 * (np.roll(far, 1, 1) + np.roll(far, -1, 1)))
    for _ in range(calm):
        far[1:-1] = 0.25 * far[:-2] + 0.5 * far[1:-1] + 0.25 * far[2:]
        far = 0.25 * np.roll(far, 1, 1) + 0.5 * far + 0.25 * np.roll(far, -1, 1)
    return far, ways


def forearm(body, side, shares, columns):
    """A function `room -> rows of points` round the forearm, angle 0 over the back of the hand; and what it is made of."""
    tail = "_l" if side > 0 else "_r"
    elbow, wrist = body.at[f"lowerarm{tail}"], body.at[f"hand{tail}"]
    axis = unit(wrist - elbow)
    bases = elbow + np.outer(shares, wrist - elbow)
    far, ways = round_limb(body.skin_tree, bases, axis, back_of_hand(body, side), columns, 9.0, 4)
    return (lambda room: bases[:, None] + ways * (far + np.asarray(room))[..., None]), bases, far, ways


def hands(kit, body):
    for side, tail in ((1, "_l"), (-1, "_r")):
        # THE FOREARM: a leather tube that goes up under the mail's sleeve, seven splints on it, two straps over them
        shares = np.linspace(0.40, 1.00, 40)
        flare = 0.5 * smooth(1 - shares, 0.45, 0.60) + 0.25 * smooth(shares, 0.90, 1.0)
        rows, bases, far, ways = forearm(body, side, shares, 72)
        kit.add("HANDS", f"bracer{side}", "leather", *sheet(rows((0.62 + flare)[:, None]), True), thick=0.3)
        for k in (0, -1):
            edge = rows((0.62 + flare)[:, None])[k]
            kit.add("HANDS", f"bracer_edge{side}{k}", "leather", *rod(edge, 0.24, True))
        long = np.linalg.norm(body.at[f"hand{tail}"] - body.at[f"lowerarm{tail}"])
        for k, middle in enumerate(SPLINTS):
            first, last = 0.44 + 0.012 * (k % 3), 0.945 - 0.010 * (k % 2)
            s, w = np.linspace(first, last, 34), np.linspace(-1, 1, 11)
            end = np.minimum(s - first, last - s) * long                                      # cm from the nearer end
            half = 1.12 * np.sqrt(np.clip(1 - (1 - np.clip(end / 1.0, 0, 1)) ** 2, 0.03, 1)) * (1 - 0.16 * smooth(s, first, last))
            j, r0 = np.interp(s, shares, np.arange(40)), np.interp(s, shares, far.mean(1))
            angle = np.radians(middle) * side + np.outer(half / r0, w)
            i = (angle / (2 * np.pi) * 72) % 72
            j0, i0 = np.minimum(j.astype(int), 38)[:, None], i.astype(int)
            pj, pi = (j - j.astype(int))[:, None], i - i0
            reach = (far[j0, i0 % 72] * (1 - pi) + far[j0, (i0 + 1) % 72] * pi) * (1 - pj) + (far[j0 + 1, i0 % 72] * (1 - pi) + far[j0 + 1, (i0 + 1) % 72] * pi) * pj
            a, e = ways[j.astype(int), 0], ways[j.astype(int), 18]
            way = np.cos(angle)[..., None] * a[:, None] + np.sin(angle)[..., None] * e[:, None]
            base = np.stack([np.interp(s, shares, bases[:, c]) for c in range(3)], 1)
            lift = 0.62 + np.interp(s, shares, flare)[:, None] + 0.30 + 0.20 * (1 - w ** 2) + 0.10 * np.exp(-(w / 0.16) ** 2)
            grid = base[:, None] + way * (reach + lift)[..., None]
            kit.add("HANDS", f"splint{side}{k}", "iron", *sheet(grid, away=way), thick=0.2)
            ends = [1, -2] if k % 2 == 0 else [2, -3]
            kit.add("HANDS", f"splint_rivets{side}{k}", "iron", *heads(grid[ends, 5] + 0.02 * way[ends, 5], way[ends, 5], 0.26), fine=0)
        for n, at in enumerate((0.565, 0.84)):
            j = int(np.interp(at, shares, np.arange(40)))
            reach = far[j] + 0.62 + flare[j] + 0.42
            line = bases[j] + ways[j] * reach[:, None]
            kit.add("HANDS", f"bracer_strap{side}{n}", "strap", *strap(line, ways[j], 1.5, 0.12, closed=True), thick=0.2)
            i = int(72 * 0.085) if side > 0 else 72 - int(72 * 0.085)
            kit.add("HANDS", f"bracer_buckle{side}{n}", "iron", *frame(line[i] + ways[j, i] * 0.45, ways[j, i], line[(i + 1) % 72] - line[i - 1], 1.7, 2.1, 0.3), fine=0)
        glove(kit, body, side, tail)


def glove(kit, body, side, tail):
    wrist, knuckle, out = body.at[f"hand{tail}"], body.at[f"middle_01{tail}"], back_of_hand(body, side)
    axis, long = unit(knuckle - wrist), float(np.linalg.norm(knuckle - wrist))
    e1 = unit(np.cross(axis, out))
    e2 = np.cross(e1, axis)
    fingers = sum(body.weights[:, i] for i, b in enumerate(body.bones) if b.endswith(tail) and b.startswith("thumb_0") and not b.startswith("thumb_01"))
    own = (body.arm > 0.5) & (body.corners[:, 0] * side > 0) & (fingers < 0.3)
    rel = body.corners[own] - wrist
    down = rel @ axis
    turn = np.arange(48) / 48 * 2 * np.pi
    stations = np.linspace(-3.0, long + 0.9, 24)
    far, mids = np.zeros((24, 48)), np.zeros((24, 2))
    for k, at in enumerate(stations):
        cloud = np.column_stack([rel @ e1, rel @ e2])[np.abs(down - at) < 0.8]
        h = pb.hull(cloud)
        h = np.vstack([np.linspace(h[i], h[(i + 1) % len(h)], 12, endpoint=False) for i in range(len(h))])
        mids[k] = 0.5 * (h.min(0) + h.max(0))
        a = np.arctan2(h[:, 0] - mids[k, 0], h[:, 1] - mids[k, 1]) % (2 * np.pi)
        order = np.argsort(a)
        far[k] = np.interp(turn, a[order], np.linalg.norm(h - mids[k], axis=1)[order], period=2 * np.pi)
    for _ in range(3):
        mids[1:-1] = 0.25 * mids[:-2] + 0.5 * mids[1:-1] + 0.25 * mids[2:]
        far[1:-1] = 0.25 * far[:-2] + 0.5 * far[1:-1] + 0.25 * far[2:]
        far = np.maximum(far, 0.25 * np.roll(far, 1, 1) + 0.5 * far + 0.25 * np.roll(far, -1, 1))

    def palm(room, angle=turn, rows=slice(None)):
        reach = np.stack([np.interp(angle, turn, r, period=2 * np.pi) for r in far[rows]]) + room
        return (wrist + np.outer(stations[rows], axis))[:, None] + (mids[rows, :1] + np.sin(angle) * reach)[..., None] * e1 + (mids[rows, 1:] + np.cos(angle) * reach)[..., None] * e2
    kit.add("HANDS", f"glove{side}", "leather", *sheet(palm(0.26), True), thick=0.12)
    over = np.linspace(-1.02, 1.02, 29)
    rows = slice(4, 22)
    grid = palm(0.42 + 0.12 * (1 - (over / 1.02) ** 2), over, rows)
    p, f, rings = mail_sheet(grid, away=e2)
    kit.add("HANDS", f"hand_mail{side}", "mail", p, f, thick=0.12, rings=rings)
    edge = np.vstack([grid[0], grid[1:, -1], grid[-1, -2::-1], grid[-2:0:-1, 0]])
    kit.add("HANDS", f"hand_edge{side}", "strap", *rod(edge, 0.22, True))
    for name in ("thumb", "index", "middle", "ring", "pinky"):
        joints = [body.at[f"{name}_0{i}{tail}"] for i in (1, 2, 3)]
        w = sum(body.weights[:, i] for i, b in enumerate(body.bones) if b == f"{name}_03{tail}")
        cloud = body.corners[w > 0.5]
        last = unit(joints[2] - joints[1])
        tip = joints[2] + last * (((cloud - joints[2]) @ last).max() - 0.35)
        line = np.array([joints[0] - 0.35 * (joints[1] - joints[0]) * (name != "thumb"), *joints, tip])
        fine = pc.along(line, pr.way_of(line), np.linspace(0, 1, 60))
        for _ in range(12):
            fine[1:-1] = 0.25 * fine[:-2] + 0.5 * fine[1:-1] + 0.25 * fine[2:]
        bases = pc.along(fine, pr.way_of(fine), np.linspace(0, 1, 20))
        along = unit(np.gradient(bases, axis=0))
        far_, ways = round_limb(body.skin_tree, bases, along, out, 16, 2.4 if name == "thumb" else 1.5, 2)
        middle = np.median(far_[6:16])
        far_[:6] = np.minimum(far_[:6], middle * (1.8 if name == "thumb" else 1.45))
        ring_ = bases[:, None] + ways * (far_ + 0.3)[..., None]
        ends = [tip + along[-1] * (0.7 * np.sin(t)) + ways[-1] * ((far_[-1] + 0.3) * np.cos(t))[:, None] for t in np.radians([30, 60, 85])]
        kit.add("HANDS", f"{name}{side}", "leather", *sheet(np.concatenate([ring_, ends]), True), thick=0.1)


# ------------------------------------------------------------------ SHOULDERS


def shoulders(kit, body):
    """Three small lames over each shoulder on a wool pad that stands out round them; the tower is embossed on the first."""
    ups, rounds = np.linspace(-34, 112, 50), np.linspace(-74, 74, 41)
    lies_on = tree_of(*[(kit.parts[k]["points"], kit.parts[k]["faces"]) for k in ("mail", "stripe_front", "stripe_back")])
    for side, tail in ((1, "_l"), (-1, "_r")):
        centre = body.at[f"upperarm{tail}"] + np.array([-1.4 * side, 0.0, -1.5])
        def ways(up, turn, side=side):
            up, turn = np.radians(up), np.radians(turn)
            return np.stack([np.cos(turn) * np.sin(up) * side, -np.sin(turn) * np.ones_like(up), np.cos(turn) * np.cos(up)], -1)
        up_, round_ = np.meshgrid(ups, rounds, indexing="ij")
        w = ways(up_, round_)
        far = np.zeros(up_.shape)
        for i in np.ndindex(far.shape):
            hit = lies_on.ray_cast(Vector(centre + w[i] * 24), Vector(-w[i]), 24)
            far[i] = 24 - hit[3] if hit[0] is not None else np.nan
        far = np.where(np.isnan(far), np.nanmedian(far), far)
        far = np.minimum(far, np.median(far) * 1.35)
        for _ in range(30):                                     # a plate knows nothing of the folds under it
            q = far.copy()
            q[1:-1, 1:-1] = 0.25 * (far[:-2, 1:-1] + far[2:, 1:-1] + far[1:-1, :-2] + far[1:-1, 2:])
            far = np.maximum(q, far - 0.05)

        def place(up, turn, lift, centre=centre, far=far, ways=ways):
            i, j = np.interp(up, ups, np.arange(50)), np.interp(turn, rounds, np.arange(41))
            i0, j0 = np.minimum(i.astype(int), 48), np.minimum(j.astype(int), 39)
            a, b = i - i0, j - j0
            reach = (far[i0, j0] * (1 - b) + far[i0, j0 + 1] * b) * (1 - a) + (far[i0 + 1, j0] * (1 - b) + far[i0 + 1, j0 + 1] * b) * a
            way = ways(up, turn)
            return centre + way * (reach + lift)[..., None], way
        v = np.linspace(-1, 1, 41)

        def spread(up):                                         # how far it reaches to the front and to the back: narrower at the neck's side
            return CAP["round"] * (0.62 + 0.38 * np.sqrt(smooth(up, CAP["up"][0] - 4, CAP["up"][0] + 30)))
        t = np.linspace(CAP["up"][0] - 7, CAP["up"][1] + 7, 40)
        end = np.minimum(t - t[0], t[-1] - t)
        half = (spread(t) + 8) * np.sqrt(np.clip(1 - (1 - np.clip(end / 14, 0, 1)) ** 2, 0.25, 1))
        up_, turn_ = np.repeat(t[:, None], 41, 1), np.outer(half, v)
        quilt = 0.13 * np.abs(np.sin(np.radians(turn_) * 9.5)) * smooth(1 - np.abs(v), 0.02, 0.12)
        grid, way = place(up_, turn_, 0.55 + quilt)
        kit.add("SHOULDERS", f"pad{side}", "padding", *sheet(grid, away=way), thick=0.7)
        for k, (first, last) in enumerate(CAP["lames"]):
            s = np.linspace(0, 1, 22)
            drop = 5.0 * (1 - v ** 2) * (1 if k == 2 else 0.6)                                       # each lower edge comes to a blunt point in the middle
            up_ = first + s[:, None] * (last + drop - first)
            turn_ = spread(up_) * v * (1 - 0.05 * k)
            if k == 0:
                turn_ = turn_ * np.sqrt(np.clip(1 - (1 - np.clip(s / 0.32, 0, 1)) ** 2, 0.35, 1))[:, None]
            lift = 0.95 + 0.62 * s[:, None] + 0.38 * np.exp(-(turn_ / 7.0) ** 2) * smooth(s, 0.1, 0.5)[:, None] + 0.14 * smooth(s, 0.90, 0.96)[:, None]
            grid, way = place(up_, turn_, lift - 0.08 * k)
            kit.add("SHOULDERS", f"lame{side}{k}", "iron", *sheet(grid, away=way), thick=0.22)
            low = grid[-1] + way[-1] * 0.06
            kit.add("SHOULDERS", f"lame_rim{side}{k}", "brass" if k != 1 else "iron", *rod(low, 0.27 if k != 1 else 0.2))
            sides = [grid[:, 0], grid[:, -1]] if k else [np.vstack([grid[::-1, 0], grid[0, 1:-1], grid[:, -1]])]
            for m, line in enumerate(sides):
                kit.add("SHOULDERS", f"lame_edge{side}{k}{m}", "iron", *rod(line, 0.18))
            spots = [(grid[6, c], way[6, c]) for c in (4, 36)]
            kit.add("SHOULDERS", f"lame_rivets{side}{k}", "iron", *heads([a + b * 0.03 for a, b in spots], [b for _, b in spots], 0.34), fine=0)
        size = 5.6
        scale = np.degrees(size / (np.median(far) + 1.3)) / size
        kit.add("SHOULDERS", f"cap_tower{side}", "iron", *emblem(lambda x, y, place=place, scale=scale: place(17.0 - y * scale, x * scale * 1.0, 0.95 + 0.62 * (31 - y * scale) / 50 + 0.38 * np.exp(-(x * scale / 7.0) ** 2) * smooth((31 - y * scale) / 50, 0.1, 0.5)), size, 0.26, 70), fine=0)


# ------------------------------------------------------------------ BELT


def belt(kit, told, body, legs):
    hang = pm.tied(body.skin, pm.trunk_and(body.skin, legs), pm.BELT_AT[body.sex])
    z, (half, _, outer) = pm.BELT_AT[body.sex], pm.BELT
    rows = [pm.belt_ring(hang, z + half * u, outer + lift, 240) for u, lift in ((-1.0, -0.12), (-0.93, 0.02), (-0.80, 0.02), (-0.74, -0.06), (-0.68, 0.0), (0.0, 0.03), (0.68, 0.0), (0.74, -0.06), (0.80, 0.02), (0.93, 0.02), (1.0, -0.12))]
    kit.add("BELT", "belt", "leather", *sheet(np.array(rows), True), thick=0.45)
    line = pm.belt_ring(hang, z, outer, 720)
    way = pr.way_of(np.vstack([line, line[:1]]))
    along = np.roll(line, -3, 0) - np.roll(line, 3, 0)
    outs = unit(np.cross(along, UP))                                  # a plate lies on the belt and does not stand on one edge
    outs = outs if (outs * (line - line.mean(0))).sum() > 0 else -outs

    def at(s):
        i = np.interp(np.asarray(s) % way[-1], way, np.arange(721)) % 720
        return line[i.astype(int)], outs[i.astype(int)]
    for k, (s, wide) in enumerate(((8.6, 4.4), (14.9, 4.0), (21.4, 4.2), (-8.9, 4.4), (-15.0, 4.1), (-27.5, 4.2), (34.0, 4.0))):          # uneven: two were lost and one was moved
        u, v = np.meshgrid(np.linspace(-1, 1, 15), np.linspace(-1, 1, 15))
        p, n = at(s + u.ravel() * wide / 2)
        dome = 0.16 + 0.20 * (1 - np.maximum(np.abs(u), np.abs(v)) ** 4) + 0.22 * np.exp(-(np.hypot(u, v) / 0.30) ** 2) - 0.10 * np.exp(-((np.maximum(np.abs(u), np.abs(v)) - 0.72) / 0.07) ** 2)
        grid = (p + n * dome.ravel()[:, None] + np.outer(v.ravel(), (0, 0, 2.15))).reshape(15, 15, 3)
        kit.add("BELT", f"plate{k}", "iron", *sheet(grid, away=n.reshape(15, 15, 3)), thick=0.2)
    u, v = np.meshgrid(np.linspace(-1, 1, 31), np.linspace(-1, 1, 31))
    wide, high = 8.4, 7.4
    p, n = at(u.ravel() * wide / 2)
    edge = np.maximum(np.abs(u), np.abs(v))
    plate = 0.75 + 0.25 * smooth(edge, 0.80, 0.88) - 0.25 * smooth(edge, 0.95, 1.0)
    grid = (p + n * plate.ravel()[:, None] + np.outer(v.ravel(), (0, 0, high / 2)) + (0, 0, -0.9)).reshape(31, 31, 3)
    kit.add("BELT", "buckle", "brass", *sheet(grid, away=n.reshape(31, 31, 3)), thick=0.5)
    kit.add("BELT", "buckle_tower", "iron", *emblem(lambda x, y: (at(x)[0] + at(x)[1] * 0.75 + np.outer(y, (0, 0, 1.0)) + (0, 0, -0.9), at(x)[1]), 5.6, 0.30, 70), fine=0)
    # THE BELT'S LONG END: drawn through behind the buckle and hanging over the front panel, a little to the left
    panel = tree_of(*[(told[f"panel_{k}"], told[f"panel_{k}_faces"]) for k in ("front", "left")])
    start = at(5.6)[0] + at(5.6)[1] * 0.35
    rows = [start + (0, 0, 1.5), start + (0.1, -0.15, -1.5)]
    for d in np.linspace(3.2, 19.5, 18):
        x = start[0] + 0.05 * d
        h = panel.ray_cast(Vector((x, -60, z - d)), Vector((0, 1, 0)))
        rows.append(np.array([x, (h[0][1] if h[0] is not None else rows[-1][1]) - 0.45, z - d]))
    rows = np.array(rows)
    for _ in range(4):
        rows[1:-1] = 0.25 * rows[:-2] + 0.5 * rows[1:-1] + 0.25 * rows[2:]
    kit.add("BELT", "belt_end", "leather", *strap(rows, np.tile([0.12, -1.0, 0.0], (len(rows), 1)), 4.2, 0.05, 0.25), thick=0.3)
    kit.add("BELT", "belt_tip", "iron", *strap(rows[-4:] + (0, -0.06, -0.15), np.tile([0.12, -1.0, 0.0], (4, 1)), 4.5, 0.12, 0.28), thick=0.35)


# ------------------------------------------------------------------ PANTS


def behind(lining, tree, off=0.6):
    """A lining that comes through its mail nowhere: what lies nearer than `off` behind it goes back; what hangs out under the hem stays."""
    p, faces = lining
    p = np.array(p, float)
    for i, q in enumerate(p):
        at, n, _, far = tree.find_nearest(Vector(q), 4.0)
        if at is not None and q[2] > at[2] - 0.5 and (Vector(q) - at).dot(n) > -off and far < 1.5:
            p[i] = np.array(at - n * off)
    return p, faces


def pants(kit, told, body, legs):
    p = legs["trousers"].copy()
    p[:, 2] -= 3.6 * smooth(58.0 - p[:, 2], 0, 12) * smooth(p[:, 2], BOOT_TOP - 6, BOOT_TOP)          # they are tucked into the boots and hang over their edge
    low = (p[:, 2] < 62) & (p[:, 2] > BOOT_TOP - 5)
    p[low] = pc.pushed(p[low], body.skin_tree, 0.7, 4.0)
    kit.add("PANTS", "trousers", "charcoal", p, legs["trousers_faces"], thick=0.25)
    rows = []                                                         # the trousers' band, up under the belt: where two panels part nothing but cloth is seen
    for z in np.linspace(pm.BELT_AT[body.sex] - 10.0, pm.BELT_AT[body.sex] - 1.0, 12):
        line, way, _ = pr.outline(pr.both_sides(body.skin.cut(z, body.skin.trunk)), 0.45)
        rows.append(np.column_stack([pc.along(line, way, np.arange(120) / 120), np.full(120, z)]))
    kit.add("PANTS", "trousers_band", "charcoal", *sheet(np.array(rows), True), thick=0.2)
    for which, (stuff, *_) in pm.PANELS.items():
        p, faces, grid = told[f"panel_{which}"], told[f"panel_{which}_faces"], told[f"panel_{which}_grid"]
        if stuff == "mail":                                         # a fold that lies on itself over the hip lets go
            p = pc.evened(p, faces, np.repeat(1.2 * smooth(np.arange(len(grid)), 2, 8), grid.shape[1]), 4)
        n = pb.normals_of(p, faces)
        low = grid[-1]
        if stuff == "mail":
            kit.add("PANTS", f"panel_{which}", "mail", p, faces, thick=0.12, rings=told[f"panel_{which}_rings"], fine=2)
            kit.add("PANTS", f"panel_{which}_wool", "padding", *behind(behind(real.padded(p, grid, n), tree_of((p, faces))), tree_of((p, faces))), thick=0.6)
            kit.add("PANTS", f"panel_{which}_hem", "links", *real.hem_rings(p[low], p[low] - p[grid[-4]], n[low], closed=False), fine=0)
            continue
        q = p.copy()                                                  # the wool's sewn edge: a line beside the border and above the hem
        rows, columns = grid.shape
        across = np.linalg.norm(p[grid[20, 1:]] - p[grid[20, :-1]], axis=1).mean()
        side = np.minimum(np.arange(columns), columns - 1 - np.arange(columns)) * across
        down = (rows - 1 - np.arange(rows)) * np.linalg.norm(p[grid[20]] - p[grid[21]], axis=1).mean()
        edge = np.minimum(side[None], down[:, None] - 1.6)
        q[grid] += n[grid] * (0.10 * np.exp(-((edge - 1.5) / 0.4) ** 2))[..., None]
        kit.add("PANTS", f"panel_{which}", "wool", q, faces, thick=0.45)


# ------------------------------------------------------------------ BOOTS


def shoe(body, room=0.6, around=72, count=100):
    """The left foot's leather: cross cuts from the heel to the toe, bridged round (no toes), the toe blunt. (rows from the heel, columns from the top)"""
    foot = body.corners[(body.corners[:, 2] < 11.0) & (body.corners[:, 0] > 0) & body.trunk]
    heel, toe = foot[:, 1].max(), foot[:, 1].min()
    turn = np.linspace(0, 2 * np.pi, around, endpoint=False)
    rows = []
    for y in np.concatenate([heel - 0.1 + 1.5 * np.sin(np.radians([90, 66, 45, 28, 14])), np.linspace(heel - 0.1, toe + 1.2, 44), toe + 1.2 - 2.6 * np.sin(np.radians([15, 30, 45, 60, 75, 85, 89.9]))]):
        close = np.clip(y, toe + 1.2, heel - 0.7)
        h = pb.hull(foot[np.abs(foot[:, 1] - close) < 0.8][:, [0, 2]])
        h = np.vstack([np.linspace(h[i], h[(i + 1) % len(h)], 10, endpoint=False) for i in range(len(h))])
        mid = 0.5 * (h.min(0) + h.max(0))
        a = np.arctan2(h[:, 0] - mid[0], h[:, 1] - mid[1]) % (2 * np.pi)
        order = np.argsort(a)
        far = np.interp(turn, a[order], np.linalg.norm(h - mid, axis=1)[order], period=2 * np.pi) + room
        shrink = np.sqrt(max(1 - ((toe + 1.2 - y) / 2.6001) ** 2, 0.0)) if y < toe + 1.2 else 1.0
        shrink = np.sqrt(max(1 - ((y - heel + 0.1) / 1.5) ** 2, 0.0)) ** 0.5 if y > heel - 0.1 else shrink
        drop = (1 - shrink) * (mid[1] - 1.5) * (y < heel)
        rows.append(np.column_stack([mid[0] + np.sin(turn) * far * shrink, np.full(around, y), mid[1] - drop + np.cos(turn) * far * shrink]))
    grid = np.array(rows)
    for _ in range(4):
        grid[1:-1] = 0.25 * grid[:-2] + 0.5 * grid[1:-1] + 0.25 * grid[2:]
        grid = 0.25 * np.roll(grid, 1, 1) + 0.5 * grid + 0.25 * np.roll(grid, -1, 1)
    grid[0] = grid[1].mean(0)                                         # closed at the heel: the last row is one point
    low_heel = 7.4 + 30 * smooth(body.at["foot_l"][1] - grid[..., 1], -1.0, 4.0)                 # behind the ankle the shaft goes on from here
    grid[..., 2] = np.minimum(grid[..., 2], low_heel)
    at = np.linspace(0, len(grid) - 1, count)
    low = np.minimum(at.astype(int), len(grid) - 2)
    grid = grid[low] * (1 - (at - low))[:, None, None] + grid[low + 1] * (at - low)[:, None, None]
    grid[..., 2] = np.maximum(grid[..., 2], 0.25)
    return grid


def closed_shoe(grid):
    """The shoe's surface, closed: the first and the last row are one point each, and two columns share a face there. (points, faces)"""
    rows, n = len(grid) - 2, grid.shape[1]
    p = np.vstack([grid[0].mean(0), grid[1:-1].reshape(-1, 3), grid[-1].mean(0)])
    k = np.arange(0, n, 2)
    ends = [np.stack([np.full(len(k), pole), row + k, row + k + 1, row + (k + 2) % n], 1)[:, ::turn] for pole, row, turn in ((0, 1, 1), (len(p) - 1, 1 + (rows - 1) * n, -1))]
    faces = np.vstack([laid.grid_faces(rows, n, closed=True) + 1, *ends])
    middle = np.vstack([grid[3].mean(0), np.repeat(grid[1:-1].mean(1), n, 0), grid[-3].mean(0)])
    for part in (slice(0, -len(k) * 2), slice(-len(k) * 2, -len(k)), slice(-len(k), None)):
        q = p[faces[part]]
        out = (np.cross(q[:, 2] - q[:, 0], q[:, 3] - q[:, 1]) * (q.mean(1) - middle[faces[part]].mean(1))).sum()
        faces[part] = faces[part] if out > 0 else faces[part][:, ::-1]
    return p, faces


def boots(kit, body, legs):
    foot = shoe(body)
    top = unit(np.cross(np.roll(foot, -1, 1) - np.roll(foot, 1, 1), np.gradient(foot, axis=0)) + 1e-9)
    top = top if (top[30:70, 0, 2]).sum() > 0 else -top
    under = tree_of((body.corners, body.faces), (legs["trousers"], legs["trousers_faces"]))
    line = []
    for z in np.linspace(6.0, BOOT_TOP, 40):
        c = body.cut(z, body.trunk & (body.corners[:, 0] > 0))
        c = c[c[:, 1] > -7.5] if z < 9 else c
        line.append((*(0.5 * (c.min(0) + c.max(0))), z))
    for side in (1, -1):
        m = np.array([side, 1, 1])
        kit.add("BOOTS", f"foot{side}", "leather", *closed_shoe(foot * m), thick=0.2)
        low = foot[foot[..., 2] < 3.2][:, :2]
        h = pb.hull(low)
        h = pc.along(np.vstack([h, h[:1]]), pr.way_of(np.vstack([h, h[:1]])), np.arange(96) / 96)
        mid = h.mean(0)
        off = unit(h - mid)
        rows = np.array([np.column_stack([h + off * out, np.full(96, z)]) for out, z in ((-0.5, 0.02), (0.22, 0.02), (0.30, 0.15), (0.30, 0.95), (0.18, 1.1), (-0.5, 1.1))])
        kit.add("BOOTS", f"sole{side}", "strap", *sheet(rows * m, True, away=None))
        # THE SHAFT over whatever the trousers' leg is, its folds the leather's own, deepest at the ankle
        leg = worn.Limb(under, np.array(line), ((0, 8.5), (8, 9.5), (40, 12.0)), (0, 1.0, 0), side)
        s, j = np.linspace(0, leg.long, 64), np.linspace(0, leg.count - 1, 64)
        angle = np.arange(96) / 96 * 2 * np.pi
        i0, a0 = np.minimum(j.astype(int), leg.count - 2), (angle / (2 * np.pi) * 48).astype(int)
        pj, pa = (j - i0)[:, None], angle / (2 * np.pi) * 48 - a0
        far = (leg.far[i0][:, a0] * (1 - pa) + leg.far[i0][:, (a0 + 1) % 48] * pa) * (1 - pj) + (leg.far[i0 + 1][:, a0] * (1 - pa) + leg.far[i0 + 1][:, (a0 + 1) % 48] * pa) * pj
        for _ in range(10):
            far[1:-1] = 0.25 * far[:-2] + 0.5 * far[1:-1] + 0.25 * far[2:]
            far = 0.25 * np.roll(far, 1, 1) + 0.5 * far + 0.25 * np.roll(far, -1, 1)
        crease = 0.30 * np.sin(2 * np.pi * (s[:, None] / 3.1 + 0.35 * np.cos(angle - 0.8) + 0.2 * np.cos(2 * angle + side))) * np.exp(-((s[:, None] - 5.5) / 3.2) ** 2)
        cuff = 0.35 * smooth(s, leg.long - 4.4, leg.long - 4.0)[:, None]
        mids, e1, e2 = (leg.at(q, s) for q in (leg.line, leg.e1, leg.e2))

        def shaft(room, angle=angle, far=far, mids=mids, e1=e1, e2=e2):
            reach = np.stack([np.interp(angle, np.arange(96) / 96 * 2 * np.pi, r, period=2 * np.pi) for r in far]) + room
            return mids[:, None] + (np.cos(angle) * reach)[..., None] * e1[:, None] + (np.sin(angle) * reach)[..., None] * e2[:, None]
        grid = shaft(0.45 + crease + cuff)
        kit.add("BOOTS", f"shaft{side}", "leather", *sheet(grid * m, True), thick=0.35)
        kit.add("BOOTS", f"shaft_edge{side}", "leather", *rod(grid[-1] * m, 0.26, True))
        front = float(np.arctan2(*[((0, -1.0, 0) @ e[30]) for e in (e2, e1)]))
        # THREE SPLINTS ON THE SHIN, the middle one the longest, and two straps
        for k, (turn_, first, last, half) in enumerate(((0.0, 7.5, leg.long - 2.2, 1.7), (-38.0, 9.5, leg.long - 5.0, 1.4), (38.0, 9.5, leg.long - 5.0, 1.4))):
            r, w = np.linspace(first, last, 40), np.linspace(-1, 1, 11)
            end = np.minimum(r - first, last - r)
            wide = half * np.sqrt(np.clip(1 - (1 - np.clip(end / 1.5, 0, 1)) ** 2, 0.03, 1)) * (0.78 + 0.22 * smooth(r, 8, 26))
            own = []
            for q, b in zip(r, wide, strict=True):
                row = np.interp(q, s, np.arange(64))
                i = min(int(row), 62)
                a = front + np.radians(turn_) + b * w / (far[i].mean() + 0.6)
                reach = np.interp(a % (2 * np.pi), np.arange(96) / 96 * 2 * np.pi, far[i] * (1 - row + i) + far[i + 1] * (row - i), period=2 * np.pi) + 0.45 + 0.35 * smooth(q, leg.long - 4.4, leg.long - 4.0) + 0.32 + 0.24 * (1 - w ** 2) + 0.16 * np.exp(-(w / 0.16) ** 2)
                own.append(leg.at(leg.line, q) + (np.cos(a) * reach)[:, None] * leg.at(leg.e1, q) + (np.sin(a) * reach)[:, None] * leg.at(leg.e2, q))
            own = np.array(own)
            way = own - np.stack([leg.at(leg.line, q) for q in r])[:, None]
            kit.add("BOOTS", f"shin{side}{k}", "iron", *sheet(own * m, away=way * m), thick=0.2)
            kit.add("BOOTS", f"shin_rivets{side}{k}", "iron", *heads(own[[2, -3], 5] * m, way[[2, -3], 5] * m, 0.28), fine=0)
        for k, high in enumerate((13.0, leg.long - 7.5)):
            i = int(np.interp(high, s, np.arange(64)))
            bump = sum(0.55 * np.exp(-(((angle - front - np.radians(t) + np.pi) % (2 * np.pi) - np.pi) / 0.28) ** 2) for t in (0, -38, 38))
            around_ = shaft(0.45 + bump)[i]
            kit.add("BOOTS", f"shin_strap{side}{k}", "strap", *strap(around_ * m, (around_ - mids[i]) * m, 1.6, 0.05, closed=True), thick=0.2)
        ring_ = shaft(0.62)[int(np.interp(3.6, s, np.arange(64)))]                     # the ankle
        kit.add("BOOTS", f"ankle{side}", "strap", *strap(ring_ * m, (ring_ - ring_.mean(0)) * m, 2.3, 0.1, closed=True), thick=0.25)
        i = int(round((front + 0.95) / (2 * np.pi) * 96)) % 96
        kit.add("BOOTS", f"ankle_buckle{side}", "iron", *frame((ring_[i] + unit(ring_[i] - ring_.mean(0)) * 0.5) * m, (ring_[i] - ring_.mean(0)) * m, (ring_[(i + 1) % 96] - ring_[i - 1]) * m, 2.6, 2.9, 0.42), fine=0)
        # THE INSTEP: five narrow lames from the ankle to before the toes, each over the next
        turn = np.arange(72) / 72 * 2 * np.pi
        ys = foot[:, 0, 1]
        back, tip = body.at["foot_l"][1] - 5.2, ys.min() + 4.6
        steps = np.linspace(back, tip, 6)
        for k in range(5):
            y, v = np.linspace(steps[k] + 0.9, steps[k + 1] - 0.5, 9), np.linspace(-1, 1, 25)
            reach = np.radians(82 - 5 * k) * v
            own = []
            for n_, yy in enumerate(y):
                at = np.interp(-(yy + 1.3 * (v ** 2)), -ys, np.arange(len(ys)))
                i, c = np.minimum(at.astype(int), len(ys) - 2), (reach / (2 * np.pi) * 72) % 72
                c0, pa, pi = c.astype(int), (c - c.astype(int))[:, None], (at - at.astype(int))[:, None]
                both = [(g[i, c0] * (1 - pa) + g[i, (c0 + 1) % 72] * pa) * (1 - pi) + (g[i + 1, c0] * (1 - pa) + g[i + 1, (c0 + 1) % 72] * pa) * pi for g in (foot, top)]
                own.append(both[0] + unit(both[1]) * (0.22 + 0.34 * n_ / 8 + 0.14 * np.exp(-(v / 0.10) ** 2))[:, None])
            own = np.array(own)
            kit.add("BOOTS", f"instep{side}{k}", "iron", *sheet(own * m, away=(own - foot.mean(1)[40]) * m), thick=0.18)
        del turn


# ------------------------------------------------------------------ HEAD


def face_of(body):
    """Heights of the face, read from the profile in its middle: brow, eyes, nose, chin; and the profile."""
    zs = np.arange(156.0, body.corners[:, 2].max() - 1.0, 0.25)
    y, socket = np.full(len(zs), np.nan), np.full(len(zs), -99.0)
    for i, z in enumerate(zs):
        p = body.cut(z, body.trunk)
        q, p = p[np.abs(np.abs(p[:, 0]) - 3.2) < 0.5], p[np.abs(p[:, 0]) < 0.7]
        y[i] = p[:, 1].min() if len(p) else np.nan
        socket[i] = q[:, 1].min() if len(q) else -99.0
    y = np.where(np.isnan(y), np.nanmax(y), y)
    nose = zs[(zs > 163) & (zs < 171)][y[(zs > 163) & (zs < 171)].argmin()]
    over = (zs > nose + 2) & (zs < nose + 6)
    eye = zs[over][socket[over].argmax()] - 0.3
    brow = (zs > eye + 1.2) & (zs < eye + 4)
    brow = zs[brow][y[brow].argmin()]
    under = (zs < nose - 4)
    chin = zs[under][np.diff(y[: under.sum() + 1]).argmin() + 1]
    return {"nose": nose, "eye": eye, "brow": brow, "chin": chin, "zs": zs, "y": y}


def head_outline(body, z, count=96):
    """The head without ears at the height `z`: its middle and how far the skin lies, by the angle from the front over the left."""
    p = body.cut(z, body.trunk)
    h = pb.hull(p)
    h = np.vstack([np.linspace(h[i], h[(i + 1) % len(h)], 12, endpoint=False) for i in range(len(h))])
    mid = np.array([0.0, 0.5 * (h[:, 1].min() + h[:, 1].max())])
    a = np.arctan2(h[:, 0], -(h[:, 1] - mid[1])) % (2 * np.pi)
    order = np.argsort(a)
    turn = np.arange(count) / count * 2 * np.pi
    far = np.interp(turn, a[order], np.linalg.norm(h - mid, axis=1)[order], period=2 * np.pi)
    return mid, 0.5 * (far + np.roll(far[::-1], 1))


def mask(kit, body, face):
    """The face of iron: it follows the face's own planes, has a keel from the brow to the chin, and narrows at the jaw."""
    top, chin, eye = face["brow"] + 3.1, face["chin"] - 0.9, face["eye"] - 0.1
    zs = np.linspace(chin, top, 90)
    keel = np.interp(zs, face["zs"], face["y"]) - 0.95
    hull = pb.hull(np.vstack([np.column_stack([zs, keel]), [[chin, 5.0], [top, 5.0]]]))
    low = hull[hull[:, 1] < 4.9]
    order = np.argsort(low[:, 0])
    keel = 0.8 * np.interp(zs, low[order, 0], low[order, 1]) + 0.2 * keel
    for _ in range(20):
        keel[1:-1] = 0.25 * keel[:-2] + 0.5 * keel[1:-1] + 0.25 * keel[2:]
    cheek = np.abs(body.cut(eye - 3.0, body.trunk & (body.corners[:, 1] < -1.5))[:, 0]).max() + 0.75
    wide = np.interp(zs, [chin, chin + 1.0, chin + 3.2, chin + 6.0, eye - 3.0, eye, top], np.array([0.32, 0.44, 0.64, 0.82, 0.97, 1.0, 1.0]) * cheek)
    wide = np.convolve(np.pad(wide, 6, mode="edge"), np.ones(13) / 13, "valid")
    sides = np.interp(zs, [chin, chin + 2.0, chin + 5.0, eye, top], [-6.6, -5.2, -3.4, -2.2, -2.0])      # how far back the edge goes: with the jaw, never behind the ear
    u = np.linspace(-1, 1, 141)
    phi = np.radians(86) * u
    x = np.outer(wide, np.sin(phi) / np.sin(np.radians(86)))
    bend = (1 - np.cos(phi)) / (1 - np.cos(np.radians(86)))
    y = keel[:, None] + (sides - keel)[:, None] * (0.72 * bend + 0.28 * np.abs(u) ** 1.25)
    z = np.repeat(zs[:, None], 141, 1)
    z = z + 1.3 * np.abs(u) ** 1.6 * (1 - smooth(z, chin, chin + 6.0)) - 1.1 * u ** 2 * smooth(z, eye + 0.8, top)          # the lower edge runs up to both sides: the chin is a point; the upper one stays under the band
    need = np.full(y.shape, 9.0)
    for i in np.ndindex(y.shape):
        hit = body.skin_tree.ray_cast(Vector((x[i], -40.0, z[i])), Vector((0, 1, 0)), 40)
        need[i] = hit[0][1] - 0.6 if hit[0] is not None else 9.0
    for _ in range(40):                                         # where the face stands out further the iron gives way in one broad curve
        y = np.minimum(y, need)
        q = y.copy()
        q[1:-1, 1:-1] = 0.25 * (y[:-2, 1:-1] + y[2:, 1:-1] + y[1:-1, :-2] + y[1:-1, 2:])
        y = 0.6 * y + 0.4 * q
    short = np.maximum(y - need, 0)                             # what is still missing is given in one broad swelling: at the jaw's corner a step tore the rim
    for _ in range(150):
        q = np.pad(short, 1, mode="edge")
        short = np.maximum(0.25 * (q[:-2, 1:-1] + q[2:, 1:-1] + q[1:-1, :-2] + q[1:-1, 2:]), short - 0.006)
    y = y - short
    calm = y.copy()                                             # towards the rim the iron bends in one line from the cheek to the chin, as far forward as the jaw asks anywhere near
    for _ in range(6):
        calm[1:-1] = np.minimum(calm[1:-1], np.minimum(calm[:-2], calm[2:]))
    for _ in range(40):
        calm[1:-1] = 0.25 * calm[:-2] + 0.5 * calm[1:-1] + 0.25 * calm[2:]
        calm[0] = calm[1]
    near_rim = smooth(np.abs(u), 0.55, 0.9) * (1 - smooth(zs, chin + 7.0, chin + 9.0))[:, None]
    y = y + (calm - y) * near_rim
    brow = eye + 1.25 + 0.16 * np.abs(x)
    y = y - 0.50 * np.exp(-((z - brow) / 0.55) ** 2) * (1 - smooth(np.abs(u), 0.72, 0.98))           # the brow's ridge
    y = y - 0.20 * np.exp(-(x / 0.42) ** 2) * smooth(z, chin, chin + 2) * (1 - smooth(z, brow - 0.3, brow + 0.6))      # the keel
    fold = np.abs(x) - np.interp(z, [chin, chin + 3.0, eye - 2.0], [1.9, 3.6, 5.3])                # a soft edge from the cheekbone to the chin: flat iron each side of it
    y = y - 0.24 * np.exp(-(fold / 0.9) ** 2) * smooth(z, chin + 0.6, chin + 2.5) * (1 - smooth(z, eye - 2.6, eye - 1.2))
    y = y + 0.34 * np.exp(-((np.abs(x) - 3.0) / 1.9) ** 2) * np.exp(-((z - eye) / 0.85) ** 2)        # the iron is driven in round the eyes
    cuts = []
    for s in (1, -1):
        cuts.append(((s * 3.15, eye), (2.35, 0.47), s * 0.15))
        cuts += [((s * (1.45 + 1.02 * k), chin + 3.5 + 0.62 * k), (1.30 - 0.16 * k, 0.17), s * (np.pi / 2 + 0.16)) for k in range(4)]

    def away(a, b):
        return np.min([slot_away(a, b, *cut) for cut in cuts], axis=0)
    d = np.min([slot_away(x, z, *cut) for cut in cuts if cut[1][0] > 2], axis=0)
    y = y - 0.13 * np.exp(-((d - 0.28) / 0.16) ** 2)                                            # a raised edge round each eye
    gy, gx = np.gradient(y, zs, axis=0), np.gradient(y, axis=1) / np.maximum(np.gradient(x, axis=1), 1e-3)
    fx, fz, fy = x.ravel(), z.ravel(), y.ravel()

    def place(a, b):
        return np.column_stack([a, fy + np.clip(gx.ravel() * (a - fx) + gy.ravel() * (b - fz), -0.3, 0.3), b])
    p, f = holed(x, z, place, away)
    kit.add("HEAD", "mask", "iron", p, f, thick=0.2, fine=0)
    grid = np.stack([x, y, z], -1)
    inner = grid[10:-8, 24:-24] + (0, 0.42, 0)                       # only behind the eyes and the breaths: further out, where the iron turns back, it came through
    kit.add("HEAD", "mask_dark", "void", *sheet(inner, away=np.array([0.0, -1.0, 0.0])), fine=0)
    line = np.vstack([grid[::-1, 0], grid[0, 1:-1], grid[:, -1]])
    kit.add("HEAD", "mask_edge", "iron", *rod(line, 0.20))
    spots = [grid[int(r), c] for r in (70, 20) for c in (16, -17)]
    kit.add("HEAD", "mask_rivets", "iron", *heads(spots, [unit(np.array([q[0] * 0.8, q[1] + 2.0, 0.0])) for q in spots], 0.34), fine=0)
    return grid


UNDER_THE_RIM = (5.0, 1.8)          # how far the mail goes on under the mask's rim, cm round the head: at the jaw, where the rim runs aslant, and beside the eyes
THROAT = 34.0                       # where the free edges lie on the collar, degrees from the front


def tucked(grid, iron, rim_turn, rim_far, middle_y, last=False):
    """The mail's front edges under the mask: inside the iron by its thickness and the mail's, and from the rim out to where it hung before."""
    tree = tree_of(sheet(iron, away=np.array([0.0, -1.0, 0.0])))
    out, rim = grid.copy(), iron[:, -1]
    for r, c in np.ndindex(grid.shape[:2]):
        x, y, z = grid[r, c]
        if not rim[0, 2] - 7.0 < z:
            continue
        far, turn = np.hypot(x, y - middle_y), np.degrees(np.arctan2(abs(x), -(y - middle_y)))
        way = np.array([x, y - middle_y, 0.0]) / far
        at, reach = np.interp(z, rim[:, 2], rim_turn), np.interp(z, rim[:, 2], rim_far)
        most = reach - 0.38 + 0.6 * max(np.radians(turn - at) * reach - 0.3, 0)
        hit = tree.ray_cast(Vector((0.0, middle_y, z)) + Vector(way) * 20, Vector(-way), 20)
        if hit[0] is not None:
            most = min(most, 20 - hit[3] - 0.38)
        fades = 1 - float(smooth(rim[0, 2] - z, 0.8, 7.0))
        corner = 0.2 * float(smooth(turn - at, 2.0, 9.0) * (1 - smooth(turn - at, 16.0, 34.0)) * (1 - smooth(abs(z - rim[0, 2] - 1.6), 1.0, 2.6)))           # behind the mask's lower corner the mail comes out a little, or one looks in between
        out[r, c, :2] = (np.array([0, middle_y]) + way[:2] * (far + min(most - far, 0) * fades + corner * last))
    return out


def crown(body, face, told, kit, iron):
    """The mail over the padded cap, the brow band, and the mail that falls from it: round the back of the head onto the collar, open before the throat."""
    brow = face["brow"] + 2.7
    turn = np.arange(96) / 96 * 2 * np.pi
    tilt = -2.0 * (1 - np.cos(turn)) / 2                                     # the band lies lower behind
    mid, far = head_outline(body, brow)
    band = far + 1.25
    for _ in range(4):
        band = 0.25 * np.roll(band, 1) + 0.5 * band + 0.25 * np.roll(band, -1)
    way = np.stack([np.sin(turn), -np.cos(turn)], 1)
    centre = np.array([0.0, mid[1], brow])
    rows = []
    for up in np.radians(np.linspace(0, 89, 26)):
        ways = np.column_stack([way * np.cos(up), np.full(96, np.sin(up))])
        hits = [body.skin_tree.ray_cast(Vector(centre), Vector(w), 30) for w in ways]
        reach = np.array([h[3] if h[0] is not None else 9.0 for h in hits]) + 1.25 + 1.5 * np.sin(up) ** 3
        rows.append((ways, reach))
    dome = np.array([r for _, r in rows])
    dome[0] = band
    dome[-1] = dome[-1].mean()
    for _ in range(14):
        dome[1:-1] = 0.25 * dome[:-2] + 0.5 * dome[1:-1] + 0.25 * dome[2:]
        dome = 0.25 * np.roll(dome, 1, 1) + 0.5 * dome + 0.25 * np.roll(dome, -1, 1)
        dome[0] = band
    slack = 0.26 * worn.quiet(71, turn[None] * 7.0, np.linspace(0, 9, 26)[:, None], 7.0) * np.sin(np.linspace(0, np.pi, 26))[:, None]
    grid = centre + np.array([w for w, _ in rows]) * (dome + slack)[..., None]
    grid[..., 2] += tilt * (1 - np.linspace(0, 1, 26)[:, None])
    grid[..., 1] += 1.2 * np.sin(np.radians(np.linspace(0, 89, 26))[:, None]) ** 3           # its highest place lies behind the middle
    grid0 = grid
    p, f, rings = mail_sheet(grid, True)
    kit.add("HEAD", "crown", "mail", p, f, thick=0.12, rings=rings)
    # THE FALL: a little drawn in at the neck, nowhere wider below than at the ears, its broad folds unlike on the left and right
    lie = tree_of(*[(kit.parts[k]["points"], kit.parts[k]["faces"]) for k in ("mail", "stripe_front", "stripe_back", "collar")])
    ears = head_outline(body, face["nose"] + 1.0)[1]
    columns, count = 145, 60
    share, high, chin = np.linspace(0, 1, columns), np.linspace(0, 1, count), face["chin"]
    rim, skin_y = iron[:, -1], mid[1]                                      # THE FRONT EDGES lie under the mask's rim as far down as it goes; under the chin they part
    rim_turn, rim_far = np.degrees(np.arctan2(rim[:, 0], -(rim[:, 1] - skin_y))), np.hypot(rim[:, 0], rim[:, 1] - skin_y)
    wide = float(band[24])
    ear = max(float(ears[24]) + 1.0, wide + 0.25)
    last = np.radians(THROAT + share * (360 - 2 * THROAT))
    ends = np.zeros(columns)
    for c, a in enumerate(last):
        hit = lie.ray_cast(Vector((np.sin(a) * 8.9, mid[1] + 0.8 - np.cos(a) * 9.0, chin + 4)), Vector((0, 0, -1)), 40)
        ends[c] = hit[0][2] - 0.6 if hit[0] is not None else chin - 8
    for _ in range(40):
        ends[1:-1] = 0.25 * ends[:-2] + 0.5 * ends[1:-1] + 0.25 * ends[2:]
    down = (brow - 0.3) * (1 - high) + ends[0] * high
    under_rim = rim_turn - np.degrees(np.interp(rim[:, 2] - rim[0, 2], [2.5, 7.0], UNDER_THE_RIM) / rim_far)
    edge = np.interp(down, [ends[0], rim[0, 2] - 1.2], [THROAT, under_rim[0]])
    edge = np.where(down > rim[0, 2] - 1.2, np.interp(down, rim[:, 2], under_rim), edge)
    edge = np.maximum(edge, 3.0)
    lobes = 0.5 + 0.5 * np.cos(2 * np.pi * (6.4 * share + 0.22 * np.sin(5.3 * share + 0.6)))                # three to four broad folds a side, none like another
    lobes = lobes * (0.75 + 0.45 * pc.waves(83, columns, (3, 4, 5), closed=False))
    start, need, ways, far_ = np.zeros((count, columns, 3)), np.zeros((count, columns)), np.zeros((count, columns, 3)), np.zeros((count, columns))
    for r, t in enumerate(high):
        a = np.radians(edge[r] + share * (360 - 2 * edge[r]))
        behind = smooth(-np.cos(a), -0.6, 0.6)
        z = (brow - 0.3 - 2.0 * (1 - np.cos(a)) / 2) * (1 - t) + ends * t
        close = 0.93 if body.sex == "Woman" else 1.0
        across = np.interp(z, [chin - 7, chin - 2, chin + 2, chin + 7, brow], [8.5 * close, 8.3 * close, 9.0 * close, ear, wide + 0.12])
        deep = np.interp(z, [chin - 9, chin - 3, chin + 2, chin + 8, brow - 2], [9.2, 8.7, 8.9, 9.4, float(band[48]) + 0.12]) * behind + np.interp(z, [chin - 9, chin - 2, chin + 4, brow], [7.6, 7.8, 8.6, float(band[0]) + 0.1]) * (1 - behind)
        reach = across * deep / np.hypot(across * np.cos(a), deep * np.sin(a))
        sag = 0.45 * np.exp(-((z - (chin + 0.6 + 1.3 * np.cos(2.2 * a + 0.5))) / 1.5) ** 2) * smooth(-np.cos(a), -0.9, 0.3)         # the mail sinks on the nape in one soft roll
        for c, (a_, z_) in enumerate(zip(a, z, strict=True)):          # the ears are thin: only a line from outside finds them
            w = Vector((np.sin(a_), -np.cos(a_), 0.0))
            hit = body.skin_tree.ray_cast(Vector((0.0, mid[1] + 0.8 * float(smooth(t, 0, 0.7)), z_)) + w * 16, -w, 15)
            need[r, c] = 16 - hit[3] + 0.8 if hit[0] is not None else 0.0
        reach = reach + 1.15 * lobes * smooth(t, 0.45, 0.95) + sag - 0.35 * smooth(t, 0.2, 0.8)
        start[r] = np.column_stack([np.sin(a) * reach, mid[1] + 0.8 * smooth(t, 0, 0.7) - np.cos(a) * reach, z])
        ways[r], need[r] = np.column_stack([np.sin(a), -np.cos(a), 0 * a]), (need[r] / reach - 1) * smooth(np.abs(np.sin(a)), 0.55, 0.9) * (r > 0)
        far_[r] = reach
    wider = np.maximum(need.max(1), 0)                                 # THE ARMING CAP: where an ear is, the whole round is wider and not one place of it
    for _ in range(7):
        wider = np.maximum(wider, np.maximum(np.roll(wider, 1), np.roll(wider, -1)) * (high > 0.03))
    for _ in range(30):
        wider[1:-1] = 0.25 * wider[:-2] + 0.5 * wider[1:-1] + 0.25 * wider[2:]
    turns = np.arctan2(ways[..., 0], -ways[..., 1])
    start = start + ways * (far_ * wider[:, None] * smooth(np.abs(np.sin(turns)) + (np.cos(turns) < 0) * 0.3, 0.45, 0.95))[..., None]
    p = pc.pushed(start.reshape(-1, 3), body.skin_tree, 0.3, 3.0)
    p = pc.pushed(p, lie, 0.35, 3.0).reshape(start.shape)
    for _ in range(5):
        p[2:-1, 1:-1] = 0.25 * (p[1:-2, 1:-1] + p[3:, 1:-1] + p[2:-1, :-2] + p[2:-1, 2:])
    fell = pc.pushed(p.reshape(-1, 3), lie, 0.3, 3.0)
    grid = tucked(fell.reshape(count, columns, 3), iron, rim_turn, rim_far, skin_y)
    for _ in range(4):
        grid[1:-1, 1:-1] = 0.25 * (grid[:-2, 1:-1] + grid[2:, 1:-1] + grid[1:-1, :-2] + grid[1:-1, 2:])
    grid = tucked(grid, iron, rim_turn, rim_far, skin_y, True)
    p, f, rings = mail_sheet(grid)
    n, k = pb.normals_of(p, f), np.arange(len(p)).reshape(count, columns)
    kit.add("HEAD", "fall", "mail", p, f, thick=0.12, rings=rings)
    kit.add("HEAD", "fall_hem", "links", *real.hem_rings(p[k[-1]], p[k[-1]] - p[k[-4]], n[k[-1]], rows=2, closed=False), fine=0)
    free = int(np.argmax(down < rim[0, 2] - 0.6))                     # where the edges are free they are bound with leather
    for name, c in (("right", 0), ("left", -1)):
        kit.add("HEAD", f"fall_edge_{name}", "strap", *rod(pc.along(grid[free:, c], pr.way_of(grid[free:, c]), np.linspace(0, 1, 40)), 0.26))
    # A RIB OF IRON over the crown, from the band to the nape, and THE BROW BAND
    path = np.vstack([grid0[:, 0], grid0[-2::-1, 48]])
    path = pc.along(path, pr.way_of(path), np.linspace(0, 1, 60))
    outs = unit(path - (centre - (0, 0, 4.0)))
    along, w = unit(np.gradient(path, axis=0)), np.linspace(-1, 1, 9)
    beside = np.cross(along, outs)
    rib = path[:, None] + beside[:, None] * (1.15 * w)[None, :, None] + outs[:, None] * (0.22 + 0.30 * (1 - np.abs(w)) ** 0.9)[None, :, None]
    kit.add("HEAD", "crown_rib", "iron", *sheet(rib, away=outs[:, None]), thick=0.2)
    kit.add("HEAD", "crown_rivets", "iron", *heads([path[i] + outs[i] * 0.45 for i in (9, 20, 39, 50)], [outs[i] for i in (9, 20, 39, 50)], 0.3), fine=0)
    rows = []
    for up, out in ((-0.75, 0.22), (-0.70, 0.36), (-0.45, 0.36), (-0.36, 0.28), (0.36, 0.28), (0.45, 0.36), (0.70, 0.36), (0.75, 0.22)):
        rows.append(np.column_stack([centre[:2] + way * (band + out + 0.12)[:, None], brow + tilt + up - 0.15]))
    rows = np.array(rows)
    kit.add("HEAD", "band", "iron", *sheet(rows, True), thick=0.25)
    print(f"## {body.sex} face: " + ", ".join(f"{k} {v:.1f}" for k, v in face.items() if np.isscalar(v)) + f"; band {wide:.1f} wide, ears {ear:.1f}", flush=True)


# ------------------------------------------------------------------ all of it


#: how far her mail stands out past the belt all round, cm, and how much of what it stood out unevenly stays
EVEN = (2.3, 0.35)


def even_over_the_belt(p, ring, belt):
    """Her overhang made even: each column of the trunk's rows is moved in or out as a whole over the belt, and less the higher it lies."""
    p, middle, top = p.copy(), belt[:, :2].mean(0), belt[0, 2] + pm.BELT[0]
    q = p[ring]
    way = q[..., :2] - middle
    far = np.linalg.norm(way, axis=2)
    turn, its = np.arctan2(way[..., 0], -way[..., 1]), np.arctan2(belt[:, 0] - middle[0], -(belt[:, 1] - middle[1]))
    order = np.argsort(its)
    past = far - np.interp(turn, its[order], np.linalg.norm(belt[:, :2] - middle, axis=1)[order], period=2 * np.pi)
    low = q[..., 2] < top + 3.5
    most = np.where(low, past, -9.0).max(0)
    move = (EVEN[0] - most) * (1 - EVEN[1])
    for _ in range(6):
        move = 0.25 * np.roll(move, 1) + 0.5 * move + 0.25 * np.roll(move, -1)
    share = np.clip(past / np.maximum(most, 0.5), 0, 1) * (1 - smooth(q[..., 2], top + 2.0, top + 12.0))
    q[..., :2] += way / far[..., None] * (move * share)[..., None]
    p[ring] = q
    return p


#: The face whose skull a helm is laid over: most faces of the sex wear it (`player_slider_ends.OWN_SKULL`); and over how many cm under the jaw it becomes the body's own neck.
SKULL, SKULL_FADE, MOST_OVER = {"Man": "ManB", "Woman": "WomanB"}, (143.0, 154.0), 2.2


def headed(body, file):
    """The body with the head of `SKULL` from the jaw up; `file` holds every face's head as the points of this body's own."""
    if file.is_file():
        head = np.load(file)[f"{SKULL[body.sex]}_{body.which}"]
        own = body.corners[body.of_body:]
        low, high = SKULL_FADE if body.sex == "Man" else (z - 2.5 for z in SKULL_FADE)
        share = smooth(own[:, 2], low, high)[:, None]
        body.corners = np.vstack([body.corners[:body.of_body], own + share * (head - own)])
        body.normals = pb.normals_of(body.corners, body.faces)
        # A HELM HAS NO SHAPE FOR EACH FACE, as a hair has: it goes over the outermost of all of them (A's skull stands 1 to 2 cm out of B's behind)
        faces, out = np.load(file), body.normals[body.of_body:]
        over = np.max([((faces[k] - head) * out).sum(1) for k in faces.files if k.endswith(f"_{body.which}")], axis=0).clip(0, MOST_OVER)
        own = body.faces[(body.faces >= body.of_body).all(1)] - body.of_body
        edges = np.vstack([own[:, [0, 1]], own[:, [1, 2]], own[:, [2, 0]]])
        for _ in range(6):                                                                    # never under a face again, but without a step
            total, many = np.zeros(len(over)), np.zeros(len(over))
            for a, b in ((0, 1), (1, 0)):
                np.add.at(total, edges[:, a], over[edges[:, b]])
                np.add.at(many, edges[:, a], 1)
            over = np.maximum(over * 0.97, total / np.maximum(many, 1))
        body.corners[body.of_body:] += share * (over[:, None] * out)
        body.normals = pb.normals_of(body.corners, body.faces)
    return body


def lay(bodies, robes, work, name, tag=""):
    sex, which = name.split("_", 1)
    body = headed(pb.body_now(pathlib.Path(bodies), sex, which), pathlib.Path(work) / "game" / f"heads_{sex}.npz")
    body.skin = pb.Body(pb.NEW_MAN if sex == "Man" else pathlib.Path(bodies), sex, which, corners=pr.apart(body))
    body.skin_tree = tree_of((body.corners, body.faces))
    told = dict(np.load(pathlib.Path(work) / f"mail_{name}{tag}.npz"))
    legs = dict(np.load(pathlib.Path(robes) / f"robe_{name}_k.npz"))
    if sex == "Woman":
        told["coat"] = even_over_the_belt(told["coat"], told["coat_ring"], pm.belt_ring(pm.tied(body.skin, pm.trunk_and(body.skin, legs), pm.BELT_AT[sex]), pm.BELT_AT[sex], pm.BELT[2], 144))
    calm = np.zeros(len(told["coat"]))
    calm[np.concatenate([told[f"coat_sleeve_{k}"][30:-4].ravel() for k in ("left", "right")])] = 0.6
    calm[np.concatenate([told[f"coat_sleeve_{k}"][44:-3].ravel() for k in ("left", "right")])] = 1.5
    calm[told["coat_ring"][1:16].ravel()] = 0.7 if sex == "Woman" else 1.4
    told["coat"] = pc.evened(told["coat"], told["coat_faces"], calm, 3)              # a fold of the elbow that bit into itself lets go; no small creases over the belt
    kit = Kit()
    chest(kit, told, body)
    shoulders(kit, body)
    hands(kit, body)
    belt(kit, told, body, legs)
    pants(kit, told, body, dict(np.load(pathlib.Path(robes) / f"robe_{name}_m.npz")))
    boots(kit, body, legs)
    face = face_of(body)
    crown(body, face, told, kit, mask(kit, body, face))
    out = {"names": np.array(list(kit.parts))}
    for i, part in enumerate(kit.parts.values()):
        out |= {f"{k}_{i}": v for k, v in part.items() if v is not None}
    np.savez_compressed(pathlib.Path(work) / f"laid_{name}{tag}.npz", **out)
    print(f"## {name}: {len(kit.parts)} parts; not finite: {[k for k, v in kit.parts.items() if not np.isfinite(v['points']).all()]}", flush=True)


def parts_of(path):
    """What `lay` wrote: {name: {slot, kind, points, faces, thick, rings, fine}}"""
    told = np.load(path)
    keys = ("slot", "kind", "points", "faces", "thick", "rings", "fine")
    return {str(name): {k: told[f"{k}_{i}"] if f"{k}_{i}" in told else None for k in keys} for i, name in enumerate(told["names"])}


if __name__ == "__main__" and "--" in sys.argv:
    words = sys.argv[sys.argv.index("--") + 1:]
    options = dict(w.split("=", 1) for w in words if "=" in w)
    plain = [w for w in words if "=" not in w]
    for who in plain[3:]:
        lay(*plain[:3], who, options.get("tag", ""))
