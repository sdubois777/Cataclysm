"""The first of the Nexus's two tables: how far each large part of him moves in each movement, in the game's centimetres.

    python nexus_tables.py <folder of the light body> [<file to write>]

A part that stands still in a movement is the fault the owner named on 2026-12-24 ("just moving their legs"): every row must have every
part above `STILL` centimetres, and the table marks with a star what is not. An eye is measured by how far it turns, in degrees. The other
table, how far hard parts slide in the skin, is `hard_n.py`'s. It needs no Blender (`nexus_moves.py`).
"""

from __future__ import annotations

import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE / "nobpy"), str(HERE), str(HERE.parent)]
import nexus_moves as moves  # noqa: E402
import numpy as np  # noqa: E402

#: Less than this, in centimetres (degrees for the eyes), is standing still.
STILL = 2.0
#: A large part and the bones it is measured by: the one of them that moves farthest counts.
PARTS = {"trunk": ("chest",), "hump": ("hump",), "left hand": ("hand_l",), "right hand": ("hand_r",), "left elbow": ("lowerarm_l",), "right elbow": ("lowerarm_r",),
         "mouth": ("mouth_1_",), "floor tentacles": ("floor_",), "front tentacles": ("front_", "thin_"), "back tentacles": ("back_",), "lip tentacles": ("lip_",)}


def table(folder):
    of = moves.Moves(folder)
    which = {part: [n for n in of.names if any(n == w or (w.endswith("_") and n.startswith(w)) for w in some)] for part, some in PARTS.items()}
    eyes = [n for n in of.names if n.startswith("eye_")]
    rows = {}
    for clip, row in moves.CLIPS.items():
        poses = of.pictures(clip)
        assert all(np.isfinite(turn).all() and np.isfinite(at).all() for pose in poses for turn, at in pose.values()), clip
        if row.loops:
            assert max(np.abs(poses[0][n][1] - poses[-1][n][1]).max() for n in of.names) < 1e-6, f"{clip} does not end as it begins"
        first = poses[0]
        far = {part: max(np.linalg.norm(pose[n][1] - first[n][1]) for pose in poses for n in some) if some else float("nan") for part, some in which.items()}
        # AN EYE BY ITSELF: against the bone it sits on, or an eye on an arm would seem to look about whenever the arm goes up.
        own = lambda pose, n: pose[of.parent[n]][0].T @ pose[n][0]  # noqa: E731
        turns = [max(np.degrees(np.arccos(np.clip((np.trace(own(pose, n).T @ own(first, n)) - 1) / 2, -1, 1))) for pose in poses) for n in eyes]
        far["eyes, the stillest"], far["eyes, the liveliest"] = min(turns), max(turns)
        # HOW FAR ITS LAST PICTURE IS FROM ITS FIRST: nought for one that goes round, a few centimetres for an attack, which begins and ends as he
        # stands. Wake, Devour's three and Death each end where the next begins, or lie.
        far["end to beginning"] = max(np.linalg.norm(poses[-1][n][1] - first[n][1]) for n in of.names)
        rows[clip] = far
    return rows


def written(rows):
    parts = list(next(iter(rows.values())))
    lines = ["| Movement | " + " | ".join(parts) + " |", "|---|" + "---|" * len(parts)]
    for clip, far in rows.items():
        lines.append(f"| {clip} | " + " | ".join(f"{far[p]:.0f}{'*' if far[p] < STILL and p != 'end to beginning' else ''}" for p in parts) + " |")
    lines += ["", f"\\* less than {STILL:.0f} cm (degrees for the eyes). The four Struck movements are laid over whatever he does at that moment, so that a hit",
              "never stops a blow: his hands and floor tentacles are left to the movement under them."]
    return "\n".join(lines)


if __name__ == "__main__":
    text = written(table(sys.argv[1]))
    print(text)
    if len(sys.argv) > 2:
        pathlib.Path(sys.argv[2]).write_text(text + "\n", encoding="utf-8")
