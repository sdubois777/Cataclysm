"""The Nexus's light body: `-- <out folder> <step of the fine volumes> <picture size> [count]`. `count` makes the light shapes only and prints their triangles;
`again` makes everything but the pictures again, which stay as an earlier run baked them.
After a bake `nexus_pictures.py <out folder>` dulls the skin and lights the eyes; then `nexus_export.py` and `nexus_send.py`.

TWO SETS OF PICTURES (the coordinator, 2027-01-01): `nexus_skin_*` for the skin, the plates, the lids and the claws, and `nexus_mouth_*` for the
mouth's inside, the teeth, the eyes, the hand, the face and the skull, because the player looks into them from 6 to 12 m for the whole fight.
At most 60,000 triangles; `nexus_levels.py` makes the two lighter levels from what this writes.
"""
import sys, pathlib, time; sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent), str(pathlib.Path(__file__).resolve().parents[1])]
import blender_kit as kit, numpy as np, light_body as lb, nexus_b as nb, nexus_b_rig as nr, nexus_new as nx
from types import SimpleNamespace
bpy = kit.bpy; out, step, size, *more = sys.argv[sys.argv.index("--") + 1:]; out = pathlib.Path(out); out.mkdir(parents=True, exist_ok=True); step, size = float(step), int(size); G = nr.G; began = time.time(); kit.fresh_scene()
MOST = {"body": 12000, "arm_l": 5200, "arm_r": 5200, "floor": 1400, "front": 1100, "back": 600}
#: Which set of pictures a part lies in; what is not named here is skin.
SHEET = {"maw": "mouth", "teeth": "mouth", "eyes": "mouth", "eaten": "mouth"}
s = nr.built(step); r = nr.Rig(s); BONES = list(r.names); print(f"OM1 built in {time.time() - began:.0f} s, {len(BONES)} bones", flush=True)
main, own, plain_surface = s.f, {}, nb.fine_surface


def one_volume(name):
    """The fine skin of one volume, without what lies deep inside the trunk."""
    f = main.parts[name]; proxy = SimpleNamespace(**{k: v for k, v in s.__dict__.items() if k != "f"}, f=f); corners, faces, layers = plain_surface(proxy)
    if name != "body":
        keep = main.parts["body"].at(corners) > -13; faces = faces[keep[faces].any(1)]; used = np.unique(faces); new = np.full(len(corners), -1); new[used] = np.arange(len(used)); corners, faces, layers = corners[used], new[faces], {k: v[used] for k, v in layers.items()}
    return corners, faces, layers


def split_surface(_):
    for name in main.parts: own[name] = one_volume(name)
    c, f, first = [], [], 0
    for a, q, _ in own.values(): c.append(a); f.append(q + first); first += len(a)
    return np.vstack(c), np.vstack(f), {k: np.concatenate([l[k] for *_, l in own.values()]) for k in own["body"][2]}


nb.fine_surface = split_surface; nb.assemble(s); look = bpy.data.objects["body"].data.materials[0]; bpy.data.objects.remove(bpy.data.objects["body"])
for o in [o for o in bpy.context.scene.objects if o.type == "LIGHT"]: bpy.data.objects.remove(o)
things = {}
for name, (c, f, layers) in own.items():
    t = kit.new_mesh("part_" + name, c, f); [kit.paint(t, k, v) for k, v in layers.items()]; t.data.materials.append(look); t.matrix_world = kit.Matrix.Scale(G, 4); things[name] = [t]
bpy.context.view_layer.update(); others = [o for o in bpy.context.scene.objects if o.type == "MESH" and not o.name.startswith("part_")]; kinds = {}
for o in others: k = o.data.name.split(".")[0]; kinds[k] = kinds.get(k, 0) + 1
print("OM1 kinds", kinds, flush=True)
light_of = {}


def light_mesh(mesh, most, calm=0.0):
    if (mesh.name, most) not in light_of:
        c = np.empty(len(mesh.vertices) * 3); mesh.vertices.foreach_get("co", c); light_of[mesh.name, most] = lb.lighter(SimpleNamespace(name="x", corners=c.reshape(-1, 3), faces=[tuple(p.vertices) for p in mesh.polygons], most=most), calm)
    return light_of[mesh.name, most]


def placed(o, most, calm=0.0, wider=1.0):
    c, f = light_mesh(o.data, most, calm); m = np.array(o.matrix_world); middle = c.mean(0); c = middle + (c - middle) * wider; return c @ m[:3, :3].T + m[:3, 3], f


def small_ball(o, rings=6, across=10, wider=1.02):
    """A small eye with few faces: as far out in every direction as the fine one; nothing where the fine one is open."""
    m = np.array(o.matrix_world); c = np.empty(len(o.data.vertices) * 3); o.data.vertices.foreach_get("co", c); c = c.reshape(-1, 3); mid = (c.min(0) + c.max(0)) / 2; far = np.linalg.norm(c - mid, axis=1); way = (c - mid) / np.maximum(far, 1e-9)[:, None]; front = c.mean(0) - mid
    front = front / np.linalg.norm(front) if np.linalg.norm(front) > .02 * far.max() else np.array((0, 0, 1.)); side = np.cross(front, (0.3, 0.9, 0.2)); side /= np.linalg.norm(side); up = np.cross(front, side); a, b = np.pi * np.arange(rings + 1) / rings, 2 * np.pi * np.arange(across) / across
    d = np.array([front] + [np.cos(x) * front + np.sin(x) * (np.cos(y) * side + np.sin(y) * up) for x in a[1:-1] for y in b] + [-front]); near = d @ way.T; best = near.argmax(1); p = mid + d * (far[best] * wider)[:, None]; at = lambda i, j: 1 + (i - 1) * across + j % across
    f = [(0, at(1, j), at(1, j + 1)) for j in range(across)] + [t for i in range(1, rings - 1) for j in range(across) for t in ((at(i, j), at(i + 1, j), at(i + 1, j + 1)), (at(i, j), at(i + 1, j + 1), at(i, j + 1)))] + [(at(rings - 1, j), len(p) - 1, at(rings - 1, j + 1)) for j in range(across)]
    there = near.max(1) > np.cos(.35); f = np.array([t for t in f if there[list(t)].all()]); used = np.unique(f); new = np.full(len(p), -1); new[used] = np.arange(len(used)); return p[used] @ m[:3, :3].T + m[:3, 3], [tuple(int(q) for q in t) for t in new[f]]


def shares_at(p):
    names, w = r.at_place(p); row = np.zeros(len(BONES)); row[[BONES.index(n) for n in names]] = w; return row


rows = {}                                                             # part name -> list of (corners, faces, one row of shares)
def add(part, o, c, f, row): rows.setdefault(part, []).append((c, f, row)); things.setdefault(part, []).append(o)
def bone(name): w = np.zeros(len(BONES)); w[BONES.index(name)] = 1; return w


eye_places = np.array([p - n * z * 0.6 for p, n, z, _ in s.eyes]) * G
for o in others:
    k = o.data.name.split(".")[0]; at = np.array(o.matrix_world.translation); p = np.empty(len(o.data.vertices) * 3); o.data.vertices.foreach_get("co", p); p = p.reshape(-1, 3); m = np.array(o.matrix_world); middle = (p.mean(0) @ m[:3, :3].T + m[:3, 3]) / G
    if k == "sucker": things[list(main.parts)[int(main.each((at / G)[None])[:, 0].argmin())]].append(o)
    elif k == "thread": bpy.data.objects.remove(o)
    elif k == "great_eye":
        c, f, _ = s.great[0].ball(11, 20); add("eyes", o, c * G, lb.triangles(f), bone("eye_great"))
    elif k in ("lids", "ball"):
        n = int(np.linalg.norm(eye_places - at, axis=1).argmin())
        if k == "ball": c, f = small_ball(o, 8, 12); add("eyes", o, c, f, bone(f"eye_{n + 1}"))
        else: c, f = placed(o, 100); add("lids", o, c, f, shares_at(s.eyes[n][0]))
    elif k == "plate": c, f = placed(o, 140); add("plates", o, c, f, shares_at(middle))
    elif k in ("hand", "face", "skull"): c, f = placed(o, 1200); add("eaten", o, c, f, shares_at(middle) if k != "face" else bone("upperarm_r"))
    elif k.startswith(("tooth", "claw", "horn", "skin")) or True:
        claw = min(np.linalg.norm(at / G - (e + np.array((0, 0, 0)))) for e, _, _ in s.claws) < 26 and at[2] < 90; big = np.linalg.norm(m[:3, 0]) if False else 0
        if claw:
            x, i = min(((x, i) for x in "lr" for i, (g, e, z) in enumerate(r.fingers[x])), key=lambda q: np.linalg.norm(r.fingers[q[0]][q[1]][1] - at / G)); c, f = placed(o, 90, wider=1.04); add("claws", o, c, f, bone(f"finger_{i + 1}_2_{x}"))
        else:
            outer = np.linalg.norm(at / G - nx.MOUTH) < 100; c, f = placed(o, 30 if outer else 12, wider=1.08); add("teeth", o, c, f, shares_at(at / G))
reach = {"teeth": 2.0, "eyes": 3.0, "lids": 3.0, "plates": 3.0, "eaten": 3.0, "claws": 3.0}; parts = []


def on_limb(name):
    def shares(c, f=None):
        names, w = r.weights(np.asarray(c) / G, name); wide = np.zeros((len(c), len(BONES))); wide[:, [BONES.index(n) for n in names]] = w; faces = np.array(light[name][1]); e = np.vstack((faces[:, :2], faces[:, 1:], faces[:, ::2]))
        for _ in range(3):                                            # neighbours take over from each other, so that no edge jumps between two far bones
            total, count = wide.copy(), np.ones(len(c))
            for a, b in ((0, 1), (1, 0)): np.add.at(total, e[:, a], wide[e[:, b]]); np.add.at(count, e[:, a], 1)
            wide = total / count[:, None]
        most = np.sort(wide, 1)[:, -4][:, None]; wide[wide < most] = 0; return wide / wide.sum(1, keepdims=True)
    return shares


light = {}
assert next(iter(own)) == "body", "the trunk has to be the first skin"
for name, (c, f, _) in own.items():
    most = MOST.get(name) or MOST[name.split("_")[0]]; a, q = lb.lighter(SimpleNamespace(name=name, corners=c * G, faces=f, most=most), 0.3); light[name] = (a, q)
    shade = tuple(k for k in ("body", "arm_l", "arm_r", "plates", "teeth") if k != name)
    if name != "body":
        parts.append(lb.Part(name, None, None, {}, None, on_limb(name), light=(a, q), reach=5.0, things=things[name], shaded_by=shade, sheet="skin")); continue
    # THE MOUTH'S INSIDE is the same skin with the same corners and the same shares, but its faces lie in the second set of pictures.
    a, q = lb.outward(a, q); light[name] = (a, q); whole = on_limb("body")(a); q = np.array(q); deep = np.min([shape(a / G) for shape in nx.hollow()], axis=0); inside = deep[q].mean(1) < 3.0
    for called, some in (("body", q[~inside]), ("maw", q[inside])):
        used = np.unique(some); new = np.full(len(a), -1); new[used] = np.arange(len(used)); light[called] = (a[used], [tuple(int(i) for i in row) for row in new[some]])
        parts.append(lb.Part(called, None, None, {}, None, lambda _, rows=whole[used]: rows, light=light[called], reach=7.0, things=things["body"], shaded_by=shade, wound=True, sheet=SHEET.get(called, "skin")))
for name, some in rows.items():
    c, f = lb.joined([(a, q) for a, q, _ in some]); w = np.repeat(np.array([row for *_, row in some]), [len(a) for a, *_ in some], 0); light[name] = (c, f)
    parts.append(lb.Part(name, None, None, {}, None, lambda _, w=w: w, light=(c, f), reach=reach[name], things=things[name], larger={"eyes": 1.6, "teeth": 1.15, "eaten": 1.5, "plates": 1.1}.get(name, 1.0), shaded_by=("body", "arm_l", "arm_r"), sheet=SHEET.get(name, "skin")))
print("OM1 light", {k: len(f) for k, (_, f) in light.items()}, "together", sum(len(f) for _, f in light.values()), f"{time.time() - began:.0f} s", flush=True)
if "count" not in more:
    lb.make(parts, out, "nexus", BONES, [r.parent[b] or "" for b in BONES], [r.place[b] * G for b in BONES], size, skins=("body", "maw", *list(own)[1:]), bake="again" not in more, limbs=True)
