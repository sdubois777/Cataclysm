"""The dead man (own-models' light body, only read) posed from 18 points of his body, whole or in pieces. Numpy only."""
import pickle, sys; sys.dont_write_bytecode = True; import numpy as np
D = np.load("C:/om1_shots/dead_game/dead.npz"); Q = pickle.load(open("C:/od1_shots/boss/joints.pickle", "rb")); S = {k: np.asarray(v, float) for k, v in Q["start"].items()}; J = Q["J"]; LINE = Q["line"]
NAMES = [str(k) for k in D["bones"]]; PARENT = dict(zip(NAMES, map(str, D["parents"]), strict=False)); W = D["weights"].astype(np.float32); FACES = D["faces"]; UV = D["uv"]
LOCAL = np.stack([(D["corners"] - D["at"][b]) @ D["turn"][b] for b in range(len(NAMES))])                # every corner as each bone sees it
P = ["pelvis", "chest", "neck", "top", "face"] + [f"{k}_{s}" for s in "LR" for k in ("sh", "el", "wr", "hip", "kn", "an", "toe")]; I = {k: i for i, k in enumerate(P)}
REST = np.zeros((len(P), 3)); REST[:5] = S["pelvis"], S["chest"], S["neck"], (0, -3, 166), (0, -14, 152)
for s in "LR":
    for k, n in (("sh", "upperarm"), ("el", "lowerarm"), ("wr", "hand"), ("hip", "thigh"), ("kn", "shin"), ("an", "foot"), ("toe", "toes")): REST[I[f"{k}_{s}"]] = S[f"{n}_{s}"]
unit = lambda q: np.asarray(q, float) / np.maximum(np.linalg.norm(q, axis=-1, keepdims=True), 1e-9)


def frame(along, side):
    z = unit(along); x = unit(np.asarray(side, float) - z * (z @ side)); return np.stack([x, np.cross(z, x), z], 1)


def half(a, b, t=.5):
    """Between two turns."""
    r = a.T @ b; c = np.clip((np.trace(r) - 1) / 2, -1, 1); g = np.arccos(c)
    if g < 1e-4: return a
    v = unit(np.array((r[2, 1] - r[1, 2], r[0, 2] - r[2, 0], r[1, 0] - r[0, 1]))); g *= t; k = np.array(((0, -v[2], v[1]), (v[2], 0, -v[0]), (-v[1], v[0], 0))); return a @ (np.eye(3) + np.sin(g) * k + (1 - np.cos(g)) * k @ k)


def about(axis, d):
    x, y, z = unit(axis); a = np.radians(d); k = np.array(((0, -z, y), (z, 0, -x), (-y, x, 0))); return np.eye(3) + np.sin(a) * k + (1 - np.cos(a)) * k @ k


OVER = {s: unit(J[f"index_2_{s}"] - J[f"little_2_{s}"]) for s in "LR"}; ALONG = {s: unit(J[f"middle_2_{s}"] - J[f"wrist_{s}"]) for s in "LR"}; PALM = {s: unit(np.cross(ALONG[s], OVER[s])) * (1 if s == "L" else -1) for s in "LR"}


def bones(p, hands=None, jaw=8, curl=None):
    """`p`: the 18 points (centimetres of a man of 168). `hands`: side -> (finger direction, palm direction). Answers a turn and a place for each bone."""
    q = lambda k: p[I[k]]; G, at = {}, {}; hands, curl = hands or {}, curl or {}
    rp = frame(S["chest"] - S["pelvis"], np.array((1., 0, 0))); G["pelvis"] = frame(q("chest") - q("pelvis"), q("hip_L") - q("hip_R")) @ rp.T; rc = frame(S["neck"] - S["chest"], np.array((1., 0, 0))); G["chest"] = frame(q("neck") - q("chest"), q("sh_L") - q("sh_R")) @ rc.T; G["waist"] = half(G["pelvis"], G["chest"])
    G["head"] = frame(q("top") - q("neck"), q("face") - q("neck")) @ frame(REST[3] - REST[2], REST[4] - REST[2]).T; G["neck"] = half(G["chest"], G["head"]); at["pelvis"] = q("pelvis")
    for n in NAMES[1:]:
        r = PARENT[n]; at[n] = at[r] + G[r] @ (S[n] - S[r]); s = n[-1]; base = n[:-2]
        if base == "collar": G[n] = half(G["chest"], frame(q("sh_" + s) - at[n], G["chest"][:, 2]) @ frame(S["upperarm_" + s] - S[n], np.array((0, 0, 1.))).T, .8)
        elif base in ("upperarm", "thigh"):
            low, end, mid, tip, hint = ("lowerarm_", "hand_", "el_", "wr_", (0, 1., 0)) if base == "upperarm" else ("shin_", "foot_", "kn_", "an_", (0, -1., 0)); a, b, c = S[n], S[low + s], S[end + s]; one, two = np.linalg.norm(b - a), np.linalg.norm(c - b); go = q(tip + s) - at[n]; far = min(np.linalg.norm(go), (one + two) * .995); d = unit(go); al = (one**2 - two**2 + far**2) / (2 * far)
            pole = q(mid + s) - at[n]; side = pole - d * (d @ pole); body = G["chest" if base == "upperarm" else "pelvis"] @ np.array(hint); side = unit(side + 2.5 * (body - d * (d @ body)))
            knee = at[n] + d * al + side * np.sqrt(max(one**2 - al**2, 0)); G[n] = frame(knee - at[n], side) @ frame(b - a, np.array(hint)).T; G[low + s] = frame(at[n] + d * far - knee, side) @ frame(c - b, np.array(hint)).T
        elif base in ("lowerarm", "shin"): pass
        elif base == "hand" and s in hands: f, pa = hands[s]; G[n] = frame(f, pa) @ frame(ALONG[s], PALM[s]).T; g = G["lowerarm_" + s]; r_ = g.T @ G[n]; ang = np.degrees(np.arccos(np.clip((np.trace(r_) - 1) / 2, -1, 1))); G[n] = half(g, G[n], min(1, 85 / max(ang, 1)))
        elif base == "foot": G[n] = half(G["shin_" + s], frame(q("toe_" + s) - at[n], G["shin_" + s] @ np.array((0, -1., 0))) @ frame(S["toes_" + s] - S[n], np.array((0, -1., 0))).T, .8)
        elif n == "jaw": G[n] = G["head"] @ about((1, 0, 0), jaw)
        elif n in Q["fingers"]["L", 1.0] or n in Q["fingers"]["R", 1.0]: G[n] = G[r] @ Q["fingers"][s, curl.get(s, 1.0)][n]
        elif n not in G: G[n] = G[r]
    return G, at


GROUP = {"heavy": dict(pelvis=1.22, waist=1.34, chest=1.16, thigh=1.32, upperarm=1.35, lowerarm=1.18, shin=1.18, neck=1.15), "woman": dict(pelvis=1.12, waist=.94, chest=.90, thigh=1.12, upperarm=.86, lowerarm=.86, shin=.95, neck=.85), "strong": dict(chest=1.12, upperarm=1.32, lowerarm=1.2, thigh=1.18, shin=1.12, neck=1.2), "dry": dict(waist=.88, upperarm=.88, thigh=.88, shin=.9), "thin": {}}
TIP = {n: (S[c] if (c := {"pelvis": "waist", "waist": "chest", "chest": "neck", "neck": "head"}.get(n)) else (LINE[n][1] if n in LINE else S[n] + (0, 0, 1))) for n in NAMES}


def skin(G, at, kind="thin"):
    x = np.zeros((W.shape[0], 3)); fat = GROUP[kind]
    for b, n in enumerate(NAMES):
        m = W[:, b] > 0
        if not m.any(): continue
        l = LOCAL[b][m]; f = fat.get(n[:-2] if n[-2:] in ("_L", "_R") else n, 1.0)
        if f != 1: a = unit(TIP[n] - S[n]); along = l @ a; l = along[:, None] * a + (l - along[:, None] * a) * f
        x[m] += W[m, b, None] * (l @ G[n].T + at[n])
    return x


BONE = W.argmax(1); BELONGS = {"arm_L": ("upperarm_L", "lowerarm_L", "hand_L", "thumb", "index", "middle", "ring", "little"), "leg_L": ("thigh_L", "shin_L", "foot_L", "toes_L"), "head": ("head", "jaw", "neck"), "legs": ("thigh_L", "thigh_R", "shin_L", "shin_R", "foot_L", "foot_R", "toes_L", "toes_R")}


def cut(what):
    """The faces of a loose piece: arm_L, arm_R, leg_L, leg_R, head, top (everything above the hips)."""
    s = what[-2:] if what[-2:] in ("_L", "_R") else ""
    if what == "top": ok = np.array([n not in BELONGS["legs"] for n in NAMES])
    elif what == "head": ok = np.array([n in BELONGS["head"] for n in NAMES])
    else: q = [k[:-2] if k.endswith("_L") else k for k in BELONGS[what[:3] + "_L"]]; ok = np.array([n.endswith(s) and n[:-2].rstrip("_123") in q for n in NAMES])
    f = ok[BONE][FACES].all(1); part = np.zeros(len(FACES), bool)
    for name, a, n in D["parts"]:
        if (name, what[:3]) in (("linen", "arm"), ("linen", "leg"), ("guts", "arm"), ("guts", "leg"), ("rope", "leg"), ("rope", "arm")): part[int(a):int(a) + int(n)] = True
    return f & ~part


if __name__ == "__main__":
    G, at = bones(REST); x = skin(G, at); print(x.min(0).round(1), x.max(0).round(1)); print({k: int(cut(k).sum()) for k in ("arm_L", "arm_R", "leg_L", "leg_R", "head", "top")}, PALM, ALONG); print({n: at[n].round(1).tolist() for n in ("hand_L", "foot_R", "head")})
