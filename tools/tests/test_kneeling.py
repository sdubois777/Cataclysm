"""The stunned enemy's knee (`tools/kneeling.py`): the hand, the knee and the feet stand still while the body breathes, on bodies of every build."""
from __future__ import annotations

import pathlib
import sys

import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import kneeling  # noqa: E402
import own_movements as own  # noqa: E402
import write_rest_poses  # noqa: E402

LEVEL = (0.0, 0.0, 0.0, 1.0)


def body(arm=1.0, leg=1.0, flat=False, sword=0.0, foot_bones=True):
    """A plain body made of measures: `arm` and `leg` make those longer, `flat` lays the back down, `sword` hangs one from the right hand."""
    hip = 8.0 + 86.0 * leg
    places, parents = {}, {}

    def put(name, parent, place):
        places[name], parents[name] = (tuple(place), LEVEL), parent

    up = (lambda far, high: (0.0, far + high, hip)) if flat else (lambda far, high: (0.0, far, hip + high))
    put("root", None, (0.0, 0.0, 0.0))
    put("pelvis", "root", (0.0, 0.0, hip))
    for at, (name, parent) in enumerate((("spine_01", "pelvis"), ("spine_02", "spine_01"), ("spine_03", "spine_02"), ("neck_01", "spine_03"), ("head", "neck_01"))):
        put(name, parent, up(0.0, 6.0 + 12.0 * at))
    for side, out in (("l", 1.0), ("r", -1.0)):
        shoulder = own.add(up(0.0, 40.0), (17.0 * out, 0.0, -6.0 if flat else 0.0))
        put(f"clavicle_{side}", "spine_03", own.add(shoulder, (-12.0 * out, 0.0, 0.0)))
        put(f"upperarm_{side}", f"clavicle_{side}", shoulder)
        put(f"lowerarm_{side}", f"upperarm_{side}", own.add(shoulder, (2.0 * out, -1.0, -27.0 * arm)))
        wrist = own.add(shoulder, (2.0 * out, 3.0, -53.0 * arm))
        put(f"hand_{side}", f"lowerarm_{side}", wrist)
        for finger, ahead in (("index", 3.0), ("middle", 0.8), ("ring", -1.2), ("pinky", -3.0)):
            for joint, down in (("01", 9.0), ("02", 13.0), ("03", 15.5)):
                put(f"{finger}_{joint}_{side}", f"hand_{side}" if joint == "01" else f"{finger}_{int(joint) - 1:02d}_{side}", own.add(wrist, (0.0, ahead, -down)))
        put(f"thigh_{side}", "pelvis", (9.0 * out, 0.0, hip - 1.0))
        put(f"calf_{side}", f"thigh_{side}", (10.0 * out, 1.5, 8.0 + 42.0 * leg))
        put(f"foot_{side}", f"calf_{side}", (10.0 * out, -2.0, 8.0))
        if foot_bones:
            put(f"ball_{side}", f"foot_{side}", (10.5 * out, 13.0, 2.0))
    if sword:
        put("weapon_r", "hand_r", own.add(places["hand_r"][0], (0.0, 0.0, -8.0)))
        put("weapon_tip_r", "weapon_r", own.add(places["hand_r"][0], (0.0, 0.0, -8.0 - sword)))
    return places, parents


BUILDS = {"a person": {}, "long arms": {"arm": 1.5}, "short legs": {"leg": 0.7}, "a flat back": {"flat": True, "arm": 0.6}, "no toes": {"foot_bones": False},
          "a sword": {"sword": 60.0}}
MOMENTS = [kneeling.SECONDS * at / 24.0 for at in range(25)]


@pytest.fixture(scope="module", params=BUILDS)
def kneels(request):
    base, parents = body(**BUILDS[request.param])
    one = kneeling.Kneels(base, parents)
    return one, base, parents, [one.at(second) for second in MOMENTS]


def far(poses, bone):
    return max(own.size(own.less(pose[bone][0], poses[0][bone][0])) for pose in poses)


def test_the_hand_the_knee_and_the_feet_do_not_slide(kneels):
    one, _base, _parents, poses = kneels
    assert one.reaches
    assert {bone: round(far(poses, bone), 2) for bone in ("calf_r", "foot_r", "foot_l", "hand_r") if far(poses, bone) > 0.05} == {}


def test_the_right_knee_and_the_right_hand_are_on_the_floor_and_nothing_is_under_it(kneels):
    one, _base, _parents, poses = kneels
    for pose in poses:
        assert 0.0 < pose["calf_r"][0][2] < 9.0 * one.large
        assert pose["calf_l"][0][2] > 2.5 * pose["calf_r"][0][2], "the left knee is raised"
        assert min(place[2] for bone, (place, _turn) in pose.items() if bone.endswith("_r") and bone.startswith(("index", "middle", "ring", "pinky"))) < 6.0
        assert min(place[2] for place, _turn in pose.values()) > -2.5


def test_it_breathes_and_sways_a_little_and_ends_where_it_began(kneels):
    _one, _base, _parents, poses = kneels
    assert 0.5 < far(poses, "head") < 9.0
    assert max(own.size(own.less(poses[0][bone][0], poses[-1][bone][0])) for bone in poses[0]) < 0.01


def test_no_bone_grows_or_shrinks(kneels):
    _one, base, parents, poses = kneels
    for bone, parent in parents.items():
        if parent and bone != "pelvis":
            for pose in poses[::6]:
                assert own.size(own.less(pose[bone][0], pose[parent][0])) == pytest.approx(own.size(own.less(base[bone][0], base[parent][0])), abs=0.02), bone


def test_the_body_is_much_lower_than_it_stands():
    base, parents = body()
    assert kneeling.Kneels(base, parents).at(0.0)["head"][0][2] < 0.62 * base["head"][0][2]


@pytest.mark.parametrize("floats", [False, True])
def test_a_body_that_cannot_kneel_sags_and_keeps_its_hands_out_of_the_floor(floats):
    base, parents = body(arm=1.65)
    sags = kneeling.Sags(base, parents, floats=floats)
    poses = [sags.at(second) for second in MOMENTS]
    assert poses[0]["head"][0][2] < base["head"][0][2] - 5.0
    assert all(pose[f"hand_{side}"][0][2] > 0.0 for pose in poses for side in "lr")
    assert floats or max(far(poses, "foot_l"), far(poses, "foot_r")) < 0.05
    assert max(own.size(own.less(poses[0][bone][0], poses[-1][bone][0])) for bone in poses[0]) < 0.01


def test_a_body_without_the_bones_says_which_are_missing():
    base, parents = body()
    del base["calf_l"]
    assert not kneeling.can(base)
    with pytest.raises(ValueError, match="calf_l"):
        kneeling.Kneels(base, parents)


def test_what_hangs_in_the_hand_lies_there_as_in_another_pose_of_the_body_and_fingers_do_not():
    base, parents = body(sword=40.0)
    idle = dict(base) | {"weapon_r": (own.add(base["hand_r"][0], (0.0, 5.0, 0.0)), LEVEL), "index_01_r": ((0.0, 0.0, 0.0), LEVEL)}
    held = kneeling.held(base, parents, idle)
    assert own.less(held["weapon_r"][0], base["hand_r"][0]) == pytest.approx((0.0, 5.0, 0.0))
    assert held["index_01_r"] == base["index_01_r"]


def test_every_kind_named_is_a_body_the_generator_knows():
    assert set(kneeling.SAGS) | set(kneeling.LEFT_OUT) <= set(write_rest_poses.BODIES)


def test_a_servant_of_death_leaves_the_weapons_bone_where_it_rests():
    """The game puts its weapon into its hand after all blending; a clip that moved the bone too would add the hand's place a second time."""
    base, parents = body()
    base["ik_hand_gun"], parents["ik_hand_gun"] = base["hand_r"], "root"
    servant, other = kneeling.Kneels(base, parents, carries_its_weapon=False), kneeling.Kneels(base, parents)
    for second in MOMENTS:
        assert servant.at(second)["ik_hand_gun"] == base["ik_hand_gun"]
        with_it = other.at(second)
        assert with_it["ik_hand_gun"] == with_it["hand_r"] != base["hand_r"]
