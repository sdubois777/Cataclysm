"""The hidden guide of the giant (never drawn) in two stances, and which corpse lies along which line of it. Centimetres, it looks toward -Y, its left is +X."""
import numpy as np
from man import P, I, unit
A = lambda *q: np.array(q, float)
STAND = dict(spine=[A(0, 36, 172), A(0, 26, 240), A(0, 6, 315), A(0, -10, 385), A(0, -26, 418)], front=A(0, -1, .25), arm_L=[A(86, -12, 370), A(176, 0, 300), A(190, -74, 196)], arm_R=[A(-86, -12, 370), A(-188, 4, 316), A(-210, -98, 220)], leg_L=[A(50, 30, 186), A(90, -16, 112), A(86, 20, 44)], leg_R=[A(-50, 30, 186), A(-86, 10, 110), A(-100, 60, 44)], hole=A(0, -62, 318), hole_way=A(0, -.74, .67), knot=A(0, -62, 500), knot_way=A(0, -.76, .46))
CREEP = dict(spine=[A(0, 175, 150), A(0, 110, 178), A(0, 30, 205), A(0, -45, 228), A(0, -95, 245)], front=A(0, -.55, -.83), arm_L=[A(84, -40, 228), A(205, -55, 215), A(212, -175, 62)], arm_R=[A(-84, -40, 228), A(-200, -95, 205), A(-190, -250, 62)], leg_L=[A(46, 165, 160), A(140, 95, 150), A(150, 190, 26)], leg_R=[A(-46, 165, 160), A(-132, 130, 155), A(-168, 235, 26)], hole=A(0, -75, 160), hole_way=A(0, -.80, -.2), knot=A(0, -98, 256), knot_way=A(0, -.76, .65))
HALF = np.array([(48, 38), (52, 42), (66, 52), (70, 42), (36, 30)], float)                              # half width and half depth of the trunk at the five points of the spine
R = {"arm": ((0, .5, 1), (19, 17, 18)), "leg": ((0, .5, 1), (30, 30, 28))}


def smooth(points, t):
    """A line without corners through the points."""
    p = np.asarray(points); n = len(p); s = np.linspace(0, 1, n); fine = np.linspace(0, 1, 101); x = np.stack([np.interp(fine, s, p[:, k]) for k in range(3)], 1)
    for _ in range(60): x[1:-1] += .5 * (x[:-2] + x[2:] - 2 * x[1:-1])
    t = np.asarray(t, float); a = np.stack([np.interp(t, fine, x[:, k]) for k in range(3)], -1); over, under = np.maximum(t - 1, 0), np.minimum(t, 0); return a + over[..., None] * (x[-1] - x[-4]) * 33 + under[..., None] * (x[3] - x[0]) * 33


def length(g, limb):
    x = smooth(g[limb], np.linspace(0, 1, 101)); return np.linalg.norm(np.diff(x, axis=0), axis=1).sum()


def surface(g, limb, t, angle, out=0.0):
    """Points on the guide at `t` along it and `angle` degrees round it (0 is the front, 90 its left), and the ways outward there."""
    t, a = np.atleast_1d(t).astype(float), np.radians(np.atleast_1d(angle).astype(float)); x = smooth(g[limb], t); go = unit(smooth(g[limb], t + .02) - smooth(g[limb], t - .02)); front = g["front"] if limb == "spine" else A(0, -1, .15); f = unit(front - go * (go @ front)[:, None]); left = np.cross(f, go) if (np.cross(f, go) @ A(1, 0, 0)).sum() > 0 else np.cross(go, f)
    if limb == "spine": s = np.linspace(0, 1, 5); w, d = np.interp(t, s, HALF[:, 0]), np.interp(t, s, HALF[:, 1])
    else: s, r = R[limb[:3]]; w = d = np.interp(t, s, r)
    c, k = np.cos(a), np.sin(a); n = unit(f * (c / d)[:, None] + left * (k / w)[:, None]); return x + f * ((d + out) * c)[:, None] + left * ((w + out) * k)[:, None], n


STATION = dict(top=0, face=11, neck=25, chest=47, pelvis=71, hip=79, kn=119, an=157, toe=166)            # how far each point lies from the crown, for a man with his legs almost straight


class Body:
    """One corpse on a line: from `t0` at its crown, `turns` degrees round the guide along its whole length, `up`: +1 its head points to the limb's root."""
    def __init__(self, name, limb, mid, angle, sweep, head=1, face=1, size=1.0, kind="thin", tint=0, lift=0.0, group=0): self.__dict__.update(locals()); self.name = name

    def lines(self, g):
        long = length(g, self.limb); z = self.size; x = np.zeros((len(P), 3)); half_ = 80 * z; k = -self.head                                    # head +1: the crown lies nearer to the start of the limb
        def at(station, side=0.0, high=0.0):
            t = self.mid + (station * z - half_) / long * (-k); a = self.angle + self.sweep * (station * z - half_) / 160 * (-k); p, n = surface(g, self.limb, t, a, self.lift); go = unit(surface(g, self.limb, t + .02, a + self.sweep * .02 * long / 160, self.lift)[0] - surface(g, self.limb, t - .02, a - self.sweep * .02 * long / 160, self.lift)[0]) * (-k); n = n - go * (n * go).sum(-1, keepdims=True); n = unit(n); f = n * self.face; left = np.cross(-go, f) * -1.0
            left = np.cross(f, go); return (p + left * side * z + n * high * z)[0], f[0], left[0]
        for n in ("top", "neck", "chest", "pelvis"): x[I[n]] = at(STATION[n])[0]
        p, f, _ = at(STATION["face"]); x[I["face"]] = p + f * 11 * z
        for s, m in (("L", 1), ("R", -1)):
            x[I["sh_" + s]] = at(33, 17 * m)[0]; x[I["hip_" + s]] = at(STATION["hip"], 8 * m)[0]; x[I["kn_" + s]] = at(STATION["kn"], 12 * m, 3 * self.face)[0]; x[I["an_" + s]] = at(STATION["an"], 9 * m)[0]; x[I["toe_" + s]] = at(STATION["toe"], 11 * m, 4 * self.face)[0]; x[I["el_" + s]] = at(38, 38 * m, 2)[0]; x[I["wr_" + s]] = at(20, 50 * m, 4)[0]
        return x


def bodies():
    """The table of the corpses: the giant's muscles."""
    rng = np.random.default_rng(4); kinds = ("thin", "heavy", "woman", "strong", "dry"); out = []; n = [0]
    def add(limb, mid, angle, sweep, head=1, face=1, **more):
        i = n[0]; n[0] += 1; k = more.pop("kind", kinds[(i * 2 + i // 5) % 5]); size = more.pop("size", {"thin": 1.06, "heavy": 1.06, "woman": .98, "strong": 1.11, "dry": 1.03}[k] * rng.uniform(.98, 1.03)); out.append(Body(f"{limb}_{i}", limb, mid, angle, sweep, head, face, size, k, (i * 3 + i // 5) % 5, **more))
    for s, m in (("L", 1), ("R", -1)):
        # smallest form: each limb a rope of two strands, upper two and lower two, each begins elsewhere
        for mid, angle, head, face in ((.30, 20, 1, 1), (.38, 195, -1, 1), (.60, 100, -1, 1)): add("arm_" + s, mid, angle * m, 110 * m, head, face)
        for mid, angle, head, face in ((.50, 0, 1, 1), (.46, 120, -1, 1), (.52, 240, 1, 1)): add("leg_" + s, mid, angle * m, 60 * m, head, face)
    for mid, angle, head, face in ((.24, 10, -1, 1), (.46, 75, 1, 1), (.36, 130, -1, -1), (.48, 190, 1, -1), (.38, 245, -1, 1), (.46, 292, 1, 1), (.20, 330, -1, 1)): add("spine", mid, angle, 66, head, face)
    # what each killed one adds, on top of it: 3 upper arms, 4 forearms (1 shoulders, 2 back and 5 the hole's busts are placed in relax.py)
    for s, m in (("L", 1), ("R", -1)):
        for mid, angle, head, face in ((.28, 100, 1, 1), (.40, -20, -1, 1)): add("arm_" + s, mid, angle * m, 90 * m, head, face, lift=25, group=3)
        for mid, angle, head, face in ((.66, 130, -1, 1), (.60, -40, 1, 1)): add("arm_" + s, mid, angle * m, 90 * m, head, face, lift=22, group=4)
    return out


def palm(g, side):
    """The end of an arm: the way it goes on, the way across the hand, the way out of its back, and where it begins."""
    a, b = smooth(g["arm_" + side], np.array((.93, 1.0))); go = unit(b - a); go = unit(go + A(0, -.10, 0)); out = unit(A(.35 if side == "L" else -.35, -1, .25)); out = unit(out - go * (out @ go)); return b, go, unit(np.cross(go, out)), out


def across(g):
    """Bodies that lie sideways, from one place over a hump to another, and the group they come with: 1 over the shoulders, 2 across the back."""
    root = lambda s: g["arm_" + s][0]; up = unit(g["spine"][3] - g["spine"][2]); back = -unit(g["front"]); c = g["spine"][3]; b = g["spine"][2]; w = A(1, 0, 0)
    return [(1, (A(54, -10, 462), A(84, -2, 434), A(152, 8, 366))), (1, (A(-54, -6, 456), A(-86, 0, 430), A(-154, 10, 370))),      # two climb up left and right and lean against his skull
            (1, (root("L") + back * 52 + up * 26 - w * 50, root("L") + back * 40 + up * 34 + w * 14, root("L") + w * 60 + up * 2 + back * 26)), (1, (root("R") + back * 56 + up * 22 + w * 52, root("R") + back * 42 + up * 32 - w * 14, root("R") - w * 64 - up * 4 + back * 30)),
            (2, (c + back * 58 + w * 74 - up * 26, c + back * 78 - up * 22, c + back * 60 - w * 74 - up * 24)), (2, (b + back * 60 - w * 70 + up * 20, b + back * 84 + up * 12, b + back * 60 + w * 70 + up * 2)), (2, (A(-76, 76, 356), A(0, 90, 366), A(78, 74, 352))), (2, (A(74, 84, 318), A(0, 96, 330), A(-76, 82, 314))),      # two lie face down across neck and nape: a hump, no legs
            (0, (A(-74, -46, 178), A(0, -64, 158), A(78, -42, 174)))]                          # one lies across between the legs


KNOT = []                                                                           # no upper bodies any more: the giant has a head of its own (head/)
FACE_UP = (0, 1, 4)                                                                # which of `across` lie on their backs, seen from head to foot
