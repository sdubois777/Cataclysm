"""Bone and grave linen, look 6 of the worn gear: what the bones are tied on. The close leather coat, the leather under the shawl, and the linen.

Runs inside Blender. Lengths are centimetres, front -Y, left +X.

THE COAT HAS A NET OF ITS OWN. The body is turned into a field of distances (`Field`), its creases are bridged as leather bridges them (`closed`),
and the coat is the surface a few millimetres outside (`Coat`), cut along functions (`cut_out`) whose zero is the edge: hem, wrist, collar, the
open front. Seams are functions too: the surface sinks along their zero and the stitches stand beside it.

THE LINEN FALLS (`player_leather.drape`): three layers a shoulder, sewn round the neck, and the loose strips of the legs. What is torn is a function
of the place in the cloth (`player_bone.torn`, `torn_strip`), so that the edges can be made fine after the fall.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import player_bone as bones  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_mail_laid as ml  # noqa: E402
import player_shell as ps  # noqa: E402
from player_bone import bump, eased, quiet, quiet3, tree_of, unit  # noqa: E402

try:
    from mathutils import Vector
except ImportError:
    Vector = None

#: heights and measures by sex: `belt` the cord's middle, `hem` of the coat, `ribs` (the first pair's height at the spine, the way to the next),
#: `open` how far down the front is open
PLAN = {"Man": {"belt": 98.5, "hem": 93.5, "ribs": (146.3, 6.6), "open": 106.0},
        "Woman": {"belt": 103.0, "hem": 98.0, "ribs": (145.3, 6.25), "open": 110.0}}
LIFT = 0.50                         # the coat off the (bridged) skin
NECK = np.array([0.0, 1.5])         # the neck's axis, from above


class Person(pb.Body):
    """The middle body with the head nearly all faces share (ManB, WomanB), and with its trees."""

    def __init__(self, bodies, heads, sex):
        super().__init__(pb.NEW_MAN if sex == "Man" else bodies, sex, "Middle")
        told, n = np.load(pathlib.Path(heads) / f"head_{sex}.npz"), self.of_body
        self.corners = np.vstack([self.corners[:n], told["points"]])
        self.faces = np.vstack([self.faces[(self.faces < n).all(1)], told["faces"] + n])
        self.weights = np.vstack([self.weights[:n], told["weights"]])
        self.arm = self.held(pb.ARM)
        self.normals = pb.normals_of(self.corners, self.faces)
        self.skin_tree = tree_of(self.corners, self.faces)


class Kit(bones.Kit):
    """All parts with the slot each belongs to."""

    slot = "CHEST"

    def add(self, name, kind, points, faces, marks=None, place=None, closed=False, side=1):
        if side < 0:
            points, faces = np.asarray(points, float) * (-1, 1, 1), np.asarray(faces)[:, ::-1]
        super().add(name, kind, points, faces, marks, place, closed)
        self.parts[name]["slot"] = self.slot


# ---------------------------------------------------------------- fields


class Field:
    """A room of distances on a net of `step` cm."""

    def __init__(self, low, high, step):
        self.low, self.step = np.asarray(low, float), step
        self.shape = tuple(np.ceil((np.asarray(high, float) - self.low) / step).astype(int) + 1)

    def of(self, points, faces, half):
        """How far each place lies from a closed net, below 0 inside; nowhere more than `half` cm."""
        import openvdb

        q = ((np.asarray(points, float) - self.low) / self.step).astype(np.float32)
        faces = np.asarray(faces, np.uint32)
        grid = openvdb.FloatGrid.createLevelSetFromPolygons(q, halfWidth=half / self.step, **{"triangles" if faces.shape[1] == 3 else "quads": faces})
        out = np.full(self.shape, half / self.step, np.float32)
        grid.copyToArray(out)
        return out * self.step

    def surface(self, d, level=0.0):
        import openvdb

        grid = openvdb.FloatGrid(9.0 + level / self.step)
        grid.copyFromArray(np.clip(d / self.step, -9 + level / self.step, 9 + level / self.step).astype(np.float32))
        p, faces = grid.convertToQuads(level / self.step)
        faces = faces.astype(int)
        p = p * self.step + self.low
        return p, faces if bones_outward(p, faces) else faces[:, ::-1]

    def bridged(self, d, wide):
        """Every crease narrower than twice `wide` filled, as a stiff skin over it would."""
        p, faces = self.surface(np.minimum(d, wide + 2 * self.step), wide)
        return self.of(p, faces, wide + 4 * self.step) + wide

    def read(self, d, p):
        q = np.clip((p - self.low) / self.step, 0, np.array(self.shape) - 1.001)
        i = q.astype(int)
        a = q - i
        out = 0.0
        for c in np.ndindex(2, 2, 2):
            out = out + d[i[:, 0] + c[0], i[:, 1] + c[1], i[:, 2] + c[2]] * np.prod([a[:, k] if c[k] else 1 - a[:, k] for k in range(3)], axis=0)
        return out


def blurred(d, far):
    k = np.exp(-0.5 * (np.arange(-int(3 * far), int(3 * far) + 1) / far) ** 2)
    k /= k.sum()
    for axis in range(3):
        n = len(k) // 2
        wide = np.pad(d, [(n, n) if a == axis else (0, 0) for a in range(3)], mode="edge")
        d = sum(w * wide[tuple(slice(i, i + d.shape[a]) if a == axis else slice(None) for a in range(3))] for i, w in enumerate(k))
    return d


def bones_outward(p, faces):
    a, b, c, d = (p[faces[:, k]] for k in range(4))
    return (np.cross(c - a, d - b) * a).sum() > 0               # the enclosed room, whatever its shape


def cut_body(body, low=84.0, top=159.0):
    """The body without legs, hands and head, its openings closed: (points, triangles)."""
    p, faces = body.corners, body.faces
    over = np.zeros(len(p), bool)
    for tail in ("_l", "_r"):
        hand, fore = body.at["hand" + tail], unit(body.at["hand" + tail] - body.at["lowerarm" + tail])
        over |= ((p - hand) @ fore > 1.0) & (np.abs(p[:, 0]) > 30)
    lean = p[:, 2] - 0.35 * (p[:, 1] - 1.5)          # the neck is cut aslant, under the chin and up at the nape
    keep = (p[:, 2] > low) & (lean < top) & ~over
    faces = faces[keep[faces].all(1)]
    used, faces = np.unique(faces, return_inverse=True)
    q = p[used]
    _, first, back = np.unique(np.round(q / 0.02).astype(int), axis=0, return_index=True, return_inverse=True)
    q, faces = q[first], back.ravel()[faces.reshape(-1, 3)]
    e = np.vstack([faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 0]]])
    key = np.sort(e, 1) @ np.array([len(q) + 1, 1])
    _, where, times = np.unique(key, return_index=True, return_counts=True)
    open_ = e[where[times == 1]]
    at = q[open_].mean(1)
    centres = [(at[:, 2] < low + 6) & (at[:, 0] > 0), (at[:, 2] < low + 6) & (at[:, 0] <= 0), (at[:, 2] > top - 12) & (np.abs(at[:, 0]) < 15), at[:, 0] > 35, at[:, 0] < -35]
    for own in centres:
        if own.any():
            q = np.vstack([q, at[own].mean(0)])
            faces = np.vstack([faces, np.column_stack([open_[own][:, ::-1], np.full(own.sum(), len(q) - 1)])])
    return q, faces


def cut_out(p, faces, keep):
    """The part of a net where `keep(points)` is above 0, its edge moved onto the 0: (points, faces, which points are at the edge)."""
    d = keep(p)
    on = d[faces].mean(1) > 0
    kept, gone = faces[on], faces[~on]
    edge = np.intersect1d(kept, gone)
    q, e = p[edge].copy(), 0.02
    for _ in range(5):
        now = keep(q)
        slope = np.stack([(keep(q + e * np.eye(3)[k]) - keep(q - e * np.eye(3)[k])) / (2 * e) for k in range(3)], 1)
        q -= np.clip((now / np.maximum((slope**2).sum(1), 0.1))[:, None] * slope, -0.15, 0.15)
    p = p.copy()
    p[edge] = q
    used, kept = np.unique(kept, return_inverse=True)
    return p[used], kept.reshape(-1, 4), np.isin(used, edge)


def loops_of(faces):
    """The open edges of a net as closed rows of points."""
    e = np.vstack([faces[:, [k, (k + 1) % 4]] for k in range(4)])
    key = np.sort(e, 1)
    _, where, times = np.unique(key, axis=0, return_index=True, return_counts=True)
    after = {}
    for a, b in e[where[times == 1]]:
        after.setdefault(int(a), []).append(int(b))
    out = []
    while after:
        start = next(iter(after))
        row, at = [start], start
        while at in after:
            following = after[at].pop()
            if not after[at]:
                del after[at]
            if following == start:
                break
            row.append(following)
            at = following
        if len(row) > 12:
            out.append(row)
    return out


def evened(line, turns, closed=True):
    line = np.array(line, float)
    for _ in range(turns):
        if closed:
            line = 0.25 * np.roll(line, 1, 0) + 0.5 * line + 0.25 * np.roll(line, -1, 0)
        else:
            line[1:-1] = 0.25 * line[:-2] + 0.5 * line[1:-1] + 0.25 * line[2:]
    return line


def border(kit, name, kind, p, faces, normals, radius=0.20, least=14.0):
    """A sewn-on narrow band round every open edge."""
    for k, row in enumerate(loops_of(faces)):
        line = evened(p[row], 4)
        long = np.linalg.norm(np.roll(line, -1, 0) - line, axis=1)
        if long.sum() < least:
            continue
        run = np.concatenate([[0], np.cumsum(long)])
        at = np.linspace(0, run[-1], int(run[-1] / 0.25))[:-1]
        ring = np.vstack([line, line[:1]])
        line = np.stack([np.interp(at, run, ring[:, c]) for c in range(3)], 1)
        out = np.vstack([normals[row], normals[row[:1]]])
        out = unit(np.stack([np.interp(at, run, out[:, c]) for c in range(3)], 1))
        r = radius * (1 + 0.15 * quiet(at / 1.7, 0, 31 + k))
        kit.add(f"{name}{k}", kind, *ml.rod(line - out * 0.03, r, True, 10))


def ridges(v, sharp=2.4):
    """Folds out of slow numbers: a crest where they pass through 0."""
    return np.clip(1 - np.abs(v) * sharp, 0, 1) ** 1.5


class Arm:
    """Where a point lies on the arm of its side: `s` cm along from the joint, `turn` round it (0 outward and up, + to the back), `hole` cm outside the armhole."""

    def __init__(self, body, p):
        side = np.where(p[:, 0] >= 0, 1.0, -1.0)
        q = p * np.stack([side, 0 * side + 1, 0 * side + 1], 1)
        joint, elbow, hand = (body.at[k] for k in ("upperarm_l", "lowerarm_l", "hand_l"))
        down, fore = unit(elbow - joint), unit(hand - elbow)
        self.elbow = float(np.linalg.norm(elbow - joint))
        self.long = self.elbow + float(np.linalg.norm(hand - elbow))
        u, v = (q - joint) @ down, (q - elbow) @ fore
        low = eased(v, -2.0, 2.0)
        self.s = u * (1 - low) + (self.elbow + v) * low
        axis = down * (1 - low)[:, None] + fore * low[:, None]
        base = np.where(v[:, None] > 0, elbow + np.outer(v, fore), joint + np.outer(u, down))
        off = q - base
        up = unit(np.stack([-axis[:, 2], 0 * v, axis[:, 0]], 1))
        back = np.cross(axis, up)
        back *= np.where(back[:, 1:2] < 0, -1, 1)
        self.up, self.back = (off * up).sum(1), (off * back).sum(1)
        self.turn = np.arctan2(self.back, self.up)
        plane = (q - joint) @ unit(down * 0.45 + np.array((0.75, 0, 0.1))) + 2.4
        self.hole = np.minimum(plane, 8.4 - np.hypot(self.up, self.back))          # the trunk beside the hanging arm is no arm
        self.side, self.wide = side, np.abs(p[:, 0])

    def trunk(self, out=0.0):
        return (self.hole < out) & (self.wide < 22.5)


class Coat:
    """The leather coat of one body: `p`, `faces`, normals; `field` and `d` are the bridged body everything else is laid off."""

    def __init__(self, kit, body, m, step=0.34):
        self.body, self.m, self.plan = body, m, PLAN[body.sex]
        plan = self.plan
        q, tri = cut_body(body)
        self.field = Field(q.min(0) - 5.5, q.max(0) + 5.5, step)
        self.d = blurred(self.field.bridged(self.field.of(q, tri, 4.0 + 3 * step), 4.0), 1.15 / step)          # without the body's flat facets
        p, faces = self.field.surface(self.d, LIFT)
        p, faces, _ = cut_out(p, faces, self.keep)
        p, faces, _ = bones.finer(p, faces, np.zeros((len(p), 2)), 1)
        p = self.over_the_trousers(p)
        n = pb.normals_of(p, faces)
        arm = Arm(body, p)
        p = p + n * self.creases(p, arm)[:, None]
        sunk, rows = self.seams(p, arm)
        p = p + n * sunk[:, None]
        self.p, self.faces, self.n = p, faces, pb.normals_of(p, faces)
        kit.slot = "CHEST"
        kit.add("coat", "leather", p, faces)
        made = []
        for f, along, apart in rows:
            made += stitches(p, faces, self.n, f, along, apart)
        kit.add("coat_stitches", "thread", *ml_joined(made))
        border(kit, "coat_edge", "leather", p, faces, self.n)
        q, under, _ = cut_out(*self.field.surface(self.d, 0.16), lambda v: np.minimum(np.minimum(4.2 - np.abs(v[:, 0]), self.middle(v[:, 2]) - v[:, 1]), np.minimum(v[:, 2] - plan["open"] + 4, 150.5 - v[:, 2])))
        kit.add("placket", "dark", q, under)
        self.placket = (q, under)
        trunk = arm.trunk(1.0)
        self.trunk_tree, self.arm_tree = (tree_of(p, faces[own[faces].all(1)]) for own in (trunk, ~trunk))
        self.tree = tree_of(p, faces)

    def middle(self, z):
        return np.interp(z, self.m.zs, self.m.middle)

    def half_open(self, z):
        return 0.85 + 1.5 * eased(z, 132, 149) + 0.9 * eased(z, 149, 153) + 0.35 * bump(z - 117, 6)

    def keep(self, p):
        plan, x, y, z = self.plan, np.abs(p[:, 0]), p[:, 1], p[:, 2]
        hem = z - (plan["hem"] + 0.7 * np.cos(x / 5.0) + 0.5 * quiet(p[:, 0] / 7, 0, 3))
        collar = np.where(np.hypot(x, y - NECK[1]) < 12, 154.2 + 0.24 * y + 0.25 * quiet(p[:, 0] / 5, y / 5, 4) - z, 9.0)
        q = np.stack([x, y, z], 1)
        hand, fore = self.body.at["hand_l"], unit(self.body.at["hand_l"] - self.body.at["lowerarm_l"])
        wrist = np.where(x > 30, -1.2 - (q - hand) @ fore, 9.0)
        front = np.where(y < self.middle(z), np.maximum(x - self.half_open(z), plan["open"] - z), 9.0)
        return np.minimum(np.minimum(hem, collar), np.minimum(wrist, front))

    def over_the_trousers(self, p):
        """The hem stands off what is worn under it: the trousers and the strips that begin there."""
        m = self.m
        r = ps.calmed(ps.stiff(m.trunk, 6, True), 3, True)
        own = (p[:, 2] < 110) & (np.abs(p[:, 0]) < 26)
        q = p[own]
        mid = self.middle(q[:, 2])
        far, turn = np.hypot(q[:, 0], q[:, 1] - mid), np.arctan2(q[:, 0], q[:, 1] - mid)
        want = ps.cubic(r[:, :, None], q[:, 2] - m.zs[0], (turn + np.pi) / (2 * np.pi) * (len(m.turns) - 1))[:, 0]
        want = want + 0.35 + 0.45 * (1 - eased(q[:, 2], self.plan["hem"] + 1, self.plan["belt"] + 1))
        more = np.maximum(want - far, 0) * (1 - eased(q[:, 2], 104, 110))
        p = p.copy()
        p[own] += np.stack([np.sin(turn) * more, np.cos(turn) * more, 0 * more], 1)
        return p

    def creases(self, p, arm):
        """Where leather folds on a body that moves: inside the elbow, before the armhole, over the belt."""
        plan, x, z = self.plan, p[:, 0], p[:, 2]
        elbow = bump(arm.s - arm.elbow, 5.5) * (arm.hole > 3) * (0.45 + 0.55 * eased(-np.sin(arm.turn), -0.3, 0.8))
        out = 0.36 * elbow * ridges(quiet(arm.s / 2.1 + 0.35 * np.cos(arm.turn), arm.turn * 0.9 + 9 * arm.side, 41))
        low = eased(arm.s, arm.elbow + 5, arm.elbow + 9) * (arm.hole > 3)
        out += 0.20 * low * ridges(quiet(arm.s / 2.6, arm.turn * 0.8 + 5 * arm.side, 42))
        pit = bump(arm.hole - 1.0, 5.0) * eased(-arm.up, -4.0, 3.0)
        out += 0.34 * pit * ridges(quiet((arm.hole + 0.35 * np.abs(arm.back)) / 2.0, arm.turn * 1.1 + 7 * arm.side, 43))
        waist = eased(z, plan["belt"] + 1, plan["belt"] + 4) * (1 - eased(z, plan["belt"] + 9, plan["belt"] + 19)) * (np.abs(x) < 26)
        out += 0.28 * waist * ridges(quiet((z + 0.12 * np.abs(x)) / 2.2, x / 7.0 + 3 * np.sign(p[:, 1]), 44))
        return out + 0.08 * quiet3(p / 5.0, 45) + 0.025 * quiet3(p / 1.8, 46)

    def seams(self, p, arm):
        """How far the leather sinks along its seams, and for each row of stitches (the function that is 0 along it, a way along, how far apart)."""
        x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
        trunk, front = arm.trunk(-0.3), y < self.middle(z)
        wide = 1.0 if self.body.sex == "Man" else 0.86
        none = np.full(len(p), 9.0)
        lines = {"hole": np.where(arm.hole < 6, arm.hole, none),
                 "side": np.where(trunk & (x > 7), y - self.middle(z), none),
                 "front": np.where(trunk & front & (z < 139), x - wide * (8.6 + 0.0045 * (z - 112) ** 2), none),
                 "back": np.where(trunk & ~front & (z < 143), x - wide * (7.0 + 0.006 * (z - 110) ** 2), none),
                 "sleeve": np.where((arm.s > 1.0) & (arm.hole > 0.6), (-0.55 * arm.back - 0.84 * arm.up) * np.where(0.84 * arm.back - 0.55 * arm.up > 0, 1, 99), none)}
        sunk, rows = np.zeros(len(p)), []
        for name, f in lines.items():
            sunk += -0.11 * bump(f, 0.13) + 0.06 * bump(np.abs(f) - 0.42, 0.28)
            along = {"hole": arm.turn * 7, "side": z, "front": z, "back": z, "sleeve": arm.s}[name]
            rows.append((np.where(np.abs(f) < 5, f - 0.44, 9.0), along + 300 * (p[:, 0] > 0), 0.55))
            if name in ("hole", "sleeve"):
                rows.append((np.where(np.abs(f) < 5, f + 0.44, 9.0), along + 300 * (p[:, 0] > 0), 0.55))
        return sunk, rows


def ml_joined(parts):
    import player_clothes_laid as cl

    return cl.joined(parts)


def stitches(p, faces, normals, f, along, apart):
    """Short threads along the line where `f` is 0: [(points, faces)]."""
    v = f[faces]
    near = (np.abs(v).max(1) < 1.0) & (v.min(1) < 0) & (v.max(1) > 0)
    faces, v = faces[near], v[near]
    if not len(faces):
        return []
    at, c = np.zeros((len(faces), 2, 3)), np.zeros((len(faces), 2))
    count = np.zeros(len(faces), int)
    for k in range(4):
        a, b = v[:, k], v[:, (k + 1) % 4]
        own = np.flatnonzero((a * b < 0) & (count < 2))
        share = (a / np.where(a == b, 1, a - b))[own]
        i, j = faces[own, k], faces[own, (k + 1) % 4]
        at[own, count[own]] = p[i] + share[:, None] * (p[j] - p[i])
        c[own, count[own]] = along[i] + share * (along[j] - along[i])
        count[own] += 1
    own = count == 2
    at, c, n = at[own], c[own].mean(1), normals[faces[own, 0]]
    _, first = np.unique(np.floor(c / apart), return_index=True)
    out = []
    for i in first:
        mid, way = at[i].mean(0), unit(at[i, 1] - at[i, 0])
        t = np.linspace(-1, 1, 5)[:, None]
        out.append(ml.rod(mid + way * t * 0.17 + n[i] * (0.035 - 0.05 * t**4), 0.042, sides=5))
    return out


# ---------------------------------------------------------------- what the shawl lies on


class Shoulders:
    """The ground of the shawl: coat, top ribs and another set's breastplate as one thing to lie on, and the dark leather under the linen."""

    def __init__(self, body, coat, above, step=0.45):
        """`above`: (points, faces) of open nets that lie over the coat."""
        self.body, self.coat = body, coat
        self.field = Field((-32, -19, 118), (32, 21, 160), step)
        own = self.field
        grid = np.stack(np.meshgrid(*[own.low[k] + step * np.arange(own.shape[k]) for k in range(3)], indexing="ij"), 3)
        d = coat.field.read(coat.d, grid.reshape(-1, 3)).reshape(own.shape) - LIFT - 0.25
        for points, faces in above:
            d = np.minimum(d, np.abs(own.of(points, faces, 2.0)) - 0.25)
        self.d = own.bridged(d, 1.6)
        self.p, self.faces = own.surface(self.d, 0.12)
        self.tree = tree_of(self.p, self.faces)

    def neckline(self):
        """Where the roll lies: close round the neck, high at the sides where the shoulders rise, low before the throat. (turns, radius, height)"""
        turns = np.arange(0, 181, 5.0)
        high = np.interp(turns, (0, 45, 90, 135, 180), (150.6, 152.8, 155.6, 156.6, 156.0) if self.body.sex == "Man" else (150.8, 152.8, 155.2, 156.2, 156.0))
        high = bones.calm(high, 3)
        far = []
        for turn, z in zip(np.radians(turns), high, strict=True):
            hit = self.body.skin_tree.ray_cast(Vector((0, NECK[1], z)), Vector((np.sin(turn), -np.cos(turn), 0)), 12)
            far.append(hit[3] if hit[0] is not None else 9.0)
        return turns, bones.calm(np.minimum(far, 9.0), 2) + 1.75, high

    def ring(self, turn, lift=0.0, more=0.0):
        """A place round the neck, `turn` from the front (0) over the left (90) to the nape (180), degrees: on the line of the roll, or `more` cm
        outside it and then never under the ground."""
        if not hasattr(self, "line"):
            self.line = self.neckline()
        own = abs((turn + 180) % 360 - 180)
        far, z = np.interp(own, self.line[0], self.line[1]) + more, np.interp(own, self.line[0], self.line[2])
        x, y = far * np.sin(np.radians(turn)), NECK[1] - far * np.cos(np.radians(turn))
        if more > 0:
            hit = self.tree.ray_cast(Vector((x, y, z + 3.5)), Vector((0, 0, -1)), 30)
            z = max(z - 0.9, hit[0].z + 0.25 if hit[0] is not None else 0)
        return np.array((x, y, z + lift))


def under_leather(kit, body, ground):
    """The dark leather of the shawl, one half a shoulder: nothing of an arm is seen between the linen's strips."""
    kit.slot = "SHOULDERS"

    def keep(p):
        arm, x, y = Arm(body, p), np.abs(p[:, 0]), p[:, 1]
        inner = np.hypot(x, y - NECK[1]) - 7.6
        return np.minimum(np.minimum(inner, x - 6.2 - 0.6 * quiet(p[:, 2] / 4, 0, 61)), np.minimum(6.5 - arm.s + 0.5 * quiet(arm.turn * 2, 0, 62), p[:, 2] - 138.5 - 0.35 * np.abs(y)))
    p, faces, _ = cut_out(*ground.field.surface(ground.d, 0.05), keep)
    p, faces, _ = bones.finer(p, faces, np.zeros((len(p), 2)), 1)
    n = pb.normals_of(p, faces)
    p = p + n * (0.08 * quiet3(p / 4.0, 63) + 0.03 * quiet3(p / 1.3, 64))[:, None]
    kit.add("yoke", "leather", p, faces)
    border(kit, "yoke_edge", "leather", p, faces, n, 0.17)


def near_side(p, faces, side, low=116.0):
    own = faces[(p[faces][:, :, 2].min(1) > low) & (p[faces][:, :, 0].min(1) * side > -2 if side > 0 else p[faces][:, :, 0].max(1) < 2)]
    used = np.unique(own)
    return p[used], np.searchsorted(used, own)


# ---------------------------------------------------------------- linen that falls


def layers(side, sex):
    """The three layers of one shoulder; left and right are torn in other places."""
    rng = np.random.default_rng(810 if side > 0 else 877)
    more, wider = (1.20, 1.10) if sex == "Man" else (1.03, 1.05)          # his shoulders are broader
    return tuple((long * more * (1 + 0.05 * rng.uniform(-1, 1)), broad * wider, back, turn, gather, tuple((float(np.clip(a + 0.02 * rng.uniform(-1, 1), 0.04, 0.96)), deep * more * rng.uniform(0.88, 1.08)) for a, deep in tears))
                 for long, broad, back, turn, gather, tears in bones.LAYERS)


def fall_shoulder(body, ground, side, seed=77, frames=150):
    """Lets the three layers of a shoulder fall on `ground`: {k: (points, faces, flat)}."""
    import player_leather as pl

    flip = np.array([side, 1.0, 1.0])
    p0, f0 = near_side(ground.p, ground.faces, side)
    under = [(p0 * flip, f0 if side > 0 else f0[:, ::-1], 0.30)]
    joint, table, net = body.at["upperarm_l"], layers(side, body.sex), bones.NET
    top = float(ground.p[np.abs(np.abs(ground.p[:, 0]) - 10) < 2][:, 2].max())
    out, seed = {}, seed + (0 if side > 0 else 400)
    for k, (long, broad, back, turn, _, _) in enumerate(table):
        nv, nu = int(long / net) + 1, int(broad / net) + 1
        v, u = np.meshgrid(np.arange(nv) * net, np.arange(nu) * net, indexing="ij")
        a = np.radians(turn)
        x, y = v, u - broad / 2
        x, y = x * np.cos(a) - y * np.sin(a) * 0.5, x * np.sin(a) + y * np.cos(a)
        z = top + 1.8 + 1.1 * k + 0.45 * quiet(v / 3.1, u / 2.6, seed + k) + 0.20 * quiet(v / 1.3, u / 1.2, seed + 9 + k)
        z = z + 0.95 * np.sin(2 * np.pi * u / 4.3 + 1.6 * quiet(u / 7, v / 11, seed + 20 + k)) * (0.65 + 0.35 * quiet(u / 5, v / 8, seed + 30 + k)) - 0.50 * np.maximum(v - 9, 0)
        start = np.stack([8.8 + 0.4 * k + x, joint[1] + back + y, z], 2)
        here = bones.torn(u, v, k, 500 if side > 0 else 540, 0.0, table)
        number = np.arange(nv * nu).reshape(nv, nu)
        cells = here[:-1, :-1] & here[1:, :-1] & here[:-1, 1:] & here[1:, 1:]
        faces = bones.in_one_piece(np.stack([number[:-1, :-1], number[1:, :-1], number[1:, 1:], number[:-1, 1:]], 2)[cells], nv * nu)
        used = np.unique(faces)
        to = np.full(nv * nu, -1)
        to[used] = np.arange(len(used))
        held = {}                                   # drawn together in uneven folds and sewn on round the neck, from the collar bone to beside the spine
        for j in np.flatnonzero(to[number[0]] >= 0):
            share = (u[0, j] / broad - 0.5) * (142, 168, 166)[k] + (5, 12, 12)[k] + 3.0 * np.sin(u[0, j] * 1.46 + 1.3 * quiet(u[0, j] / 6, 0, seed + 50 + k))
            at = ground.ring(side * (92 + share), more=0.7 + 0.3 * k)
            held[int(to[number[0, j]])] = at * flip + (0, 0, 0.35 + 0.18 * k + 0.40 * (1 + np.sin(u[0, j] * 1.46 * 2 + 0.7 * k)))
        faces = to[faces]
        fallen = pl.drape(f"linen{k}", start.reshape(-1, 3)[used], faces, held, under, frames, gather=28, quality=9, mass=0.16, stiff=22, shear=3.0, bend=0.28, gap=0.0022, self=0.0016, friction=14.0)
        under = [(fallen, faces, 0.10)] + under
        out |= {f"points_{k}": fallen * flip, f"faces_{k}": faces if side > 0 else faces[:, ::-1], f"flat_{k}": np.stack([u, v], 2).reshape(-1, 2)[used]}
        print("## linen", side, k, len(used), "lowest", fallen[:, 2].min().round(1), "widest", fallen[:, 0].max().round(1), flush=True)
    return out


#: THE LOOSE STRIPS OF THE LEGS: where (degrees from the front over the left side to the back), how long, how broad, and the same of the shorter
#: one that lies on it. None before a knee, none below the calf.
STRIPS = ((84, 41, 8.0, 27, 6.2), (127, 31, 7.0, 21, 5.6), (172, 45, 8.6, 30, 6.8), (-137, 36, 7.4, 25, 5.4), (-88, 48, 8.2, 20, 6.4))
TIGHT = 1.45                        # so many times narrower a strip is at its sewn end


def torn_strip(u, v, long, broad, seed, rough=1.0):
    """Which places of a strip are still there: frayed at the sides, one or two tears up from an end that hangs unevenly."""
    rng = np.random.default_rng(seed)
    slant = rng.uniform(-0.45, 0.45) * broad
    here = v < long - 1.2 + slant * (u / broad - 0.5) - rough * (0.6 * quiet(u / 0.9, 0, seed + 1) + 0.25 * quiet(u / 0.25, v / 5, seed + 2)) - 2.5 * np.maximum(quiet(u / 1.9, 0, seed + 3), 0)
    for k in range(2):
        at, deep = (0.3 + 0.38 * k + 0.08 * rng.uniform(-1, 1)) * broad, rng.uniform(0.18, 0.5) * long
        open_ = np.maximum(v - (long - deep), 0) / deep
        here &= ~((v > long - deep) & (np.abs(u - at - 0.3 * quiet(v / 5, 0, seed + 4 + k)) < 0.08 + 0.55 * open_**1.3))
    for edge, far in enumerate((u, broad - u)):
        here &= far > rough * (0.25 + 0.22 * quiet(v / 1.9, 0, seed + 6 + edge) + 0.16 * quiet(v / 0.4, 0, seed + 8 + edge)) + 0.5 * eased(quiet(v / 6, 0, seed + 10 + edge), 0.2, 0.8) * eased(v, 5, 15)
    for _ in range(2 if rough else 0):
        a, b, r = rng.uniform(0.25, 0.75) * broad, rng.uniform(0.4, 0.85) * long, rng.uniform(0.12, 0.35)
        here &= np.hypot((u - a) * 1.4, (v - b) * 0.7) > r * (1 + 0.6 * quiet(u / 0.35, v / 0.5, seed + 12))
    return here


def fall_strips(ground, hold, seed=3300, frames=130):
    """Lets the strips fall on `ground` (points, faces). `hold(turn, k)`: where a strip is sewn on."""
    import player_leather as pl

    points, faces_, flats, held, whose, count, net = [], [], [], {}, [], 0, 0.60
    for i, (turn, long, broad, short, slim) in enumerate(STRIPS):
        for k, (far, wide) in enumerate(((long, broad), (short, slim))):
            own = seed + 20 * i + 10 * k
            nv, nu = int(far / net) + 1, int(wide / net) + 1
            v, u = np.meshgrid(np.arange(nv) * net, np.linspace(0, wide, nu), indexing="ij")
            at, out, along = hold(turn + (2.5 if k else 0), 0.25 + 0.3 * k)
            s = u - wide / 2
            lift = 1.1 + 0.9 * k + 0.5 * np.sin(2 * np.pi * u / 3.1 + own) * eased(v, 0, 4) + 0.35 * quiet(v / 4, u / 2, own) + 0.10 * v * (1 - v / far)
            start = at + along * (s / (1 + (TIGHT - 1) * (1 - eased(v, 0, 8))))[..., None] + out * lift[..., None] - np.array((0, 0, 1.0)) * v[..., None]
            here = torn_strip(u, v, far, wide, own, 0.0)
            number = np.arange(nv * nu).reshape(nv, nu)
            cells = here[:-1, :-1] & here[1:, :-1] & here[:-1, 1:] & here[1:, 1:]
            f = bones.in_one_piece(np.stack([number[:-1, :-1], number[1:, :-1], number[1:, 1:], number[:-1, 1:]], 2)[cells], nv * nu)
            used = np.unique(f)
            to = np.full(nv * nu, -1)
            to[used] = np.arange(len(used))
            for j in np.flatnonzero(to[number[0]] >= 0):
                held[count + int(to[number[0, j]])] = at + along * s[0, j] / TIGHT + out * (0.12 + 0.12 * k + 0.22 * (1 + np.sin(u[0, j] * 2.9 + own)))
            points.append(start.reshape(-1, 3)[used])
            faces_.append(to[f] + count)
            flats.append(np.stack([u, v], 2).reshape(-1, 2)[used])
            whose += [(i, k, count, count + len(used))]
            count += len(used)
    p, faces = np.vstack(points), np.vstack(faces_)
    fallen = pl.drape("strips", p, faces, held, [(*ground, 0.15)], frames, gather=10, quality=9, mass=0.18, stiff=22, shear=3.0, bend=0.30, gap=0.0022, self=0.0016, friction=9.0)
    print("## strips", len(p), "lowest", fallen[:, 2].min().round(1), flush=True)
    return {"points": fallen, "faces": faces, "flat": np.vstack(flats), "whose": np.array(whose)}


def fine_linen(kit, name, p, faces, flat, here, seed, long, levels=2, marks=True):
    """A fallen sheet made fine: old creases, torn edges, a few loose threads that hang. Answers its tree."""
    p, faces, flat = bones.finer(p, faces, flat, levels)
    crease = lambda wide, n: (1 - np.minimum(np.abs(quiet(flat[:, 0] / wide + 0.3 * quiet(flat[:, 1] / 3, 0, seed + n), flat[:, 1] / (1.5 * wide), seed + 10 + n)) * 3.2, 1)) ** 1.5  # noqa: E731
    p = p + pb.normals_of(p, faces) * (0.11 * crease(2.4, 1) + 0.06 * crease(1.0, 2) + 0.025 * crease(0.45, 3))[:, None]
    faces = bones.in_one_piece(faces[here(flat[:, 0], flat[:, 1])[faces].all(1)], len(p))
    used = np.unique(faces)
    to = np.full(len(p), -1)
    to[used] = np.arange(len(used))
    p, flat, faces = p[used], flat[used], to[faces]
    soil = np.clip(eased(flat[:, 1], 0.25 * long, 0.90 * long) * (0.85 + 0.4 * quiet(flat[:, 0] / 3, flat[:, 1] / 4, seed + 20)) + 0.25 * eased(quiet(flat[:, 0] / 5, flat[:, 1] / 5, seed + 21), 0.2, 0.7), 0, 1)
    normals = pb.normals_of(p, faces)
    kit.add(name, "linen", p, faces, {"soil": soil}, np.column_stack([flat, 0 * flat[:, 0]]))          # its places in the flat cloth: the light net's places in the picture
    bones.threads(kit, f"{name}_threads", p, faces, normals, seed + 30)
    return tree_of(p, faces)
