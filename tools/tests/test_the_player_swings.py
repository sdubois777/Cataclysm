"""The player character moves when it uses a skill, and the swing does not walk it forward.

WHY THIS EXISTS. Issue #1126. The player used every skill it had without moving
at all: the cast effect flashed, damage landed, and the body stood still through
it. Until issue #1124 there was no skeleton to play anything on, so there was
nothing to fix; now there is.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the
automation tests in
`game/Source/Cataclysm/Tests/CataclysmPlayerAttackAnimationTests.cpp` never run
on a pull request. Reading the source as text does. That is the same arrangement
`tools/tests/test_the_player_has_a_body.py` uses.

THE THING MOST WORTH GUARDING IS THE ROOT MOTION. All three attack clips carry
it, measured through the editor on 2026-09-01, and
`UCharacterMovementComponent` takes root motion from montages by default. Left
alone, every basic attack shoves the character a step forward -- and the basic
attack fires by itself, several times a second, at whatever is in reach. Nothing
about the code that plays the clip would look wrong; the character would simply
drift across the floor while fighting.

THE SECOND THING IS THAT THE CALL IS IN THE SHARED PLACE. All eight skill shapes
call `UCataclysmSkillTemplate::CommitAndBegin` first, so the call belongs there
and nowhere else. Put in one shape's `ActivateAbility` instead, seven of the
eight would silently animate nothing.

WHAT IS NOT CHECKED HERE. Whether the swing looks like a swing, whether it is
the right clip for the weapon being held, or whether it lands where the damage
does. The automation command in `tools/unreal_build.py` passes `-nullrhi`, so
nothing reaches a screen under test. Somebody has to look.
"""

from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
PLAYER_CPP = SOURCE / "Character" / "CataclysmPlayerCharacter.cpp"
PLAYER_H = SOURCE / "Character" / "CataclysmPlayerCharacter.h"
BASE_H = SOURCE / "Character" / "CataclysmCharacterBase.h"
SKILL_CPP = SOURCE / "AbilitySystem" / "CataclysmSkillTemplate.cpp"
SHAPES_CPP = SOURCE / "AbilitySystem" / "CataclysmSkillTemplates.cpp"
STALKER_CPP = SOURCE / "Character" / "CataclysmCorruptedStalkerCharacter.cpp"
CONTENT = REPO_ROOT / "game" / "Content"
ASSET_RECORD = REPO_ROOT / "game" / "docs" / "player-source-assets.md"

#: The clips the character cycles through, and the one deliberately left out.
#:
#: MM_ChargedAttack IS EXCLUDED ON PURPOSE. At 1.8333 seconds it is nearly three
#: times a fast weapon's swing interval, so cycling it into an attack that fires
#: by itself would mean playing it at close to triple speed. It is copied into
#: the repository and available for a skill that deserves a heavier swing.
ATTACK_CLIPS = ("MM_Attack_01", "MM_Attack_02", "MM_Attack_03")
NOT_CYCLED = "MM_ChargedAttack"


def read(path: pathlib.Path) -> str:
    if not path.is_file():
        pytest.fail(
            f"{path.relative_to(REPO_ROOT).as_posix()} does not exist. Making "
            f"the player swing is issue #1126; if a file was renamed, rename it "
            f"here too.")
    return path.read_text(encoding="utf-8")


def strip_comments(text: str) -> str:
    """The file's code, without its comments.

    Every rule in this project is written down beside the code that implements
    it, in a comment naming the very thing being searched for. Searching the raw
    text finds the explanation rather than the code.
    """
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def function_body(text: str, signature: str) -> str:
    """A function's code, with its comments stripped out."""
    start = text.find(signature)
    assert start != -1, f"the source has no {signature!r}"
    end = text.find("\n}\n", start)
    assert end != -1, f"{signature!r} is not closed"

    body = text[start:end]
    body = re.sub(r"/\*.*?\*/", " ", body, flags=re.DOTALL)
    body = re.sub(r"//[^\n]*", " ", body)
    return body


# --------------------------------------------------------------------------
# The swing happens at all, and in the one shared place
# --------------------------------------------------------------------------


def test_using_any_skill_plays_an_attack_animation():
    """The call sits in the function every skill shape calls first."""
    body = function_body(
        read(SKILL_CPP), "bool UCataclysmSkillTemplate::CommitAndBegin")

    assert "PlayAttackAnimation" in body, (
        "UCataclysmSkillTemplate::CommitAndBegin does not call "
        "PlayAttackAnimation, so a character uses every skill it has without "
        "moving. That is what issue #1126 set out to fix.")


def test_the_call_is_in_the_shared_place_and_not_in_one_shape():
    """Eight shapes, one call.

    A call placed in `UCataclysmStrikeSkill::ActivateAbility` instead would
    animate a sword swing and nothing else: the other seven shapes would use
    their skills in silence and nothing would look broken in that one file.
    """
    shapes = strip_comments(read(SHAPES_CPP))

    assert "PlayAttackAnimation" not in shapes, (
        "CataclysmSkillTemplates.cpp calls PlayAttackAnimation from an "
        "individual skill shape. It belongs in "
        "UCataclysmSkillTemplate::CommitAndBegin, which all eight shapes call "
        "first, so that one call reaches every shape and the basic attack.")

    # AND THE SHARED FUNCTION IS STILL THE ONE THEY ALL CALL. If a shape ever
    # stopped calling it, the check above would keep passing while that shape
    # silently animated nothing.
    calls = shapes.count("CommitAndBegin(Handle, ActorInfo, ActivationInfo)")
    assert calls == 8, (
        f"{calls} of the eight skill shapes call CommitAndBegin, not 8. Every "
        f"shape has to, or the ones that do not animate nothing and pay no "
        f"cost.")


def test_a_movement_skill_and_an_aura_toggle_play_no_swing():
    """Two exemptions from the clip, and only two.

    A MOVEMENT SKILL, since 2026-09-02: the project owner pressed the
    Greatsword's charge and saw "this weird punch when he starts moving".

    AN AURA TOGGLE, since issue #1180's ruling of 2026-09-14: "keep the unarmed
    punch clip for SelfBuff, Summon, Deployable and Aura for now, and suppress
    it on Aura toggles." A toggle is an aura with no Duration, which is
    `UCataclysmAuraSkill`'s own definition, so the Duration test is part of the
    exemption: without it every aura would be exempt, Living Pyre included,
    and "keep ... Aura" would mean nothing.

    CHECKED FROM PYTHON because continuous integration builds no C++; the
    automation tests in `CataclysmPlayerAttackAnimationTests.cpp` check what
    actually plays.
    """
    body = function_body(
        read(SKILL_CPP), "bool UCataclysmSkillTemplate::CommitAndBegin")

    assert "Shape() != ECataclysmSkillShape::Movement" in body, (
        "CommitAndBegin no longer exempts the Movement shape from the attack "
        "clip, so a charge throws a punch and then runs.")

    toggle = re.search(
        r"Shape\(\)\s*==\s*ECataclysmSkillShape::Aura\s*&&\s*"
        r"Params\.Duration\s*<=\s*0\.0f", body)
    assert toggle, (
        "CommitAndBegin does not exempt an aura with no Duration -- a toggle -- "
        "from the attack clip, so switching Conflagration on throws a punch. "
        "Ruled under issue #1180: suppress it on Aura toggles.")

    for shape in ("SelfBuff", "Summon", "Deployable"):
        assert f"ECataclysmSkillShape::{shape}" not in body, (
            f"CommitAndBegin names the {shape} shape. The ruling of issue #1180 "
            f"keeps the clip for {shape} for now; only Movement and an aura "
            f"toggle are exempt.")


def test_the_default_is_to_do_nothing_so_enemies_are_unaffected():
    """A virtual with an empty body, because the skeletons differ.

    `ACataclysmHellhoundCharacter` uses a skill template and wears a Paragon
    body. A Mannequin clip played on it would be an animation for a skeleton it
    does not have.
    """
    base = read(BASE_H)

    assert "virtual void PlayAttackAnimation() {}" in base, (
        "ACataclysmCharacterBase does not declare PlayAttackAnimation as a "
        "virtual that does nothing. Every enemy relies on that default: they "
        "animate their own attacks from their own classes with clips from "
        "their own packs, and must not be given the player's.")


# --------------------------------------------------------------------------
# The swing does not walk the character forward
# --------------------------------------------------------------------------


def test_no_animation_may_move_the_character():
    """The half that breaks silently, and the reason this file exists.

    All three attack clips carry root motion and an animation instance defaults
    to `RootMotionFromMontagesOnly`, so without something stopping it every
    basic attack drives the capsule forward -- several times a second, at
    whatever happens to be in reach.

    THIS CHECK REPLACED ONE THAT WAS WORTHLESS, AND THAT IS WORTH RECORDING.
    The first version asserted that `PlayAttackAnimation` cleared
    `bEnableRootMotionTranslation` and `bEnableRootMotionRotation` on the
    montage. It passed. The project owner then played the game and reported
    every ability making the character surge forward: "it's just a slide
    forward". Those two flags are read in `UAnimMontage::PostLoad` and nowhere
    else at run time; what decides it is `UAnimMontage::HasRootMotion()`, which
    asks each sequence and never looks at either flag, and which
    `UAnimInstance::Montage_Play` consults while starting the montage -- so a
    flag set afterwards was set too late twice over.

    THE LESSON IS THE SHAPE OF THE CHECK, not the API. The old one asserted
    that a line I wrote was present. It could not tell whether the character
    moved, so it could not fail for the reason it existed.

    THE LINE MOVED INTO `PlayTheMannequinsAnimationOn` IN ISSUE #2806, a static
    the player and the creatures that copy it both call, so it is looked for
    there, and `ResolveAnimationBlueprint` is held to calling it.
    """
    source = read(PLAYER_CPP)
    body = function_body(
        source, "bool ACataclysmPlayerCharacter::PlayTheMannequinsAnimationOn")

    assert "SetRootMotionMode(ERootMotionMode::IgnoreRootMotion)" in body, (
        "PlayTheMannequinsAnimationOn does not set the animation instance to "
        "ignore root motion, so every attack clip drives the character "
        "forward. IgnoreRootMotion means 'extract it but do not apply it', "
        "which keeps the mesh on the capsule while moving neither.")

    player = function_body(
        source, "bool ACataclysmPlayerCharacter::ResolveAnimationBlueprint")
    assert "PlayTheMannequinsAnimationOn(MeshComponent)" in player, (
        "ResolveAnimationBlueprint no longer calls PlayTheMannequinsAnimationOn, "
        "so the player's animation Blueprint is set somewhere this check does "
        "not look, and may not ignore root motion.")


def test_using_a_skill_turns_the_character_to_face_the_aim():
    """The body faces what the skill is aimed at.

    WHY THIS EXISTS. The project owner played the first attack animations on
    2026-09-01 and reported that the character attacked in the direction it was
    facing "instead of attacking towards the mouse". A skill has always aimed
    its damage and its effect with `AimDirection`; nothing ever turned the
    character, so the body faced whatever direction it last walked in. With
    nothing drawn that was invisible. With a visible body swinging a visible
    weapon it is not.

    IN THE SHARED FUNCTION, so all eight skill shapes turn rather than one.
    """
    body = function_body(
        read(SKILL_CPP), "bool UCataclysmSkillTemplate::CommitAndBegin")

    turn = function_body(
        read(SKILL_CPP), "void UCataclysmSkillTemplate::FaceTheAim")

    assert "FaceTheAim();" in body and "SetActorRotation" in turn, (
        "UCataclysmSkillTemplate::CommitAndBegin does not turn the character to "
        "face its aim, so a skill hits toward the cursor while the body faces "
        "wherever it last walked.")

    assert "Facing.Pitch = 0.0f" in turn and "Facing.Roll = 0.0f" in turn, (
        "the facing is not flattened to yaw. A cursor trace lands on the floor, "
        "so aiming a character at it without clearing pitch tips the character "
        "over.")


def test_the_ineffective_montage_flags_are_not_used_again():
    """The approach that looks right, does nothing, and was tried.

    PINNED SO IT IS NOT TRIED A SECOND TIME. Clearing the montage's root motion
    flags is the obvious-looking answer and reads correctly in a diff. It has
    no effect at run time. If it ever comes back it will come back with a
    confident comment attached, so this is what says otherwise.
    """
    code = strip_comments(read(PLAYER_CPP))

    for flag in ("bEnableRootMotionTranslation", "bEnableRootMotionRotation"):
        assert flag not in code, (
            f"CataclysmPlayerCharacter.cpp sets {flag} again. Those two are "
            f"read in UAnimMontage::PostLoad and nowhere else at run time, so "
            f"setting them on a montage does not stop root motion. "
            f"SetRootMotionMode(ERootMotionMode::IgnoreRootMotion) in "
            f"ResolveAnimationBlueprint is what does.")


def test_the_swing_goes_through_the_animation_blueprint_slot():
    """Through the slot, so locomotion keeps running underneath.

    Played onto the component directly -- which is what a death does -- the
    swing would replace the locomotion graph and the character would hold the
    last frame of it until something else took the mesh back.

    THE SWING MOVED INTO `PlayTheMannequinsSwing` IN ISSUE #2811, a static the
    player and the creatures that copy it both call, so it is looked for there,
    and `test_the_player_and_its_copies_swing_through_one_step` holds both to
    calling it.
    """
    body = function_body(
        read(PLAYER_CPP), "float ACataclysmPlayerCharacter::PlayTheMannequinsSwing")

    assert "PlaySlotAnimationAsDynamicMontage" in body, (
        "PlayTheMannequinsSwing does not play through the animation Blueprint's "
        "slot. ABP_Unarmed carries a DefaultSlot exactly so an attack can blend "
        "over the locomotion graph and back out again.")

    assert "PlayAnimation(" not in body, (
        "PlayTheMannequinsSwing plays the clip onto the mesh component directly. "
        "That is what PlayDeathAnimation does, and it is right there because a "
        "corpse must hold its last frame. A swing must not: the character would "
        "freeze mid-attack.")


def test_a_clip_is_never_slowed_below_its_authored_speed():
    """Faster to fit, never slower, which is the Abyssal Warden's rule -- for a
    use of one swing.

    Every attack clip is longer than the interval a weapon's attack speed
    allows, so the rate only ever needs raising. Stretching a clip to fill a
    longer window reads as slow motion, which the Brute's comments record as
    having been tried and rejected. In `PlayTheMannequinsSwing` since issue #2811,
    and in `AttackClipPlayRate`, which it calls, since 2026-12-16.

    A USE LONGER THAN ONE SWING, a Heavy since 2026-12-16 (the owner: "No
    cooldown, slower swing"), floors at `MinimumSkillPlayRate` instead, 0.75,
    so a slower Heavy is seen to swing slower; the Unreal test
    `Cataclysm.HeavyNoCooldown.` holds the figures. This test holds that a use
    of one swing keeps the floor of 1 and that both are capped.
    """
    swing = function_body(
        read(PLAYER_CPP), "float ACataclysmPlayerCharacter::PlayTheMannequinsSwing")
    assert "Rate = AttackClipPlayRate(" in swing, (
        "PlayTheMannequinsSwing no longer takes its play rate from "
        "AttackClipPlayRate, so the floor and cap below may not apply to it.")

    body = function_body(
        read(PLAYER_CPP), "float ACataclysmPlayerCharacter::AttackClipPlayRate")

    assert "UseTime > 1.0f ? MinimumSkillPlayRate : 1.0f" in body, (
        "AttackClipPlayRate does not floor the play rate at 1 for a use of one "
        "swing, so a clip shorter than the swing interval would be stretched and "
        "play in slow motion.")

    assert "MaximumAttackPlayRate" in body, (
        "AttackClipPlayRate does not cap the play rate. Attack speed is a stat "
        "that affixes and passives raise and nothing in the design caps it, so "
        "a character stacked far enough would ask for a clip at many times "
        "speed.")


def test_the_player_and_its_copies_swing_through_one_step():
    """The player and the creatures that copy it play their swing through one step.

    Issue #2811, ruled by the coordinating session on 2026-11-21: the Corrupted
    Stalker and the Worn Residue double swing as the player does, through the
    player's own `PlayTheMannequinsSwing`, so the two cannot drift. A copy that
    played its own clip here would pass every test that asks what it plays
    today and drift from the player at the next change to either.
    """
    player = function_body(
        read(PLAYER_CPP), "void ACataclysmPlayerCharacter::PlayAttackAnimation")
    assert "PlayTheMannequinsSwing(" in player, (
        "ACataclysmPlayerCharacter::PlayAttackAnimation no longer calls "
        "PlayTheMannequinsSwing, so the player swings somewhere this file does "
        "not look and its copies may no longer swing as it does.")

    stalker = function_body(
        read(STALKER_CPP),
        "void ACataclysmCorruptedStalkerCharacter::PlayAttackAnimation")
    assert "ACataclysmPlayerCharacter::PlayTheMannequinsSwing(" in stalker, (
        "ACataclysmCorruptedStalkerCharacter::PlayAttackAnimation does not call "
        "the player's PlayTheMannequinsSwing, so the copies swing by code of "
        "their own and can drift from the player.")
    assert "PlaySlotAnimationAsDynamicMontage" not in stalker, (
        "ACataclysmCorruptedStalkerCharacter::PlayAttackAnimation plays a clip "
        "itself rather than through the player's step.")


def test_a_test_that_finishes_a_copys_swing_takes_its_ai_away_first():
    """Every test that moves the clock to finish a copy's swing takes the copy's AI away first, and the helper refuses
    a caster an AI controller still drives.

    Issue #2811, window D: moving the clock fires the copy's controller's think timer, and a think attacks any hostile
    target in reach, so a copy left with its controller swung again during the wait -- at a moment set by how many
    enemies earlier tests had possessed. About thirteen blows' worth at tier 1 of
    `WhatACorruptedStalkerIsBuiltWithAtEachTier` in its group alone and in the suite, and at tier 5 in its group alone
    only; and a third clip where the second was due in the whole suite only.
    Checked per test: each `RunTest` that calls `FinishTheSwingsOf` also calls `TakeTheAIFrom` before it.
    """
    helper = strip_comments(read(SOURCE / "Tests" / "CataclysmTestSwings.h"))
    finish = function_body(helper, "inline bool FinishTheSwingsOf")
    assert re.search(r"if\s*\(\s*AnAIDrives\(\s*Caster\s*\)\s*\)\s*\{\s*return\s+false\s*;", finish), (
        "FinishTheSwingsOf moves the clock for a caster an AI controller still drives, so its thinking can strike "
        "during the wait at a moment set by test order")
    assert "Brain->UnPossess();" in function_body(helper, "inline bool TakeTheAIFrom"), (
        "TakeTheAIFrom does not take the controller away")

    checked = 0
    for path in sorted((SOURCE / "Tests").glob("*.cpp")):
        text = strip_comments(read(path))
        tests = {}
        for match in re.finditer(r"bool\s+(\w+)::RunTest\(", text):
            opening = text.index("{", match.end())
            depth = 0
            for index in range(opening, len(text)):
                depth += {"{": 1, "}": -1}.get(text[index], 0)
                if depth == 0:
                    tests[match.group(1)] = (opening, index)
                    break
        # A HELPER THAT FINISHES A SWING, outside every test: the tests that call it are the ones checked.
        reaching = ["CataclysmTestSwings::FinishTheSwingsOf("]
        for match in re.finditer(r"CataclysmTestSwings::FinishTheSwingsOf\(", text):
            if any(begin < match.start() < end for begin, end in tests.values()):
                continue
            helper = re.findall(r"\n\t(?:inline\s+)?[\w:<>*&]+\s+(\w+)\([^;{]*\)\s*\{", text[:match.start()])
            assert helper, f"{path.name} finishes a swing outside a test and outside a named helper"
            reaching.append(f"{helper[-1]}(")
        for name, (begin, end) in tests.items():
            body = text[begin:end]
            first = min((body.find(call) for call in reaching if body.find(call) != -1), default=-1)
            if first == -1:
                continue
            checked += 1
            taken = body.find("CataclysmTestSwings::TakeTheAIFrom(")
            assert -1 < taken < first, (
                f"{path.name}: {name} finishes a copy's swing without taking its AI away first")
    assert checked >= 5, f"only {checked} tests finish a copy's swing; the sweep reads the wrong folder"


# --------------------------------------------------------------------------
# The clips
# --------------------------------------------------------------------------


def test_the_three_cycled_clips_are_named_and_present():
    """Three clips, cycled in order, and each one is a real asset."""
    text = read(PLAYER_CPP)

    named = re.findall(r"TEXT\(\"(MM_Attack_\w+|MM_ChargedAttack)\"\)", text)
    assert named == list(ATTACK_CLIPS), (
        f"CataclysmPlayerCharacter.cpp names {named} as its attack clips, "
        f"expected {list(ATTACK_CLIPS)} in that order. The order is the cycle, "
        f"so changing it changes which clip follows which.")

    for name in named:
        on_disk = (CONTENT / "Characters" / "Mannequins" / "Anims" / "Unarmed"
                   / "Attack" / (name + ".uasset"))
        assert on_disk.is_file(), (
            f"{name} is named as an attack clip but "
            f"{on_disk.relative_to(REPO_ROOT).as_posix()} does not exist.")


def test_the_charged_attack_is_left_out_on_purpose_and_still_present():
    """Excluded from the cycle, kept in the repository.

    PINNED SO THAT LEAVING IT OUT STAYS A DECISION. It is the obvious fourth
    clip and somebody will wonder why it is not used; this is where the answer
    is, next to a check that it is still there to be used later.
    """
    text = read(PLAYER_CPP)

    assert f'TEXT("{NOT_CYCLED}")' not in text, (
        f"{NOT_CYCLED} is now in the attack cycle. At 1.8333 seconds it is "
        f"nearly three times a fast weapon's swing interval, so cycling it into "
        f"an attack that fires by itself means playing it at close to triple "
        f"speed. If that is wanted, say why here.")

    on_disk = (CONTENT / "Characters" / "Mannequins" / "Anims" / "Unarmed"
               / "Attack" / (NOT_CYCLED + ".uasset"))
    assert on_disk.is_file(), (
        f"{NOT_CYCLED} is no longer in the repository. It is deliberately not "
        f"cycled but is kept for a skill that deserves a heavier swing.")


def test_the_asset_record_names_the_attack_clips():
    """The durable record of what each clip is and how long it runs."""
    text = read(ASSET_RECORD)

    for name in (*ATTACK_CLIPS, NOT_CYCLED):
        assert name in text, (
            f"{ASSET_RECORD.relative_to(REPO_ROOT).as_posix()} does not "
            f"mention {name}. It is the only record of the attack clips' "
            f"lengths and that they carry root motion.")
