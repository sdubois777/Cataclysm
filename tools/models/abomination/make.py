"""python make.py <stand|creep>   every corpse, loose part and inner body of the giant as corners: <name>_parts.pickle"""
import sys, pickle; sys.dont_write_bytecode = True; import numpy as np, man as m, giant as g, five; from man import I, REST, unit
from relax import CAP, place
A = lambda *q: np.array(q, float)
DEAD = pickle.load(open("C:/od1_shots/boss/five.pickle", "rb")); KINDS = five.KINDS; HOLD = {k: d["weights"].argmax(1) for k, d in DEAD.items()}


def cap(faces, corners):
    """Closes the torn end of a loose piece: a fan over each open rim of the skin, sunk a little, with the end of a bone in it."""
    e = np.concatenate([faces[:, [i, (i + 1) % faces.shape[1]]] for i in range(faces.shape[1])]); e = e[e[:, 0] != e[:, 1]]; key = e[:, 0] * 10**6 + e[:, 1]; back = e[:, 1] * 10**6 + e[:, 0]; rim = e[~np.isin(key, back)]; go = {int(a): int(b) for a, b in rim}; P, Q = [], []; n = len(corners); middle = corners[np.unique(faces)].mean(0)
    while go:
        a = next(iter(go)); loop = [a]
        while loop[-1] in go: loop.append(go.pop(loop[-1]))
        loop = loop[:-1]
        if len(loop) < 14: continue
        for _ in range(5): corners[loop] += .5 * ((np.roll(corners[loop], 1, 0) + np.roll(corners[loop], -1, 0)) / 2 - corners[loop])
        c = corners[loop].mean(0); into = unit(middle - c); r = np.linalg.norm(corners[loop] - c, axis=1).mean(); base = n + len(P); half_ = c + (corners[loop] - c) * .55 + into * r * .20; knob = c + (corners[loop] - c) * .24 + into * r * .12; tip = c + (corners[loop] - c) * .20 - into * r * .5; k = len(loop); P += [*half_, *knob, *tip, c - into * r * .55]; rings = [np.array(loop)] + [base + k * i + np.arange(k) for i in range(3)]
        for u, v in zip(rings, rings[1:], strict=False): Q += [(u[(j + 1) % k], u[j], v[j], v[(j + 1) % k]) for j in range(k)]
        t = rings[-1]; Q += [(t[(j + 1) % k], t[j], base + 3 * k, base + 3 * k) for j in range(k)]
    return np.array(P).reshape(-1, 3), np.array(Q, int).reshape(-1, 4)


def whole(row, x, hands=None, what="whole", jaw=10, curl=None):
    z = row["size"]; kind = row["kind"]; d = DEAD[kind]; G, at = m.bones(x / z, hands, jaw, curl); p = five.posed(d, G, at) * z; f = d["faces"]; f = np.c_[f, f[:, 2]] if f.shape[1] == 3 else f; ok = ~np.isin(d["stuff"], ("linen", "cords"))                          # his old thin cloth goes: drape.py gives everybody a heavy one
    if what != "whole":
        if what == "top": have = np.array([n not in m.BELONGS["legs"] and n != "pelvis" for n in m.NAMES])
        elif what == "head": have = np.array([n in m.BELONGS["head"] for n in m.NAMES])
        else: q = [k[:-2] if k.endswith("_L") else k for k in m.BELONGS[what[:3] + "_L"]]; have = np.array([n.endswith(what[-2:]) and n[:-2].rstrip("_123") in q for n in m.NAMES])
        ok &= have[HOLD[kind]][f].all(1) & ~(np.isin(d["stuff"], ("rope", "guts", "linen", "cloth") if what[:3] == "leg" else ("rope", "guts", "linen")) & (what[:3] in ("arm", "leg", "hea")))
    f, stuff = f[ok], d["stuff"][ok]; c = d["colour"] if d["colour"] is not None else None; rest = d.get("rest", d["corners"]); n = len(p)
    if what != "whole":
        P, Q = cap(f[stuff == "body"], p)
        if len(Q): p = np.concatenate([p, P]); f = np.concatenate([f, Q]); stuff = np.concatenate([stuff, np.full(len(Q), "flesh", stuff.dtype)]); rest = np.concatenate([rest, P])
    return dict(name=row["name"], what=what, kind=kind, tint=KINDS.index(kind), corners=p, faces=f, stuff=stuff, tone=c, rest=rest, own=n, dark=row.get("dark", 1.0), group=row.get("group", 0), points=x, size=z, turn=G["pelvis"], uv=d["uv"][ok] if "uv" in d else None)


def arm(root, way, bow, reach=48., side="L", palm=None, curl=1.0, size=1.0, mid=None):
    """A loose arm from its torn shoulder at `root` along `way`; the elbow stands out to `bow`."""
    way = unit(way); bow = unit(bow - way * (bow @ way)); np.cross(-way, bow) ; R = np.stack((-np.cross(bow, -way) * -1, bow, -way), 1); R[:, 0] = np.cross(R[:, 1], R[:, 2]); k = I["sh_" + side]; x = (REST - REST[k]) @ R.T; x[I["el_" + side]] = way * 24 + bow * 8; x[I["wr_" + side]] = way * reach; hand = {side: (way * .8 - bow * .5, palm)} if palm is not None else None; return x * size + root, hand, {side: curl}


def leg(root, way, bow, side="L", size=1.0):
    way = unit(way); bow = unit(bow - way * (bow @ way)); R = np.stack((np.cross(-bow, -way), -bow, -way), 1); k = I["hip_" + side]; x = (REST - REST[k]) @ R.T; x[I["kn_" + side]] = way * 40 + bow * 8; x[I["an_" + side]] = way * 74; x[I["toe_" + side]] = way * 80 + bow * 8; return x * size + root


def build(what):
    q = pickle.load(open(f"{what}.pickle", "rb")); G = {"stand": g.STAND, "creep": g.CREEP}[what]; rng = np.random.default_rng(6); out = []; X = q["X"]; loose = [0]
    def part(name, cutout, x, hands=None, curl=None, kind=None, tint=None, size=1.0, dark=1.0): i = loose[0]; loose[0] += 1; out.append(whole(dict(name=f"{name}_{i}", size=size, kind=kind or KINDS[(i * 2 + i // 5) % 5], dark=dark), x, hands, cutout, 10, curl))
    for i, r in enumerate(q["rows"]):
        hands = {s: q["hands"][i, s] for s in "LR" if (i, s) in q["hands"]}; curl = {s: 1.7 if (i, s) in q["grip"] else .8 for s in "LR"}; out.append(whole(r, X[i], hands, r["what"], 30 if r["name"][:4] == "knot" else (26, 12, 20)[i % 3], curl))
    cam = unit(A(0, -.62, .78))
    for s, k in (("L", 1), ("R", -1)):                          # each hand of the giant: seven human arms, spread like fingers
        root, go, e, back = g.palm(G, s); inner = -1 if e[0] * k > 0 else 1
        for j, (side, u, fan, bend, long_) in enumerate(((0, 30, .02, .30, 50), (24 * inner, -2, .95 * inner, .35, 50), (-31 * inner, 14, -.52 * inner, .30, 50), (9, 24, .20, .75, 46), (-9, 24, -.18, .75, 46), (30 * inner, 6, .62 * inner, .55, 48))):      # a finger between the two dead of the palm, the thumb, the little finger and three under them
            w = unit(go + e * fan - back * bend); x, h, c = arm(root + go * u + e * side - back * (2 if j < 3 else 12), w, back, long_, "LR"[j % 2], -back, .8, 1.06); part(f"finger_{s}", "arm_" + "LR"[j % 2], x, h, c)
    hole, way = G["hole"], unit(G["hole_way"]); e = A(1, 0, 0); f = unit(np.cross(e, way)); f = f if f[2] > 0 else -f
    for j, a in enumerate(np.radians(np.arange(6) * 60 + 22)):  # the ring of arms that reach out of the hole
        rim = e * np.cos(a) * 52 + f * np.sin(a) * 42; w = unit(way * .50 + rim / 34 + rng.normal(0, .2, 3)); x, h, c = arm(hole + rim - way * 16, w, rim, 47, "LR"[j % 2], -unit(rim), 1.0, .94); part("hole", "arm_" + "LR"[j % 2], x, h, c)
    skin = np.load("C:/od1_shots/boss/head/head.npz"); body = skin["flesh"]; q4 = skin["quads"]; n4 = np.cross(body[q4[:, 2]] - body[q4[:, 0]], body[q4[:, 3]] - body[q4[:, 1]]); m4 = body[q4].mean(1); solid_ = skin["raw"][q4[:, 0], 2] > 17
    for j, spot in enumerate(place.HELD):                        # the topmost dead hold the head at jaw and nape
        k = np.where(solid_, ((m4 - spot) ** 2).sum(1), 1e9).argmin(); near = ((m4 - m4[k]) ** 2).sum(1) < 36; p = place.world(m4[k]); n_ = unit(place.TURN @ unit(n4[near].sum(0))); up_ = A(-.35 * np.sign(spot[0]) * (abs(spot[0]) > 30), -.35 if spot[1] < 30 else .1, 1); up_ = unit(up_ - n_ * (up_ @ n_)); wrist = p + n_ * 2.6 - up_ * 7; w = unit(up_ - n_ * .30); x, h, c = arm(wrist - w * 47, w, n_, 47, "LR"[j % 2], None, .8, 1.0); part("hold", "arm_" + "LR"[j % 2], x, {"LR"[j % 2]: (up_, -n_)}, c)
    k = np.where(solid_, ((m4 - place.CROWN) ** 2).sum(1), 1e9).argmin(); near = ((m4 - m4[k]) ** 2).sum(1) < 60; p = place.world(m4[k]); n_ = unit(place.TURN @ unit(n4[near].sum(0))); f_ = A(-.25, -1, -.1); f_ = unit(f_ - n_ * (f_ @ n_)); wrist = p + n_ * 3.0 - f_ * 7; w = unit(A(-.12, -.62, .80)); x, h, c = arm(wrist - w * 50, w, n_ + A(0, .6, 0), 50, "L", None, .8, 1.06); part("hold", "arm_L", x, {"L": (f_, -n_)}, c)
    # loose arms and legs wedged into the largest gaps of the smallest form, along the strands
    caps = []
    def solid(x, z, cutout):
        for a, b, r in CAP:
            leg_ = a[:3] in ("hip", "kn_", "an_"); side = a[-1]
            if cutout in ("arm_L", "arm_R") and not (a[:2] in ("sh", "el") and a != "sh_L" * (b == "sh_R") and side == cutout[-1] and b != "sh_R"): continue
            if cutout in ("leg_L", "leg_R") and not (leg_ and side == cutout[-1] and b != "hip_R"): continue
            if cutout == "top" and leg_ and b != "hip_R": continue
            caps.append((x[I[a]], x[I[b]], r * z))
    for r in out:
        if not r["group"]: solid(r["points"], 1.0, r["what"])
    caps.append((place.world(A(0, -8, -22)), place.world(A(0, 12, 6)), 40.0))                       # the head: nothing loose beside or in it
    spots = []
    for limb, ts, n_a in (("arm_L", np.linspace(.12, 1.0, 14), 8), ("arm_R", np.linspace(.12, 1.0, 14), 8), ("leg_L", np.linspace(.1, .95, 12), 9), ("leg_R", np.linspace(.1, .95, 12), 9), ("spine", np.linspace(.05, 1.0, 14), 18)):
        for t in ts:
            for a in np.arange(n_a) * 360 / n_a: p, n_ = g.surface(G, limb, t, a, 5.0); p2, _ = g.surface(G, limb, t + .04, a + 14 * (-1 if limb.endswith("R") else 1), 5.0); spots.append((p[0], n_[0], unit(p2 - p)[0], limb))
    keep = [s for s in spots if not (((s[0] - hole) @ way > -30) and np.linalg.norm((s[0] - hole) - way * ((s[0] - hole) @ way)) < 50)]; keep = [s for s in keep if not (s[1] @ cam > .15 and (s[3][:3] == "leg" or s[3] == "spine" and s[0][2] < 262))]; pts = np.array([s[0] + s[1] * 2 for s in keep]); see = np.array([1.0 + .5 * (s[1] @ cam) for s in keep])
    # nothing loose was left before belly and thighs: the two legs must show
    for j in range(70):
        a_, b_, r_ = np.array([c[0] for c in caps]), np.array([c[1] for c in caps]), np.array([c[2] for c in caps]); d = b_ - a_; t = np.clip(((pts[:, None] - a_) * d).sum(2) / np.maximum((d * d).sum(1), 1e-6), 0, 1); far = (np.linalg.norm(a_ + d * t[..., None] - pts[:, None], axis=2) - r_).min(1) * see; k = far.argmax(); p, n_, go, limb = keep[k]
        if far[k] < 5: break
        side = "LR"[j % 2]; best = None; is_arm = j % 5 < 3 or limb == "spine" and p[2] > 335 and n_[1] < 0      # no loose legs under the chin
        for turn in (1, -1):                                         # along the strand to one side or the other, flat or sticking out: where it lies in nobody
            for rise in (.10, .35, .7):
                w = unit(go * turn + n_ * rise); x, h, c = arm(p - w * 26 + n_ * 1, w, n_, 48, side, -n_, 1.0, 1.0) if is_arm else (leg(p - w * 38 + n_ * 1, w, n_, side), None, None); line = [x[I[k + side]] for k in (("sh_", "el_", "wr_") if is_arm else ("hip_", "kn_", "an_"))]; dots_ = np.concatenate([line[0] + (line[1] - line[0]) * np.linspace(0, 1, 5)[:, None], line[1] + (line[2] - line[1]) * np.linspace(0, 1, 5)[:, None]]); tt = np.clip(((dots_[:, None] - a_) * d).sum(2) / np.maximum((d * d).sum(1), 1e-6), 0, 1); deep = (r_ + 4.5 - np.linalg.norm(a_ + d * tt[..., None] - dots_[:, None], axis=2)).max(); deep += 3 * rise; q_ = dots_ - hole; l_ = q_ @ way; deep += 20 * ((l_ > -58) & (((q_ @ e) / 54) ** 2 + ((q_ @ f) / 45) ** 2 < 1)).any()
                if best is None or deep < best[0]: best = (deep, x, h, c)
        deep, x, h, c = best
        if deep > 9: see[k] = 0; continue
        if is_arm: solid(x, 1.0, "arm_" + side); part("filler", "arm_" + side, x, h, c)
        else: solid(x, 1.0, "leg_" + side); part("filler", "leg_" + side, x)
    print("largest gap left", far.max().round(1), "fillers", j + 1)
    # inside: dark bodies along the axes, seen only through the gaps
    for limb, spots in (("spine", ((.42, .4, 0), (.42, .4, 120), (.42, .4, 240), (.5, .45, 60), (.5, .45, 140), (.5, .45, 220), (.5, .45, 300), (.62, .5, 20), (.62, .5, 160), (.62, .5, 200), (.62, .5, 340), (.12, .5, 30), (.12, .5, 150), (.12, .5, 270))), ("arm_L", ((.2, 0, 0), (.62, 0, 60), (.93, .2, 200))), ("arm_R", ((.2, 0, 0), (.62, 0, 60), (.93, .2, 200))), ("leg_L", ((.45, .35, 60), (.55, .35, 180), (.5, .35, 300))), ("leg_R", ((.45, .35, 60), (.55, .35, 180), (.5, .35, 300)))):
        for t, share, a in spots:
            b = g.Body("inner", limb, t, a, 20); x = b.lines(G); line = g.smooth(G[limb], np.linspace(-.1, 1.1, 80)); line[np.linalg.norm(line[None] - x[:, None], axis=2).argmin(1)]; c = x[[I["pelvis"], I["chest"], I["neck"], I["top"]]].mean(0); m_ = line[np.linalg.norm(line - c, axis=1).argmin()]; x = x + (m_ - c) * (1 - share)
            for s in "LR": x[I["el_" + s]] = x[I["sh_" + s]] + (x[I["pelvis"]] - x[I["neck"]]) * .5; x[I["wr_" + s]] = x[I["sh_" + s]] + (x[I["pelvis"]] - x[I["neck"]]) * 1.0
            for _ in range(20):                                       # none of them stands in the hole
                v = x - hole; l = v @ way; r_ = np.linalg.norm(v - l[:, None] * way, axis=1)
                if not ((r_ < 52) & (l > -62)).any(): break
                x = x - way * 5
            part("inner", "whole", x, dark=.7)
    for r in out:                                                    # last of all, one hand that lay too deep in its neighbour comes out a little
        if r["name"] == "spine_18": r["corners"] = r["corners"] + A(.72, -.12, 1.08); r["points"] = r["points"] + A(.72, -.12, 1.08)
    out[:] = [r for r in out if r["name"] not in ("inner_93", "inner_108")]             # the upper back of the one looked like bare hips from behind, the other is so twisted that no cloth covers it
    # two backs across the belly in place of the man below the hole, after everything else is laid so that nothing else changes its place
    i = next(i for i, r in enumerate(out) if r["name"] == "rim_2")
    for k, (r, x) in enumerate(pickle.load(open("belly.pickle", "rb"))):
        body = whole(r, x, {}, "whole", 14, {s: .8 for s in "LR"})
        if r["name"] == "belly_0": body["corners"] = body["corners"] + A(0, -1.3, .3); body["points"] = body["points"] + A(0, -1.3, .3)      # out of the shoulder behind it
        if k: out.append(body)
        else: out[i] = body
    up = f if f[2] > 0 else -f                                       # three limbs before the light in the hole: nobody ever sees the whole of it
    for side, x0, y0, deep, go, long_ in (("L", -45, -27, 27, A(.62, .76, .05), 48), ("R", 48, 9, 38, A(-.97, -.12, .0), 46), ("L", 17, -45, 21, A(.02, .97, -.1), 40)):
        w = unit(e * go[0] + up * go[1] + way * go[2]); x, h, c = arm(hole + e * x0 + up * y0 - way * deep, w, up if abs(go[0]) > .5 else e, long_, side, -way, 1.0, .96); part("veil", "arm_" + side, x, h, c, dark=.5)
    core = [(g.smooth(G[l], np.linspace(0, .84 if l[0] == 'a' else 1, 24)), np.interp(np.linspace(0, 1, 24), *g.R[l[:3]]) * (.45 if l[0] == 'a' else .25)) for l in ("arm_L", "arm_R", "leg_L", "leg_R")]; t = np.linspace(.16, .70, 24); core.append((g.smooth(G["spine"], t), np.interp(t, np.linspace(0, 1, 5), g.HALF[:, 1]) * .38)); pickle.dump(dict(parts=out, core=core, guide=G), open(f"{what}_parts.pickle", "wb")); print(what, "corpses in the smallest form", sum(r["what"] in ("whole", "top") and "inner" not in r["name"] and not r["group"] for r in out), "whole", sum(r["what"] == "whole" and "inner" not in r["name"] for r in out), "busts", sum(r["what"] == "top" for r in out), "loose", sum(r["what"] not in ("whole", "top") for r in out), "inner", sum("inner" in r["name"] for r in out), "box", np.concatenate([r["corners"] for r in out]).min(0).round(), np.concatenate([r["corners"] for r in out]).max(0).round())


if __name__ == "__main__": build(sys.argv[1])
