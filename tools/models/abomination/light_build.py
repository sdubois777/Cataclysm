"""The giant's light body and its bones, from the fine parts: what the game gets.

    blender --background --python light_build.py -- <folder> <level> [<level> ...]

Needs `kinds.pickle` (light_kinds.py) and `head_low.pickle` (light_head.py) in the folder. Level 0 must be built first:
it chooses the bones and writes `bones.json`, which the other levels read. Writes `body_<level>.npz`:

    corners, faces      the body as it stands, centimetres, looking toward -Y, its left is +X
    uv                  for each triangle corner its place in the picture of its set
    set                 for each triangle: 0 the four dead of the free base mesh, 1 the open man, linen, hair, torn
                        ends and the dark filling, 2 the giant's own head
    tint                for each corner what the picture is multiplied by, divided by SIX (so it fits 0..1)
    normal              for each corner the way it looks, taken from its whole body before the cut
    lit, glow           what the one material lights from within: see `marks`
    bone, weight        four bones for each corner
    part, stuff         for each triangle the fine part it comes from (-1 filling, -2 head) and what it is

Every corpse is the shared light body of its kind in its own pose; each is stiff on a bone of its own. What no view
from outside reaches in any of the poses of `POSES` is cut away, and the corpses inside become a dark filling.
Runs in Blender without rendering (it needs Blender's edge collapse and its ray tree).
"""

import json
import pickle
import sys
from pathlib import Path

import numpy as np
from mathutils.bvhtree import BVHTree

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE / "head")]
import light_kinds as lk  # noqa: E402
import man  # noqa: E402
import place  # noqa: E402

FINE = "C:/od1_shots/boss"
A = lambda *q: np.array(q, float)  # noqa: E731
unit = lambda v: v / max(np.linalg.norm(v), 1e-9)  # noqa: E731
I = man.I
NAMES = man.NAMES

# where each thing lies in the pictures ------------------------------------------------------------------------------
#: kind -> (set, left, bottom) of its half-wide square
SQUARE = {"heavy": (0, 0.0, 0.0), "young": (0, 0.5, 0.0), "crone": (0, 0.0, 0.5), "drowned": (0, 0.5, 0.5), "open": (1, 0.0, 0.0)}
#: shared patches of set 1: left, bottom, width, height
PATCH = {"linen": (0.5, 0.0, 0.5, 0.5), "hair": (0.0, 0.5, 0.25, 0.25), "flesh": (0.25, 0.5, 0.25, 0.25), "dark": (0.0, 0.75, 0.25, 0.25)}
INSET = 0.06
SIX = 6.0                                           # the tint is stored divided by this

# colours of the fine model (look.py), which the tint has to give back -------------------------------------------------
LINEN = {"open": (.235, .215, .175), "heavy": (.205, .185, .150), "young": (.265, .252, .222), "crone": (.180, .168, .142), "drowned": (.190, .192, .176)}
LINEN_MEAN = np.mean(list(LINEN.values()), 0)
HIP = 0.60                                          # the hip cloths are darker than the old linen
DIRT = A(.070, .056, .040)
HAIR = {"drowned": (.04, .036, .03), "heavy": (.045, .030, .02), "young": (.032, .024, .02), "crone": (.17, .16, .145), "open": (.04, .034, .028)}
HAIR_BAKED = 0.16
LIGHTER = 2.05

#: how many triangles a laid hip cloth and a laid head of hair get at each level
CLOTH_AIM, HAIR_AIM = (40, 16, 8), (44, 18, 8)
#: the dark filling is the fine model's core, this much wider (across, along the view) now that the corpses inside are gone
FILL = {"arm": (1.25, 1.25), "leg": (2.0, 2.0), "spine": (2.1, 1.6)}
BONES_AT_MOST = 150
#: the corpse along the right shoulder that is torn out and thrown
TORN_OUT = "arm_R_6"
#: faces of corpses at the giant's front that can glow from within, and how far apart they lie at least (cm)
FACES_LIT, FACES_APART = 5, 45.0
#: how far from an eye or the mouth of such a face a corner still glows, how far round an eye of the giant's own head,
#: and how far from the light deep in the chest its wall is still lit (cm)
FACE_REACH, EYE_REACH, HOLE_REACH = 5.5, 5.0, 70.0
#: so many corners of triangles must glow at level 0 for a face to count as whole, and so far in front of the giant's
#: middle its nose must lie (cm): a face nearer the middle was covered by the corpses in front of it
FACE_WHOLE, FACE_FRONT = 100, 20.0
#: triangles at each level, a little under the order's 60,000, 25,000 and 10,000
AT_MOST = (59600, 24800, 9900)
#: a corpse of the inside is worth this much of one outside
INSIDE = 0.3
#: what is a sheet with two sides and not a closed body
SHEETS = ("hipcloth", "cloth", "rope", "torn", "guts", "hair")


def in_patch(name, u, v):
    a, b, w, h = PATCH[name]
    return np.stack([a + w * (INSET + (1 - 2 * INSET) * np.clip(u, 0, 1)), b + h * (INSET + (1 - 2 * INSET) * np.clip(v, 0, 1))], -1)


def wave(t):
    """0..1..0..: a cloth goes round the hips without a seam in the picture."""
    t = np.mod(t, 2.0)
    return np.where(t > 1, 2 - t, t)


# the parts ----------------------------------------------------------------------------------------------------------


def limb_names(what):
    """Which of the man's bones a cut-out keeps: the same rule as make.whole."""
    if what == "top":
        return np.array([n not in man.BELONGS["legs"] and n != "pelvis" for n in NAMES])
    if what == "head":
        return np.array([n in man.BELONGS["head"] for n in NAMES])
    q = [k[:-2] if k.endswith("_L") else k for k in man.BELONGS[what[:3] + "_L"]]
    return np.array([n.endswith(what[-2:]) and n[:-2].rstrip("_123") in q for n in NAMES])


def closed(faces, cut, count):
    """Fans over the open rims that a cut left: triangles, and for each new corner the corners it is the middle of."""
    e = np.concatenate([faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 0]]])
    have = set(map(tuple, e.tolist()))
    go = {a: b for a, b in e.tolist() if (b, a) not in have}
    fans, middles = [], []
    while go:
        a = next(iter(go))
        loop = [a]
        while loop[-1] in go:
            loop.append(go.pop(loop[-1]))
        loop = loop[:-1]
        if len(loop) < 3 or np.mean([k in cut for k in loop]) < 0.6:
            continue
        new = count + len(middles)
        middles.append(loop)
        fans += [(loop[(j + 1) % len(loop)], loop[j], new) for j in range(len(loop))]
    return np.array(fans, int).reshape(-1, 3), middles


def low_part(i, part, level, kinds, dead):
    """One fine part as the light body of its kind in the part's pose."""
    kind = part["kind"]
    k, d = kinds[kind][level], dead[kind]
    pick, faces, stuff, uv = k["pick"], k["faces"], k["stuff"], k["uv"]
    what = part["what"]
    ok = np.ones(len(faces), bool)
    cut = set()
    if what != "whole":
        hold = d["weights"].argmax(1)[pick]
        ok = limb_names(what)[hold][faces].all(1)
        if what[:3] in ("arm", "leg", "hea"):
            ok &= ~np.isin(stuff, ("rope", "guts", "cloth") if what[:3] == "leg" else ("rope", "guts"))
        cut = set(np.unique(faces[~ok]).tolist())
    faces, stuff, uv = faces[ok], stuff[ok], uv[ok]
    x, w52 = part["corners"][pick], d["weights"][pick]
    sq = SQUARE[kind]
    uv = A(sq[1], sq[2]) + uv * 0.5
    sets = np.full(len(faces), sq[0])
    if what != "whole":
        fans, middles = closed(faces[stuff == "body"], cut, len(x))
        if len(fans):
            x = np.concatenate([x, [x[m].mean(0) for m in middles]])
            w52 = np.concatenate([w52, [w52[m].mean(0) for m in middles]])
            ring = {}
            for m in middles:
                for j, c in enumerate(m):
                    a = 2 * np.pi * j / len(m)
                    ring[c] = (.5 + .45 * np.cos(a), .5 + .45 * np.sin(a))
            fan_uv = np.array([[ring[b], ring[a], (.5, .5)] for b, a, _ in fans.tolist()])
            faces = np.concatenate([faces, fans])
            stuff = np.concatenate([stuff.astype("U8"), np.full(len(fans), "flesh", "U8")])
            uv = np.concatenate([uv, in_patch("flesh", fan_uv[..., 0], fan_uv[..., 1])])
            sets = np.concatenate([sets, np.ones(len(fans), int)])
    use, back = np.unique(faces, return_inverse=True)
    return dict(x=x[use], faces=back.reshape(-1, 3), uv=uv, set=sets, stuff=stuff.astype("U8"), part=i, w52=w52[use], bind="part")


def clump(x, quads, aim):
    """Ribbons of hair as one closed lump: a shell round them at a centimetre, then reduced."""
    import openvdb as vdb
    low = x.min(0) - 5
    tri = np.concatenate([quads[:, [0, 1, 2]], quads[:, [0, 2, 3]]])
    grid = vdb.FloatGrid.createLevelSetFromPolygons((x - low).astype(np.float32), triangles=tri.astype(np.uint32), transform=vdb.createLinearTransform(1.0), halfWidth=3.0)
    corners, faces = grid.convertToQuads(1.1)
    if not len(faces):
        return None
    corners = corners.astype(float) + low
    a, b, c = (corners[faces[:, k]] for k in range(3))
    if (np.cross(b - a, c - a) * (a - corners.mean(0))).sum() < 0:
        faces = faces[:, ::-1]
    return lk.reduced(corners, faces.tolist(), None, aim)[:2]


def low_laid(r, level, rng):
    """A hip cloth or a head of hair that drape.py laid on one corpse."""
    quads = np.asarray(r["faces"])
    if r["stuff"] == "cloth":
        x, f, _ = lk.reduced(r["corners"], [tuple(q[:3]) if q[2] == q[3] else tuple(q) for q in quads.tolist()], None, CLOTH_AIM[level])
        on = lk.on_fine(x, r["corners"], np.arange(len(r["corners"])))
        x, rest = r["corners"][on], r["rest"][on]
        a, b, c = (x[f[:, k]] for k in range(3))
        if (np.cross(b - a, c - a) * ((a + b + c) / 3 - x.mean(0))).sum() < 0:      # drape.py's cloths are turned inside out: the front looks away from the hips
            f = f[:, ::-1]
        turn = rng.uniform(0, 2)
        u = wave(np.arctan2(rest[:, 1], rest[:, 0]) / np.pi * 1.5 + turn)
        v = (rest[:, 2] - 58) / 44
        uv = in_patch("linen", u, v)[f]
        hem = .72 * np.clip(((99 - rest[:, 2]) / 39 - .55) / .45, 0, 1)
        return dict(x=x, faces=f, uv=uv, set=np.ones(len(f), int), stuff=np.full(len(f), "hipcloth"), part=r["part"], hem=hem, tone=r.get("tone", 1.0), bind="laid")
    made = clump(r["corners"], quads, HAIR_AIM[level])
    if made is None:
        return None
    x, f = made
    u = wave((x[:, 0] + x[:, 1]) / 24 + rng.uniform(0, 2))
    v = wave(x[:, 2] / 36 + rng.uniform(0, 2))
    return dict(x=x, faces=f, uv=in_patch("hair", u, v)[f], set=np.ones(len(f), int), stuff=np.full(len(f), "hair"), part=r["part"], tone=r.get("tone", 1.0), bind="laid")


# the bones ------------------------------------------------------------------------------------------------------------


def large_bones(g, jaw_at):
    s = [np.asarray(p, float) for p in g["spine"]]
    mix = lambda a, b, t: a + (b - a) * t  # noqa: E731
    out = [("root", None, A(0, 0, 0)), ("pelvis", "root", s[0]), ("spine_01", "pelvis", mix(s[0], s[1], .55)), ("spine_02", "spine_01", mix(s[1], s[2], .45)),
           ("spine_03", "spine_02", mix(s[2], s[3], .35)), ("neck_01", "spine_03", mix(s[3], s[4], .5)), ("head", "neck_01", s[4]), ("jaw", "head", jaw_at)]
    for low, up, sign in (("l", "L", 1), ("r", "R", -1)):
        arm, leg = np.asarray(g["arm_" + up], float), np.asarray(g["leg_" + up], float)
        out += [(f"clavicle_{low}", "spine_03", A(26 * sign, -6, 372)), (f"upperarm_{low}", f"clavicle_{low}", arm[0]), (f"lowerarm_{low}", f"upperarm_{low}", arm[1]),
                (f"hand_{low}", f"lowerarm_{low}", arm[2]), (f"thigh_{low}", "pelvis", leg[0]), (f"calf_{low}", f"thigh_{low}", leg[1]), (f"foot_{low}", f"calf_{low}", leg[2])]
    return out


def large_lines(bones):
    """Each large bone as a line from its joint to the next one, for finding which bone a corpse lies along."""
    at = {n: p for n, _, p in bones}
    tip = {"pelvis": at["spine_01"], "spine_01": at["spine_02"], "spine_02": at["spine_03"], "spine_03": at["neck_01"], "neck_01": at["head"], "head": at["head"] + A(0, -10, 60)}
    for s in "lr":
        tip |= {f"clavicle_{s}": at[f"upperarm_{s}"], f"upperarm_{s}": at[f"lowerarm_{s}"], f"lowerarm_{s}": at[f"hand_{s}"], f"hand_{s}": at[f"hand_{s}"] + unit(at[f"hand_{s}"] - at[f"lowerarm_{s}"]) * 55,
                f"thigh_{s}": at[f"calf_{s}"], f"calf_{s}": at[f"foot_{s}"], f"foot_{s}": A(*at[f"foot_{s}"][:2], 0) + A(0, -20, 0)}
    return {n: (at[n], tip[n]) for n in tip}


def to_line(p, a, b):
    d = b - a
    t = np.clip(((p - a) * d).sum(-1) / max((d * d).sum(), 1e-9), 0, 1)
    return np.linalg.norm(a + d * t[..., None] - p, axis=-1)


def allowed(name):
    side = "l" if "_L" in name else "r"
    if name.startswith("palm"):
        return (f"hand_{side}",)
    if name.startswith("foot"):
        return (f"foot_{side}",)
    if name.startswith("arm"):
        return tuple(f"{k}_{side}" for k in ("clavicle", "upperarm", "lowerarm", "hand"))
    if name.startswith("leg"):
        return tuple(f"{k}_{side}" for k in ("thigh", "calf", "foot"))
    if name.startswith(("spine", "belly", "rim")):
        return ("pelvis", "spine_01", "spine_02", "spine_03", "neck_01")
    if name.startswith("across"):
        return ("pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "clavicle_l", "clavicle_r")
    return None


def bone_name(name):
    name = name.lower().replace("-1", "_a")
    if name.startswith(("palm", "foot")) and not name.endswith("_a"):
        name = name[:-1] + "_" + name[-1]
    return "c_" + name


def lines_of(part):
    """The lines of a part's own skeleton, for distances between parts."""
    x, what = part["points"], part["what"]
    out = []
    if what in ("whole", "top"):
        out += [("pelvis", "chest"), ("chest", "neck"), ("neck", "top")]
    for s in "LR":
        if what in ("whole", "top") or what == "arm_" + s:
            out += [("sh_" + s, "el_" + s), ("el_" + s, "wr_" + s)]
        if what == "whole" or what == "leg_" + s:
            out += [("hip_" + s, "kn_" + s), ("kn_" + s, "an_" + s)]
    return [(x[I[a]], x[I[b]], a, b) for a, b in out]


def choose_bones(parts, guide, jaw_at, seen_share):
    """The large bones, one for each corpse that is seen, and as many heads and free limbs as 150 allow.

    `seen_share(i, region)` is how much of a region of part i a view from outside reaches as it stands.
    Answers the list of bones and, for each part, what it hangs on.
    """
    large = large_bones(guide, jaw_at)
    lines = large_lines(large)
    bones = [dict(name=n, parent=p, at=a.tolist(), part=None, group=0) for n, p, a in large]
    hang = {}
    corpses = [i for i, p in enumerate(parts) if p["what"] in ("whole", "top") and not p["name"].startswith("inner")]
    for i in corpses:
        p = parts[i]
        c = (p["points"][I["pelvis"]] + p["points"][I["chest"]]) / 2
        names = allowed(p["name"]) or tuple(lines)
        parent = min(names, key=lambda n: to_line(c, *lines[n]))
        bones.append(dict(name=bone_name(p["name"]), parent=parent, at=p["points"][I["pelvis"]].tolist(), part=p["name"], group=p["group"]))
        hang[i] = dict(bone=bone_name(p["name"]))
    others = {i: lines_of(p) for i, p in enumerate(parts) if not p["name"].startswith("inner")}

    def free(i, point, own=()):
        """How far a point of part i is from every other part's skeleton and from its own lines not named in `own`."""
        least = 1e9
        for j, ls in others.items():
            for a, b, na, nb in ls:
                if j == i and (na in own or nb in own):
                    continue
                least = min(least, float(to_line(point, a, b)))
        return least
    count = {"L": 0, "R": 0, "hole": 0, "veil": 0}
    wish = []
    for i, p in enumerate(parts):
        name, x = p["name"], p["points"]
        if name.startswith("inner"):
            c = x[[I["pelvis"], I["chest"]]].mean(0) if p["what"] in ("whole", "top") else x.mean(0)
            hang[i] = dict(bone=min(lines, key=lambda n: to_line(c, *lines[n])))
        elif name.startswith(("finger", "hole", "veil")):
            side = p["what"][-1]
            if name.startswith("finger"):
                giant = name[7]
                new, parent = f"finger_{giant.lower()}_{count[giant]}", f"hand_{giant.lower()}"
                count[giant] += 1
            else:
                new, parent = f"{name[:4]}_{count[name[:4]]}", "spine_02"
                count[name[:4]] += 1
            bones.append(dict(name=new, parent=parent, at=x[I["sh_" + side]].tolist(), part=name, group=p["group"]))
            hang[i] = dict(bone=new)
        elif name.startswith("hold"):
            hang[i] = dict(bone="head")
        elif i not in hang:                           # a loose limb wedged between the corpses rides on the nearest corpse
            side = p["what"][-1]
            keys = [x[I[k + side]] for k in (("sh_", "el_", "wr_") if p["what"][:3] == "arm" else ("hip_", "kn_", "an_"))]
            near = min(corpses, key=lambda j: min(float(to_line(k, a, b)) for k in keys for a, b, _, _ in others[j]))
            hang[i] = dict(bone=hang[near]["bone"])
            wish.append((.5 * seen_share(i, None) * min(free(i, keys[2], ("wr_" + side, "an_" + side)) / 25, 1), i, "limb", keys[0]))
    chest = []
    for i in corpses:
        p = parts[i]
        x = p["points"]
        front = next(b for b in bones if b["name"] == hang[i]["bone"])["parent"] in ("spine_02", "spine_03") and x[I["pelvis"]][1] < 10
        if seen_share(i, "head") > .25:
            wish.append((seen_share(i, "head") * min(free(i, x[I["top"]], ("neck", "top")) / 14, 1) + .15, i, "head", x[I["neck"]]))
        for s in "LR":
            score = seen_share(i, "arm_" + s) * min(free(i, x[I["wr_" + s]], ("el_" + s, "wr_" + s)) / 25, 1)
            if front and seen_share(i, "arm_" + s) > .3:
                chest.append((score, i, "arm_" + s, x[I["sh_" + s]]))      # rising: the corpses of the chest let go and take hold higher up
            else:
                wish.append((score, i, "arm_" + s, x[I["sh_" + s]]))
            if p["what"] == "whole":
                wish.append((.8 * seen_share(i, "leg_" + s) * min(free(i, x[I["an_" + s]], ("kn_" + s, "an_" + s)) / 25, 1), i, "leg_" + s, x[I["hip_" + s]]))
    chest.sort(key=lambda w: -w[0])
    wish.sort(key=lambda w: -w[0])
    for score, i, what, at in chest[:10] + wish:
        if len(bones) >= BONES_AT_MOST or score < .12:
            continue
        p = parts[i]
        if what == "limb":
            new = "limb_" + p["name"].split("_")[-1]
            bones.append(dict(name=new, parent=hang[i]["bone"], at=np.asarray(at).tolist(), part=p["name"], group=p["group"]))
            hang[i] = dict(bone=new)
        else:
            new = f"{hang[i]['bone']}_{what.lower()}"
            bones.append(dict(name=new, parent=hang[i]["bone"], at=np.asarray(at).tolist(), part=p["name"], group=p["group"]))
            hang[i][what] = new
    return bones, hang


def region_weight(w52, what):
    """How much of each corner belongs to a corpse's head or to one of its limbs."""
    if what == "head":
        return w52[:, NAMES.index("head")] + w52[:, NAMES.index("jaw")] + .5 * w52[:, NAMES.index("neck")]
    return w52[:, limb_names(what)].sum(1)


def four(pairs, count):
    """[(bone index, weights for every corner)] -> the four strongest for each corner, summing to one."""
    idx = np.array([b for b, _ in pairs])
    w = np.stack([np.broadcast_to(v, (count,)) for _, v in pairs], 1)
    order = np.argsort(-w, 1)[:, :4]
    bone, weight = idx[order], np.take_along_axis(w, order, 1)
    if bone.shape[1] < 4:
        bone = np.concatenate([bone, np.zeros((count, 4 - bone.shape[1]), int)], 1)
        weight = np.concatenate([weight, np.zeros((count, 4 - weight.shape[1]))], 1)
    weight = weight / np.maximum(weight.sum(1, keepdims=True), 1e-9)
    return bone, weight


def chain_weights(points, chain, at, blend=22.0):
    """Corners of the dark filling between the large bones of one limb: each bone's share changes over `blend` cm at a joint."""
    joints = [np.asarray(at[n]) for n in chain]
    out = np.zeros((len(points), len(chain)))
    for k, p in enumerate(points):
        best = None
        for j in range(len(chain)):
            a = joints[j]
            b = joints[j + 1] if j + 1 < len(chain) else a + (a - joints[j - 1])
            d = b - a
            t = np.clip((p - a) @ d / (d @ d), 0, 1)
            far = np.linalg.norm(a + d * t - p)
            if best is None or far < best[0]:
                best = (far, j, t * np.linalg.norm(d), np.linalg.norm(d))
        _, j, along, long = best
        out[k, j] = 1
        if along < blend and j > 0:
            share = .5 * (1 - along / blend)
            out[k, j], out[k, j - 1] = 1 - share, share
        elif long - along < blend and j + 1 < len(chain):
            share = .5 * (1 - (long - along) / blend)
            out[k, j], out[k, j + 1] = 1 - share, share
    return out


# poses ----------------------------------------------------------------------------------------------------------------


def arc(a, b):
    """The shortest turn that takes the direction a to b."""
    a, b = unit(np.asarray(a, float)), unit(np.asarray(b, float))
    v, c = np.cross(a, b), float(a @ b)
    if c < -.9999:
        return -np.eye(3) + 2 * np.outer(unit(np.cross(a, (1, 0, 0))), unit(np.cross(a, (1, 0, 0))))
    k = np.array(((0, -v[2], v[1]), (v[2], 0, -v[0]), (-v[1], v[0], 0)))
    return np.eye(3) + k + k @ k / (1 + c)


def about(axis, degrees):
    x, y, z = unit(np.asarray(axis, float))
    c, s = np.cos(np.radians(degrees)), np.sin(np.radians(degrees))
    return np.array(((c + x * x * (1 - c), x * y * (1 - c) - z * s, x * z * (1 - c) + y * s), (y * x * (1 - c) + z * s, c + y * y * (1 - c), y * z * (1 - c) - x * s),
                     (z * x * (1 - c) - y * s, z * y * (1 - c) + x * s, c + z * z * (1 - c))))


def placed(bones, turns=None, move=None, reach=None):
    """Where every bone is in a pose: name -> (turn, place). `turns` are turns in the world for large bones; a bone
    without one keeps its parent's. `reach` names for a bone the point its next joint shall lie at: it turns toward it."""
    turns, reach = turns or {}, reach or {}
    at = {b["name"]: np.asarray(b["at"], float) for b in bones}
    tips = {n: t for n, (_, t) in large_lines([(b["name"], b["parent"], at[b["name"]]) for b in bones if b["part"] is None]).items()}
    out = {}
    for b in bones:
        n, p = b["name"], b["parent"]
        if p is None:
            out[n] = (np.eye(3), at[n].copy())
            continue
        turn, where = out[p]
        here = where + turn @ (at[n] - at[p])
        if n == "pelvis" and move is not None:
            here = here + np.asarray(move, float)
        if n in reach:
            turn = arc(tips[n] - at[n], np.asarray(reach[n], float) - here)
        out[n] = (turns.get(n, turn), here)
    return out


def moved(x, bone, weight, bones, pose):
    at = np.array([b["at"] for b in bones], float)
    turn = np.array([pose[b["name"]][0] for b in bones])
    where = np.array([pose[b["name"]][1] for b in bones])
    out = np.zeros_like(x)
    for k in range(4):
        b = bone[:, k]
        out += weight[:, k, None] * (np.einsum("nij,nj->ni", turn[b], x - at[b]) + where[b])
    return out


def poses(bones, guide_creep, guide_stand):
    """The poses in which the body is looked at from outside before anything is cut away, and for the two pictures."""
    at = {b["name"]: np.asarray(b["at"], float) for b in bones}
    s, c = [np.asarray(p, float) for p in guide_stand["spine"]], [np.asarray(p, float) for p in guide_creep["spine"]]
    mix = lambda a, b, t: a + (b - a) * t  # noqa: E731
    reach = {"pelvis": mix(c[0], c[1], .55), "spine_01": mix(c[1], c[2], .45), "spine_02": mix(c[2], c[3], .35), "spine_03": mix(c[3], c[4], .5), "neck_01": c[4]}
    for low, up in (("l", "L"), ("r", "R")):
        arm, leg = np.asarray(guide_creep["arm_" + up], float), np.asarray(guide_creep["leg_" + up], float)
        reach |= {f"clavicle_{low}": arm[0], f"upperarm_{low}": arm[1], f"lowerarm_{low}": arm[2], f"thigh_{low}": leg[1], f"calf_{low}": leg[2]}
    creep = placed(bones, {"head": np.eye(3)}, c[0] - s[0], reach)
    fwd = lambda d: about((1, 0, 0), d)  # noqa: E731
    bent = placed(bones, {"spine_01": fwd(18), "spine_02": fwd(36), "spine_03": fwd(54), "neck_01": fwd(44), "head": fwd(30), "clavicle_l": fwd(58), "clavicle_r": fwd(58),
                          "lowerarm_l": fwd(80), "lowerarm_r": fwd(80), "thigh_l": np.eye(3), "thigh_r": np.eye(3)})
    lie = placed(bones, {"pelvis": fwd(85), "upperarm_l": fwd(85) @ about((0, 1, 0), -40), "upperarm_r": fwd(85) @ about((0, 1, 0), 40)}, (0, 0, -95))
    rear = placed(bones, {"pelvis": fwd(-12), "spine_01": fwd(-22), "spine_02": fwd(-30), "spine_03": fwd(-36), "thigh_l": np.eye(3), "thigh_r": np.eye(3),
                          "upperarm_l": fwd(-36) @ about((0, 1, 0), -70), "upperarm_r": fwd(-36) @ about((0, 1, 0), 70)})
    out = {"stand": placed(bones), "creep": creep, "bent": bent, "lie": lie, "rear": rear}
    for low, sign in (("r", -1), ("l", 1)):
        up = arc(at[f"lowerarm_{low}"] - at[f"upperarm_{low}"], (.5 * sign, -.15, .85))
        fore = arc(at[f"hand_{low}"] - at[f"lowerarm_{low}"], (.12 * sign, -.38, .92))
        out["arm_" + low] = placed(bones, {f"clavicle_{low}": about((0, 1, 0), -22 * sign), f"upperarm_{low}": up, f"lowerarm_{low}": fore, "spine_03": about((0, 1, 0), -6 * sign),
                                           "neck_01": np.eye(3)})
    return out


# what a view from outside reaches -------------------------------------------------------------------------------------


def sphere(count):
    k = np.arange(count) + .5
    z = 1 - 2 * k / count
    a = k * np.pi * (3 - np.sqrt(5))
    return np.stack([np.sqrt(1 - z * z) * np.cos(a), np.sqrt(1 - z * z) * np.sin(a), z], 1)


#: The fight's camera looks down at sixty degrees from 12 m; a body at the far edge of the screen is seen from about
#: twenty degrees above the floor, one at the near edge from almost straight above. Nothing is ever seen from below that.
WAYS = np.array([w for w in sphere(84) if w[2] >= .3])


def reached(x, faces, todo, need):
    """For the triangles `todo`: does a ray from it leave the body (and miss the floor) at least `need` times?"""
    return open_share(x, faces, todo, stop=need) > 0


def open_share(x, faces, todo, stop=None, turned=False):
    """For the triangles `todo`: the share of the rays from three places on it, along every way a camera can look
    at its front, that leave the body and miss the floor. With `stop` it only answers whether that many rays leave."""
    tree = BVHTree.FromPolygons(x.tolist() + [(-4000, -4000, -.5), (4000, -4000, -.5), (4000, 4000, -.5), (-4000, 4000, -.5)], faces.tolist() + [(len(x), len(x) + 1, len(x) + 2, len(x) + 3)])
    a, b, c = (x[faces[todo, k]] for k in range(3))
    n = np.cross(b - a, c - a)
    size = np.linalg.norm(n, axis=1)
    n = n / np.maximum(size, 1e-9)[:, None] * (-1 if turned else 1)      # `turned`: looked at from its other side
    m = (a + b + c) / 3
    starts = (np.stack([m + .55 * (a - m), m + .55 * (b - m), m + .55 * (c - m)], 1) + n[:, None] * .3).tolist()
    front = (n @ WAYS.T) > .15
    ways = [tuple(w) for w in WAYS.tolist()]
    cast, out = tree.ray_cast, np.zeros(len(todo))
    for j in range(len(todo)):
        own = [ways[k] for k in np.flatnonzero(front[j])]
        if size[j] < 1e-6 or not own:
            continue
        got, want = 0, stop[j] if stop is not None else 10 ** 9
        for start in starts[j]:
            for way in own:
                if cast(start, way, 2500.0)[0] is None:
                    got += 1
                    if got >= want:
                        break
            if got >= want:
                break
        out[j] = 1.0 if stop is not None and got >= want else 0.0 if stop is not None else got / (3 * len(WAYS))
    return out


# the whole ------------------------------------------------------------------------------------------------------------


def filling(q, level):
    """The dark inside: the fine model's core, wider, closed at its ends, and the bowl at the bottom of the hole."""
    rings, sides = (9, 7, 5)[level], (8, 6, 5)[level]
    pieces = []
    for (line, r), limb in zip(q["core"], ("arm_l", "arm_r", "leg_l", "leg_r", "spine"), strict=True):
        t = np.linspace(0, len(line) - 1, rings)
        line = np.stack([np.interp(t, np.arange(len(line)), line[:, j]) for j in range(3)], 1)
        r = np.interp(t, np.arange(len(r)), r)
        wide, deep = FILL[limb[:3] if limb != "spine" else "spine"]
        go = np.gradient(line, axis=0)
        go /= np.linalg.norm(go, axis=1, keepdims=True)
        u = np.cross(go, (0.0, 1.0, 0.1))
        u /= np.linalg.norm(u, axis=1, keepdims=True)
        v = np.cross(go, u)
        a = np.linspace(0, 2 * np.pi, sides + 1)[:-1]
        x = line[:, None] + (u[:, None] * np.cos(a)[None, :, None] * wide + v[:, None] * np.sin(a)[None, :, None] * deep) * r[:, None, None]
        x = np.concatenate([x.reshape(-1, 3), line[:1] - go[:1] * r[0], line[-1:] + go[-1:] * r[-1]])
        f = [(i * sides + j, i * sides + (j + 1) % sides, i * sides + sides + (j + 1) % sides) for i in range(rings - 1) for j in range(sides)]
        f += [(i * sides + j, i * sides + sides + (j + 1) % sides, i * sides + sides + j) for i in range(rings - 1) for j in range(sides)]
        f += [((j + 1) % sides, j, rings * sides) for j in range(sides)] + [((rings - 1) * sides + j, (rings - 1) * sides + (j + 1) % sides, rings * sides + 1) for j in range(sides)]
        f = np.array(f)
        a_, b_, c_ = (x[f[:, j]] for j in range(3))
        if (np.cross(b_ - a_, c_ - a_) * (a_ - line.mean(0))).sum() < 0:
            f = f[:, ::-1]
        pieces.append(dict(x=x, faces=f, bind="chain", chain=limb))
    g = q["guide"]
    w, e = unit(np.asarray(g["hole_way"], float)), A(1, 0, 0)
    up = np.cross(e, w)
    n, m = (20, 14, 10)[level], (4, 3, 2)[level]
    u, v = np.meshgrid(np.linspace(0, 2 * np.pi, n + 1)[:-1], np.linspace(0, np.pi / 2, m + 1))
    bowl = np.asarray(g["hole"], float) - w * 64 + (e * 50 * (np.cos(u) * np.cos(v))[..., None] + up * 41 * (np.sin(u) * np.cos(v))[..., None] - w * 20 * np.sin(v)[..., None])
    f = [(i * n + j, i * n + (j + 1) % n, i * n + n + (j + 1) % n) for i in range(m) for j in range(n)] + [(i * n + j, i * n + n + (j + 1) % n, i * n + n + j) for i in range(m) for j in range(n)]
    f = np.array(f)
    x = bowl.reshape(-1, 3)
    a_, b_, c_ = (x[f[:, j]] for j in range(3))
    if (np.cross(b_ - a_, c_ - a_) * w).sum() < 0:      # it is looked into from the front
        f = f[:, ::-1]
    pieces.append(dict(x=x, faces=f, bind="rigid", bone="spine_02"))
    for p in pieces:
        t = len(p["faces"])
        p |= dict(uv=np.broadcast_to(in_patch("dark", .5, .5), (t, 3, 2)).copy(), set=np.ones(t, int), stuff=np.full(t, "dark"), part=-1)
    return pieces


def build(folder, level):
    q = pickle.load(open(f"{FINE}/stand_parts.pickle", "rb"))
    kinds = pickle.load(open(f"{folder}/kinds.pickle", "rb"))
    dead = pickle.load(open(f"{FINE}/five.pickle", "rb"))
    head = pickle.load(open(f"{folder}/head_low.pickle", "rb"))
    parts = q["parts"]
    rng = np.random.default_rng(11)
    pieces = [low_part(i, p, level, kinds, dead) for i, p in enumerate(parts)]
    for r in q["laid"]:
        made = low_laid(r, level, rng)
        if made is not None:
            pieces.append(made)
    h = head["levels"][level]
    pieces.append(dict(x=h["x"], faces=h["faces"], uv=h["uv"], set=np.full(len(h["faces"]), 2), stuff=h["stuff"], part=-2, bind="head", jaw=h["jaw"]))
    pieces += filling(q, level)
    # one body
    start = np.cumsum([0] + [len(p["x"]) for p in pieces])
    x = np.concatenate([p["x"] for p in pieces])
    faces = np.concatenate([p["faces"] + s for p, s in zip(pieces, start, strict=False)])
    of_piece = np.concatenate([np.full(len(p["faces"]), k) for k, p in enumerate(pieces)])
    corner_piece = np.concatenate([np.full(len(p["x"]), k) for k, p in enumerate(pieces)])
    part = np.concatenate([np.full(len(p["faces"]), p["part"]) for p in pieces])
    stuff = np.concatenate([p["stuff"].astype("U8") for p in pieces])
    uv = np.concatenate([p["uv"] for p in pieces])
    sets = np.concatenate([p["set"] for p in pieces])
    inner = np.array([0 <= i < len(parts) and parts[i]["name"].startswith("inner") for i in part])
    every = np.arange(len(faces))
    sheet = np.flatnonzero(np.isin(stuff, SHEETS))      # cloth, ribbons of hair and torn skin have two sides and the material draws both

    def open_now(x_):
        out = open_share(x_, faces, every)
        out[sheet] = np.maximum(out[sheet], open_share(x_, faces, sheet, turned=True))
        return out
    open_ = open_now(x)
    seen = open_ > .04
    print("LIGHT level", level, "triangles before the cut", len(faces), "reached as it stands", int(seen.sum()), flush=True)
    a, b, c = (x[faces[:, k]] for k in range(3))
    area = np.linalg.norm(np.cross(b - a, c - a), axis=1)
    # bones
    body_of = {p["part"]: k for k, p in enumerate(pieces) if p["bind"] == "part"}
    if level == 0:
        def share(i, region):
            """How much of a part, or of its head or one limb, a view from outside reaches as it stands (by area)."""
            k = body_of[i]
            rows = of_piece == k
            mine = np.ones(int(rows.sum()), bool)
            if region is not None:
                mine = region_weight(pieces[k]["w52"], region)[pieces[k]["faces"]].mean(1) > .5
            return float((area[rows] * seen[rows])[mine].sum() / max(area[rows][mine].sum(), 1e-9))
        bones, hang = choose_bones(parts, q["guide"], head["jaw_at"], share)
        sockets = sockets_of(q, parts, bones, hang, x, faces)
        json.dump(dict(bones=bones, hang={str(k): v for k, v in hang.items()}, sockets=sockets), open(f"{folder}/bones.json", "w"), indent=1)
    else:
        saved = json.load(open(f"{folder}/bones.json"))
        bones, hang = saved["bones"], {int(k): v for k, v in saved["hang"].items()}
    index = {b["name"]: k for k, b in enumerate(bones)}
    at = {b["name"]: np.asarray(b["at"], float) for b in bones}
    chains = {f"arm_{s}": [f"clavicle_{s}", f"upperarm_{s}", f"lowerarm_{s}", f"hand_{s}"] for s in "lr"} | {f"leg_{s}": ["pelvis", f"thigh_{s}", f"calf_{s}", f"foot_{s}"] for s in "lr"}
    chains["spine"] = ["pelvis", "spine_01", "spine_02", "spine_03", "neck_01"]
    bone, weight = np.zeros((len(x), 4), int), np.zeros((len(x), 4))

    def part_weights(k):
        p = pieces[k]
        h_ = hang[p["part"]]
        pairs, rest = [], np.ones(len(p["x"]))
        for what, name in h_.items():
            if what != "bone":
                w = np.minimum(region_weight(p["w52"], what), rest)
                pairs.append((index[name], w))
                rest = rest - w
        return four([(index[h_["bone"]], rest), *pairs], len(p["x"]))
    for k, p in enumerate(pieces):
        rows = slice(start[k], start[k + 1])
        if p["bind"] == "part":
            bone[rows], weight[rows] = part_weights(k)
        elif p["bind"] == "laid":                        # cloth and hair go with the nearest corner of their corpse
            j = body_of[p["part"]]
            near = lk.on_fine(p["x"], pieces[j]["x"], np.arange(len(pieces[j]["x"])))
            b_, w_ = part_weights(j)
            bone[rows], weight[rows] = b_[near], w_[near]
        elif p["bind"] == "head":
            bone[rows], weight[rows] = four([(index["head"], 1 - p["jaw"]), (index["jaw"], p["jaw"])], len(p["x"]))
        elif p["bind"] == "rigid":
            bone[rows], weight[rows] = four([(index[p["bone"]], np.ones(len(p["x"])))], len(p["x"]))
        else:
            chain = chains[p["chain"]]
            w = chain_weights(p["x"], chain, at)
            bone[rows], weight[rows] = four([(index[n], w[:, j]) for j, n in enumerate(chain)], len(p["x"]))
    # what is reached in the other poses as well
    guide_creep = pickle.load(open(f"{FINE}/creep_parts.pickle", "rb"))["guide"]
    all_poses = poses(bones, guide_creep, q["guide"])
    for name, pose in all_poses.items():
        if name != "stand":
            open_ = np.maximum(open_, open_now(moved(x, bone, weight, bones, pose)))
            print("LIGHT level", level, "after", name, int((open_ > 0).sum()), flush=True)
    np.savez_compressed(f"{folder}/open_{level}.npz", open=open_, stuff=stuff, part=part, inner=inner)
    # The triangles that are most open to a camera are kept until the level is full. The head (cut in its own script)
    # and the filling always stay; a corpse of the inside counts for less, because it is only seen through gaps.
    fixed = np.isin(stuff, ("dark", "head", "headhair"))
    worth = np.where(inner, open_ * INSIDE, open_)
    worth[fixed] = 2.0
    # A ribbon of hair made with a front and a back has each triangle twice; the material draws both sides, so one is
    # enough, and Blender and Unreal both throw the second away, which would shift everything counted by triangle.
    _, first = np.unique(np.sort(faces, 1), axis=0, return_index=True)
    twice = np.ones(len(faces), bool)
    twice[first] = False
    worth[twice] = 0
    order = np.argsort(-worth, kind="stable")
    keep = np.zeros(len(faces), bool)
    keep[order[:AT_MOST[level]]] = True
    keep &= worth > 0
    least = worth[keep].min()
    print("LIGHT level", level, "kept", int(keep.sum()), "the least open triangle kept has", round(float(least), 4), "by stuff", {str(s_): int((keep & (stuff == s_)).sum()) for s_ in np.unique(stuff)}, flush=True)
    # tints
    tint = np.ones((len(x), 3)) / SIX
    for k, p in enumerate(pieces):
        rows = slice(start[k], start[k + 1])
        i = p["part"]
        if p["bind"] == "part":
            fine = parts[i]
            r1, r2 = np.random.default_rng(700 + i), np.random.default_rng(900 + i)
            skin = r1.uniform(.88, 1.10) * (1 + r1.uniform(-.04, .04, 3)) * LIGHTER * fine["dark"]
            cloth = r2.uniform(.88, 1.12) * fine["dark"]
            kind = np.full(len(p["x"]), "body", "U8")
            kind[p["faces"].ravel()] = np.repeat(p["stuff"], 3)
            high = np.interp(p["x"][:, 2], (190, 330), (1.08, 2.3))
            t = skin[None] * high[:, None]
            t[kind == "flesh"] = skin
            t[np.isin(kind, ("cloth", "rope"))] = cloth
            t[kind == "hair"] = 1.0
            tint[rows] = t / SIX
        elif p["bind"] == "laid":
            kind = parts[i]["kind"]
            if p["stuff"][0] == "hipcloth":
                gain = np.random.default_rng(900 + i).uniform(.88, 1.12) * p["tone"]
                base = np.asarray(LINEN[kind]) / LINEN_MEAN * gain
                tint[rows] = base[None] * (1 - p["hem"][:, None] * (1 - DIRT / (LINEN_MEAN * HIP))) / SIX
            else:
                tint[rows] = np.asarray(HAIR[kind]) * p["tone"] / HAIR_BAKED / SIX
    tint = np.clip(tint, 0, 1)
    lit, glow = marks(folder, level, q, parts, pieces, corner_piece, x, faces, keep)
    # each corner looks the way it did on its whole body, so that a cut leaves no bright or dark rim
    a, b, c = (x[faces[:, k]] for k in range(3))
    across = np.cross(b - a, c - a)
    normal = np.zeros_like(x)
    for k in range(3):
        np.add.at(normal, faces[:, k], across)
    normal /= np.maximum(np.linalg.norm(normal, axis=1, keepdims=True), 1e-9)
    use, back = np.unique(faces[keep], return_inverse=True)
    out = dict(corners=x[use], faces=back.reshape(-1, 3), uv=uv[keep], set=sets[keep], tint=tint[use], bone=bone[use], weight=weight[use], part=part[keep], stuff=stuff[keep],
               piece=corner_piece[use], normal=normal[use], lit=lit[keep], glow=glow[use])
    np.savez_compressed(f"{folder}/body_{level}.npz", **out)
    used = np.unique(bone[use][weight[use] > 0])
    print("LIGHT level", level, "TRIANGLES", len(out["faces"]), "corners", len(use), "bones", len(bones), "of them carrying skin", len(used), "by set", np.bincount(out["set"]).tolist(), flush=True)
    return out


def face_of(fine):
    """Of a corpse: the tip of its nose, the way its face looks, what is up for it, and how large it is against the base body."""
    neck, top, nose = (np.asarray(fine["points"][I[k]], float) for k in ("neck", "top", "face"))
    way = unit(nose - (neck + top) / 2)
    up = unit((top - neck) - way * ((top - neck) @ way))
    return nose, way, up, float(np.linalg.norm(top - neck) / np.linalg.norm(man.REST[I["top"]] - man.REST[I["neck"]]))


def marks(folder, level, q, parts, pieces, corner_piece, x, faces, keep):
    """What the one material needs to light parts of the body from within (deaths_boss_names.md, 2027-01-01).

    `lit`, for each triangle corner (a second unfolding): u says which of the FACES_LIT faces at the front it belongs to
    (0.1, 0.3, 0.5, 0.7, 0.9 for the first to the fifth, 0 for none), v how strongly that corner glows (eyes and mouth).
    A face is lit when v > 0 and 5 u < FacesLit. u is the same on a whole corpse, so nothing runs between two faces.
    `glow`, for each corner: the eyes of the giant's own head and the wall of the hole in its chest, for `Glow`.
    The five faces are chosen at level 0 and kept in `faces.json`: they lie at the giant's front and look to the front, enough
    of each is kept (so a camera sees it), they lie at least FACES_APART cm from each other, and their order runs from the hole in the chest outward.
    """
    hole = np.asarray(q["guide"]["hole"], float)
    face_piece = corner_piece[faces[:, 0]]

    def glowing(i):
        """The kept triangles of a corpse and how strongly each of their corners glows: near its eyes and its mouth."""
        k = next(k for k, p in enumerate(pieces) if p["bind"] == "part" and p["part"] == i)
        rows = np.flatnonzero((face_piece == k) & keep)
        nose, way, up, size = face_of(parts[i])
        side = np.cross(up, way)
        spots = [nose + (up * 4 - way * 2.5 + side * 3.1 * e) * size for e in (-1, 1)] + [nose + (-up * 3.5 - way * 1.5) * size]
        corners = x[faces[rows]]                                                            # rows x 3 x 3
        far = np.min([np.linalg.norm(corners - spot, axis=2) for spot in spots], axis=0)
        return rows, np.clip(1 - far / (FACE_REACH * size), 0, 1), np.linalg.norm(corners - nose, axis=2)
    heads = [i for i, p in enumerate(parts) if p["what"] in ("whole", "top") and p["name"].split("_")[0] not in ("inner", "filler", "hold", "hole", "veil", "finger")]
    if level == 0:
        found = []
        for i in heads:
            nose, way, _, _ = face_of(parts[i])
            whole = int((glowing(i)[1] > 0).sum())                              # what is kept of a face is what a camera sees of it
            if parts[i]["name"] != TORN_OUT and nose[1] < -FACE_FRONT and -way[1] > .5 and whole >= FACE_WHOLE:     # the thrown corpse keeps its face dark
                found.append((float(np.linalg.norm(nose - hole)), i, nose))
        chosen = []
        for _, i, nose in sorted(found, key=lambda f: f[0]):
            if all(np.linalg.norm(nose - n) >= FACES_APART for _, n in chosen) and len(chosen) < FACES_LIT:
                chosen.append((i, nose))
        json.dump(dict(faces=[dict(part=i, name=parts[i]["name"], nose=np.round(n, 1).tolist(), from_the_hole=round(float(np.linalg.norm(n - hole)), 1)) for i, n in chosen],
                       looked_at=len(heads), to_the_front_and_seen=len(found)), open(f"{folder}/faces.json", "w"), indent=1)
    chosen = [f["part"] for f in json.load(open(f"{folder}/faces.json"))["faces"]]
    lit = np.zeros((len(faces), 3, 2))
    for order, i in enumerate(chosen):
        rows, strong, near = glowing(i)
        nose = face_of(parts[i])[0]
        if len(rows) and strong.max() < .7:                                                 # a body of few triangles: its nearest corner stands for the face
            strong = np.maximum(strong, np.where(near <= near.min() + 1e-6, .7, 0))
        lit[rows, :, 0] = (order + .5) / FACES_LIT
        lit[rows, :, 1] = strong
        print("LIGHT level", level, "face", order + 1, "of the corpse", parts[i]["name"], "at", np.round(nose).astype(int).tolist(), "corners that glow", int((strong > 0).sum()), flush=True)
    glow = np.zeros(len(x))
    own = place.world(np.load(f"{FINE}/head/head.npz")["eyes"])
    head = np.isin(corner_piece, [k for k, p in enumerate(pieces) if p["bind"] == "head"])
    for eye in own:
        glow = np.maximum(glow, np.where(head, np.clip((EYE_REACH - np.linalg.norm(x - eye, axis=1)) / (EYE_REACH / 2), 0, 1), 0))
    deep = hole - unit(np.asarray(q["guide"]["hole_way"], float)) * 50
    glow = np.maximum(glow, np.clip(1 - np.linalg.norm(x - deep, axis=1) / HOLE_REACH, 0, 1) ** 2 * ~head)
    return lit, glow


def sockets_of(q, parts, bones, hang, x, faces):
    """Named places on the bones: ten bells on the outside, the light in the chest and in the eyes, the torn-out corpse."""
    g = q["guide"]
    w = unit(np.asarray(g["hole_way"], float))
    own = np.load(f"{FINE}/head/head.npz")["eyes"]
    eyes = place.world(own) + place.TURN @ A(0, -3, -2)
    left = int(eyes[:, 0].argmax())
    out = [dict(name="chest_light", bone="spine_02", at=(np.asarray(g["hole"], float) - w * 50).tolist()), dict(name="eye_l", bone="head", at=eyes[left].tolist()),
           dict(name="eye_r", bone="head", at=eyes[1 - left].tolist())]
    torn = next(i for i, p in enumerate(parts) if p["name"] == TORN_OUT)       # the corpse along the right shoulder, in the smallest form as well
    out.append(dict(name="torn_out", bone=next(b for b in bones if b["name"] == hang[torn]["bone"])["parent"], at=parts[torn]["points"][I["pelvis"]].tolist(), corpse=hang[torn]["bone"]))
    at = {b["name"]: np.asarray(b["at"], float) for b in bones}
    tree = BVHTree.FromPolygons(x.tolist(), faces.tolist())
    spots = [("lowerarm_l", .6, (1, -.5, -.3)), ("lowerarm_r", .6, (-1, -.5, -.3)), ("upperarm_l", .35, (1, -.3, -.5)), ("upperarm_r", .35, (-1, -.3, -.5)), ("spine_01", .3, (.8, -1, -.2)),
             ("spine_01", .3, (-.8, -1, -.2)), ("thigh_l", .3, (1, -.6, 0)), ("thigh_r", .3, (-1, -.6, 0)), ("spine_03", .2, (.7, 1, -.1)), ("spine_03", .2, (-.7, 1, -.1))]
    lines = large_lines([(b["name"], b["parent"], at[b["name"]]) for b in bones if b["part"] is None])
    for k, (name, t, way) in enumerate(spots):
        a, b = lines[name]
        middle, way = a + (b - a) * t, unit(np.asarray(way, float))
        hit = tree.ray_cast((middle + way * 400).tolist(), (-way).tolist(), 400.0)[0]
        out.append(dict(name=f"bell_{k}", bone=name, at=(np.asarray(hit) + way * 3 if hit is not None else middle + way * 60).tolist()))
    return out


def main():
    folder, *levels = sys.argv[sys.argv.index("--") + 1:]
    for level in levels:
        build(folder, int(level))


if __name__ == "__main__":
    main()
