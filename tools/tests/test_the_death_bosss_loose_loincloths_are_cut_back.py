"""The loincloths of Death's boss whose loose end would stand off the body are cut back, and only those.

The owner, 2027-01-01, of grey strips of linen that stick out stiffly: "stone spurs". A corpse's loincloth turns with its corpse, so a
loose end hangs down only in the pose it was modelled in. `tools/models/abomination/light_trim.py` takes the loose faces away.
"""
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models" / "abomination"))
import light_trim  # noqa: E402

NAMES = ["root", "c_belly_0", "c_other", "c_arm_l_20", "c_arm_r_24", "c_belly_1"]


def body(folder: pathlib.Path, level: int = 0) -> pathlib.Path:
    """One triangle of flesh, and on each of two corpses a cloth face lying on it and one 30 cm away from it."""
    flesh = [[0, 0, 0], [10, 0, 0], [0, 10, 0]]
    near = [[1, 1, 2], [9, 1, 2], [1, 9, 2]]
    far = [[1, 1, 30], [9, 1, 30], [1, 9, 30]]
    half = [[1, 1, 3], [9, 1, 30], [1, 9, 30]]                # one corner on the body: it is where the cloth is held
    corners = np.array(flesh + near + far + half + near + far, float)
    faces = np.arange(len(corners)).reshape(-1, 3)
    bone = np.zeros((len(corners), 4), int)
    bone[3:12, 0], bone[12:, 0] = 1, 2
    weight = np.zeros((len(corners), 4))
    weight[:, 0] = 1.0
    stuff = np.array(["body", "hipcloth", "hipcloth", "hipcloth", "hipcloth", "hipcloth"])
    path = folder / f"body_{level}.npz"
    np.savez_compressed(path, corners=corners, faces=faces, bone=bone, weight=weight, stuff=stuff, part=np.arange(len(faces)))
    return path


def test_the_four_loose_loincloths_are_the_ones_measured():
    assert light_trim.LOOSE == ("c_arm_l_20", "c_arm_r_24", "c_belly_0", "c_belly_1")


def test_only_the_loose_faces_of_a_named_corpse_go(tmp_path):
    path = body(tmp_path)
    assert light_trim.trim(tmp_path, 0, NAMES) == (6, 5)
    after = np.load(path)
    assert after["part"].tolist() == [0, 1, 3, 4, 5], "the face 30 cm off the named corpse goes; the other corpse keeps its own"
    assert after["stuff"].tolist() == ["body", "hipcloth", "hipcloth", "hipcloth", "hipcloth"]
    assert len(after["corners"]) == 18, "no corner is taken away, so every bone's lever stays"


def test_a_second_run_changes_nothing_and_a_new_build_is_cut_again(tmp_path):
    path = body(tmp_path)
    light_trim.trim(tmp_path, 0, NAMES)
    assert light_trim.trim(tmp_path, 0, NAMES) == (6, 5)
    assert len(np.load(path)["faces"]) == 5
    body(tmp_path)
    assert light_trim.trim(tmp_path, 0, NAMES) == (6, 5), "a body without the mark is a new build"
    assert len(np.load(tmp_path / "body_0_untrimmed.npz")["faces"]) == 6
