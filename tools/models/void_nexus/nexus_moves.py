"""The Nexus's movements on the bones of his light body, as the game gets them: the postures of `nexus_rig.py` on the skeleton of
`nexus_b_rig.py`, and on top of them what keeps the whole body alive in every movement.

THE WHOLE BODY TAKES PART (the owner, 2026-12-24, on the hounds: "just moving their legs"):
- the tentacles follow late (`nexus_rig.LATE`, unchanged);
- THE SKIN BREATHES OUT OF STEP: the hump, both shoulders and the ring of the mouth each swell and sink in their own time, so that no two
  parts of him are at the top of a breath together;
- EVERY EYE LOOKS FOR ITSELF: each of the nineteen small eyes and the great one turns towards where the player stands, each a little later
  than the others and no further than `EYE_TURNS` degrees, and each jumps a little aside at its own moments, as an eye does.

A movement that goes round (Idle, the turns) lasts a whole number of every breath and of every eye's jumps, so its last picture is its first.
Lengths here are the body's own; `Moves` gives places in the game's centimetres. It needs no Blender: the folder `nobpy` beside it
stands in for it where none is there.
"""

from __future__ import annotations

import pathlib
import sys
from typing import NamedTuple

sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent), str(pathlib.Path(__file__).resolve().parents[1])]
import nexus_b_rig as nr  # noqa: E402
import numpy as np  # noqa: E402
from voidling_rig import about, ease  # noqa: E402

G = nr.G


class Clip(NamedTuple):
    make: object
    seconds: float
    loops: bool
    rate: int
    #: When its blow lands, in seconds from its start; None for a movement without one.
    hit: float | None


CLIPS = {name: Clip(*row) for name, row in nr.CLIPS.items()}
#: How strongly each set of pictures mirrors the light, as `void_nexus_import.py` sets it in the game.
SHINES = {"skin": 0.15, "mouth": 0.25}

#: One breath of the whole body, in seconds: Idle is one breath long.
BREATH = 5.0
#: What swells by itself: the bone, how far its part goes out and back (the body's own lengths; 1 is 1.7 cm in the game), how many times in one
#: breath of the body, and how far through its own breath it is when the body begins one.
BREATHES = (("hump", 3.2, 1, 0.31), ("upperarm_l", 2.0, 2, 0.12), ("upperarm_r", 2.2, 1, 0.68), ("trunk_2", 1.6, 2, 0.55))
#: The ring of the mouth: how far each petal goes out, and how many waves stand round the ring.
MOUTH_BREATHES, MOUTH_WAVES = 1.8, 2
#: The most an eye turns from where it was built, in degrees, and how far its own jumps go.
EYE_TURNS, EYE_JUMPS = 17.0, 5.0
#: Where the player is taken to stand while no movement says otherwise: 5 m before him, at the height of a chest.
PLAYER = np.array((0.0, -500.0, 120.0)) / G


def _luck(k, n):
    """The same few numbers between 0 and 1 for the eye `k`, every time."""
    return np.random.default_rng(7000 + k).random(n)


class Moves:
    """The skeleton of the light body in `folder` and every movement on it."""

    def __init__(self, folder):
        q = np.load(pathlib.Path(folder) / "nexus.npz")
        self.names = [str(b) for b in q["bones"]]
        self.r = nr.Rig(nr.built(5.0))
        assert list(self.r.names) == self.names, "the light body has other bones than the movements"
        self.r.place = {n: q["at"][k] / G for k, n in enumerate(self.names)}
        self.place = {n: q["at"][k].astype(float) for k, n in enumerate(self.names)}
        self.parent = {n: (str(p) or None) for n, p in zip(self.names, q["parents"], strict=True)}
        below = {n: [] for n in self.names}
        for n in self.names:
            over = self.parent[n]
            while over:
                below[over].append(n)
                over = self.parent[over]
        self.below = below
        rest = self.r.place
        self.swells = []
        for bone, far, times, first in BREATHES:
            way = rest[bone] - rest[self.parent[bone]]
            self.swells.append((bone, far * way / np.linalg.norm(way), times, first))
        rings = sorted({n.rsplit("_", 1)[0] for n in self.names if n.startswith("mouth_")})
        for ring in rings:
            some = sorted((n for n in self.names if n.startswith(ring + "_")), key=lambda n: int(n.rsplit("_", 1)[1]))
            middle = np.mean([rest[n] for n in some], axis=0)
            for k, n in enumerate(some):
                way = rest[n] - middle
                self.swells.append((n, MOUTH_BREATHES * way / np.linalg.norm(way), 1, MOUTH_WAVES * k / len(some)))
        self.eyes = []
        normals = [n for _, n, _, _ in self.r.s.eyes] + [self.r.eye.m[:, 2]]
        for k, (name, n) in enumerate(zip([f"eye_{i + 1}" for i in range(len(self.r.s.eyes))] + ["eye_great"], normals, strict=True)):
            n = np.asarray(n, float) / np.linalg.norm(n)
            a = np.cross(n, (0.0, 0.0, 1.0))
            a = a / np.linalg.norm(a) if np.linalg.norm(a) > 0.2 else np.array((1.0, 0.0, 0.0))
            late, every, first = _luck(k, 3)
            # HOW LATE it follows (0.08 to 0.5 s), and how often it jumps: 3 to 8 times in one breath of the body, a whole number.
            self.eyes.append((name, n, a, np.cross(n, a), 0.08 + 0.42 * late, 3 + int(every * 6), first))

    # what lives by itself ------------------------------------------------------------------------------------------------

    def _breathe(self, bones, t, home):
        for bone, way, times, first in self.swells:
            turn = bones[self.parent[bone]][0]
            by = turn @ way * ((1 - home) * np.sin(2 * np.pi * (times * t / BREATH + first)) + home * np.sin(2 * np.pi * first))
            for n in (bone, *self.below[bone]):
                bones[n] = (bones[n][0], bones[n][1] + by)

    def _look(self, bones, t, player, home):
        for k, (name, n, a, b, late, times, first) in enumerate(self.eyes):
            turn, at = bones[name]
            where = player(max(t - late, 0.0))
            to = turn.T @ (where - at)
            to = to / max(np.linalg.norm(to), 1e-9)
            # HOW FAR ASIDE the player stands from where this eye looks, along its two own axes; never further than it can turn.
            u, v = np.degrees(np.arctan2(to @ a, max(to @ n, 0.2))), np.degrees(np.arctan2(to @ b, max(to @ n, 0.2)))
            far = np.hypot(u, v)
            u, v = (u, v) if far <= EYE_TURNS else (u * EYE_TURNS / far, v * EYE_TURNS / far)
            jump = lambda s, k=k, times=times, first=first: (_luck(1000 * (k + 1) + int(np.floor(times * s / BREATH + first)) % times, 2) - 0.5) * 2 * EYE_JUMPS  # noqa: E731
            ju, jv = (1 - home) * jump(t) + home * jump(0.0)
            bones[name] = (turn @ about(b, u + ju) @ about(a, -(v + jv)), at)

    def bones(self, clip, t, player=None):
        """Every bone's turn and place (the game's centimetres) in the movement `clip` after `t` seconds."""
        pose, row = nr.pose_at(clip, t), CLIPS[clip]
        bones = dict(self.r.solve(pose))
        # A MOVEMENT THAT ENDS HAS TO END WHERE THE NEXT ONE BEGINS: in its last 0.3 s every breath and every eye goes to where it is at nought.
        home = 0.0 if row.loops else float(ease((t - row.seconds + 0.3) / 0.3))
        self._breathe(bones, t, home)
        spin = nr.turned(0, 0, pose.spin)
        self._look(bones, t, player or (lambda _: spin @ PLAYER), home)
        return {n: (np.asarray(turn), np.asarray(at) * G) for n, (turn, at) in bones.items()}

    def pictures(self, clip):
        """The movement's pictures, its last one at its full length; one that goes round ends as it begins."""
        row = CLIPS[clip]
        count = int(round(row.seconds * row.rate))
        return [self.bones(clip, row.seconds * i / count if not (row.loops and i == count) else 0.0) for i in range(count + 1)]
