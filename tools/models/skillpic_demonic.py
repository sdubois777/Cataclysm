"""The pictures of the skill bar for Demonic's Axe, Fist and Greataxe, and the quiet ones of the basic attacks. `skillpic_scenes.py` renders them.

Of a weapon's five skills two at most have large orange fire. The others live from the form, dark stone, iron, dark red and black smoke, with thin
deep light. The bodies are finished files of `person_models.py` and `skillpic_imp.py`; SKILLPIC_BODIES names their folder.
"""

from __future__ import annotations

import numpy as np
import skillpic_scenes as s
import skillpic_shapes as shapes
from field import Ball, Field, _rotation, noise, ridges, spline, tube_mesh

bpy, kit = s.bpy, s.kit
BLOOD_RED = (1.0, 0.045, 0.006)


# what the pictures are put together from ------------------------------------------------------------------------------------------------------


def person(pose, turn=None, place=(0, 0, 0)):
    """The dressed person in a pose; it gives the things and where each fist holds a weapon."""
    turn = np.eye(3) if turn is None else np.asarray(turn, float)
    things = s.put_body("person_" + pose, turn, place)
    group = next((k for k in bpy.data.collections if k.name.startswith("person") and "grip_r" in k), None)
    grips = {}
    for side in ("l", "r") if group else ():
        q = np.array(group["grip_" + side])
        grips[side] = turn @ q[:9].reshape(3, 3), turn @ q[9:] + np.asarray(place, float)
    return things, grips


def imp(pose, turn, place, big=1.0):
    return s.put_body("imp_" + pose, np.asarray(turn, float) * big, place)


def weapon(fields, turn, place, big=1.0, *, glow=None, fuel=None, bright=2.0, edge=(0.75, 0.70, 0.66), heat=9.0):
    """An axe or a greataxe: `glow` says where the iron is hot and `fuel` where it burns behind and in front."""
    head, iron, shaft = fields
    turn = np.asarray(turn, float) * big

    def layers(c):
        out = {}
        if glow:
            out["glow"] = glow(c)
        if fuel:
            out["fuel_back"], out["fuel_front"] = fuel(c)
        return out
    s.solid("head", head, s.black_steel(bright, edge, heat if glow else 0.0), (0.05, 1.6), turn, place, layers)
    s.solid("iron", iron, s.black_steel(bright * 0.8), (0.03, 1.4), turn, place)
    s.solid("shaft", shaft, s.leather((0.050, 0.030, 0.020), (0.20, 0.13, 0.09)), (0.04, 2.0), turn, place)


def edge_of_the_axe(c, up=44.0, broad=1.6):
    """1 at the one-handed axe's edge, 0 a little behind it."""
    return np.clip(1 - np.abs(18.2 - 4.6 * ((c[:, 2] - up + 1.5) / 13.3) ** 2 - c[:, 0]) / broad, 0, 1)


def edge_of_the_greataxe(c, up=88.0, broad=2.4):
    return np.clip(1 - np.abs(28.0 - 7.5 * ((c[:, 2] - up + 0.5) / 24.0) ** 2 - np.abs(c[:, 0])) / broad, 0, 1)


def top_of(things, spot, near=3.0):
    """The highest place of a body over a spot of the floor."""
    c = np.concatenate([s.as_it_is(k) for k in things])
    c = c[np.hypot(c[:, 0] - spot[0], 0 * c[:, 1]) < near]
    return c[np.argmax(c[:, 2])]


def light(place, watts, size=4, colour=(1.0, 0.27, 0.04)):
    one = bpy.data.lights.new("own", "POINT")
    one.energy, one.color, one.shadow_soft_size = watts, colour, size
    thing = bpy.data.objects.new("own", one)
    thing.location = tuple(float(k) for k in place)
    bpy.context.scene.collection.objects.link(thing)


def frame(z_, x_):
    """The turn that takes +Z to `z_` and +X as near to `x_` as it can."""
    z_ = np.asarray(z_, float) / np.linalg.norm(z_)
    x_ = np.asarray(x_, float) - z_ * (np.asarray(x_, float) @ z_)
    x_ /= np.linalg.norm(x_)
    return np.stack((x_, np.cross(z_, x_), z_), 1)


def arc(middle, reach, start, end, wide, count=60, flat=(1, 0, 1), tilt=None, **keys):
    """A bow of fire in the picture's plane, or tilted; its radii go from `wide[0]` to `wide[1]` at the end and thin out at the beginning."""
    a = np.radians(np.linspace(start, end, count))
    t = np.linspace(0, 1, count)
    p = np.stack((np.cos(a) * flat[0], np.sin(a) * flat[1], np.sin(a) * flat[2]), 1) * reach
    p = p @ (np.eye(3) if tilt is None else tilt).T + middle
    s.fuel_tube(p, np.interp(t, (0, 0.75, 1), (wide[0], wide[1], wide[1] * 0.6)), **keys)
    return p


def stone_floor(middle, half, level, seed=4, crack=0.5, hot=None, step=0.5, cell=14.0, stone=None, gone=None):
    """A floor of broken stone round `middle` (x, y); `hot(x, y, border)` says where fire shows."""
    x, y = s.grid((middle[0] - half[0], middle[1] - half[1]), (middle[0] + half[0], middle[1] + half[1]), step)
    rng = np.random.default_rng(seed)
    sites = rng.uniform((x.min(), y.min()), (x.max(), y.max()), (int(4 * half[0] * half[1] / cell**2), 2))
    _, border, _, _ = shapes.near_piece(x, y, sites)
    at = np.stack((x, y, 0 * x), -1)
    gap = np.clip(1 - border / crack, 0, 1)
    fire = hot(x, y, border) if hot else 0 * x
    far = np.hypot((x - middle[0]) / half[0], (y - middle[1]) / half[1])
    return s.ground(x, y, level + 1.4 * ridges(at, cell * 0.8, 5) - 1.8 * gap, s.broken_stone(13) if stone is None else stone, hot=fire, deep=np.clip(gap * 0.75, 0, 1), fuel_back=0 * x, fuel_front=0 * x,
                    gone=np.clip((far - 0.72) / 0.26, 0, 1) if gone is None else gone(x, y))


def drops(rng, foot, ways, sizes, reach, material, fall=0.007):
    """Heavy drops flying away from `foot`, each drawn out along its way."""
    for way, size, far in zip(ways, sizes, reach, strict=True):
        q = np.linspace(-1, 1, 9)[:, None]
        at = foot + way * far - np.array((0, 0, fall * far**2))
        along = way * (1.5 + 2.4 * size) - np.array((0, 0, 0.03 * far))
        corners, faces, _ = tube_mesh(at + q * along, size * np.array((0.05, 0.18, 0.34, 0.52, 0.74, 0.95, 1.0, 0.75, 0.25)), 10)
        kit.new_mesh("drop", corners, faces).data.materials.append(material)


def wet_blood():
    n = kit.Nodes("wet_blood")
    wide = n.noise(6, 4, 0.6)
    n.set(Base_Color=n.mix((0.020, 0.0012, 0.0010), (0.085, 0.004, 0.003), n.fit(wide, 0.35, 0.65)), Roughness=n.fit(wide, 0.3, 0.7, 0.12, 0.28), Specular_IOR_Level=0.7, Normal=n.bump(n.noise(1.6, 4, 0.6), 0.25))
    return n.material


def burning_lash(points, thick=1.5, tip=0.35, heat=9.0, fire=0.55, count=None):
    """A lash of three charred leather strands twisted round each other; fire shows between them and licks up off them."""
    points = np.asarray(points, float)
    long = np.linalg.norm(np.diff(points, axis=0), axis=1).sum()
    line = spline(points, count or int(min(900, 8 + long / thick * 5)))
    way = np.gradient(line, axis=0)
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    one = np.cross(way, (0.21, 0.9, 0.37))
    one /= np.linalg.norm(one, axis=1, keepdims=True)
    two = np.cross(way, one)
    gone = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    r = thick * np.interp(gone / gone[-1], (0, 1), (1, tip))
    turn = np.cumsum(np.gradient(gone) / (r * 1.55))
    skin = s.leather((0.034, 0.020, 0.014), (0.21, 0.125, 0.080))
    for k in range(3):
        a = 2 * np.pi * k / 3 + turn
        c, f, _ = tube_mesh(line + (0.60 * r)[:, None] * (np.cos(a)[:, None] * one + np.sin(a)[:, None] * two), 0.47 * r, 9)
        kit.new_mesh("strand", c, f).data.materials.append(skin)
    c, f, _ = tube_mesh(line, 0.56 * r, 10)
    kit.new_mesh("core", c, f).data.materials.append(s.light_itself((1.0, 0.20, 0.016), heat))
    s.fuel_tube(line + (0, thick, 0), 0.8 * r, back=fire)
    s.fuel_tube(line - (0, thick * 1.2, 0), 0.30 * r, front=0.55 * fire)
    return line


def snap(at, size, rng, many=17, way=None):
    """The bright end of a crack: many fine rays of unequal length; toward `way` (across, up) they are longer, or it would look like a printed star."""
    ahead = np.arctan2(way[1], way[0]) if way is not None else 0.0
    many = int(many * 1.8)
    for a in np.linspace(0, 2 * np.pi, many + 1)[:-1] + rng.uniform(-0.22, 0.22, many):
        q = np.linspace(0, 1, 12)
        reach = size * (0.18 + 0.95 * rng.uniform(0, 1) ** 1.8) * (1.0 if way is None else 0.75 + 0.55 * np.cos(a - ahead))
        bent = np.outer(rng.uniform(-0.10, 0.10) * reach * q**2, (-np.sin(a), 0, np.cos(a)))
        s.fuel_tube(at + np.outer(0.2 + reach * q, (np.cos(a), -0.1, np.sin(a))) + bent, size * rng.uniform(0.012, 0.040) * (1 - 0.93 * q), line=1.1, back=0.3)
    light(at + (0, -6, 0), 160 * size**2, 2)


def only_near(things, middle, reach):
    """Hides what lies wholly farther away than `reach`: a picture of an arm needs no legs."""
    for thing in things:
        box = np.array(thing.bound_box) @ np.array(thing.matrix_world)[:3, :3].T + np.array(thing.matrix_world)[:3, 3]
        if np.linalg.norm(np.clip(middle, box.min(0), box.max(0)) - middle) > reach:
            thing.hide_render = True


# the axe --------------------------------------------------------------------------------------------------------------------------------------


def carom():
    """The axe in flight, and behind it a way with three corners, each brighter than the one before."""
    place = np.array((13.0, -4, 6.0))
    z_ = np.array((-0.52, 0.10, 0.85))
    turn = frame(z_, (0.85, -0.35, 0.5))
    weapon(shapes.axe(), turn, place - turn @ np.array((4, 0, 36)) * 0.98, 0.98, glow=lambda c: edge_of_the_axe(c) * 0.9, fuel=lambda c: (0.5 * edge_of_the_axe(c, broad=2.5), 0 * c[:, 0]))
    # THE WAY goes up and down like saw teeth, and at each corner stands a burst, larger than the one before.
    corners = np.array(((-39, 8, -13), (-33, 7, 19), (-20, 6, -27), (-9, 5, 24), (8, 4, 2)), float)
    rng = np.random.default_rng(5)
    q = np.linspace(0, 1, 30)
    for k, (a, b) in enumerate(zip(corners[:-1], corners[1:], strict=True)):
        for _ in range(4):
            off = rng.normal(0, 0.5 + 0.2 * k, 3) * (1, 0, 1)
            s.fuel_tube(a + (b - a) * q[:, None] + np.sin(np.pi * q)[:, None] * off, rng.uniform(0.18, 0.42) * (0.7 + 0.3 * k) * np.interp(q, (0, 0.15, 1), (0.3, 1, 0.7)), back=0.35 + 0.2 * k, line=0.05 + 0.10 * k)
    for k, at in enumerate(corners[1:4]):
        # SPARKS fly on past the corner, unequal and bent: even rays would look like a printed star.
        on = np.arctan2(*(at - corners[k])[[2, 0]])
        for _ in range(20 + 6 * k):
            b = on + rng.normal(0, 0.85)
            far = (0.7 + 0.35 * k) * (1.0 + 7.0 * rng.uniform(0, 1) ** 2.4)
            t = np.linspace(0, 1, 10)
            bent = np.outer(rng.uniform(-0.22, 0.22) * far * t**2, (-np.sin(b), 0, np.cos(b)))
            s.fuel_tube(at + np.outer(far * t, (np.cos(b), 0, np.sin(b))) + bent, rng.uniform(0.08, 0.26) * (1 + 0.25 * k) * (1 - 0.95 * t), back=0.8, line=0.35 + 0.2 * k)
    s.lights((0, 0, 0), 60, 0.55, key=1.2)
    s.straight_view(80)


def harrower():
    """The axe has bitten deep into a horned enemy's shoulder and stays there; only the wound burns."""
    big = 0.92
    things = imp("stands", _rotation((0, 0, 10)), (0, 0, 0), big)
    bitten = top_of(things, (-17.0, 0)) + (0, -2, -7)
    z_ = np.array((-0.62, -0.42, 0.42))
    grip = frame(z_, (0.42, 0.05, -0.85))
    weapon(shapes.axe(), grip, bitten - grip @ np.array((12.5, 0, 43)) * 1.1, 1.1, bright=2.5, glow=lambda c: np.clip((c[:, 0] - 12.5) / 7, 0, 1) * 0.6)
    s.fuel_tube(bitten + np.linspace(-1, 1, 12)[:, None] * (4.5, -1.0, 2.0) + (0, -6, 2), np.full(12, 0.9), front=0.85, line=0.25)
    light(bitten + (2, -11, 3), 2.4e4, 3)
    # THE HEAD'S OUTLINE stands out from the dark.
    kit.lamp((60, 60, 150), (0, 0, 100), 26, 40, (1.0, 0.55, 0.30))
    s.lights((0, 0, 90), 80, 0.5, key=1.5)
    s.straight_view(88, bitten + (12, 0, 0), 4)


def butchers_heat():
    """A fist holds the axe upright before us; dark red heat and black smoke rise from the arm and the iron."""
    turn = _rotation((0, 0, 62))
    things, grips = person("hooks", turn)
    hand, at = grips["r"]
    only_near(things, at + (-16, 0, 0), 30)
    up = np.array((0.10, -0.12, 1.0))
    weapon(shapes.axe(), frame(up, (0.90, -0.42, 0)), at, 1.05, bright=2.4, glow=lambda c: edge_of_the_axe(c, broad=2.4) * 0.35, fuel=lambda c: (1.0 * (c[:, 2] > 20), 0.25 * edge_of_the_axe(c, broad=3)))
    for thing in things:
        if not thing.hide_render and thing.type == "MESH":
            c = s.as_it_is(thing)
            near = (np.linalg.norm(c - at - (-14, 0, 0), axis=1) < 24) & (c[:, 0] > at[0] - 34)
            s.known_there(thing, fuel_back=1.0 * near, fuel_front=0.0 * near)
    light(at + (-4, 14, 30), 7e4, 8, BLOOD_RED)
    s.lights(at + (0, 0, 14), 75, 1.0, key=1.2)
    s.straight_view(92, at + (-4, 0, 17))


def butchers_bill():
    """Axes fly out to all sides from the middle, heads first, each with a short tail of flame."""
    rng = np.random.default_rng(12)
    fields = shapes.axe()
    for many, reach, big, deep, first in ((7, 29, 0.74, 0, 14), (9, 15, 0.42, 60, 34), (8, 6, 0.24, 110, 5)):
        for k in range(many):
            a = np.radians(first + 360 / many * k + rng.uniform(-7, 7))
            out = np.array((np.cos(a), 0, np.sin(a)))
            turn = frame(out + np.array((0, -0.35, 0)), (-np.sin(a), 0.25, np.cos(a)))
            place = out * (reach + rng.uniform(-4, 4)) + (0, deep, 0)
            weapon(fields, turn, place - turn @ np.array((0, 0, 44)) * big + out * 6, big, bright=2.0, glow=lambda c: edge_of_the_axe(c, broad=3))
            t = np.linspace(0, 1, 16)[:, None]
            s.fuel_tube(place - out * 13 * big / 0.74 * t + (0, 6, 0), np.interp(t[:, 0], (0, 0.4, 1), (2.6, 2.2, 0.3)) * big / 0.74, back=0.75, line=0.06)
    light((0, 40, 0), 1.6e5, 10)
    s.lights((0, 0, 0), 80, 0.5, key=1.35)
    kit.camera((0, -230, 0), (0, 0, 0), 25)


def emberhaul():
    """The axe has bitten into rock above on the right; a tight burning cord goes from it to a fist below on the left."""
    turn = _rotation((0, 0, 58))
    things, grips = person("hooks", turn)
    hand, at = grips["r"]
    only_near(things, at + (-10, 0, -2), 26)
    goal = at + np.array((60, 4, 68.0))
    rng = np.random.default_rng(4)
    for k in range(5):
        corners, faces = s.rock(rng, 15, (1.0, 0.9, 1.6), 0.9)
        thing = kit.new_mesh("rock", corners @ _rotation(rng.uniform(-20, 20, 3)).T + goal + (17 + 4 * (k % 2), 8, 24 - 17 * k), faces, smooth=False)
        thing.data.materials.append(s.charred(11, 0, 0.1, (0.040, 0.036, 0.034), (0.17, 0.15, 0.135)))
    grip, big = frame((0.42, -0.16, 0.86), (0.90, 0.05, -0.42)), 0.95
    place = goal + (3, -3, 2) - grip @ np.array((11, 0, 44)) * big
    weapon(shapes.axe(), grip, place, big, bright=2.7, glow=lambda c: np.clip((c[:, 0] - 11) / 6, 0, 1) * 0.8)
    foot = place + grip @ np.array((0.8, 0, -14)) * big
    burning_lash(foot + (at - foot) * np.linspace(0, 1, 20)[:, None], 1.5, 1.0, 9.0, 0.45)
    light(at + (4, -8, 6), 1.6e4, 3)
    light(goal + (-4, -10, 0), 3e4, 4)
    middle = (at + goal) / 2
    s.lights(middle, 90, 0.7, key=1.35)
    s.straight_view(104, middle + (0, 0, 1))


# the fist -------------------------------------------------------------------------------------------------------------------------------------


def searing_hook():
    """A large fist from the side, and the half circle of fire it has drawn."""
    turn = _rotation((0, 0, 62))
    things, grips = person("hooks", turn)
    hand, at = grips["r"]
    only_near(things, at + (-16, 0, 0), 40)
    near = at + (5, 0, 0)
    middle = near + np.array((-27, 4, -3.0))
    arc(middle, 34, -190, 6, (1.0, 4.2), flat=(1, 0.0, 1.0), back=1.0, line=0.6)
    arc(middle, 29, -165, 2, (0.4, 2.0), flat=(1, 0.0, 1.0), back=0.9)
    for thing in things:
        if not thing.hide_render and thing.type == "MESH":
            c = np.array([k.co for k in thing.data.vertices]) @ np.array(thing.matrix_world)[:3, :3].T + np.array(thing.matrix_world)[:3, 3]
            close = np.clip(1 - (np.linalg.norm(c - near, axis=1) - 5) / 8, 0, 1)
            s.known_there(thing, fuel_back=close, fuel_front=0.0 * close)
    light(near + (4, -10, -8), 3e4, 3)
    s.lights(middle, 70, 1.1, key=1.2)
    s.straight_view(84, middle + (6, 0, 2))


def blood_pyre():
    """An open hand on the left, the thick bow of dark blood it has thrown, burning along its edge, and a tall fire where it lands."""
    things, grips = person("wide", _rotation((0, 0, 0)))
    hand, at = grips["l"]
    only_near(things, at + (-10, 0, -10), 24)
    rng = np.random.default_rng(3)
    t = np.linspace(0, 1, 70)
    start = at + (3, -4, 5)
    p = start + np.stack((4 + 56 * t, 0 * t - 2, 78 * t - 112 * t**2), 1)
    wide = np.interp(t, (0, 0.12, 0.45, 0.8, 1), (1.2, 4.0, 9.5, 10.5, 7.0))
    blood = wet_blood()
    # MANY STRANDS that part and come together again, so that dark shows between them, each swelling and thinning.
    for k in range(17):
        first = rng.uniform(0, 0.55)
        last = min(1.0, first + rng.uniform(0.22, 0.6))
        q = np.linspace(first, last, 90)
        about = np.stack([np.interp(q, t, p[:, i]) for i in range(3)], 1)
        room = np.interp(q, t, wide)
        turn_, off = rng.uniform(0, 2 * np.pi), rng.uniform(0.25, 1.0)
        angle = turn_ + rng.uniform(3, 7) * q * rng.choice((-1, 1))
        line = about + (room * off)[:, None] * np.stack((0.5 * np.cos(angle), 0.6 * np.cos(angle), np.sin(angle)), 1)
        thick = rng.uniform(0.45, 1.45) * (1 + 0.75 * noise(np.stack((q * 60 + 9 * k, 0 * q, 0 * q), 1), 5, 3 + k)) * np.interp(q, (first, first + 0.1, last - 0.12, last), (0.15, 1, 0.9, 0.1))
        corners, faces, _ = tube_mesh(line, np.maximum(thick, 0.12), 16)
        kit.new_mesh("blood", corners, faces).data.materials.append(blood)
    for _ in range(9):
        i = int(rng.uniform(0.15, 0.9) * 69)
        way = np.array((rng.uniform(-0.2, 0.9), -0.3, rng.uniform(-1, 0.9)))
        end = p[i] + way / np.linalg.norm(way) * rng.uniform(9, 17)
        q = np.linspace(0, 1, 14)[:, None]
        c, f, _ = tube_mesh(p[i] + (end - p[i]) * q - np.array((0, 0, 3.0)) * q**2, np.interp(q[:, 0], (0, 0.45, 0.8, 0.93, 1), (2.4, 0.8, 0.55, 1.25, 0.2)), 12)
        kit.new_mesh("blood", c, f).data.materials.append(blood)
    many = 110
    i = rng.integers(8, 69, many)
    ways = rng.normal(0, 1, (many, 3)) * (1, 0.3, 1) + (0.4, 0, 0)
    ways /= np.linalg.norm(ways, axis=1, keepdims=True)
    for k in range(many):
        drops(rng, p[i[k]], ways[k:k + 1], 0.2 + 1.0 * rng.uniform(0, 1, 1) ** 2.5, rng.uniform(4, 20, 1), blood, 0.0)
    s.fuel_tube(p + np.stack((0 * t, 0 * t - 1, wide * 0.95), 1), 0.6 + 0 * t, back=0.75, line=0.45)
    # THE FIRE where it lands.
    land = p[-1]
    for x, high in ((-6, 12), (-2, 30), (3, 38), (7, 18)):
        q = np.linspace(0, 1, 20)
        s.fuel_tube(land + np.stack((x * (1 - 0.4 * q), 6 + 0 * q, -4 + high * q), 1), np.interp(q, (0, 0.5, 1), (3.4, 2.4, 0.5)), back=0.75)
    # A PUDDLE of the blood lies under it, and the fire runs out thin to both sides: with one thickness all along it stood there like a box.
    f = Field((-24, -15, -4), (24, 15, 4), 0.4)
    for x, y, a, b in ((0, 0, 15, 8.5), (-9, 2, 9, 6), (10, -2, 10, 5.5), (17, 1, 4, 3), (-18, -1, 3.5, 2.5)):
        f.add(Ball((x, y, 0), (a, b, 1.5)), 1.5)
    s.solid("blood", f, blood, (0.25, 4), None, land + (0, 0, -7))
    q = np.linspace(-1, 1, 24)
    s.fuel_tube(land + np.stack((13 * q, -2 - 5 * (1 - q**2), -6.4 + 0.5 * np.sin(9 * q)), 1), 1.7 * (1 - q**2) * (1 + 0.5 * np.sin(11 * q + 1)) + 0.1, back=0.6, front=0.5)
    light(land + (0, -6, 8), 9e4, 6)
    s.lights(p[35], 80, 1.0, key=1.9)
    s.straight_view(104, (start[0] + 29, 0, start[2] - 3))


def martyrs_ember():
    """A chest and two arms crossed over it, nearly black; between them one coal."""
    things, _ = person("crossed", _rotation((0, 0, 8)))
    rng = np.random.default_rng(5)
    middle = np.array((1.0, -25, 129.0))
    corners, faces = s.rock(rng, 6.2, (1.1, 0.8, 0.95))
    coal = kit.new_mesh("coal", corners + middle, faces, smooth=False)
    coal.data.materials.append(s.charred(4.2, 8, 0.14, (0.05, 0.016, 0.010), (0.34, 0.09, 0.04), None, 0.60))
    light(middle + (0, -12, 1), 3.4e4, 5)
    light(middle + (0, 6, 8), 2.4e4, 4)
    s.lights((0, 0, 135), 75, 0.35, key=0.55)
    s.straight_view(84, (0, 0, 137))


def living_pyre():
    """The whole body burns: feet apart, arms low and wide, the head back; flames on every side to the picture's edge."""
    things, _ = person("roars", _rotation((0, 0, 8)))
    for thing in things:
        c = s.as_it_is(thing)
        rough = noise(c, 16, 3)
        s.known_there(thing, fuel_back=np.full(len(c), 0.95), fuel_front=0.60 * (rough > 0.30), hot=np.clip(0.15 + 0.7 * rough, 0, 0.8))
    for x in (-66, -44, 44, 66):
        q = np.linspace(0, 1, 20)
        s.fuel_tube(np.stack((x * (1 - 0.1 * q), 30 + 0 * q, 2 + (70 - 0.5 * abs(x)) * q), 1), np.interp(q, (0, 0.5, 1), (4.5, 3.5, 1.0)), back=0.75)
    s.lights((0, 0, 95), 130, 2.6, key=0.55)
    s.straight_view(204, (0, 0, 99), -5)


def cinder_rush():
    """Someone runs bent low, the shoulder first, and pushes a wedge of smoke and thin fire ahead."""
    things, _ = person("low", _rotation((0, 0, 74)))
    tip = np.array((104.0, -6, 78.0))
    rng = np.random.default_rng(9)
    # THE WEDGE stands like water before a ship: threads that leave its tip, bend round the body above and below, and end at unequal lengths.
    for k in range(34):
        t = np.linspace(0, 1, 40) * rng.uniform(0.45, 1)
        side = rng.choice((-1, 1)) * rng.uniform(0.62, 1.0) if k < 26 else rng.uniform(-0.6, 0.6)
        p = np.stack((tip[0] + 3 - 128 * t**1.35, tip[1] + 0 * t - 6 * (1 - abs(side)), tip[2] + side * 74 * t**0.62 + 1.6 * np.sin(8 * t + k)), 1)
        s.fuel_tube(p, rng.uniform(0.5, 1.5) * np.interp(t / t[-1], (0, 0.15, 0.6, 1), (0.8, 1.2, 1.0, 0.05)), back=rng.uniform(0.6, 1.0), line=rng.uniform(0.02, 0.22))
    at = tip - np.stack((rng.uniform(-8, 120, 240), rng.normal(0, 14, 240), rng.normal(0, 26, 240)), 1)
    s.flakes(at, rng.uniform(0.5, 2.0, 240), s.light_itself((1.0, 0.17, 0.014), 6), 6)
    light(tip + (-12, -22, 0), 2.6e5, 10)
    s.lights((20, 0, 80), 140, 0.8, key=1.2)
    s.straight_view(196, (14, 0, 80))


# the greataxe ---------------------------------------------------------------------------------------------------------------------------------


def molten_cleave():
    """The broad blade at the end of a level cut, and on dark stone the bent line of slag it has thrown."""
    def bow(x, y):
        return np.abs(np.hypot(x, y - 92) - 118 - 3.5 * noise(np.stack((x, y, 0 * x), -1), 22, 5))

    def hot(x, y, border):
        d = bow(x, y)
        t = np.clip((x + 78) / 130, 0, 1) * (x < 46)
        wide = 7.5 * t**0.6 + 0.2
        return np.clip(1.25 - d / np.maximum(wide, 0.1), 0, 1) * (t > 0) * (0.6 + 0.4 * t)
    x, y = s.grid((-120, -80), (120, 130), 0.7)
    rng = np.random.default_rng(6)
    sites = rng.uniform((-120, -80), (120, 130), (130, 2))
    _, border, _, _ = shapes.near_piece(x, y, sites)
    fire = hot(x, y, border)
    at = np.stack((x, y, 0 * x), -1)
    s.ground(x, y, 1.5 * ridges(at, 13, 5) - 2.0 * np.clip(1 - border / 0.7, 0, 1) + 3.2 * np.clip(fire * 1.6, 0, 1) ** 0.5 + 1.6 * fire * noise(at, 4, 4), s.broken_stone(12, (0.040, 0.035, 0.032), (0.150, 0.132, 0.120)), hot=fire * np.clip(0.62 + 1.1 * noise(at, 5.0, 6), 0.12, 1), deep=np.clip(1 - border / 0.7, 0, 1) * 0.7,
             fuel_back=0 * x, fuel_front=0.55 * (fire > 0.6), gone=np.clip((np.hypot(x, y - 10) - 92) / 26, 0, 1))
    end = np.array((50.0, -14, 13.0))
    turn = frame((0.36, 0.86, 0.36), (0.93, -0.36, 0.05))
    weapon(shapes.greataxe(), turn, end - turn @ np.array((8, 0, 88)), 1.0, bright=2.2, glow=lambda c: edge_of_the_greataxe(c, broad=5) * (c[:, 0] < 0) * 0.95)
    hotter = s.light_itself((1.0, 0.30, 0.05), 11)
    many = 46
    a = rng.normal(172, 20, many)
    ways = np.stack((np.cos(np.radians(a)), np.sin(np.radians(a)) - 0.3, rng.uniform(0.1, 0.9, many)), 1)
    drops(rng, end + (-20, -8, 0), ways, 0.16 + 0.85 * rng.uniform(0, 1, many) ** 4, rng.uniform(6, 62, many), hotter, 0.006)
    light((20, -30, 16), 6e4, 8)
    s.lights((0, 0, 0), 120, 0.4, key=1.35)
    kit.camera((0, -165, 150), (4, -2, 4), 36)


def emberhurl():
    """The greataxe spins flat through the air, a thin burning ring round it; under it the way it came burns on dark stone."""
    big, high = 0.80, 34.0
    middle = np.array((8.0, 0, high))
    a = np.radians(148)
    turn = frame((np.cos(a), np.sin(a), 0.06), (-np.sin(a), np.cos(a), 0))
    weapon(shapes.greataxe(), turn, middle - turn @ np.array((0, 0, 36)) * big, big, bright=2.6, glow=lambda c: edge_of_the_greataxe(c) * 0.9)
    for start in (148, 328):
        for k, reach in enumerate((52, 45)):
            arc(middle, reach, start - 150 + 25 * k, start - 14, (0.1, 1.5 - 0.5 * k), flat=(1, 1, 0), back=0.7 - 0.2 * k, line=0.45 - 0.15 * k)

    def hot(x, y, border):
        d = np.abs(y + 4 - 0.55 * x - 4 * noise(np.stack((x, y, 0 * x), -1), 20, 5))
        return np.clip(1.3 - d / 5.5, 0, 1) * (x < 20) * np.clip(0.8 + 0.5 * noise(np.stack((x, y, 0 * x), -1), 6, 4), 0, 1)
    stone_floor((0, 0), (110, 95), 0, 23, 0.6, hot, 0.7, 20.0)
    t = np.linspace(0, 1, 40)
    s.fuel_tube(np.stack((-95 + 100 * t, -4 + 0.55 * (-95 + 100 * t), 1 + 0 * t), 1), np.full(40, 2.0), back=0.75, front=0.3)
    light((-40, -30, 14), 6e4, 8)
    s.lights((0, 0, 20), 110, 0.45, key=1.45)
    kit.camera((0, -205, 165), (2, 2, 22), 32)


def burning_wrath():
    """The greataxe held across the chest under a hood; dark red fire and smoke break out of both shoulders and the iron."""
    things, grips = person("across", _rotation((0, 0, -4)))
    a, b = grips["r"][1], grips["l"][1]
    way = (b - a) / np.linalg.norm(b - a)
    turn = frame(way, (way[2], -0.35, -way[0]))
    weapon(shapes.greataxe(), turn, a - way * 8 + np.array((0, -1.5, 0)), 0.86, bright=2.4, glow=lambda c: edge_of_the_greataxe(c) * 0.7, fuel=lambda c: (0.9 * (c[:, 2] > 60), 0.3 * edge_of_the_greataxe(c)))
    for side in (-1, 1):
        t = np.linspace(-1, 1, 14)[:, None]
        s.fuel_tube(np.array((side * 21.0, 6, 150)) + t * (8 * side, 0, -3.0), np.full(14, 6.0), back=1.0)
    s.fuel_tube(np.linspace(-1, 1, 14)[:, None] * (20, 0, 0) + (0, 14, 142), np.full(14, 4.0), back=0.8)
    for x in (-34, 34):
        light((x, 18, 168), 1.5e5, 8, BLOOD_RED)
    s.lights((0, 0, 145), 95, 0.8, key=1.2)
    s.straight_view(136, (9, 0, 146), -5)


def pyroclasm():
    """Seen from above: you turn, the axe held out, and are the middle of a wheel of fire."""
    things, grips = person("turns")
    a, b = grips["l"][1], grips["r"][1]
    way = np.array((b - a) * (1, 1, 0)) + (-6, 0, 0)
    way /= np.linalg.norm(way)
    turn = frame(way, (way[1], -way[0], 0.25))
    weapon(shapes.greataxe(), turn, b - way * 40, 1.0, bright=2.4, glow=lambda c: edge_of_the_greataxe(c) * 0.8)
    for k in range(5):
        t = np.linspace(0, 1, 70)
        an = np.radians(200 + 72 * k + 175 * t)
        r = 52 + 105 * t
        s.fuel_tube(np.stack((r * np.cos(an), r * np.sin(an), 10 + 0 * t), 1), np.interp(t, (0, 0.5, 1), (0.8, 7.5, 3.0)), back=1.0, line=0.05)
    x, y = s.grid((-230, -230), (230, 230), 1.8)
    r = np.hypot(x, y)
    at = np.stack((x, y, 0 * x), -1)
    s.ground(x, y, 5 * ridges(at, 28, 7), s.broken_stone(6, (0.040, 0.034, 0.031), (0.12, 0.10, 0.09)), hot=0 * x, deep=0.3 + 0 * x, fuel_back=0 * x, fuel_front=0 * x, gone=np.clip((r - 60) / 50, 0, 1))
    for k in range(5):
        an = np.radians(300 + 72 * k)
        light((95 * np.cos(an), 95 * np.sin(an), 30), 5e5, 18)
    s.lights((0, 0, 90), 260, 0.4, key=1.1)
    kit.camera((0, -260, 560), (0, -8, 40), 33)


def infernal_plunge():
    """Someone comes down, the axe drawn back over the head, in a trail of fire; below, the floor breaks open."""
    lift = np.array((8.0, 0, 26))
    things, grips = person("overhead", _rotation((0, 0, 58)) @ _rotation((14, 0, 0)), lift)
    hands = (grips["r"][1] + grips["l"][1]) / 2
    way = np.array((-0.86, 0.10, 0.36))
    turn = frame(way, (0.36, -0.15, 0.86))
    weapon(shapes.greataxe(), turn, hands - turn[:, 2] * 12, 0.92, bright=2.8, glow=lambda c: edge_of_the_greataxe(c) * 0.9, fuel=lambda c: (0.9 * (c[:, 2] > 60), 0 * c[:, 0]))
    for k in range(5):
        t = np.linspace(0, 1, 30)
        off = (k - 2) * 12.0
        s.fuel_tube(np.stack((8 + off * (1 - 0.2 * t) + 6 * np.sin(2 * t + k) * t, 20 + 0 * t, 60 + 14 * abs(k - 2) + 230 * t), 1), np.interp(t, (0, 0.3, 1), (0.8, 2.6 - 0.5 * abs(k - 2), 0.6)), back=0.72)
    foot = np.array((14.0, -10.0))

    def hot(x, y, border):
        r = np.hypot(x - foot[0], (y - foot[1]) * 1.3)
        return np.clip(1.15 - border / (0.6 + 8.0 * np.exp(-r / 26)), 0, 1) * np.exp(-r / 60) * 1.25
    stone_floor((14, 0), (160, 95), 0, 8, 1.0, hot, 0.9, 26.0)
    rng = np.random.default_rng(2)
    for _ in range(14):
        an = rng.uniform(0, 2 * np.pi)
        r = rng.uniform(26, 78)
        corners, faces = s.rock(rng, rng.uniform(4, 10), (1.2, 1.0, 0.7))
        thing = kit.new_mesh("rock", corners @ _rotation(rng.uniform(0, 360, 3)).T + (foot[0] + r * np.cos(an), foot[1] + 0.6 * r * np.sin(an), rng.uniform(4, 30)), faces, smooth=False)
        thing.data.materials.append(s.charred(9, 0, 0.1, (0.05, 0.044, 0.04), (0.2, 0.175, 0.16)))
    light((foot[0], foot[1] - 14, 22), 4e5, 14)
    s.lights((0, 0, 130), 220, 1.0, key=1.6)
    s.straight_view(286, (0, 0, 131), 11)


# the basic attacks: quieter than any skill ----------------------------------------------------------------------------------------------------


def basic_dagger():
    """The dagger on its way across, one thin arc of light behind its point."""
    a = np.radians(38)
    way = np.array((np.cos(a), -0.12, np.sin(a)))
    s.put_dagger(frame(way, (np.sin(a), 0.45, -np.cos(a))), np.array((-15.0, 0, -13)), 1.0)
    arc(np.array((-20.0, 2, -17)), 44, 142, 41, (0.05, 0.42), line=0.75, back=0.18)
    s.lights((0, 0, 0), 60, 0.35, key=1.5)
    s.straight_view(64)


def basic_warhammer():
    """The hammer's face on whole stone: a short thump of dust and a few splinters."""
    turn = _rotation((0, 0, -20)) @ _rotation((0, 62, 0)) @ _rotation((180, 0, 0))
    place = np.array((-6.0, 0, 5.5))
    s.put_hammer(turn, place, 1.0)
    foot = place + turn @ np.array((19.5, 0, 0))
    stone_floor((0, 0), (62, 44), foot[2] - 0.6, 5, 0.4, None, 0.4, 20.0)
    rng = np.random.default_rng(7)
    for _ in range(46):
        a = np.radians(rng.uniform(-8, 188))
        far = rng.uniform(9, 30)
        corners, faces = s.rock(rng, rng.uniform(0.4, 1.0) + 1.5 * rng.uniform(0, 1) ** 3)
        thing = kit.new_mesh("chip", corners @ _rotation(rng.uniform(0, 360, 3)).T + foot + (far * np.cos(a), rng.uniform(-13, 3), far * 0.62 * abs(np.sin(a)) + 1), faces, smooth=False)
        thing.data.materials.append(s.charred(5, 0, 0.1, (0.09, 0.08, 0.072), (0.28, 0.25, 0.23)))
    for x, y, high, wide, tall in ((15, -4, 5, 15, 9.5), (25, 2, 3, 13, 7), (-15, 0, 3, 11, 6.5), (6, -12, 1, 17, 5)):
        s.cloud(foot + (x, y, high), (wide, wide * 0.8, tall), (0.62, 0.53, 0.44), 0.36, int(10 + x))
    s.lights((0, 0, 0), 70, 0.4, key=1.5)
    s.straight_view(72, (0, 0, 3), 17)


def basic_axe():
    """The axe at the end of a chop, a short thick arc of fire above its blade, sparks that fall."""
    a = np.radians(-20)
    way = np.array((np.cos(a), -0.15, np.sin(a)))
    middle = np.array((-31.0, 0, 6))
    weapon(shapes.axe(), frame(way, (np.sin(a), 0.25, -np.cos(a))), middle, 1.0, bright=2.6)
    rng = np.random.default_rng(3)
    # ONE BROAD SWEEP, thin where the chop began, and four lines in it, each of another length.
    for reach, wide, much in ((46.5, 6.4, 0.34), (48.0, 4.4, 0.46), (49.6, 2.6, 0.62)):
        arc(middle + (0, 5, 0), reach, 66, -10, (0.2, wide), back=much)
    for reach, start, end, wide, much in ((52.6, 60, -5, 0.62, 0.55), (49.2, 32, -9, 0.42, 0.42), (45.6, 48, -7, 0.52, 0.48), (42.0, 20, -11, 0.42, 0.40)):
        arc(middle + (0, 3, 0), reach + rng.normal(0, 0.4), start, end, (0.03, wide), back=0.5, line=much)
    s.lights((0, 0, 0), 65, 0.4, key=1.6)
    s.straight_view(78, (-1, 0, 0))


def basic_fist():
    """A straight punch from the side, a small hard flash at the knuckles."""
    things, grips = person("hooks", _rotation((0, 0, 58)))
    at = grips["r"][1]
    only_near(things, at + (-14, 0, 0), 26)
    knuckles = at + np.array((8.0, -3.0, 0.5))
    rng = np.random.default_rng(4)
    for _ in range(70):
        # SPARKS THROWN OFF: each a short piece of its own bow, most of them close to the knuckles, thin and unequal.
        a, far = np.radians(rng.normal(5, 52)), 1.5 + 11 * rng.uniform(0, 1) ** 2.2
        way = np.array((np.cos(a), rng.uniform(-0.5, 0.5), np.sin(a)))
        t = np.linspace(rng.uniform(0.35, 0.75), 1, 7)[:, None] * far
        s.fuel_tube(knuckles + way * t - np.array((0, 0, 0.012)) * t**2, np.linspace(0.03, rng.uniform(0.07, 0.19), 7), line=rng.uniform(0.5, 1.2))
    s.fuel_tube(knuckles + np.linspace(-1, 1, 8)[:, None] * (0.3, 0, 2.6), 0.9 * np.sqrt(1.02 - np.linspace(-1, 1, 8) ** 2), line=1.0, front=0.6)
    light(knuckles + (3, -4, 0), 1.4e4, 2, (1.0, 0.62, 0.35))
    s.lights(at, 50, 0.4, key=1.5)
    s.straight_view(56, at + (-6, 0, 1))


def basic_greataxe():
    """The greataxe in a level swing, a wide dark red arc with a ragged edge."""
    turn = frame((0.80, -0.42, 0.10), (0.30, 0.72, 0.62))
    place = np.array((-46.0, 26, -8))
    weapon(shapes.greataxe(), turn, place, 0.86, bright=2.3)
    rng = np.random.default_rng(3)
    middle = np.array((-20.0, 30, -4))
    tilt = _rotation((14, -8, 0))
    for k in range(4):
        arc(middle, 60 - 4.5 * k + rng.uniform(-1, 1), 175 - 8 * k, 322 - 5 * k, (0.2, 3.4 - 0.6 * k), flat=(1, 0.75, 0), tilt=tilt, back=0.9 - 0.12 * k)
    s.lights((0, 0, 0), 85, 0.35, key=1.4)
    kit.camera((0, -190, 92), (-2, 4, -3), 30)


PICTURES = {k.__name__: k for k in (carom, harrower, butchers_heat, butchers_bill, emberhaul, searing_hook, blood_pyre, martyrs_ember, living_pyre, cinder_rush, molten_cleave, emberhurl, burning_wrath, pyroclasm, infernal_plunge,
                                    basic_dagger, basic_warhammer, basic_axe, basic_fist, basic_greataxe)}
