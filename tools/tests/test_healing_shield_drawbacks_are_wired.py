"""Every loss of mana and every step of a held-back heal goes through the helpers the healing and shield drawbacks need.

The new-code drawbacks' slice 4, 2026-12-18. "Your energy shield protects your mana instead of your health" (D1-5)
takes a cost and a drain from the shield first, through one helper, `UCataclysmRegeneration::LoseMana` (H2, ruled by
the coordinating session). "Healing you receive arrives over 4 seconds instead of at once" (D3-5) pays what it held
back in `UCataclysmRegeneration::PayDelayedHealsStep`, which the character's regeneration timer must call.

The Unreal tests in `Cataclysm.HealingShieldDrawbacks.` run the cost, a worn row's drain and `LoseMana` itself. They
cannot run the Suffering Aura's step, a protected member of the dungeon game mode that needs a running dungeon, or
show that the game's own timer calls the heal step. This reads those call sites from the source, so a caller switched
back to writing mana directly fails here.

Comments are stripped first, so a comment naming a function cannot stand in for a call to it.
"""

import re
from pathlib import Path

SOURCE = Path(__file__).resolve().parents[2] / "game" / "Source" / "Cataclysm"


def _without_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", "", text)


def _body(relative: str, signature: str) -> str:
    """The braces-matched body of the one definition whose text starts with `signature`, comments stripped."""
    text = _without_comments((SOURCE / relative).read_text(encoding="utf-8"))
    starts = [m.start() for m in re.finditer(re.escape(signature), text)]
    assert len(starts) == 1, f"{relative}: {len(starts)} definitions start with {signature!r}"
    opening = text.index("{", starts[0])
    depth = 0
    for index in range(opening, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[opening:index + 1]
    raise AssertionError(f"{relative}: {signature!r} has no closing brace")


def test_the_suffering_aura_takes_its_mana_through_lose_mana():
    body = _body("Dungeon/CataclysmDungeonGameMode.cpp", "void ACataclysmDungeonGameMode::StepSufferingAura(")
    assert "UCataclysmRegeneration::LoseMana(" in body
    assert "GetManaAttribute(), EGameplayModOp::Additive" not in body.replace("\n", " ").replace("\t", "")


def test_a_worn_rows_drain_of_mana_goes_through_lose_mana_for_a_shield_that_protects_mana():
    body = _body("AbilitySystem/CataclysmAbilitySystemComponent.cpp",
                 "void UCataclysmAbilitySystemComponent::ApplyPoolAction(")
    assert "UCataclysmRegeneration::LoseMana(*this, -Amount)" in body
    assert "UCataclysmRegeneration::EnergyShieldProtectsMana(this)" in body


def test_a_mana_cost_is_taken_through_lose_mana():
    body = _body("AbilitySystem/CataclysmGameplayAbility.cpp", "void UCataclysmGameplayAbility::ApplyCost(")
    assert "UCataclysmRegeneration::LoseMana(*AbilitySystem, Charged)" in body


def test_the_regeneration_timer_pays_held_back_heals():
    body = _body("Character/CataclysmCharacterBase.cpp", "void ACataclysmCharacterBase::RegenerationStep(")
    assert "UCataclysmRegeneration::PayDelayedHealsStep(this, UCataclysmRegeneration::StepSeconds)" in body


def test_a_death_drops_held_back_heals():
    body = _body("AbilitySystem/CataclysmAbilitySystemComponent.cpp",
                 "FCataclysmWhatDeathEnded UCataclysmAbilitySystemComponent::ClearWhatDeathEnds(")
    assert "DelayedHeals.Reset()" in body
