"""The rusted city bell the giant carries, one for each fallen city: a small model of its own (`SM_Abomination_Bell`).

    python light_bell.py <folder>                                            writes <folder>/bell.npz
    blender --background --python light_bell.py -- <folder> <picture.png>    and a picture of it beside a person

The model hangs: its origin is the eye of the iron hook, which is put on a socket `bell_0` to `bell_9`; the bell is 42 cm
high and 43 cm across, its mouth 55 cm below the eye. ITS COLOUR IS ITS VERTEX COLOUR AND NOTHING ELSE, in the game
(`bell_material` of abomination_import.py) and in this picture alike: dark rusted iron, nearly black inside the mouth, in streaks
where rain ran down, darker at the crown and the lip. Until 2027-01-01 the tint was a pale factor for a rust picture that only this
file's picture had, so the game's bell would have been light grey. `bell.npz`: corners (cm), faces, uv for each triangle corner,
tint for each corner.
"""

import sys

import numpy as np

SIDES = 12
#: the outside from the crown to the lip, then the inside back up: (radius, height) in cm, the crown's top at 0
OUTSIDE = ((0, 0), (3.2, -.2), (7.6, -1.2), (9.6, -4), (10.3, -9), (10.9, -16), (12.1, -24), (14.6, -31), (18.1, -37), (21, -40.5), (21.6, -42))
INSIDE = ((20.1, -42), (18.4, -39.4), (15.4, -34.8), (12.4, -28.8), (10.2, -22), (9.1, -14), (8.4, -7), (6.6, -3.6), (0, -3.2))
HOOK_UP = 13.0                      # the hook's eye above the crown's top
TILE = 30.0                         # centimetres of iron to one picture
RUST = (.13, .06, .034)             # old iron under rust, in a dark world (the picture's floor is .1): its brightest blotch is 1.4 of this


def ring(points, around, tint, out, closed=True):
    """Rows of points, each row a ring, joined into triangles; says where its corners start."""
    start = len(out["x"])
    rows, n = len(points), len(points[0])
    out["x"] += [p for row in points for p in row]
    out["uv"] += [q for row in around for q in row]
    out["tint"] += [t for row in tint for t in row]
    for r in range(rows - 1):
        for k in range(n - (0 if closed else 1)):
            a, b = start + r * n + k, start + r * n + (k + 1) % n
            c, d = a + n, b + n
            out["f"] += [(a, c, b), (b, c, d)]
    return start


def tube(line, radius, sides, tint, out, v0=0.0):
    """A round rod along a line of points."""
    line = np.asarray(line, float)
    way = np.gradient(line, axis=0)
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    side = np.cross(way, (0, 1, 0))
    weak = np.linalg.norm(side, axis=1) < .2
    side[weak] = np.cross(way[weak], (1, 0, 0))
    side /= np.linalg.norm(side, axis=1, keepdims=True)
    up = np.cross(way, side)
    length = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    rows, uv, tints = [], [], []
    for p, s, u, at in zip(line, side, up, length, strict=True):
        a = np.arange(sides + 1) * 2 * np.pi / sides
        rows.append([p + radius * (np.cos(t) * s + np.sin(t) * u) for t in a])
        uv.append([(k / sides * 2 * np.pi * radius / TILE, v0 + at / TILE) for k in range(sides + 1)])
        tints.append([tint] * (sides + 1))
    ring(rows, uv, tints, out, closed=False)


def bell():
    out = dict(x=[], f=[], uv=[], tint=[])
    profile = np.array(OUTSIDE + INSIDE, float)
    along = np.r_[0, np.cumsum(np.linalg.norm(np.diff(profile, axis=0), axis=1))]
    rows, uv, tints = [], [], []
    for j, ((r, z), at) in enumerate(zip(profile, along, strict=True)):
        inside = j >= len(OUTSIDE)
        row, around, tint = [], [], []
        for k in range(SIDES + 1):
            a = k % SIDES * 2 * np.pi / SIDES
            dent = 1 + .035 * np.sin(3 * a + 1.3) * np.sin(.21 * z) + .02 * np.sin(5 * a + .11 * z)       # an old casting, knocked about
            chip = 2.6 * max(0.0, 1 - abs(a - 3.9) / .55) if z <= -40 else 0.0                              # a piece broken out of the lip
            row.append((r * dent * np.cos(a), r * dent * np.sin(a), z + chip - HOOK_UP))
            around.append((k / SIDES * 2 * np.pi * 14 / TILE, at / TILE))
            streak = .78 + .22 * np.sin(2 * a + .6) * np.sin(7 * a + 2.0)                                   # rain has run down it for years
            worn = streak * (.62 + .38 * np.sin(np.pi * np.clip(-z / 42.0, 0, 1)) ** .7) * (1 + .4 * np.sin(11 * a + .35 * z) * np.sin(3.7 * k + 1.9 * j))    # dark crown and lip, blotches
            tint.append((.035, .032, .03) if inside else (RUST[0] * worn, RUST[1] * worn * (.94 + .06 * np.sin(4 * a)), RUST[2] * worn))
        rows.append(row)
        uv.append(around)
        tints.append(tint)
    ring(rows, uv, tints, out, closed=False)
    # the crown: an iron loop on top, and the hook through it up to the eye the socket holds
    t = np.linspace(0, np.pi, 7)
    tube(np.c_[4.2 * np.cos(t), 0 * t, 4.6 * np.sin(t) - .6 - HOOK_UP], 1.25, 5, (.17, .10, .065), out)
    s = np.linspace(0, 1, 9)
    hook = np.c_[0 * s, 2.6 * np.sin(s * 2 * np.pi) * (1 - s) ** .5, 1.8 - HOOK_UP + s * (HOOK_UP - 1.8)]
    tube(hook, .75, 5, (.13, .085, .06), out, v0=.5)
    e = np.linspace(0, 2 * np.pi, 9)
    tube(np.c_[1.7 * np.cos(e), 0 * e, 1.7 * np.sin(e) + 1.1], .6, 4, (.13, .085, .06), out, v0=.9)
    # the clapper
    tube([(0, 0, -3.4 - HOOK_UP), (.6, .3, -20 - HOOK_UP), (1.4, .8, -35.5 - HOOK_UP)], .8, 5, (.06, .052, .046), out)
    rows, uv, tints = [], [], []
    for j in range(5):
        lat = -np.pi / 2 + j * np.pi / 4
        rows.append([(1.5 + 3.3 * np.cos(lat) * np.cos(a), .9 + 3.3 * np.cos(lat) * np.sin(a), -38 - HOOK_UP + 3.3 * np.sin(lat)) for a in np.arange(7) * np.pi / 3])
        uv.append([(k / 6 * .7, .2 + j * .09) for k in range(7)])
        tints.append([(.07, .06, .052)] * 7)
    ring(rows, uv, tints, out, closed=False)
    x, f = np.array(out["x"], float), np.array(out["f"], int)
    a, b, c = (x[f[:, k]] for k in range(3))
    f = f[np.linalg.norm(np.cross(b - a, c - a), axis=1) > 1e-6]              # the fans at the two poles
    uv = np.array(out["uv"], float)[f]
    return dict(corners=x, faces=f, uv=uv, tint=np.array(out["tint"], float))


def measured(model):
    """The model, its triangles, how far it hangs below its hook and how wide it is."""
    x, f = model["corners"], model["faces"]
    return model, int(len(f)), float(x[:, 2].min()), float(2 * np.abs(x[:, :2]).max())


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sys.argv[1:]
    model, triangles, low, wide = measured(bell())
    np.savez_compressed(f"{args[0]}/bell.npz", **model)
    print(f"LIGHT bell: {triangles} triangles, {len(model['corners'])} corners, hangs {-low:.0f} cm below its hook, {wide:.0f} cm across", flush=True)
    if len(args) > 1:
        picture(model, args[1])


def picture(model, path):
    from pathlib import Path

    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
    import blender_kit as kit

    kit.fresh_scene()
    kit.use_graphics_card(48)
    for k, turn in enumerate((0.0, 2.4)):
        c, s = np.cos(turn), np.sin(turn)
        x = model["corners"] @ np.array(((c, -s, 0), (s, c, 0), (0, 0, 1))).T + (k * 60 - 30, 0, 150)
        thing = kit.new_mesh(f"bell{k}", x, model["faces"].tolist())
        mesh = thing.data
        layer = mesh.uv_layers.new(name="uv")
        layer.data.foreach_set("uv", model["uv"].reshape(-1, 2).astype(np.float32).ravel())
        tint = mesh.color_attributes.new("tint", "FLOAT_COLOR", "POINT")
        tint.data.foreach_set("color", np.c_[model["tint"], np.ones(len(x))].astype(np.float32).ravel())
        nodes = kit.Nodes("rust")
        new, link = nodes.tree.nodes.new, nodes.tree.links.new
        attribute = new("ShaderNodeAttribute")
        attribute.attribute_name = "tint"
        link(attribute.outputs["Color"], nodes.skin.inputs["Base Color"])
        nodes.skin.inputs["Roughness"].default_value, nodes.skin.inputs["Metallic"].default_value = .75, .5          # the game's two numbers
        nodes.material.use_backface_culling = False
        mesh.materials.append(nodes.material)
    kit.person(180, (75, 0, 0))
    kit.new_mesh("floor", [(-400, -400, 0), (400, -400, 0), (400, 400, 0), (-400, 400, 0)], [(0, 1, 2, 3)]).data.materials.append(kit.plain("floor", (.1, .1, .1)))
    kit.lamp((-150, -250, 300), (0, 0, 120), 120, 9e2)
    kit.lamp((250, -150, 200), (0, 0, 120), 200, 2.5e2, (.8, .9, 1))
    kit.background((.03, .035, .04), 1)
    kit.camera((20, -210, 135), (20, 0, 118), 52)
    kit.picture(path, (1400, 1000))
    print("LIGHT bell picture", path, flush=True)



if __name__ == "__main__":
    main()
