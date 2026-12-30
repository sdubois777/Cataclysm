"""The two pictures of the pit that Cryptquake tears into a floor: a torn hole, 1.5 m deep, filled with human bones.

    python tools/bone_pit_pictures.py <folder outside the repository>

THE BONES ARE REAL ONES (`tools/models/human_bones.npz`), let fall one after another: each comes to lie on what already lies there. Made by our own
arithmetic with numpy, the same picture every time. `generate_death_modifier_grounds.py` runs this and imports what it made. Run by hand it also writes
`preview.png`: the warning, the pit from the game's camera, and the pit at the edge of what that camera sees.

The form is that of `ground_pictures.py`, with two channels read otherwise, by the pit's own material:
_A: R how deep, G HOW PALE THE BONE IS (0 is earth and stone), B when it gives way, one value for each plate of the old floor, A how much is replaced.
_B: R and G the slope of R, B how open to the light, A THE CRACKS that run through the floor in the second before it gives way: 1 in the
middle of one and falling evenly to nought beside it, so that the material says how far they gape (`gape`).
"""
import pathlib
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent / "models"))
from dead_bones import read  # noqa: E402
from ground_pictures import REACH, blocks, finished, grid, noise, smooth  # noqa: E402

SIZE = 2048
#: Half the side of the two cells by two that a section covers, and how deep the pit looks. The game's: `ACataclysmFloorObstacle::PitDepthCm`.
RADIUS, DEEP = 400.0, 150.0
#: THE PIT IS AN OCTAGON, WHOSE CORNERS LIE THIS FAR FROM THE MIDDLE OF A SIDE, as a share of its half width. What blocks the way has the same outline:
#: `ACataclysmFloorObstacle::PitCornerShare`, so nobody is stopped by whole floor.
CORNER = 0.6
#: HOW FAR FROM ITS MIDDLE A CRACK IS KNOWN, 28 cm, and how much of that it gapes: hardly at first, 14 cm to each side when the floor gives way, and half of that once the pit is open.
#: Seen from the game's camera the first ones, 4 cm to each side, were lost among the joints of the floor's own stones (2026-12-30).
KNOWN, GAPES, STAYS = 0.07, 0.50, 0.25
#: How much larger than life the bones are: seen from 8 m a true finger is one point wide. And how many fall.
LARGER = 1.6
FALLEN = 2600
#: What falls, and how often: long bones, ribs, skulls, hips, shoulder blades, pieces of the back.
KINDS = (("leg_femur.l", 10), ("leg_tibula.l", 9), ("leg_fibula.l", 5), ("arm_humerus.l", 9), ("arm_ulna.l", 6), ("arm_radius.l", 6), ("skull_00", 15), ("skull_01", 4), ("hip", 5),
         ("sacral", 2), ("shoulder_scapula.l", 5), ("ripcage_03", 7), ("ripcage_06", 7), ("ripcage_10", 7), ("ripcage_16", 6), ("clavicle.l", 4), ("spine_lumbar_l3", 5),
         ("spine_thoracic_8", 5), ("foot_calcaneus.l", 3), ("ripcage_00", 2))


def inside(x, y):
    """How far inside the octagon a place lies, as a share of its half width; below nought is outside."""
    ax, ay = np.abs(x), np.abs(y)
    return np.minimum(1 - np.maximum(ax, ay), (1 + CORNER - ax - ay) / np.sqrt(2))


def one_bone(corners, faces, rng, cm):
    """A bone as it comes to lie, turned by chance: see `from_above`."""
    p = (corners - corners.mean(0)) * LARGER
    _, _, axes = np.linalg.svd(p, full_matrices=False)
    p = p @ axes.T  # its longest way along x, its flattest along z
    roll, tilt, yaw = rng.uniform(0, 2 * np.pi), rng.normal(0, 0.10), rng.uniform(0, 2 * np.pi)
    if np.ptp(p[:, 2]) < 0.55 * np.ptp(p[:, 1]):
        roll = rng.normal(0, 0.35) + np.pi * rng.integers(2)  # a flat one lies flat
    for (i, j), turn in (((1, 2), roll), ((0, 2), tilt), ((0, 1), yaw)):
        c, s = np.cos(turn), np.sin(turn)
        p[:, i], p[:, j] = c * p[:, i] - s * p[:, j], s * p[:, i] + c * p[:, j]
    return from_above(p, faces, cm)


def from_above(p, faces, cm):
    """The upper and the lower side of a model as two small pictures of heights in cm, nothing where it is not."""
    at = (p[:, :2] - p[:, :2].min(0)) / cm + 1
    wide, high = np.ceil(at.max(0)).astype(int) + 2
    top, low = np.full((high, wide), -np.inf), np.full((high, wide), np.inf)
    three = np.concatenate((faces[:, :3], faces[:, [0, 2, 3]]))
    for a, b, c in three:
        (ax, ay), (bx, by), (cx, cy) = at[a], at[b], at[c]
        area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax)
        if abs(area) < 1e-9:
            continue
        x0, x1 = int(min(ax, bx, cx)), int(max(ax, bx, cx)) + 2
        y0, y1 = int(min(ay, by, cy)), int(max(ay, by, cy)) + 2
        gx, gy = np.meshgrid(np.arange(x0, x1), np.arange(y0, y1))
        u = ((gx - ax) * (cy - ay) - (gy - ay) * (cx - ax)) / area
        v = ((bx - ax) * (gy - ay) - (by - ay) * (gx - ax)) / area
        hit = (u >= -0.02) & (v >= -0.02) & (u + v <= 1.02)
        z = p[a, 2] + u * (p[b, 2] - p[a, 2]) + v * (p[c, 2] - p[a, 2])
        top[y0:y1, x0:x1] = np.where(hit, np.maximum(top[y0:y1, x0:x1], z), top[y0:y1, x0:x1])
        low[y0:y1, x0:x1] = np.where(hit, np.minimum(low[y0:y1, x0:x1], z), low[y0:y1, x0:x1])
    return top, low


def heap(rng, ground, cm, into):
    """Bones let fall onto `ground`, a picture of heights in cm: what the ground is then, and how pale the bone is at each place."""
    bones = read()
    names = [name for name, _ in KINDS]
    often = np.array([much for _, much in KINDS], float)
    shapes = [one_bone(*bones[name][:2], rng, cm) for name in rng.choice(names, 260, p=often / often.sum())]
    pale = np.zeros_like(ground)
    size = ground.shape[0]
    free = np.argwhere(into > 0.07)
    for k in range(FALLEN):
        top, low = shapes[rng.integers(len(shapes))]
        if rng.random() < 0.5:
            top, low = top[:, ::-1], low[:, ::-1]
        if rng.random() < 0.5:
            top, low = top.T, low.T
        y, x = free[rng.integers(len(free))] - np.array(top.shape) // 2
        if y < 0 or x < 0 or y + top.shape[0] > size or x + top.shape[1] > size:
            continue
        place = np.s_[y:y + top.shape[0], x:x + top.shape[1]]
        there = np.isfinite(top)
        # IT SINKS BETWEEN THE OTHERS until half of it touches. Laid on the one point that is highest it hung in the air, and a picture of heights draws a
        # wall below whatever hangs.
        rests = np.percentile((ground[place] - low)[there], 50) - 2
        seen = there & (top + rests > ground[place])
        ground[place] = np.where(seen, top + rests, ground[place])
        # THE OLDER AND DEEPER, THE BROWNER; a few are nearly white.
        pale[place] = np.where(seen, np.clip(rng.normal(0.34 + 0.22 * k / FALLEN, 0.17), 0.14, 1.0), pale[place])
    return ground, pale


def arms(rng, ground, pale, cm):
    """SKELETON HANDS REACH OVER THE RIM (`docs/Enemy_Looks.md`): a forearm that comes up out of the pit, its hand on the floor beside it. Marked in what is handed back."""
    bones = read()
    fingers = [f"{part}.{finger}.l" for part in ("metacarpal", "proximal", "middle", "distal") for finger in ("thumb", "index", "middle", "ring", "little")]
    parts = [bones[name] for name in ("arm_ulna.l", "arm_radius.l", "hand_center.l", *fingers) if name in bones]
    first = np.cumsum([0] + [len(part[0]) for part in parts])
    corners, faces = np.concatenate([part[0] for part in parts]), np.concatenate([part[1] + at for part, at in zip(parts, first, strict=False)])
    hand = corners[first[2]:].mean(0)
    p = (corners - corners.mean(0)) * LARGER
    _, _, axes = np.linalg.svd(p, full_matrices=False)
    p = p @ (axes.T if (hand - corners.mean(0)) @ axes[0] > 0 else axes.T * np.array([-1, 1, 1]))
    over = np.zeros(ground.shape, bool)
    size = ground.shape[0]
    for turn in np.arange(9) * 2 * np.pi / 9 + rng.uniform(-0.3, 0.3, 9):
        way = turn + rng.uniform(-0.4, 0.4)
        out = np.array([np.cos(turn), np.sin(turn)])
        edge = next(far for far in np.arange(1.1, 0.5, -0.01) if inside(*(out * far)) > 0.0)
        q = p.copy()
        # THE WRIST LIES ON THE EDGE, the forearm hangs into the pit from there.
        wrist = np.percentile(q[:, 0], 40)
        q[:, 2] -= np.maximum(wrist - q[:, 0], 0) * 0.9 + q[:, 2].max() + 0.5
        c, s = np.cos(way), np.sin(way)
        q[:, 0] -= wrist
        q[:, :2] = np.stack((c * q[:, 0] - s * q[:, 1], s * q[:, 0] + c * q[:, 1]), 1)
        top, _ = from_above(q, faces, cm)
        x, y = ((out * edge * RADIUS + q[:, :2].min(0)) / cm + size / 2 - 1).astype(int)
        place = np.s_[y:y + top.shape[0], x:x + top.shape[1]]
        seen = np.isfinite(top)
        ground[place] = np.where(seen, np.maximum(top, np.where(over[place], ground[place], -np.inf)), ground[place])
        pale[place] = np.where(seen, rng.uniform(0.55, 0.8), pale[place])
        over[place] |= seen
    return over


def plates(rng, x, y, count):
    """The floor broken into plates: for each place its plate's number, and how near the crack beside it is, in shares of the half width."""
    px, py = x + 0.05 * (noise(rng, 13, x.shape[0]) - 0.5), y + 0.05 * (noise(rng, 13, x.shape[0]) - 0.5)
    first, second = np.full(x.shape, 9.0), np.full(x.shape, 9.0)
    which = np.zeros(x.shape, int)
    middles = rng.uniform(-1.15, 1.15, (count, 2))
    for k, (cx, cy) in enumerate(middles):
        far = np.hypot(px - cx, py - cy)
        nearer = far < first
        second = np.where(nearer, first, np.minimum(second, far))
        which = np.where(nearer, k, which)
        first = np.minimum(first, far)
    # IN SHARES OF THE HALF WIDTH, not the bare difference: that one grows slowly between two middles that lie close together, and a crack was a blot there.
    apart = second - first
    gy, gx = np.gradient(apart, 2 * REACH / x.shape[0])
    return which, apart / np.maximum(np.hypot(gx, gy), 0.6), middles


def pit(seed=77, size=SIZE):
    rng = np.random.default_rng(seed)
    x, y = grid(size)
    cm = 2 * REACH * RADIUS / size
    which, crack, middles = plates(rng, x, y, 52)
    # TORN: the outline swings by 12 cm, and whole plates of the floor at the rim have broken off or hang on.
    torn = inside(x, y) + 0.06 * (noise(rng, 15, size) - 0.5) + 0.03 * (noise(rng, 60, size) - 0.5) + rng.uniform(-0.035, 0.035, len(middles))[which]
    grain = 0.5 * noise(rng, 70, size) + 0.3 * noise(rng, 170, size) + 0.2 * noise(rng, 400, size)
    # A STEP BELOW THE EDGE, where the floor's own stone ends, then earth, straight down.
    wall = 0.10 * smooth(0.0, 0.012, torn) + 0.90 * smooth(0.02 + 0.03 * noise(rng, 24, size), 0.10, torn + 0.03 * (grain - 0.5))
    # PLATES OF THE FLOOR AT THE RIM that sank a hand or two and hang there, each leaning into the pit its own way.
    rim = inside(*middles.T)
    for k in np.flatnonzero((rim > -0.02) & (rim < 0.15)):
        if rng.random() < 0.62:
            (cx, cy), way = middles[k], rng.uniform(-0.5, 0.5, 2)
            low = rng.uniform(0.13, 0.30) - (0.55 * middles[k] + 0.25 * way) @ np.stack((x - cx, y - cy)).reshape(2, -1)
            hangs = (which == k) & (crack > 0.012 + 0.02 * grain) & (torn > 0.012)
            wall = np.where(hangs, np.clip(low.reshape(x.shape), 0.05, 0.55), wall)
    # THE HEAP IS HIGHEST OFF THE MIDDLE, 45 cm below the floor, and lies 1.2 m deep along the walls.
    mound = 135 - 62 * np.exp(-((x + 0.10) ** 2 + (y - 0.14) ** 2) / 0.22) - 34 * noise(rng, 5, size) + 5 * grain
    ground, pale = heap(rng, -np.minimum(mound, DEEP), cm, torn)
    # BONES AT THE WALL are cut off by it: they stick out of the earth.
    depth = np.minimum(np.clip(-ground / DEEP, 0, 1), 1.0)
    depth = np.where(torn > 0, np.minimum(depth, wall + 0.02 * grain), 0)
    pale = np.where((depth >= wall) | (torn <= 0.03), 0, pale)
    over = arms(rng, ground, pale, cm)
    depth = np.where(over, np.clip(-ground / DEEP, 0.004, 1), depth)
    far = np.clip(np.hypot(x, y), 0, 1)
    a, b = finished(depth, pale, np.maximum(smooth(-0.004, 0.004, torn), over), size)
    # PLATE BY PLATE it gives way, from the middle outward.
    turn = np.clip(np.hypot(*middles.T) * 0.8 + rng.uniform(-0.15, 0.15, len(middles)), 0, 1)
    a[..., 2] = np.where(torn > -0.08, turn[which], far)
    a[..., 1] = pale
    # THE CRACKS: between the plates, here wide and there narrow with ragged edges, and thinner a little way beyond them.
    near = smooth(-0.20, -0.02, torn)
    b[..., 3] = np.clip(1 - (crack + 0.024 * (noise(rng, 45, size) - 0.5) + 0.030 * (grain - 0.5)) / (KNOWN * (0.45 + 1.1 * noise(rng, 14, size))), 0, 1) * near
    return a, b


def gape(crack, share):
    """What of the cracks' picture is open when they gape by this share. The material's `GAPE`."""
    return smooth(1 - share - 0.001, 1 - 0.75 * share, crack) * smooth(0.0, 0.08, share)


#: What Death's enemies shine in, as the game gives it to the material (measured in its first film). For the drawing only.
PALE = np.array([0.22, 0.75, 0.50])


def seen(a, b, floor, warned=None, at=(0.0, 0.0), wide=1100, high=720, fov=90.0, arm=800.0, pitch=60.0):
    """The pit from the game's camera, by the same arithmetic as its material. `warned`: not yet open, and so far into its second of warning."""
    p = np.radians(pitch)
    ahead, up = np.array([np.cos(p), 0, -np.sin(p)]), np.array([np.sin(p), 0, np.cos(p)])
    eye = -ahead * arm - np.array([at[0], at[1], 0])
    f = np.tan(np.radians(fov) / 2)
    u, v = np.meshgrid(np.linspace(-f, f, wide), np.linspace(f * high / wide, -f * high / wide, high))
    ray = ahead + u[..., None] * np.array([0, 1, 0]) + v[..., None] * up
    on = eye + ray * (-eye[2] / ray[..., 2])[..., None]
    slope = ray[..., :2] / -ray[..., 2:]

    def look(pic, q):
        i = np.clip(((q / RADIUS / REACH) * 0.5 + 0.5) * pic.shape[0], 0, pic.shape[0] - 1).astype(int)
        return pic[i[..., 1], i[..., 0]]
    within = (np.abs(on[..., :2] / RADIUS / REACH).max(-1) < 1)[..., None]
    ground = floor(on[..., :2])
    if warned is not None:
        q = on[..., :2]
        pa, pb = look(a, q), look(b, q)
        out = np.hypot(q[..., 0], q[..., 1])[..., None] / RADIUS
        come = smooth(0.0, 0.4, 1.5 * warned + 0.1 - out)
        line = gape(pb[..., 3:4], GAPES * come) * within
        deep = smooth(1 - 0.8 * GAPES * come, 1.02, look(b, q + slope * 30)[..., 3:4]) * smooth(0.0, 0.08, come) * line
        cover = 1 - (1 - 0.30 * pa[..., 3:4] * come * within) * (1 - 0.97 * line)
        colour = ground * (1 - cover) + np.array([0.045, 0.037, 0.030]) * (0.15 + pb[..., 2:3] * look(a, q * 3)[..., 0:1]) * line * (1 - deep) * cover + PALE * 0.09 * deep * smooth(0.1, 0.6, warned)
        return np.clip(colour, 0, 1) ** (1 / 2.2)
    hit, done = np.ones(on.shape[:2]), np.zeros(on.shape[:2], bool)
    for k in range(1, 129):
        below = look(a, on[..., :2] + slope * DEEP * k / 128)[..., 0] <= k / 128
        hit = np.where(~done & below, k / 128, hit)
        done |= below
    q = on[..., :2] + slope * DEEP * hit[..., None]
    pa, pb = look(a, q), look(b, q)
    n = np.dstack([(pb[..., 0] - 0.5) * 16 * DEEP / RADIUS, (pb[..., 1] - 0.5) * 16 * DEEP / RADIUS, np.ones(hit.shape)])
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    lit = (np.clip((n * np.array([-0.45, -0.35, 0.82])).sum(-1), 0, 1) * 0.85 + 0.25)[..., None]
    bone = pa[..., 1:2]
    # WHERE A PLATE OF THE FLOOR HANGS IN IT, the floor's own colour is seen, only darker.
    flat = (smooth(0.55, 0.8, n[..., 2]) * (1 - smooth(0.36, 0.44, pa[..., 0])) * (bone[..., 0] < 0.08))[..., None]
    colour = np.where(bone > 0.08, np.array([0.055, 0.038, 0.024]) * (1 - bone) + np.array([0.40, 0.335, 0.235]) * bone, np.array([0.040, 0.033, 0.027]))
    colour = colour * (1 - flat) + 0.8 * ground * flat
    # A STEEP SIDE LIES IN SHADE: below a bone that is the gap to the next, and so no bone looks drawn out downward.
    colour = colour * (0.12 + 0.88 * smooth(0.30, 0.62, n[..., 2:3]))
    dark = (0.04 + 0.96 * pb[..., 2:3] ** 1.5) * (1 - 0.62 * smooth(0.25, 1.0, pa[..., 0:1]))
    cover = pa[..., 3:4] * within
    line = gape(pb[..., 3:4], STAYS) * within * (1 - cover)
    out = ground * (1 - 0.9 * line) * (1 - cover) + colour * dark * lit * cover
    return np.clip(out, 0, 1) ** (1 / 2.2)


def write(folder):
    folder = pathlib.Path(folder)
    a, b = pit()
    for letter, pic in (("A", a), ("B", b)):
        Image.fromarray((pic * 255 + 0.5).astype(np.uint8), "RGBA").save(folder / f"T_Ground_Death_BonePit_{letter}.png")
    return a, b


if __name__ == "__main__":
    both = write(sys.argv[1])
    stone = blocks(0.065)
    top = np.hstack([seen(*both, stone, warned=w, wide=720, high=440) for w in (0.35, 0.9)])
    low = np.hstack([seen(*both, stone, wide=720, high=440), seen(*both, stone, at=(250.0, 500.0), wide=720, high=440)])
    Image.fromarray((np.vstack((top, low)) * 255).astype(np.uint8)).save(pathlib.Path(sys.argv[1]) / "preview.png")
    print("made")
