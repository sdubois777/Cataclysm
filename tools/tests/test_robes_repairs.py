"""The robes' three repairs of 2026-12-31: dark spots in the baked cloth, a circlet on the heads the game has, and covered skin that lies deeper."""

from __future__ import annotations

import pathlib
import sys
import types

import numpy as np
import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tools" / "models")]

import gear_look_iron as iron  # noqa: E402
import gear_look_robes as robes  # noqa: E402
import gear_wear  # noqa: E402
import generate_player_gear as brought  # noqa: E402
import player_leather_game as leather  # noqa: E402
import player_mended_pictures as mended  # noqa: E402
import player_worn_on_heads as on_heads  # noqa: E402


def cloth(side=320):
    """A field of wool beside the lining, black between, with one dark spot in the wool; and a second picture that says where each point comes from."""
    rows, columns = np.mgrid[0:side, 0:side]
    colour = np.zeros((side, side, 3), np.uint8)
    colour[8:-8, 8:200] = (50, 51, 64)
    colour[8:-8, 224:-8] = (12, 12, 14)
    colour[8:-8, 224:230] = (2, 2, 2)
    colour[100:130, 90:140] = (13, 11, 10)
    return {"colour": colour, "normal": np.dstack([rows, columns]).astype(float)}


def test_a_dark_spot_is_filled_with_cloth_from_one_place_in_every_picture_and_the_lining_stays():
    some = cloth()
    was = {kind: one.copy() for kind, one in some.items()}
    spots = mended.mend(some)
    assert len(spots) == 1 and spots[0][1] == 30 * 50
    wool = some["colour"][8:-8, 8:200]
    assert wool.sum(2).min() > mended.DARK * np.median(wool.sum(2)) and (wool == (50, 51, 64)).all()
    across, down = spots[0][2]
    inside = np.s_[100:130, 90:140]
    assert np.allclose(some["normal"][inside] - was["normal"][inside], (down, across))                       # the same cloth, not a mean of it
    far = np.ones(some["colour"].shape[:2], bool)
    far[70:160, 60:170] = False
    assert all((some[kind][far] == was[kind][far]).all() for kind in some)


def test_a_spot_with_no_whole_cloth_in_its_field_is_said():
    some = {"colour": np.full((160, 160, 3), 60, np.uint8)}
    some["colour"][40:120:6, :] = 5
    some["colour"][::6] = 5
    with pytest.raises(ValueError, match="no whole cloth"):
        mended.mend(some)


def egg(wide=7.3, deep=8.8):
    """A head: corners on an egg round (0, -2, 170), as close together as a real one's."""
    up, round_ = np.meshgrid(np.radians(np.arange(-60, 61, 3)), np.radians(np.arange(0, 360, 4)))
    return np.stack([wide * np.cos(up) * np.sin(round_), deep * np.cos(up) * np.cos(round_) - 2.0, 170.0 + 11.0 * np.sin(up)], -1).reshape(-1, 3)


def ring(radius=8.3):
    round_ = np.radians(np.arange(0, 360, 5))
    return np.vstack([np.stack([r * np.sin(round_), r * np.cos(round_), np.full(len(round_), z)], -1) for r in (radius, radius + 0.3) for z in (174.0, 175.0)])


def test_a_ring_lies_close_on_the_forehead_and_further_off_where_hair_is():
    skull, band = egg(), ring()
    assert on_heads.gaps(band, skull, on_heads.middle_of(band, skull)).min() < 0.0                                # made for another head, it sinks in
    middle, go = on_heads.moves(band, skull)
    made = on_heads.fitted(band, middle, go)
    off, angle = on_heads.gaps(made, skull, middle), np.abs(on_heads.turned(made, middle)[0])
    assert off[angle < 20].min() == pytest.approx(on_heads.FOREHEAD, abs=0.1) and off[angle > 90].min() == pytest.approx(on_heads.AROUND, abs=0.1)
    assert (made[:, 2] == band[:, 2]).all()
    larger = egg(9.0, 8.8)
    both = on_heads.fitted(band, *on_heads.moves(band, skull, [larger]))
    assert on_heads.gaps(both, larger, middle).min() > 0.0 and on_heads.gaps(both, skull, middle)[angle < 20].min() < on_heads.FOREHEAD + 0.1
    stone = band[:4] * (1.0, 1.0, 1.0)
    carried = on_heads.fitted(stone, middle, go, whole=True)
    assert np.allclose(carried - stone, (carried - stone)[0])                                                     # a stone keeps its shape


WORK = pathlib.Path("C:/gr1_shots/w")


@pytest.mark.skipif(not on_heads.HEADS.is_dir() or not (WORK / "light_Man_Middle.npz").is_file(), reason="the heads' files and the robes' nets are not on this machine")
@pytest.mark.parametrize("sex", ["Man", "Woman"])
def test_the_circlet_is_out_of_all_heads_of_the_game(sex):
    points = np.load(WORK / f"light_{sex}_Middle.npz")
    for name in (robes.RING, *robes.ON_RING):
        made = robes.placed(WORK, sex, name, points[name].astype(float))
        for file in sorted(on_heads.HEADS.glob(f"{sex}[A-Z]/{sex}[A-Z]_L0.fbx")):
            skull = on_heads.head(file.parent.name)
            off = on_heads.gaps(made, skull, on_heads.middle_of(points[robes.RING], skull))
            assert off.min() > 0.0, (name, file.parent.name)


def test_only_the_covers_of_robes_and_leather_lie_deeper():
    assert robes.DEEPER == leather.DEEPER == 0.8 and not hasattr(iron, "DEEPER")
    told = {"meshes": {}, "covers": {"Chest": {"look": "A", "pictures": {}, "deeper": 0.8}, "Hands": {"look": "B", "pictures": {}}}}
    assert brought.deeper_of(told) == {"A": 0.8}
    parent, looks = ((ROOT / "tools" / name).read_text(encoding="utf-8") for name in ("generate_player_clothes.py", "generate_player_gear.py"))
    assert "parameter_name=DEEP, default_value=False" in parent and "(sunk(g), where.MP_WORLD_POSITION_OFFSET)" in parent
    assert "MP_WORLD_POSITION_OFFSET" not in looks and looks.count("clothes.lie_deeper(fx, one, deeper[name])") == 1


class Parent:
    """A parent in the editor, as far as `solid_lacks` asks it: every parameter and flag is there, `reads` are its places' own pictures."""

    def __init__(self, reads: dict):
        self.reads = reads

    def get_editor_property(self, _):
        return True


class Library:
    get_texture_parameter_names = staticmethod(lambda look: list(look.reads))
    get_scalar_parameter_names = staticmethod(lambda look: [gear_wear.CONDITION, gear_wear.TOLD])
    get_vector_parameter_names = staticmethod(lambda look: [gear_wear.BARE, gear_wear.BEATEN, gear_wear.FADED, *gear_wear.OF_METAL])
    get_static_switch_parameter_names = staticmethod(lambda look: [gear_wear.WORN])
    get_material_default_texture_parameter_value = staticmethod(lambda look, kind: look.reads[kind])


def test_the_metal_parent_is_named_when_its_places_read_other_pictures_than_the_linens():
    picture = lambda name: types.SimpleNamespace(get_name=lambda: name)                                  # noqa: E731
    linen = {kind: picture(f"T_Linen_Man_{kind}") for kind in brought.PICTURES}
    fx, right = types.SimpleNamespace(LIBRARY=Library), {**linen, gear_wear.WEAR: linen["Masks"]}
    assert brought.solid_lacks(fx, Parent(right), linen) == []
    for kind in right:
        for other in (picture("T_Robes_Head_Man_Solid_Color"), None):                                    # another look's, or one that is gone
            lacks = brought.solid_lacks(fx, Parent({**right, kind: other}), linen)
            assert len(lacks) == 1 and right[kind].get_name() in lacks[0] and f"its {kind} " in lacks[0]
    text = (ROOT / "tools" / "generate_player_gear.py").read_text(encoding="utf-8")
    built = text[text.index("def build("):]
    assert built.index("parents_of(fx, told, linen) if all(") < built.index("library.delete_directory(root)")     # while the old pictures are still there


def test_the_throat_has_room_alike_on_every_body_and_nothing_else_moves():
    where, wide, way = robes.ROOM["Man"]
    middle = np.array([where, (where[0] + wide, where[1], where[2]), (0.0, 7.0, 155.0)])
    for body in (middle, middle + (1.0, -2.0, 0.5)):
        assert np.allclose(robes.with_room(body, middle, where, wide, way) - body, [way, (0, 0, 0), (0, 0, 0)])
    assert np.linalg.norm(way) <= 0.5 and "Woman" not in robes.ROOM
