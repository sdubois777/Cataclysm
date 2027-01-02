"""What the Siege Commander wears and his orders raise (`tools/models/commander_things.py`, `commander_coat.py`), on a body made up of tubes: his own is bought and not here."""
from __future__ import annotations

import pathlib
import re
import sys

import numpy as np
import pytest

HERE = pathlib.Path(__file__).resolve().parents[1]
sys.path[:0] = [str(HERE), str(HERE / "models")]
import commander_coat  # noqa: E402
import commander_things as things  # noqa: E402

SOURCE = HERE.parent / "game/Source/Cataclysm/Character"
BONES = {"root": (None, 0, 0, 0), "pelvis": ("root", 0, 0, 102), "spine_01": ("pelvis", 0, 1, 112), "spine_02": ("spine_01", 0, 1, 125), "spine_03": ("spine_02", 0, 2, 138),
         "neck_01": ("spine_03", 0, 0, 160), "head": ("neck_01", 0, -3, 168)}
for _side, _x in (("_l", 1), ("_r", -1)):
    BONES |= {"clavicle" + _side: ("spine_03", 4 * _x, 2, 152), "upperarm" + _side: ("clavicle" + _side, 20 * _x, 0, 152), "lowerarm" + _side: ("upperarm" + _side, 40 * _x, 0, 130),
              "hand" + _side: ("lowerarm" + _side, 58 * _x, 8, 111), "thigh" + _side: ("pelvis", 10 * _x, 0, 98), "calf" + _side: ("thigh" + _side, 13 * _x, 1, 54), "foot" + _side: ("calf" + _side, 15 * _x, -3, 12)}


@pytest.fixture(scope="module")
def dressed(tmp_path_factory):
    folder, rng = tmp_path_factory.mktemp("body"), np.random.default_rng(1)
    at = {name: np.array(row[1:], float) for name, row in BONES.items()}
    lines = ["bone,parent,x,y,z,qx,qy,qz,qw"] + [f"{name},{row[0] or '-'},{row[1]},{row[2]},{row[3]},0,0,0,1" for name, row in BONES.items()]
    (folder / "Murdock.bones.csv").write_text("\n".join(lines), encoding="utf-8")
    skin = ["x,y,z,bone,share,section"]

    def tube(bone, a, b, first, last, flat=1.0):
        way = (b - a) / np.linalg.norm(b - a)
        u = np.cross(way, (0.3, 1.0, 0.1))
        u /= np.linalg.norm(u)
        for t, c in zip(rng.random(600), rng.random(600) * 2 * np.pi, strict=True):
            out = (np.cos(c) * u + np.sin(c) * np.cross(way, u)) * (first + (last - first) * t)
            p = a + (b - a) * t + out * (1.0, flat, 1.0)
            skin.append(f"{p[0]:.2f},{p[1]:.2f},{p[2]:.2f},{bone},1.0,0")

    for bone, low, high, first, last in (("pelvis", 92, 108, 18, 17), ("spine_01", 108, 124, 17, 17), ("spine_02", 124, 138, 18, 21), ("spine_03", 138, 158, 22, 10)):
        tube(bone, np.array((0.0, 0, low)), np.array((0.0, 0, high)), first, last, 0.75)
    tube("neck_01", np.array((0.0, 0, 158)), np.array((0.0, -2, 168)), 7, 6)
    tube("head", np.array((0.0, -3, 166)), np.array((0.0, -3, 186)), 9, 8)
    for side in ("_l", "_r"):
        for bone, until, first, last in (("clavicle", "upperarm", 8, 8), ("upperarm", "lowerarm", 7, 5.5), ("lowerarm", "hand", 5.5, 4), ("thigh", "calf", 10, 7), ("calf", "foot", 6.5, 5)):
            tube(bone + side, at[bone + side], at[until + side], first, last)
    (folder / "Murdock.points.csv").write_text("\n".join(skin), encoding="utf-8")
    return commander_coat.made_for(folder)


def test_each_corner_of_the_coat_follows_one_to_four_bones(dressed):
    weights = dressed[2]["weights"]
    assert np.allclose(weights.sum(1), 1.0) and (weights > 0).sum(1).max() <= 4


def test_the_coat_is_split_so_that_each_half_follows_its_own_leg(dressed):
    """A skirt in one piece would tear between the legs at every step."""
    made = dressed[2]
    bones, low = made["bones"], made["corners"][:, 2] < 60.0
    left, right = (made["weights"][:, bones.index(f"calf_{side}")] + made["weights"][:, bones.index(f"thigh_{side}")] for side in "lr")
    assert low.sum() > 500 and not (low & (left > 0.01) & (right > 0.01)).any()
    assert np.maximum(left, right)[low].min() > 0.3


def test_the_coat_lies_on_him_and_not_in_him(dressed):
    """Of his trunk behind and at the sides nothing looks out."""
    figure, coat, made = dressed
    skin = figure.of("spine_01", "spine_02", "spine_03")
    for p in skin[(skin[:, 1] > -4) & (skin[:, 2] < 150)][::7]:
        row = int(np.argmin(np.abs(coat.shell_z - p[2])))
        angle = np.arctan2(p[1] - coat.middle[1], p[0] - coat.middle[0])
        angle = angle if angle >= coat.shell_turn[row][0] else angle + 2 * np.pi
        assert np.hypot(*(p[:2] - coat.middle)) < np.interp(angle, coat.shell_turn[row], coat.shell[row]) + 1.0
    assert 2 * len(made["faces"]) < 20000


def test_the_coat_hides_neither_his_mask_nor_his_breast(dressed):
    """His men are brown as his iron is: the mask and the breast in the black coat are what he is found by. The owner chose them on 2027-01-01."""
    figure, coat, made = dressed
    corners = made["corners"] - (*coat.middle, 0)
    ahead = np.abs(np.arctan2(corners[:, 0], -corners[:, 1]))
    jaw, belt = figure.at("head")[2], coat.belt
    assert corners[corners[:, 2] > coat.neck + 3][:, 2].max() > jaw + 4, "no collar stands behind his head"
    assert ahead[corners[:, 2] > jaw - 2].min() > 1.2
    breast = (corners[:, 2] > mix_of(belt, coat.neck, 0.75)) & (corners[:, 2] < coat.neck)
    assert ahead[breast].min() > 0.6


def test_the_skirt_falls_from_the_belt_and_does_not_stand_out_under_it(dressed):
    """Seen in the first picture of the coat in the owner's armour, 2027-01-01: 6 cm wider on each side right below the belt, as the rim of a barrel."""
    _, coat, _ = dressed
    for half in coat.skirts:
        wide, down = np.hypot(half[..., 0], half[..., 1] - coat.middle[1]), coat.belt - half[..., 2]
        held = wide[0]
        assert (wide - held)[down < 8].max() < 1.5
        assert (wide - held)[(down > 30) & (down < 50)].max() > 3.0, "and it is wider below"
        # GATHERED, in folds of different widths.
        lies = np.flatnonzero(np.diff(np.sign(np.diff((wide - held)[6]))) > 0)
        assert len(lies) >= 4 and np.ptp(np.diff(lies)) >= 2


def mix_of(a, b, t):
    return a + (b - a) * t


def test_what_lies_over_the_coat_does_not_lift_it(tmp_path, monkeypatch):
    """The spiked plate on his shoulder is worn over the coat: a coat laid round it would stand off him by a hand."""
    lines = ["bone,parent,x,y,z,qx,qy,qz,qw"] + [f"{name},{row[0] or '-'},{row[1]},{row[2]},{row[3]},0,0,0,1" for name, row in BONES.items()]
    (tmp_path / "Worn.bones.csv").write_text("\n".join(lines), encoding="utf-8")
    (tmp_path / "Worn.points.csv").write_text("x,y,z,bone,share,section\n-40,0,160,spine_03,1.0,0\n-4,0,160,spine_03,1.0,0\n-40,0,160,spine_03,1.0,7\n", encoding="utf-8")
    assert len(commander_coat.Figure(tmp_path).of("spine_03")) == 3
    monkeypatch.setitem(commander_coat.OVER, "Worn", (("0", "spine_03", 9.0),))
    figure = commander_coat.Figure(tmp_path)
    assert len(figure.of("spine_03")) == 2 and figure.over.tolist() == [True, False, False]


def test_the_poles_are_told_apart_by_their_cloths():
    """One, two or three: what strikes first is read from anywhere."""
    wide = [np.ptp(things.kept(f"pole_{count}")["corners"][:, 0]) for count in (1, 2, 3)]
    assert wide[1] - wide[0] > 70.0 and wide[2] - wide[1] > 70.0


def test_the_flash_is_where_the_pistol_ends():
    told = re.search(r"PistolMuzzle\(([\d.]+), ([\d.]+), ([\d.]+)\)", (SOURCE / "CataclysmSiegeCommanderCharacter.cpp").read_text(encoding="utf-8"))
    aside, ahead, high = things.PISTOL_MUZZLE
    assert tuple(map(float, told.groups())) == (ahead, aside, high)
    corners = things.kept("pistol")["corners"]
    assert abs(corners[:, 1].max() - ahead) < 4.0
