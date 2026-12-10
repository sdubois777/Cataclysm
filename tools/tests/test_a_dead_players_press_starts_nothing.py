"""A dead player's key starts no skill and places no gadget. Issue #3216.

The skill keys are bound on the player controller, and a death turns off only the character's own input, so a press
reached `TryActivateAbility` after the player died. The controller drops a dead player's presses each frame, beside a
stunned player's, and the gadget press refuses a dead player as the trap press already did. A stun still refuses no
gadget or trap press (ruling S7), and a blow already waiting at the death still lands (the owner's answer to #1549).

These read the source as text. The Unreal tests named below are what show the behaviour.
"""

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "game" / "Source" / "Cataclysm"
CONTROLLER = SOURCE / "Player" / "CataclysmPlayerController.cpp"
ABILITY_SYSTEM = SOURCE / "AbilitySystem" / "CataclysmAbilitySystemComponent.cpp"
SKILL_TEMPLATE = SOURCE / "AbilitySystem" / "CataclysmSkillTemplate.cpp"
TESTS = SOURCE / "Tests"


def _code(path: Path) -> str:
    """The file with every // comment removed, so a name in a comment does not count as code."""
    return "\n".join(line.split("//", 1)[0] for line in path.read_text(encoding="utf-8").splitlines())


def _function(text: str, signature: str) -> str:
    """The body of the function whose definition begins with `signature`, up to the next definition at column 0."""
    start = text.index(signature)
    end = re.search(r"\n\}\n", text[start:])
    assert end is not None, f"no end found for {signature}"
    return text[start : start + end.end()]


def test_the_controller_reads_whether_its_pawn_is_dead() -> None:
    body = _function(_code(CONTROLLER), "void ACataclysmPlayerController::PostProcessInput(")
    assert re.search(r"const bool bDead = UCataclysmSkillEffects::IsDead\(GetPawn\(\)\);", body), (
        "PostProcessInput must ask whether its own pawn is dead, issue #3216"
    )


def test_a_dead_players_presses_are_cleared_as_a_stunned_players_are() -> None:
    body = _function(_code(CONTROLLER), "void ACataclysmPlayerController::PostProcessInput(")
    branch = re.search(r"if \(bStunned \|\| bDead\)\s*\{\s*ASC->ClearAbilityInput\(\);\s*\}\s*else\s*\{\s*"
                       r"ASC->ProcessAbilityInput\(\);", body)
    assert branch is not None, (
        "a dead player's presses must be cleared, not processed, in the branch that clears a stunned player's"
    )


def test_the_gadget_press_refuses_a_dead_player_before_placing() -> None:
    body = _function(_code(ABILITY_SYSTEM), "bool UCataclysmAbilitySystemComponent::PressOfASkillGadgetSlot(")
    refusal = body.find("UCataclysmSkillEffects::IsDead(Player)")
    placing = body.find("ACataclysmMinion::PlaceSkillGadget(")
    moving = body.find("ACataclysmMinion::MoveEveryGadgetOf(")
    assert refusal != -1, "the gadget press must refuse a dead player, issue #3216"
    assert -1 < refusal < placing and refusal < moving, "the refusal must come before the gadget is placed or moved"


def test_the_trap_press_still_refuses_a_dead_player() -> None:
    body = _function(_code(ABILITY_SYSTEM), "bool UCataclysmAbilitySystemComponent::PressOfASkillTrapSlot(")
    refusal = body.find("UCataclysmSkillEffects::IsDead(Player)")
    placing = body.find("ACataclysmMinion::PlaceSkillTrap(")
    assert -1 < refusal < placing, "the trap press has refused a dead player since the traps' first layer"


def test_neither_press_refuses_a_stun() -> None:
    """Ruling S7: placing is free and nothing refuses it, a stun included."""
    code = _code(ABILITY_SYSTEM)
    for signature in (
        "bool UCataclysmAbilitySystemComponent::PressOfASkillGadgetSlot(",
        "bool UCataclysmAbilitySystemComponent::PressOfASkillTrapSlot(",
    ):
        body = _function(code, signature)
        for stun in ("CannotAct(", "IsStunned(", "IsKnockedDown("):
            assert stun not in body, f"{signature} asks {stun}, and ruling S7 says a stun refuses no such press"


def test_a_creatures_waiting_blow_is_still_the_only_one_dropped_at_a_death() -> None:
    """The owner's answer to #1549: a player's blow waiting at the death still lands."""
    body = _function(_code(SKILL_TEMPLATE), "void UCataclysmSkillTemplate::WhenTheSwingConnects(")
    assert "Cast<ACataclysmEnemyCharacter>(Avatar())" in body, (
        "the swing timer drops a waiting blow only for a creature; a player's still lands"
    )


def test_the_three_unreal_tests_are_registered() -> None:
    wanted = {
        "Cataclysm.DeadPlayer.ADeadPlayersSkillPressStartsNothing": "CataclysmDeadPlayerPressTests.cpp",
        "Cataclysm.DeadPlayer.APlayersBlowWaitingAtItsDeathStillLands": "CataclysmDeadPlayerPressTests.cpp",
        "Cataclysm.DeadPlayer.ADeadPlayersGadgetPressPlacesNothing": "CataclysmSkillGadgetTests.cpp",
    }
    for name, file in wanted.items():
        text = (TESTS / file).read_text(encoding="utf-8")
        assert f'"{name}"' in text, f"{name} is not registered in {file}"
