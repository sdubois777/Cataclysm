"""The giant of corpses in the dungeon's light.   -- <parts name> <samples> <out prefix> <view>...

views: game grey ids (the fight's camera), eye front left right back over zoom; `small` and `full` switch the form, `clay` and `skin` the material of the near views."""
import pickle, sys
sys.dont_write_bytecode = True
sys.path[:0] = ["C:/om1/tools/models", "C:/om1_shots/work", "C:/om1_shots/work/void", "C:/od1_shots/boss"]
import blender_kit as kit
import bpy
import numpy as np
import dress, room, two
from field import noise
what, n, out, *views = sys.argv[sys.argv.index("--") + 1:]
q = pickle.load(open(f"C:/od1_shots/boss/{what}_parts.pickle", "rb"))
room.enter(int(n), wall=False)
S = bpy.context.scene
A = lambda *k: np.array(k, float)
clay = dress.grey()
skin, cloth = dress.look("skin", .78, .55, 1.1), dress.look("cloth", .95, .8, .45, True)
hair = dress.look("hair", .7, .3, .6)
dark = dress.flat("core", (.006, .005, .0045))
made = []


def ids():
    k = kit.Nodes("ids")
    t = k.tree
    info, e = t.nodes.new("ShaderNodeObjectInfo"), t.nodes.new("ShaderNodeEmission")
    t.links.new(info.outputs["Color"], e.inputs["Color"])
    o = next(x for x in t.nodes if x.type == "OUTPUT_MATERIAL")
    t.links.new(e.outputs[0], o.inputs["Surface"])
    return k.material


def add(name, x, f, tone, rest, material, number, group):
    use, back = np.unique(f, return_inverse=True)
    o = dress.thing(name, x[use], back.reshape(f.shape), np.broadcast_to(tone, x.shape)[use], rest[use], material)
    o["id"], o["group"] = number, group
    o.color = ((number % 16 * 16 + 8) / 255, (number // 16 * 16 + 8) / 255, 1, 1) if number else (0, 0, 1, 1)
    if number and name.startswith("laid") and material is cloth:                     # the hip cloths by themselves, for measuring
        o.color[2] = .9
    made.append((o, material))


LINEN = {"open": (.235, .215, .175), "heavy": (.205, .185, .150), "young": (.265, .252, .222), "crone": (.180, .168, .142), "drowned": (.190, .192, .176)}
LIGHTER = 2.05                                                                       # skin against the floor: 95 to 135 in the sun, by measurement
HAIR = {"drowned": (.04, .036, .03), "heavy": (.045, .030, .02), "young": (.032, .024, .02), "crone": (.17, .16, .145)}
SOIL = A(.085, .066, .046)
GREY = {"open": .75, "heavy": .62, "young": .55, "crone": .72, "drowned": .34}


def dead(tone, rest, kind, i, z):
    """The skins drawn together: no paint colours, nothing near white, nothing near black; soil and patches differ from corpse to corpse."""
    rng = np.random.default_rng(700 + i)
    L = np.maximum(tone @ A(.25, .60, .15), 1e-4)[:, None]
    red = np.clip((tone[:, :1] / np.maximum(tone[:, 1:2], 1e-4) - 1.5) / .55, 0, 1)                  # open flesh keeps its colour
    hue = tone / L
    hue = 1 + (hue - 1) * np.maximum(GREY[kind], red)
    out = hue * .155 * (L / .155) ** (.52 + .25 * red) * rng.uniform(.88, 1.10) * (1 + rng.uniform(-.04, .04, 3))
    p = rest + rng.uniform(-300, 300, 3)
    soil = np.clip((noise(p, 13, 1) + .6 * noise(p, 4, 2) - .10) / .55, 0, 1)[:, None] * rng.uniform(.55, .95)
    bruise = np.clip((noise(p, 10, 3) - .20) / .4, 0, 1)[:, None] * .5
    out = out * (1 - red * .88) + A(.026, .010, .007) * red                               # old, dark, dry
    out = out * (1 - bruise * (1 - A(.80, .62, .66)))
    out = (out * (1 - soil) + SOIL * soil) * LIGHTER * (1 + (np.interp(z, (190, 330), (1.08, 2.3))[:, None] - 1) * (1 - red))      # the shoulders lighter than the hands, which drag through the dirt
    return out / (1 + ((out @ A(.25, .60, .15))[:, None] / .41) ** 4) ** .25                                            # nothing near white


def linen(kind, rest, i, hem=False):
    """Old linen, grey to grey beige, stained; the cloth round the hips is dirty towards its hem."""
    rng = np.random.default_rng(900 + i)
    p = rest + rng.uniform(-300, 300, 3)
    c = A(*LINEN[kind]) * rng.uniform(.88, 1.12) * (.60 if hem else 1)              # the hip cloths go down to a dirty dark grey, for the face has to be lighter
    stain = np.clip((noise(p, 9, 4) + .5 * noise(p, 3, 5) - .15) / .5, 0, 1)[:, None] * .38
    if hem:
        up = (99 - rest[:, 2]) / 39 + .16 * noise(p, 6, 6) + .08 * noise(p, 2, 7)
        stain = np.maximum(stain, .72 * np.clip((up - .55) / .45, 0, 1)[:, None])
    return c * (1 - stain) + A(.070, .056, .040) * stain


for i, r in enumerate(q["parts"]):
    k, x, d = r["kind"], r["corners"], r["dark"]
    tone = np.full(x.shape, .25)
    if r["tone"] is not None:
        tone[:len(r["tone"])] = r["tone"]
    tone[r["own"]:] = (.15, .05, .04)
    tone = dead(tone, r["rest"], k, i, x[:, 2]) * d
    for s in np.unique(r["stuff"]):
        f = r["faces"][r["stuff"] == s]
        mat = cloth if s in ("cloth", "rope", "linen") else hair if s == "hair" else skin
        c = linen(k, r["rest"], i) * d if s in ("cloth", "linen", "rope") else np.full(3, .012) if s == "hair" else tone * .6 if s == "eyes" else tone
        add(f"{r['name']}_{s}", x, f, c, r["rest"], mat, i + 1, r["group"])
for j, r in enumerate(q.get("laid", [])):                                            # hip cloths and hair, laid in by drape.py
    add(f"laid_{j}", r["corners"], r["faces"], (linen(r["kind"], r["rest"], r["part"], True) if r["stuff"] == "cloth" else np.array(HAIR[r["kind"]])) * r.get("tone", 1.0), r["rest"], cloth if r["stuff"] == "cloth" else hair, r["part"] + 1, r["group"])
sys.path.append("C:/od1_shots/boss/head")
import place
own = np.load("C:/od1_shots/boss/head/head.npz")                                    # the giant's own head
sewn = np.load("C:/od1_shots/boss/head/skin.npz") if "sewn" in views else None      # its skin of many dead; without the word it stays plain grey
views = [w for w in views if w != "sewn"]


def glow(name, middle, reach, lobes, uneven=0.0):
    """Light in the air itself, with no surface and no edge: each lobe is (offset, widths, strength, colour) and fades to nothing; `uneven` breaks it up like smoke."""
    k = kit.Nodes(name)
    t = k.tree
    t.nodes.remove(k.skin)
    new = lambda kind, how=None: (lambda n: (setattr(n, "operation", how) if how else None, n)[1])(t.nodes.new("ShaderNode" + kind))
    link = t.links.new
    at = new("TexCoord").outputs["Object"]
    smoke = None
    if uneven:
        tex, span = new("TexNoise"), new("MapRange")
        tex.inputs["Scale"].default_value, tex.inputs["Detail"].default_value = 1 / uneven, 3
        link(at, tex.inputs["Vector"])
        link(tex.outputs[0], span.inputs["Value"])
        for n, v in (("From Min", .40), ("From Max", .66), ("To Min", .06), ("To Max", 1.9)):
            span.inputs[n].default_value = v
        smoke = span.outputs[0]
    whole = None
    for off, wide, strength, colour in lobes:
        away, scale, dot, half, fade, much, e = new("VectorMath", "SUBTRACT"), new("VectorMath", "DIVIDE"), new("VectorMath", "DOT_PRODUCT"), new("Math", "MULTIPLY"), new("Math", "EXPONENT"), new("Math", "MULTIPLY"), new("Emission")
        away.inputs[1].default_value, scale.inputs[1].default_value = tuple(middle + off), tuple(np.broadcast_to(wide, 3))
        link(at, away.inputs[0])
        link(away.outputs[0], scale.inputs[0])
        link(scale.outputs[0], dot.inputs[0])
        link(scale.outputs[0], dot.inputs[1])
        link(dot.outputs["Value"], half.inputs[0])
        half.inputs[1].default_value = -.5
        link(half.outputs[0], fade.inputs[0])
        link(fade.outputs[0], much.inputs[0])
        much.inputs[1].default_value = strength
        last = much.outputs[0]
        if smoke is not None:
            both = new("Math", "MULTIPLY")
            link(last, both.inputs[0])
            link(smoke, both.inputs[1])
            last = both.outputs[0]
        e.inputs["Color"].default_value = (*colour, 1)
        link(last, e.inputs["Strength"])
        if whole is None:
            whole = e.outputs[0]
        else:
            join = new("AddShader")
            link(whole, join.inputs[0])
            link(e.outputs[0], join.inputs[1])
            whole = join.outputs[0]
    link(whole, k.end.inputs["Volume"])
    u, v = np.meshgrid(np.linspace(0, 2 * np.pi, 25)[:-1], np.linspace(0, np.pi, 13))
    ball = np.stack([np.sin(v) * np.cos(u), np.sin(v) * np.sin(u), np.cos(v)], -1).reshape(-1, 3)
    o = kit.new_mesh(name, middle + ball * reach, [(i * 24 + 24 + j, i * 24 + 24 + (j + 1) % 24, i * 24 + (j + 1) % 24, i * 24 + j) for i in range(12) for j in range(24)])
    o.data.materials.append(k.material)
    o.visible_shadow = False


GREEN, PALE = (.20, 1, .34), (.55, 1, .66)
S.cycles.volume_step_rate = .25
for part, face, tone, mat in (("flesh", "quads", .27, skin), ("skull", "skull_t", .22, skin), ("jaw", "jaw_t", .22, skin), ("teeth", "teeth_t", .30, skin), ("cord", "cord_q", .05, cloth if sewn is None else hair)):
    add(f"head_{part}", place.world(own[part]), own[face], np.full(3, tone) if sewn is None else sewn[part], own[part], mat, 250, 0)
if sewn is not None:
    add("head_hair", sewn["hair"], sewn["hair_q"], sewn["hair_c"], sewn["hair"], hair, 251, 0)
for i, (x, share) in enumerate(zip(place.world(own["eyes"]), (1.0, .55), strict=True)):      # far inside each eye a hot point that fades into the socket; one is weaker
    b = bpy.data.lights.new("eye", "POINT")
    b.energy, b.color, b.shadow_soft_size = .05 * share, (.42, 1, .55), .02
    o = bpy.data.objects.new("eye", b)
    o.location = x + place.TURN @ A(0, -4, 0)
    S.collection.objects.link(o)
    glow(f"eye_{i}", x + place.TURN @ A(0, -3, -2), 8.0, ((A(0, 0, 0), 1.0, 95 * share, PALE), (A(0, 0, 0), 1.9, 8.0 * share, GREEN)))
for k, (line, r) in enumerate(q["core"]):
    a = np.linspace(0, 2 * np.pi, 15)[:-1]
    go = np.gradient(line, axis=0)
    go /= np.linalg.norm(go, axis=1, keepdims=True)
    u = np.cross(go, (0.3, 1, .1))
    u /= np.linalg.norm(u, axis=1, keepdims=True)
    c = line[:, None] + (u[:, None] * np.cos(a)[None, :, None] + np.cross(go, u)[:, None] * np.sin(a)[None, :, None]) * r[:, None, None]
    f = np.array([(i * 14 + j, i * 14 + (j + 1) % 14, i * 14 + 14 + (j + 1) % 14, i * 14 + 14 + j) for i in range(len(line) - 1) for j in range(14)])
    add(f"core_{k}", c.reshape(-1, 3), f, (.01, .01, .01), c.reshape(-1, 3), dark, 0, 0)
G = q["guide"]
w = G["hole_way"] / np.linalg.norm(G["hole_way"])
e = A(1, 0, 0)
f = np.cross(e, w)
u, v = np.meshgrid(np.linspace(0, 2 * np.pi, 41)[:-1], np.linspace(0, np.pi / 2, 9))
bowl = G["hole"] - w * 64 + (e * 50 * (np.cos(u) * np.cos(v))[..., None] + f * 41 * (np.sin(u) * np.cos(v))[..., None] - w * 20 * np.sin(v)[..., None])      # the dark at the bottom of the hole
add("bowl", bowl.reshape(-1, 3), np.array([(i * 40 + j, i * 40 + (j + 1) % 40, i * 40 + 40 + (j + 1) % 40, i * 40 + 40 + j) for i in range(8) for j in range(40)]), (.01, .01, .01), bowl.reshape(-1, 3), dark, 0, 0)
stand = two.stand_in((250, -330, 0), 200)
for back, power, wide in ((50, .96, .06),):                                          # deep inside: it touches only the inner edges of the rim
    lamp = bpy.data.lights.new("inside", "POINT")
    lamp.energy, lamp.color, lamp.shadow_soft_size = power, (.42, 1, .55), wide
    o = bpy.data.objects.new("inside", lamp)
    o.location = G["hole"] - w * back
    S.collection.objects.link(o)
glow("glow", G["hole"] - w * 50, 44, ((e * 6 + f * 3, (5, 5, 5), 4.4, PALE), (e * 2 - f * 2, (11, 9, 9), 1.1, GREEN), (e * -15 + f * 9, (8, 5, 5), .9, GREEN), (e * 14 - f * 13, (5, 8, 8), .6, GREEN)), 9.0)      # no core with an edge: smoke that glows, brighter at one side
a = np.linspace(0, 2 * np.pi, 65)[:-1]
ring = np.array([(6500 * np.cos(t), 6500 * np.sin(t), z) for z in (-50, 5000) for t in a])
behind = kit.new_mesh("behind", ring, [(i, (i + 1) % 64, 64 + (i + 1) % 64, 64 + i) for i in range(64)])
behind.data.materials.append(dress.flat("behind", (0, 0, 0), (.045, .047, .052), 1))
behind.visible_shadow = behind.visible_diffuse = behind.visible_glossy = False
room.stand(0)
IDS = ids()
E35 = np.radians(35)
near = dict(front=((0, -900, 420), (0, 0, 270), 40), left=((900, -160, 380), (0, 0, 270), 40), right=((-900, -160, 380), (0, 0, 270), 40), back=((120, 950, 420), (0, 0, 270), 40), eye=((600 * np.sin(E35), -600 * np.cos(E35) - 40, 175), (0, -20, 262), 98), over=((0, -700, 860), (0, -30, 300), 40), zoom=((0, -765, 1020), (0, -20, 250), 27), head=((0, -765, 1390), (0, -45, 452), 11), beside=((-265, -765, 880), (-265, -70, 85), 17), hand=((330, -420, 260), (195, -110, 150), 32), foot=((60, -520, 240), (0, 0, 90), 38))
grey = False


def player(at, turn):
    global stand
    for o in stand:
        bpy.data.objects.remove(o)
    stand = two.stand_in(at, turn)
    room.stand(0)


def paint(kind):
    for o, own in made:
        o.data.materials[0] = {"colour": own, "grey": clay if o["id"] else dark, "ids": IDS}[kind]


for v in views:
    if v in ("small", "full"):
        for o, _ in made:
            o.hide_render = v == "small" and o["group"] > 0
        out = out + v[0] + "_"
        continue
    if v in ("clay", "skin"):
        grey = v == "clay"
        continue
    if v == "beside":                                                                # the Unburied, finished earlier, in the same light
        d = np.load("C:/od1_shots/unburied/game/unburied.npz", allow_pickle=True)
        o = kit.new_mesh("unburied", d["corners"] + A(-365, -80, 0), d["faces"])
        o.data.uv_layers.new(name="uv").data.foreach_set("uv", d["uv"].astype(np.float32).ravel())
        k = kit.Nodes("unburied")
        t = k.tree.nodes.new("ShaderNodeTexImage")
        t.image = bpy.data.images.load("C:/od1_shots/send/Unburied/unburied_colour.png")
        k.tree.links.new(t.outputs[0], k.skin.inputs["Base Color"])
        k.skin.inputs["Roughness"].default_value = .8
        o.data.materials.append(k.material)
        for p in o.data.polygons:
            p.use_smooth = True
        room.stand(0)
    if v == "eye":
        player((-170, -250, 0), 205)
    elif v in ("game", "grey"):
        player((250, -330, 0), 200)
    paint("ids" if v == "ids" else "grey" if v == "grey" or grey else "colour")
    if v == "ids":
        keep = (S.view_settings.view_transform, S.view_settings.look, S.view_settings.exposure, S.cycles.samples, S.cycles.use_denoising, S.cycles.pixel_filter_type, S.cycles.filter_width, S.world)
        ours = {o.name for o, _ in made}
        hidden = [o for o in bpy.data.objects if o.type in ("MESH", "LIGHT", "CURVE") and o.name not in ours and not o.hide_render]
        for o in hidden:
            o.hide_render = True
        S.view_settings.look, S.view_settings.view_transform, S.view_settings.exposure = "None", "Raw", 0
        S.cycles.samples, S.cycles.use_denoising, S.cycles.pixel_filter_type, S.cycles.filter_width, S.world = 1, False, "BOX", .01, bpy.data.worlds.new("none")
    if v in near:
        place, look, wide = near[v]
        room.stand(-30 if v == "front" else 0)                                       # the front lies in its own shadow: turned towards the sun, the camera with him
        room.shot(f"{out}{v}.png", (2560, 1080) if v == "eye" else (1200, 1200), place, look, wide)
        room.stand(0)
    else:
        room.shot(f"{out}{v}.png", (2560, 1080), at=(0, -120, 60), high=1.5)
    if v == "ids":
        S.view_settings.view_transform, S.view_settings.look, S.view_settings.exposure, S.cycles.samples, S.cycles.use_denoising, S.cycles.pixel_filter_type, S.cycles.filter_width, S.world = keep
        for o in hidden:
            o.hide_render = False
