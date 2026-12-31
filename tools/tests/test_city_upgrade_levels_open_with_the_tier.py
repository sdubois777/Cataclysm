"""Level 2 of a city upgrade can be bought from open tier 2 and level 3 from tier 3.

THE OWNER, 2026-12-30: "On a fresh start such as ssf, the game is pretty difficult. ... However, if I play on a
character with my gold and full empire tree... it's way too easy." What the player owns opens with each tier: the
empire tree's circles, the gold of earlier runs, and these levels. `docs/DECISIONS.md`, 2026-12-30.

WHY FROM PYTHON. Continuous integration compiles no C++, so `Cataclysm.CityUpgradeRaise.` and
`Cataclysm.CityUpgradeRaiseScreen.` never run on a pull request. These read where the rule sits: ONE question, asked by
the run of the one helper that says which tier is open, and nothing that finishes or reads a level asks it.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source"
EMPIRE = SOURCE / "CataclysmEmpire" / "Empire"


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def body(text: str, signature: str) -> str:
    start = text.find(signature)
    assert start != -1, f"no {signature!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[opening:index + 1]
    raise AssertionError(f"{signature!r} never closes")


def squeezed(text: str) -> str:
    return re.sub(r"\s+", " ", text)


def test_a_level_opens_in_the_tier_of_its_own_number() -> None:
    rules = code(EMPIRE / "CataclysmCityUpgrade.cpp")
    assert "return FMath::Clamp(Level, 1, HighestTier);" in body(
        rules, "int32 UCataclysmCityUpgradeRules::OpenTierForLevel(int32 Level)")
    assert re.search(r"static constexpr int32 HighestTier = 3;", code(EMPIRE / "CataclysmCityUpgrade.h"))
    # THE WORDS THE CITY SCREEN SAYS WHERE THE PRICE STOOD.
    says = body(rules, "FString UCataclysmCityUpgradeRules::LevelOpensText(int32 Level)")
    assert 'TEXT("Level %d opens in tier %d."), Shown, OpenTierForLevel(Shown)' in says
    assert 'return TEXT("That level opens in a higher tier.");' in body(
        rules, "FString UCataclysmCityUpgradeRules::ResultText(")


def test_the_run_refuses_a_raise_to_a_level_its_tier_has_not_opened_and_nothing_else_asks() -> None:
    run = code(EMPIRE / "CataclysmEmpireRun.cpp")
    would = squeezed(body(run, "ECataclysmCityUpgradeResult UCataclysmEmpireRun::WouldRaiseCityUpgrade("))
    asked = ("if (OpenTier() < UCataclysmCityUpgradeRules::OpenTierForLevel(Raised.Tier)) "
             "{ return ECataclysmCityUpgradeResult::LevelNotOpenYet; }")
    assert would.count(asked) == 1, would
    # AFTER "ONE TIER AT A TIME", so the level asked about is the next one, and BEFORE THE GOLD AND THE BUILD UNDER WAY,
    # which waiting or earning would change.
    assert (would.index("Raised.Tier != Held->Tier + 1") < would.index(asked)
            < would.index("!City->Building.IsEmpty()") < would.index("GoldHeld < GoldCost"))
    # THE RAISE ITSELF ASKS THE SAME QUESTION, so the screen and the purchase cannot drift apart.
    raise_body = body(run, "ECataclysmCityUpgradeResult UCataclysmEmpireRun::RaiseCityUpgrade(")
    assert "WouldRaiseCityUpgrade(CityId, Raised, GoldCost, GoldHeld)" in raise_body
    # A PURCHASE IS LEVEL 1, OPEN IN EVERY RUN, and A LEVEL HELD OR BEING BUILT KEEPS WORKING: nothing else in the run
    # asks which tier is open for a level.
    assert run.count("OpenTierForLevel") == 1
    assert "LevelNotOpenYet" not in body(run, "ECataclysmCityUpgradeResult UCataclysmEmpireRun::WouldBuyCityUpgrade(")
    # THE ONE HELPER: the run's own `OpenTier`, which answers 4 for a run saved before 2026-12-30.
    helper = body(run, "int32 UCataclysmEmpireRun::OpenTierFor(int32 InDifficultyTier, bool bInOpensWithTheTier)")
    assert "bInOpensWithTheTier ? FMath::Clamp(InDifficultyTier, 1, EverythingOpenTier) : EverythingOpenTier" in helper


def test_the_city_screen_says_which_tier_opens_the_level_where_the_price_stood() -> None:
    layout = code(SOURCE / "Cataclysm" / "Interface" / "CataclysmCityScreenLayout.cpp")
    add = squeezed(body(layout, "void UCataclysmCityScreenLayout::AddTheRaise("))
    assert "Offer.bRaiseLevelNotOpenYet = Result == ECataclysmCityUpgradeResult::LevelNotOpenYet;" in add
    assert ("Offer.RaiseRefusal = Offer.bRaiseLevelNotOpenYet ? "
            "UCataclysmCityUpgradeRules::LevelOpensText(Offer.RaiseTier)") in add
    assert ("Offer.RaiseRushRefusal = Rush == ECataclysmCityUpgradeResult::LevelNotOpenYet ? "
            "UCataclysmCityUpgradeRules::LevelOpensText(Offer.RaiseTier)") in add
    # THE PRICE STAYS: it is still read at the level's own row, whatever the tier says.
    assert "Offer.RaisePrice = UCataclysmCityUpgradePurchase::PriceIn(" in add
    button = squeezed(body(layout, "FString UCataclysmCityScreenLayout::RaiseButtonTextFor("))
    assert "if (Offer.bRaiseShortOfGold || Offer.bRaiseLevelNotOpenYet)" in button
    assert 'return FString::Printf(TEXT("%s -- %s"), *What, *Offer.RaiseRefusal);' in button
