"""Shell and thorns brought into the game's form: what is asked of a helmet and an ear, and a shoulder's shell that began inside the shoulder."""

from __future__ import annotations

import dataclasses
import pathlib
import sys

import numpy as np

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tools" / "models")]

import gear_look_shell as shell  # noqa: E402
import player_both_sliders as both  # noqa: E402
import player_shell_light as light  # noqa: E402


@dataclasses.dataclass
class Net:
    name: str
    points: np.ndarray


def plate(y: float, side: float = 3.0, cells: int = 6, back: bool = False):
    """(points, triangles) of an upright square at `y` that looks toward -y, or toward +y."""
    x, z = np.meshgrid(np.linspace(-side, side, cells + 1), np.linspace(-side, side, cells + 1))
    points = np.column_stack([x.ravel(), np.full(x.size, y), z.ravel()])
    a = (np.arange(cells)[:, None] * (cells + 1) + np.arange(cells)).ravel()
    faces = np.vstack([np.column_stack([a, a + 1, a + cells + 2]), np.column_stack([a, a + cells + 2, a + cells + 1])])
    return points, faces[:, ::-1] if back else faces


def test_the_back_of_an_ear_is_a_fold_and_a_forehead_is_none():
    head, faces = plate(0.0)
    ear, its = plate(-1.0, side=1.0, back=True)                  # a flap before the head that looks back at it
    points, all_ = np.vstack([head, ear]), np.vstack([faces, its + len(head)])
    ways = both.normals_of(points, all_)
    assert ways[0][1] < -0.99 and ways[-1][1] > 0.99
    middle_of_the_ear, corner_of_the_head = len(head) + len(ear) // 2, 0
    assert both.folded(np.array([middle_of_the_ear, corner_of_the_head]), points, ways, all_).tolist() == [True, False]


def test_a_shoulders_shell_is_laid_on_the_skin_with_its_thickness_and_its_thorn():
    skin, faces = plate(0.0, side=12.0, cells=24)
    some = []
    for side in ("_1", "_-1"):
        outer, _ = plate(-0.5, side=4.0, cells=8)
        outer[:, 1] += np.clip(-0.5 * outer[:, 0], 0.0, 1.5)    # its inner end lies 1 cm in the skin
        both_sides = np.vstack([outer, outer + (0.0, 0.4, 0.0)])
        thorn = np.array([(-3.0, 0.9, 0.0), (-3.0, -2.0, 0.0), (-2.9, 0.9, 0.1)])
        some += [Net("shoulder0" + side, both_sides), Net("shoulder0_spike_0" + side, thorn), Net("jerkin" + side, outer.copy())]
    was = [net.points.copy() for net in some]
    deep = light.off_the_skin(some, skin, faces, out=0.35)
    assert deep > 1.0
    for net, before in zip(some, was, strict=True):
        if net.name.startswith("jerkin"):
            assert (net.points == before).all()
        elif "spike" in net.name:
            assert np.allclose(net.points - before, (net.points - before)[0]) and net.points[0, 1] < before[0, 1]       # as one, and with its shell
        else:
            assert net.points[:, 1].max() <= -0.35 + 1e-6                                                                # nothing of it is in the skin
            half = len(before) // 2
            assert np.allclose(net.points[half:, 1] - net.points[:half, 1], 0.4, atol=0.2)
            far = before[:, 0] > 3.9
            assert np.abs(net.points[far] - before[far]).max() < 0.6


def test_every_thorn_of_a_shoulder_goes_with_its_own_shell_and_what_is_covered_is_not_left_out():
    assert set(shell.GOES_WITH) == {f"{lead}_spike" for lead in shell.GOES_WITH.values()}
    for slot, places in shell.COVERED.items():
        assert not set(places) & set(shell.HIDES[slot]) and slot in shell.COVERS, slot


def test_a_point_at_the_root_of_an_ear_lies_in_a_fold_and_one_on_a_cheek_does_not():
    points = np.array([(0, 0, 0), (1, 0, 0), (0, 1, 0), (1, 1, 0), (5, 5, 0), (0.5, -3, 0.5), (0.5, 3, 0.5), (0.5, 0, 4)], float)
    triangles = np.array([(0, 1, 2), (1, 3, 2), (5, 6, 7)])          # a floor and, beside the way straight up from its first corner, a wall
    ways = np.tile((0.0, 0.0, 1.0), (len(points), 1))
    told = both.folded(np.array([0, 4]), points, ways, triangles)
    assert told.tolist() == [True, False]


def test_a_sole_is_shut_below_and_looks_down():
    turn = np.linspace(0, 2 * np.pi, 26, endpoint=False)
    points = np.column_stack([4 * np.sin(turn), 13 * np.cos(turn), np.zeros(26)])
    faces, across = light.shut_below(points, np.arange(26))
    way = np.cross(points[faces[:, 1]] - points[faces[:, 0]], points[faces[:, 2]] - points[faces[:, 0]])
    assert len(faces) == 24 and (way[:, 2] < 0).all()
    whole = 0.5 * 26 * 4 * 13 * np.sin(2 * np.pi / 26)
    assert np.isclose(-way[:, 2].sum() / 2, whole)                                                                # all of it, and nothing twice
    assert across.min() >= 0 and across.max() <= 1


def test_the_shirts_open_edge_goes_in_under_the_skin_all_round():
    points = np.array([(0, 0, 0), (2, 0, 0), (2, 2, 0), (0, 2, 0), (1, 1, 0)], float)
    corners = np.array([(0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)])
    more, rim, hemmed = light.turned_in(points, np.tile((0.0, 0.0, 1.0), (5, 1)), corners, deep=0.3, on=0.1)
    assert sorted(rim.tolist()) == [0, 1, 2, 3]
    assert np.allclose(more[5:, 2], -0.3)
    assert (np.linalg.norm(more[5:, :2] - 1, axis=1) > np.linalg.norm(points[rim][:, :2] - 1, axis=1)).all()      # outwards, away from the cloth
    sides = {tuple(side) for face in hemmed.tolist() for side in ((face[0], face[1]), (face[1], face[2]), (face[2], face[0]))}
    assert all((b, a) in sides for a, b in ((0, 1), (1, 2), (2, 3), (3, 0)))                                     # no edge of the cloth is left open
