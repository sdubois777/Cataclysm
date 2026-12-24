"""What the pictures of the Void's skills are put together from: wet black flesh, arms with suckers, eyes, mouths, tears, holes, threads, shards.

The measure is our own Voidling: glossy black, teeth of pale bone, deep violet only far inside or at an edge. No pink, no red, no thin violet line.
"""

from __future__ import annotations

import functools

import numpy as np
import skillpic_grave as g
import skillpic_scenes as s
from field import Ball, Field, noise, ridges, spline, tube_mesh
from skillpic_demonic import frame, light, stone_floor

bpy, kit = s.bpy, s.kit
VIOLET = (0.155, 0.040, 1.0)


# stuffs ---------------------------------------------------------------------------------------------------------------------------------------


def wet(bright=1.0, bumps=0.28, deep=0.0):
    """The skin of the Void; with `deep` its layer "deep" says where violet light comes out of it."""
    # ONE MATERIAL FOR ALL THAT IS ALIKE in a scene: some pictures have a hundred arms.
    name = f"wet_{bright}_{bumps}_{deep}"
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    n = kit.Nodes(name)
    fine, wide = n.noise(0.9, 5, 0.6), n.noise(5, 5, 0.6)
    c = n.mix([k * bright for k in (0.0050, 0.0044, 0.0058)], [k * bright for k in (0.030, 0.023, 0.032)], n.fit(wide, 0.36, 0.66))
    height = n.math("ADD", n.math("MULTIPLY", fine, 0.35), wide)
    n.set(Base_Color=c, Roughness=n.fit(fine, 0.3, 0.7, 0.10, 0.26), Specular_IOR_Level=0.85, Normal=n.bump(height, bumps))
    if deep:
        n.set(Emission_Color=VIOLET, Emission_Strength=n.math("MULTIPLY", n.layer("deep"), deep))
    return n.material


def bone():
    n = kit.Nodes("tooth")
    fine = n.noise(1.2, 5, 0.6)
    c = n.mix((0.32, 0.255, 0.165), (0.70, 0.64, 0.50), n.fit(fine, 0.32, 0.66))
    c = n.mix(c, (0.085, 0.050, 0.045), n.fit(n.layer("root"), 0.55, 1.0, 0, 0.9))
    n.set(Base_Color=c, Roughness=0.32, Specular_IOR_Level=0.5, Normal=n.bump(fine, 0.06))
    return n.material


def inner_light(strength=5.0, size=9.0):
    """What one sees far inside: slow violet clouds with black between them."""
    n = kit.Nodes("inner_light")
    cloud = n.math("MULTIPLY", n.fit(n.noise(size, 5, 0.62, twist=1.5), 0.40, 0.68), n.math("ADD", 0.08, n.layer("deep")))
    n.set(Base_Color=(0.004, 0.002, 0.008), Roughness=0.5, Emission_Color=n.mix((0.075, 0.016, 0.62), (0.30, 0.13, 1.0), cloud), Emission_Strength=n.math("MULTIPLY", cloud, strength))
    return n.material


def shard_stuff(glow=1.6):
    n = kit.Nodes("void_shard")
    fine = n.noise(3, 5, 0.6)
    n.set(Base_Color=n.mix((0.006, 0.005, 0.009), (0.035, 0.028, 0.050), n.fit(fine, 0.35, 0.65)), Roughness=0.08, Specular_IOR_Level=0.95, Normal=n.bump(fine, 0.05), Emission_Color=VIOLET, Emission_Strength=n.math("MULTIPLY", s.worn_edge(n), glow))
    return n.material


def void_stone():
    """The floor of the Void: dark grey stone, a little violet in it."""
    n = kit.Nodes("void_stone")
    fine, wide = n.noise(1.4, 7, 0.72), n.noise(14, 5, 0.6)
    c = n.mix((0.016, 0.015, 0.018), (0.056, 0.052, 0.061), n.fit(n.math("ADD", n.math("MULTIPLY", wide, 0.5), n.math("MULTIPLY", fine, 0.5)), 0.36, 0.64))
    c = n.mix(c, (0.012, 0.010, 0.014), n.layer("deep"))
    slime = n.layer("slime")
    c = n.mix(c, (0.010, 0.008, 0.012), slime)
    n.set(Base_Color=c, Roughness=n.fit(slime, 0, 1, 0.80, 0.16), Specular_IOR_Level=n.fit(slime, 0, 1, 0.25, 0.70), Normal=n.bump(fine, 0.25), Emission_Color=VIOLET, Emission_Strength=n.math("MULTIPLY", n.layer("hot"), 6.0))
    n.set(Alpha=n.math("SUBTRACT", 1.0, n.layer("gone")))
    return n.material


# arms and threads -----------------------------------------------------------------------------------------------------------------------------


def arm(points, thick, *, tip=0.06, suckers=True, inward=None, big=1.0, count=150, seed=1, material=None, swell=0.10):
    """A thick wet arm along a line: `thick` at its root, `tip` of that at its end. `inward` is a place or a way its suckers look to."""
    line = spline(np.asarray(points, float), count)
    t = np.linspace(0, 1, count)
    r = thick * (tip + (1 - tip) * (1 - t) ** 0.85)
    corners, faces, _ = tube_mesh(line, r, 26)
    middle = np.r_[np.repeat(np.arange(count), 26), 0, count - 1]
    away = corners - line[middle]
    away /= np.linalg.norm(away, axis=1, keepdims=True) + 1e-9
    lump = swell * noise(corners, 0.9 * thick + 1, seed) + 0.6 * swell * (ridges(corners * 1.0, 1.5 * thick + 1, seed + 3) - 0.6)
    corners = corners + away * (lump * r[middle])[:, None]
    skin = material or wet()
    kit.new_mesh("arm", corners, faces).data.materials.append(skin)
    if not suckers:
        return line, r
    way = np.gradient(line, axis=0)
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    gone = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    q, ring, parts, hollows, total, dark = gone[-1] * 0.05, np.linspace(0, 2 * np.pi, 15), [], [], 0, 0
    row = 0
    all_faces, all_dark = [], []
    while q < gone[-1] * 0.965:
        i = int(np.searchsorted(gone, q))
        i = min(i, count - 1)
        aim = (np.asarray(inward, float) - line[i]) if inward is not None and np.ndim(inward) and np.linalg.norm(inward) > 1.5 else np.asarray(inward if inward is not None else (0, -1.0, 0), float)
        aim = aim - way[i] * (aim @ way[i])
        aim /= np.linalg.norm(aim) + 1e-9
        side = np.cross(way[i], aim)
        out = aim * 0.90 + side * (0.42 if row % 2 else -0.42)
        out /= np.linalg.norm(out)
        one = way[i]
        two = np.cross(out, one)
        size = r[i] * 0.42
        spot = line[i] + out * r[i] * 0.95
        c, f, _ = tube_mesh(spot + size * (np.cos(ring)[:, None] * one + np.sin(ring)[:, None] * two) + out * size * 0.28, np.full(15, size * 0.36), 8)
        parts.append(c)
        all_faces += [tuple(k + total for k in face) for face in f]
        total += len(c)
        c, f, _ = tube_mesh(spot + np.linspace(-0.12, 0.12, 3)[:, None] * size * out, np.full(3, size * 0.85), 12)
        hollows.append(c)
        all_dark += [tuple(k + dark for k in face) for face in f]
        dark += len(c)
        q += max(size * 1.55, gone[-1] / 160)
        row += 1
    kit.new_mesh("suckers", np.concatenate(parts), all_faces).data.materials.append(s.cloth((0.040, 0.034, 0.044), (0.115, 0.098, 0.125), 0.05) if material is None else skin)
    kit.new_mesh("hollows", np.concatenate(hollows), all_dark).data.materials.append(skin)
    return line, r


def thread(a, b, thick=0.6, sag=3.0, seed=0, material=None, beads=True):
    """A wet black string that is stretched from `a` to `b`, thicker where it holds on, with drops on it."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    t = np.linspace(0, 1, 70)
    p = a + (b - a) * t[:, None] - np.array((0, 0, 1.0)) * (sag * np.sin(np.pi * t))[:, None]
    p = p + 0.6 * thick * np.stack([noise(np.stack((t * 7, 0 * t + seed, 0 * t + k), 1), 1.0, k) for k in range(3)], 1)
    r = thick * (0.42 + 2.2 * np.exp(-t / 0.05) + 2.2 * np.exp(-(1 - t) / 0.05))
    if beads:
        rng = np.random.default_rng(seed)
        for spot in rng.uniform(0.12, 0.88, 4):
            r = r + thick * rng.uniform(0.3, 0.9) * np.exp(-(((t - spot) / 0.018) ** 2))
    c, f, _ = tube_mesh(p, r, 10)
    kit.new_mesh("thread", c, f).data.materials.append(material or wet(1.2, 0.05))


def slime(rng, places, longs, thick, material=None):
    """Drops that hang down from places on something."""
    material = material or wet(1.1, 0.05)
    for spot, long in zip(places, longs, strict=True):
        t = np.linspace(0, 1, 24)
        r = thick * rng.uniform(0.7, 1.25) * np.interp(t, (0, 0.12, 0.6, 0.86, 0.95, 1), (1.5, 0.7, 0.34, 0.85, 0.75, 0.1))
        c, f, _ = tube_mesh(np.asarray(spot, float) - np.outer(t, (0, 0, long)), r, 10)
        kit.new_mesh("drop", c, f).data.materials.append(material)


def splash(rng, foot, ways, reach, thick, material=None, fall=0.35):
    """Strings and drops of slime thrown out from a place."""
    material = material or wet(1.1, 0.05)
    for way in ways:
        way = np.asarray(way, float) / np.linalg.norm(way)
        far = reach * rng.uniform(0.5, 1.1)
        t = np.linspace(0, 1, 30)
        p = np.asarray(foot, float) + np.outer(t, way * far) - np.outer(t**2, (0, 0, far * fall))
        r = thick * rng.uniform(0.6, 1.2) * np.interp(t, (0, 0.3, 0.72, 0.9, 1), (1.3, 0.55, 0.26, 0.95, 0.08))
        c, f, _ = tube_mesh(p + 0.5 * thick * noise(p, 5 * thick, 3)[:, None], r, 10)
        kit.new_mesh("splash", c, f).data.materials.append(material)


# eyes and mouths ------------------------------------------------------------------------------------------------------------------------------


@functools.cache
def _lid(open_):
    """The flesh round an eye of size 1 that looks to -y."""
    f = Field((-1.9, -1.45, -1.7), (1.9, 1.2, 1.7), 0.055)
    f.add(Ball((0, 0.05, 0), (1.20, 1.14, 1.14)), 0.1)
    f.add(Ball((0, 0.45, 0), (1.62, 0.70, 1.42)), 0.45)
    # THE BROW and the fold under it.
    f.add(Ball((0, -0.45, 0.80), (1.05, 0.62, 0.30), (18, 0, 0)), 0.25)
    f.cut(Ball((0, -1.10, 0.02), (1.02, 0.86, 0.72 * open_ + 0.02), (0, 7, 0)), 0.10)
    f.cut(Ball((0, 0, 0), 1.0), 0.02)
    corners, faces = kit.quads_of(f)
    away = f.slope(corners)
    corners = corners + away * (0.050 * (ridges(corners * (0.55, 1, 1.9), 0.55, 4) - 0.6))[:, None]
    return corners, faces


def eye(place, way, size, *, open_=1.0, lid=True, turn=0.0, glow=1.0, slit=0.17, skin=None, look=None):
    """The Voidling's eye: violet, with an upright slit. `way` is where the lids face, `look` where the ball looks."""
    place, way = np.asarray(place, float), np.asarray(way, float) / np.linalg.norm(way)
    a = np.radians(turn)
    turned = frame(_up_of(way, a), np.cross(-way, _up_of(way, a)))
    if look is None:
        look = turned
    else:
        look = np.asarray(look, float) / np.linalg.norm(look)
        look = frame(_up_of(look, a), np.cross(-look, _up_of(look, a)))
    # THE BALL: rings round its line of sight.
    b, q = np.radians(np.linspace(0, 178, 64)), np.linspace(0, 2 * np.pi, 72, endpoint=False)
    ball = np.stack((np.outer(np.sin(b), np.cos(q)), np.outer(-np.cos(b), np.ones(72)), np.outer(np.sin(b), np.sin(q))), -1)
    ball[..., 1] -= 0.10 * np.exp(-((np.degrees(b) / 30) ** 2))[:, None]
    c = ball.reshape(-1, 3)
    k = np.arange(63 * 72).reshape(63, 72)
    faces = np.stack((k, np.roll(k, -1, 1), np.roll(k, -1, 1) + 72, k + 72), -1).reshape(-1, 4)
    off = np.hypot(c[:, 0], c[:, 2])
    front = c[:, 1] < 0
    iris = np.clip((0.66 - off) / 0.05, 0, 1) * front
    rim = np.exp(-(((off - 0.63) / 0.055) ** 2)) * front
    pupil = np.clip((slit * np.sqrt(np.clip(1 - (c[:, 2] / 0.60) ** 2, 0, 1)) - np.abs(c[:, 0])) / 0.035 + 0.5, 0, 1) * front
    spokes = 0.5 + 0.5 * noise(np.stack((np.arctan2(c[:, 2], c[:, 0]) * 7, off * 1.6, 0 * off), 1), 0.5, 2)
    thing = kit.new_mesh("ball", c * size @ look.T + place, faces)
    thing.data.materials.append(eye_stuff(glow))
    s.known_there(thing, iris=iris, rim=rim, pupil=pupil, spokes=np.clip(spokes, 0, 1), near=np.clip(1 - off / 0.62, 0, 1) * front)
    if lid:
        c, f = _lid(round(open_, 2))
        kit.new_mesh("lid", c * size @ turned.T + place, f).data.materials.append(skin or wet())


def _up_of(way, a):
    """The upward way of an eye that looks along `way`, leant sideways by `a`."""
    up = np.array((0, 0, 1.0)) if abs(way[2]) < 0.95 else np.array((0, 1.0, 0))
    up = up - way * (up @ way)
    up /= np.linalg.norm(up)
    return up * np.cos(a) + np.cross(way, up) * np.sin(a)


def eye_stuff(glow=1.0):
    n = kit.Nodes("eye")
    iris, rim, pupil, spokes, near = (n.layer(k) for k in ("iris", "rim", "pupil", "spokes", "near"))
    white = n.mix((0.115, 0.095, 0.120), (0.030, 0.020, 0.040), n.fit(n.noise(0.9, 5, 0.6), 0.42, 0.66))
    violet = n.mix((0.055, 0.016, 0.26), (0.26, 0.14, 0.80), n.math("MULTIPLY", spokes, n.fit(near, 0, 0.8, 1.0, 0.55)))
    c = n.mix(n.mix(white, violet, iris), (0.012, 0.004, 0.035), n.math("MULTIPLY", rim, 0.8))
    c = n.mix(c, (0.001, 0.001, 0.002), pupil)
    shine = n.math("MULTIPLY", n.math("MULTIPLY", iris, n.math("SUBTRACT", 1.0, pupil)), n.math("ADD", 0.12, n.math("MULTIPLY", spokes, 0.9)))
    n.set(Base_Color=c, Roughness=0.05, Specular_IOR_Level=0.9, Emission_Color=n.mix((0.10, 0.025, 0.85), (0.34, 0.16, 1.0), near), Emission_Strength=n.math("MULTIPLY", shine, 1.5 * glow))
    return n.material


@functools.cache
def _tooth(seed):
    """A tooth of length 1 along +z, bent toward +x, its root at the origin."""
    t = np.linspace(-0.08, 1, 22)
    line = np.stack((0.16 * np.clip(t, 0, 1) ** 2, 0 * t, t), 1)
    r = 0.125 * np.interp(t, (-0.08, 0.05, 0.35, 0.75, 1), (0.9, 1.0, 0.82, 0.42, 0.02))
    c, f, _ = tube_mesh(line, r, 14, 0.78)
    c = c + 0.012 * noise(c * (1, 1, 0.3), 0.10, seed)[:, None] * (1, 1, 0)
    return c, f, np.clip(1 - c[:, 2] / 0.30, 0, 1)


def mouth(place, way, wide, high=None, *, up=None, rings=4, count=30, long=0.42, lip=0.16, light_=4.0, deep=1.5, seed=1, gape=None, skin=None, closed=0.0):
    """A face-less mouth that opens along `way`: a lip of flesh, rings of bone teeth one behind the other, violet light far down.

    `wide` and `high` are its half sizes; `gape(angle)` changes the distance from the middle; `closed` 0 to 1 lets the teeth meet."""
    high = high or wide
    place, way = np.asarray(place, float), np.asarray(way, float) / np.linalg.norm(way)
    up = _up_of(way, 0.0) if up is None else np.asarray(up, float)
    turned = frame(up, np.cross(-way, up))
    side, out, up = turned[:, 0], -turned[:, 1], turned[:, 2]
    size = min(wide, high)
    rng = np.random.default_rng(seed)

    def edge(a, share=1.0, back=0.0):
        m = share * (gape(a) if gape else 1.0)
        return place + np.multiply.outer(np.cos(a) * m, side) * wide + np.multiply.outer(np.sin(a) * m, up) * high - np.multiply.outer(np.ones_like(a) * back, out)
    a = np.linspace(0, 2 * np.pi, 220)
    skin = skin or wet()
    # THE LIP: two uneven rolls of flesh, the inner one is the gum.
    for share, back, thick, k in ((1.10, 0.0, lip * size, 0), (0.99, 0.10 * size, 0.62 * lip * size, 5), (1.20, 0.16 * size, 0.95 * lip * size, 9)):
        p = edge(a, share, back)
        r = thick * (1 + 0.20 * noise(p, size * 0.5, seed + k) + 0.10 * noise(p, size * 0.16, seed + k + 1))
        p[-1], r[-1] = p[0], r[0]
        c, f, _ = tube_mesh(p, r, 22)
        c = c + (c - place) / size * (0.035 * size * noise(c, size * 0.13, seed + k + 2))[:, None]
        kit.new_mesh("lip", c, f).data.materials.append(skin)
    # THE THROAT: a funnel that narrows, black at the rim and violet at its end.
    q = np.linspace(0, 1, 40)
    share = np.interp(q, (0, 0.3, 0.75, 1), (1.02, 0.86, 0.60, 0.02))
    net = np.stack([edge(a, m, b) for m, b in zip(share, q * deep * size, strict=True)])
    net = net + (net - place) * (0.05 * (ridges(net * (1, 1, 1), size * 0.3, seed + 3) - 0.6))[..., None]
    n = np.arange(net.shape[0] * net.shape[1]).reshape(net.shape[:2])
    thing = kit.new_mesh("throat", net.reshape(-1, 3), np.stack((n[:-1, :-1], n[:-1, 1:], n[1:, 1:], n[1:, :-1]), -1).reshape(-1, 4))
    thing.data.materials.append(inner_light(light_, size * 0.42))
    s.known_there(thing, deep=np.repeat(np.clip((q - 0.35) / 0.4, 0, 1), net.shape[1]))
    if light_:
        light(place - out * size * deep * 0.62, 55 * size**2 * light_ / 4, size * 0.3, (0.24, 0.08, 1.0))
    # THE TEETH.
    parts, faces, roots, total = [], [], [], 0
    for ring in range(rings):
        many = int(count * (1 - 0.13 * ring))
        for k in range(many):
            b = 2 * np.pi * (k + 0.5 * (ring % 2) + rng.uniform(-0.13, 0.13)) / many
            m, back = 0.97 - 0.10 * ring, (0.12 + 0.25 * ring) * size
            root = edge(np.array(b), m, back)
            inward = place - out * back - root
            room = np.linalg.norm(inward)
            lean = inward / room + out * (0.10 - 0.18 * ring + 0.10 * closed) + rng.normal(0, 0.06, 3)
            t, f, dark = _tooth(int(rng.integers(5)))
            tall = min(long * size * (1 - 0.13 * ring) * (1 + 0.9 * closed), 0.94 * room) * rng.uniform(0.85, 1.14)
            c = t * tall * (min(1.0, 0.62 + 6.5 / count * 0.9), 1, 1) @ frame(lean, -out).T + root
            parts.append(c)
            faces += [tuple(i + total for i in face) for face in f]
            roots.append(dark)
            total += len(c)
    thing = kit.new_mesh("teeth", np.concatenate(parts), faces)
    thing.data.materials.append(bone())
    s.known_there(thing, root=np.concatenate(roots))


# tears, holes, floors -------------------------------------------------------------------------------------------------------------------------


def tear(line, widths, *, front=(0, -1.0, 0), lip=0.9, strands=9, seed=1, light_=7.0, size=8.0):
    """A slit in the air along `line`: wet, ragged black edges, violet light behind, strings of slime between the edges."""
    line = spline(np.asarray(line, float), 140)
    t = np.linspace(0, 1, 140)
    wide = np.interp(t, np.linspace(0, 1, len(widths)), widths)
    way = np.gradient(line, axis=0)
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    front = np.asarray(front, float) / np.linalg.norm(front)
    side = np.cross(way, front)
    side /= np.linalg.norm(side, axis=1, keepdims=True)
    rng = np.random.default_rng(seed)
    skin = wet(1.0, 0.2)
    sides = {}
    for sign in (-1, 1):
        rag = 1 + 0.20 * noise(line + 50 * sign, 7, seed) + 0.13 * noise(line + 50 * sign, 2.4, seed + 1)
        sides[sign] = line + side * (sign * wide * rag)[:, None]
        r = lip * np.interp(t, (0, 0.10, 0.5, 0.9, 1), (0.25, 0.8, 1.15, 0.8, 0.25)) * (1 + 0.40 * noise(line + 20 * sign, 3.0, seed + 2))
        for off, m in ((0.0, 1.0), (0.9, 1.25)):
            c, f, _ = tube_mesh(sides[sign] + side * sign * off * r[:, None] - front * off * 0.8 * lip, r * m, 14)
            c = c + (0.22 * lip * noise(c, 1.7 * lip, seed + 4))[:, None] * front
            kit.new_mesh("lip", c, f).data.materials.append(skin)
        # RAGS of the torn air stand off from the edge.
        for i in rng.integers(6, 134, 26):
            out = side[i] * sign + way[i] * rng.uniform(-0.9, 0.9) + front * rng.uniform(-0.3, 0.5)
            long = lip * rng.uniform(2.0, 5.5) * (0.4 + wide[i] / max(widths))
            q = np.linspace(0, 1, 14)
            p = sides[sign][i] + np.outer(q, out * long) + np.outer(q**2, way[i] * long * rng.uniform(-0.5, 0.5))
            c, f, _ = tube_mesh(p, lip * np.interp(q, (0, 0.3, 1), (0.95, 0.5, 0.04)), 9)
            kit.new_mesh("rag", c, f).data.materials.append(skin)
    net = np.stack([line + side * (wide * u)[:, None] - front * lip * (2.2 + 9 * (1 - u * u)) for u in np.linspace(-1.05, 1.05, 24)])
    k = np.arange(24 * 140).reshape(24, 140)
    thing = kit.new_mesh("behind", net.reshape(-1, 3), np.stack((k[:-1, :-1], k[:-1, 1:], k[1:, 1:], k[1:, :-1]), -1).reshape(-1, 4))
    thing.data.materials.append(inner_light(light_, size))
    s.known_there(thing, deep=np.outer(1 - 0.55 * np.linspace(-1, 1, 24) ** 2, np.ones(140)).ravel())
    for _ in range(strands):
        i = int(rng.integers(12, 128))
        j = int(np.clip(i + rng.integers(-9, 10), 4, 135))
        thread(sides[-1][i], sides[1][j], lip * rng.uniform(0.22, 0.42), lip * 0.6, int(rng.integers(99)), skin)
    return sides


def floor(middle, half, *, extra=None, slime_=None, hot=None, level=0.0, step=0.6, cell=16.0, seed=4, crack=0.5, open_=None):
    """The Void's stone floor; `extra(x, y)` bends it, `slime_(x, y)` says where it is wet and black, `open_(x, y)` is 1 where there is none."""
    def gone(x, y):
        rim = np.clip((np.hypot((x - middle[0]) / half[0], (y - middle[1]) / half[1]) - 0.72) / 0.26, 0, 1)
        return np.maximum(rim, open_(x, y)) if open_ else rim
    thing = stone_floor(middle, half, level, seed, crack, hot, step, cell, void_stone(), gone)
    c = np.empty(len(thing.data.vertices) * 3, np.float32)
    thing.data.vertices.foreach_get("co", c)
    c = c.reshape(-1, 3)
    if extra:
        c[:, 2] += extra(c[:, 0], c[:, 1])
        thing.data.vertices.foreach_set("co", c.ravel())
        thing.data.update()
    s.known_there(thing, slime=np.clip(slime_(c[:, 0], c[:, 1]), 0, 1) if slime_ else np.zeros(len(c)))
    return thing


def hole(place, reach, *, deep=1.9, folds=13, light_=6.0, seed=1, flat=1.0, rim=0.10):
    """A round black throat in the floor with folds going down and violet light far below."""
    place = np.asarray(place, float)
    q, a = np.linspace(0, 1, 90), np.linspace(0, 2 * np.pi, 300)
    share = np.interp(q, (0, 0.10, 0.20, 0.5, 0.8, 1), (1.34, 1.10, 0.98, 0.72, 0.52, 0.40))
    down = np.interp(q, (0, 0.10, 0.20, 0.5, 0.8, 1), (-0.02, 0.06, 0.02, -0.55, -1.25, -deep))
    phase = 1.7 * q[:, None]
    fold = 1 + (0.055 + 0.075 * q[:, None]) * np.sin(folds * a + 2.2 * phase) * np.clip(q[:, None] * 6, 0, 1) + 0.05 * np.sin(3 * a + seed)
    at = np.stack((np.cos(a) * share[:, None] * fold, np.sin(a) * share[:, None] * fold * flat, np.repeat(down[:, None], 300, 1)), -1) * reach
    at[..., 2] += rim * reach * 0.5 * noise(at, reach * 0.25, seed) * (q[:, None] < 0.3)
    k = np.arange(90 * 300).reshape(90, 300)
    thing = kit.new_mesh("hole", at.reshape(-1, 3) + place, np.stack((k[:-1, :-1], k[:-1, 1:], k[1:, 1:], k[1:, :-1]), -1).reshape(-1, 4))
    thing.data.materials.append(wet(1.0, 0.18, light_ * 0.5))
    s.known_there(thing, deep=np.repeat(np.clip((q - 0.72) / 0.28, 0, 1) ** 2, 300))
    c, f, _ = tube_mesh(place + np.array((0, 0, -deep * reach * 1.03)) + np.linspace(-1, 1, 3)[:, None] * (0, 0, 0.02 * reach), np.full(3, reach * 0.44), 40)
    thing = kit.new_mesh("below", c, f)
    thing.data.materials.append(inner_light(light_, reach * 0.3))
    s.known_there(thing, deep=np.ones(len(c)))
    light(place + (0, 0, -deep * reach * 0.72), 26 * reach**2 * light_ / 6, reach * 0.25, (0.24, 0.08, 1.0))


def lights(at, far, key=1.0, violet=0.55, behind=1.0):
    """The upper left light of all pictures, and violet from behind and below: a wet black form needs its edges seen. A wet floor needs little `behind`,
    because it mirrors that lamp and turns white."""
    kit.lamp(kit.Vector(at) + kit.Vector((-0.85, -0.75, 1.0)) * far, at, far * 0.40, 30 * (far / 100) ** 2 * key, (0.93, 0.95, 1.0))
    kit.lamp(kit.Vector(at) + kit.Vector((0.95, 0.35, -0.25)) * far, at, far * 0.55, 34 * (far / 100) ** 2 * violet, (0.26, 0.12, 1.0))
    kit.lamp(kit.Vector(at) + kit.Vector((-0.25, 1.0, 0.95)) * far, at, far * 0.7, 32 * (far / 100) ** 2 * key * behind, (0.62, 0.62, 0.86))
    kit.background((0.40, 0.38, 0.52), 0.07)


def lump(field, *, turn=None, place=(0, 0, 0), wrinkle=(0.5, 6.0), material=None, layers=None):
    """A body of wet flesh from a field."""
    return s.solid("lump", field, material or wet(), wrinkle, turn, place, layers)


def dark_body(pose, turn=None, place=(0, 0, 0), big=1.0, bright=1.0):
    return g.dark_enemy(pose, turn, place, big, bright)
