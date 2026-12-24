"""The pictures of the skill bar for Demonic's Axe, Fist and Greataxe, and the quiet ones of the basic attacks. `skillpic_scenes.py` renders them.

Of a weapon's five skills two at most have large orange fire. The others live from the form, dark stone, iron, dark red and black smoke, with thin
deep light. The bodies are finished files of `person_models.py` and `skillpic_imp.py`; SKILLPIC_BODIES names their folder.
"""

from __future__ import annotations

import numpy as np
import skillpic_scenes as s
import skillpic_shapes as shapes
from field import _rotation, noise, ridges, tube_mesh

bpy, kit = s.bpy, s.kit
BLOOD_RED = (1.0, 0.045, 0.006)


# what the pictures are put together from ------------------------------------------------------------------------------------------------------


def person(pose, turn=None, place=(0, 0, 0)):
    """The dressed person in a pose; it gives the things and where each fist holds a weapon."""
    turn = np.eye(3) if turn is None else np.asarray(turn, float)
    things = s.put_body("person_" + pose, turn, place)
    group = next(k for k in bpy.data.collections if k.name.startswith("person") and "grip_r" in k)
    grips = {}
    for side in ("l", "r"):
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
    corners = np.array(((-40, 8, 20), (-13, 6, -25), (-33, 6, -2), (-8, 5, 26), (10, 4, 6)), float)
    for k, (a, b) in enumerate(zip(corners[:-1], corners[1:], strict=True)):
        t = np.linspace(0, 1, 24)[:, None]
        bend = np.sin(np.pi * t) * np.array((0.0, 0, -2.0))
        s.fuel_tube(a + (b - a) * t + bend, np.full(24, 0.30 + 0.16 * k), back=0.35 + 0.12 * k, line=0.25 + 0.22 * k)
    for k, at in enumerate(corners[1:4]):
        s.fuel_tube(at + np.linspace(-1, 1, 5)[:, None] * (0.8, 0, 0.8), np.full(5, 1.3 + 0.8 * k), back=0.6 + 0.2 * k, line=0.5 + 0.25 * k)
    s.lights((0, 0, 0), 60, 0.55, key=1.2)
    s.straight_view(80)


def harrower():
    """The axe has bitten deep into a horned enemy's shoulder and stays there; only the wound glows."""
    turn, big = _rotation((0, 0, 12)), 0.92
    imp("stands", turn, (0, 0, 0), big)
    bitten = np.array((-17.0, -7, 84.0)) * big
    z_ = np.array((-0.55, -0.36, 0.52))
    grip = frame(z_, (0.42, 0.12, -0.80))
    weapon(shapes.axe(), grip, bitten - grip @ np.array((13.5, 0, 43)), 1.0, bright=2.4, glow=lambda c: np.clip((c[:, 0] - 9.5) / 8, 0, 1) * 0.9)
    s.fuel_tube(bitten + np.linspace(-1, 1, 12)[:, None] * (5.0, -1.0, 4.0) + (0, -5, 0), np.full(12, 0.9), front=0.8, line=0.35)
    light(bitten + (0, -9, -1), 3.2e4, 3)
    s.lights((0, 0, 70), 75, 0.5, key=1.25)
    s.straight_view(82, (-4, 0, 80), 6)


def butchers_heat():
    """A fist holds the axe upright; dark red heat and black smoke rise from the arm and the iron."""
    turn = _rotation((0, 0, 26))
    things, grips = person("raises", turn)
    hand, at = grips["r"]
    up = hand[:, 2]
    grip = frame(up, (-0.80, -0.50, 0))
    weapon(shapes.axe(), grip, at, 1.0, bright=2.2, fuel=lambda c: (0.9 * (c[:, 2] > 25), 0 * c[:, 0]))
    middle = at + up * 14
    only_near(things, middle + (0, 0, -26), 40)
    for thing in things:
        if not thing.hide_render and thing.type == "MESH":
            c = np.array([k.co for k in thing.data.vertices]) @ np.array(thing.matrix_world)[:3, :3].T + np.array(thing.matrix_world)[:3, 3]
            near = np.linalg.norm(c - at, axis=1) < 34
            s.known_there(thing, fuel_back=0.95 * near, fuel_front=0.0 * near)
    s.lights(middle, 75, 1.2, key=1.1)
    s.straight_view(88, middle + (0, 0, 1))


def butchers_bill():
    """Axes fly at us in a fan, large in front and small behind, each with a short tail of flame."""
    rng = np.random.default_rng(12)
    fields = shapes.axe()
    source = np.array((0, 230, 4.0))
    ways = [(-0.02, -0.10, 12, 1.15), (-27, 14, 60, 1), (27, 11, 55, 1), (-20, -21, 85, 1), (22, -20, 80, 1), (1, 28, 100, 1), (-46, -4, 118, 1), (46, -7, 120, 1), (-40, 34, 140, 1), (40, 34, 140, 1), (0, -36, 135, 1), (-13, 14, 175, 1), (14, 12, 180, 1), (12, -14, 185, 1), (-13, -13, 190, 1)]
    for k, (x, z, y, big) in enumerate(ways):
        place = np.array((x, y, z), float)
        spin = 35 + 137.5 * k
        a = np.radians(spin)
        turn = frame((np.cos(a), -0.25, np.sin(a)), (-np.sin(a), -0.15 + 0.3 * rng.random(), np.cos(a)))
        weapon(fields, turn, place - turn @ np.array((2, 0, 26)) * 0.62 * big, 0.62 * big, bright=1.8, glow=lambda c: edge_of_the_axe(c, broad=3) * 1.0)
        back = source - place
        back /= np.linalg.norm(back)
        out = np.array((x, 0, z), float)
        out /= max(np.linalg.norm(out), 1)
        t = np.linspace(0, 1, 20)[:, None]
        s.fuel_tube(place + (back * 46 - out * 13) * t + (0, 3, 0), np.interp(t[:, 0], (0, 0.3, 1), (3.4, 2.6, 0.2)), back=0.8, line=0.10)
    light((0, 150, 0), 9e5, 20)
    s.lights((0, 30, 0), 80, 0.7, key=1.25)
    kit.camera((0, -150, 0), (0, 0, 0), 30)


def emberhaul():
    """The axe has bitten above on the right; a tight burning cord goes from it to a fist below on the left."""
    turn = _rotation((0, 0, 58))
    things, grips = person("hooks", turn)
    hand, at = grips["r"]
    only_near(things, at + (-14, 0, -4), 36)
    goal = at + np.array((66, 8, 62.0))
    # A PILLAR OF DARK ROCK that the axe is stuck in.
    rng = np.random.default_rng(4)
    for k in range(5):
        corners, faces = s.rock(rng, 17, (1.0, 0.9, 1.7), 0.9)
        thing = kit.new_mesh("rock", corners @ _rotation(rng.uniform(-20, 20, 3)).T + goal + (17 + 4 * (k % 2), 8, 30 - 19 * k), faces, smooth=False)
        thing.data.materials.append(s.charred(11, 0, 0.1, (0.040, 0.036, 0.034), (0.17, 0.15, 0.135)))
    way = at - goal
    way /= np.linalg.norm(way)
    grip = frame(-way * 0.55 + np.array((-0.28, -0.35, 0.80)), (0.93, 0.1, -0.1))
    head = goal + (3, -3, 2)
    weapon(shapes.axe(), grip, head - grip @ np.array((11, 0, 44)), 1.0, bright=2.4, glow=lambda c: np.clip((c[:, 0] - 11) / 6, 0, 1) * 0.8)
    foot = head - grip @ np.array((11, 0, 44)) + grip @ np.array((0.8, 0, -16))
    t = np.linspace(0, 1, 60)[:, None]
    line = foot + (at - foot) * t
    for k in range(2):
        a = 2 * np.pi * (7 * t[:, 0] + k / 2)
        side, high = np.cross(way, (0, 1.0, 0)), np.array((0, 1.0, 0))
        s.fuel_tube(line + 0.75 * (np.cos(a)[:, None] * side + np.sin(a)[:, None] * high), np.full(60, 0.62), back=0.45, line=0.9)
    light(at + (4, -8, 6), 1.6e4, 3)
    light(goal + (-4, -10, 0), 3e4, 4)
    middle = (at + goal) / 2
    s.lights(middle, 90, 0.7, key=1.15)
    s.straight_view(124, middle + (-3, 0, 2))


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
    """An open hand below on the left, and the thick bow of dark blood it has thrown, burning only along its edge."""
    turn = _rotation((0, 0, 0))
    things, grips = person("wide", turn)
    hand, at = grips["l"]
    only_near(things, at + (-14, 0, -14), 26)
    rng = np.random.default_rng(3)
    t = np.linspace(0, 1, 70)
    start = at + hand @ np.array((0, 0, 0)) + (1, -4, 4)
    p = start + np.stack((6 + 66 * t, 0 * t - 2, 54 * t - 62 * t**2), 1)
    wide = np.interp(t, (0, 0.12, 0.45, 0.8, 1), (1.4, 3.6, 6.4, 5.0, 1.2)) * (1 + 0.28 * noise(np.stack((t * 40, 0 * t, 0 * t), 1), 5, 3))
    corners, faces, _ = tube_mesh(p, wide, 28)
    corners = corners + 1.6 * noise(corners, 5.5, 8)[:, None] * (0.4, 0.4, 1)
    blood = wet_blood()
    kit.new_mesh("blood", corners, faces).data.materials.append(blood)
    for _ in range(9):
        a = rng.uniform(0.15, 0.9)
        i = int(a * 69)
        way = np.array((rng.uniform(-0.2, 0.9), -0.3, rng.uniform(-1, 0.9)))
        end = p[i] + way / np.linalg.norm(way) * rng.uniform(9, 17)
        q = np.linspace(0, 1, 14)[:, None]
        c, f, _ = tube_mesh(p[i] + (end - p[i]) * q - np.array((0, 0, 3.0)) * q**2, np.interp(q[:, 0], (0, 0.45, 0.8, 0.93, 1), (2.4, 0.8, 0.55, 1.25, 0.2)), 12)
        kit.new_mesh("blood", c, f).data.materials.append(blood)
    many = 40
    i = rng.integers(8, 69, many)
    ways = rng.normal(0, 1, (many, 3)) * (1, 0.3, 1) + (0.4, 0, 0)
    ways /= np.linalg.norm(ways, axis=1, keepdims=True)
    for k in range(many):
        drops(rng, p[i[k]], ways[k:k + 1], rng.uniform(0.3, 1.1, 1), rng.uniform(8, 20, 1), blood, 0.0)
    s.fuel_tube(p + np.stack((0 * t, 0 * t - 1, wide * 0.95), 1), 0.55 + 0 * t, back=0.75, line=0.55)
    s.lights(p[35], 80, 0.9, key=1.7)
    s.straight_view(98, (start + p[-1]) / 2 + (-9, 0, 5))


def martyrs_ember():
    """A chest and two arms crossed over it, nearly black; between them one coal."""
    things, _ = person("crossed", _rotation((0, 0, 8)))
    rng = np.random.default_rng(5)
    middle = np.array((1.0, -25, 129.0))
    corners, faces = s.rock(rng, 6.2, (1.1, 0.8, 0.95))
    coal = kit.new_mesh("coal", corners + middle, faces, smooth=False)
    coal.data.materials.append(s.charred(4.2, 26, 0.16, (0.05, 0.02, 0.012), (0.3, 0.1, 0.05), None, 0.68))
    s.fuel_tube(middle + np.linspace(-1, 1, 6)[:, None] * (4, 0, 1), np.full(6, 2.2), front=0.45)
    light(middle + (0, -9, 1), 7e4, 5)
    light(middle + (0, 6, 8), 3e4, 4)
    s.lights((0, 0, 135), 75, 0.35, key=0.55)
    s.straight_view(84, (0, 0, 137))


def living_pyre():
    """The whole body burns: arms wide, the head thrown back, flames to the picture's edge."""
    things, _ = person("wide", _rotation((0, 0, 10)))
    for thing in things:
        c = s.as_it_is(thing)
        up = np.clip((c[:, 2] - 20) / 80, 0.15, 1)
        rough = noise(c, 14, 3)
        s.known_there(thing, fuel_back=0.95 * up, fuel_front=0.55 * (rough > 0.25) * up, hot=np.clip(0.25 + 0.6 * rough, 0, 0.8))
    s.lights((0, 0, 105), 130, 2.4, key=0.45)
    s.straight_view(190, (0, 0, 106), -6)


def cinder_rush():
    """Someone runs bent low, the shoulder first, and pushes a wedge of smoke and thin fire ahead."""
    things, _ = person("low", _rotation((0, 0, 74)))
    tip = np.array((104.0, -6, 78.0))
    rng = np.random.default_rng(9)
    # THE WEDGE: lines that begin at its tip and run back above and below the body.
    for k in range(9):
        t = np.linspace(0, 1, 40)
        side = np.interp(k, (0, 8), (-1, 1))
        p = np.stack((tip[0] - 132 * t, tip[1] + 0 * t - 6 * (1 - abs(side)), tip[2] + side * (10 * np.sqrt(t) + 66 * t) + 4 * np.sin(5 * t + k)), 1)
        outer = abs(side) > 0.8
        s.fuel_tube(p, np.interp(t, (0, 0.2, 1), (3.0, 2.4, 0.3) if outer else (1.6, 0.9, 0.1)), back=0.75 if outer else 0.4, line=0.75 if outer else 0.18)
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
        wide = 5.2 * t**0.6 + 0.2
        return np.clip(1.25 - d / np.maximum(wide, 0.1), 0, 1) * (t > 0) * (0.6 + 0.4 * t)
    x, y = s.grid((-120, -80), (120, 130), 0.7)
    rng = np.random.default_rng(6)
    sites = rng.uniform((-120, -80), (120, 130), (130, 2))
    _, border, _, _ = shapes.near_piece(x, y, sites)
    fire = hot(x, y, border)
    at = np.stack((x, y, 0 * x), -1)
    s.ground(x, y, 1.5 * ridges(at, 13, 5) - 2.0 * np.clip(1 - border / 0.7, 0, 1) + 3.2 * np.clip(fire * 1.6, 0, 1) ** 0.5 + 0.9 * fire * noise(at, 3, 4), s.broken_stone(12), hot=fire * np.clip(0.80 + 0.5 * noise(at, 4.5, 6), 0, 1), deep=np.clip(1 - border / 0.7, 0, 1) * 0.7,
             fuel_back=0 * x, fuel_front=0.55 * (fire > 0.6), gone=np.clip((np.hypot(x, y - 10) - 92) / 26, 0, 1))
    end = np.array((50.0, -14, 13.0))
    turn = frame((0.36, 0.86, 0.36), (0.93, -0.36, 0.05))
    weapon(shapes.greataxe(), turn, end - turn @ np.array((8, 0, 88)), 1.0, bright=2.2, glow=lambda c: edge_of_the_greataxe(c, broad=5) * (c[:, 0] < 0) * 0.95)
    hotter = s.light_itself((1.0, 0.30, 0.05), 11)
    many = 26
    a = rng.uniform(150, 215, many)
    ways = np.stack((np.cos(np.radians(a)), np.sin(np.radians(a)) - 0.3, rng.uniform(0.15, 0.7, many)), 1)
    drops(rng, end + (-20, -8, 0), ways, rng.uniform(0.5, 1.9, many), rng.uniform(4, 52, many), hotter, 0.004)
    light((20, -30, 16), 6e4, 8)
    s.lights((0, 0, 0), 120, 0.4, key=1.35)
    kit.camera((0, -165, 150), (4, -2, 4), 36)


def emberhurl():
    """The greataxe spins flat, seen from above as a wheel; a thin burning way leads to it."""
    fields = shapes.greataxe()
    middle = np.array((9.0, 0, 9.0))
    a = np.radians(128)
    turn = frame((np.cos(a), 0.0, np.sin(a)), (-np.sin(a), 0, np.cos(a)))
    weapon(fields, turn, middle - turn @ np.array((0, 0, 34)) * 0.62, 0.62, bright=2.2, glow=lambda c: edge_of_the_greataxe(c) * 0.9)
    for start in (128, 308):
        for k, reach in enumerate((40, 33, 25)):
            arc(middle + (0, 5, 0), reach * (1.0 if start == 128 else 0.96), start - 128 + 12 * k, start - 6, (0.15, 1.5 - 0.35 * k), flat=(1, 0, 1), back=0.62 - 0.12 * k, line=0.55 - 0.18 * k)
    t = np.linspace(0, 1, 30)[:, None]
    begin = np.array((-52.0, 8, -52.0))
    for k in (-1, 0, 1):
        off = np.array((1, 0, -1.0)) * 5.5 * k
        s.fuel_tube(begin + off + (middle - begin - off * 0.4) * t * 0.62, np.interp(t[:, 0], (0, 1), (0.3, 0.9)), back=0.4, line=0.35)
    s.lights((0, 0, 0), 75, 0.5, key=1.3)
    s.straight_view(98)


def burning_wrath():
    """The greataxe held across the chest under a hood thrown back a little; dark red fire and smoke break out of both shoulders."""
    things, grips = person("across", _rotation((0, 0, -4)))
    a, b = grips["r"][1], grips["l"][1]
    way = (b - a) / np.linalg.norm(b - a)
    turn = frame(way, (way[2], -0.35, -way[0]))
    weapon(shapes.greataxe(), turn, a - way * 34 + np.array((0, -1.5, 0)), 0.86, bright=2.2, glow=lambda c: edge_of_the_greataxe(c) * 0.7)
    for side in (-1, 1):
        t = np.linspace(-1, 1, 14)[:, None]
        s.fuel_tube(np.array((side * 21.0, 6, 150)) + t * (8 * side, 0, -3.0), np.full(14, 5.0), back=1.0)
    s.fuel_tube(np.linspace(-1, 1, 14)[:, None] * (20, 0, 0) + (0, 14, 142), np.full(14, 4.0), back=0.8)
    for x in (-34, 34):
        light((x, 18, 168), 1.5e5, 8, BLOOD_RED)
    s.lights((0, 0, 145), 95, 0.8, key=1.05)
    s.straight_view(120, (2, 0, 146), -5)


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
    """Someone comes down, the axe over the head, in a trail of fire; below, the floor breaks open."""
    lift = np.array((-6.0, 0, 62))
    things, grips = person("overhead", _rotation((0, 0, 58)) @ _rotation((12, 0, 0)), lift)
    a, b = grips["r"][1], grips["l"][1]
    way = np.array((-0.55, 0.05, 0.62))
    turn = frame(way, (0.62, 0.35, 0.55))
    weapon(shapes.greataxe(), turn, (a + b) / 2 - way / np.linalg.norm(way) * 22, 0.92, bright=2.4, glow=lambda c: edge_of_the_greataxe(c) * 0.9)
    for k in range(5):
        t = np.linspace(0, 1, 30)
        off = (k - 2) * 13.0
        s.fuel_tube(np.stack((-4 + off * (1 - 0.3 * t) + 8 * np.sin(2 * t + k) * t, 16 + 0 * t, 120 + 10 * abs(k - 2) * -1 + 150 * t), 1), np.interp(t, (0, 0.4, 1), (5.5, 4.0, 0.5)), back=0.85 if k in (1, 2, 3) else 0.6)
    foot = np.array((14.0, -10.0))

    def hot(x, y, border):
        r = np.hypot(x - foot[0], (y - foot[1]) * 1.3)
        return np.clip(1.15 - border / (0.6 + 7.0 * np.exp(-r / 26)), 0, 1) * np.exp(-r / 62) * 1.25
    stone_floor((14, 0), (150, 90), 0, 8, 1.0, hot, 0.9, 26.0)
    rng = np.random.default_rng(2)
    for _ in range(16):
        an = rng.uniform(0, 2 * np.pi)
        r = rng.uniform(18, 66)
        corners, faces = s.rock(rng, rng.uniform(3, 9), (1.2, 1.0, 0.7))
        thing = kit.new_mesh("rock", corners @ _rotation(rng.uniform(0, 360, 3)).T + (foot[0] + r * np.cos(an), foot[1] + 0.6 * r * np.sin(an), rng.uniform(4, 34)), faces, smooth=False)
        thing.data.materials.append(s.charred(9, 0, 0.1, (0.05, 0.044, 0.04), (0.2, 0.175, 0.16)))
    light((foot[0], foot[1] - 14, 22), 5e5, 14)
    s.lights((0, 0, 130), 220, 0.7, key=1.25)
    s.straight_view(275, (4, 0, 118), 13)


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
    for _ in range(22):
        a = np.radians(rng.uniform(-10, 190))
        far = rng.uniform(9, 26)
        corners, faces = s.rock(rng, rng.uniform(0.5, 1.8))
        thing = kit.new_mesh("chip", corners @ _rotation(rng.uniform(0, 360, 3)).T + foot + (far * np.cos(a), -4, far * 0.55 * abs(np.sin(a)) + 1), faces, smooth=False)
        thing.data.materials.append(s.charred(5, 0, 0.1, (0.09, 0.08, 0.072), (0.28, 0.25, 0.23)))
    a = np.linspace(0, 2 * np.pi, 40)
    s.fuel_tube(np.stack((foot[0] + 17 * np.cos(a), foot[1] + 9 * np.sin(a), foot[2] + 2 + 0 * a), 1), 3.6 + 0 * a, back=0.9)
    s.lights((0, 0, 0), 70, 0.4, key=1.5)
    s.straight_view(72, (0, 0, 3), 17)


def basic_axe():
    """The axe at the end of a chop, a short thick arc behind it, sparks that fall."""
    a = np.radians(-22)
    way = np.array((np.cos(a), -0.15, np.sin(a)))
    turn = frame(way, (np.sin(a), 0.25, -np.cos(a)))
    weapon(shapes.axe(), turn, np.array((-31.0, 0, 9)), 1.0, bright=2.4)
    arc(np.array((-31.0, 3, 9)), 58, 34, -14, (0.3, 2.6), back=0.55, line=0.22)
    s.lights((0, 0, 0), 65, 0.4, key=1.45)
    s.straight_view(78, (-1, 0, 0))


def basic_fist():
    """A straight punch that comes at us, a small hard flash at the knuckles."""
    things, grips = person("hooks", _rotation((0, 0, 30)))
    at = grips["r"][1]
    only_near(things, at + (0, 14, 0), 34)
    knuckles = at + np.array((3.5, -9.0, 1.0))
    for k, a in enumerate(np.radians((12, 74, 141, 197, 258, 318))):
        way = np.array((np.cos(a), 0, np.sin(a)))
        t = np.linspace(0, 1, 8)[:, None]
        s.fuel_tube(knuckles + way * (3 + (7 + 3 * (k % 2)) * t), np.interp(t[:, 0], (0, 1), (0.5, 0.05)), line=1.3, front=0.3)
    light(knuckles + (0, -4, 0), 1.6e4, 2, (1.0, 0.62, 0.35))
    s.lights(at, 50, 0.4, key=1.4)
    s.straight_view(54, at + (-1, 0, 0))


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
