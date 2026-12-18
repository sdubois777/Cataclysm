"""Every earning of gold asks the character's `gold_gain`, and no refund does.

"You gain no gold", drawbacks slice 2 (D1-8), 2026-12-18. An earning goes through
`UCataclysmGameInstance::EarnGoldFor`, which pays what `ACataclysmPlayerState::GoldAfterGain` keeps; a pile goes
through `AddPickedUpGoldFor`, which asks `GoldAfterGain` itself before the debt. A refund gives back gold already paid
and goes through `AddGoldFor`, unreduced.

The Unreal tests in `Cataclysm.GoldGain.` run the pile, the sale, the clear's pay and `EarnGoldFor`; they cannot run
the day's hook, whose world context is the game instance (see that file's header). This reads the hook, and every other
caller, from the source, so a caller switched back to `AddGoldFor` fails here.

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


def _day_hook() -> str:
    """The lambda the run calls each day, inside `WireTheRunToTheBalance`."""
    wiring = _body("Player/CataclysmGameInstance.cpp", "void UCataclysmGameInstance::WireTheRunToTheBalance(")
    start = wiring.index("OnDayPassed")
    return wiring[start:]


EARNINGS = {
    "the day's income": _day_hook,
    "a merchant sale": lambda: _body(
        "Items/CataclysmMerchant.cpp", "bool UCataclysmMerchant::Sell("),
    "a clear's pay": lambda: _body(
        "Dungeon/CataclysmDungeonGameMode.cpp", "void ACataclysmDungeonGameMode::PayTheTreesClearGold("),
}

REFUNDS = {
    "the merchant's undo": ("Items/CataclysmMerchant.cpp", "bool UCataclysmMerchant::PayAndCarry("),
    "the forge's": ("Player/CataclysmForgeCraft.cpp", "void GiveTheGoldBack("),
}


def test_every_earning_goes_through_earn_gold_for_and_never_add_gold_for():
    found = {name: read() for name, read in EARNINGS.items()}
    print("EARNINGS:", {name: ("EarnGoldFor(" in body, "AddGoldFor(" in body) for name, body in found.items()})
    for name, body in found.items():
        assert "EarnGoldFor(" in body, f"{name} does not call EarnGoldFor"
        assert "AddGoldFor(" not in body, f"{name} still calls AddGoldFor, which ignores gold_gain"


def test_a_pile_asks_gold_gain_before_the_debt():
    body = _body("Player/CataclysmGameInstance.cpp", "bool UCataclysmGameInstance::AddPickedUpGoldFor(")
    asked = body.find("GoldAfterGain(")
    repaid = body.find("OutRepaid = FMath::Min(")
    print("PILE: GoldAfterGain at", asked, "the debt at", repaid)
    assert asked != -1, "AddPickedUpGoldFor does not ask GoldAfterGain"
    assert asked < repaid, "the debt is repaid before gold_gain is asked"


def test_earn_gold_for_asks_gold_after_gain_and_pays_through_add_gold_for():
    body = _body("Player/CataclysmGameInstance.cpp", "bool UCataclysmGameInstance::EarnGoldFor(")
    assert "GoldAfterGain(" in body
    assert "AddGoldFor(" in body


def test_every_refund_goes_through_add_gold_for_and_never_earn_gold_for():
    found = {name: _body(*where) for name, where in REFUNDS.items()}
    print("REFUNDS:", {name: ("AddGoldFor(" in body, "EarnGoldFor(" in body) for name, body in found.items()})
    for name, body in found.items():
        assert "AddGoldFor(" in body, f"{name} does not call AddGoldFor"
        assert "EarnGoldFor(" not in body, f"{name} calls EarnGoldFor, so gold_gain would cut a refund"


def test_gold_gain_is_a_stat_with_no_attribute():
    stats = _without_comments((SOURCE / "Character" / "CataclysmPlayerClassStats.cpp").read_text(encoding="utf-8"))
    state = _without_comments((SOURCE / "Player" / "CataclysmPlayerState.cpp").read_text(encoding="utf-8"))
    assert 'TEXT("gold_gain")' in stats
    assert 'ACataclysmPlayerState::GoldGainStat = TEXT("gold_gain")' in state
