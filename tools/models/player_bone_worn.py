"""Bone and grave linen ("the grave keeper"), look 6 of the worn gear: all seven pieces on the middle man and the middle woman.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --geometry --background --factory-startup --python tools/models/player_bone_worn.py --
    B first <work folder> <Sex>          coat, spine, ribs, lacing, trousers and their wound linen, and the grounds the linen falls on: first_<Sex>.npz
    B fall <work folder> <Sex> left|right|strips       lets linen fall on them: fall_<Sex>_<what>.npz
    B rest <work folder> <Sex>           everything else, and all parts together: worn_<Sex>.npz, which `player_bone_grey.py` photographs

Runs inside Blender. Lengths are centimetres, front -Y, left +X. THE SEVEN PIECES: HEAD (Diadem: a leather band with ten bone points of very unequal
height, bound on with old silver wire), SHOULDERS (Shawl: dark leather, three layers of torn linen a side, a roll of linen round the neck closed
by a bone pin, a fan of four ribs a side, a string of eight old teeth on the breast), CHEST (Bonecoat: `player_bone_cloth.Coat` with the spine and seven pairs of ribs, three of which come round the flanks
before), HANDS (Bindings: linen wound from below the elbow to the middle of the fingers, the hand's long bones laced on its back), BELT (Cord:
plaited, three times round, a jawbone as clasp, two ends to mid-thigh), PANTS (Wrappings: close trousers, linen wound round thigh and knee, five
doubled strips at the sides and behind) and BOOTS (Footwraps: wound linen over a leather sole, two flat bones tied on each shin).

LEFT AND RIGHT ARE NEVER MIRRORED IN DETAIL: other seeds, other tears, other heights of the winding.
"""

from __future__ import annotations

import pathlib
import sys
import time

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import player_bone as bones  # noqa: E402
import player_bone_cloth as bc  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_clothes_laid as cl  # noqa: E402
import player_mail_laid as ml  # noqa: E402
import player_shell as ps  # noqa: E402
import player_shell_worn as sw  # noqa: E402
from player_bone import SINEW, UP, WIRE, Block, Ground, Way, bump, calm, capsule, eased, joined_softly, quiet, sinew, taut, tree_of, unit  # noqa: E402

try:
    from mathutils import Vector
except ImportError:
    Vector = None

BODIES = "C:/cl1_shots/linen_work"
TROUSERS = "C:/gl2_shots/w2/leather_{}_Middle_s5.npz"
IRON = "C:/gw1_shots/out/iron/SKM_Iron_Chest_{}.fbx"
SLOTS = ("HEAD", "SHOULDERS", "CHEST", "HANDS", "BELT", "PANTS", "BOOTS")
BOOT_TOP = 39.0
#: the linen wound round a leg, heights from the lowest to the highest place: one band over the left knee, none on the right
LEG_WINDS = {1: ((54.5, 65.5),), -1: ()}
#: and round the shins, from the ankle to under the knee, with the dark shaft seen between
SHIN_WINDS = {1: ((8.5, 17.5), (19.6, 30.5), (32.6, 38.0)), -1: ((8.2, 13.6), (16.4, 26.0), (28.0, 36.5))}


def joined(parts):
    return cl.joined(parts)


def grid_of(part, rows, columns):
    return np.asarray(part["points"]).reshape(rows, columns, 3)


def wound(p, turns, middle, seed, lift=0.22, ends=True):
    """A net of points pushed out as if one long strip of linen were wound over it: `turns` counts the strip's rounds at each place, `middle` is
    what the limb is round. Every round laps over the last with an uneven edge; creases run slantwise; `ends`: it lies down at both ends."""
    v = np.cumsum(np.linalg.norm(np.diff(p, axis=0, prepend=p[:1]), axis=2), 0)
    round_ = np.linspace(0, 2 * np.pi, p.shape[1])[None] + 0 * v
    wide = float(np.linalg.norm(np.diff(p, axis=1), axis=2).sum(1).mean()) / (2 * np.pi)
    slow = lambda x, far, n: bones.quiet3(np.stack([x, np.cos(round_) * wide / far, np.sin(round_) * wide / far], 2), seed + n)  # noqa: E731   the same where the net closes
    turns = turns + 0.10 * slow(v / 2.3, 3.0, 0) + 0.02 * slow(v / 0.4, 0.5, 5)
    at, own = turns % 1.0, slow(v / 2.6, 9.0, 6)
    up = lift * (0.45 + 0.22 * own) + 0.55 * lift * eased(at, 0.0, 0.07) * (1 - 0.8 * at) + 0.10 * lift * bump(at - 0.10, 0.03)
    slant = v + 0.5 * np.sin(round_ + own)
    up += 0.060 * bc.ridges(slow(slant / 0.9, 4.0, 1)) + 0.035 * bc.ridges(slow(slant / 0.5, 2.0, 2)) + 0.05 * slow(v / 2.0, 2.5, 3)
    if ends:
        k = np.linspace(0, 1, len(p))[:, None]
        far = v[-1].mean()
        up = up * eased(k * far, 0, 0.25) * eased((1 - k) * far, 0, 0.25) - 0.25 * (1 - eased(k * far, 0, 0.2) * eased((1 - k) * far, 0, 0.2))
    return p + unit(p - middle) * up[..., None]


def finer_grid(p, rows, columns, closed=False):
    """A grid of points read between its places, smoothly; a closed one goes round."""
    if closed:
        p = np.concatenate([p, p[:, :1]], 1)
    i, j = np.meshgrid(np.linspace(0, len(p) - 1, rows), np.linspace(0, p.shape[1] - 1, columns), indexing="ij")
    return ps.cubic(p, i, j)


def net(kit, name, kind, p, middle, side=1):
    """A grid of points that looks away from `middle`, as a part."""
    q = p.reshape(-1, 3)
    kit.add(name, kind, q, ml.outward(q, ps.Shell.quads(*p.shape[:2]), (p - middle).reshape(-1, 3)), side=side)


def bone_at(kit, name, way, made, seed):
    """A carved straight bone laid along a way. Answers its tree."""
    p, faces, marks = made[:3]
    q = way.bent(p)
    kit.add(name, "bone", q, faces, marks, p + (13.7 * seed % 89, 0, 0), closed=True)
    return tree_of(q, faces)


def long_bone(long, thick, seed, step=0.036):
    """A hand's or a foot's long bone, carved straight: a slim shaft, a squarish foot, a round head of two smooth knobs."""
    b = Block((-0.5, -thick * 1.1, -thick * 1.0), (long + 0.5, thick * 1.1, thick * 1.0), step)
    p = b.places().astype(np.float32)
    r = 0.5 * thick
    d = capsule(p, (0.2, 0, 0), (long * 0.5, 0, 0.10 * r), r * 0.98, r * 0.60)
    d = joined_softly(d, capsule(p, (long * 0.5, 0, 0.10 * r), (long - 0.2, 0, 0), r * 0.60, r * 0.92), 0.12)
    d = joined_softly(d, capsule(p, (0.1, -0.35 * r, 0), (0.1, 0.35 * r, 0), r, r), 0.15)
    for way in (-1, 1):
        d = joined_softly(d, capsule(p, (long - 0.25 * r, way * 0.42 * r, 0), (long, way * 0.42 * r, -0.1 * r), 0.78 * r, 0.74 * r), 0.10)
    b.d = d.astype(np.float32)
    b.deeper(0.012 * bones.quiet3(p / 0.9, seed))
    rng = np.random.default_rng(seed)
    near = np.exp(-(np.minimum(p[..., 0], long - p[..., 0]) / 0.35) ** 2)
    b.bored(b.skin_near(near**2, 50, rng), 0.018 + 0.022 * rng.uniform(0, 1, 50) ** 2)
    q, faces = b.mesh()
    return q, faces, {"cavity": np.clip(b.read(b.cavity, q) / 0.14, 0, 1), "end": np.clip(b.read(near, q), 0, 1), "raw": np.zeros(len(q))}


def jaw(seed=71, step=0.045):
    """Half a wolf's lower jaw with its teeth, the clasp of the cord: x along it from the front, y up, z outward; flat, 11 cm long."""
    b = Block((-1.9, -1.7, -0.75), (11.0, 5.3, 0.85), step)
    p = b.places().astype(np.float32)
    flat = (1.0, 1.0, 1.55)
    bar = lambda a, c, ra, rc: capsule(p, (*a, 0), (*c, 0), ra, rc, flat)  # noqa: E731
    d = bar((-0.3, 0.25), (3.0, -0.10), 0.72, 0.86)
    d = joined_softly(d, bar((3.0, -0.10), (7.4, 0.15), 0.86, 1.02), 0.3)
    d = joined_softly(d, bar((7.4, 0.25), (9.0, 1.9), 1.02, 0.85), 0.4)
    d = joined_softly(d, bar((8.7, 1.4), (9.35, 4.1), 0.80, 0.42), 0.4)                                                         # the blade the muscle pulled at
    d = joined_softly(d, bar((9.0, 1.3), (10.1, 1.75), 0.50, 0.44), 0.3)
    d = joined_softly(d, bar((8.2, -0.1), (9.9, -0.65), 0.50, 0.30), 0.3)
    d = joined_softly(d, bar((-0.3, 0.35), (-1.0, 0.75), 0.66, 0.50), 0.3)
    d = bones.cut_softly(d, 0.95 - np.sqrt((p[..., 0] - 8.75) ** 2 + 0.6 * (p[..., 1] - 1.75) ** 2 + (2.6 * (p[..., 2] - 0.72)) ** 2), 0.25)          # the hollow on its outer side
    tooth = lambda a, c, ra, rc: capsule(p, (*a, 0), (*c, 0), ra, rc, (1, 1, 1.35))  # noqa: E731
    teeth = np.minimum(tooth((-0.85, 0.9), (-0.95, 1.75), 0.34, 0.26), tooth((-0.95, 1.75), (-0.55, 2.75), 0.26, 0.07))                       # the fang
    for x, high, wide in ((1.05, 0.55, 0.24), (2.15, 0.75, 0.30), (3.40, 0.85, 0.34), (4.75, 1.15, 0.42), (6.25, 0.65, 0.40)):
        foot = 0.72 + 0.02 * x
        for dx, tall, r in ((0.0, high, 1.0), (-0.38 * wide / 0.3, 0.45 * high, 0.8), (0.42 * wide / 0.3, 0.55 * high, 0.85)):
            teeth = np.minimum(teeth, tooth((x + dx, foot - 0.1), (x + dx - 0.05, foot + tall), wide * r, 0.07))
    teeth = np.where(np.abs(p[..., 0] - 5.7) < 0.10, np.maximum(teeth, 0.02), teeth)
    d = joined_softly(d, teeth, 0.05)
    b.d = d.astype(np.float32)
    rng = np.random.default_rng(seed)
    body = (p[..., 1] < 0.8).astype(np.float32)
    b.deeper((0.02 * bones.quiet3(p / 1.4, seed) * body).astype(np.float32))
    b.bored(np.array([(1.5, 0.05, 0.50), (3.1, -0.05, 0.55)]), 0.13)                                                          # where the nerves came out
    near = np.exp(-(np.minimum(np.hypot(p[..., 0] - 10.1, p[..., 1] - 1.75), np.hypot(p[..., 0] + 1.2, p[..., 1] - 0.5)) / 0.7) ** 2)
    b.bored(b.skin_near(near + 0.01 * body, 200, rng), 0.022 + 0.03 * rng.uniform(0, 1, 200) ** 2)
    q, faces = b.mesh()
    return q, faces, {"cavity": np.clip(b.read(b.cavity, q) / 0.14, 0, 1), "end": np.clip(b.read(near, q), 0, 1), "raw": np.zeros(len(q))}


def plait(line, out, size, seed, slow=1.0):
    """Three twisted strands plaited flat along a line; `out`: what it lies on is away from that."""
    line = np.asarray(line, float)
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))])
    at = np.linspace(0, run[-1], int(run[-1] / 0.11))
    line, out = (np.stack([np.interp(at, run, v[:, k]) for k in range(3)], 1) for v in (line, np.broadcast_to(out, line.shape)))
    along = unit(np.gradient(line, axis=0))
    out = unit(out - along * (out * along).sum(1, keepdims=True))
    beside, made = np.cross(along, out), []
    for k in range(3):
        a = 2 * np.pi * (at / (3.6 * size) * slow + k / 3) + 0.25 * quiet(at / 4, k, seed)
        strand = line + beside * (0.62 * size * np.sin(a))[:, None] + out * (0.30 * size * np.sin(2 * a))[:, None]
        made.append(cl.rope(strand, 0.46 * size * (1 + 0.06 * quiet(at / 2, k, seed + 1)), 12, twist=2 * np.pi / (1.6 * size), strands=3, deep=0.16, start=k))
    return joined(made)


def lace(ground, a, b, out, seed, radius=SINEW, strands=2, ends=(None, None)):
    """Sinew drawn tight from `a` to `b` over whatever lies between, `strands` side by side."""
    way, made = unit(np.cross(unit(np.subtract(b, a)), out)), []
    for k in range(strands):
        off = way * (k - (strands - 1) / 2) * 2.1 * radius
        made.append(sinew(taut(ground, np.add(a, off), np.add(b, off), out, radius, count=60, ends=ends), radius, seed + k))
    return made


# ---------------------------------------------------------------- CHEST


def lacing(kit, coat):
    """The lacing of the open front."""
    kit.slot, plan = "CHEST", coat.plan
    ground, front = Ground(coat.tree, tree_of(*coat.placket)), np.array((0.0, -1.0, 0.0))
    zs, made = np.arange(146.5, plan["open"] + 0.5, -2.7), []
    place = lambda side, z: np.array((side * (float(coat.half_open(z)) + 0.55), float(coat.middle(z)) - 12.0, z))  # noqa: E731
    holes = []
    for k, z in enumerate(zs):
        holes += [place(1, z), place(-1, z)]
        if k:
            for side in (1, -1) if k % 2 else (-1, 1):
                line = taut(ground_from(ground, front), place(side, zs[k - 1]), place(-side, z), front, 0.11 * (1.0 if side == (1 if k % 2 else -1) else 2.6), count=40)
                made.append(cl.rope(line, 0.11, 8))
    line = taut(ground_from(ground, front), place(1, zs[0]), place(-1, zs[0]), front, 0.11, count=40)
    made.append(cl.rope(line, 0.11, 8))
    for side in (1, -1):                            # the two ends hang from the lowest pair of holes
        s = np.linspace(0, 1, 40)
        foot = place(side, zs[-1])
        line = foot + np.outer(s, (side * 0.4, 0, -6.5 - side)) + np.outer(np.sin(3 * s), (side * 0.3, 0, 0))
        line[:, 1] -= np.array([ground_from(ground, front).height(q, front) for q in line]) + 0.13
        made.append(cl.rope(calm(line, 3), 0.11, 8))
    kit.add("lacing", "strap", *joined(made))
    kit.holes += [(q + front * ground_from(ground, front).height(q, front), front) for q in holes]


class ground_from:
    """A ground asked from far off: what lies on a breast that stands out."""

    def __init__(self, ground, out):
        self.trees = ground.trees

    def height(self, at, out, above=14.0, below=14.0):
        return Ground(*self.trees).height(at, out, above, below)


# ---------------------------------------------------------------- SHOULDERS


def loose(kit, name, ground, c, w, long, broad, seed, kind="linen", lift=0.30, least=3.0, tucked=0.0):
    """A torn strip that hangs down `long` cm from the place `c` (on the axis of what it hangs on) on the side `w`, lying on `ground`; its upper edge begins `tucked` cm further in."""
    rows, columns = int(long / 0.11), int(broad / 0.11)
    v, u = np.meshgrid(np.linspace(0, long, rows), np.linspace(0, broad, columns), indexing="ij")
    beside = np.cross(UP, w)
    at = c + beside * (u - broad / 2)[..., None] * (0.72 + 0.28 * eased(v, 0, 5))[..., None] - UP * v[..., None]
    coarse = at[:: max(rows // 30, 1), :: max(columns // 8, 1)]
    far = np.array([[ground.height(q + w * 9, w, 14, 22) + 9 for q in row] for row in coarse])
    far = np.maximum.accumulate(np.where(np.isfinite(far) & (far > least), far, least), 0) * 0.75 + 0.25 * np.maximum(far, least)        # it hangs: it follows hollows little
    i, j = np.linspace(0, far.shape[0] - 1, rows), np.linspace(0, far.shape[1] - 1, columns)
    far = np.array([np.interp(j, np.arange(far.shape[1]), row) for row in np.array([np.interp(i, np.arange(far.shape[0]), col) for col in far.T]).T])
    far = np.array([calm(col, 12) for col in far.T]).T
    fold = 0.34 * np.sin(2 * np.pi * u / (0.62 * broad) + 0.9 * quiet(v / 6, 0, seed + 3) + seed) * eased(v, 0.3, 3) + 0.25 * quiet(v / 3.0, u / 2.0, seed + 4)
    p = at + w * (far + lift + np.maximum(fold, -0.15) + 0.03 * v - tucked * (1 - eased(v, 0, 4.0)))[..., None]
    bc.fine_linen(kit, name, p.reshape(-1, 3), ps.Shell.quads(rows, columns), np.stack([u, v], 2).reshape(-1, 2), lambda a, b: bc.torn_strip(a, b, long, broad, seed, 1.0), seed + 400, long, levels=0)
    if kind != "linen":
        kit.parts[name]["kind"] = kind


def hanging(kit, body, ground):
    """What closes the shawl where its halves part: a torn flap under both at the nape and, on the man, two more strips over the outer shoulder."""
    neck = np.array((0.0, bc.NECK[1], float(ground.ring(180)[2]) + (1.2 if body.sex == "Man" else 0.2)))
    ground = Ground(ground.tree)
    loose(kit, "nape", ground, neck, np.array((0.0, 1.0, 0.0)), 14.0, 11.5, 991, least=6.0, **(dict(lift=1.0, tucked=6.0) if body.sex == "Man" else dict(lift=0.15)))
    if body.sex == "Man":
        for side in (1, -1):
            for k, (y, long) in enumerate(((-4.4, 15.0), (2.6, 18.0))):
                joint = body.at["upperarm_l"] * (side, 1, 1)
                w = unit(np.array((side * 1.0, 0.10 * y, 0.0)))
                loose(kit, f"outer_{k}_{side}", ground, joint + (side * 1.0, y, 6.5), w, long, 5.2, 1005 + 9 * k + (0 if side > 0 else 40), least=0.0)


#: THE STRING OF OLD TEETH on the breast: place along it (-1 to 1), length, width, thickness, lean to the side (degrees), tip
TEETH = ((-0.86, 3.1, 0.95, 0.60, 15, "round"), (-0.60, 4.6, 1.15, 0.80, 5, "point"), (-0.37, 3.3, 0.85, 0.62, 12, "point"), (-0.10, 5.7, 1.30, 0.88, 2, "point"),
         (0.15, 3.0, 1.05, 0.58, -9, "broken"), (0.35, 4.9, 1.10, 0.78, -2, "point"), (0.62, 3.6, 0.90, 0.66, -14, "point"), (0.84, 3.0, 0.80, 0.60, -7, "round"))


def teeth(kit, body, seed=3900):
    """Eight uneven teeth and small bones on a string that hangs in a shallow arc from under the clasp: each is stiff, hangs by its bound root and lies on the leather."""
    kit.slot, front = "SHOULDERS", np.array((0.0, -1.0, 0.0))
    over = [kit.parts[k] for k in ("coat", "lacing", "placket", "roll") if k in kit.parts] + [v for k, v in kit.parts.items() if k.startswith("linen_") and not k.endswith("_threads")]
    ground = ground_from(Ground(*[tree_of(v["points"], v["faces"]) for v in over]), front)
    far = lambda q: ground.height(np.array((q[0], -12.0, q[2])), front)  # noqa: E731   how far before y = -12 the ground stands
    u = np.linspace(-1.16, 1.16, 90)
    line = np.column_stack([7.0 * u, 0 * u, 147.0 + 3.6 * u**2 + 0.25 * np.sin(3 * u + 1)])
    high = np.array([far(q) for q in line])
    high = np.maximum(calm(high, 25), calm(high, 2))
    line[:, 1] = -12.0 - high - 0.16 + 0.9 * eased(np.abs(u), 1.0, 1.16)                 # its two ends go in under the roll
    kit.add("teeth_cord", "sinew", *sinew(line, 0.115, seed))
    strings = []
    for k, (at, long, wide, thick, lean, tip) in enumerate(TEETH):
        own, root = seed + 31 * k, np.array([np.interp(at, u, line[:, c]) for c in range(3)])
        down = unit(np.array((np.sin(np.radians(lean)), 0.0, -np.cos(np.radians(lean)))))
        s = np.linspace(0, long, 40)
        beside = np.cross(front, down)
        bow = (0.10 if tip == "point" else 0.03) * (1 if k % 2 else -1)
        place = root - down * 0.55 + np.outer(s, down) + np.outer(bow * s**2 / 3, beside)
        h = np.array([far(q) for q in place]) + 0.52 * thick
        slope = np.clip((h[24:].max() - h[:12].max()) / (0.62 * long), -0.35, 0.9)          # stiff: one straight line over everything that lies under it
        place[:, 1] = -12.0 - (slope * s + (h - slope * s).max())
        made = bones.rib(long, wide, thick, own, (), tip, taper=0.30, head=0.20, step=0.034, cracks=int(k % 3 == 1))
        tree = bone_at(kit, f"tooth_{k}", Way(place, np.tile(front, (40, 1))).turned(10 * np.sin(5.0 * k)), made, own)
        bound = Ground(tree)
        for step in (-0.17, 0.0, 0.17):
            mid = np.array([np.interp(0.72 + step, s, place[:, c]) for c in range(3)])
            strings.append(sinew(taut(bound, mid + beside * 0.60 * wide, mid - beside * 0.60 * wide, front, 0.075, count=40, ends=(-0.3, -0.3)), 0.075, own + 3))
        strings.append(bones.knot(np.array([np.interp(0.62, s, place[:, c]) for c in range(3)]) + front * 0.5 * thick, front, beside, 0.24, 0.07, own + 5))
    kit.add("teeth_string", "sinew", *joined(strings))


def shawl(kit, body, ground, falls):
    kit.slot = "SHOULDERS"
    bc.under_leather(kit, body, ground)
    trees = []
    for side, name in ((1, "left"), (-1, "right")):
        told, table = falls[name], bc.layers(side, body.sex)
        for k in range(3):
            trees.append(bc.fine_linen(kit, f"linen_{k}_{name}", told[f"points_{k}"], told[f"faces_{k}"], told[f"flat_{k}"],
                                       lambda u, v, k=k, table=table, side=side: bones.torn(u, v, k, 500 if side > 0 else 540, 1.0, table), 940 + 7 * k + (0 if side > 0 else 300), table[k][0]))
    everything = Ground(ground.tree, *trees)
    for side in (1, -1):
        bones.fan(kit, body, everything, side)
    hanging(kit, body, ground)
    # the roll round the neck: twisted linen, thicker at the nape, its two ends crossed before the throat and held by a bone pin
    turn = np.linspace(-19, 377, 460)
    line = np.array([ground.ring(a) for a in turn])
    line = bc.evened(line, 30, False)
    t = np.linspace(0, 1, len(turn))
    lapped, first = eased(turn, 332, 356), 1 - eased(turn, -19, 6)
    line[:, 2] += 0.5 * lapped - 2.4 * eased(turn, 356, 377) - 2.2 * first
    line += (line - np.array((0, bc.NECK[1], 0))) * (1, 1, 0) * (0.15 * lapped - 0.02 * first)[:, None]
    nape = np.sin(np.pi * np.clip(t, 0, 1))
    line = line[:, [0, 1, 2]]
    along = unit(np.gradient(line, axis=0))
    out = unit(line - np.array((0, bc.NECK[1], 0)) * 1.0 - UP * line[:, 2:3] + UP * 0.9)
    out = unit(out - along * (out * along).sum(1, keepdims=True))
    beside = np.cross(along, out)
    a = np.linspace(0, 2 * np.pi, 97)
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))])[:, None]
    fat = (0.95 + 0.50 * nape ** 0.6 + 0.45 * nape ** 6)[:, None] * (1 + 0.10 * quiet(run / 5, 0, 731)) * np.sqrt(np.clip(np.minimum(t, 1 - t) / 0.02, 0.02, 1))[:, None]
    fold = bc.ridges(quiet(run / 9.0, (a[None] * 5 + run * 0.55) / 2.2, 733), 1.8) - 0.4 + 0.45 * bc.ridges(quiet(run / 5.0, (a[None] * 5 + run * 0.55) / 1.0, 734), 2.0)
    fold[:, -1] = fold[:, 0]
    blend = eased(a, 2 * np.pi - 0.7, 2 * np.pi)[None]
    fold = fold * (1 - blend) + fold[:, :1] * blend
    r = fat * (1 + 0.20 * fold)
    p = line[:, None] + out[:, None] * (0.82 * np.cos(a)[None] * r)[..., None] + beside[:, None] * (1.12 * np.sin(a)[None] * r)[..., None]
    net(kit, "roll", "linen", p, line[:, None])
    tree = tree_of(p.reshape(-1, 3), ps.Shell.quads(*p.shape[:2]))
    at = ground.ring(0, 0.2)
    front = unit(np.array((0.1, -1.0, 0.42)))
    s = np.linspace(-4.6, 4.9, 40)
    way = unit(np.array((0.80, 0.0, 0.60)))
    place = at + np.outer(s, way)
    far = Ground(tree, ground.tree)
    high = np.array([far.height(q, front, 9, 9) for q in place])
    place = place + np.outer(calm(np.maximum(high, high.max() - 0.9), 20) + 0.30 - 0.5 * eased(np.abs(s), 1.5, 4.5), front)
    pin = bone_at(kit, "pin", Way(place, np.tile(front, (40, 1))), long_bone(float(np.linalg.norm(np.diff(place, axis=0), axis=1).sum()), 0.95, 741), 41)
    both, made = Ground(tree, pin, ground.tree), []
    middle, across = place[20], unit(np.cross(front, way))
    for k, tilt in enumerate((-0.45, 0.45)):
        d = unit(across + way * tilt)
        made += lace(both, middle + d * 1.9 - front * 0.3, middle - d * 1.9 - front * 0.3, front, 745 + k, strands=3)
    made.append(bones.knot(middle + front * 0.55, front, across, 0.34, SINEW, 747))
    for k, x in enumerate((-0.35, 0.5)):
        made.append(bones.tail(both, middle + front * 0.3, across * -1.0 + way * x, front, 2.6 + k, SINEW, 748 + k))
    kit.add("pin_ties", "sinew", *joined(made))
    teeth(kit, body)


# ---------------------------------------------------------------- HEAD


#: THE POINTS OF THE DIADEM: degrees from the front over the left side, height over the band, width, lean outward and to the side (degrees), tip
POINTS = ((-7, 9.0, 1.8, 11, -4, "point"), (15, 4.6, 1.35, 17, 9, "point"), (40, 7.6, 1.6, 13, 3, "point"), (64, 4.0, 1.4, 21, 12, "broken"), (108, 6.2, 1.5, 15, -6, "point"),
          (146, 4.2, 1.35, 17, 5, "point"), (-166, 8.3, 1.65, 12, 6, "point"), (-128, 4.4, 1.3, 18, -9, "point"), (-84, 6.6, 1.55, 14, 4, "point"), (-47, 5.2, 1.4, 18, -10, "point"))


def diadem(kit, body, seed=2500):
    """The band lies 0.3 cm off the forehead and 0.9 cm off the skull at the sides and behind, where hair lies under it."""
    kit.slot = "HEAD"
    n = body.of_body
    head = tree_of(body.corners, body.faces[(body.faces >= n).all(1)])
    axis = np.array((0.0, 0.9))
    zs, turns = np.arange(164.0, 180.0, 0.5), np.radians(np.arange(-180, 181, 3.0))
    r = np.full((len(zs), len(turns)), np.nan)
    for i, z in enumerate(zs):
        for j, a in enumerate(turns):
            way = Vector((np.sin(a), -np.cos(a), 0))
            hit = head.ray_cast(Vector((*axis, z)) + way * 20, -way, 20)
            if hit[0] is not None:
                r[i, j] = 20 - hit[3]
    r = ps.filled(r)
    line = lambda a: 171.9 + 1.1 * np.cos(a) + 0.15 * np.sin(2 * a + 1)  # noqa: E731
    a = np.linspace(-np.pi, np.pi, 481)
    half = 1.05
    high = np.linspace(-half, half, 21)
    z = line(a)[None] + high[:, None]
    i, j = (z - zs[0]) / 0.5, np.broadcast_to((a + np.pi) / np.radians(3), z.shape)
    far = ps.stiff(ps.cubic(ps.calmed(r, 2)[:, :, None], i, j)[..., 0], 10, True)
    far = far + 0.30 + 0.60 * eased(np.abs(a), np.radians(28), np.radians(70))[None]
    at = lambda f: np.stack([axis[0] + np.sin(a) * f, axis[1] - np.cos(a) * f, z], 2)  # noqa: E731
    thick = 0.24 * np.clip(1 - np.abs(high / half) ** 6, 0, 1)[:, None] ** 0.5 + 0.02
    worn = 0.05 * quiet(a * 3, z * 0.8, seed)[...] + 0.02 * quiet(a * 14, z * 2, seed + 1) - 0.05 * bump(np.abs(high)[:, None] - 0.78, 0.07)
    outer, inner = at(far + thick + worn), at(far)
    p = np.concatenate([inner[::-1], outer])
    p[:, -1] = p[:, 0]
    net(kit, "band", "leather", np.concatenate([p, p[:1]]), np.concatenate([at(far + 0.5 * thick)[::-1], at(far + 0.5 * thick), at(far + 0.5 * thick)[-1:]]))
    band = tree_of(outer.reshape(-1, 3), ps.Shell.quads(*outer.shape[:2]))
    made = []
    place = lambda deg, up: np.array([np.interp(np.radians(deg), a, outer[10, :, c]) for c in range(3)]) + UP * up  # noqa: E731
    for k in range(64):                             # a thong sewn along the upper edge
        deg = -180 + 360 * (k + 0.5) / 64
        q, out = place(deg, 0.72), np.array((np.sin(np.radians(deg)), -np.cos(np.radians(deg)), 0))
        beside = np.cross(out, UP)
        made.append(ml.rod(q + np.linspace(-1, 1, 5)[:, None] * (beside * 0.28 + UP * 0.10) + out * (0.05 - 0.07 * np.linspace(-1, 1, 5)[:, None] ** 4), 0.05, sides=6))
    kit.add("band_thread", "thread", *joined(made))
    for k, (deg, tall, wide, lean, tilt, tip) in enumerate(POINTS):
        own = seed + 50 * k
        rng = np.random.default_rng(own)
        b = np.radians(deg)
        out = np.array((np.sin(b), -np.cos(b), 0.0))
        beside = np.cross(UP, out)
        foot = place(deg, -0.95)
        long = tall + 2.0
        s = np.linspace(0, long, 40)
        la, ti = np.radians(lean), np.radians(tilt)
        lifted = np.maximum(s - 1.9, 0)
        place_ = foot + np.outer(s, UP) + np.outer(0.42 + np.tan(la) * (0.25 * np.minimum(s, 1.9) + lifted) - 0.5 * np.tan(la) * lifted**2 / long, out) + np.outer(np.tan(ti) * s + 0.012 * rng.choice((-1, 1)) * s**2, beside)
        made_ = bones.rib(float(np.linalg.norm(np.diff(place_, axis=0), axis=1).sum()), wide, 0.66 * rng.uniform(0.9, 1.1), own, (), tip, taper=0.34, head=0.18, step=0.036, cracks=int(k % 3 == 0))
        tree = bone_at(kit, f"point_{k}", Way(place_, np.tile(out, (40, 1))).turned(rng.uniform(-12, 12)), made_, own)
        both, wires = Ground(band, tree), []                                   # old silver wire: two crossings and three rounds under them, over the band's edge behind
        for way in (1, -1):
            for step in (-0.11, 0.0, 0.11):
                e = beside * way * (0.62 * wide) + UP * 0.62
                shift = UP * step
                mid = foot + UP * 0.95
                wires.append(cl.rope(taut(both, mid + e + shift, mid - e + shift, out, WIRE * (1 if way > 0 else 3.0), count=50), WIRE, 8))
        for step in (-0.66, -0.55, -0.44):
            mid = foot + UP * (0.95 + step)
            wires.append(cl.rope(taut(both, mid + beside * 0.68 * wide, mid - beside * 0.68 * wide, out, WIRE, count=50), WIRE, 8))
        end = foot + UP * 1.5 + beside * 0.55 * wide + out * 0.25
        u = np.linspace(0, 1, 24)[:, None]
        wires.append(cl.rope(end + u * (beside * 0.35 + UP * 0.45 + out * 0.25) + np.sin(u * 2.6) * out * 0.12, WIRE * 1.5, 10, twist=2 * np.pi / 0.4, strands=2, deep=0.28))
        kit.add(f"point_wire_{k}", "silver", *joined(wires))


# ---------------------------------------------------------------- HANDS


def bindings(kit, body, m, side, own):
    kit.slot, tail, flip = "HANDS", "_l" if side > 0 else "_r", np.array([side, 1, 1])
    made = ml.Kit()
    ml.glove(made, body, side, tail)
    palm = grid_of(made.parts[f"glove{side}"], 24, 48)
    p = finer_grid(palm, 150, 190, True)
    middle = np.broadcast_to(p.mean(1, keepdims=True), p.shape)
    down = np.linspace(0, 1, 150)[:, None]
    far = np.linalg.norm(palm[-1].mean(0) - palm[0].mean(0))
    turns = down * far / 2.1 + np.linspace(0, 1, 190)[None] * side + 0.20 * np.sin(np.linspace(0, 2 * np.pi, 190))[None] + 0.5
    q = wound(p, turns, middle, 1201 + own, 0.24)
    net(kit, f"palm_{side}", "linen", q, middle)
    palm_tree = tree_of(q.reshape(-1, 3), ps.Shell.quads(*q.shape[:2]))
    for n, name in enumerate(("thumb", "index", "middle", "ring", "pinky")):
        g = grid_of(made.parts[f"{name}{side}"], 23, 16)
        last = int(round(20 * (0.62, 0.60, 0.66, 0.52, 0.58)[n] * (1 if side > 0 else (0.94, 1.08, 0.86, 1.12, 0.95)[n])))
        p = finer_grid(g[: last + 1], 90, 64, True)
        middle = np.broadcast_to(p.mean(1, keepdims=True), p.shape)
        far = np.linalg.norm(g[last].mean(0) - g[0].mean(0))
        q = wound(p - unit(p - middle) * 0.12, np.linspace(0, far / 1.15, 90)[:, None] + np.linspace(0, 1, 64)[None], middle, 1210 + n + own, 0.15)
        net(kit, f"{name}_{side}", "linen", q, middle)
    # the forearm
    elbow = m.at["lowerarm_l"]
    along = np.array([0, *np.cumsum(np.linalg.norm(np.diff(m.path, axis=0), axis=1))])
    first, last = along[np.argmin(np.linalg.norm(m.path - elbow, axis=1))] + (4.0 if side > 0 else 5.5), len(m.path) - 1.6
    i, j = np.meshgrid(np.linspace(first, last, 300), np.linspace(0, len(m.rounds) - 1, 220), indexing="ij")
    r = ps.calmed(m.sleeve, 2, True) + 0.72
    a = np.radians(j * 4.0 - 180)
    p = ps.cubic(m.arm_points(r), i, j)
    middle = ps.cubic(np.repeat(m.path[:, None], 2, 1), i, 0 * j)
    turns = (i - first) / 2.5 + a / (2 * np.pi) + 0.10 * np.sin(2 * a + 0.5 * i) + 0.25 * np.sin(0.45 * i + own)
    q = wound(p, turns, middle, 1230 + own, 0.26)
    net(kit, f"forearm_{side}", "linen", q, middle, side)
    arm_tree = tree_of(q.reshape(-1, 3) * flip, ps.Shell.quads(*q.shape[:2]))
    # the long bones of a hand on the back of the hand, and a narrow rib on the outside of the forearm
    out = ml.back_of_hand(body, side)
    wrist, ground, trees = body.at["hand" + tail], Ground(palm_tree, arm_tree), []
    for n, name in enumerate(("index", "middle", "ring", "pinky")):
        joint = body.at[f"{name}_01{tail}"]
        way = unit(joint - wrist)
        start = wrist + way * 1.3 + 0.18 * (joint - body.at[f"middle_01{tail}"])
        line = start + np.outer(np.linspace(0, np.linalg.norm(joint - start) + 0.2 - 0.25 * n % 0.4, 30), unit(joint - start))
        line = line + np.outer(calm([max(ground.height(q, out, 5, 5), -1) for q in line], 15) + 0.42, out)
        trees.append(bone_at(kit, f"hand_bone_{n}_{side}", Way(line, np.tile(out, (30, 1))), long_bone(float(np.linalg.norm(np.diff(line, axis=0), axis=1).sum()), (1.05, 1.1, 1.0, 0.9)[n], 1250 + n + own), 50 + n + own))
    both, made_ = Ground(palm_tree, arm_tree, *trees), []
    index, pinky, way = body.at[f"index_01{tail}"], body.at[f"pinky_01{tail}"], unit(body.at[f"middle_01{tail}"] - wrist)
    beside = unit(index - pinky)
    for k, share in enumerate((0.30, 0.80)):
        centre = wrist + (0.5 * (index + pinky) - wrist) * share + out * 0.5
        wide = (2.6, 4.0)[k]
        for tilt in (-0.22, 0.22):
            d = unit(beside + way * tilt)
            made_ += lace(both, centre + d * wide, centre - d * wide, out, 1260 + 3 * k + own, strands=2)
        at = centre + out * both.height(centre, out, 5, 5)
        made_.append(bones.knot(at + out * 0.12, out, beside, 0.27, SINEW, 1266 + k))
        made_.append(bones.tail(both, at, -beside * 0.6 + way, out, 1.5, SINEW, 1268 + k))
    kit.add(f"hand_laces_{side}", "sinew", *joined(made_))
    for k, share in enumerate((0.30, 0.72) if side > 0 else (0.38, 0.80)):                # two thin cords hold the forearm's winding
        s = first + share * (last - first)
        i = np.full(160, s) + 0.5 * np.sin(np.linspace(0, 2 * np.pi, 160) + k)
        ring = ps.cubic(m.arm_points(r + 0.36), i, np.linspace(0, len(m.rounds) - 1, 160))
        kit.add(f"arm_cord_{k}_{side}", "sinew", *joined([cl.rope((ring + (0.0, 0.0, 0.0) + m.along[int(s)] * step) * flip, 0.10, 10, twist=2 * np.pi / 0.9, strands=2, deep=0.2) for step in (-0.11, 0.11)]))


# ---------------------------------------------------------------- BELT


def cord(kit, body, m, coat, seed=2100):
    kit.slot = "BELT"
    z0 = coat.plan["belt"]
    mid = float(coat.middle(z0))
    a = np.linspace(-0.20, 6 * np.pi + 0.35, 900)                   # from the front (0) over the left side, three times round, rising from round to round
    row = a / (2 * np.pi)
    z = z0 - 1.95 + 1.80 * np.clip(row, 0, 3) * 0.98 - 0.9 * np.cos(a) + 0.22 * np.sin(a * 1.7 + 1) * np.sin(a * 0.5)
    way = np.stack([np.sin(a), -np.cos(a), 0 * a], 1)
    line = []
    for w, h in zip(way, z, strict=True):
        hit = coat.trunk_tree.ray_cast(Vector(np.array((0, mid, h)) + w * 40), Vector(-w), 40)
        line.append(np.array(hit[0]) if hit[0] is not None else (np.nan,) * 3)
    line = np.array(line)
    good = ~np.isnan(line[:, 0])
    line = np.stack([np.interp(a, a[good], line[good, k]) for k in range(3)], 1)
    r = np.hypot(line[:, 0], line[:, 1] - mid)
    r = np.maximum(calm(r, 60), r) + 0.48
    line = np.stack([np.sin(a) * r, mid - np.cos(a) * r, z], 1)
    p, faces = plait(line, way, 0.98, seed)
    kit.add("cord", "cord", p, faces)
    tree = tree_of(p, faces)
    # the jaw over its front, teeth up, a little askew
    s = np.linspace(-6.2, 6.4, 60)
    b = s / 15.0 - 0.02
    w = np.stack([np.sin(b), -np.cos(b), 0 * b], 1)
    both = Ground(tree, coat.trunk_tree)
    rough = np.stack([np.sin(b) * 15, mid - np.cos(b) * 15, z0 - 1.25 + 0.16 * s], 1)
    high = np.array([max(both.height(q, v, 9, 9), both.height(q + UP * 0.8, v, 9, 9)) for q, v in zip(rough, w, strict=True)])
    high = calm(np.interp(s, s[high > -8], high[high > -8]), 30)
    line = rough + w * (high + 0.50)[:, None]
    p, faces, marks = jaw()
    jaw_way = Way(line + unit(line[-1] - line[0]) * 0.0, w)
    shift = np.array((1.6, 0, 0))
    q = jaw_way.bent(p + shift)
    kit.add("jaw", "bone", q, faces, marks, p + (301.0, 0, 0), closed=True)
    jaw_tree, made = tree_of(q, faces), []
    both = Ground(tree, jaw_tree, coat.trunk_tree)
    for k, at in enumerate((1.5, 7.9)):                # bound on twice over all three rounds
        c, o = jaw_way.at(np.array([at + 0.5]))[0], jaw_way.at(np.array([at + 0.5]), "out")[0]
        u = jaw_way.at(np.array([at + 0.5]), "up")[0]
        x = np.cross(u, o)
        for tilt in (-0.28, 0.28):
            d = unit(u + x * tilt)
            made += lace(ground_from(both, o), c + d * 3.1, c - d * 2.4, o, 2110 + 5 * k, 0.095, 3, ends=(None, None))
        made.append(bones.knot(c + o * (ground_from(both, o).height(c, o) + 0.12), o, u, 0.36, 0.095, 2117 + k))
    kit.add("jaw_ties", "sinew", *joined(made))
    # the two ends: from under the jaw over the hip's front down to mid-thigh, each with a knot and a tassel of loose strands
    legs = Ground(tree, coat.trunk_tree, *coat.below)
    for k, (x, low, sway) in enumerate(((3.3, 68.5, 1.3), (5.0, 76.5, 0.4))):
        t = np.linspace(0, 1, 90)
        q = np.stack([x + sway * np.sin(1.9 * t) + 0.5 * k * t, np.full(90, mid - 12.0), z0 - 1.2 + (low - z0 + 1.2) * t], 1)
        o = unit(np.array((0.12, -1.0, 0.0)))
        h = np.array([legs_height(legs, v, o) for v in q])
        h = np.maximum(calm(h, 12), h)
        free = eased(t, 0.25, 1.0)
        h = np.maximum(h, h[:25].max() * (1 - free) + h * free - 1.2 * free)
        q = q + np.outer(calm(h, 10) + 0.55 + 0.25 * k, o)
        kit.add(f"cord_end_{k}", "cord", *plait(q, o, 0.80, seed + 10 + k))
        foot = q[-1]
        lump = cl.rope(bones_ring(foot, 0.55), 0.34, 12, twist=2 * np.pi / 1.3, strands=3, deep=0.18)
        rng, strands = np.random.default_rng(seed + 20 + k), [lump]
        for _ in range(46):
            u = np.linspace(0, 1, 9)[:, None]
            d = np.array([*rng.normal(0, 0.16, 2), -1.0])
            strands.append(cl.rope(foot + (*rng.normal(0, 0.16, 2), 0.1) + u * d * rng.uniform(3.0, 5.2) + np.sin(u * 5 + rng.uniform(0, 6)) * rng.normal(0, 0.12, 3), 0.055, 5))
        kit.add(f"cord_tassel_{k}", "cord", *joined(strands))


def legs_height(ground, at, out):
    return Ground(*ground.trees).height(at, out, 16.0, 16.0)


def bones_ring(at, radius):
    a = np.linspace(0, 4 * np.pi, 60)
    return at + np.stack([radius * np.cos(a), radius * np.sin(a), 0.35 * (a / (2 * np.pi) - 1)], 1)


# ---------------------------------------------------------------- PANTS, BOOTS


def leg_winding(kit, leg, side, own, k, low, high):
    r = ps.stiff(ps.calmed(leg.cloth, 3, True), 3, True) + 0.20
    rows = int((high - low) / 0.13)
    i, j = np.meshgrid(np.linspace(low - leg.zs[0], high - leg.zs[0], rows), np.linspace(0, len(leg.turns) - 1, 260), indexing="ij")
    a = np.radians(j * 5.0 - 180)
    i = i + 0.9 * np.cos(a + 0.6 * side) * np.linspace(-1, 1, rows)[:, None] * 0.6 + 0.35 * np.sin(2 * a + own)
    p = ps.cubic(leg.points(r), i, j)
    z = p[..., 2]
    middle = np.stack([np.interp(z, leg.zs, leg.middle[:, c]) for c in range(2)] + [z], 2)
    turns = (z - low) / 3.3 + a / (2 * np.pi) + 0.16 * np.sin(2 * a + 0.3 * z + own) + 0.3 * np.sin(0.33 * z + own) + 4
    q = wound(p, turns, middle, 1300 + 11 * k + own, 0.30)
    net(kit, f"winding_{k}_{side}", "linen", q, middle, side)
    return q


def boots(kit, body, leg, side, own):
    kit.slot, flip = "BOOTS", np.array([side, 1, 1])
    made = ml.shoe(body, 0.55)
    rows = made[1:-1]
    p = finer_grid(rows, 330, 220, True)
    middle = np.broadcast_to(p.mean(1, keepdims=True), p.shape)
    y, a, n = p[..., 1], np.linspace(0, 2 * np.pi, 220)[None], unit(p - middle)
    ball, over = y.min() + 9.0, eased(p[..., 2], 2.5, 5.0)           # soft leather folds across the ball and at the ankle's bend
    up = 0.20 * over * bump(y - ball, 2.6) * bc.ridges(quiet((y + 0.9 * np.cos(a + 0.5 * side)) / 1.1, np.sin(a) * 1.2 + own, 1401))
    up += 0.16 * over * bump(y - ball - 8.0, 3.0) * bc.ridges(quiet((y + 1.5 * np.cos(a)) / 1.3, np.sin(a) * 1.4 + own, 1402)) + 0.08 * quiet(y / 3.0, np.sin(a) * 2 + own, 1403) + 0.05 * quiet(y / 1.1, np.cos(a) * 4 + own, 1404)
    seam = np.abs(p[..., 0] - np.interp(y, [y.min(), y.max()], [p[20, :, 0].mean() + 0.6, p[-20, :, 0].mean()])) + 9 * (1 - over)
    q = p + n * (up + 0.07 * bump(seam - 0.35, 0.22) - 0.10 * bump(seam, 0.12))[..., None]
    q[..., 2] = np.maximum(q[..., 2], 0.9)
    q[:, -1] = q[:, 0]
    ends = [np.broadcast_to(v.mean(0), v.shape) for v in (q[:1, :-1], q[-1:, :-1])]
    q = np.concatenate([np.repeat(ends[0][:, :1], 220, 1), q, np.repeat(ends[1][:, :1], 220, 1)])
    middle = np.concatenate([middle[3:4], middle, middle[-4:-3]])
    net(kit, f"foot_{side}", "hide", q, middle, side)
    foot_tree = tree_of(q.reshape(-1, 3) * flip, ps.Shell.quads(*q.shape[:2]))
    low = made[made[..., 2] < 3.0]
    h = pb.hull(low[:, :2])
    h = np.vstack([np.linspace(h[i], h[(i + 1) % len(h)], 6, endpoint=False) for i in range(len(h))])
    h = bc.evened(h, 6)
    way = unit(h - h.mean(0))
    rings = np.stack([np.column_stack([h + way * w, np.full(len(h), z)]) for w, z in ((-0.6, 0.0), (0.10, 0.0), (0.32, 0.15), (0.42, 0.9), (0.46, 1.5), (0.36, 2.15), (0.18, 2.3), (0.02, 2.15), (-0.1, 1.2), (-0.7, 1.0))])
    upturned = eased(rings[..., 2], 1.0, 2.0)          # the sole is turned up round the foot, higher at heel and toe
    rings[..., 2] += upturned * (0.5 * np.abs(h[:, 1] - h[:, 1].mean()) / np.ptp(h[:, 1]) * 2 + 0.15 * quiet(np.arange(len(h)) / 9.0, 0, own + 9))
    kit.add(f"sole_{side}", "strap", *ml.sheet(rings, True), side=side)
    # the soft shaft up to under the knee, and linen wound over it in pieces with gaps between them
    r = ps.calmed(np.maximum(leg.skin, 0), 4, True) + 0.75
    r[:6] = np.minimum(r[:6], np.maximum(r[5], 0)[None] + 0.2)
    over = eased(leg.zs, BOOT_TOP - 13, BOOT_TOP - 7)[:, None]          # the trousers go into the shaft
    r = np.maximum(r, r + over * (ps.calmed(leg.cloth, 3, True) + 0.35 - r))
    top = BOOT_TOP + (0.0 if side > 0 else 1.6)

    def round_the_leg(low, high, out, count, tilt):
        i, j = np.meshgrid(np.linspace(low - leg.zs[0], high - leg.zs[0], count), np.linspace(0, len(leg.turns) - 1, 260), indexing="ij")
        a = np.radians(j * 5.0 - 180)
        p = ps.cubic(leg.points(r + out), np.maximum(i + tilt * np.sin(a + own + low) * eased(i, 4, 9), 0), j)
        z = p[..., 2]
        return p, a, z, np.stack([np.interp(z, leg.zs, leg.middle[:, c]) for c in range(2)] + [z], 2)

    p, a, z, middle = round_the_leg(leg.zs[0] + 0.5, top, 0.0, 200, 0.5)
    fold = 0.13 * bc.ridges(quiet((z + 0.8 * np.cos(a - 1)) / 1.9, np.sin(a) * 1.5 + own, 1411)) * (0.35 + bump(z - 11, 5)) + 0.05 * quiet(z / 1.5, np.cos(a) * 3 + own, 1412)
    edge = eased(top - z, 0, 0.5)
    q = p + unit(p - middle) * (fold * edge - 0.3 * (1 - edge))[..., None]
    q[:, -1] = q[:, 0]
    net(kit, f"shaft_{side}", "hide", q, middle, side)
    trees = [tree_of(q.reshape(-1, 3) * flip, ps.Shell.quads(*q.shape[:2]))]
    for k, (low_, high_) in enumerate(SHIN_WINDS[side]):
        p, a, z, middle = round_the_leg(low_, high_, 0.16, int((high_ - low_) / 0.13), 0.9)
        turns = (z - 5) / 3.0 + side * a / (2 * np.pi) + 0.22 * np.sin(2 * a + 0.35 * z + own) + 0.35 * np.sin(0.4 * z + own) + 4
        q = wound(p, turns, middle, 1420 + own + 7 * k, 0.34)
        net(kit, f"shin_{k}_{side}", "linen", q, middle, side)
        trees.append(tree_of(q.reshape(-1, 3) * flip, ps.Shell.quads(*q.shape[:2])))
    shin_tree = Ground(*trees)
    turn, z = (64, 29.0) if side > 0 else (-118, 34.5)                 # the winding's own end, come loose
    w = np.array((np.sin(np.radians(turn)), -np.cos(np.radians(turn)), 0))
    c = np.array([*(np.interp(z, leg.zs, leg.middle[:, k]) for k in range(2)), z])
    loose(kit, f"shin_end_{side}", shin_tree, c * flip, w * flip, 12.5 if side > 0 else 9.0, 3.0, 1480 + own)
    # two flat bones, side by side, unequal, tied with three cords that go round the leg
    trees = []
    for n, (turn, bottom, upper, wide) in enumerate(((-13, 15.5, top - 1.5, 2.3), (17, 13.0, top - 5.0, 2.0)) if side > 0 else ((-15, 19.5, top - 7.5, 2.1), (15, 17.5, top - 10.5, 2.4))):
        zs = np.linspace(upper, bottom, 50)
        t = np.radians(turn) + 0.05 * np.sin(np.linspace(0, 3, 50))
        mid = np.stack([np.interp(zs, leg.zs, leg.middle[:, c]) for c in range(2)] + [zs], 1)
        w = np.stack([np.sin(t), -np.cos(t), 0 * t], 1)
        line = []
        for c, v in zip(mid, w, strict=True):
            up = shin_tree.height((c + v * 10) * flip, v * flip, 10, 10)
            line.append(up + 10 if up > -9.9 else np.nan)
        far = np.array(line)
        far = np.interp(np.arange(50), np.flatnonzero(~np.isnan(far)), far[~np.isnan(far)])
        far = np.maximum(calm(far, 40), calm(far, 3) - 0.1) + 0.42
        place = (mid + w * far[:, None]) * flip
        made_ = bones.rib(float(np.linalg.norm(np.diff(place, axis=0), axis=1).sum()), wide, 0.72, 1440 + n + own, (), "round" if n else "sawn", taper=0.22, head=0.16, cracks=int(n == 0))
        trees.append(bone_at(kit, f"shin_bone_{n}_{side}", Way(place, w * flip).turned(0), made_, 1440 + n + own))
    wrapped, cords = Ground(*shin_tree.trees, foot_tree, *trees), []
    for n, share in enumerate((0.16, 0.50, 0.83) if side > 0 else (0.22, 0.56)):
        z = 15.0 + (top - 20.0) * share + 1.2
        c = np.array([*(np.interp(z, leg.zs, leg.middle[:, k]) for k in range(2)), z])
        for step, tilt in ((-0.14, 0.05), (0.14, 0.05), (0.0, -0.06)):
            t = np.linspace(-np.pi, np.pi, 200)
            v = np.stack([np.sin(t), -np.cos(t), 0 * t], 1)
            base = c + UP * step + np.outer(np.sin(t) * tilt * 8, UP)
            far = np.array([wrapped.height(b * flip + w_ * flip * 7, w_ * flip, 12, 7) + 7 for b, w_ in zip(base, v, strict=True)])
            flat = np.stack([np.sin(t) * far, -np.cos(t) * far], 1)
            hull = pb.hull(flat)
            ang = np.arctan2(hull[:, 0], -hull[:, 1])
            order = np.argsort(ang)
            tight = np.stack([np.interp(t, ang[order], hull[order, k], period=2 * np.pi) for k in range(2)], 1)
            line = base + np.column_stack([tight, 0 * t]) + v * (0.11 + 0.10 * (tilt < 0))
            cords.append(sinew(line * flip, 0.10, 1460 + n + own))
        front = np.array((0.0, -1.0, 0.0))
        at = (c + UP * 0.1) * flip
        at = at + front * (wrapped.height(at + front * 7, front, 12, 7) + 7.25)
        cords.append(bones.knot(at, front, np.array((1.0, 0, 0.2)), 0.36, 0.10, 1470 + n + own))
        cords.append(bones.tail(wrapped, at - front * 0.2, np.array((0.3 * side, 0, -1.0)), front, 2.2, 0.095, 1475 + n + own))
    kit.add(f"shin_ties_{side}", "sinew", *joined(cords))


# ---------------------------------------------------------------- the three steps


def start(work, sex):
    body = bc.Person(BODIES, work, sex)
    told = np.load(TROUSERS.format(sex))
    trousers = (np.asarray(told["trousers"], float), np.asarray(told["trousers_faces"]))
    return body, trousers


def first(work, sex):
    began = time.time()
    kit = bc.Kit()
    body, trousers = start(work, sex)
    m = ps.Measured(body, 1, over=trousers)
    coat = bc.Coat(kit, body, m)
    print("## coat", len(coat.p), round(time.time() - began), "s", flush=True)
    back = bones.Back(coat.trunk_tree, coat.arm_tree, m.zs, m.middle)
    bones.spine_and_ribs(kit, back, *coat.plan["ribs"])
    print("## ribs", round(time.time() - began), "s", flush=True)
    lacing(kit, coat)
    kit.slot = "PANTS"
    kit.add("trousers", "hide", *trousers)
    low = bc.Field((-26, -24, 20), (26, 22, 108), 0.6)
    d = np.full(low.shape, 9.0, np.float32)
    q, tri = bc.cut_body(body, 12.0, 120.0)
    d = np.minimum(low.of(q, tri, 3.0) - 0.35, np.abs(low.of(*trousers, 3.0)) - 0.15)
    for side in (1, -1):
        leg = sw.Leg(body, side, trousers)
        for k, (a, b) in enumerate(LEG_WINDS[side]):
            p = leg_winding(kit, leg, side, 0 if side > 0 else 500, k, a, b) * (side, 1, 1)
            d = np.minimum(d, np.abs(low.of(p.reshape(-1, 3), ps.Shell.quads(*p.shape[:2]), 3.0)) - 0.1)
    d = low.bridged(d, 1.2)
    p, faces = low.surface(d, 0.0)
    above = [(kit.parts[f"rib_{n}_{s}"]["points"], kit.parts[f"rib_{n}_{s}"]["faces"]) for n in (0, 1) for s in ("left", "right")] + [iron_of(sex)]
    ground = bc.Shoulders(body, coat, above)
    save(work, f"first_{sex}", kit, strips_p=p, strips_f=faces, shawl_p=ground.p, shawl_f=ground.faces, shawl_d=ground.d, shawl_low=ground.field.low, shawl_step=ground.field.step,
         coat_d=coat.d, coat_low=coat.field.low, coat_step=coat.field.step, placket_p=coat.placket[0], placket_f=coat.placket[1], anchor=anchors(coat, p, faces))
    print("## first", sex, len(kit.parts), "parts", round(time.time() - began), "s", flush=True)


def iron_of(sex):
    """Another set's breastplate, as the game has it: what the shawl has to lie over as well."""
    import bpy

    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=IRON.format(sex))
    points, faces, count = [], [], 0
    for thing in [k for k in bpy.data.objects if k not in before and k.type == "MESH"]:
        p = np.array([thing.matrix_world @ v.co for v in thing.data.vertices]) * bpy.context.scene.unit_settings.scale_length
        p = p if p[:, 2].max() > 50 else p * 100
        points.append(p)
        faces.append(np.array([(q.vertices[0], q.vertices[k], q.vertices[k + 1]) for q in thing.data.polygons for k in range(1, len(q.vertices) - 1)]) + count)
        count += len(p)
    for thing in [k for k in bpy.data.objects if k not in before]:
        bpy.data.objects.remove(thing)
    print("## iron", points[0].min(0).round(1), points[0].max(0).round(1), flush=True)
    return np.vstack(points), np.vstack(faces)


def anchors(coat, p, faces):
    """For each strip the place on the trousers under the coat's hem where it is sewn on, the way out and the way along: (strips, 2, 3, 3)."""
    tree, z = tree_of(p, faces), coat.plan["belt"] - 3.0
    mid, out = np.array((0, float(coat.middle(z)), z)), []
    for turn, *_ in bc.STRIPS:
        pair = []
        for more in (0.0, 2.5):
            a = np.radians(turn + more)
            w = np.array((np.sin(a), -np.cos(a), 0.0))
            hit = tree.ray_cast(Vector(mid + w * 40), Vector(-w), 40)
            pair.append((np.array(hit[0]), w, np.cross(UP, w)))
        out.append(pair)
    return np.array(out)


def save(work, name, kit, **more):
    out = {"names": np.array(list(kit.parts)), "holes": np.array([a for a, _ in kit.holes]).reshape(-1, 3), "holes_out": np.array([b for _, b in kit.holes]).reshape(-1, 3), **more}
    for key, part in kit.parts.items():
        out |= {f"{key}/kind": part["kind"], f"{key}/slot": part["slot"], f"{key}/points": part["points"].astype(np.float32), f"{key}/faces": part["faces"].astype(np.int32)}
        for mark, value in (part["marks"] or {}).items():
            out[f"{key}/mark_{mark}"] = np.asarray(value, np.float32)
        if part["place"] is not None:
            out[f"{key}/place"] = part["place"].astype(np.float32)
    np.savez(pathlib.Path(work) / f"{name}.npz", **out)


def parts_of(path):
    """({name: part}, all else the file holds)."""
    told = np.load(path)
    parts = {}
    for key in (str(v) for v in told["names"]):
        parts[key] = {"kind": str(told[f"{key}/kind"]), "slot": str(told[f"{key}/slot"]), "points": told[f"{key}/points"].astype(float), "faces": told[f"{key}/faces"].astype(int), "marks": None, "place": told[f"{key}/place"] if f"{key}/place" in told else None}
    for k in told.files:
        if "/mark_" in k:
            key, mark = k.split("/mark_")
            parts[key]["marks"] = (parts[key]["marks"] or {}) | {mark: told[k]}
    return parts, {k: told[k] for k in told.files if "/" not in k}


def shawl_ground(body, told):
    ground = object.__new__(bc.Shoulders)
    ground.body, ground.p, ground.faces, ground.d = body, told["shawl_p"], told["shawl_f"], told["shawl_d"]
    ground.field = bc.Field((-32, -19, 118), (32, 21, 160), float(told["shawl_step"]))
    ground.tree = tree_of(ground.p, ground.faces)
    return ground


def fall(work, sex, what):
    body, _ = start(work, sex)
    _, told = parts_of(pathlib.Path(work) / f"first_{sex}.npz")
    if what == "strips":
        at = told["anchor"]
        out = bc.fall_strips((told["strips_p"], told["strips_f"]), lambda turn, lift: anchor_at(at, turn, lift))
    else:
        out = bc.fall_shoulder(body, shawl_ground(body, told), 1 if what == "left" else -1)
    np.savez_compressed(pathlib.Path(work) / f"fall_{sex}_{what}.npz", **out)


def anchor_at(at, turn, lift):
    for i, (own, *_) in enumerate(bc.STRIPS):
        for k, more in enumerate((0.0, 2.5)):
            if abs(own + more - turn) < 1e-6:
                p, w, along = at[i, k]
                return p + w * lift, w, along
    raise KeyError(turn)


class WornCoat:
    """The coat as it was saved, for what lies on it."""

    def __init__(self, body, m, parts, told):
        self.plan, self.m, self.body = bc.PLAN[body.sex], m, body
        p, faces = parts["coat"]["points"], parts["coat"]["faces"]
        trunk = bc.Arm(body, p).trunk(1.0)
        self.p, self.faces = p, faces
        self.trunk_tree, self.tree = tree_of(p, faces[trunk[faces].all(1)]), tree_of(p, faces)
        self.below = [tree_of(told["strips_p"], told["strips_f"])]

    def middle(self, z):
        return np.interp(z, self.m.zs, self.m.middle)


def rest(work, sex, only=SLOTS):
    began, work = time.time(), pathlib.Path(work)
    body, trousers = start(work, sex)
    kit = bc.Kit()
    kit.parts, told = parts_of(work / f"first_{sex}.npz")
    m = ps.Measured(body, 1, over=trousers)
    coat = WornCoat(body, m, kit.parts, told)
    if only != SLOTS and (work / f"worn_{sex}.npz").exists():                               # the other pieces stay as they were made last
        kit.parts |= {k: v for k, v in parts_of(work / f"worn_{sex}.npz")[0].items() if k not in kit.parts and v["slot"] not in only}
    if "SHOULDERS" in only:
        shawl(kit, body, shawl_ground(body, told), {k: np.load(work / f"fall_{sex}_{k}.npz") for k in ("left", "right")})
        print("## shawl", round(time.time() - began), "s", flush=True)
    if "HEAD" in only:
        diadem(kit, body)
    if "BELT" in only:
        cord(kit, body, m, coat)
    if "PANTS" in only:
        kit.slot = "PANTS"
        strips(kit, coat, np.load(work / f"fall_{sex}_strips.npz"))
    for side in (1, -1):
        own = 0 if side > 0 else 500
        if "HANDS" in only:
            bindings(kit, body, ps.Measured(body, side), side, own)
        if "BOOTS" in only:
            boots(kit, body, sw.Leg(body, side, trousers), side, own)
    kit.holes = list(zip(told["holes"], told["holes_out"], strict=True))
    save(work, f"worn_{sex}", kit)
    print("## all", sex, len(kit.parts), "parts,", sum(len(v["faces"]) for v in kit.parts.values()), "faces,", round(time.time() - began), "s", flush=True)


def strips(kit, coat, told, seed=3300):
    """The fallen strips, each fine and torn; where the coat's hem lies over them they stay under it."""
    p = told["points"].copy()
    high = np.flatnonzero(p[:, 2] > coat.plan["hem"] - 1.0)
    for i in high:
        mid = np.array((0, float(coat.middle(p[i, 2])), p[i, 2]))
        w = unit((p[i] - mid) * (1, 1, 0))
        hit = coat.trunk_tree.ray_cast(Vector(mid + w * 40), Vector(-w), 40)
        if hit[0] is not None:
            p[i] = mid + w * min(float((p[i] - mid) @ w), 40 - hit[3] - 0.22)
    faces = told["faces"]
    for i, k, a, b in told["whose"]:
        own = (faces >= a).all(1) & (faces < b).all(1)
        long, wide = bc.STRIPS[i][1:3] if k == 0 else bc.STRIPS[i][3:5]
        s = seed + 20 * i + 10 * k
        bc.fine_linen(kit, f"strip_{i}_{k}", p[a:b], faces[own] - a, told["flat"][a:b], lambda u, v, long=long, wide=wide, s=s: torn_(u, v, long, wide, s), s + 400, long)


def torn_(u, v, long, wide, seed):
    return bc.torn_strip(u, v, long, wide, seed, 1.0)


if __name__ == "__main__" and "--" in sys.argv:
    words = sys.argv[sys.argv.index("--") + 1:]
    options = dict(w.split("=", 1) for w in words if "=" in w)
    what, work_, sex_, *more_ = (w for w in words if "=" not in w)
    if what == "rest":
        rest(work_, sex_, tuple(options["only"].split(",")) if "only" in options else SLOTS)
    else:
        {"first": first, "fall": fall}[what](work_, sex_, *more_)
