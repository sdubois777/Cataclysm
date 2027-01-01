"""Mail and wool, "the tower guard" (`tools/models/player_mail.py`, `player_mail_laid.py`, `player_mail_grey.py`).

What needs no Blender is tested on made-up shapes. What is laid on the two bodies lies outside git (Epic's outlines are in it), so those tests
read the newest `laid_<Sex>_Middle*.npz` in `CATACLYSM_MAIL_WORK` (C:/gm1_shots/w without it) and say so when there is none."""

import importlib
import os
import pathlib
import sys
import types

import numpy as np
import pytest

MODELS = pathlib.Path(__file__).resolve().parents[1] / "models"
WORK = pathlib.Path(os.environ.get("CATACLYSM_MAIL_WORK", "C:/gm1_shots/w"))


@pytest.fixture(scope="module")
def mail():
    """The scripts, with nothing standing in for Blender but its name."""
    before = sys.modules.get("blender_kit")
    sys.path.insert(0, str(MODELS))
    sys.modules["blender_kit"] = types.SimpleNamespace(bpy=None)
    try:
        yield types.SimpleNamespace(**{k: importlib.import_module(k) for k in ("player_mail", "player_mail_laid", "player_mail_grey", "player_mail_colour", "player_mail_light")})
    finally:
        sys.path.remove(str(MODELS))
        sys.modules.pop("blender_kit")
        if before is not None:
            sys.modules["blender_kit"] = before
        for name in ("player_mail_real", "player_mail_laid", "player_mail_grey", "player_mail_colour", "player_mail_light", "player_robes_real"):
            sys.modules.pop(name, None)


@pytest.fixture(scope="module")
def laid(mail):
    """{sex: its parts}, both of one tag."""
    tags = {p.stem.removeprefix("laid_Man_Middle") for p in WORK.glob("laid_Man_Middle*.npz")} & {p.stem.removeprefix("laid_Woman_Middle") for p in WORK.glob("laid_Woman_Middle*.npz")}
    if not tags:
        pytest.skip(f"no laid mail for both bodies in {WORK}")
    tag = max(tags, key=lambda t: (WORK / f"laid_Woman_Middle{t}.npz").stat().st_mtime)
    return {sex: mail.player_mail_laid.parts_of(WORK / f"laid_{sex}_Middle{tag}.npz") for sex in ("Man", "Woman")}


def open_rims(points, faces):
    """The rims of a surface: for each its points. A face's edge that no other face has is a rim's."""
    edges = np.sort(np.vstack([faces[:, [k, (k + 1) % 4]] for k in range(4)]), 1)
    edges, many = np.unique(edges, axis=0, return_counts=True)
    after = {}
    for a, b in edges[many == 1]:
        after.setdefault(a, []).append(b)
        after.setdefault(b, []).append(a)
    rims = []
    while after:
        todo, rim = [next(iter(after))], []
        while todo:
            at = todo.pop()
            if at in after:
                rim.append(at)
                todo += after.pop(at)
        rims.append(points[rim])
    return rims


def made_up_foot():
    """A foot no person has: a long round thing 25 cm long with an ankle on it."""
    turn, t = np.meshgrid(np.linspace(0, 2 * np.pi, 60), np.linspace(0, np.pi, 80))
    foot = np.stack([10 + 4.2 * np.sin(t) * np.cos(turn), -6 + 12.5 * np.cos(t), np.clip(4 + 4 * np.sin(t) * np.sin(turn), 0, 9)], -1).reshape(-1, 3)
    return types.SimpleNamespace(corners=foot, trunk=np.ones(len(foot), bool), at={"foot_l": np.array([10.0, 3.0, 8.0])})


def test_the_shoe_is_closed_at_the_heel_and_at_the_toe(mail):
    points, faces = mail.player_mail_laid.closed_shoe(mail.player_mail_laid.shoe(made_up_foot()))
    assert open_rims(points, faces) == []
    corners = points[faces]
    inside = np.cross(corners[:, 2] - corners[:, 0], corners[:, 3] - corners[:, 1]) * 0.5
    assert (corners.mean(1) * inside).sum() / 3 > 500              # it looks outward: it holds its own room, cubic centimetres


def test_the_wool_falls_in_folds_from_the_shoulders_to_the_belt(mail):
    """Cloth and not a board: across any height but the last of the neck's the stripe rises and sinks by a centimetre or more."""
    x = np.linspace(-13, 13, 105)
    for which in ("front", "back"):
        for t in np.linspace(0.1, 0.95, 18):
            high = mail.player_mail_laid.stripe_folds(which, x, np.full(1, t))
            assert np.ptp(high) > 1.0, (which, t)
            ridges = (high[1:-1] > high[:-2]) & (high[1:-1] > high[2:]) & (high[1:-1] > 0.5)
            assert 2 <= ridges.sum() <= 3, (which, t)


def test_each_stuff_has_the_grey_the_sheet_is_read_by(mail):
    grey = {k: v[0] for k, v in mail.player_mail_grey.GREY.items()}
    assert (grey["leather"], grey["charcoal"], grey["mail"], grey["iron"], grey["wool"]) == (0.07, 0.07, 0.10, 0.22, 0.50)


def test_the_wool_is_the_one_pale_thing(mail):
    """Ordered: the wool clearly the brightest, iron and mail at 0.08 to 0.12, no area of plate smoother than 0.42, no mail rougher than 0.60."""
    c = mail.player_mail_colour
    light = {k: float(np.dot(look.tone, (0.2126, 0.7152, 0.0722))) for k, look in c.LOOKS.items()}
    assert all(light["wool"] > 1.4 * v for k, v in light.items() if k not in ("wool", "padding")), light
    assert light["wool"] > light["padding"] and max(c.LOOKS["wool"].tone) < 0.35
    assert 0.07 < light["iron"] < 0.12 and 0.07 < light["mail"] < 0.12
    assert min(c.LEAST.values()) >= 0.42 and c.MOST <= 0.60


def test_the_wear_lies_where_it_was_ordered(mail):
    """Mud at the hem of the wool, rust in the mail, and the younger rings on the left hip alone, as a patch."""
    c, body = mail.player_mail_colour, types.SimpleNamespace(sex="Man", at={})
    across, high = np.meshgrid(np.linspace(-12, 12, 41), np.linspace(55, 100, 61))
    n = np.arange(41 * 61).reshape(61, 41)
    faces = np.stack([n[:-1, :-1], n[:-1, 1:], n[1:, 1:], n[1:, :-1]], -1).reshape(-1, 4)
    front = np.stack([across, 0 * across - 15, high], -1).reshape(-1, 3)
    side = front[:, [1, 0, 2]] * (-1, 1, 1)
    soil = c.places("panel_front", "wool", front, faces, body)["soil"].reshape(61, 41)
    assert soil[0].min() > 1.0 > 0.7 > soil[35].max()
    mended = c.places("panel_left", "mail", side, faces, body)["mend"]
    assert 0.01 < mended.mean() < 0.12 and side[mended > 0][:, 2].max() < 80
    assert not c.places("panel_right", "mail", side, faces, body)["mend"].any()


def test_both_bodies_wear_the_same_net(laid):
    """One net fits every body: the same parts with the same points and faces. Two differ: a hem has as many loose rings as it is long, and the
    mask's slits are cut out where each face has its eyes, which takes a few faces more or less."""
    man, woman = laid["Man"], laid["Woman"]
    assert list(man) == list(woman)
    for name, part in man.items():
        if str(part["kind"]) != "links":
            assert part["points"].shape == woman[name]["points"].shape, name
            assert name == "mask" or np.array_equal(part["faces"].shape, woman[name]["faces"].shape), name


def test_no_heel_is_open(laid):
    for sex, parts in laid.items():
        for side in (1, -1):
            assert open_rims(parts[f"foot{side}"]["points"], parts[f"foot{side}"]["faces"]) == [], (sex, side)


def test_the_mail_goes_on_under_the_masks_rim(laid, mail):
    """Beside the face the mail's front edge lies at least 1 cm inside the mask's rim, all the way down: nearer the face's middle, and no gap."""
    for sex, parts in laid.items():
        rim = parts["mask_edge"]["points"].reshape(-1, 8, 3).mean(1)
        fall = parts["fall"]["points"].reshape(60, 145, 3)
        for side, edge in ((1, fall[:, 0]), (-1, fall[:, -1])):
            own = rim[rim[:, 0] * side > 2.2]
            own = own[np.argsort(own[:, 2])]
            edge = edge[(edge[:, 2] > own[0, 2] + 0.6) & (edge[:, 2] < own[-1, 2])]
            assert len(edge) > 20
            gone = np.linalg.norm(edge[:, None] - own[None], axis=2).min(1)
            assert (edge[:, 0] * side < np.interp(edge[:, 2], own[:, 2], own[:, 0] * side)).all(), (sex, side)
            assert gone.min() >= 1.0, (sex, side, gone.min(), edge[gone.argmin()])


def test_her_belt_lies_at_her_waist(laid):
    """Her belt is clearly shorter than the coat is round her chest, and than her panels are wide at the hips."""
    belt, coat = laid["Woman"]["belt"]["points"], laid["Woman"]["mail"]["points"]
    chest = coat[np.abs(coat[:, 2] - 131.0) < 1.0]
    chest = np.abs(chest[np.abs(chest[:, 0]) < 24.0][:, 0]).max()
    hips = np.abs(laid["Woman"]["panel_left"]["points"][:, 0]).max()
    half = np.abs(belt[:, 0]).max()
    assert half < chest - 1.5 and half < hips - 4.0, (half, chest, hips)


@pytest.fixture(scope="module")
def light():
    """{sex: what `player_mail_light.py` wrote of it}"""
    files = {sex: WORK / "game" / f"light_{sex}.npz" for sex in ("Man", "Woman")}
    if not all(file.is_file() for file in files.values()):
        pytest.skip(f"no light nets of the mail in {WORK / 'game'}")
    return {sex: np.load(file) for sex, file in files.items()}


def test_the_light_nets_keep_to_what_a_person_in_play_may_have(light):
    for sex, kept in light.items():
        assert 15_000 < sum(len(kept[f"{name}/corners"]) for name in kept["names"]) <= 38_308, sex


def test_a_light_net_is_the_same_net_on_all_five_bodies_and_hangs_on_four_bones_at_most(light):
    for sex, kept in light.items():
        for which in ("Middle", "Weight_Low", "Weight_High", "Muscle_Low", "Muscle_High"):
            points = np.load(WORK / "game" / f"light_{sex}_{which}.npz")
            for name in kept["names"]:
                held = kept[f"{name}/weights"]
                assert np.isfinite(points[name]).all() and len(points[name]) == len(held) > kept[f"{name}/corners"].max(), (sex, which, name)
                assert (held > 0).sum(1).max() <= 4 and np.allclose(held.sum(1), 1, atol=1e-4), (sex, name)


def test_the_places_in_the_pictures_lie_inside_them(light):
    for sex, kept in light.items():
        for name in kept["names"]:
            assert kept[f"{name}/uv"].min() >= 0 and kept[f"{name}/uv"].max() <= 1, (sex, name)


def test_a_pinched_lining_is_evened_out_and_no_place_goes_far(mail):
    unfolded = mail.player_mail_light.unfolded
    across, down = np.meshgrid(np.arange(6.0), np.arange(6.0))
    points = np.column_stack([across.ravel(), np.zeros(36), down.ravel()])
    corners = np.array([t for r in range(5) for c in range(5) for k in [r * 6 + c] for t in ((k, k + 1, k + 7), (k, k + 7, k + 6))])
    pinched = points.copy()
    pinched[14, 0] += 1.6                                         # past its neighbour: the faces between them lie turned over

    def turned(p):
        return (np.cross(p[corners[:, 1]] - p[corners[:, 0]], p[corners[:, 2]] - p[corners[:, 0]])[:, 1] > 0).sum()

    assert turned(points) == 0 < turned(pinched)
    even = unfolded(pinched, corners)
    assert turned(even) == 0
    assert np.linalg.norm(even - pinched, axis=1).max() <= 3.5
    assert np.array_equal(unfolded(points, corners), points)


def test_trousers_under_a_panel_move_with_it_and_clear_of_it_with_the_leg(mail):
    place = mail.player_mail_light
    across, down = np.meshgrid(np.arange(-10.0, 10.5, 2.0), np.arange(60.0, 100.5, 2.0))
    panel = np.column_stack([across.ravel(), np.full(across.size, -12.0), down.ravel()])
    hip, leg = np.array([1.0, 0.0]), np.array([0.0, 1.0])
    trousers = np.array([[0.0, -9.5, 80.0], [0.0, 9.0, 80.0]])
    held = place.with_the_panels(trousers, np.tile(leg, (2, 1)), [(panel, np.tile(hip, (len(panel), 1)))])
    assert np.allclose(held[0], hip, atol=1e-5)
    assert np.allclose(held[1], leg, atol=1e-5)
