"""The skeleton of the Nexus's approved body (shape B) and its movements.

The movements are the functions of `nexus_rig.py`; what is new here is where the bones lie and how a tentacle is laid: every tentacle keeps the
line it was built with, and a movement only turns the pieces of that line, so at rest nothing differs from the approved body.
"""
import pathlib
import sys
sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent), str(pathlib.Path(__file__).resolve().parents[1])]
import numpy as np
import nexus_b as nb
import nexus_rig as old
from field import Ball, Field, Tube, spline
from nexus_rig import CLIPS, Pose, changed, ease, mixed, pose_at  # noqa: F401
from voidling_rig import about, limb, turned

G = old.IN_GAME
OLD_WRIST = {"l": np.array(old.LEFT_ARM[-1], float), "r": np.array(old.RIGHT_ARM[-1], float)}
BONES_IN = {"floor": 6, "front": 6, "thin": 5, "back": 4, "lip": 3}
PETALS, DEPTHS = 8, (0.0, 44.0)


class Many:
    """Several volumes that are asked as one; what is added or cut away goes into the one named by `now`."""

    def __init__(self, main):
        self.parts, self.now, self.step, self.far = {"body": main}, "body", main.step, main.far

    def add(self, shape, *a, **k):
        # the two horns of flesh on the elbows are set down after the arms: they belong to them
        elbow = self.now == "body" and isinstance(shape, Tube) and len(shape.p) == 9 and abs(shape.p[0][0]) > 200
        self.parts[f"arm_{'lr'[int(shape.p[0][0] < 0)]}" if elbow else self.now].add(shape, *a, **k); return self
    def cut(self, *a, **k): self.parts[self.now].cut(*a, **k); return self

    def each(self, points):
        out = []
        for f in self.parts.values():
            q, hi = np.asarray(points, float), f.low + (f.size - 1) * f.step
            outside = np.linalg.norm(q - np.clip(q, f.low, hi), axis=-1)
            out.append(f.at(q) + outside)
        return np.stack(out)

    def at(self, points): return self.each(points).min(0)
    slope, hit, shade = Field.slope, Field.hit, Field.shade


class SplitBody(nb.Body):
    """The approved body with every tentacle that lies on the floor as a volume of its own, so that no skin hangs between two of them when they move."""

    def __init__(self, step):
        super().__init__(step)
        self.f, self.rows = Many(self.f), []

    def limb(self, name, points, wide, kind, make):
        p = np.array([q[:3] for q in points], float)
        self.f.parts[name] = Field(np.maximum(p.min(0) - wide, (-272, -236, -8)), np.minimum(p.max(0) + wide, (272, 236, 424)), self.f.step, far=60)
        self.f.now = name
        make()
        self.f.now = "body"

    def bundle(self, points, radii, seed):
        k = sum(r[0] == "floor" for r in self.rows) + 1
        self.limb(f"floor_{k}", points, 62, "floor", lambda: super(SplitBody, self).bundle(points, radii, seed))
        line = spline(points, 56); r = np.interp(np.linspace(0, 1, 56), np.linspace(0, 1, len(radii)), radii)
        self.rows.append(("floor", f"floor_{k}", line, r * 1.05))

    def front(self, points, thick, turn, curl):
        k = len(self.runners) + 1
        self.limb(f"front_{k}", points, thick * 5 + 12, "front", lambda: super(SplitBody, self).front(points, thick, turn, curl))
        line, r = self.runners[-1]
        self.rows.append(("front" if thick > 14 else "thin", f"front_{k}", line, r))

    def arm(self, points, radii, *a, **k):
        name = f"arm_{'lr'[int(points[0][0] < 0)]}"; got = []
        self.limb(name, [*points, (points[-1][0], points[-1][1], -8), (points[2][0], points[2][1] + 70, points[2][2] + 80)], 62, "arm", lambda: got.append(super(SplitBody, self).arm(points, radii, *a, **k)))
        return got[0]

    def head(self, root, points, thick, end=None, torn=False):
        root = np.array(root, float); k = sum(r[0] == "back" for r in self.rows) + 1; line = spline([root] + [root + np.array(p, float) for p in points], 44)
        self.f.add(Tube(line[:15], np.interp(np.linspace(0, 1, 15), (0, 0.55, 1), (1.7, 1.12, 0.45)) * thick), 14)          # a stump that stays in the skin of the hump
        self.limb(f"back_{k}", line, thick * 3.2 + 10, "back", lambda: super(SplitBody, self).head(root, points, thick, end, torn))
        self.rows.append(("back", f"back_{k}", line, np.linspace(1.35, 0.95, 44) * thick))

    def drips(self, count=8, long=(40, 95), seed=1):
        super().drips(count, long, seed)
        rng = np.random.default_rng(seed)
        for k, turn in enumerate(np.linspace(np.pi * 1.12, np.pi * 1.88, count)):
            p, fall = old.lip(turn, 1.06, 4), rng.uniform(*long)
            line = spline([p + nb.nx.BACK * 6, p + nb.nx.OUT * 9, p + nb.nx.OUT * 13 - (0, 0, fall * 0.4), p + nb.nx.OUT * 4 + (rng.uniform(-18, 18), 0, -fall)], 14)
            r = np.linspace(rng.uniform(6, 9), 1.6, 14)
            self.rows.append(("lip", f"lip_{k + 1}", line, r, turn))

    def small_mouth(self, at, towards, size):
        p, _ = self.f.hit(at, towards, 300)
        was, self.f.now = self.f.now, list(self.f.parts)[int(self.f.each(p[None])[:, 0].argmin())]
        super().small_mouth(at, towards, size)
        self.f.now = was


def built(step):
    keep, nb.Body = nb.Body, SplitBody
    try: return nb.build(step)
    finally: nb.Body = keep


def cut_even(line, shares):
    far = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    return np.stack([np.interp(np.asarray(shares) * far[-1], far, line[:, k]) for k in range(3)], 1)


class Rig:
    def __init__(self, s):
        self.s, self.rows, (self.mouth, self.out, self.back, self.wide, self.high) = s, {}, (nb.nx.MOUTH, nb.nx.OUT, nb.nx.BACK, nb.nx.WIDE, nb.nx.HIGH)
        j = {"root": (None, (0, 0, 0)), "turn": ("root", (0, 0, 2)), "trunk_1": ("turn", (0, 40, 40)), "trunk_2": ("trunk_1", (0, 38, 84)), "trunk_3": ("trunk_2", (0, 34, 124)),
             "chest": ("trunk_3", (0, 30, 160)), "hump": ("chest", (0, 62, 214))}
        side = old.SIDE
        for d, deep in enumerate(DEPTHS):
            for k in range(PETALS):
                a, share = 2 * np.pi * k / PETALS, (1.0, 0.66)[d]
                j[f"mouth_{d + 1}_{k + 1}"] = ("chest", self.mouth + share * (self.wide * np.cos(a) * side + self.high * np.sin(a) * self.back) - deep * self.out)
        self.fingers = {}
        for n, x in enumerate("lr"):
            p = np.array(nb.ARMS[n], float)
            j[f"upperarm_{x}"], j[f"lowerarm_{x}"], j[f"hand_{x}"] = ("chest", p[0]), (f"upperarm_{x}", p[2]), (f"lowerarm_{x}", p[5])
            mine = [c for c in s.claws if (c[0][0] > 0) == (x == "l")]; self.fingers[x] = []
            for k, (end, go, size) in enumerate(mine):
                flat = np.linalg.norm((end - p[5])[:2])
                j[f"finger_{k + 1}_1_{x}"] = (f"hand_{x}", p[5] + go * 8 + (0, 0, 4)); j[f"finger_{k + 1}_2_{x}"] = (f"finger_{k + 1}_1_{x}", p[5] + go * flat * 0.55 + (0, 0, 14))
                self.fingers[x].append((go, end, size))
        for row in s.rows:
            kind, name, line, r = row[:4]; count = BONES_IN[kind]
            above = {"floor": "trunk_1", "front": "trunk_1", "thin": "trunk_1", "back": "hump"}.get(kind) or f"mouth_1_{round(row[4] / (2 * np.pi) * PETALS) % PETALS + 1}"
            shares = np.linspace(0, 1, count + 1) ** 0.9; at = cut_even(line, shares)
            for k in range(count):
                j[f"{name}_{k + 1}"] = (above, at[k]); above = f"{name}_{k + 1}"
            self.rows[name] = dict(kind=kind, line=line, r=r, shares=shares, at=at, fine=cut_even(line, np.linspace(0, 1, 25)), luck=np.random.default_rng(len(self.rows) + 40).random(4))
        g = s.great[0]; self.eye = g
        j["eye_great"] = ("chest", g.c); j["lid_up"], j["lid_low"] = ("chest", g.c), ("chest", g.c)
        for k, (p, n, size, _) in enumerate(s.eyes):
            j[f"eye_{k + 1}"] = (None, p - n * size * 0.6)          # its parent is found from the skin round it
        self.place = {n: np.array(at, float) for n, (_, at) in j.items()}
        self.parent = {n: p for n, (p, _) in j.items()}
        self._shapes()
        some = [f"eye_{k + 1}" for k in range(len(s.eyes))]
        for n, (p, *_) in zip(some, s.eyes, strict=False): names, row = self.at_place(p); self.parent[n] = names[int(row.argmax())]
        self.names = tuple(self.parent)

    # what hangs on which bone ----------------------------------------------------------------------------------------

    def _shapes(self):
        _s, shapes = self.s, []
        trunk = [Ball((0, 34, 90), (104, 84, 84)), Ball((0, 22, 172), (156, 112, 74), (-14, 0, 0)), Ball((56, 60, 226), (88, 76, 50), (-16, 16, 0)), Ball((-74, 44, 210), (72, 70, 46), (-10, -16, 0)), Ball(self.eye.c, 52.0)]
        shapes.append(("trunk", lambda p: np.min([t(p) for t in trunk], 0)))
        for n, x in enumerate("lr"):
            shapes.append((f"arm_{x}", Tube(spline(nb.ARMS[n], 30), np.interp(np.linspace(0, 1, 30), np.linspace(0, 1, 6), ((50, 46, 31, 36, 34, 25), (38, 32, 22, 27, 30, 23))[n]))))
        for name, row in self.rows.items(): shapes.append((name, Tube(row["line"][::2], row["r"][::2])))
        self.shapes = shapes

    def along(self, line, p):
        """How far along a line, 0 to 1, the nearest place to each point is."""
        out = np.empty(len(p)); s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]; s /= s[-1]
        for a in range(0, len(p), 20000):
            q = p[a:a + 20000]; best = np.full(len(q), 1e9)
            for k in range(len(line) - 1):
                b, go = line[k], line[k + 1] - line[k]; t = np.clip((q - b) @ go / (go @ go), 0, 1); d = ((q - b - t[:, None] * go) ** 2).sum(1); m = d < best
                best[m] = d[m]; out[a:a + 20000][m] = (s[k] + t * (s[k + 1] - s[k]))[m]
        return out

    def weights(self, p, part=None, tau=5.0):
        """Names, and for each point the share of each. `part`: the points belong to that one tentacle."""
        p = np.asarray(p, float); names = [n for n in self.parent if not n.startswith("eye_") or n == "eye_great"]; at = {n: k for k, n in enumerate(names)}; w = np.zeros((len(p), len(names)))
        if part and part != "body": groups, share = [part], np.ones((len(p), 1))
        else:
            shapes = [(n, f) for n, f in self.shapes if n == "trunk" or n.startswith("lip")]; d = np.stack([f(p) for _, f in shapes], 1); groups = [n for n, _ in shapes]
            share = np.exp(-np.clip((d - d.min(1, keepdims=True)) / tau, 0, 40)); share /= share.sum(1, keepdims=True)
        for g, much in zip(groups, share.T, strict=False):
            if g == "trunk":
                x, y, z = p.T; steps = [("trunk_1", None), ("trunk_2", ease((z - 62) / 44)), ("trunk_3", ease((z - 104) / 40)), ("chest", ease((z - 142) / 36))]; left = np.ones(len(p)); got = []
                for n, up in reversed(steps[1:]): got.append((n, left * up)); left = left * (1 - up)
                got.append(("trunk_1", left)); hump = ease((z - 190 + 0.35 * (y - 40)) / 60) * ease((y + 10) / 60)
                for n, a in got: w[:, at[n]] += much * a * (1 - hump)
                w[:, at["hump"]] += much * hump
            elif g.startswith("arm"):
                x = g[-1]; line = spline(nb.ARMS["lr".index(x)], 60); t = self.along(line, p); elbow, wrist, first = 0.36, 0.93, ease(t / 0.10); a, b = ease((t - elbow) / 0.14 + 0.5), ease((t - wrist) / 0.10 + 0.5)
                w[:, at["chest"]] += much * (1 - first)
                for n, a_ in ((f"upperarm_{x}", first * (1 - a)), (f"lowerarm_{x}", first * a * (1 - b)), (f"hand_{x}", first * a * b)): w[:, at[n]] += much * a_
            else:
                row = self.rows[g]; t = self.along(row["line"], p); ends = row["shares"][:-1]; on = np.stack([np.ones(len(p)), *(ease((t - e) / 0.16 + 0.5) for e in ends[1:])], 1); mine = on.copy(); mine[:, :-1] -= on[:, 1:]
                root = 1 - ease(t / 0.08 + 0.35)
                for k in range(len(ends)): w[:, at[f"{g}_{k + 1}"]] += much * mine[:, k] * (1 - root)
                w[:, at[self.parent[f"{g}_1"]]] += much * root
        # the fingers: past the wrist each point goes with the finger it is nearest to
        for x in "lr":
            hand = w[:, at[f"hand_{x}"]].copy(); wrist = self.place[f"hand_{x}"]
            if hand.max() < 0.01: continue
            tubes = np.stack([Tube((wrist, self.place[f"finger_{k + 1}_2_{x}"], end), (13, 11, 7))(p) for k, (go, end, _) in enumerate(self.fingers[x])], 1); near = np.exp(-np.clip((tubes - tubes.min(1, keepdims=True)) / 2.5, 0, 40)); near /= near.sum(1, keepdims=True)
            for k, (go, end, _) in enumerate(self.fingers[x]):
                far = (p - wrist)[:, :2] @ go[:2]; knuckle, knee = ease((far - 4) / 12), ease((far - np.linalg.norm((end - wrist)[:2]) * 0.55 + 4) / 8)
                part_ = hand * near[:, k] * knuckle; w[:, at[f"finger_{k + 1}_1_{x}"]] += part_ * (1 - knee); w[:, at[f"finger_{k + 1}_2_{x}"]] += part_ * knee; w[:, at[f"hand_{x}"]] -= part_
        if not part or part == "body":
            old.MOUTH, old.OUT, old.BACK, old.WIDE, old.HIGH = self.mouth, self.out, self.back, self.wide, self.high
            n, m = old.mouth_shares(p); drip = sum(w[:, at[q]] for q in names if q.startswith("lip_")); m = m * (1 - drip)[:, None]; w *= (1 - m.sum(1))[:, None]
            for k, q in enumerate(n): w[:, at[q]] += m[:, k]
            # THE LIDS of the great eye: the skin right before the ball, above and below its slit
            g = self.eye; off = (p - g.c) / g.r; far = np.linalg.norm(off, axis=1); n_ = self.lid_axes()[2]
            on = ease((off @ n_ - 0.25) / 0.35) * (1 - ease((far - 1.16) / 0.22)); up = ease((off @ self.lid_axes()[1]) / 0.16 + 0.5)
            w *= (1 - on)[:, None]; w[:, at["lid_up"]] += on * up; w[:, at["lid_low"]] += on * (1 - up)
        w = np.clip(w, 0, None); most = np.sort(w, 1)[:, -4][:, None]; w[w < most] = 0
        return names, w / w.sum(1, keepdims=True)

    def at_place(self, p):
        """The shares of one place on the skin, from the volume it lies on: for whatever is set on it whole."""
        part = list(self.s.f.parts)[int(self.s.f.each(np.asarray(p, float)[None])[:, 0].argmin())]; names, w = self.weights(np.asarray(p, float)[None], part); w = w[0]
        for lid in ("lid_up", "lid_low"): w[names.index("chest")] += w[names.index(lid)]; w[names.index(lid)] = 0          # what is set on the skin does not ride on a lid
        return names, w

    def lid_axes(self):
        """Along the slit, upward across it, and the way the great eye looks."""
        return self.eye.m[:, 0], self.eye.m[:, 1], self.eye.m[:, 2]

    # the posture -------------------------------------------------------------------------------------------------------

    def solve(self, pose: Pose):
        """The lower lip never goes into the floor, nor into the tentacles that are drawn in under it: where a movement would bring it there, the chest is held higher."""
        bones = self._solve(pose)
        held = float(ease((pose.rise + 112) / 48))                       # dying, it sinks into the floor, and nothing holds it any more
        if held > 0:
            first = pose.rise
            for _ in range(3):
                low = min(bones[f"mouth_1_{k + 1}"][1][2] for k in range(PETALS)); want = 24 + 38 * float(np.clip(-pose.reach, 0, 1))
                if low >= want - 0.5: break
                pose = changed(pose, rise=pose.rise + (want - low)); bones = self._solve(pose)
            if held < 1 and pose.rise != first: bones = self._solve(changed(pose, rise=first + held * (pose.rise - first)))
        return bones

    def _solve(self, pose: Pose):
        P, up_ = self.place, self.parent
        turn, place = {"root": np.eye(3), "turn": np.eye(3)}, {"root": np.zeros(3), "turn": P["turn"].copy()}

        def hang(name, own, shift=0.0):
            a = up_[name]; turn[name] = turn[a] @ own; place[name] = place[a] + turn[a] @ (P[name] - P[a]) + shift

        bend, more = np.asarray(pose.trunk, float) * (0.72 if pose.trunk[0] < 0 else 0.42, 0.8, 1.0), np.asarray(pose.chest, float) * (0.8 if pose.chest[0] < 0 else 0.45, 0.8, 0.8)          # its mouth is low and far in front: it bows less than the first body did
        for name, share, rises in (("trunk_1", 0.10, 0.05), ("trunk_2", 0.35, 0.30), ("trunk_3", 0.35, 0.35), ("chest", 0.20, 0.30)):
            hang(name, turned(*(share * bend + (more if name == "chest" else 0))), np.array((0, -rises * pose.forward, rises * pose.rise)))          # its front is -Y
        hang("hump", turned(*pose.hump))
        for d in range(2):
            for k in range(PETALS):
                a, name = 2 * np.pi * k / PETALS, f"mouth_{d + 1}_{k + 1}"; inward = -(self.wide * np.cos(a) * old.SIDE + self.high * np.sin(a) * self.back) * (1.0, 0.66)[d]; shut = pose.mouth[d]
                # THE JAWS CLOSE from above and below far more than from the sides
                goes = inward * np.where(shut > 0, 0.30 + 0.38 * abs(np.sin(a)), 0.30) * shut + self.out * (9 * max(shut, 0) if d == 0 else 5 * max(shut, 0))
                turn[name] = turn["chest"] @ about(np.cross(self.out, -inward), -24 * shut); place[name] = place["chest"] + turn["chest"] @ (P[name] + goes - P["chest"])
        for n, s in enumerate("lr"):
            u, w, h = f"upperarm_{s}", f"lowerarm_{s}", f"hand_{s}"; hang(u, np.eye(3))
            given = np.asarray(getattr(pose, h), float); near = np.exp(-(np.linalg.norm(given - OLD_WRIST[s]) / 150) ** 2); target = given + (P[h] - OLD_WRIST[s]) * near
            # ITS FOREARM IS TWICE AS LONG AS ITS UPPER ARM, so a hand that passes close to the shoulder would throw the elbow about: it goes round in front instead
            way = target - place[u]; d = np.linalg.norm(way); most = 26 * np.logaddexp(d / 26, 232 / 26); target = place[u] + way / d * (d + (most - d) * float(ease(np.linalg.norm(target - P[h]) / 110)))
            elbow = P[w] - (P[u] + P[h]) / 2; elbow = elbow / np.linalg.norm(elbow); high = float(ease(np.hypot(max(target[2] - P[h][2] - 10, 0) / 150, max(P[h][1] - target[1] - 15, 0) / 120))); elbow = elbow * (1 - high) + np.array(((1, -1)[n], 0.45, 0.10)) * high          # a hand that goes up past the shoulder turns the elbow outward first
            elbow = elbow * (1 - pose.elbows) + np.array(((1, -1)[n], 0.15, 0.35)) * pose.elbows                      # braced, the elbows stand out to the sides
            turn[u], turn[w] = limb(place[u], target, P[w] - P[u], P[h] - P[w], turn["chest"] @ elbow)
            place[w] = place[u] + turn[u] @ (P[w] - P[u]); place[h] = place[w] + turn[w] @ (P[h] - P[w])
            turn[h] = turned(0, 0, 0.7 * (pose.trunk[2] + pose.chest[2])) @ turned(pose.hands[n], 0, 0)
            for k, (go, _, _) in enumerate(self.fingers[s]):
                closes = about(np.cross((0, 0, 1.0), go), pose.fingers[n]); hang(f"finger_{k + 1}_1_{s}", closes); hang(f"finger_{k + 1}_2_{s}", closes)
        self._tentacles(pose, turn, place)
        side, _, _ = self.lid_axes(); great, rest = pose.eyes
        hang("eye_great", np.eye(3)); hang("lid_up", about(side, 34 * (1 - great))); hang("lid_low", about(side, -30 * (1 - great)))
        for k, (_, n, _, _) in enumerate(self.s.eyes):
            q = np.cross((0, 0, 1.0), n); hang(f"eye_{k + 1}", about(q, -72 * (1 - rest)))          # a small eye shuts by rolling up under its lid
        spin = turned(0, 0, pose.spin)
        return {name: (np.eye(3), np.zeros(3)) if name == "root" else (spin @ turn[name], spin @ place[name]) for name in self.names}

    def _tentacles(self, pose, turn, place):
        for n, (name, row) in enumerate(self.rows.items()):
            fine, kind, luck, above = row["fine"], row["kind"], row["luck"], self.parent[f"{name}_1"]; step = np.diff(fine, axis=0); long = np.linalg.norm(step, axis=1); s = (np.arange(len(step)) + 0.5) / len(step)
            if kind in ("floor", "front", "thin"):
                goes, up = old.grip(pose.round + (n % 3) / 3, pose.turns) if pose.turns else (0.0, 0.0); reach, lift = pose.reach - (0.3 if kind == "floor" else 0.0) * up, (pose.lift + 34 * up) * (1.0 if kind == "floor" else 0.12)
                thick = np.interp(s, np.linspace(0, 1, len(row["r"])), row["r"]); start = place[above] + turn[above] @ (fine[0] - self.place[above]); here, line = start.copy(), [start.copy()]
                whole = long.sum(); r0 = np.hypot(*fine[0][:2]); stretch = 1 + max(reach, 0) * max((old.MARK * 0.95 - r0) / (whole * 0.90) - 1, 0); way = np.sign(np.cross(fine[4][:2], fine[-4][:2])) or 1.0; np.arctan2(fine[6][1], fine[6][0])
                for k in range(len(step)):
                    r = max(np.hypot(*here[:2]), 1); u = np.array((*here[:2], 0)) / r; v = np.array((-u[1], u[0], 0)); m = (fine[k] + fine[k + 1]) / 2; r_ = max(np.hypot(*m[:2]), 1); u_ = np.array((*m[:2], 0)) / r_; v_ = np.array((-u_[1], u_[0], 0)); g = step[k] / long[k]
                    go = (g @ u_) * u + (g @ v_) * v + np.array((0, 0, g[2]))                                      # as it was built, but round from where it is now
                    if reach < 0:
                        want = (old.NOBODY_STANDS if kind == "floor" else 92) - thick[k] - 3; o = float(np.clip((want - r) / 24, -0.75, 0.9)); steer = o * u + way * np.sqrt(1 - o * o) * v; much = min(-reach, 1) * ease((r - want + 26) / 26) * ease(s[k] / 0.25); go = go * (1 - much) + steer * much
                    elif reach > 0:
                        steer = u + 0.10 * way * v; much = min(reach, 1) * ease(s[k] / 0.12); go = go * (1 - much) + (steer - (0, 0, 0.12 * (here[2] > thick[k] + 4))) * much
                    go = go + v * pose.crawl * 0.16 * np.sin(pose.phase + 6.28 * luck[3] - 4 * s[k]) * ease(s[k] / 0.3)
                    here = here + go / np.linalg.norm(go) * long[k] * stretch; lift * (0.55 + 0.45 * luck[1])
                    here[2] = max(here[2], thick[k] * 0.72); line.append(here.copy())
                line = np.array(line); line[1:, 2] += lift * (0.55 + 0.45 * luck[1]) * np.linspace(0, 1, len(step)) ** 1.3
                if kind != "floor":
                    # NOTHING OF THEM STANDS IN THE THROAT: what would be in it is held under it
                    t, b = turn["chest"], place["chest"]; q = (line - b) @ t + self.place["chest"] - self.mouth; d, x, y = -(q @ self.out), q @ old.SIDE, q @ self.back; h = np.interp(d, (-30, 0, 30, 56, 82, 106, 128, 200), (1.1, 0.98, 0.80, 0.62, 0.48, 0.36, 0.30, 0.2)); k_ = np.interp(np.linspace(0, 1, len(line)), np.linspace(0, 1, len(row["r"])), row["r"])
                    over = y + self.high * h * np.sqrt(np.clip(1 - (x / (self.wide * h * 1.25)) ** 2, 0, 1)) + k_ + 16; over = np.where((np.abs(x) < self.wide * h * 1.25) & (d > -40), np.clip(over, 0, None), 0) * ease(np.arange(len(line)) / 5.0); over = np.convolve(np.pad(over, 2, "edge"), np.ones(5) / 5, "valid")
                    line = line - over[:, None] * (t @ self.back); line[:, 2] = np.maximum(line[:, 2], k_ * 0.72)
                if pose.turns: share = ease(np.arange(len(line)) / 8.0); line = np.stack([turned(0, 0, goes * one) @ p for one, p in zip(share, line, strict=False)])
            elif kind == "back":
                here = place[above] + turn[above] @ (fine[0] - self.place[above]); line = [here.copy()]; pull_to = place["chest"] + turn["chest"] @ (self.mouth + self.out * 60 - self.place["chest"])
                for k in range(len(step)):
                    g = turn[above] @ (step[k] / long[k]); across = np.cross(g, (0.2, 0.1, 1)); across /= np.linalg.norm(across); a = pose.phase + 6.28 * luck[2] - 3 * s[k]
                    go = g + (across * 0.55 * np.sin(a) + np.array((0, 0, 0.30 * np.sin(a * 1.0 + 1.3 + luck[0])))) * pose.wave * s[k] + np.array((0, 0, 1.1 * pose.up * s[k]))
                    if pose.to_mouth: q = pull_to - here; go = go + pose.to_mouth * 1.3 * s[k] * q / max(np.linalg.norm(q), 20)
                    here = here + go / np.linalg.norm(go) * long[k]; line.append(here.copy())
                line = np.array(line)
            else:
                here = place[above] + turn[above] @ (fine[0] - self.place[above]); line = [here.copy()]; out = turn["chest"] @ self.out
                for k in range(len(step)):
                    go = step[k] / long[k] + out * pose.lips * 1.1 * ease(s[k] / 0.3) + np.array((0.45 * np.sin(pose.phase + 6 * luck[0] - 2 * s[k]) * (0.2 + pose.wave), 0, 0)) * s[k]
                    here = here + go / np.linalg.norm(go) * long[k]; here[2] = max(here[2], 3); line.append(here.copy())
                line = np.array(line)
            at = cut_even(line, row["shares"]); count = BONES_IN[kind]
            for k in range(count):
                b = f"{name}_{k + 1}"; turn[b], place[b] = old.onto(row["at"][k + 1] - row["at"][k], at[k + 1] - at[k]), at[k]

    def moved(self, p, names, share, bones, away=None):
        t, q = np.stack([bones[n][0] for n in names]), np.stack([bones[n][1] - bones[n][0] @ self.place[n] for n in names]); m = np.einsum("pb,bij->pij", share, t); out = np.einsum("pij,pj->pi", m, p) + share @ q
        return out if away is None else (out, np.einsum("pij,pj->pi", m, away))
