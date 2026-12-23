"""The four servants of Death on one skeleton: what they promise to the game, without Blender and without the engine's skeleton."""

from __future__ import annotations

import importlib
import pathlib
import re
import sys
from unittest import mock

import pytest

np = pytest.importorskip("numpy")
TOOLS = pathlib.Path(__file__).resolve().parents[1] / "models"
sys.path.insert(0, str(TOOLS))

import death_body_shapes as bodies  # noqa: E402
import death_servant_masses as masses  # noqa: E402
import death_servant_shapes as shapes  # noqa: E402


def a_figure():
    """The joints of a figure of 180 cm drawn up for this test. The engine's own places are not in git."""
    middle = {"pelvis": (0, 0, 95), "spine_01": (0, 0, 99), "spine_02": (0, 0, 106), "spine_03": (0, 1, 114), "spine_04": (0, 1, 123), "spine_05": (0, 0, 140), "neck_01": (0, -3, 153), "neck_02": (0, -1, 158), "head": (0, 0, 163)}
    side = {"clavicle": (2, -2, 146), "upperarm": (19, -3, 144), "lowerarm": (35, -3, 121), "hand": (48, 14, 104), "thigh": (10, 1, 94), "calf": (12, 1, 50), "foot": (14, -2, 8), "ball": (15, 12, 2),
            "thumb_01": (46, 17, 103), "thumb_02": (45, 21, 101), "thumb_03": (45, 24, 98)}
    for k, finger in enumerate(bodies.FINGERS):
        for n, (out, forward, down) in enumerate(((1, 3, 1), (4, 7, 5), (4, 9, 9), (4, 10, 12))):
            side[f"{finger}_{'metacarpal' if n == 0 else f'0{n}'}"] = (48 + out + 0.8 * k, 14 + forward - 2 * k, 104 - down - 0.5 * k)
    places = middle | {f"{n}_{s}": (x * sign, y, z) for n, (x, y, z) in side.items() for s, sign in (("l", 1), ("r", -1))}
    return {n: bodies.at(*p) for n, p in places.items()}


@pytest.fixture(scope="module")
def made():
    return {name: make(a_figure()) for name, make in shapes.MODELS.items()}


def in_the_picture(one, *names):
    """The corners of the faces that lie in these parts of the picture."""
    boxes, found = [shapes.BOXES[n] for n in names], set()
    for face, places in zip(one.faces, one.places, strict=True):
        u, v = np.mean(places, axis=0)
        if any(x <= u <= x + w and y <= v <= y + h for x, y, w, h in boxes):
            found.update(face)
    return sorted(found)


def test_the_figure_has_every_joint_the_servants_need():
    assert set(a_figure()) == set(bodies.BONES)


@pytest.mark.parametrize("name", shapes.MODELS)
def test_each_keeps_its_limit_and_has_its_place_in_the_picture(name, made):
    one = made[name]
    volumes = sum(k.most for k in masses.MASSES.get(name, lambda _: [])(a_figure()))  # what Blender makes of them is no more than this
    assert 0 < one.triangles() + volumes <= shapes.MOST_TRIANGLES
    assert np.isfinite(one.open).all()
    for face, places in zip(one.faces, one.places, strict=True):
        assert len(face) == len(places) == len(set(face))
        u, v = np.array(places).T
        assert any(x - 1e-9 <= u.min() and u.max() <= x + w + 1e-9 and y - 1e-9 <= v.min() and v.max() <= y + h + 1e-9 for x, y, w, h in shapes.BOXES.values())


@pytest.mark.parametrize("name", shapes.MODELS)
def test_a_script_makes_the_same_servant_again(name, made):
    again = shapes.MODELS[name](a_figure())
    assert np.array_equal(again.open, made[name].open) and again.faces == made[name].faces and np.array_equal(again.phase, made[name].phase)


@pytest.mark.parametrize("name", shapes.MODELS)
def test_every_corner_hangs_wholly_on_bones_that_exist(name, made):
    one = made[name]
    for whose in (one.part, one.late):
        assert np.array_equal(whose, whose.astype(int)) and whose.min() >= 0 and whose.max() < len(bodies.BONES)
    assert one.sway.min() >= 0 and one.sway.max() <= 1


@pytest.mark.parametrize("name", shapes.MODELS)
def test_a_piece_of_bone_or_iron_never_bends(name, made):
    one = made[name]
    hard = in_the_picture(one, "shaft", "skull", "teeth", "horn", "iron")
    assert len(hard) > 1000 and not one.sway[hard].any() and not one.along[hard].any()


@pytest.mark.parametrize("name", shapes.MODELS)
def test_no_two_pieces_share_a_number_and_the_share_can_be_read(name, made):
    one = made[name]
    number = np.floor(one.phase)
    assert set(number) == set(range(int(number.max()) + 1))
    assert (one.phase % 1).max() < 0.951
    for face in one.faces:
        assert len(set(number[list(face)])) == 1


@pytest.mark.parametrize("name", shapes.MODELS)
def test_nothing_reaches_under_the_floor_and_the_feet_stand_on_it(name, made):
    assert -1.0 < made[name].open[:, 2].min() < 2.0


@pytest.mark.parametrize(("name", "bone"), [("BarrowGuard", "hand_r"), ("BoneReaper", "hand_r"), ("BarrowGuard", "lowerarm_l")])
def test_weapon_and_shield_go_with_the_arm_that_holds_them(name, bone, made):
    one = made[name]
    mine = one.open[one.part == bodies.BONES.index(bone)]
    assert np.ptp(mine, axis=0).max() > 60


def test_the_reapers_scythe_is_as_long_as_agreed(made):
    one = made["BoneReaper"]
    mine = one.open[one.part == bodies.BONES.index("hand_r")]
    far = np.linalg.norm(mine[:, None] - mine[None], axis=-1).max() * shapes.HEIGHTS["BoneReaper"] / 180
    assert 240 < far < 300


def blade(made):
    """The faces of the Reaper's blade: iron in its right hand. Answers their corners and the way each looks, times its size."""
    one = made["BoneReaper"]
    boxes = [shapes.BOXES[k] for k in ("blade",)]
    mine = [f for f, p in zip(one.faces, one.places, strict=True)
            if one.part[f[0]] == bodies.BONES.index("hand_r") and any(x <= np.mean(p, 0)[0] <= x + w and y <= np.mean(p, 0)[1] <= y + h for x, y, w, h in boxes)]
    ways = np.array([sum(np.cross(one.open[f[k]] - one.open[f[0]], one.open[f[k + 1]] - one.open[f[0]]) for k in range(1, len(f) - 1)) for f in mine])
    return one.open[sorted({k for f in mine for k in f})], ways


def test_the_camera_above_sees_the_flat_side_of_the_reapers_blade(made):
    _, way, _ = shapes.grip(a_figure())
    _, ways = blade(made)
    along_shaft = np.abs(ways @ way).sum() / np.linalg.norm(ways, axis=1).sum()
    assert 0.55 < along_shaft < 0.75  # the sine of 33 and of 49 degrees; nought is a blade seen from its edge


def test_who_draws_the_reaper_is_told_where_the_shaft_and_the_blade_really_are(made):
    one, told = made["BoneReaper"], {k: np.array(p) * (1, -1, 1) for k, p in shapes.scythe_places(a_figure()).items()}
    held = one.open[one.part == bodies.BONES.index("hand_r")]
    for hand in ("right_hand", "left_hand_near", "left_hand_wide", "handle_below", "blade_root"):
        assert np.linalg.norm(held - told[hand], axis=1).min() < 14  # the shaft has a ring of corners every 22 to 26 cm
    corners, ways = blade(made)
    up = np.abs(ways @ told["blade_flat_side_up"]).sum() / np.linalg.norm(ways, axis=1).sum()
    assert up > 0.9  # the rest is its ground edge and its back, which is as thick as a thumb
    assert np.dot(corners.mean(0) - told["blade_root"], told["blade_root_to_tip"]) > 20


def test_the_picture_is_not_stretched_on_the_reapers_blade(made):
    one, (x, y, w, h) = made["BoneReaper"], shapes.BOXES["blade"]
    for face, places in zip(one.faces, one.places, strict=True):
        p = (np.array(places) - (x, y)) / (w, h)
        if not ((p > -1e-9) & (p < 1 + 1e-9)).all():
            continue
        assert (p[:, 1] <= 0.5 + 1e-9).all() or (p[:, 1] >= 0.5 - 1e-9).all()  # each half of the blade stays in its half of the picture
        for k in range(len(face)):
            real = np.linalg.norm(one.open[face[k]] - one.open[face[k - 1]])
            shown = np.linalg.norm(p[k] - p[k - 1]) * shapes.BLADE_HALF
            assert abs(real - shown) < 0.25 * real + 0.8, (real, shown)


def test_the_reapers_blade_is_broad_at_its_root(made):
    _, _, out = shapes.grip(a_figure())
    corners, _ = blade(made)
    far = (corners - corners[np.argmin(corners @ out)]) @ out
    root = corners[(far > 4) & (far < 20)]
    across = root - (root @ out)[:, None] * out
    broad = np.linalg.norm(across[:, None] - across[None], axis=-1).max() * shapes.HEIGHTS["BoneReaper"] / 180
    assert 25 < broad < 33  # agreed: 25 to 30; the bow of its back over these 16 cm adds a little


def test_the_reapers_limbs_are_tied_from_the_bones_of_several_dead(made):
    """The second round's order of 2026-12-23. Until then each was one thin bone, as death-looks had asked."""
    one, joints = made["BoneReaper"], a_figure()
    shafts = np.zeros(len(one.open), bool)
    shafts[in_the_picture(one, "shaft")] = True
    for s, fewest in (("l", 3), ("r", 6)):
        for bone, end in (("upperarm", "lowerarm"), ("lowerarm", "hand"), ("thigh", "calf"), ("calf", "foot")):
            a, b = joints[f"{bone}_{s}"], joints[f"{end}_{s}"]
            mine = shafts & (one.part == bodies.BONES.index(f"{bone}_{s}"))
            long = [k for k in set(np.floor(one.phase[mine])) if np.ptp((one.open[mine & (np.floor(one.phase) == k)] - a) @ (b - a)) > 0.5 * ((b - a) @ (b - a))]
            assert len(long) >= (fewest if "arm" in bone else 5), (bone, s, len(long))


def inside(solid, point):
    return any(((k.field.low <= point) & (point <= k.field.low + k.field.step * (k.field.size - 1))).all() and k.field.at(point[None])[0] < 0 for k in solid)


@pytest.mark.parametrize("name", masses.MASSES)
def test_nothing_is_hollow_between_the_chest_and_the_hips(name):
    """The second round's order: from no side does one look into an empty skirt."""
    joints = a_figure()
    solid = masses.MASSES[name](joints)
    for z in np.arange(97.0, 142.0, 3.0):
        middle = bodies.spine_line(joints, z)
        assert any(inside(solid, middle + bodies.at(0, ahead, 0)) for ahead in np.arange(-3.0, 10.0, 1.0)), z


@pytest.mark.parametrize("name", masses.MASSES)
def test_a_volume_hangs_on_bones_that_exist(name):
    joints = a_figure()
    for one in masses.MASSES[name](joints):
        points = np.array(list(joints.values()))
        first, second, share = one.hung(points)
        for whose in (first, second):
            assert whose.min() >= 0 and whose.max() < len(bodies.BONES)
        assert (share >= 0).all() and (share <= 0.5 + 1e-9).all()


def test_the_husks_backbone_stands_out_behind_its_skin(made):
    """What it is known by from the game's camera: pale vertebrae from the neck to the hips, and no linen over them."""
    joints, one = a_figure(), made["Husk"]
    solid = masses.husk_masses(joints)
    bone = one.open[in_the_picture(one, "shaft")]
    cloth = one.open[in_the_picture(one, "linen")]
    for z in np.arange(102.0, 146.0, 4.0):
        row = bone[(np.abs(bone[:, 2] - z) < 3) & (np.abs(bone[:, 0]) < 3)]
        assert row[:, 1].max() > masses.behind(solid, np.zeros((1, 1)), np.full((1, 1), z))[0, 0] + 5, z
        over = cloth[(np.abs(cloth[:, 2] - z) < 3) & (np.abs(cloth[:, 0]) < 3) & (cloth[:, 1] > row[:, 1].max())]
        assert not len(over), z


def test_the_guard_is_broad_in_the_model_itself(made):
    def shoulders(name):
        points = made[name].open
        return np.ptp(points[(points[:, 2] > 138) & np.isin(made[name].part, [bodies.BONES.index(b) for b in ("clavicle_l", "clavicle_r", "upperarm_l", "upperarm_r")])][:, 0])

    assert shoulders("BarrowGuard") > 1.33 * shoulders("SkeletalMage")


def test_the_mages_jaw_hangs_lower_than_the_guards(made):
    def drop(name):
        one = made[name]
        head = one.part == bodies.BONES.index("head")
        return one.open[head & (one.glow == 1), 2].min()

    assert drop("SkeletalMage") < drop("BarrowGuard") - 1.5


def test_only_cloth_and_skin_hang_on_two_bones_of_different_places(made):
    assert made["SkeletalMage"].sway.max() > 0.5
    assert made["Husk"].sway.max() > 0.5


@pytest.mark.parametrize("name", ["BarrowGuard", "BoneReaper"])
def test_iron_and_stone_plates_face_outward(name, made):
    one, pieces = made[name], {}
    for face, places in zip(one.faces, one.places, strict=True):
        u, v = np.mean(places, axis=0)
        for box in ("blade", "stone"):
            x, y, w, h = shapes.BOXES[box]
            if x <= u <= x + w and y <= v <= y + h:
                # THE BLADE is put together from sheets, each with a number of its own: only all of them close.
                pieces.setdefault((box, 0 if box == "blade" else int(one.phase[face[0]])), []).append(face)
    assert pieces
    for faces in pieces.values():
        middle = np.mean([one.open[list(f)].mean(0) for f in faces], axis=0)
        p = one.open - middle
        assert sum(np.dot(p[f[0]], np.cross(p[f[k]], p[f[k + 1]])) for f in faces for k in range(1, len(f) - 1)) > 0


def test_the_sockets_lie_in_front_of_the_skull_and_count_as_unreal_does(made):
    spots = shapes.sockets(a_figure())
    left, right, mouth = (np.array(spots[k]["at"]) for k in ("eye_l", "eye_r", "mouth"))
    assert left[0] > 0 > right[0] and left[1] > 0 and mouth[2] < left[2]
    bone = made["BoneReaper"].open[made["BoneReaper"].part == bodies.BONES.index("head")]
    for eye in (left, right):
        assert np.linalg.norm(bone - eye * (1, -1, 1), axis=1).min() < 3.5


def test_no_two_parts_share_a_place_in_the_picture():
    boxes = list(shapes.BOXES.values())
    for k, (x, y, w, h) in enumerate(boxes):
        assert x + w <= 1 and y + h <= 1
        for a, b, c, d in boxes[k + 1 :]:
            assert x + w <= a or a + c <= x or y + h <= b or b + d <= y


def test_the_import_finds_the_editors_mesh_tools_in_a_script_run(monkeypatch):
    """Unreal 5.9 gives a script run no instance of them: void-looks met it on 2026-12-23. The class's own object answers instead."""
    unreal = mock.MagicMock()
    monkeypatch.setitem(sys.modules, "unreal", unreal)
    monkeypatch.setenv("CATACLYSM_MODEL_FOLDER", "nowhere")
    monkeypatch.delitem(sys.modules, "voidling_import", raising=False)
    shared = importlib.import_module("voidling_import")
    monkeypatch.delitem(sys.modules, "voidling_import")
    kind = unreal.StaticMeshEditorSubsystem
    unreal.get_editor_subsystem.return_value = None
    assert shared.editor_tool(kind) is unreal.get_default_object.return_value
    unreal.get_default_object.assert_called_once_with(kind)
    unreal.get_editor_subsystem.return_value = "the instance"
    assert shared.editor_tool(kind) == "the instance"


def test_no_import_script_asks_for_the_tools_in_another_way():
    asks = [path.name for path in TOOLS.glob("*.py") for _ in range(path.read_text(encoding="utf-8").count("get_editor_subsystem("))]
    assert asks == ["voidling_import.py"]


def test_the_import_script_names_the_same_servants():
    text = (TOOLS / "death_servant_import.py").read_text(encoding="utf-8")
    assert re.search(r"SERVANTS = \((.*?)\)", text)[1].replace('"', "").split(", ") == list(shapes.MODELS)
