"""A RING WORN ROUND THE HEAD, FITTED TO THE HEADS THE GAME HAS: `fitted` carries every point of it straight out from (or in to) the middle of the head, each
direction by one length, until its inner side lies as far off the head as asked: close on the forehead, further at the sides and behind, where hair lies under
it. Faces, heights and places in the pictures stay. THE HEAD IS READ FROM ITS FILE AT EVERY RUN and never kept here: it is Epic's. Numbers and numpy only."""

from __future__ import annotations

import functools
import pathlib
import re
import struct
import zlib

import numpy as np

#: The heads' files as the game has them, `<Face>/<Face>_L0.fbx`, and whose skull is fitted: nearly every face of a sex has this one's (`player_slider_ends`).
HEADS = pathlib.Path("C:/cl1_shots/faces/game_places")
WHOSE = {"Man": "ManB", "Woman": "WomanB"}
#: The faces with a skull of their own: the ring, one mesh for all, goes as much further out as the larger of them need to stay under it by `LEAST`.
OTHERS = {"Man": ("ManA", "ManC"), "Woman": ("WomanA", "WomanC")}
LEAST = 0.1
FOREHEAD, AROUND = 0.3, 0.9      # cm off the head
FRONT, SIDE = 30.0, 75.0         # degrees from straight ahead: to the first the forehead's, from the second on the sides'
STEP, WIDE = 2.0, 8.0            # degrees between two directions; how far beside one the ring's points are asked for it


@functools.lru_cache(maxsize=32)
def head(face: str) -> np.ndarray:
    """The corners of a head's file in cm: the longest list of `Vertices` in it."""
    told, best, at = (HEADS / face / f"{face}_L0.fbx").read_bytes(), np.zeros(0), -1
    while (at := told.find(b"\x08Verticesd", at + 1)) >= 0:
        many, packed, size = struct.unpack("<III", told[at + 10:at + 22])
        if many > len(best):
            raw = told[at + 22:at + 22 + (size if packed else many * 8)]
            best = np.frombuffer(zlib.decompress(raw) if packed else raw, "<f8", many)
    points = best.reshape(-1, 3)
    return points * (100.0 if np.abs(points).max() < 5.0 else 1.0)


def _list(told: bytes, at: int) -> np.ndarray:
    """The list of numbers of an FBX file whose letter stands at `at`."""
    kind, size_of = {b"d": ("<f8", 8), b"f": ("<f4", 4), b"i": ("<i4", 4)}[told[at:at + 1]]
    many, packed, size = struct.unpack("<III", told[at + 1:at + 13])
    raw = told[at + 13:at + 13 + (size if packed else many * size_of)]
    return np.frombuffer(zlib.decompress(raw) if packed else raw, kind, many)


def ends(face: str) -> dict:
    """{"Middle" and the four ends of the two sliders: the corners of a head's file in cm}: what each end moves is kept there as a list of numbers and steps.
    For a file that counts in cm, as the game's heads do."""
    told = (HEADS / face / f"{face}_L0.fbx").read_bytes()
    points, name, at, out = head(face), re.compile(rb"((?:Weight|Muscle)_(?:Low|High))\x00\x01Geometry"), -1, {}
    named = [(m.start(), m.group(1).decode()) for m in name.finditer(told)]
    while (at := told.find(b"\x07Indexesi", at + 1)) >= 0:
        steps = told.find(b"\x08Verticesd", at)
        whose = [which for begins, which in named if begins < at]
        if steps < 0 or not whose:
            continue
        which, rows, by = whose[-1], _list(told, at + 8), _list(told, steps + 9).reshape(-1, 3)
        if which not in out and len(rows) == len(by):
            out[which] = points.copy()
            out[which][rows] += by
    return {"Middle": points, **out}


def turned(points: np.ndarray, middle: np.ndarray):
    """Each point's direction from straight ahead (-y), in degrees, and how far from the middle it is, seen from above."""
    off = points[:, :2] - middle
    return np.degrees(np.arctan2(off[:, 0], -off[:, 1])), np.hypot(off[:, 0], off[:, 1])


def middle_of(ring: np.ndarray, skull: np.ndarray) -> np.ndarray:
    """The middle of the head, seen from above, at the height of the ring."""
    there = skull[np.abs(skull[:, 2] - np.median(ring[:, 2])) < 1.0][:, :2]
    return (there.min(0) + there.max(0)) / 2


def gaps(ring: np.ndarray, skull: np.ndarray, middle: np.ndarray) -> np.ndarray:
    """For every point of the ring how far outside the head it is, straight in to the middle: the head there is the mean of its four nearest corners."""
    (at, far), (angle, its) = turned(ring, middle), turned(skull, middle)
    out = []
    for one, r, z in zip(at, far, ring[:, 2], strict=True):
        beside = np.hypot(np.radians((angle - one + 180.0) % 360.0 - 180.0) * its, skull[:, 2] - z)
        near = np.argpartition(np.where(its > 4.0, beside, np.inf), 4)[:4]
        share = 1.0 / (beside[near] + 0.05)
        out.append(r - (its[near] * share).sum() / share.sum())
    return np.array(out)


def off_by(at: np.ndarray) -> np.ndarray:
    share = np.clip((np.abs(at) - FRONT) / (SIDE - FRONT), 0.0, 1.0)
    return FOREHEAD + (AROUND - FOREHEAD) * share * share * (3.0 - 2.0 * share)


def moves(ring: np.ndarray, skull: np.ndarray, others=()):
    """(the middle, how far each direction goes out): `ring` are the ring's points, `skull` the head's that is fitted, `others` heads that must go in too."""
    middle = middle_of(ring, skull)
    at, off = turned(ring, middle)[0], gaps(ring, skull, middle)
    less = np.minimum.reduce([np.full(len(at), np.inf), *(gaps(ring, one, middle) for one in others)])
    want = []
    for one in np.arange(-180.0, 180.0, STEP):
        near = np.abs((at - one + 180.0) % 360.0 - 180.0) < WIDE
        want.append(max(off_by(one) - off[near].min(), LEAST - less[near].min()))
    want = np.array(want)
    for _ in range(3):                                                           # the steps from corner to corner are smoothed away
        want = (np.roll(want, 1) + 2.0 * want + np.roll(want, -1)) / 4.0
    return middle, want


def fitted(points: np.ndarray, middle: np.ndarray, want: np.ndarray, whole: bool = False) -> np.ndarray:
    """The points moved out; `whole` carries a small thing (a stone) as one, by the length at its own middle."""
    angle, far = turned(points, middle)
    if whole:
        angle = np.full(len(points), turned(points.mean(0)[None], middle)[0][0])
    go = np.interp(angle, np.arange(-180.0, 180.0 + STEP, STEP), np.append(want, want[0]))
    off = (points[:, :2] - middle) / np.maximum(far, 1e-9)[:, None]
    if whole:
        mean = points.mean(0)[:2] - middle
        off = np.broadcast_to(mean / np.hypot(*mean), off.shape)
    out = np.array(points, float)
    out[:, :2] += off * go[:, None]
    return out
