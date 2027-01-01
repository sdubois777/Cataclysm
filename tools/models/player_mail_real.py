"""The mail and wool in their materials on the stage every look of gear is judged on (`gear_stage.py`), and whether the mail stands still.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_mail_real.py --
    B <bodies' folder> <the robes' work folder> <work folder> <Sex>_<which> [tag=_a] [views=sleeve,panel,three,game] [condition=0.6]
    B ... still=8 [way=levels|flat|bare] [far=game|three]       the arm moved by 2 mm from picture to picture

THE RINGS (`rung`) are laid on a steel of `real_surfaces.py`: their normal, height, light and chance are read from the modelled tile
(`mail_rings.py`) at the LEVEL the engine would read at that distance, and the relief a level has lost goes into the roughness by the
engine's own sum. So a picture from afar shows what the game will show, and not what a renderer with a hundred points in every dot makes of it.

STILL OR NOT: `still` photographs WITHOUT any smoothing between dots (every dot looks through its very middle, as a game's frame does before
its own smoothing), eight times. `way=bare` reads the full relief from afar: that one must flicker, or the test shows nothing.
`way=flat` has no rings at all: what still changes there is the light on moving folds. Lengths are centimetres, front -Y, left +X.
"""

from __future__ import annotations

import math
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import blender_kit as kit  # noqa: E402
import dungeon_light  # noqa: E402
import gear_stage  # noqa: E402
import mail_rings as mr  # noqa: E402
import player_clothes as pc  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_clothes_worn as pw  # noqa: E402
import player_robes as pr  # noqa: E402
import player_robes_worn as worn  # noqa: E402
import real_surfaces as rs  # noqa: E402

IRON = (0.120, 0.108, 0.096)                    # black-brown iron, linear: what it mirrors, not what it scatters
LOOKS = {
    "iron": rs.Look("Metal046B", "steel", tone=IRON, keep=0.35, depth=0.004, rough=(0.02, 1.0)),
    "charcoal": rs.Look("poly_wool_herringbone", "cloth", tone=(0.030, 0.027, 0.025), keep=0.1, depth=0.05, turn=False, bare=(0.08, 0.075, 0.07)),
    "pale": rs.Look("caban", "cloth", tone=(0.165, 0.158, 0.142), keep=0.05, depth=0.07, turn=False, bare=(0.24, 0.23, 0.205)),
    "belt": rs.Look("brown_leather", "leather", tone=(0.030, 0.019, 0.012), keep=0.25, depth=0.02),
}
SKIN = ((0.42, 0.27, 0.20), 0.55)
#: views: (turn of the figure, height looked at, across, how far away, how wide in cm, the camera's height over it, dots wide and high)
VIEWS = {"sleeve": (38.0, 122.0, 34.0, 200, 46, 25, (1100, 1100)), "panel": (112.0, 82.0, 0.0, 200, 58, 20, (1100, 1100)),
         "three": (32.0, 96.0, 0.0, 300, 0, 60, (800, 1500)), "back": (205.0, 96.0, 0.0, 300, 0, 60, (800, 1500)), "belt": (20.0, 106.0, 6.0, 200, 50, 10, (1100, 1100))}
GAME = (800.0, 60.0, 15.4, 600)                 # the game's camera: how far, how steep, how wide in degrees, dots: a person is 135 dots high at a third of this
TURN = 28.0


def rung(material, table, dot, way="levels", most=None):
    """Lays the rings over a steel of `real_surfaces`: `dot` is how many cm of the mail one dot of the picture covers. `most`: no rougher than this, near or
    far: shoulders and folds keep a soft sheen of metal from the game's camera."""
    import bpy

    n = rs.Nodes(material)
    nodes = n.tree.nodes
    level = {"levels": mr.level_for(dot), "bare": 0.0, "flat": 10.0}[way]
    low = min(int(level), len(table) - 2)
    share = level - low
    place = n.new("UVMap", uv_map="mail").outputs[0]
    place = n.vector("SCALE", place, scale=1.0 / mr.TILE)

    def picture(at, first):
        name = f"rings {at} {first}"
        image = bpy.data.images.get(name)
        if image is None:
            own = table[at][..., first:first + 3]
            own = own * 0.5 + 0.5 if first == 0 else own
            image = bpy.data.images.new(name, own.shape[1], own.shape[0], float_buffer=True, is_data=True)
            image.pixels.foreach_set(np.dstack([own, np.ones(own.shape[:2])]).astype(np.float32).ravel())
            image.update()
        node = n.new("TexImage", interpolation="Linear")
        node.image = image
        n.put(node.inputs[0], place)
        return node.outputs[0]
    normal = n.mix(share, picture(low, 0), picture(low + 1, 0))
    height, light, chance = n.parts(n.mix(share, picture(low, 3), picture(low + 1, 3)))
    length = n.vector("LENGTH", n.vector("SUBTRACT", n.vector("SCALE", normal, scale=2.0), (1.0, 1.0, 1.0)))
    skin = next(node for node in nodes if node.type == "BSDF_PRINCIPLED")

    def came(socket):
        return socket.links[0].from_socket if socket.links else socket.default_value
    # the clean piece: half of the photo's stains go, or from three metres the mail is spotted like felt; every ring a little lighter or darker, its top bare of black, the gaps nearly without light
    clean = nodes["clean colour"].inputs[6]
    tone = n.math("ADD", 0.62, n.math("MULTIPLY", chance, 0.75))
    n.put(clean, n.vector("SCALE", n.mix(0.55, came(clean), IRON), scale=n.math("MULTIPLY", light, n.math("MULTIPLY", tone, n.math("ADD", 0.55, n.math("MULTIPLY", height, 0.75))))))
    # the wear: rubbed on the tops, dirt and rust between
    wear = nodes["wear"]
    for k, by in enumerate((n.math("ADD", 0.45, n.math("MULTIPLY", height, 0.9)), n.math("SUBTRACT", 1.15, n.math("MULTIPLY", height, 0.4)), n.math("SUBTRACT", 0.95, n.math("MULTIPLY", height, 0.6)))):
        old = came(wear.inputs[k])
        readers = [link.to_socket for link in old.links]
        new = n.math("MULTIPLY", old, by, clamp=True)
        for socket in readers:
            n.tree.links.new(new, socket)
    # roughness: a ring alone is smoother than mail is (it glints near by); the relief a level has lost makes it 0.75 and more from the game's camera
    rough = n.math("MAXIMUM", n.math("MULTIPLY", came(skin.inputs["Roughness"]), 0.72), 0.33)
    lost = n.math("SUBTRACT", n.math("DIVIDE", 1.0, n.math("MAXIMUM", length, 0.01)), 1.0)
    r4 = n.math("POWER", rough, 4.0)
    b = n.math("MULTIPLY", n.math("MULTIPLY", lost, 2.0), n.math("SUBTRACT", 1.0, r4))
    rough = n.math("POWER", n.math("DIVIDE", n.math("ADD", r4, b), n.math("ADD", 1.0, b)), 0.25)
    n.put(skin.inputs["Roughness"], n.math("MINIMUM", rough, most) if most else rough)
    n.put(skin.inputs["Base Color"], n.vector("SCALE", came(skin.inputs["Base Color"]), scale=n.math("ADD", 0.25, n.math("MULTIPLY", light, 0.95))))
    turned = n.new("NormalMap", space="TANGENT", uv_map="mail")
    n.put(turned.inputs["Color"], normal)
    n.put(skin.inputs["Normal"], turned.outputs[0])
    return material


def with_rings(thing, places):
    """The mesh's place on the mail as a layer the tangents can be taken from."""
    layer = thing.data.uv_layers.new(name="mail")
    layer.data.foreach_set("uv", np.asarray(places, np.float32).ravel())


def close(points, faces, times=8):
    """The same surface with its folds ironed out."""
    e = np.unique(np.sort(np.vstack([faces[:, [k, (k + 1) % faces.shape[1]]] for k in range(faces.shape[1])]), 1), axis=0)
    q, many = np.array(points, float), np.bincount(e.ravel(), minlength=len(points))[:, None]
    for _ in range(times):
        s = np.zeros_like(q)
        np.add.at(s, e[:, 0], q[e[:, 1]])
        np.add.at(s, e[:, 1], q[e[:, 0]])
        q = 0.5 * q + 0.5 * s / np.maximum(many, 1)
    return q


def hem_rings(edge, down, out, rows=3, first=0.0, seed=3, closed=True):
    """Real rings along a hem: `edge` its line, `down` the way it hangs, `out` away from the body."""
    rng = np.random.default_rng(seed)
    q = np.vstack([edge, edge[:1]]) if closed else np.asarray(edge)
    way = pr.way_of(q)
    count = int(way[-1] / (mr.ACROSS / 10))
    points, faces, n = [], [], 0
    for row in range(rows):
        at = ((np.arange(count) + 0.5 * (row % 2) + 0.25) / count) * way[-1]
        if not closed:
            at = at[at < way[-1]]
        place = np.stack([np.interp(at, way, q[:, k]) for k in range(3)], 1)
        near = np.clip(np.searchsorted(way, at), 0, len(edge) - 1) % len(edge)
        ahead = np.stack([np.interp(at + 0.3, way, q[:, k], period=way[-1] if closed else None) - np.interp(at - 0.3, way, q[:, k], period=way[-1] if closed else None) for k in range(3)], 1)
        for i in range(len(at)):
            d = down[near[i]] / np.linalg.norm(down[near[i]])
            a = ahead[i] - (ahead[i] @ d) * d
            a /= max(np.linalg.norm(a), 1e-6)
            o = np.cross(a, d)
            o *= 1 if o @ out[near[i]] > 0 else -1
            p, f = mr.ring(rng, riveted=row % 2 == 0, around=24, across=8)
            lean = (1 if row % 2 == 0 else -1) * (mr.LEAN + rng.normal(0, 6))
            p = mr.turned(p, lean, rng.normal(0, 9), rng.uniform(0, 360)) / 10
            points.append(place[i] + d * (first + row * mr.DOWN / 10 + rng.normal(0, 0.02)) + p[:, :1] * a + p[:, 1:2] * d + p[:, 2:] * o)
            faces.append((f if np.cross(a, d) @ o > 0 else f[:, ::-1]) + n)
            n += len(p)
    return np.vstack(points), np.vstack(faces)


def padded(p, grid, n, closed=False, off=0.45, more=2.7):
    """The padded cloth under a hem of mail: it lies `off` under the mail's own rows and comes out `more` under its edge."""
    q = p[grid] - off * n[grid]
    q[:-1] = 0.5 * q[:-1] + 0.25 * (np.roll(q, 1, 1) + np.roll(q, -1, 1))[:-1] if closed else q[:-1]
    way = q[-1] - q[-4]
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    q = np.concatenate([q, [q[-1] + 0.5 * more * way, q[-1] + more * way]])
    k = np.arange(q.shape[0] * q.shape[1]).reshape(q.shape[:2])
    if closed:
        k = np.concatenate([k, k[:, :1]], 1)
    f = np.stack([k[1:, :-1], k[1:, 1:], k[:-1, 1:], k[:-1, :-1]], -1).reshape(-1, 4)
    q = q.reshape(-1, 3)
    outward = (pb.normals_of(q, f)[: grid.size] * n[grid].reshape(-1, 3)).sum() > 0
    return q, f if outward else f[:, ::-1]


def tube(rings):
    """Rows of points round a limb as a surface."""
    r = np.asarray(rings)
    k = np.arange(r.shape[0] * r.shape[1]).reshape(r.shape[:2])
    o = np.roll(k, -1, 1)
    faces = np.stack([k[:-1], o[:-1], o[1:], k[1:]], -1).reshape(-1, 4)
    p = r.reshape(-1, 3)
    if (pb.normals_of(p, faces) * (r - r.mean(1, keepdims=True)).reshape(-1, 3)).sum() < 0:
        faces = faces[:, ::-1]
    return p, faces


def pieces_of(told, legs, body):
    """{piece: (points, faces, look, places on the mail or None, thickness)}"""
    out = {"trousers": (legs["trousers"], legs["trousers_faces"], "charcoal", None, 0.25)}
    coat, faces = told["coat"], told["coat_faces"]
    out["mail"] = (coat, faces, "iron", told["coat_rings"], 0.12)
    panel, grid = told["panel"], told["panel_grid"]
    out["hip"] = (panel, told["panel_faces"], "iron", told["panel_rings"], 0.12)
    n = pb.normals_of(panel, told["panel_faces"])
    low = grid[-1]
    out["hip_wool"] = (*padded(panel, grid, n), "pale", None, 0.65)
    down = panel[low] - panel[grid[-4]]
    out["hip_hem"] = (*hem_rings(panel[low], down, n[low], closed=False), "links", None, 0)
    for side, name in ((1, "left"), (-1, "right")):
        sleeve = told[f"coat_sleeve_{name}"]
        edge = coat[sleeve[-1]]
        nc = pb.normals_of(coat, faces)
        out[f"hem_{name}"] = (*hem_rings(edge, edge - coat[sleeve[-3]], nc[sleeve[-1]], seed=5 + side), "links", None, 0)
        out[f"wool_{name}"] = (*padded(coat, sleeve[-5:], nc, closed=True), "pale", None, 0.65)
    arm = body.arm > 0.45
    own = body.faces[(arm[body.faces]).all(1)]
    beyond = np.maximum((body.corners - body.at["hand_l"]) @ unit(body.at["hand_l"] - body.at["lowerarm_l"]), (body.corners - body.at["hand_r"]) @ unit(body.at["hand_r"] - body.at["lowerarm_r"]))
    own = own[(beyond[own] < -1.0).all(1)]
    out["arms"] = (body.corners + 0.25 * body.normals, own, "charcoal", None, 0.15)
    ring = coat[told["coat_ring"][0]]
    middle = ring.mean(0)
    off = (ring - middle) * (1, 1, 0)
    far = np.linalg.norm(off, axis=1, keepdims=True)
    rows = [middle + off / far * (far + 0.7) + (0, 0, z) for z in np.linspace(-5.2, -0.4, 6)]
    out["belt"] = (*tube(rows), "belt", None, 0.4)
    return out


def unit(v):
    return v / np.linalg.norm(v)


def rubbing(piece, p, faces, body):
    """Where the mail is rubbed: at the belt, the elbow's outside, the shoulder blades, and wherever a fold stands out."""
    out = ((p - close(p, faces, 30)) * pb.normals_of(p, faces)).sum(1)
    touch = 0.04 + 0.44 * pc.smooth(out, 0.25, 1.1)
    if piece == "mail":
        touch = np.maximum(touch, 0.55 * np.exp(-((p[:, 2] - 106.0) / 4.0) ** 2) * (np.abs(p[:, 0]) < 25))
        for side in "lr":
            touch = np.maximum(touch, 0.6 * np.exp(-(np.linalg.norm(p - body.at[f"lowerarm_{side}"] - (0, 5, 0), axis=1) / 6.0) ** 2))
    return touch


def dressed(pieces, body, state, dot, way, table):
    made, out = {}, {}

    def look(key):
        if key not in made:
            made[key] = rs.surface(key, LOOKS["iron" if key == "links" else key], min(state + 0.25, 1.0) if key == "links" else state)
            if key == "iron":
                rung(made[key], table, dot, way)
        return made[key]
    inside = rs.nothing()
    for i, (piece, (p, faces, key, places, thick)) in enumerate(pieces.items()):
        thing = out[piece] = kit.new_mesh(piece, p, faces)
        thing.data.materials.append(look(key))
        thing.data.materials.append(inside if piece in ("mail", "trousers", "arms", "hip") else look(key))
        rs.painted(thing, "touch", rubbing(piece, np.asarray(p, float), np.asarray(faces), body) if key == "iron" else np.full(len(p), 0.35 if key in ("links", "belt") else 0.12))
        rs.painted(thing, "panel", np.full(len(faces), 3.0 + i), on_faces=True)
        if places is not None:
            with_rings(thing, places)
        if key != "links":
            more = thing.modifiers.new("round", "SUBSURF")
            more.levels = more.render_levels = 2 if key == "iron" else 1
        if thick:
            solid = thing.modifiers.new("thick", "SOLIDIFY")
            solid.thickness, solid.offset, solid.material_offset = thick, -1.0, 1
    return out


def moved(points, by_weights, body, degrees):
    """The points with the left upper arm raised by so many degrees."""
    pw.POSES["still"] = [("upperarm_l", pw.Y, degrees)]
    return pw.posed(points, by_weights, pw.frames_of(body, "still"))


def main(words):
    import bpy

    options = dict(w.split("=", 1) for w in words if "=" in w)
    bodies, robes, work, name = (w for w in words if "=" not in w)
    work, tag, state = pathlib.Path(work), options.get("tag", ""), float(options.get("condition", 0.6))
    body = pb.Body(pathlib.Path(bodies), *name.split("_", 1))
    told = dict(np.load(work / f"mail_{name}{tag}.npz"))
    legs = np.load(pathlib.Path(robes) / f"robe_{name}_m.npz")
    pieces = pieces_of(told, legs, body)
    table = mr.levels(np.load(work / "rings.npz")["tile"])
    skin_look = SKIN

    def scene(dot, way="levels", own=pieces, skin=body.corners, samples=96):
        kit.fresh_scene()
        kit.use_graphics_card(samples)
        kit.new_mesh("skin", skin, body.faces).data.materials.append(kit.plain("skin", *skin_look))
        things = dressed(own, body, state, dot, way, table)
        return gear_stage.light(), things

    def eye(view, aim, sun=40.0):
        for thing in [t for t in bpy.data.objects if t.type == "CAMERA"]:
            bpy.data.objects.remove(thing)
        a = math.radians(TURN if view.startswith("game") else VIEWS[view][0])

        def round_(x, y, z):
            return (x * math.cos(a) - y * math.sin(a), x * math.sin(a) + y * math.cos(a), z)
        if view.startswith("game"):
            far, steep, wide, dots = GAME
            kit.camera(round_(0, -far * math.cos(math.radians(steep)), 90 + far * math.sin(math.radians(steep))), (0, 0, 90), wide)
            aim((dungeon_light.SUN_YAW if view == "gameshade" else sun) - math.degrees(a))
            return (dots, dots)
        _, high, across, far, wide, over, size = VIEWS[view]
        degrees = 2 * math.degrees(math.atan(0.5 * wide / far)) if wide else 2 * math.degrees(math.atan(0.5 * 108 / far))
        kit.camera(round_(across, -far, high + over), round_(across, 0, high), degrees)
        aim(sun - math.degrees(a))
        return size

    def dot_of(view, size):
        far, wide = (GAME[0], 2 * GAME[0] * math.tan(math.radians(GAME[2] / 2))) if view.startswith("game") else (0, VIEWS[view][4] or 108)
        return wide / size[0]

    if "still" not in options:
        for view in options.get("views", "sleeve,panel,three,game").split(","):
            size = (GAME[3],) * 2 if view.startswith("game") else VIEWS[view][6]
            aim, _ = scene(dot_of(view, size) * (3 if view.startswith("game") else 1), options.get("way", "levels"), samples=int(options.get("samples", 110)))
            eye(view, aim, 95.0 if view == "panel" else 40.0)
            kit.picture(work / f"real_{name}{tag}_{view}{options.get('word', '')}.png", size, look=gear_stage.LOOK)
            print(f"## made {view}", flush=True)
        return
    # DOES IT STAND STILL: eight pictures, 2 mm of the elbow's way from one to the next, each dot read through its very middle
    way, far = options.get("way", "levels"), options.get("far", "game")
    dots = 200 if far == "game" else 560                    # a person 135 dots high; or about as near as a player ever looks in play, 3.4 mm a dot
    wide = 2 * GAME[0] * math.tan(math.radians(GAME[2] / 2))
    corners = np.asarray(body.corners)
    tree = worn.KD(corners, body.weights, 4)
    weights = {k: tree(np.asarray(v[0], float)) for k, v in pieces.items()}
    long = np.linalg.norm(body.at["lowerarm_l"] - body.at["upperarm_l"])
    for i in range(int(options["still"])):
        angle = math.degrees(0.2 * i / long)
        own = {k: (moved(np.asarray(v[0], float), weights[k], body, angle), *v[1:]) for k, v in pieces.items()}
        aim, things = scene(wide / dots, way, own, moved(corners, body.weights, body, angle), samples=int(options.get("samples", 1024)))
        eye("game", aim)
        bpy.context.scene.cycles.use_denoising = False
        bpy.context.scene.cycles.use_adaptive_sampling = False
        bpy.context.scene.cycles.pixel_filter_type, bpy.context.scene.render.filter_size = "BOX", 0.01
        kit.picture(work / f"still_{far}_{way}_{i}.png", (dots, dots), look=gear_stage.LOOK)
        if i == 0:                                          # which dots are the sleeve's: it alone shines
            glow, black = kit.Nodes("own"), kit.Nodes("others")
            glow.set(Base_Color=(0, 0, 0), Emission_Color=(1, 1, 1), Emission_Strength=1.0)
            black.set(Base_Color=(0, 0, 0), Emission_Strength=0.0)
            for thing in bpy.data.objects:
                if thing.type == "MESH":
                    for slot in range(len(thing.data.materials)):
                        thing.data.materials[slot] = glow.material if thing.name == "mail" else black.material
            for lamp in [t for t in bpy.data.objects if t.type == "LIGHT"]:
                bpy.data.objects.remove(lamp)
            kit.background((0, 0, 0), 0.0)
            bpy.context.scene.view_settings.view_transform = "Raw"
            bpy.context.scene.cycles.samples = 16
            kit.picture(work / f"still_{far}_{way}_own.png", (dots, dots), look="None")
        print(f"## still {far} {way} {i}", flush=True)


if __name__ == "__main__" and "--" in sys.argv:
    main(sys.argv[sys.argv.index("--") + 1:])
