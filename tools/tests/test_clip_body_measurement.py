"""`tools/measure_clip_body.py`, checked without the editor, and what the game does with what it found.

WHY THIS EXISTS. The script reads a clip inside the Unreal editor and prints where it puts the body that plays it.
It found on 2026-12-30 why War's last boss vanished: Greystone's `Ability_Ultimate`, which the Warlord played whole as
stone, lifts its root bone 39 m. The editor never runs in continuous integration and the pack is gitignored, so
nothing else would notice:

* its pure helpers (which bone jumped, which changed size, where the middle of a pose is) giving a wrong answer that
  reads like a measurement;
* the script starting to write, save or set something, when it is run on the promise that it only reads;
* the Warlord playing the middle of that clip again, or the stone's parts no longer adding up to the stone.

The helpers are run here in the system Python: the script is read without its last line, `main()`, with a stand-in
for the `unreal` module, as `test_greystone_clip_measurement.py` reads its script.
"""

from __future__ import annotations

import ast
import pathlib
import re
import sys
import types

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SCRIPT = REPO_ROOT / "tools" / "measure_clip_body.py"
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
WARLORD_H = SOURCE / "Character" / "CataclysmWarlordCharacter.h"
WARLORD_CPP = SOURCE / "Character" / "CataclysmWarlordCharacter.cpp"
ENEMY_H = SOURCE / "Character" / "CataclysmEnemyCharacter.h"
ENEMY_CPP = SOURCE / "Character" / "CataclysmEnemyCharacter.cpp"
CLIP_TESTS = SOURCE / "Tests" / "CataclysmClipBodyTests.cpp"
WARLORD_TESTS = SOURCE / "Tests" / "CataclysmWarlordTests.cpp"

#: Calls that change an asset, a file or a property. The script may make none of them.
WRITING_CALLS = {
    "save_asset", "save_loaded_asset", "save_loaded_assets", "save_directory", "save_package",
    "set_editor_property", "set_editor_properties", "delete_asset", "delete_directory", "rename_asset",
    "duplicate_asset", "import_asset_tasks", "write_text", "write_bytes", "mkdir", "unlink",
    "rmtree", "copy", "copyfile", "move", "remove", "add_socket", "set_material",
}

#: What the script measured in `Ability_Ultimate` on 2026-12-30, in seconds of the clip: the last moment its root
#: bone is at nought before the leap, the first it is on the ground again, and the clip's length.
ROOT_LEAVES_AFTER = 1.528
ROOT_IS_BACK_AT = 3.348
CLIP_SECONDS = 4.367


@pytest.fixture(scope="module")
def script():
    """The script's names, read without running `main()`, with a stand-in `unreal` module."""
    source = SCRIPT.read_text(encoding="utf-8").rstrip()
    assert source.endswith("main()"), "the script must end with main() so it can be read without running"
    saved = sys.modules.get("unreal")
    sys.modules["unreal"] = types.ModuleType("unreal")
    try:
        names = {"__name__": "measure_clip_body"}
        exec(compile(source[: -len("main()")], str(SCRIPT), "exec"), names)  # noqa: S102 - this repository's file
    finally:
        if saved is None:
            del sys.modules["unreal"]
        else:
            sys.modules["unreal"] = saved
    return types.SimpleNamespace(**{k: v for k, v in names.items() if not k.startswith("__")})


def figure(name: str) -> float:
    found = re.search(rf"static constexpr float {name} = ([0-9.]+)f;", WARLORD_H.read_text(encoding="utf-8"))
    assert found, f"{name} is not a figure of the Warlord's any more"
    return float(found.group(1))


# ---- the pure helpers ----

def test_distance_is_the_straight_line(script):
    assert script.distance((0.0, 0.0, 0.0), (3.0, 4.0, 12.0)) == pytest.approx(13.0)
    assert script.distance((1.0, 2.0, 3.0), (1.0, 2.0, 3.0)) == 0.0


def test_the_middle_of_a_pose_is_the_middle_of_its_box_and_the_reach_is_its_furthest_bone(script):
    middle, reach = script.middle_and_reach([(0.0, 0.0, 0.0), (0.0, 0.0, 200.0), (10.0, 0.0, 100.0)])
    assert middle == (5.0, 0.0, 100.0)
    assert reach == pytest.approx(script.distance((0.0, 0.0, 0.0), (5.0, 0.0, 100.0)))
    assert script.middle_and_reach([]) == ((0.0, 0.0, 0.0), 0.0)


def test_a_body_whose_root_is_lifted_39_metres_has_its_middle_39_metres_away(script):
    """The fault itself, in the helper's terms: every bone goes up with the root, so the middle does."""
    made = [(0.0, 0.0, 0.0), (0.0, 3.0, 111.0), (0.0, 12.0, 200.0)]
    lifted = [(x, y, z + 3944.0) for x, y, z in made]
    assert script.distance(script.middle_and_reach(lifted)[0], script.middle_and_reach(made)[0]) == pytest.approx(3944.0)


def test_a_bones_size_is_its_largest_part_and_a_wrong_one_is_under_half_or_over_twice(script):
    assert script.size_of((1.0, -2.5, 0.5)) == 2.5
    assert script.wrong_sizes([1.0, 0.43, 2.5, 0.5, 2.0]) == (2, 0.43, 2.5)
    assert script.wrong_sizes([]) == (0, 1.0, 1.0)


def test_a_jump_is_more_than_a_metre_between_two_moments_and_the_furthest_comes_first(script):
    before = {"root": (0.0, 0.0, 0.0), "hand_r": (50.0, 0.0, 100.0), "foot_l": (0.0, 0.0, 0.0)}
    after = {"root": (0.0, 0.0, 3944.0), "hand_r": (50.0, 60.0, 100.0), "foot_l": (0.0, 0.0, 150.0), "new": (0.0, 0.0, 999.0)}
    assert [name for name, _ in script.jumps(before, after)] == ["root", "foot_l"]
    assert script.jumps(before, after)[0][1] == pytest.approx(3944.0)
    assert script.jumps(before, before) == []


def test_a_crossing_is_a_bone_that_becomes_the_wrong_size_and_was_not(script):
    before = {"head": 1.0, "brow": 0.43, "sword": 1.0}
    after = {"head": 0.4, "brow": 0.43, "sword": 2.5, "tail": 0.1}
    assert script.crossings(before, after) == [("head", 0.4), ("sword", 2.5), ("tail", 0.1)]


def test_the_clips_are_the_stone_its_single_pose_the_leap_and_the_idle_unless_others_are_asked_for(script):
    assert [path.rsplit("/", 1)[1] for path in script.clips_asked_for(None)] == [
        "Ability_Ultimate", "Ability_Ultimate_FrozenPose", "Ability_E", "Idle"]
    assert script.clips_asked_for(" /Game/A/One ; ;/Game/B/Two") == ("/Game/A/One", "/Game/B/Two")
    assert script.STEPS == 60


# ---- what it changes ----

def test_the_script_writes_saves_and_sets_nothing():
    tree = ast.parse(SCRIPT.read_text(encoding="utf-8"))
    found = []
    for node in ast.walk(tree):
        if isinstance(node, ast.Call):
            func = node.func
            name = func.attr if isinstance(func, ast.Attribute) else getattr(func, "id", None)
            if name in WRITING_CALLS or name == "open":
                found.append(f"{name} on line {node.lineno}")
    assert not found, f"the script must read and report only: {found}"


# ---- what the game does with what it found ----

def test_the_stone_plays_the_clip_before_its_leap_and_after_its_landing_and_nothing_between():
    """The coordinating session's ruling of 2026-12-30: the crouch is held, the last part plays as he rises, and "none of
    the frames between 1.53 s and 3.3 s is ever played"."""
    hold = figure("StoneClipHoldAtSeconds")
    rise = figure("StoneRiseSeconds")
    blend = figure("StoneRiseBlendSeconds")
    stone = figure("ReforgeStoneSeconds")
    assert 1.02 <= hold <= ROOT_LEAVES_AFTER, "the pose held is one of the still ones before the root leaves"
    assert CLIP_SECONDS - rise >= ROOT_IS_BACK_AT, "the last part begins before his root is on the ground again"
    assert hold + rise < stone, "nothing is left of the stone to hold the pose in"
    assert 0.0 < blend < rise
    header = WARLORD_H.read_text(encoding="utf-8")
    assert "return FMath::Max(0.0f, ClipSeconds - StoneRiseSeconds);" in header
    source = WARLORD_CPP.read_text(encoding="utf-8")
    step = source[source.index("void ACataclysmWarlordCharacter::StepTheReforging("):]
    step = step[: step.index("void ACataclysmWarlordCharacter::TurnToStone(")]
    assert "UCataclysmCreatureAnimInstance::HoldOneShots(GetMesh(), StoneClipHoldAtSeconds)" in step
    assert "NowSeconds + UE_KINDA_SMALL_NUMBER >= StoneBeganAt + StoneClipHoldAtSeconds" in step
    assert "NowSeconds + UE_KINDA_SMALL_NUMBER >= EndsAt - StoneRiseSeconds" in step
    assert re.search(r"PlayOneShotAtRate\(StoneAnimation\.Get\(\), 1\.0f, StoneClipRisesFromSeconds\(StoneAnimation->GetPlayLength\(\)\),\s*"
                     r"StoneRiseBlendSeconds\);", step), "he no longer rises on the clip's last part"
    turn = source[source.index("void ACataclysmWarlordCharacter::TurnToStone("):]
    turn = turn[: turn.index("\n}\n")]
    assert "PlayOneShotAtRate(StoneAnimation.Get(), 1.0f);" in turn, "the stone's clip begins at its own speed"
    assert "PlayOneShot(StoneAnimation.Get(), ReforgeStoneSeconds)" not in source, (
        "the stone plays its clip whole again, leap into the sky and all")


def test_the_stone_falls_off_him_as_he_rises_and_as_he_breaks_out():
    source = WARLORD_CPP.read_text(encoding="utf-8")
    assert source.count("ShedStone();") == 2
    shed = source[source.index("void ACataclysmWarlordCharacter::ShedStone()"):]
    shed = shed[: shed.index("\n}\n")]
    assert "ACataclysmGroundLook::ThrowUpChips(*this, StruckGroundSkillRow," in shed
    assert 'StruckGroundSkillRow = TEXT("War_Warhammer_Special")' in source
    assert "FCataclysmReadyAssets::LoadAhead(ACataclysmGroundLook::FilesOf(StruckGroundSkillRow), /*bWait=*/false);" in source, (
        "the stones and the dust are loaded as they are first thrown, which stops the game for that moment")


def test_a_boss_brings_its_bones_up_to_date_in_every_frame_and_its_line_measures_them():
    """Why he stayed gone: the engine refreshes a character's bones only while it was drawn within the last second."""
    source = ENEMY_CPP.read_text(encoding="utf-8")
    assert "EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones" in source
    header = ENEMY_H.read_text(encoding="utf-8")
    assert re.search(r"static constexpr float BossBodyBonesAwayCm = 200\.0f;", header)
    assert "static float BonesMiddleAwayCm(" in header and "float BonesAwayCm" in header


def test_every_clip_an_enemy_or_a_minion_has_loaded_is_read_for_the_same_fault():
    tests = CLIP_TESTS.read_text(encoding="utf-8")
    for name in ("Cataclysm.ClipBody.NoClipOfAnEnemyOrAMinionTakesItsBodyAwayOrDrawsItBelowHalfItsSize",
                 "Cataclysm.ClipBody.ItsLimitsAreTheOnesABosssDrawnBodyIsHeldTo"):
        assert f'"{name}"' in tests
    assert "constexpr float MostAwayCm = ACataclysmEnemyCharacter::BossBodyBonesAwayCm;" in tests
    assert "constexpr float LeastSizePercent = 50.0f;" in tests
    # THE FIRST CLIP THAT MEANS IT, with what is played of it taken from the Warlord's own figures.
    listed = tests[tests.index("TArray<FMeansIt> ClipsThatMeanIt()"):]
    listed = listed[: listed.index("\n\t}\n")]
    assert 'TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Animations/Ability_Ultimate"), Warlord_t::StoneClipHoldAtSeconds,' in listed
    assert "Warlord_t::StoneRiseSeconds," in listed
    assert "CataclysmTestSkip::ReportSkippedHalf(" in tests, "a kind without its model is no longer named"
    assert ('"Cataclysm.Warlord.AsStoneHeHoldsHisCrouchThenRisesOnTheClipsLastSecondAndItsLeapIntoTheSkyIsNeverPlayed"'
            in WARLORD_TESTS.read_text(encoding="utf-8"))
