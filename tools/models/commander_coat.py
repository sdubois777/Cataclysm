"""The Siege Commander's long black coat, worn open over his own armour, as one skinned mesh for the engine.

    python tools/models/commander_coat.py <folder with one body's .bones.csv and .points.csv>              what it is made of, and where it stands off the body
    blender --background --factory-startup --python tools/models/commander_coat.py -- <out folder> <that folder>

(the second through `.claude/windows/blender_slot.py --geometry`.) Writes `<out folder>/SKM_Commander_Coat.fbx` and `commander_coat.json`, which
`tools/generate_commander_models.py` reads.

HIS BODY IS BOUGHT, AND NONE OF IT IS HERE. The two lists say where its skin and its bones are; the game writes them (`Cataclysm.CommanderBodies`) and they stay
outside the repository. The coat is laid round them: each ring is what a string pulled round the body at that height would be, and a finger's breadth more. Its net
is its own. The mesh has the bones' names and their rest pose, so that it follows the body's pose.

IT COVERS NOTHING OF WHAT HE IS KNOWN BY: his iron breast and the bone-coloured mask show in its opening, and its collar stands behind his head and at its sides only.
His men are brown and he would be lost among them; the coat is one large, calm, black shape.

THE SKIRT IS TWO HALVES OF CLOTH that fall from the belt in gathers over the legs, open before and split behind. A half goes with the
pelvis at the belt, more and more with its own thigh down to the knee, and with the shin below it, as the tails of the player's robes do.

AXES: the lists are in the engine's own, where he looks along +Y and his left side is +X. Here Y is turned over, which makes them Blender's.
"""

from __future__ import annotations

import csv
import functools
import json
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import placed_parts as placed  # noqa: E402
from commander_things import SOOT  # noqa: E402
from field import noise  # noqa: E402
from void_piece_atlas import SIZE  # noqa: E402
from war_piece_camp import LEVEL, Camp  # noqa: E402
from war_piece_large import LIE_X  # noqa: E402

NAME = "SKM_Commander_Coat"
#: What of the body is not shown under the coat, with all that hangs on it: its guns and what it carries them by. `CommanderHides` in CataclysmSiegeCommanderCharacter.cpp.
HIDDEN = ("gun", "shotgun_base", "sniper_can_arm_01", "trap_handle")
#: What of a body lies OVER the coat, by the name of its lists: the spiked plate on his right shoulder, and the small spikes of the left one. The coat is laid under it.
#: (section of the mesh, bone, no nearer to his middle than this)
OVER = {"Murdock_Wasteland_GDC": (("0", "spine_03", 9.0), ("0", "upperarm_twist_01_l", 0.0))}
SLOTS = ("wood", "iron", "camp")
MAIN = ("pelvis", "spine_01", "spine_02", "spine_03", "clavicle", "upperarm", "lowerarm", "hand", "neck_01", "head", "thigh", "calf", "foot")
TRUNK = ("pelvis", "spine_01", "spine_02", "spine_03", "clavicle")
ROUND = 48
WOOL_WIDE, WOOL_HIGH = 398.0, 148.0
#: How much wider than the belt the skirt becomes, in cm, and over how long a way down. What is held by a belt does not stand out under it.
FLARES, FLARES_OVER = 4.5, 28.0


def mix(a, b, t):
    return a + (b - a) * t


def smooth(t):
    t = np.clip(t, 0, 1)
    return t * t * (3 - 2 * t)


def back_and_forth(v, size):
    """A place on a panel for a cloth longer than the panel: it turns round at each end, so that no seam is seen."""
    return size - np.abs(v % (2 * size) - size)


class Figure:
    """Where his skin and his bones are, in Blender's axes (he looks along -Y here, his left side is +X)."""

    def __init__(self, folder):
        named = sorted(pathlib.Path(folder).glob("*.bones.csv"))
        if len(named) != 1:
            raise ValueError(f"{folder} holds the lists of {len(named)} bodies, and the coat is cut for one")
        skin = named[0].with_name(named[0].name.replace(".bones.", ".points."))
        self.bones, self.parent, self.turns = {}, {}, {}
        for row in csv.DictReader(named[0].open(encoding="utf-8-sig")):
            name = row["bone"]
            self.bones[name] = np.array((float(row["x"]), -float(row["y"]), float(row["z"])))
            self.parent[name] = None if row["parent"] == "-" else row["parent"]
            self.turns[name] = tuple(float(row[k]) for k in ("qx", "qy", "qz", "qw"))
        rows = list(csv.DictReader(skin.open(encoding="utf-8-sig")))
        self.skin = np.array([(float(r["x"]), -float(r["y"]), float(r["z"])) for r in rows])
        over = OVER.get(named[0].name.split(".")[0], ())
        self.over = np.array([any(r["section"] == part and r["bone"] == bone and abs(float(r["x"])) > far and float(r["z"]) > self.at("upperarm_l")[2] - 12 for part, bone, far in over) for r in rows])
        self.held = np.array([None if lies else self.family(r["bone"]) for r, lies in zip(rows, self.over, strict=True)])

    @functools.cache  # noqa: B019 -- one figure lives as long as the program
    def family(self, bone):
        """The main bone a small one belongs to, with its side: `upperarm_twist_01_l` is `upperarm_l`. None for a weapon's and for what hangs on none."""
        one = bone
        while one is not None:
            if one in HIDDEN:
                return None
            for main in MAIN:
                if one in (main, main + "_l", main + "_r"):
                    return one
            one = self.parent[one]
        return None

    def at(self, bone):
        return self.bones[bone]

    def of(self, *families):
        wanted = {name + side for name in families for side in ("", "_l", "_r")}
        return self.skin[np.array([h in wanted for h in self.held])]

    def table(self, bone):
        """Its rest as a 4 x 4 in Blender's axes: the engine's turned over in Y on both sides."""
        x, y, z, w = self.turns[bone]
        turn = np.array(((1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)), (2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)),
                         (2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y))))
        over = np.diag((1.0, -1.0, 1.0))
        out = np.eye(4)
        out[:3, :3], out[:3, 3] = over @ turn @ over, self.bones[bone]
        return out


def string_round(p, angles, off):
    """How far from the middle a string pulled round these places lies at each angle, and `off` more. `p`: (n, 2) round its own middle."""
    ways = np.linspace(0, 2 * np.pi, 120, endpoint=False)
    u = np.stack((np.cos(ways), np.sin(ways)), -1)
    far = (p @ u.T).max(0) + off
    turn = np.cos(angles[:, None] - ways[None])
    return np.where(turn > 0.05, far[None] / np.maximum(turn, 0.05), 1e9).min(1)


def rings(skin, middles, angles, off, near=3.5):
    """A radius for each height and angle. A height without enough skin takes its neighbour's, and all are smoothed a little along the heights."""
    out = []
    for z, middle in middles:
        here = skin[np.abs(skin[:, 2] - z) < near][:, :2] - middle
        out.append(string_round(here, angles, off) if len(here) > 8 else None)
    known = [k for k, r in enumerate(out) if r is not None]
    if not known:
        raise ValueError("no skin at any of the heights")
    out = np.array([out[min(known, key=lambda n, k=k: abs(n - k))] for k in range(len(out))])
    for _ in range(2):
        out[1:-1] = np.maximum(out[1:-1], 0.25 * out[:-2] + 0.5 * out[1:-1] + 0.25 * out[2:])
    return out


class Coat:
    def __init__(self, figure: Figure):
        self.f = figure
        hem = figure.at("calf_l")[2] - 0.62 * (figure.at("calf_l")[2] - figure.at("foot_l")[2])
        self.hem = hem
        self.yard = Camp(620, lambda p: 0.03 + 0.50 * np.exp(-np.clip(p[:, 2] - hem, 0, None) / 11.0))
        self.weights = []
        self.belt = figure.at("pelvis")[2] + 9.0
        self.neck = figure.at("neck_01")[2]
        trunk = figure.of(*TRUNK)
        self.middle = np.array((0.0, np.median(trunk[:, 1])))

    def part(self, holds, build):
        """Adds what `build` adds and says which bones hold it: `holds(corners)` gives {bone: share at each corner}."""
        first = len(self.yard.body.corners)
        build()
        for corners in self.yard.body.corners[first:]:
            self.weights.append(holds(corners))

    # whose bone a place follows ------------------------------------------------------------------------------------------------------------

    def trunk_holds(self, p):
        """Along the spine by height, and with the collar bones over the shoulders."""
        names = ("pelvis", "spine_01", "spine_02", "spine_03")
        high = np.array([self.f.at(n)[2] for n in names])
        high = np.maximum.accumulate(high + np.arange(4) * 1e-3)
        share = np.clip(np.interp(p[:, 2], high, np.arange(4.0)), 0, 3)
        out = {n: np.clip(1 - np.abs(share - k), 0, 1) for k, n in enumerate(names)}
        arm = abs(self.f.at("upperarm_l")[0])
        for side, s in (("_l", 1), ("_r", -1)):
            lifts = smooth((s * p[:, 0] - 0.45 * arm) / (0.55 * arm)) * smooth((p[:, 2] - (self.f.at("upperarm_l")[2] - 14)) / 12)
            for n in names:
                out[n] = out[n] * (1 - 0.8 * lifts)
            out["clavicle" + side] = 0.8 * lifts
        return out

    def sleeve_holds(self, side):
        a, b, c = (self.f.at(n + side) for n in ("upperarm", "lowerarm", "hand"))
        long = np.linalg.norm(b - a)

        def holds(p):
            upper = (p - a) @ (b - a) / long
            lower = (p - b) @ (c - b) / np.linalg.norm(c - b)
            bends = smooth((np.minimum(upper - long, lower) + np.where(upper > long, np.maximum(lower, upper - long), 0) + 6) / 12)
            first = 0.55 * (1 - smooth((upper + 2) / 11))
            return {"clavicle" + side: first * (1 - bends), "upperarm" + side: (1 - first) * (1 - bends), "lowerarm" + side: bends}

        return holds

    def skirt_holds(self, side):
        hip, knee, foot = (self.f.at(n + side)[2] for n in ("thigh", "calf", "foot"))
        depth = self.middle[1]

        def holds(p):
            behind = smooth((p[:, 1] - depth + 4) / 16)
            thigh = smooth((hip + mix(12, 4, behind) - p[:, 2]) / (mix(0.46, 0.85, behind) * (hip - knee))) * mix(0.98, 0.62, behind)
            shin = smooth((knee + 7 - p[:, 2]) / (0.5 * (knee - foot))) * mix(0.70, 0.45, behind)
            return {"pelvis": 1 - thigh, "thigh" + side: thigh * (1 - shin), "calf" + side: thigh * shin}

        return holds

    # the parts -----------------------------------------------------------------------------------------------------------------------------

    def wool(self, p, length, high, tone=SOOT, out=None, both=True, name="coat", shift=0.0):
        place = np.stack((back_and_forth(length + 40 + shift, WOOL_WIDE), back_and_forth(high + 9 + shift, WOOL_HIGH)), -1)
        self.yard.skin(name, p, place, "wool", tone, both, None, inner=0.055, out=out)

    def opening(self, t):
        """How far the coat stands open before, in radians to each side: two hands at the belt, and at the breast the whole plate is seen."""
        return mix(0.42, 0.98, smooth(t * 1.3))

    def upper(self):
        """From under the belt to the neck, open before, its edges turned back as lapels."""
        rows = 17
        t = np.linspace(0, 1, rows)
        # ITS LOWER EDGE IS BEHIND THE BELT, where the skirt begins.
        z = mix(self.belt - 3, self.neck + 1.5, t)
        skin = self.f.of(*TRUNK)
        half = np.linspace(0, 1, ROUND + 1)
        turn = np.stack([mix(-np.pi / 2 + self.opening(k), 1.5 * np.pi - self.opening(k), half) for k in t])
        off = mix(2.4, 2.9, t)
        r = np.stack([rings(skin, [(z[k], self.middle)], turn[k], off[k])[0] for k in range(rows)])
        r[1:-1] = np.maximum(r[1:-1], 0.25 * r[:-2] + 0.5 * r[1:-1] + 0.25 * r[2:])
        # DRAWN IN AT THE BELT, with the folds that makes.
        folds = np.exp(-((z - self.belt) / 11.0) ** 2)[:, None] * 1.5 * (0.5 + 0.5 * np.sin(turn * 17 + 1.4 * np.sin(turn * 5)))
        p = np.stack((self.middle[0] + np.cos(turn) * (r + folds), self.middle[1] + np.sin(turn) * (r + folds), np.broadcast_to(z[:, None], turn.shape)), -1)
        p += 0.9 * (np.stack([noise(p, 13, 630 + k) for k in range(3)], -1)) * np.sin(np.pi * np.clip(t, 0.04, 0.96))[:, None, None]
        self.shell, self.shell_turn, self.shell_z = np.hypot(p[..., 0] - self.middle[0], p[..., 1] - self.middle[1]), turn, z
        self.part(self.trunk_holds, lambda: self.wool(p, r.mean() * (turn - turn[:, :1]), z[:, None] - z[0] + 0 * turn, out=(*self.middle, z.mean()), name="upper"))
        # THE LAPELS: what is left of each front edge, turned back over the breast, widest at the top.
        for edge, way in ((0, 1), (-1, -1)):
            first = 4
            wide = mix(2.5, 10.5, smooth((t[first:] - t[first]) / (1 - t[first])))
            lies = p[first:, edge]
            back = np.stack([self.on_the_shell(k, turn[k, edge] + way * wide[k - first] / r[k, edge], 1.5) for k in range(first, rows)])
            fold = np.stack([self.on_the_shell(k, turn[k, edge] - way * 0.9 / r[k, edge], 1.9) for k in range(first, rows)])
            strip = np.stack((lies, fold, mix(fold, back, 0.5), back), 1)
            self.part(self.trunk_holds, lambda strip=strip, k=edge: self.wool(strip, np.broadcast_to(np.array((0, 2, 6, 11.0)), strip.shape[:2]), strip[..., 2] - z[0], 0.115, out=(*self.middle, z.mean()), name="lapel", shift=70.0))

    def on_the_shell(self, row, angle, off):
        r = np.interp(angle, self.shell_turn[row], self.shell[row]) + off
        return np.array((self.middle[0] + np.cos(angle) * r, self.middle[1] + np.sin(angle) * r, self.shell_z[row]))

    def collar(self):
        """It stands up behind his head and at its sides, and falls to the lapels before it reaches his jaw."""
        turn, first = self.shell_turn[-1], self.shell[-1]
        skin = self.f.of(*TRUNK, "neck_01", "head")
        near = skin[(skin[:, 2] > self.neck + 3) & (skin[:, 2] < self.neck + 15)]
        # ROUND HIS NECK AND ALL HE CARRIES BEHIND IT, and no wider than the coat under it.
        neck = np.minimum(string_round(near[:, :2] - self.middle, turn, 2.2), first + 0.5)
        # HIGHEST BEHIND; nothing of it is left at the lapels.
        stands = smooth((1 - np.abs(np.linspace(-1, 1, len(turn)))) / 0.45)
        foot, high = self.shell_z[-1], 15.0 * stands
        rings_ = [(first, foot + 0 * turn), (mix(first, neck, 0.55), foot + 1.6 * stands), (neck, foot + 0.25 * high + 1.8 * stands), (neck + 0.3, foot + 0.65 * high + 1.8 * stands), (neck + 1.5, foot + high + 1.8 * stands)]
        p = np.stack([np.stack((self.middle[0] + np.cos(turn) * r, self.middle[1] + np.sin(turn) * r, z), -1) for r, z in rings_])
        run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p[:, len(turn) // 2], axis=0), axis=1))]
        self.part(self.trunk_holds, lambda: self.wool(p, first.mean() * (turn - turn[0])[None] + 0 * p[..., 0], run[:, None] + 0 * p[..., 0], 0.115, out=(*self.middle, foot - 25), name="collar", shift=50.0))

    def girdle(self):
        """A half belt behind, which holds the coat in, from one front edge to the other, and the strap of the map over his back."""
        row = int(np.argmin(np.abs(self.shell_z - self.belt)))
        turn = np.linspace(self.shell_turn[row][0] + 0.25, self.shell_turn[row][-1] - 0.25, 33)
        r = np.interp(turn, self.shell_turn[row], self.shell[row])
        r = np.maximum(r, 0.5 * (np.r_[r[:1], r[:-1]] + np.r_[r[1:], r[-1:]])) + 1.8
        high = np.array((-3.6, -3.2, 3.2, 3.6))
        out = np.array((0.0, 1.0, 1.0, 0.0))
        p = np.stack((self.middle[0] + np.cos(turn)[None] * (r + out[:, None]), self.middle[1] + np.sin(turn)[None] * (r + out[:, None]), self.belt + high[:, None] + 0 * r[None]), -1)
        place = np.stack((np.broadcast_to(5 + 30 * (turn - turn[0]), p.shape[:2]), np.broadcast_to((20 + np.array((0, 1, 8, 9.0)))[:, None], p.shape[:2])), -1)
        holds = lambda q: {"pelvis": np.full(len(q), 0.5), "spine_01": np.full(len(q), 0.5)}  # noqa: E731
        self.part(holds, lambda: self.yard.skin("belt", p, place, "hide", 0.13, False, None, out=(*self.middle, self.belt)))
        # THE MAP'S STRAP: over his back from the left hip to the right shoulder. Before, his own goes on.
        rows = len(self.shell_z)
        k = np.linspace(row + 1, rows - 1.001, 12)
        angle = np.arccos(mix(0.9, -0.62, (k - k[0]) / (k[-1] - k[0])))
        path = np.array([mix(self.on_the_shell(int(one), a, 1.2), self.on_the_shell(min(int(one) + 1, rows - 1), a, 1.2), one - int(one)) for one, a in zip(k, angle, strict=True)])
        away = path - (*self.middle, 0)
        away[:, 2] = 0
        away /= np.linalg.norm(away, axis=1, keepdims=True)
        side = np.cross(np.gradient(path, axis=0), away)
        side /= np.linalg.norm(side, axis=1, keepdims=True)
        self.part(self.trunk_holds, lambda: self.band("strap", path, away, side))

    def band(self, name, path, away, side, half=2.1, thick=0.9):
        """A leather strap along a way that bends and turns; its back lies on the coat."""
        p = np.stack((path - half * side, path - half * side + thick * away, path + half * side + thick * away, path + half * side), 1)
        run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))]
        place = np.stack((np.broadcast_to(20 + run[:, None], p.shape[:2]), np.broadcast_to(60 + np.array((0, 1, 1 + 2 * half, 2 + 2 * half))[None], p.shape[:2])), -1)
        self.yard.skin(name, p, place, "hide", 0.26, False, None, out=(*self.middle, path[:, 2].mean()))

    def sleeve(self, side):
        """Round the arm from inside the shoulder to the wrist, creased at the elbow, its cuff turned back."""
        a, b, c = (self.f.at(n + side) for n in ("upperarm", "lowerarm", "hand"))
        skin = self.f.of("upperarm", "lowerarm")
        skin = skin[np.sign(skin[:, 0]) == np.sign(a[0])]
        path = np.concatenate([a + (b - a) * k for k in np.linspace(-0.16, 0.9, 9)] + [b + (c - b) * k for k in np.linspace(0.05, 0.88, 9)]).reshape(-1, 3)
        path[7:11] = (path[6:10] + 2 * path[7:11] + path[8:12]) / 4
        way = np.gradient(path, axis=0)
        way /= np.linalg.norm(way, axis=1, keepdims=True)
        up = np.array((0.0, -1.0, 0.0)) - way * (way @ np.array((0.0, -1.0, 0.0)))[:, None]
        up /= np.linalg.norm(up, axis=1, keepdims=True)
        across = np.cross(way, up)
        angles = np.linspace(0, 2 * np.pi, 21)
        r = []
        for q, w, u, v in zip(path, way, up, across, strict=True):
            near = skin[np.abs((skin - q) @ w) < 3.0] - q
            near = near[np.linalg.norm(near, axis=1) < 22]
            r.append(string_round(np.stack((near @ u, near @ v), -1), angles, 1.9) if len(near) > 8 else None)
        known = [k for k, one in enumerate(r) if one is not None]
        r = np.array([r[min(known, key=lambda n, k=k: abs(n - k))] for k in range(len(r))])
        r[1:-1] = (r[:-2] + 2 * r[1:-1] + r[2:]) / 4 + 0.3
        run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))]
        elbow = run[9]
        creases = (0.5 + 0.7 * np.exp(-((run - elbow) / 12) ** 2))[:, None] * np.sin(run[:, None] * 0.52 + 2.6 * np.sin(angles[None] + 0.5 * (side == "_l")) + 2.2 * np.sin(run[:, None] * 0.13))
        p = path[:, None] + (r + creases)[..., None] * (np.cos(angles)[None, :, None] * up[:, None] + np.sin(angles)[None, :, None] * across[:, None])
        holds = self.sleeve_holds(side)
        flat = np.broadcast_to(run[:, None], p.shape[:2])
        self.part(holds, lambda: self.tube(p, path, flat, angles * r.mean(), SOOT, "sleeve", 130.0))
        # THE CUFF: a hand long, turned back and two fingers wider, with two steel buttons.
        rows = [-1, -1, -2, -4]
        more = (0.2, 1.9, 2.3, 2.6)
        q = np.stack([path[k] + (r[k] + m)[:, None] * (np.cos(angles)[:, None] * up[k] + np.sin(angles)[:, None] * across[k]) for k, m in zip(rows, more, strict=True)])
        self.part(holds, lambda: self.tube(q, path[rows], np.broadcast_to(np.array((0, 2, 8, 16.0))[:, None], q.shape[:2]), angles * r.mean(), 0.115, "cuff", 20.0))

        def buttons():
            for k, m in ((-2, 2.9), (-3, 3.1)):
                at = path[k] + (r[k][5] + m) * across[k]
                self.yard.lathe("button", [(1.5, -0.7), (1.4, 0.3), (0.2, 0.9)], at, LIE_X, 7, "strap", 0.66)

        self.part(holds, buttons)

    def tube(self, p, path, length, round_, tone, name, shift):
        """A cloth round a way: its outside looks away from the way's own middle, ring by ring, so it is given ring by ring."""
        place = np.stack((back_and_forth(length + shift, WOOL_WIDE), back_and_forth(round_[None] + 11 + 0 * length, WOOL_HIGH)), -1)
        c = p[1, 0] - p[0, 0], p[0, 1] - p[0, 0]
        if np.cross(*c) @ (p[0, 0] - path[0]) < 0:
            p, place = p[:, ::-1], place[:, ::-1]
        self.yard.skin(name, p, place, "wool", tone, True, None, inner=0.055)

    def skirt(self, side):
        """One half, from the front edge round his side to the split behind. IT FALLS FROM THE BELT: as wide as the coat is there, gathered, and wider only as it goes down."""
        s = 1 if side == "_l" else -1
        columns, rows = 57, 22
        row = int(np.argmin(np.abs(self.shell_z - (self.belt - 2))))
        # BEHIND THEY LAP OVER EACH OTHER by two fingers, the left one outside, so that nothing of him is seen through the split while he stands.
        turn = np.linspace(-np.pi / 2 + self.opening(0) + 0.02, np.pi / 2 + 0.10, columns)
        angle = turn if s > 0 else np.pi - turn
        angle = np.where(angle < self.shell_turn[row][0], angle + 2 * np.pi, angle)
        held = np.interp(angle, self.shell_turn[row], self.shell[row]) + (0.9 if s > 0 else 0.2)
        long = self.belt - 1.5 - self.hem
        lengths = long * (1.0 + 0.05 * np.sin(turn)) * placed.ragged(columns, 650 + s, 0.035, ((0.83, 0.10, 0.05), (0.30, 0.06, 0.04)))
        # CLOSER TOGETHER UNDER THE BELT, where the gathers are.
        down = np.linspace(0, 1, rows)[:, None] ** 1.35 * lengths[None]
        # NEVER IN HIM: what he is at each height with a string pulled round it.
        high = np.linspace(self.belt - 1.5, self.hem, 24)
        him = rings(self.f.of("pelvis", "thigh", "calf"), [(z, self.middle) for z in high], angle, 1.4)
        him = np.stack([np.interp(down[:, k], self.belt - 1.5 - high, him[:, k]) for k in range(columns)], 1)
        folds, inward = self.gathers(held * np.abs(turn - turn[0]), down, 660 + s)
        r = held + FLARES * smooth(down / FLARES_OVER) + 0.045 * np.clip(down - FLARES_OVER, 0, None) + folds
        r = np.maximum(r, him + 0.4 * (inward + folds))
        p = np.stack((self.middle[0] + np.cos(angle) * r, self.middle[1] + np.sin(angle) * r, self.belt - 1.5 - down), -1)
        self.skirts = getattr(self, "skirts", []) + [p]
        run = held.mean() * 1.25 * np.broadcast_to(np.abs(turn - turn[0]), down.shape)
        place = np.stack((back_and_forth(down + 30, WOOL_WIDE), back_and_forth(run + 15 + 20 * s, WOOL_HIGH)), -1)
        self.part(self.skirt_holds(side), lambda: self.yard.skin("skirt", p, place, "wool", SOOT, True, None, inner=0.055, out=(*self.middle, self.belt - 40)))

    def gathers(self, along, down, seed):
        """Folds of cloth held by a belt: each of a width of its own, flat where it is held and deeper below. The narrow ones run out within a hand or two, the wide ones go down to the
        hem. Gives how far each place lies inside the outermost cloth (0 and less), and how far it could."""
        rng = np.random.default_rng(seed)
        ends = [0.0]
        while ends[-1] < along.max() + 9:
            ends.append(ends[-1] + rng.choice((3.8, 5.0, 8.5, 12.5), p=(0.3, 0.25, 0.25, 0.2)) * rng.uniform(0.9, 1.12))
        ends = np.array(ends)
        # THEY DO NOT FALL LIKE RULED LINES.
        where = np.clip(along[None] + 0.03 * down * np.sin(along[None] / 7.0 + seed), 0, along.max())
        which = np.clip(np.searchsorted(ends, where, side="right") - 1, 0, len(ends) - 2)
        wide = np.diff(ends)[which]
        bump = np.sin(np.pi * (where - ends[which]) / wide) ** 0.9
        runs_out = np.where(wide < 5.8, 1 - smooth((down - 4) / (6.0 * wide)), 1.0)
        deep = mix(0.9, np.minimum(0.42 * wide, 3.4), smooth(down / 22.0))
        return deep * (mix(0.6, bump, runs_out) - 1), deep

    def buttons(self):
        """Down both front edges, steel."""
        def made():
            for k in range(3, 13, 2):
                for edge, way in ((0, 1), (-1, -1)):
                    a = self.shell_turn[k][edge] + way * 5.0 / self.shell[k][edge] * (1 + 0.14 * max(k - 4, 0))
                    if k < 6:
                        at = self.on_the_shell(k, a, 0.9)
                        self.yard.lathe("button", [(1.7, -0.9), (1.6, 0.4), (0.2, 1.1)], at, LEVEL @ LIE_Y, 8, "strap", 0.66)
        self.part(self.trunk_holds, made)

    def build(self):
        self.upper()
        self.collar()
        self.girdle()
        for side in ("_l", "_r"):
            self.sleeve(side)
            self.skirt(side)
        self.buttons()
        return self


#: Lays a lathe's axis along -y, before him.
LIE_Y = np.array(((1.0, 0, 0), (0, 0, -1.0), (0, 1.0, 0)))


def net(coat: Coat) -> dict:
    """The whole as one net: corners, faces, colours, places, looks, slots and up to four bones a corner."""
    body = coat.yard.body
    corners, faces, tone, soil, laid = body.all()
    bones = sorted({name for one in coat.weights for name in one})
    table = np.zeros((len(corners), len(bones)))
    first = 0
    for held, part in zip(coat.weights, body.corners, strict=True):
        for name, share in held.items():
            table[first:first + len(part), bones.index(name)] = share
        first += len(part)
    table = np.clip(table, 0, None)
    least = np.sort(table, axis=1)[:, -4][:, None] if len(bones) > 4 else 0
    table = np.where(table >= least, table, 0)
    table /= table.sum(1, keepdims=True)
    used, slot = np.unique(body.slots(), return_inverse=True)
    return {"corners": corners, "faces": faces, "color": np.c_[tone, soil, body.burnt(), np.concatenate(body.glow)], "places": laid / SIZE, "slot": slot, "slots": ["war_" + SLOTS[k] for k in used],
            "looks": body.looks(), "bones": bones, "weights": table}


def told(figure: Figure, coat: Coat, made: dict) -> dict:
    low, high = made["corners"].min(0), made["corners"].max(0)
    return {"slots": made["slots"], "triangles": int(2 * len(made["faces"])), "bones": made["bones"], "low": [round(float(v), 1) for v in low], "high": [round(float(v), 1) for v in high],
            "belt": round(float(coat.belt), 1), "hem": round(float(coat.hem), 1)}


def write(folder: pathlib.Path, figure: Figure, made: dict) -> None:
    import bpy
    from mathutils import Matrix

    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = 0.01
    # THIS NAME ONLY: the engine leaves out a node called Armature and makes one more bone out of any other.
    holder = bpy.data.objects.new("Armature", bpy.data.armatures.new("Armature"))
    bpy.context.scene.collection.objects.link(holder)
    bpy.context.view_layer.objects.active = holder
    needed = set()
    for bone in made["bones"]:
        while bone is not None:
            needed.add(bone)
            bone = figure.parent[bone]
    bpy.ops.object.mode_set(mode="EDIT")
    for bone in (b for b in figure.bones if b in needed):
        one = holder.data.edit_bones.new(bone)
        one.head, one.tail = (0, 0, 0), (0, 4, 0)
        one.matrix = Matrix(figure.table(bone).tolist())
    for bone in needed:
        if figure.parent[bone]:
            holder.data.edit_bones[bone].parent = holder.data.edit_bones[figure.parent[bone]]
    bpy.ops.object.mode_set(mode="OBJECT")
    mesh = bpy.data.meshes.new(NAME)
    for slot in made["slots"]:
        mesh.materials.append(bpy.data.materials.new(slot))
    mesh.from_pydata(made["corners"].tolist(), [], made["faces"].tolist())
    mesh.polygons.foreach_set("material_index", made["slot"].astype(np.int32))
    mesh.polygons.foreach_set("use_smooth", np.ones(len(mesh.polygons), bool))
    mesh.uv_layers.new(name="UV0").uv.foreach_set("vector", made["places"].astype(np.float32).ravel())
    mesh.color_attributes.new("Col", "FLOAT_COLOR", "CORNER").data.foreach_set("color", made["color"][made["faces"].ravel()].astype(np.float32).ravel())
    mesh.normals_split_custom_set(made["looks"].reshape(-1, 3).tolist())
    if len(mesh.polygons) != len(made["faces"]):
        raise RuntimeError("Blender dropped faces")
    thing = bpy.data.objects.new(NAME, mesh)
    bpy.context.scene.collection.objects.link(thing)
    for k, bone in enumerate(made["bones"]):
        group = thing.vertex_groups.new(name=bone)
        for i in np.flatnonzero(made["weights"][:, k] > 0.001).tolist():
            group.add((i,), float(made["weights"][i, k]), "REPLACE")
    thing.parent = holder
    thing.modifiers.new("Armature", "ARMATURE").object = holder
    for one in bpy.context.scene.objects:
        one.select_set(True)
    bpy.ops.export_scene.fbx(filepath=str(folder / f"{NAME}.fbx"), use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, mesh_smooth_type="EDGE",
                             use_tspace=False, primary_bone_axis="Y", secondary_bone_axis="X", armature_nodetype="NULL", axis_forward="-Z", axis_up="Y", use_mesh_modifiers=False, colors_type="LINEAR")


def made_for(folder):
    figure = Figure(folder)
    coat = Coat(figure).build()
    return figure, coat, net(coat)


if __name__ == "__main__":
    given = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else sys.argv[1:]
    if len(given) == 2:
        to = pathlib.Path(given[0])
        to.mkdir(parents=True, exist_ok=True)
        figure_, coat_, made_ = made_for(given[1])
        write(to, figure_, made_)
        (to / "commander_coat.json").write_text(json.dumps(told(figure_, coat_, made_), indent=1))
        print("COMMANDER COAT: wrote", to / f"{NAME}.fbx")
    elif len(given) == 1:
        print(json.dumps(told(*made_for(given[0])), indent=1))
    else:
        print(__doc__)
        sys.exit(2)
