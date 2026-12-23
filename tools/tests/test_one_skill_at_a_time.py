"""One active skill at a time: the wiring the `Cataclysm.OneSkillAtATime.` automation tests measure.

WHY THIS EXISTS. The owner, 2026-12-12: "all abilities should be prevented from being used while another ability is in
use". The two answers that shaped it: "Movement and aura (Recommended)", so a movement skill and an aura are used at
once whatever is in use, and a movement press cuts the swing in use short with any blow still waiting for it; and "Save
the latest press (Recommended)", so a press made while another skill is in use is kept and fires when that use ends,
paying nothing until then. The decisions log has the entry (2026-12-12).

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests never run on a pull
request. These checks hold the wiring they measure.

WHAT IS CHECKED:

  1. a key's press tries the saved press first, once nothing keeps it waiting and its own charge delay is over, and
     saves a press another skill keeps waiting instead of trying it;
  2. the two exceptions are a movement skill and an aura, and nothing else, but for the third that a passive node gives:
     a skill that places a gadget, for a player holding Field Engineer's fourth point (2026-12-21);
  3. a use records itself only for the player's presses: a movement press cancels the swing, an aura records nothing,
     and every other press records its whole swing;
  4. a use whose whole run blocks stops blocking when its ability ends;
  5. the basic attack's press path waits for another skill and for a saved press, before it swings;
  6. a death and letting go of the pawn forget the saved press, and the input a pause or a stun clears does not;
  7. the cut clip's blend-out is one constant of 0.1 s, given to `StopSlotAnimation` with the attack slot.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
COMPONENT_CPP = SOURCE / "AbilitySystem" / "CataclysmAbilitySystemComponent.cpp"
COMPONENT_H = SOURCE / "AbilitySystem" / "CataclysmAbilitySystemComponent.h"
TEMPLATE_CPP = SOURCE / "AbilitySystem" / "CataclysmSkillTemplate.cpp"
BASIC_CPP = SOURCE / "AbilitySystem" / "CataclysmBasicAttack.cpp"
CONTROLLER_CPP = SOURCE / "Player" / "CataclysmPlayerController.cpp"
CHARACTER_CPP = SOURCE / "Character" / "CataclysmPlayerCharacter.cpp"
DECISIONS = REPO_ROOT / "docs" / "DECISIONS.md"


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed, and whitespace runs as one space."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    text = re.sub(r"//[^\n]*", " ", text)
    return re.sub(r"\s+", " ", text)


def body(text: str, signature: str, where: str) -> str:
    """The braces-matched body of the function whose signature opens at `signature`."""
    start = text.find(signature)
    assert start != -1, f"{where} no longer defines {signature!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[opening : index + 1]
    raise AssertionError(f"{where}: unbalanced braces after {signature!r}")


def test_a_keys_press_tries_the_saved_press_first_and_saves_one_that_must_wait():
    process = body(code(COMPONENT_CPP), "void UCataclysmAbilitySystemComponent::ProcessAbilityInput(", "the component")
    first = process.find("ToActivate.Insert(SavedPress, 0);")
    loop = process.find("for (const FGameplayAbilitySpecHandle& Handle : ToActivate)")
    assert first != -1, "the saved press is no longer put before this frame's presses"
    assert loop != -1 and first < loop, "the saved press must be put first before the presses are tried"
    assert "!ASkillInUseBlocks(SavedPress)" in process[:loop], "the saved press must wait until nothing blocks it"
    assert "!SavedPressIsInsideItsChargeDelay()" in process[:loop], (
        "the saved press must also wait out its own charge delay, or it is tried, refused and lost"
    )

    assert "&& !UCataclysmMovementSkill::IsInTheAir(GetAvatarActor()))" in process[:loop], (
        "the saved press must also wait until a leap has landed, or a Field Engineer's gadget is placed in the air"
    )

    saved = process.find("KeepThePress(Handle, Pressed->SkillName); continue;", loop)
    tried = process.find("TryActivateAbility(Handle", loop)
    # EVERY SKILL WAITS while the user is in the air of a leap (2026-12-23), a movement skill, an aura and a gadget too.
    asked = process.find("if (Pressed && (UCataclysmMovementSkill::IsInTheAir(GetAvatarActor()) || "
                         "(ASkillInUseBlocks(Handle) && !Pressed->NeverWaitsForAnotherSkill())))", loop)
    assert asked != -1, "a press no longer asks whether another skill keeps it waiting"
    assert saved != -1 and tried != -1 and asked < saved < tried, (
        "a press that must wait has to be saved and skipped before it is tried, or it is paid for at once"
    )

    keep = body(code(COMPONENT_CPP), "void UCataclysmAbilitySystemComponent::KeepThePress(", "the component")
    held = keep.find("if (!KeysJustDown.Contains(Handle) && (HasASavedPress() || "
                     "UCataclysmMovementSkill::ItsOwnKeyWaitsInTheAir(GetAvatarActor()))) { return; }")
    assert held != -1 and held < keep.find("SavedPress = Handle; SavedPlacing.Reset();"), (
        "a key that is only held must not take the place of a press that waits (the owner, 2026-12-12: the latest press)"
    )


def test_the_two_exceptions_are_a_movement_skill_and_an_aura_and_no_ultimate_is_one():
    """No Ultimate since the owner's ruling of 2026-12-21: every one waits, whatever its shape."""
    never = body(code(TEMPLATE_CPP), "bool UCataclysmSkillTemplate::NeverWaitsForAnotherSkill(", "the template")
    assert never == ("{ return GetDesignedSlot() != ECataclysmAbilitySlot::Ultimate && (IsAMovementSkill() || "
                     "Shape() == ECataclysmSkillShape::Aura); }"), never


def test_a_skill_that_places_a_gadget_begins_beside_another_only_for_a_holder_of_the_row():
    """The owner's approval of 2026-12-21 (the Saboteur's changes, line 22): "You can use a skill that places a gadget while
    you are using another skill". ITS OWN SWING IS ASKED FIRST, whoever holds the row: without a cooldown a held key would
    otherwise place a gadget on every frame."""
    component = code(COMPONENT_CPP)
    blocks = body(component, "bool UCataclysmAbilitySystemComponent::ASkillInUseBlocks(", "the component")
    own = blocks.find("WaitsOutItsOwnSwing(Pressing)) { return true; }")
    other = blocks.find("return AnotherSkillIsInUse(Pressing) && !MayBeginBesideAnother(Pressing);")
    assert -1 < own < other, "a skill's own swing must be asked before another skill's, and the row only about another's"
    may = body(component, "bool UCataclysmAbilitySystemComponent::MayBeginBesideAnother(", "the component")
    assert ("return Skill && Skill->PlacesAGadget() && "
            "StatForSkill(FName(GadgetSkillsNeverWaitStat), Skill->SkillTags, 0.0f) > 0.0f;" in may), (
        "only a skill that places a gadget, and only with the row, may begin beside another")


def test_a_use_records_itself_for_the_players_presses_only():
    commit = body(code(TEMPLATE_CPP), "bool UCataclysmSkillTemplate::CommitAndBegin(", "the template")
    player = commit.find("Cast<ACataclysmPlayerState>(User->GetOwnerActor())")
    assert player != -1, "the record must be kept only on a player's ability system: a creature's skills are its own"
    after = commit[player:]
    cancel = after.find("User->CancelTheSwingInUse();")
    aura = after.find("else if (Shape() != ECataclysmSkillShape::Aura)")
    note = after.find("User->NoteSkillUseBegan(Handle, SecondsOfTheWholeSwing(), ItsWholeRunBlocksOtherSkills());")
    assert after.find("if (IsAMovementSkill())") < cancel, "a movement press must cut the swing in use short"
    assert -1 < cancel < aura < note, "an aura records nothing, and every other press records its whole swing"
    # NOT FOR A FREE START. The block sits inside the `!bFreeRepeat` branch the skill-use slow uses.
    free = commit.rfind("if (!bFreeRepeat)", 0, player)
    slow = commit.find("BeginTheUseSlow();", free)
    assert free != -1 and -1 < slow < player, "the record belongs inside the same `!bFreeRepeat` block as the slow"


def test_a_whole_run_stops_blocking_when_its_ability_ends():
    end = body(code(TEMPLATE_CPP), "void UCataclysmSkillTemplate::EndAbility(", "the template")
    ended = end.find("User->NoteSkillUseEnded(Handle);")
    assert ended != -1, "an ended ability no longer stops its whole run blocking"
    assert end.rfind("if (bWasRunning && !IsActive())", 0, ended) != -1


def test_the_basic_attack_waits_for_another_skill_and_for_a_saved_press():
    swing = body(code(CONTROLLER_CPP), "bool ACataclysmPlayerController::TrySwing(", "the controller")
    waits = swing.find("UCataclysmBasicAttack::WaitsForAnotherSkill(AbilitySystem)")
    swung = swing.find("UCataclysmBasicAttack::Swing(AbilitySystem, Target)")
    assert -1 < waits < swung, "the basic attack must ask before it swings"
    asks = body(code(BASIC_CPP), "bool UCataclysmBasicAttack::WaitsForAnotherSkill(", "the basic attack")
    assert "AbilitySystem->HasASavedPress()" in asks, "a saved press must go before the next swing (J4)"
    assert "AbilitySystem->ASkillInUseBlocks(" in asks


def test_a_death_and_letting_go_of_the_pawn_forget_the_saved_press_and_a_cleared_input_does_not():
    component = code(COMPONENT_CPP)
    death = body(component, "FCataclysmWhatDeathEnded UCataclysmAbilitySystemComponent::ClearWhatDeathEnds(", "death")
    assert "ForgetTheSavedPress();" in death
    unpossess = body(code(CONTROLLER_CPP), "void ACataclysmPlayerController::OnUnPossess(", "the controller")
    assert "ASC->ForgetTheSavedPress();" in unpossess
    cleared = body(component, "void UCataclysmAbilitySystemComponent::ClearAbilityInput(", "the component")
    assert "SavedPress" not in cleared and "ForgetTheSavedPress" not in cleared, (
        "a pause or a stun clears the held keys and must keep the saved press (the coordinating session, J2)"
    )


def test_the_cut_clip_blends_out_over_one_constant_of_a_tenth_of_a_second():
    header = code(COMPONENT_H)
    found = re.findall(r"static constexpr float CancelledSwingBlendOutSeconds = ([0-9.]+)f;", header)
    assert found == ["0.1"], f"the blend-out should be stated once, as 0.1f; found {found}"
    cancel = body(code(COMPONENT_CPP), "void UCataclysmAbilitySystemComponent::CancelTheSwingInUse(", "the component")
    assert "if (bCutASwingShort) { Swinger->BreakOffTheSwing(); }" in cancel, "stop a clip only for a cut swing"
    stop = body(code(CHARACTER_CPP), "void ACataclysmPlayerCharacter::BreakOffTheSwing()", "the character")
    assert "StopTheMovement(UCataclysmAbilitySystemComponent::CancelledSwingBlendOutSeconds);" in stop, "over the one constant"
    clips = body(code(CHARACTER_CPP), "void ACataclysmPlayerCharacter::StopTheMovement(", "the character")
    for slot in ("AttackSlotName", "LeftHandSlotName"):
        assert f"AnimInstance->StopSlotAnimation(BlendOutSeconds, {slot});" in clips, f"the clip in {slot} is stopped"
    log = DECISIONS.read_text(encoding="utf-8")
    heading = "## 2026-12-12 — One active skill at a time:"
    assert heading in log, "the decisions log no longer has the entry this rule was ruled in"
    entry = log[log.index(heading) :].split("\n---", 1)[0]
    assert "short, 0.1 s (`UCataclysmAbilitySystemComponent::CancelledSwingBlendOutSeconds`)" in entry
