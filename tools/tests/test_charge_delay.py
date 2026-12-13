"""The delay between two uses of a skill with charges, and the refusal line said once per press.

WHY THIS EXISTS. The owner, 2026-12-12: one press of a movement skill holding charges spent them all on consecutive
frames ("I end up across the entire room"), and then: "it's fine if the player wants to hold down an ability to cast it
off cooldown. But there should be some kind of internal delay between presses for things with multiple charges". The
figure, 0.8 s, is a judgement recorded in `docs/DECISIONS.md` (2026-12-12).

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the `Cataclysm.ChargeDelay.` automation tests
never run on a pull request. These checks hold the wiring those tests measure.

WHAT IS CHECKED:

  1. the delay is one constant of 0.8 seconds, and the decisions log states the same figure;
  2. a key's press asks the delay before the skill is tried, and `CheckCooldown`, which every use asks, does not;
  3. `ApplyCooldown` notes a use for a skill holding more than one charge and for a use borrowed on Fervour;
  4. a held key is still passed on every frame: no press is dropped for having been pressed before;
  5. the refusal line is written once per press, and the key's release forgets that it was.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem"
COMPONENT_CPP = SOURCE / "CataclysmAbilitySystemComponent.cpp"
ABILITY_CPP = SOURCE / "CataclysmGameplayAbility.cpp"
DECISIONS = REPO_ROOT / "docs" / "DECISIONS.md"


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def squeeze(text: str) -> str:
    """Whitespace runs as one space, so a wrapped call reads as one line."""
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


def test_the_delay_is_one_constant_of_eight_tenths_of_a_second_and_the_log_says_so():
    source = squeeze(code(COMPONENT_CPP))
    found = re.findall(
        r"const float UCataclysmAbilitySystemComponent::SkillChargeUseDelaySeconds = ([0-9.]+)f;", source
    )
    assert found == ["0.8"], f"the delay should be stated once, as 0.8f; found {found}"
    log = DECISIONS.read_text(encoding="utf-8")
    assert "## 2026-12-12 — A skill with charges waits 0.8 s between two uses" in log


def test_a_keys_press_asks_the_delay_before_trying_the_skill_and_the_cooldown_check_does_not():
    process = squeeze(
        body(code(COMPONENT_CPP), "void UCataclysmAbilitySystemComponent::ProcessAbilityInput(", "ProcessAbilityInput")
    )
    asked = process.find("SkillChargeDelaySecondsLeft(Ability->Slot) > 0.0f")
    tried = process.find("bInsideTheDelay || !TryActivateAbility(Handle")
    assert asked != -1, "a key's press no longer asks the delay"
    assert tried != -1 and asked < tried, "the delay must refuse before the skill is tried, or the borrowed step lets it"
    check = squeeze(body(code(ABILITY_CPP), "bool UCataclysmGameplayAbility::CheckCooldown(", "CheckCooldown"))
    assert "SkillChargeDelaySecondsLeft" not in check, (
        "CheckCooldown must not ask the delay: a use no key made is not a press, and the tests that use a skill of "
        "several charges at one instant would be refused"
    )


def test_a_use_is_noted_for_a_skill_of_several_charges_and_for_a_borrowed_use():
    apply = squeeze(body(code(ABILITY_CPP), "void UCataclysmGameplayAbility::ApplyCooldown(", "ApplyCooldown"))
    assert apply.count("NoteSkillChargeUsed(Slot)") == 2, "ApplyCooldown should note a borrowed use and a charged use"
    assert "SkillChargesMaximum(SkillTagsForStats()) > 1 || Borrowed > 0.0f" in apply


def test_a_held_key_is_still_passed_on_every_frame():
    pressed = squeeze(
        body(
            code(COMPONENT_CPP),
            "void UCataclysmAbilitySystemComponent::AbilityInputTagPressed(",
            "AbilityInputTagPressed",
        )
    )
    assert "InputPressedSpecHandles.AddUnique(Spec.Handle);" in pressed
    assert "SlotKeysRefusalSaid" not in pressed, "a press must not be dropped for its key having been down before"


def test_the_refusal_line_is_said_once_per_press_and_the_release_forgets_it():
    source = code(COMPONENT_CPP)
    process = squeeze(
        body(source, "void UCataclysmAbilitySystemComponent::ProcessAbilityInput(", "ProcessAbilityInput")
    )
    assert "!bSaidThisPress" in process and "SlotKeysRefusalSaid.Add(*Key);" in process
    released = squeeze(
        body(
            source,
            "void UCataclysmAbilitySystemComponent::AbilityInputTagReleased(",
            "AbilityInputTagReleased",
        )
    )
    assert "SlotKeysRefusalSaid.Remove(InputTag);" in released
    forget = squeeze(
        body(source, "void UCataclysmAbilitySystemComponent::ForgetHeldSlotKeys(", "ForgetHeldSlotKeys")
    )
    assert "SlotKeysRefusalSaid.Reset();" in forget
