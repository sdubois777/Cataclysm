"""The mud of War's battlefield as the game is to draw it: a few repeating pictures of our own, and what one floor says about itself. No Blender.

WHAT REPEATS (`pictures`): trodden earth and dug earth, 512 cm each; one table of 64 boot prints, each already turned (16 ways) and already shaded for the
field's one sun; one rut, 96 cm across and 1024 cm long. WHAT THE FLOOR SAYS (`Floor`): for every 16.7 cm how high the water stands, how wet, how freshly dug
and how burnt the ground is, and how far the next wheel track is; for every 40 cm and each of three lays ONE boot print: where in its square it lies, which
way it points, how deep it is. So every print is a print of its own, where somebody walked, and no eye finds the same ground twice.

`shade` is what the ground's material does for one point of the screen, line for line as it will be written for the engine. Lengths are centimetres.
"""

from __future__ import annotations

import numpy as np
from field import noise

#: The field's one sun: the way its light goes. Low, from the left, a little from the camera's side. It never turns, so shade may lie in the pictures.
SUN = np.array((0.70, 0.20, -0.62))
SLOPE = -SUN[2] / np.hypot(*SUN[:2])
TO_SUN = -SUN[:2] / np.hypot(*SUN[:2])
TILE, POINTS = 512.0, 1024
#: A print's square, and the points across one print in its table.
STEP, ACROSS = 40.0, 128
WAYS = 16
RUT_WIDE, RUT_LONG = 96.0, 1024.0
DEEP = 3.5
#: The floor's own pictures have a point every 16.7 cm.
GRID = 100.0 / 6
MUD = np.array(((0.0185, 0.0170, 0.0155), (0.055, 0.0505, 0.0455), (0.140, 0.131, 0.119)))


def fit(x, a, b, low=0.0, high=1.0):
    t = np.clip((x - a) / (b - a), 0, 1)
    return low + (high - low) * t


def patches(x, y, size, seed):
    """Broad patches without a grid of their own: read on a turned and bent grid, or their squares show on flat ground."""
    at = np.stack((0.83 * x - 0.56 * y, 0.56 * x + 0.83 * y, 0 * x), -1)
    at[..., 0] += 0.34 * size * noise(at + 31.0, 0.62 * size, seed + 500)
    at[..., 1] += 0.34 * size * noise(at + 77.0, 0.55 * size, seed + 501)
    return 0.72 * noise(at, size, seed) + 0.42 * noise(at[..., [1, 0, 2]] + 13.0, 0.47 * size, seed + 502) + 0.2 * noise(at, 0.2 * size, seed + 503)


def soft(x, a, b):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    return a + (b - a) * np.asarray(t)[..., None]


def waves(size, seed, shape=(POINTS, POINTS), step=TILE / POINTS, rough=1.0):
    """Lumps about `size` wide that close on themselves at the picture's ends, with a spread of one."""
    rng = np.random.default_rng(seed)
    fy, fx = np.fft.fftfreq(shape[0], step)[:, None], np.fft.rfftfreq(shape[1], step)[None]
    f = np.hypot(fx, fy) * size * 1.6
    keep = np.where(f > 0, np.exp(-(np.log(np.maximum(f, 1e-9)) ** 2) / (2 * (0.55 * rough) ** 2)), 0)
    out = np.fft.irfft2(np.fft.rfft2(rng.normal(size=shape)) * keep, shape)
    return out / out.std()


def blurred(a, cm, step=TILE / POINTS):
    fy, fx = np.fft.fftfreq(a.shape[0], step)[:, None], np.fft.rfftfreq(a.shape[1], step)[None]
    return np.fft.irfft2(np.fft.rfft2(a) * np.exp(-2 * (np.pi * cm) ** 2 * (fx**2 + fy**2)), a.shape)


def slopes(h, step):
    return (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / (2 * step), (np.roll(h, -1, 0) - np.roll(h, 1, 0)) / (2 * step)


def shadow(h, step, far=14.0, way=TO_SUN):
    """How much of the sun each point loses to what stands towards it."""
    out = np.zeros_like(h)
    rows, columns = np.indices(h.shape)
    for s in np.arange(step, far, step):
        x, y = columns + way[0] * s / step, rows + way[1] * s / step
        out = np.maximum(out, np.clip((read(h[..., None], x + 0.5, y + 0.5)[..., 0] - h - s * SLOPE) / 0.30, 0, 1))
    return out


def read(picture, x, y, wrap=True):
    """A picture at places given in points, mixed between its four nearest."""
    x, y = np.asarray(x) - 0.5, np.asarray(y) - 0.5
    i, j = np.floor(x).astype(int), np.floor(y).astype(int)
    a, b = (x - i)[..., None], (y - j)[..., None]
    high, wide = picture.shape[:2]
    if wrap:
        i, k, j, m = i % wide, (i + 1) % wide, j % high, (j + 1) % high
    else:
        i, k, j, m = np.clip(i, 0, wide - 1), np.clip(i + 1, 0, wide - 1), np.clip(j, 0, high - 1), np.clip(j + 1, 0, high - 1)
    return (picture[j, i] * (1 - a) + picture[j, k] * a) * (1 - b) + (picture[m, i] * (1 - a) + picture[m, k] * a) * b


# what repeats -------------------------------------------------------------------------------------------------------------------------


def boot(u, v, foot):
    """How far inside a boot's sole a place is, and how deep it presses there: heel most, waist least."""
    u = u + 0.3
    knots = np.array((-15.0, -14, -11, -7, -3, 2, 6, 10, 13, 14.6, 15.4))
    wide = np.interp(u, knots, (0.2, 2.6, 3.9, 3.6, 2.9, 3.9, 4.9, 4.8, 3.4, 1.7, 0.2))
    bend = foot * np.interp(u, knots, (0, 0, 0, 0.1, 0.4, 0.5, 0.2, -0.4, -1.0, -1.2, -1.2))
    inside = np.minimum(wide - np.abs(v - bend), 15.2 - np.abs(u))
    press = np.interp(u, knots, (1.1, 1.1, 1.12, 0.95, 0.62, 0.80, 1.0, 1.0, 0.9, 0.85, 0.85))
    # THE HEEL is a block of its own: a low step of mud stands before it.
    press = press - 0.28 * np.exp(-(((u + 5.6) / 0.8) ** 2))
    return inside, press


def prints(seed=3):
    """64 prints: 16 ways, left and right, fresh and slumped. Height (of its depth), slopes along x and y, shade, and how far the old ground is pressed away."""
    fine = ACROSS
    step = STEP / fine
    c = (np.arange(fine) + 0.5) * step - STEP / 2
    x, y = np.meshgrid(c, c)
    table = np.zeros((8 * fine, 8 * fine, 5), np.float32)
    edge = soft(STEP / 2 - np.maximum(np.abs(x), np.abs(y)), 0.2, 2.5)
    for k in range(64):
        way, foot, old = k % WAYS, 1 if k // WAYS % 2 else -1, k >= 32
        rng = np.random.default_rng([seed, k])
        a = 2 * np.pi * way / WAYS
        u, v = np.cos(a) * x + np.sin(a) * y, -np.sin(a) * x + np.cos(a) * y
        rag = waves(4.5, [seed, k, 1], x.shape, step) * (0.50 if old else 0.20) + waves(1.6, [seed, k, 2], x.shape, step) * 0.12
        inside, press = boot(u, v, foot)
        inside = inside + rag
        down = soft(inside, -1.6, 1.7) if old else soft(inside, -0.75, 1.15)
        h = -down * press
        if not old:
            # NAILS under the ball and the heel leave small pits.
            for q in np.array([(9.5, -2), (9.5, 2), (6.5, -3), (6.5, 0), (6.5, 3), (3.5, -2), (3.5, 2), (-10, -1.6), (-10, 1.6), (-12.6, 0)]) + rng.normal(0, 0.25, (10, 2)):
                h -= 0.13 * np.exp(-(((u - q[0]) ** 2 + (v - q[1]) ** 2) / 0.42))
        # THE MUD GOES OUT TO ONE SIDE, most round the ball and behind the heel, never in an even ring.
        side = np.clip(np.sin(np.arctan2(v, u) + rng.uniform(0, 6.28)) + 0.35 + 0.35 * waves(7, [seed, k, 3], x.shape, step), 0, 1.5)
        out = -inside
        h += (0.26 if old else 0.44) * side * np.exp(-(((out - 1.35) / (1.5 if old else 0.95)) ** 2))
        h = h * edge
        if old:
            h = h * 0.75
        gx, gy = np.gradient(h, step, axis=1), np.gradient(h, step, axis=0)
        cut = (slice(k // 8 * fine, (k // 8 + 1) * fine), slice(k % 8 * fine, (k % 8 + 1) * fine))
        table[cut] = np.stack((h, gx, gy, shadow(h * DEEP, step) * edge, down * edge), -1)
    return table


def _stamp(h, x, y, lump, step):
    n = len(lump) // 2
    i, j = int(x / step), int(y / step)
    r, c = np.arange(j - n, j + n + 1) % h.shape[0], np.arange(i - n, i + n + 1) % h.shape[1]
    h[np.ix_(r, c)] = np.maximum(h[np.ix_(r, c)], lump)


def earth(dug, seed=5):
    """Trodden earth, or earth a spade has thrown. Height, slopes, shade, hollow, and three tones."""
    step, rng = TILE / POINTS, np.random.default_rng(seed + dug)
    h = 0.70 * waves(30, seed + 1) + (0.38 if dug else 0.22) * waves(13, seed + 2) + (0.20 if dug else 0.085) * waves(5.5, seed + 3) + (0.085 if dug else 0.045) * waves(2.4, seed + 4)
    if dug:
        # CLODS with broken sides, large and small, each half in the ground.
        for _ in range(2600):
            r = float(np.clip(1.5 * (rng.random() + 0.006) ** (-1 / 2.0), 1.5, 7.5))
            n = int(np.ceil(1.35 * r / step))
            g = np.arange(-n, n + 1) * step
            gx, gy = np.meshgrid(g, g)
            a = rng.uniform(0, 6.28, 7)
            far = np.max([(gx * np.cos(b) + gy * np.sin(b)) / (r * rng.uniform(0.62, 1.05)) for b in a], 0)
            top = np.min([1 + 0.45 * (gx * np.cos(b) + gy * np.sin(b)) / r for b in rng.uniform(0, 6.28, 3)], 0)
            lump = np.where(far < 1, r * 0.60 * np.clip(top, 0.45, 1) * np.clip((1 - far) / 0.62, 0, 1) ** 0.62, -9)
            i, j = rng.uniform(0, TILE, 2)
            _stamp(h, i, j, np.where(lump > 0, lump - 0.4, -9), step)
        h = blurred(h, 0.45) + 0.14 * waves(2.6, seed + 8) + 0.07 * waves(1.5, seed + 9)
    else:
        # WHAT IS LEFT OF OLDER STEPS, trodden nearly flat.
        table = prints(seed + 40)
        for _ in range(330):
            k = int(rng.integers(32, 64))
            t = table[k // 8 * ACROSS : (k // 8 + 1) * ACROSS, k % 8 * ACROSS : (k % 8 + 1) * ACROSS, 0]
            m = int(STEP / step)
            at = (np.arange(m) + 0.5) * ACROSS / m
            small = read(t[..., None], *np.meshgrid(at, at), wrap=False)[..., 0]
            i, j = rng.integers(0, POINTS, 2)
            h[np.ix_(np.arange(j, j + m) % POINTS, np.arange(i, i + m) % POINTS)] += small * rng.uniform(0.6, 1.9)
        h = h + 0.022 * waves(1.2, seed + 9)
    gx, gy = slopes(h, step)
    hollow = (h - blurred(h, 2.6)) / 1.6 + (h - blurred(h, 9.0)) / 5.0
    tones = [waves(s, seed + 20 + k, rough=1.5) for k, s in enumerate((24, 3.6, 1.0))]
    return np.stack((h, gx, gy, shadow(h, step), hollow, *tones), -1).astype(np.float32)


def rut(seed=8):
    """One wheel's groove: pressed, its sides broken, its mud squeezed up. Height, slope across and along, shade from the left and from the right, pressed away."""
    step = 0.5
    high, wide = int(RUT_LONG / 1.0), int(RUT_WIDE / step)
    d = (np.arange(wide) + 0.5) * step - RUT_WIDE / 2
    line = lambda size, k: waves(size, seed + k, (high, high), 1.0)[:, :1]  # noqa: E731
    s = d[None] + 1.3 * line(60, 1) + 0.5 * line(17, 2)
    half = 7.6 + 1.1 * line(90, 3) + 0.45 * line(20, 4)
    rag = waves(7, seed + 5, (high, high), 1.0)[:, :wide] * 0.5 + waves(3, seed + 6, (high, high), 1.0)[:, :wide] * 0.25
    down = soft(half - np.abs(s) + 0.9 * rag, -2.0, 4.4)
    deep = 6.2 + 1.3 * line(140, 7)
    h = -down * deep + down * 0.5 * rag
    # An older, shallower groove beside it: no two carts ran quite alike.
    t = s + 22 + 2.5 * line(110, 8)
    older = soft(4.6 - np.abs(t) + 0.9 * rag, -1.8, 2.4) * (1 - down)
    h -= older * (2.3 + 0.9 * line(120, 9))
    for middle, strong, k in ((half + 4.6, 2.9, 10), (-half - 4.4, 2.4, 11), (-half - 21.5, 1.3, 12)):
        torn = np.clip(0.75 + 0.55 * line(26, k) + 0.3 * line(9, k + 9), 0.05, 1.7)
        h += strong * torn * np.exp(-(((s - middle) / 2.9) ** 2)) * (1 - down) * (1 + 0.22 * rag)
    fade = soft(RUT_WIDE / 2 - np.abs(d), 1, 12)[None]
    h, flat = h * fade, np.maximum(down, 0.8 * older) * fade
    shades = []
    for way in (1, -1):
        out = np.zeros_like(h)
        for k in range(1, 30):
            out = np.maximum(out, np.clip((np.roll(h, -way * k, 1) - h - k * step * SLOPE) / 0.35, 0, 1))
        shades.append(out * fade)
    return np.stack((h, np.gradient(h, step, axis=1), np.gradient(h, 1.0, axis=0), *shades, flat), -1).astype(np.float32)


# what a floor says about itself -------------------------------------------------------------------------------------------------------


class Steps:
    """Three lays of squares of 40 cm, each with one boot print or none."""

    def __init__(self, low, high, lays=3):
        self.low = np.floor(np.asarray(low) / STEP) * STEP
        size = np.ceil((np.asarray(high) - self.low) / STEP).astype(int)
        # where in its square (x, y), which of the table's prints, how deep
        self.squares = np.zeros((lays, size[1], size[0], 4), np.float32)

    def put(self, x, y, a, deep, foot, old, lays):
        i, j = int((x - self.low[0]) // STEP), int((y - self.low[1]) // STEP)
        high, wide = self.squares.shape[1:3]
        if not (0 <= i < wide and 0 <= j < high):
            return False
        which = int(np.round(a / (2 * np.pi) * WAYS)) % WAYS + WAYS * (foot > 0) + 32 * bool(old)
        for lay in lays:
            if self.squares[lay, j, i, 3] == 0:
                self.squares[lay, j, i] = ((x - self.low[0]) % STEP, (y - self.low[1]) % STEP, which, deep)
                return True
        return False

    def row(self, rng, line, deep=(0.55, 1.0), stride=66.0, back=False, old=False, lays=(1, 2, 0)):
        """Somebody walked along this line."""
        line = np.asarray(line, float)
        run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
        s = np.arange(rng.uniform(0, stride), run[-1], stride)
        p = np.stack([np.interp(s, run, line[:, k]) for k in (0, 1)], 1)
        way = np.gradient(p, axis=0) * (-1 if back else 1)
        for k, (at, w) in enumerate(zip(p, way, strict=True)):
            a, side = np.arctan2(w[1], w[0]), 1 if k % 2 else -1
            at = at + side * rng.uniform(7, 12) * np.array((-np.sin(a), np.cos(a))) + rng.normal(0, 4, 2)
            self.put(*at, a + side * 0.14 + rng.normal(0, 0.13), rng.uniform(*deep), side, old, lays)


def spline(points, count=400):
    """A smooth line through points."""
    p = np.asarray(points, float)
    p = np.vstack((2 * p[0] - p[1], p, 2 * p[-1] - p[-2]))
    t = np.linspace(0, len(p) - 3 - 1e-6, count)
    i, f = t.astype(int) + 1, (t % 1)[:, None]
    a, b, c, d = p[i - 1], p[i], p[i + 1], p[i + 2]
    return 0.5 * (2 * b + (c - a) * f + (2 * a - 5 * b + 4 * c - d) * f**2 + (3 * b - a - 3 * c + d) * f**3)


def tracks(lines, xs, ys):
    """For each point of the floor's grid the nearest wheel line of one lay: how far to its side, which way across, how far along, how strong."""
    gx, gy = np.meshgrid(xs, ys)
    best = np.full(gx.shape, 1e9)
    out = np.zeros((*gx.shape, 6), np.float32)
    for number, (line, strong) in enumerate(lines):
        line = np.asarray(line, float)
        run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
        s = np.arange(0, run[-1], 6.0)
        p = np.stack([np.interp(s, run, line[:, k]) for k in (0, 1)], 1)
        way = np.gradient(p, axis=0)
        way /= np.linalg.norm(way, axis=1, keepdims=True)
        for wheel in (-74, 74):
            side = np.stack((way[:, 1], -way[:, 0]), 1)
            at = p + side * (wheel + 5 * noise(np.c_[s, 0 * s, 0 * s + wheel], 300, 60 + number)[:, None])
            for a in range(0, len(ys)):
                near = np.abs(at[:, 1] - ys[a]) < 140
                near |= np.hypot(at[:, 0][:, None] - xs[None], at[:, 1][:, None] - ys[a]).min(1) < 90
                if not near.any():
                    continue
                q, sd, ss = at[near], side[near], s[near]
                dx, dy = xs[None] - q[:, :1], np.broadcast_to(ys[a] - q[:, 1:], (len(q), len(xs)))
                far = np.hypot(dx, dy)
                k = far.argmin(0)
                c = np.arange(len(xs))
                d = (dx[k, c] * sd[k, 0] + dy[k, c] * sd[k, 1])
                along = ss[k] + dx[k, c] * sd[k, 1] * -1 + dy[k, c] * sd[k, 0]
                better = far[k, c] < best[a]
                ends = np.clip(np.minimum(along, s[-1] - along) / 120, 0, 1)
                power = strong * ends * soft(far[k, c], 62, 48) * np.clip(0.95 + 0.5 * noise(np.c_[along, 0 * along, 0 * along + wheel], 260, 61 + number), 0.35, 1.25)
                v = np.stack((np.clip(d, -60, 60), sd[k, 0], sd[k, 1], np.cos(2 * np.pi * along / RUT_LONG), np.sin(2 * np.pi * along / RUT_LONG), power), -1)
                out[a][better] = v[better]
                best[a] = np.minimum(best[a], far[k, c])
    return out


# one point of the screen --------------------------------------------------------------------------------------------------------------


def shade(made, floor, x, y, lie, fields, ruts, view=None, sky=None):
    """Colour, slopes across and up the picture, roughness and mirrored sky of points of the ground.

    `x`, `y` is the place, `lie` the same with y unrolled where the ground falls (`y` itself elsewhere); `fields` holds z, water, wet, fresh, burn and how far
    feet and wheels may press; `ruts` the tracks' lays as read from the floor's grid. `view` is the way from the eye, `sky(x, y)` what stands above in the clouds.
    """
    z, level, wet, fresh, burn, firm = (fields[..., k] for k in range(6))
    per = POINTS / TILE
    # EARTH, in two lays of other size, and dug earth where a spade was or the field is torn.
    other = soft(patches(x, lie, 240, 81), -0.25, 0.25)
    a = read(made["trod"], x * per, lie * per)
    b = read(made["trod"], (x + 171) * per / 1.31, (lie + 293) * per / 1.31)
    b = b * np.array((1.31, 1, 1, 1, 1, 1, 1, 1))
    e = a * (1 - other[..., None]) + b * other[..., None]
    torn = np.clip(np.maximum(fresh, 0.50 * soft(patches(x, lie, 210, 82), 0.15, 0.60) * firm), 0, 1)
    c = read(made["dug"], x * per / 0.9, lie * per / 0.9)
    k = np.clip(torn * 1.15, 0, 1)[..., None]
    e = e * (1 - k) + c * k
    h, gx, gy, dark = e[..., 0], e[..., 1], e[..., 2], e[..., 3]
    hollow, t24, t4, t1 = e[..., 4], a[..., 5], a[..., 6], a[..., 7]
    # THE WHEELS press the earth flat and squeeze it up.
    for lay in ruts:
        d, sx, sy, cos, sin, power = (lay[..., i] for i in range(6))
        on = power > 0.01
        if not on.any():
            continue
        along = (np.arctan2(sin[on], cos[on]) / (2 * np.pi)) % 1 * RUT_LONG
        r = np.zeros((*x.shape, 6), np.float32)
        r[on] = read(made["rut"], (d[on] + RUT_WIDE / 2) * 2, along, wrap=True)
        p = power * firm
        flat = np.clip(r[..., 5] * p, 0, 1) * 0.85
        # A GROOVE IS A DITCH: long stretches of it stand full, others have run dry.
        level = level + np.clip(p, 0, 1) * soft(np.abs(d), 24, 9) * 3.2 * soft(patches(x, lie, 250, 86), 0.0, 0.5)
        gain = p * r[..., 0]
        across = p * r[..., 1]
        long = p * r[..., 2]
        h = h * (1 - flat) + gain
        gx = gx * (1 - flat) + across * sx - long * sy
        gy = gy * (1 - flat) + across * sy + long * sx
        facing = TO_SUN[0] * sx + TO_SUN[1] * sy
        fall = np.where(facing > 0, r[..., 3], r[..., 4]) * np.clip(np.abs(facing) * 1.6, 0, 1) * np.clip(p * 1.3, 0, 1)
        dark = 1 - (1 - dark * (1 - flat)) * (1 - fall)
        hollow = hollow * (1 - flat) + gain / 4.5
    # THE BOOTS, lay upon lay: in each the four squares round the point are asked.
    steps = floor["steps"]
    for lay in range(len(steps.squares)):
        u, v = (x - steps.low[0]) / STEP - 0.5, (y - steps.low[1]) / STEP - 0.5
        i0, j0 = np.floor(u).astype(int), np.floor(v).astype(int)
        for di in (0, 1):
            for dj in (0, 1):
                i, j = i0 + di, j0 + dj
                high, wide = steps.squares.shape[1:3]
                ok = (i >= 0) & (j >= 0) & (i < wide) & (j < high)
                s = steps.squares[lay, np.clip(j, 0, high - 1), np.clip(i, 0, wide - 1)]
                px = x - steps.low[0] - i * STEP - s[..., 0] + STEP / 2
                py = y - steps.low[1] - j * STEP - s[..., 1] + STEP / 2
                ok &= (s[..., 3] > 0) & (px > 0.2) & (py > 0.2) & (px < STEP - 0.2) & (py < STEP - 0.2)
                if not ok.any():
                    continue
                which = s[ok][:, 2].astype(int)
                fine = ACROSS / STEP
                t = read(made["prints"], which % 8 * ACROSS + px[ok] * fine, which // 8 * ACROSS + py[ok] * fine, wrap=False)
                p = s[ok][:, 3] * firm[ok] * (1 - 0.75 * np.clip(torn[ok], 0, 1))
                flat = np.clip(t[:, 4] * (0.35 + 0.65 * p), 0, 1) * np.clip(p * 2.5, 0, 1)
                h[ok] = h[ok] * (1 - flat) + p * DEEP * t[:, 0]
                gx[ok] = gx[ok] * (1 - flat) + p * DEEP * t[:, 1]
                gy[ok] = gy[ok] * (1 - flat) + p * DEEP * t[:, 2]
                dark[ok] = 1 - (1 - dark[ok] * (1 - flat)) * (1 - np.clip(t[:, 3] * np.clip(p * 1.6, 0, 1), 0, 1))
                hollow[ok] = hollow[ok] * (1 - flat) + p * np.where(t[:, 0] > 0, 1.6, 0.8) * t[:, 0]
    depth = level - z - h
    n24, n4, n1 = 0.5 + 0.105 * t24, 0.5 + 0.105 * t4, 0.5 + 0.105 * t1
    wide = 0.5 + 0.36 * patches(x, lie, 230, 84)
    # COLOUR: as the approved pictures' mud (`war_field_looks.ground`).
    dry = mix(MUD[1], MUD[2], np.clip(fit(wide, 0.30, 0.70, 0, 0.55) + fit(n24, 0.32, 0.68, -0.15, 0.55), 0, 1))
    dry = mix(dry, MUD[1] * 0.62, fit(n4, 0.53, 0.72, 0, 0.75))
    dry = mix(dry, np.array((0.205, 0.192, 0.172)), fit(n1, 0.60, 0.70) * 0.5)
    dug = mix(np.array((0.038, 0.029, 0.021)), np.array((0.108, 0.085, 0.062)), np.clip(fit(n24, 0.35, 0.65, 0, 0.6) + fit(n4, 0.35, 0.65, -0.1, 0.4) + 0.25 * np.clip(hollow, -1, 1), 0, 1))
    colour = mix(dry, dug, np.clip(fresh, 0, 1) * 0.80)
    colour = mix(colour, MUD[2] * 1.45, fit(hollow, 0.06, 0.8) * 0.48)
    colour = mix(colour, MUD[0], fit(hollow, -0.08, -0.95) * 0.42)
    shore = np.clip(1 - np.maximum(-depth, 0) / 4.5, 0, 1) ** 1.5
    damp = soft(wet + 0.60 * shore - 0.14 * hollow + fit(n24, 0.3, 0.7, -0.20, 0.20) + fit(n4, 0.3, 0.7, -0.10, 0.10), 0.22, 0.78)
    colour = mix(colour, mix(MUD[0] * 0.80, MUD[1], fit(n24, 0.35, 0.68, 0, 0.5)), damp * 0.92)
    ragged = soft(burn + fit(n24, 0.3, 0.7, -0.26, 0.26) + fit(n4, 0.3, 0.7, -0.12, 0.12), 0.34, 0.62)
    coal = mix(np.array((0.0065, 0.006, 0.0055)), np.array((0.034, 0.031, 0.029)), fit(n4, 0.42, 0.68))
    coal = mix(coal, np.array((0.215, 0.208, 0.200)), fit(0.5 + 0.1 * b[..., 5], 0.60, 0.70) * 0.6)
    colour = mix(colour, coal, ragged * 0.93)
    # WATER is brown and thick.
    water = soft(depth, 0.0, 0.25)
    pool = mix(np.array((0.060, 0.049, 0.038)), np.array((0.021, 0.018, 0.0155)), fit(depth, 0, 3.5))
    pool = mix(pool, np.array((0.125, 0.113, 0.098)), soft(0.5 + 0.1 * b[..., 5] + 0.03 * b[..., 6], 0.50, 0.85) * 0.25)
    colour = mix(colour, pool, water)
    colour = colour * np.array((1.06, 1.0, 0.91))
    # SHADE OF WHAT THE PICTURES RAISE takes the sun's part of the light, not the sky's.
    colour = colour * (1 - 0.42 * dark * (1 - water))[..., None]
    rough = fit(n4, 0.3, 0.7, 0.78, 1.0) * (1 - damp) + fit(n4, 0.32, 0.68, 0.40, 0.70) * damp
    rough = rough * (1 - water) + 0.07 * water
    keep = 1 - water
    mirrored = np.zeros_like(colour)
    if view is not None:
        # THE SKY IN THE WATER: our own clouds, looked up where the mirrored line meets them, so they slide as the camera moves.
        share = 0.02 + 0.98 * (1 - np.clip(-view[..., 2], 0, 1)) ** 5
        t = 2600.0 / np.maximum(-view[..., 2], 0.2)
        shine = np.maximum(water, 0.10 * damp)
        mirrored = sky(x + view[..., 0] * t, y + view[..., 1] * t) * (share * shine)[..., None]
    return colour, gx * keep, gy * keep, rough, mirrored, depth


def pictures():
    return {"trod": earth(False), "dug": earth(True), "prints": prints(), "rut": rut()}
