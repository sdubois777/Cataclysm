"""Forty corpses pushed apart, bent and holding each other: 18 points for each, kept by their bones' lengths. python relax.py <stand|creep>"""
import sys, pickle, time; sys.dont_write_bytecode = True; import numpy as np, giant as g; sys.path.append('C:/od1_shots/boss/head'); import place; from man import P, I, REST, unit
A = lambda *q: np.array(q, float); D0 = lambda a, b: np.linalg.norm(REST[I[a]] - REST[I[b]])
FIX = [("pelvis", "hip_L"), ("pelvis", "hip_R"), ("hip_L", "hip_R"), ("chest", "neck"), ("chest", "sh_L"), ("chest", "sh_R"), ("neck", "sh_L"), ("neck", "sh_R"), ("sh_L", "sh_R"), ("neck", "top"), ("neck", "face"), ("top", "face"), ("pelvis", "chest")] + [(f"{a}_{s}", f"{b}_{s}") for s in "LR" for a, b in (("sh", "el"), ("el", "wr"), ("hip", "kn"), ("kn", "an"), ("an", "toe"))]
SPAN = [("hip_L", "chest", .90, 1.12), ("hip_R", "chest", .90, 1.12), ("pelvis", "neck", .88, 1.02), ("top", "chest", .82, 1.04), ("hip_L", "sh_L", .78, 1.08), ("hip_R", "sh_R", .78, 1.08), ("hip_L", "sh_R", .84, 1.08), ("hip_R", "sh_L", .84, 1.08), ("face", "chest", .80, 1.35), ("face", "sh_L", .75, 1.25), ("face", "sh_R", .75, 1.25)] + [q for s in "LR" for q in ((f"hip_{s}", f"an_{s}", .55, 1.0), (f"sh_{s}", f"wr_{s}", .42, 1.0), (f"kn_{s}", f"toe_{s}", .85, 1.08), (f"kn_{s}", "chest", .55, 1.12))] + [("kn_L", "kn_R", .5, 2.4), ("an_L", "an_R", .45, 2.0)]
CAP = [("pelvis", "chest", 12.5), ("chest", "neck", 11.5), ("sh_L", "sh_R", 8), ("hip_L", "hip_R", 11), ("neck", "top", 8.5)] + [(f"{a}_{s}", f"{b}_{s}", r) for s in "LR" for a, b, r in (("sh", "el", 4.6), ("el", "wr", 3.8), ("hip", "kn", 7.0), ("kn", "an", 5.0), ("an", "toe", 4.0))]
CA, CB, CR = np.array([I[a] for a, _, _ in CAP]), np.array([I[b] for _, b, _ in CAP]), np.array([r for *_, r in CAP]); LEG = np.array([any(k in a for k in ("hip_L", "kn", "hip_R", "an_")) and a != "pelvis" for a, *_ in CAP])


def nearest(p1, q1, p2, q2):
    """Where two lines come nearest to each other: the shares along them."""
    d1, d2, r = q1 - p1, q2 - p2, p1 - p2; a, e, f, c, b = (d1 * d1).sum(-1), (d2 * d2).sum(-1), (d2 * r).sum(-1), (d1 * r).sum(-1), (d1 * d2).sum(-1); den = np.maximum(a * e - b * b, 1e-6); s = np.clip((b * f - c * e) / den, 0, 1); t = np.clip((b * s + f) / e, 0, 1); s = np.clip((b * t - c) / a, 0, 1); return s, t


FAT = dict(open=.95, heavy=1.28, young=.95, crone=.86, drowned=1.08); SIZE = dict(open=1.04, heavy=1.05, young=.98, crone=.95, drowned=1.08)


class Heap:
    def __init__(self, guide, seed=1):
        self.g = guide; self.rng = np.random.default_rng(seed); self.rows = []; X = []
        def row(x, **q): X.append(x); self.rows.append(dict(dict(size=1.0, what="whole", pull=1.0, group=0, knot=False), **q))
        for b in g.bodies(): row(b.lines(guide), name=b.name, limb=b.limb, group=b.group)
        for i, (k, (a, m, c)) in enumerate(g.across(guide)): row(self.over(a, m, c, 1.0, i in g.FACE_UP or i == 8), name=f"across_{i}", hang=i in g.FACE_UP, limb="spine", group=k)
        side = A(1, 0, 0)
        for i, (sx, sy, sz, yaw) in enumerate(g.KNOT):                    # upper bodies like a fan from one root
            v = A(sx, sy, sz); turn = A(np.sin(np.radians(yaw)), -np.cos(np.radians(yaw)), 0); row(self.bust(g.ROOT + v, unit(v), 1.0, ahead=turn), name=f"knot_{i}", limb="spine", what="top", pull=np.array([3.0, 5, 5, 4, 3] + [2, 1, .3, 1, 1, 1, 1] * 2), ahead=turn)
        hw = unit(guide["hole_way"]); hh = np.cross(side, hw); hh = hh if hh[2] > 0 else -hh
        for i, (sx, sh) in enumerate(((61, 4), (-63, 0), (8, -78))): w = unit(hw * .8 + side * sx * .010 + hh * sh * .008); row(self.bust(guide["hole"] + side * sx + hh * sh + w * 12, w, 1.0), name=f"rim_{i}", limb="spine", what="top", pull=3.0, group=5)
        for s, m in (("L", 1), ("R", -1)):
            for k in (0, 1): row(self.foot(guide["leg_" + s][2], m, k), name=f"foot_{s}{k}", limb="leg_" + s, pull=2.5)
            root, go, e, out = g.palm(guide, s)
            for k in (-1, 1): row(self.palm(root, go, e, out, k), name=f"palm_{s}{k}", limb="arm_" + s, pull=4.0)
        self.kinds(np.array(X))
        self.X = np.array(X); self.goal = self.X.copy(); self.n = len(X); self.size = np.array([r["size"] for r in self.rows]); self.pull = np.stack([np.broadcast_to(r["pull"], len(P)) for r in self.rows]); self.half = np.array([r["what"] == "top" for r in self.rows])
        self.fat = np.array([FAT[r["kind"]] for r in self.rows]); self.grip = {}; self.group = np.array([r["group"] for r in self.rows]); self.air = {}; self.on = self.group == 0; self.free = self.on.copy()

    def kinds(self, X):
        """Who is who: nobody lies beside one of the same kind, as far as five kinds allow it."""
        n = len(X); d = np.array([[np.linalg.norm(X[i][:, None] - X[j][None], axis=2).min() if i != j else 1e9 for j in range(n)] for i in range(n)]); near = np.exp(-(d / 16) ** 2); K = list(FAT); who = np.array([i % 5 for i in range(n)]); knots = [i for i, r in enumerate(self.rows) if r["name"].startswith("knot")]
        for _ in range(30):
            for i in self.rng.permutation(n):
                if i not in knots: cost = [near[i][who == k].sum() + .02 * (who == k).sum() for k in range(5)]; who[i] = int(np.argmin(cost))
        for i, r in enumerate(self.rows): r["kind"] = K[who[i]]; r["size"] = SIZE[r["kind"]] * self.rng.uniform(.985, 1.015); r["tint"] = int(who[i])
        print("kinds", np.bincount(who, minlength=5), "beside one of the same kind", sum((near[i][who == who[i]] > .6).any() for i in range(n)))

    def palm(self, root, go, e, out, k):
        """Hangs head down at the end of the arm, its back outward; its own two arms are fingers."""
        x = np.zeros((len(P), 3)); at = lambda u, side=0., high=0.: root + go * u + e * side + out * high; c = 21 * k
        for q, u, h in (("pelvis", -30, 2), ("chest", -5, 4), ("neck", 17, 3), ("top", 41, 1)): x[I[q]] = at(u, c * (1 if u > -10 else .8), h)
        x[I["face"]] = at(33, c, -10)
        for s, q in (("L", 1), ("R", -1)):
            q = q if np.cross(go, -out) @ e > 0 else -q; wide = c + 17 * q; x[I["sh_" + s]] = at(9, wide, 3); x[I["hip_" + s]] = at(-39, c * .8 + 8 * q); x[I["kn_" + s]] = at(-78, c * .7 + 7 * q, -3); x[I["an_" + s]] = at(-114, c * .6 + 6 * q); x[I["toe_" + s]] = at(-123, c * .6 + 6 * q, -4); x[I["el_" + s]] = at(33, wide * 1.28, 8); x[I["wr_" + s]] = at(55, wide * 1.62, -4)
        return x

    def over(self, a, m, c, z, back=False):
        """Lies over a hump, face down or on the back, head at a."""
        n = unit(m - (a + c) / 2); go = unit(c - a); x = np.zeros((len(P), 3)); t = np.linspace(0, 1, 60); w = ((1 - t) ** 2)[:, None] * a + (2 * t * (1 - t))[:, None] * (2 * m - (a + c) / 2) + (t ** 2)[:, None] * c; far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(w, axis=0), axis=1)))); far -= (far[-1] - 160 * z) / 2
        def at(s, side=0., high=0.): p = np.stack([np.interp(s * z, far, w[:, k]) for k in range(3)]); e = unit(np.cross(n, go)); p = p + go * (min(s * z - far[0], 0) + max(s * z - far[-1], 0)); return p + e * side * z + n * high * z
        for k in ("top", "neck", "chest", "pelvis"): x[I[k]] = at(g.STATION[k])
        x[I["face"]] = at(11, 0, 10 if back else -10)
        for s, e in (("L", 1 if back else -1), ("R", -1 if back else 1)): x[I["sh_" + s]] = at(33, 17 * e); x[I["hip_" + s]] = at(79, 8 * e); x[I["kn_" + s]] = at(119, 13 * e, -2); x[I["an_" + s]] = at(157, 10 * e); x[I["toe_" + s]] = at(166, 10 * e, -3); x[I["el_" + s]] = at(30, 40 * e); x[I["wr_" + s]] = at(6, 46 * e, -4)
        return x

    def bust(self, root, way, z, ahead=None):
        """Head and shoulders that push out along `way`, the face turned to the camera above and ahead."""
        up = A(0, 0, 1.); chest = -unit(up - way * (way @ up)); e = unit(np.cross(way, chest)); x = np.zeros((len(P), 3)); at = lambda up_, side=0., fore=0.: root + (way * up_ + e * side + chest * fore) * z      # belly down, head thrown back
        for k, u in (("pelvis", -48), ("chest", -24), ("neck", -3)): x[I[k]] = at(u)
        ahead = unit(way * (1, 1, 0) + A(0, -.001, 0)) if ahead is None else ahead; head = unit(up * .80 - ahead * .60); x[I["top"]] = x[I["neck"]] + head * 25 * z; look = unit(ahead - head * (ahead @ head)); x[I["face"]] = x[I["neck"]] + (head * 11 + look * 13) * z; left = np.cross(way, chest); m = 1 if left @ e > 0 else -1; m = -m if np.cross(e * m, way) @ chest < 0 else m
        for s, k in (("L", m), ("R", -m)): x[I["sh_" + s]] = at(-9, 17 * k); x[I["hip_" + s]] = at(-57, 8 * k); x[I["kn_" + s]] = at(-96, 8 * k); x[I["an_" + s]] = at(-130, 8 * k); x[I["toe_" + s]] = at(-138, 8 * k, 6); x[I["el_" + s]] = at(6, 30 * k, 12); x[I["wr_" + s]] = at(26, 34 * k, 18)
        return x

    def foot(self, ankle, m, k):
        """Lies flat under the giant's weight, face down, arms clawing ahead."""
        yaw = np.radians((-8, 118)[k] * m); up_ = (0, 17)[k]; go = A(np.sin(yaw), -np.cos(yaw), 0); e = A(np.cos(yaw), np.sin(yaw), 0); root = A(ankle[0], ankle[1] + (14, 6)[k], up_) + go * (0, 6)[k]; x = np.zeros((len(P), 3)); at = lambda u, side=0., high=12.: root + go * u + e * side + A(0, 0, high)
        for q, u, h in (("pelvis", 4, 14), ("chest", 28, 13), ("neck", 49, 13), ("top", 73, 17)): x[I[q]] = at(u, 0, h)
        x[I["face"]] = at(65, 0, 6)
        for s, q in (("L", 1), ("R", -1)): x[I["sh_" + s]] = at(42, 17 * q); x[I["hip_" + s]] = at(-5, 8 * q); x[I["kn_" + s]] = at(-44, 14 * q, 9); x[I["an_" + s]] = at(-80, 16 * q, 9); x[I["toe_" + s]] = at(-88, 18 * q, 4); x[I["el_" + s]] = at(24, 27 * q, 8); x[I["wr_" + s]] = at(2, 23 * q, 6)
        return x

    def keep(self, X, times=3):
        d, w = np.zeros_like(X), np.zeros(X.shape[:2])
        for a, b in FIX: ia, ib = I[a], I[b]; v = X[:, ib] - X[:, ia]; l = np.linalg.norm(v, axis=1); c = (.5 * (l - D0(a, b) * self.size) / np.maximum(l, 1e-6))[:, None] * v; d[:, ia] += c; d[:, ib] -= c; w[:, ia] += 1; w[:, ib] += 1
        for a, b, lo, hi in SPAN:
            ia, ib = I[a], I[b]; v = X[:, ib] - X[:, ia]; l = np.linalg.norm(v, axis=1); goal = np.clip(l, D0(a, b) * lo * self.size, D0(a, b) * hi * self.size); go = np.abs(goal - l) > 1e-3; c = (.5 * (l - goal) / np.maximum(l, 1e-6))[:, None] * v; d[:, ia] += c; d[:, ib] -= c; w[:, ia] += go; w[:, ib] += go
        X += 1.5 * d / np.maximum(w, 1)[..., None]
        # knees bend forward, elbows back
        e = unit(X[:, I["hip_L"]] - X[:, I["hip_R"]]); f = unit(np.cross(X[:, I["chest"]] - X[:, I["pelvis"]], e)) * -1; e2 = unit(X[:, I["sh_L"]] - X[:, I["sh_R"]]); f2 = unit(np.cross(X[:, I["neck"]] - X[:, I["chest"]], e2)) * -1; f, f2 = -f, -f2
        for s in "LR":
            for a, b, c, way in (("hip_", "kn_", "an_", -f), ("sh_", "el_", "wr_", f2)):
                a, b, c = I[a + s], I[b + s], I[c + s]; mid = (X[:, a] + X[:, c]) / 2; bow = ((X[:, b] - mid) * way).sum(1); push = np.where(bow < 1.5, 1.5 - bow, 0)[:, None] * way * .35; X[:, b] += push; X[:, a] -= push * .3; X[:, c] -= push * .3

    def segments(self): return self.X[:, CA], self.X[:, CB], CR[None] * self.size[:, None] * self.fat[:, None] * np.where((np.arange(len(CR)) == 0)[None] & (self.fat > 1.2)[:, None], 1.22, 1.0)      # his belly

    def apart(self, soft, much, core=True):
        a, b, r = self.segments(); n, m = r.shape; body = np.repeat(np.arange(n), m); kind = np.tile(np.arange(m), n); a, b, r = a.reshape(-1, 3), b.reshape(-1, 3), r.ravel(); use = ~(self.half[body] & LEG[kind]) & self.on[body]
        if not hasattr(self, "pairs") or self.age % 10 == 0:
            mid, reach = (a + b) / 2, np.linalg.norm(b - a, axis=1) / 2 + r; far = np.linalg.norm(mid[:, None] - mid[None], axis=2) - reach[:, None] - reach[None]; self.pairs = np.nonzero((far < 6) & (body[:, None] < body[None]) & (self.free[body][:, None] | self.free[body][None]) & use[:, None] & use[None])
        self.age += 1; i, j = self.pairs; skip = np.zeros(len(i), bool)
        for (bi, side), (bj, cap, _) in self.grip.items():
            arm = [k for k, (q, *_) in enumerate(CAP) if q in (f"el_{side}",)]
            skip |= (body[i] == bi) & np.isin(kind[i], arm) & (body[j] == bj) & (kind[j] == cap) | (body[j] == bi) & np.isin(kind[j], arm) & (body[i] == bj) & (kind[i] == cap)
        i, j = i[~skip], j[~skip]; s, t = nearest(a[i], b[i], a[j], b[j]); v = (a[j] + (b[j] - a[j]) * t[:, None]) - (a[i] + (b[i] - a[i]) * s[:, None]); l = np.linalg.norm(v, axis=1); deep = r[i] + r[j] - l; self.deep = np.where(deep > 0, deep, 0); self.deep_pairs = np.stack((body[i], kind[i], body[j], kind[j]), 1); need = np.maximum(deep - soft, 0) * np.where(self.free[body[i]] & self.free[body[j]], .5, 1.0); go = need > 0; d, w = np.zeros_like(self.X), np.zeros(self.X.shape[:2]); v = v / np.maximum(l, .5)[:, None] * need[:, None]
        for who, share, sign in ((i, s, -1), (j, t, 1)):
            for end, q in ((CA, 1 - share), (CB, share)): np.add.at(d, (body[who][go], end[kind[who][go]]), sign * v[go] * (q[go] + .25)[:, None]); np.add.at(w, (body[who][go], end[kind[who][go]]), 1)
        self.X += much * d / np.maximum(w, 1)[..., None] ** .6

    def settle(self, steps, group=None):
        last = group == -1
        if last: self.on[:] = True; self.free = np.ones(self.n, bool); self.goal = self.X.copy()
        elif group == -2: self.on[:] = True
        elif group: self.on = self.group <= group; self.free = self.group == group
        still = self.X[~self.free].copy(); self.age = 0; G = self.g; hole, way = G["hole"], unit(G["hole_way"]); side = A(1, 0, 0); high = np.cross(way, side)
        for it in range(steps):
            q = it / steps; hold = np.interp(q, (0, .25, 1), (.25, .05, .012)); part = np.array([1, 1, 1, .3, .3] + [.6, 0, 0, 1, .5, .4, .1] * 2)[None, :, None]; self.X += (self.goal - self.X) * hold * part * self.pull[..., None]
            self.hold(q); self.apart(np.interp(q, (0, 1), (5.0, 2.2) if not last else (2.5, 1.5)), .9)
            v = self.X - hole; u, h, l = v @ side, v @ high, v @ way; inside = (u / 56) ** 2 + (h / 47) ** 2; m = (inside < 1) & (l > (-62 if group == -2 else -34)) & (l < 60) & ~self.half[:, None] ; push = (1 / np.sqrt(np.maximum(inside, .02)) - 1)[..., None] * (u[..., None] * side + h[..., None] * high); self.X += np.where(m[..., None], np.clip(push, -6, 6) * .5, 0)
            u = (place.local(self.X) - place.MIDDLE) / (place.ROUND + 9); far = np.linalg.norm(u, axis=2); self.X += np.where((far < 1) & self.free[:, None], (1 / np.maximum(far, .2) - 1) * .5, 0)[..., None] * ((u * (place.ROUND + 9)) @ place.TURN.T)      # nobody in the head
            low = self.X[:, :, 2]; self.X[:, :, 2] = np.maximum(low, np.array([10, 10, 10, 8, 6] + [7, 6, 5, 9, 7, 6, 3] * 2)[None])
            for _ in range(4): self.keep(self.X)
            self.X[~self.free] = still
            if it == int(steps * .3) and not last: self.choose()
            if it % 100 == 99: print(it + 1, "deepest", self.deep.max().round(1), "over 8:", (self.deep > 8).sum(), "holds", len(self.grip), flush=True)

    def choose(self):
        """Every hand looks for a limb, a neck or a foot of somebody else that it can reach; one in four reaches out into the air."""
        a, b, r = self.segments(); ok = [k for k, (p, q, _) in enumerate(CAP) if p[:2] in ("el", "kn", "hi", "sh") and p[-1:] in "LR" and q[:2] in ("wr", "an", "kn", "el")] + [4]; taken = {}; [taken.setdefault((j, c), []).append(i) for (i, _), (j, c, _) in self.grip.items()]
        order = [(i, s) for i in np.flatnonzero(self.free) for s in "LR"]; self.rng.shuffle(order)
        for k, (i, s) in enumerate(order):
            i = int(i); sh = self.X[i, I["sh_" + s]]; reach = 50 * self.size[i]; name = self.rows[i]["name"]
            out = self.out(self.X[i, I["chest"]][None], i)[0]
            if name.startswith("palm"): continue
            if name in ("across_0", "across_1", "across_2", "across_3", "across_4", "across_6", "across_7"): self.air[i, s] = unit(A(0, .25, -1.) + unit(sh - self.X[i, I["chest"]]) * .35); continue      # nothing stands up beside the head
            if self.rows[i].get("hang"): self.air[i, s] = unit(A(0, 0, -1.) + unit(sh - self.X[i, I["chest"]]) * .7 + out * .35); continue
            if name.startswith("foot") or k % 4 == 0 and name[:3] not in ("kno", "rim") and not name.startswith(("spine", "across_6", "across_7", "across_8")):
                up = A(self.rng.normal(0, .5), -1.4, -.25) if name[:3] in ("kno", "rim") else self.rng.normal(0, .45, 3) + A(0, -.1, .35); self.air[i, s] = unit(out + up + unit(sh - self.X[i, I["chest"]]) * .5) if not name.startswith("foot") else None; continue
            best = None
            for j in range(self.n):
                if j == i or not self.on[j]: continue
                for c in ok:
                    if self.half[j] and LEG[c]: continue
                    if len(taken.get((j, c), ())) > 1: continue
                    for t in (.35, .6, .85) if c != 4 else (.15,):
                        q = a[j, c] + (b[j, c] - a[j, c]) * t; l = np.linalg.norm(q - sh)
                        if l > reach + 7 or l < 22: continue
                        o = self.out(q[None], j)[0]; score = abs(l - 40) * .5 - 14 * (o @ unit(q - A(0, 0, 0) - self.axis(q[None], j)[0])) + 12 * len(taken.get((j, c), ())) - 25 * ((self.axis(q[None], j)[0] - q) @ -o > 18) + self.rng.uniform(0, 8)
                        if best is None or score < best[0]: best = (score, j, c, t)
            if best: _, j, c, t = best; self.grip[i, s] = (j, c, t); taken.setdefault((j, c), []).append(i)
            else: self.air[i, s] = unit(out + self.rng.normal(0, .4, 3))

    def axis(self, p, i):
        line = g.smooth(self.g[self.rows[i]["limb"]], np.linspace(0, 1, 60)); return line[np.linalg.norm(line[None] - p[:, None], axis=2).argmin(1)]

    def out(self, p, i): return unit(p - self.axis(p, i))

    def hold(self, q):
        self.hands = {}
        for (i, s), (j, c, t) in self.grip.items():
            z = self.size[i]; a, b = self.X[j, CA[c]], self.X[j, CB[c]]; p = a + (b - a) * t; along = unit(b - a); o = self.out(p[None], j)[0]; o = unit(o - along * (o @ along)); f = np.cross(along, o); f = f if f @ (p - self.X[i, I["sh_" + s]]) > 0 else -f; r = CR[c] * self.size[j] * self.fat[j]; goal = p + o * (r + 1.5) - f * 6 * z; self.X[i, I["wr_" + s]] += (goal - self.X[i, I["wr_" + s]]) * .35; self.hands[i, s] = (f, -o)
        for (i, s), way in getattr(self, "air", {}).items():
            if way is not None: sh = self.X[i, I["sh_" + s]]; self.X[i, I["wr_" + s]] += (sh + way * 46 * self.size[i] - self.X[i, I["wr_" + s]]) * .12; self.X[i, I["el_" + s]] += (sh + way * 24 * self.size[i] - self.X[i, I["el_" + s]]) * .06


FREE = ("knot", "rim", "foot", "across_0", "across_1", "across_2", "across_3", "across_4", "across_6", "across_7", "across_8", "spine_12", "spine_13", "spine_17", "spine_18")


def keep_the_rest(h, old):
    """Everybody but the bodies of FREE stands as in the version that was accepted; hands and holds are taken over by name."""
    was = {r["name"]: i for i, r in enumerate(old["rows"])}; now = {r["name"]: i for i, r in enumerate(h.rows)}; h.free = np.array([r["name"].startswith(FREE) for r in h.rows]); h.on[:] = True
    for n, i in now.items():
        if n in was:
            r = old["rows"][was[n]]; h.rows[i].update(kind=r["kind"], size=r["size"], tint=r["tint"])
            if not h.free[i] or n.startswith("spine") or n in ("across_2", "across_3"): h.X[i] = old["X"][was[n]]
    for n, k in (("across_6", "drowned"), ("across_7", "young"), ("across_8", "open")): h.rows[now[n]].update(kind=k, size=SIZE[k])
    h.size = np.array([r["size"] for r in h.rows]); h.fat = np.array([FAT[r["kind"]] for r in h.rows]); h.goal = h.X.copy(); name = {i: n for n, i in was.items()}
    return {(now[name[i]], s): v for (i, s), v in old["hands"].items() if name[i] in now and not h.free[now[name[i]]]}, {(now[name[i]], s): (now[name[j]], *more) for (i, s), (j, *more) in old["grip"].items() if name[j] in now and name[i] in now and not h.free[now[name[i]]]}


if __name__ == "__main__":
    what = sys.argv[1]; t0 = time.time(); h = Heap({"stand": g.STAND, "creep": g.CREEP}[what]); hands, grips = keep_the_rest(h, pickle.load(open(f"{what}_base.pickle", "rb")))
    h.settle(120, -2); k = {r["name"]: i for i, r in enumerate(h.rows)}
    h.choose = lambda: None; h.settle(420, -2); keep = h.X.copy(); h.age = 0; h.hold(1); h.X = keep.copy(); h.hands.update(hands); h.grip.update(grips); h.apart(99, 0); h.X = keep; d, p = h.deep, h.deep_pairs; worst = np.argsort(-d)[:8]; print("worst", [(round(float(d[q]), 1), h.rows[p[q, 0]]["name"], CAP[p[q, 1]][0], h.rows[p[q, 2]]["name"], CAP[p[q, 3]][0]) for q in worst])
    for i, r in enumerate(h.rows):                                   # the faces of the head and round the hole look up at the camera
        if r["name"][:3] in ("kno", "rim"):
            n = h.X[i, I["neck"]]; ahead = r["ahead"] if "ahead" in r else unit((n - h.X[i, I["chest"]]) * (.6, 1, 0) + A(0, -14, 0)); head = unit(A(0, 0, .82) - ahead * .57 + ahead * (.35 if "ahead" in r else 0)); look = unit(ahead - head * (ahead @ head)); h.X[i, I["top"]] = n + head * D0("neck", "top") * h.size[i]; h.X[i, I["face"]] = n + (head * 11 + look * 13) * h.size[i]
    bad = max(abs(np.linalg.norm(h.X[:, I[a]] - h.X[:, I[b]], axis=1) / (D0(a, b) * h.size) - 1).max() for a, b in FIX); print("in the air", [(h.rows[i]["name"], s) for (i, s), v in h.air.items() if v is not None]); print("bodies", h.n, "bones wrong by at most", bad.round(3), "seconds", round(time.time() - t0)); pickle.dump(dict(X=h.X, rows=h.rows, hands=h.hands, air={k: v for k, v in h.air.items() if v is not None}, grip=h.grip, size=h.size), open(f"{what}.pickle", "wb"))
    for n in ("across_6", "across_7", "across_8", "rim_2"): print(n, [h.X[k[n], I[q]].round().astype(int).tolist() for q in ("face", "neck", "pelvis", "an_L")])
