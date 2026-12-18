"""The merchant's buy price at each difficulty tier is three times the mean sell value of a drop there, rounded to 50.

WHY THIS EXISTS. Crafting slice 5, the merchant's Buy tab, approved by the owner on 2026-12-17. A stock piece is sold
with its rarity and affixes unknown, and its price is three times what a drop at the stock's tier sells for on
average, rounded to 50 gold. Three times, so buying blind and selling back loses gold on average; the mean, so the
price follows the tier the owner ruled (one above the walk that ended).

THE MEANS ARE `docs/DECISIONS.md`'s, the merchant entry of 2026-12-17: the table whose columns begin
"Difficulty tier | Mean, no magic find", measured with the simulation's drop model. THE PRICES ARE THE GAME'S, the
array `ByTier` in `game/Source/Cataclysm/Items/CataclysmMerchant.cpp`. This holds the two together, so a re-measured
mean that moves a price, or a price edited by hand, fails here.

WHAT IS NOT CHECKED. That the means are right: that is the decisions entry's measurement. The automation test
`Cataclysm.MerchantStock.ThePriceIsThreeTimesTheTiersMeanSellValue` measures the game's own stock at tier 3 beside it.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DECISIONS = REPO_ROOT / "docs" / "DECISIONS.md"
MERCHANT = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Items" / "CataclysmMerchant.cpp"

#: The tiers, 1 to 8.
TIERS = range(1, 9)


def means_from_the_decisions_log() -> dict[int, int]:
    text = DECISIONS.read_text(encoding="utf-8")
    header = "| Difficulty tier | Mean, no magic find |"
    assert text.count(header) == 1, f"docs/DECISIONS.md should hold one table opening {header!r}"
    rows = text[text.index(header):].splitlines()[2:]
    means: dict[int, int] = {}
    for row in rows:
        if not row.startswith("|"):
            break
        cells = [cell.strip() for cell in row.strip("|").split("|")]
        means[int(cells[0])] = int(re.sub(r"[^0-9]", "", cells[1]))
    return means


def prices_in_the_game() -> list[int]:
    text = MERCHANT.read_text(encoding="utf-8")
    found = re.findall(r"constexpr int64 ByTier\[\] = \{([^}]*)\};", text)
    assert len(found) == 1, "CataclysmMerchant.cpp should hold one `constexpr int64 ByTier[] = {...};`"
    return [int(value) for value in found[0].split(",")]


def three_times_rounded_to_fifty(mean: int) -> int:
    return int(3 * mean / 50 + 0.5) * 50


def test_the_decisions_log_holds_a_mean_for_every_tier() -> None:
    assert sorted(means_from_the_decisions_log()) == list(TIERS)


def test_each_price_is_three_times_its_tiers_mean_rounded_to_fifty() -> None:
    means = means_from_the_decisions_log()
    prices = prices_in_the_game()
    assert len(prices) == len(TIERS), f"ByTier should hold eight prices, one a tier; it holds {len(prices)}"
    expected = [three_times_rounded_to_fifty(means[tier]) for tier in TIERS]
    assert prices == expected, f"ByTier is {prices}; three times the decisions log's means, rounded to 50, is {expected}"


def test_the_prices_written_out_are_these() -> None:
    # THE FIGURES THE OWNER WAS SHOWN, so a change to the means is seen as a change to the prices.
    assert prices_in_the_game() == [650, 850, 1050, 1200, 1350, 1500, 1650, 1750]


def test_the_rounding_rounds_to_the_nearer_fifty() -> None:
    assert three_times_rounded_to_fifty(213) == 650  # 639
    assert three_times_rounded_to_fifty(405) == 1200  # 1,215
    assert three_times_rounded_to_fifty(546) == 1650  # 1,638
