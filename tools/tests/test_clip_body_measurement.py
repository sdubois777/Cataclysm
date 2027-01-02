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
CLIP_HELPER = SOURCE / "Tests" / "CataclysmClipBody.h"
GATEKEEPER_CPP = SOURCE / "Character" / "CataclysmGatekeeperCharacter.cpp"
NEXUS_H = SOURCE / "Character" / "CataclysmVoidNexusCharacter.h"
NEXUS_TESTS = SOURCE / "Tests" / "CataclysmVoidNexusFightTests.cpp"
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

#: How high each body stands in the pose it was made in, in its own cm: its highest bone over its lowest, read from the
#: skeletons' files on 2026-12-30.
STANDS_CM = {"Mannequin": 162.6, "Kwang": 178.7, "Murdock": 180.4, "Greystone": 201.1, "Grux": 216.2, "Angler": 219.0,
             "Prime_Helix": 412.3}

#: The thirteen clips the check found outside 2 m in the engine on 2026-12-30 (`f5089b194`): the furthest the middle of
#: the bones gets from where the body was made, the body, whether the game holds the clip as one a body falls dead,
#: rises or is put together with, and what was decided. "rule": the limits hold it. "listed": it stands in
#: `ClipsThatMeanIt`. "root held": its root's movement is taken out as it is played, so it is read without it.
FOUND = [
    (401, "Prime_Helix", False, "listed", "Prime_Helix/Animations/Spawn"),
    (311, "Angler", False, "listed", "Creatures/Angler/Clips/Walk"),
    (278, "Prime_Helix", True, "rule", "Prime_Helix/Animations/Death"),
    (273, "Kwang", True, "rule", "Kwang/Animations/Death_Bwd"),
    (271, "Prime_Helix", False, "rule", "Prime_Helix/Animations/Attack_Special_3"),
    (225, "Mannequin", False, "root held", "Unarmed/Attack/MM_Attack_03"),
    (224, "Mannequin", True, "rule", "DeathServants/Clips/AS_SkeletalMage_Rises"),
    (221, "Murdock", True, "rule", "Murdock/Animations/Death_Bwd"),
    (210, "Mannequin", True, "rule", "Anims/Death/MM_Death_Left_01"),
    (210, "Grux", True, "rule", "Grux/Animations/Death_B"),
    (207, "Mannequin", True, "rule", "Anims/Death/MM_Death_Right_01"),
    (205, "Mannequin", True, "rule", "Anims/Death/MM_Death_Back_01"),
    (201, "Murdock", True, "rule", "Murdock/Animations/Death_Fwd"),
]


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


def limits():
    """The three figures of `ACataclysmEnemyCharacter::BonesMayBeAwayCm`, read from the header."""
    header = ENEMY_H.read_text(encoding="utf-8")
    least = float(re.search(r"static constexpr float BossBodyBonesAwayCm = ([\d.]+)f;", header).group(1))
    stands = float(re.search(r"static constexpr float BodyBonesAwayHeights = ([\d.]+)f;", header).group(1))
    falls = float(re.search(r"static constexpr float FallenBodyBonesAwayHeights = ([\d.]+)f;", header).group(1))
    return least, stands, falls


def may_be_away(stands_cm, falls_or_rises):
    least, stands, falls = limits()
    return max(least, (falls if falls_or_rises else stands) * stands_cm)


def test_how_far_a_bodys_middle_may_be_is_counted_in_its_standing_height():
    assert limits() == (200.0, 0.75, 2.0)
    source = ENEMY_CPP.read_text(encoding="utf-8")
    rule = source[source.index("float ACataclysmEnemyCharacter::BonesMayBeAwayCm("):]
    rule = rule[: rule.index("\n}\n")]
    assert ("return FMath::Max(BossBodyBonesAwayCm * FMath::Max(1.0f, Scale),\n"
            "\t\t\t\t\t  (bFallsOrRises ? FallenBodyBonesAwayHeights : BodyBonesAwayHeights) * StandsHighCm);") in rule
    # A DRAWN BOSS IS HELD TO THE SAME RULE, with its height in the world and its scale.
    assert ("Seen.BonesAwayCm > BonesMayBeAwayCm(Seen.StandsHighCm, /*bFallsOrRises=*/false, Seen.SmallestScale) ? "
            "BodyBonesAway : 0;") in source
    assert "Seen.StandsHighCm = CataclysmBossBodyFile::StandsHighCmOf(*Body);" in source
    assert "BossBodyBonesAwayCm * FMath::Max(1.0f, Seen.SmallestScale)" not in source, "the flat 2 m is back beside the rule"
    # THE CLIP CHECK ASKS THAT FUNCTION, and holds no figure of its own.
    tests = CLIP_TESTS.read_text(encoding="utf-8")
    assert "return ACataclysmEnemyCharacter::BonesMayBeAwayCm(StandsHighCm, bFallsOrRises);" in tests
    assert "Line.MayBeAwayCm = MostAwayCm(Line.StandsHighCm, Line.bFallsOrRises);" in tests


def test_each_of_the_thirteen_clips_found_on_2026_12_30_is_decided_by_the_rule_or_stands_listed_with_its_reason():
    tests = CLIP_TESTS.read_text(encoding="utf-8")
    listed = tests[tests.index("TArray<FMeansIt> ClipsThatMeanIt()"):]
    listed = listed[: listed.index("\n\t}\n")]
    for furthest, body, falls_or_rises, decided, clip in FOUND:
        within = furthest <= may_be_away(STANDS_CM[body], falls_or_rises)
        if decided == "rule":
            assert within, f"{clip}: {furthest} cm is outside {may_be_away(STANDS_CM[body], falls_or_rises):.0f}"
            assert clip not in listed, f"{clip} is held by the rule and listed as well"
        elif decided == "listed":
            assert not within, f"{clip} no longer leaves its limit, so the check refuses its entry in the list"
            assert clip + '")' in listed, f"{clip} leaves its limit and stands in no list"
        else:
            assert not within and clip not in listed, f"{clip}: only its held root keeps it within {furthest} cm"
    assert [decided for _, _, _, decided, _ in FOUND].count("rule") == 10
    # THE LIMITS STAY A GUARD: Greystone's leap is twenty heights up, and a body in the air over its place is seen.
    assert 4091 > may_be_away(STANDS_CM["Greystone"], True) > may_be_away(STANDS_CM["Greystone"], False) == 200.0
    assert may_be_away(STANDS_CM["Prime_Helix"], False) == pytest.approx(309.2, abs=0.1)
    # A FALL IS KNOWN BY THE GAME HOLDING ITS CLIP AS ONE, not by the clip's name.
    assert "for (const UAnimSequence* const Death : Creature->DeathAnimations)" in tests
    assert "for (const TCHAR* const Clip : {Each->Clips.Rises, Each->Clips.FallsApart})" in tests
    assert "for (const TCHAR* const Name : ACataclysmPlayerCharacter::DeathAnimationNames)" in tests
    assert sorted(re.findall(r"FallsOrRises\.Add\((.+)\);", tests)) == [
        "Death->GetPackage()->GetName()", "FString(ACataclysmPlayerCharacter::DeathAnimationFolder) / Name", "FileOf(Clip)"], (
        "a clip is called a fall or a rise by something other than the game holding it as one")


def test_a_root_the_clip_gives_up_is_read_held_as_the_game_draws_it():
    """The Mannequin's three attack clips step forward with their root; no body that plays them is drawn stepping."""
    helper = CLIP_HELPER.read_text(encoding="utf-8")
    assert "return Clip.bEnableRootMotion || Clip.bForceRootLock;" in helper
    held = helper[helper.index("if (RootIsHeld(Clip))"):]
    held = held[: held.index("\n\t\t\t}\n")]
    assert "There[Bone] = Made[Bone];" in held
    assert "ERootMotionRootLock::AnimFirstFrame" in held and "ERootMotionRootLock::Zero" in held
    assert "Found.Root = There[Bone].GetLocation();" in helper[: helper.index("if (RootIsHeld(Clip))")], (
        "where the clip has its root is no longer read before the root is held")
    # THE PLAYER AND ITS COPIES take the motion out and give it to nothing (issue #1126).
    player = (SOURCE / "Character" / "CataclysmPlayerCharacter.cpp").read_text(encoding="utf-8")
    bound = player[player.index("bool ACataclysmPlayerCharacter::PlayTheMannequinsAnimationOn("):]
    bound = bound[: bound.index("\n}\n")]
    assert "AnimInstance->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);" in bound
    # NOTHING HERE LEAVES A ROOT'S MOTION IN THE POSE, which is the one setting under which a slot draws it.
    for path in SOURCE.rglob("*.cpp"):
        if "Tests" not in path.parts:
            assert "NoRootMotionExtraction)" not in path.read_text(encoding="utf-8"), path.name
    # A LOOP OF THE CREATURES' OWN INSTANCE is read with the clip's own setting.
    creature = (SOURCE / "Character" / "CataclysmCreatureAnimInstance.cpp").read_text(encoding="utf-8")
    assert "FAnimExtractContext Extraction(static_cast<double>(LoopTime), Loop->bEnableRootMotion, DeltaTimeRecord," in creature


def test_the_void_nexus_roars_from_where_its_body_has_landed():
    """Its roar is the golem's `Spawn`, which begins in the air: 401 cm at 0.03 s, 78 at 0.33 s, 85 at most from there."""
    header = NEXUS_H.read_text(encoding="utf-8")
    assert "static constexpr float RoarClipBeginsAtSeconds = 1.0f / 3.0f;" in header
    # ITS OWN BODY'S ROAR BEGINS ON THE FLOOR, so that one is played from its first picture.
    assert "virtual float PhaseChangeClipBeginsAtSeconds() const override { return bWearsItsOwnBody ? 0.0f : RoarClipBeginsAtSeconds; }" in header
    source = GATEKEEPER_CPP.read_text(encoding="utf-8")
    plays = source[source.index("void ACataclysmGatekeeperCharacter::PlayPhaseChangeClip("):]
    plays = plays[: plays.index("\n}\n")]
    assert "const float From = PhaseChangeClipBeginsAtSeconds();" in plays
    assert re.search(r"PlayOneShotAtRate\(Clip, FMath::Clamp\(FMath::Max\(1\.0f, \(Length - From\) / Seconds\), MinimumPlayRate, "
                     r"MaximumPlayRate\), From\);", plays), "what is left of the clip is no longer what is played"
    assert plays.index("PlayOneShotAtRate(Clip,") < plays.index("PlayOneShot(Clip, Seconds);")
    # THE CHECK HOLDS WHAT IS PLAYED OF IT, from the Nexus's own figure.
    tests = CLIP_TESTS.read_text(encoding="utf-8")
    assert ('{TEXT("/Game/ParagonMinions/Characters/Minions/Prime_Helix/Animations/Spawn"), 0.0f,\n'
            "\t\t\t [](float) { return ACataclysmVoidNexusCharacter::RoarClipBeginsAtSeconds; },") in tests
    assert "its roar begins %.2f s into its clip, where the body has landed" in NEXUS_TESTS.read_text(encoding="utf-8")


def test_every_clip_an_enemy_or_a_minion_has_loaded_is_read_for_the_same_fault():
    tests = CLIP_TESTS.read_text(encoding="utf-8")
    for name in ("Cataclysm.ClipBody.NoClipOfAnEnemyOrAMinionTakesItsBodyAwayOrDrawsItBelowHalfItsSize",
                 "Cataclysm.ClipBody.ItsLimitsAreTheOnesABosssDrawnBodyIsHeldTo"):
        assert f'"{name}"' in tests
    assert "constexpr float LeastSizePercent = 50.0f;" in tests
    # THE FIRST CLIP THAT MEANS IT, with what is played of it taken from the Warlord's own figures.
    listed = tests[tests.index("TArray<FMeansIt> ClipsThatMeanIt()"):]
    listed = listed[: listed.index("\n\t}\n")]
    assert 'TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Animations/Ability_Ultimate"), Warlord_t::StoneClipHoldAtSeconds,' in listed
    assert "&Warlord_t::StoneClipRisesFromSeconds," in listed
    assert "static float StoneClipRisesFromSeconds(float ClipSeconds) { return FMath::Max(0.0f, ClipSeconds - StoneRiseSeconds); }" in (
        WARLORD_H.read_text(encoding="utf-8"))
    assert "CataclysmTestSkip::ReportSkippedHalf(" in tests, "a kind without its model is no longer named"
    assert ('"Cataclysm.Warlord.AsStoneHeHoldsHisCrouchThenRisesOnTheClipsLastSecondAndItsLeapIntoTheSkyIsNeverPlayed"'
            in WARLORD_TESTS.read_text(encoding="utf-8"))
