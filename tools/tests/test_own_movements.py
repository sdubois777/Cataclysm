"""The arithmetic of the clips we make ourselves (`tools/own_movements.py`), on a body of straight limbs."""
import math
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import own_movements as own  # noqa: E402

CLIPS = own.every_clip()
STRAIGHT = (0.0, 0.0, 0.0, 1.0)
BLADE = (0.0, 1.0, 0.0)


def body():
    """Bones in their places, unturned, and each one's parent."""
    places = {"root": (0, 0, 0), "pelvis": (0, 0, 95), "neck_01": (0, 0, 150), "head": (0, 0, 160)}
    parents = {"root": None, "pelvis": "root", "neck_01": "spine_05", "head": "neck_01"}
    for n, bone in enumerate(own.SPINE):
        places[bone] = (0, 0, 100 + 8 * n)
        parents[bone] = own.SPINE[n - 1] if n else "pelvis"
    for side, x in (("l", 1), ("r", -1)):
        for bone, place, parent in (("clavicle", (4, 0, 142), "spine_05"), ("upperarm", (18, 0, 142), "clavicle"),
                                    ("lowerarm", (22, -3, 115), "upperarm"), ("hand", (24, 2, 90), "lowerarm"),
                                    ("thigh", (10, 0, 93), "pelvis"), ("calf", (11, 3, 50), "thigh"), ("foot", (12, 0, 10), "calf"),
                                    ("ball", (12, 14, 2), "foot")):
            places[f"{bone}_{side}"] = (x * place[0], place[1], place[2])
            parents[f"{bone}_{side}"] = parent if parent in ("spine_05", "pelvis") else f"{parent}_{side}"
    return {bone: (tuple(map(float, place)), STRAIGHT) for bone, place in places.items()}, parents


def test_two_files_may_not_name_one_clip(tmp_path, monkeypatch):
    (tmp_path / "own_movements_twice.py").write_text('CLIPS = {"PM_Own_Dagger_Stab": {}}\n', encoding="utf-8")
    monkeypatch.setattr(own, "__file__", str(tmp_path / "own_movements.py"))
    monkeypatch.syspath_prepend(str(tmp_path))
    with pytest.raises(ValueError, match="PM_Own_Dagger_Stab in own_movements_twice.py"):
        own.every_clip()


@pytest.mark.parametrize("name", CLIPS)
def test_a_clip_ends_on_a_thirtieth_of_a_second(name):
    """0.95 seconds stopped the editor: "Assertion failed: FMath::IsNearlyZero(SampleFrameTime.GetSubFrame())"."""
    frames = CLIPS[name]["seconds"] * 30
    assert frames == pytest.approx(round(frames), abs=1e-6)


#: WHAT A CLIP SAYS OF ITSELF, beside its seconds, so that each damage type's file names its own exceptions:
#: `comes_from_another`: it begins in the middle of a movement, as the user lands or out of a turn. `goes_on`: it ends in one.
#: `lands_with`: it is a leap's way through the air, and that clip is its landing. `both_feet`: it lifts the left foot as well.
#: `drags`: that way goes along the ground, on the feet. `lifts`: how high a foot goes at most, in cm. `upright`: the weapon is not held as a shaft that points at what is struck.
SAYS = {"seconds", "strike", "keys", "comes_from_another", "goes_on", "lands_with", "both_feet", "drags", "lifts", "upright"}
LEAPS = {name: clip["lands_with"] for name, clip in CLIPS.items() if "lands_with" in clip}
TWO_HANDED = sorted(name for name in CLIPS if any(f"_{weapon}_" in name for weapon in ("Hammer", "Axe", "Greatsword", "Gsword", "Spear", "Staff")))


def highest(name) -> tuple[float, float]:
    """How high the left foot and the right one may go."""
    clip = CLIPS[name]
    most = clip.get("lifts", 45.0 if name in LEAPS else 10.0)
    left = "lifts" in clip or name in LEAPS or name in TWO_HANDED or name.endswith("_Round") or clip.get("both_feet")
    return most if left else 0.5, most


@pytest.mark.parametrize("name", CLIPS)
def test_a_clip_says_only_what_is_asked_of_it(name):
    assert set(CLIPS[name]) <= SAYS


@pytest.mark.parametrize("name", CLIPS)
def test_a_clip_begins_and_ends_standing(name):
    base, parents = body()
    clip = CLIPS[name]
    for second in [0.0] * (not clip.get("comes_from_another")) + [clip["seconds"]] * (not clip.get("goes_on")):
        at = own.pose(base, parents, clip["keys"], second, BLADE)
        for bone in base:
            assert own.size(own.less(at[bone][0], base[bone][0])) < 0.6, f"{name} at {second}: {bone} is not where it stands"


def test_a_clip_that_is_held_ends_as_it_begins():
    """The game repeats it for as long as the skill lasts (`ECataclysmMovementPart::Held`), so a different end would be seen as a jerk each time."""
    base, parents = body()
    folder = Path(__file__).resolve().parents[2] / "game" / "Source" / "Cataclysm" / "AbilitySystem"
    held = {f"PM_Own_{name}" for file in folder.glob("CataclysmSkillMovements*.cpp")
            for name in re.findall(r'EPart::Held, OURS\("(\w+)"\)', file.read_text(encoding="utf-8"))}
    assert held, "no clip is held, so this reads the tables wrongly"
    for name in sorted(held):
        first, last = (own.pose(base, parents, CLIPS[name]["keys"], second, BLADE) for second in (0.0, CLIPS[name]["seconds"]))
        for bone in base:
            assert own.size(own.less(first[bone][0], last[bone][0])) < 0.05, f"{name}: {bone} ends elsewhere"
            assert abs(own.dot(first[bone][1], last[bone][1])) > 0.99999, f"{name}: {bone} ends turned"


@pytest.mark.parametrize("name", CLIPS)
def test_no_limb_grows_and_only_the_stepping_foot_is_lifted(name):
    base, parents = body()
    clip = CLIPS[name]
    for frame in range(round(clip["seconds"] * 60) + 1):
        at = own.pose(base, parents, clip["keys"], frame / 60, BLADE)
        for bone, parent in parents.items():
            if parent and bone != "pelvis":
                was, now = (own.size(own.less(pose[bone][0], pose[parent][0])) for pose in (base, at))
                assert now == pytest.approx(was, abs=0.01), f"{name}, picture {frame}: {bone} is {now:.1f} cm from {parent}, not {was:.1f}"
        for foot, most in zip(("foot_l", "foot_r"), highest(name), strict=True):
            lifted = at[foot][0][2] - base[foot][0][2]
            assert -0.5 < lifted < most, f"{name}, picture {frame}: {foot} is {lifted:.1f} cm off the floor"


def test_the_stab_reaches_forward_as_it_strikes_and_the_blade_leads():
    base, parents = body()
    clip = CLIPS["PM_Own_Dagger_Stab"]
    ahead = {frame: own.pose(base, parents, clip["keys"], frame / 60, BLADE)["hand_r"][0][1] for frame in range(58)}
    drawn_back, strikes = ahead[12], ahead[round(clip["strike"] * 60)]
    assert drawn_back < -10 and strikes > 70, (drawn_back, strikes)
    assert max(ahead.values()) - strikes < 5, "the hand goes on forward long after the blow"
    q = own.pose(base, parents, clip["keys"], clip["strike"], BLADE)["hand_r"][1]
    assert own.unit(own.turned(q, BLADE))[1] > math.cos(math.radians(45)), "the blade does not point at what is struck"


@pytest.mark.parametrize("name", CLIPS)
def test_no_knee_bends_backward(name):
    base, parents = body()
    clip = CLIPS[name]
    for frame in range(round(clip["seconds"] * 60) + 1):
        at = own.pose(base, parents, clip["keys"], frame / 60, BLADE)
        for side in "lr":
            hip, knee, foot = (at[f"{bone}_{side}"][0] for bone in ("thigh", "calf", "foot"))
            out = own.across(own.less(knee, hip), own.unit(own.less(foot, hip)))
            # SEEN FROM THE BODY, which may be turning on the spot.
            out = own.turned(own.turn(own.TO_THE_LEFT, -own.between(clip["keys"], "spins", frame / 60)), out)
            assert out[1] > 0.0, f"{name}, picture {frame}: the {side} knee bends backward by {-out[1]:.1f} cm"


def test_the_turn_lays_the_blade_right_and_then_left_and_moves_no_foot():
    base, parents = body()
    keys = CLIPS["PM_Own_Dagger_Turn"]["keys"]
    right, left = (own.turned(own.pose(base, parents, keys, second, BLADE)["hand_r"][1], BLADE)[0] for second in (0.18, 0.44))
    assert right < -0.5 and left > 0.5, (right, left)
    for frame in range(49):
        at = own.pose(base, parents, keys, frame / 60, BLADE)
        assert own.size(own.less(at["foot_r"][0], base["foot_r"][0])) < 0.01


def test_what_a_clip_stores_puts_every_bone_back_in_its_place():
    base, parents = body()
    at = own.pose(base, parents, CLIPS["PM_Own_Dagger_Stab"]["keys"], 0.34, BLADE)
    against, again = own.local(at, parents), {}
    for bone in parents:
        chain = [bone]
        while parents[chain[-1]]:
            chain.append(parents[chain[-1]])
        place, q = (0.0, 0.0, 0.0), STRAIGHT
        for one in reversed(chain):
            place, q = own.add(place, own.turned(q, against[one][0])), own.after(q, against[one][1])
        again[bone] = place
    assert all(own.size(own.less(again[bone], at[bone][0])) < 0.001 for bone in parents)


@pytest.mark.parametrize("name", LEAPS)
def test_a_leap_ends_in_the_pose_its_landing_strikes_in(name):
    """The blow falls as the leap ends, so the weapon must be down by then, and the landing's clip plays on from there."""
    base, parents = body()
    air, lands = CLIPS[name], CLIPS[LEAPS[name]]
    last = own.pose(base, parents, air["keys"], air["seconds"], BLADE)
    first = own.pose(base, parents, lands["keys"], lands["strike"], BLADE)
    for bone in base:
        assert own.size(own.less(last[bone][0], first[bone][0])) < 0.5, bone
    if air.get("drags"):
        return
    top = own.pose(base, parents, air["keys"], 0.2, BLADE)
    assert top["foot_l"][0][2] - base["foot_l"][0][2] > 25.0, "the legs hang down in the air"


@pytest.mark.parametrize("name", [name for name in TWO_HANDED if not CLIPS[name].get("upright")])
def test_both_hands_hold_the_shaft_and_the_weapon_points_where_it_strikes(name):
    """The left hand is where the clip says (`shaft_at`) along the shaft in every frame after the first tenth of a second in which it holds on, and it
    holds on at the blow. In the first half of some clips it is still coming to the shaft."""
    base, parents = body()
    clip = CLIPS[name]
    until = clip["strike"] or 0.3
    for second in [frame / 30.0 for frame in range(3, int(until * 30.0))] + [until]:
        at = own.pose(base, parents, clip["keys"], second, BLADE)
        shaft = own.turned(at["hand_r"][1], BLADE)
        wanted = own.add(at["hand_r"][0], own.times(shaft, own.between(clip["keys"], "shaft_at", second)))
        if own.between(clip["keys"], "on_shaft", second) > 0.99:
            assert own.size(own.less(at["hand_l"][0], wanted)) < 6.0, f"{name} at {second}"
    assert own.between(clip["keys"], "on_shaft", until) == 1.0, f"{name}: the left hand has let go at the blow"
    if clip["strike"]:
        ahead = own.turned(own.turn(own.TO_THE_LEFT, -own.between(clip["keys"], "spins", until)), own.unit(shaft))
        assert ahead[1] > 0.6, f"{name}: the weapon does not point ahead as it strikes, but {ahead}"


def rows_with(part) -> set[str]:
    """The clips the game's tables name for that part of a movement."""
    tables = Path(__file__).resolve().parents[2] / "game" / "Source" / "Cataclysm" / "AbilitySystem"
    named = set()
    for table in tables.glob("CataclysmSkillMovements*.cpp"):
        said = re.sub(r"//.*", "", table.read_text(encoding="utf-8"))
        named |= {f"PM_Own_{clip}" for clip in re.findall(rf'EPart::{part}, OURS\("(\w+)"\)', said)}
    return named


@pytest.mark.parametrize("name", sorted(rows_with("Held")))
def test_what_is_held_ends_as_it_begins(name):
    """It is played round and round, so any other end is a jerk each time it comes round."""
    base, parents = body()
    clip = CLIPS[name]
    first, last = (own.pose(base, parents, clip["keys"], second, BLADE) for second in (0.0, clip["seconds"]))
    for bone in base:
        assert own.size(own.less(first[bone][0], last[bone][0])) < 0.1, bone


def test_a_cut_out_of_a_stance_leaves_the_feet_where_the_stance_set_them():
    base, parents = body()
    stands = own.pose(base, parents, CLIPS["PM_Own_Greatsword_Stand"]["keys"], 0.0, BLADE)
    cuts = rows_with("FromAStance")
    assert len(cuts) == 2
    for name in cuts:
        clip = CLIPS[name]
        for frame in range(round(clip["seconds"] * 60) + 1):
            at = own.pose(base, parents, clip["keys"], frame / 60, BLADE)
            for foot in ("foot_l", "foot_r"):
                assert own.size(own.less(at[foot][0], stands[foot][0])) < 0.5, f"{name}, picture {frame}: {foot}"


@pytest.mark.parametrize(("way", "round_and_round"), [("Spear_Level", "Spear_Run"), ("Sword_Dart", "Sword_Run")])
def test_the_run_goes_on_where_the_way_into_it_ends(way, round_and_round):
    base, parents = body()
    into, run = CLIPS[f"PM_Own_{way}"], CLIPS[f"PM_Own_{round_and_round}"]
    there, here = own.pose(base, parents, into["keys"], into["seconds"], BLADE), own.pose(base, parents, run["keys"], 0.0, BLADE)
    assert all(own.size(own.less(there[bone][0], here[bone][0])) < 0.1 for bone in base)


def test_one_turn_of_the_spin_takes_half_a_second_and_the_next_begins_where_it_was():
    base, parents = body()
    begin, turn = CLIPS["PM_Own_Axe_Spin_Begin"], CLIPS["PM_Own_Axe_Spin"]
    for clip, second in ((begin, begin["strike"] + 0.5), (turn, 0.5)):
        there, here = own.pose(base, parents, clip["keys"], second, BLADE), own.pose(base, parents, turn["keys"], 0.0, BLADE)
        assert own.size(own.less(there["hand_r"][0], here["hand_r"][0])) < 3.0


def test_a_running_body_turns_as_one_and_not_at_the_waist():
    """The owner, 2026-12-25: "your character twists 360 degrees at the waist". Running legs turn with the root, so the chest is held against the root."""
    base, parents = body()
    shoulders = {"clavicle_l": ((3.0, 0.0, 145.0), "spine_05"), "clavicle_r": ((-3.0, 0.0, 145.0), "spine_05")}
    for bone, (place, parent) in shoulders.items():
        if bone not in base:
            base[bone], parents[bone] = (place, (0.0, 0.0, 0.0, 1.0)), parent
    for name, clip in CLIPS.items():
        was = None
        for frame in range(round(clip["seconds"] * 60) + 1):
            at = own.pose(base, parents, clip["keys"], frame / 60, BLADE)
            ahead = own.turned(at["root"][1], (0.0, 1.0, 0.0))
            chest = own.less(at["clavicle_l"][0], at["clavicle_r"][0])
            chest = own.unit((-chest[1], chest[0], 0.0))
            apart = math.degrees(math.acos(max(-1.0, min(1.0, own.dot(ahead, chest)))))
            assert apart <= own.MOST_AT_THE_WAIST + 0.5, f"{name}, picture {frame}: the chest is {apart:.0f} degrees round from the legs"
            if was:
                moved = [math.degrees(math.acos(max(-1.0, min(1.0, own.dot(one, two))))) for one, two in zip(was, (ahead, chest), strict=True)]
                spun = abs(own.between(clip["keys"], "spins", frame / 60) - own.between(clip["keys"], "spins", (frame - 1) / 60))
                assert moved[0] <= max(moved[1], spun) + 0.5, f"{name}, picture {frame}: the legs jump {moved[0]:.0f} degrees round"
            was = (ahead, chest)


def on_the_floor(name: str, foot: str) -> float:
    """How far a foot travels over the floor in a clip while it is less than 1.5 cm off it, in cm."""
    base, parents = body()
    clip, slid, was = CLIPS[name], 0.0, None
    for frame in range(round(clip["seconds"] * 60) + 1):
        at = own.pose(base, parents, clip["keys"], frame / 60, BLADE)[foot][0]
        if was is not None and min(at[2], was[2]) - base[foot][0][2] < 1.5:
            slid += math.hypot(at[0] - was[0], at[1] - was[1])
        was = at
    return slid


def the_demonic_greatswords() -> list[str]:
    table = (Path(__file__).resolve().parents[2] / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmSkillMovementsDemonic.cpp").read_text(encoding="utf-8")
    used = {f"PM_Own_{name}" for name in re.findall(r'\{TEXT\("Demonic_Greatsword_\w+"\), EPart::\w+, OURS\("(\w+)"\)', table)}
    # NOT THE RUN, whose feet go back along the floor as the body goes forward, and not a turn on the spot, whose feet turn where they stand.
    return sorted(name for name in used if "lifts" not in CLIPS[name] and not name.endswith(("_Round", "_Level")))


@pytest.mark.parametrize("name", the_demonic_greatswords())
def test_a_foot_of_the_demonic_greatsword_that_travels_is_off_the_floor(name):
    """The brief of 2026-12-30: "whole body, both hands on the grip, feet that do not slide".

    Until then a foot was moved from one key to the next with both at the floor: 53 cm in each of the two basic cuts, 29 and 32 as The Whole Weight came
    down, 29 as Backswing was let go. A step leaves the floor and comes down again, and 13 cm is the most a step of 30 cm there and back spends within
    1.5 cm of it.
    """
    assert len(the_demonic_greatswords()) >= 15, "the table is read wrongly"
    for foot in ("foot_l", "foot_r"):
        assert on_the_floor(name, foot) < 14.0, f"{name}: {foot} is pushed {on_the_floor(name, foot):.1f} cm along the floor"
