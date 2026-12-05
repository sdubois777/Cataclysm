"""The game's hoard holds the figures `sim/analyse_boss_room_loot.py` measured. Issue #3037, slice S6.

The script measures what the Cataclysm dungeon's floors drop today and sizes the hoard the last arena's boss drops in
their place: `ROWS[tier]["hoard"]` items of the tier's best droppable rarity, `PROPOSED_UPGRADES[tier]` of them guaranteed
upgrades, and `MATERIALS_KILLED` crafting materials. `FCataclysmHoard` in `game/Source/Cataclysm/Items/CataclysmHoard.h`
holds the same figures as literals, the materials split by the creature rarity that would have dropped them. If either
side moves alone the game drops a hoard the script did not measure.

WHAT IT CANNOT CHECK. Anything about a built game; `Cataclysm.Hoard.` checks the drop itself.
"""

from __future__ import annotations

import contextlib
import io
import math
import pathlib
import re
import runpy
import sys

REPO = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "sim"))

from cataclysm_sim import loot  # noqa: E402

HEADER = REPO / "game" / "Source" / "Cataclysm" / "Items" / "CataclysmHoard.h"
SCRIPT = REPO / "sim" / "analyse_boss_room_loot.py"
#: The header's constant for each creature rarity's materials.
MATERIAL_CONSTANTS = {"Common": "CommonMaterials", "Elite": "EliteMaterials", "Legendary": "LegendaryMaterials",
                      "Herald": "HeraldMaterials"}


def _script() -> dict:
    with contextlib.redirect_stdout(io.StringIO()):
        return runpy.run_path(str(SCRIPT))


def _table(name: str) -> list[int]:
    match = re.search(rf"static\s+constexpr\s+int32\s+{name}\s*\[\s*8\s*\]\s*=\s*\{{([^}}]*)\}}\s*;",
                      HEADER.read_text(encoding="utf-8"))
    assert match is not None, f"{HEADER} no longer declares `static constexpr int32 {name}[8] = {{...}};`."
    return [int(value) for value in match.group(1).split(",")]


def _count(name: str) -> int:
    match = re.search(rf"static\s+constexpr\s+int32\s+{name}\s*=\s*([0-9]+)\s*;", HEADER.read_text(encoding="utf-8"))
    assert match is not None, f"{HEADER} no longer declares `static constexpr int32 {name} = <number>;`."
    return int(match.group(1))


def _largest_remainder(shares: dict[str, float], total: int) -> dict[str, int]:
    """Each share rounded down, then the units left over given to the largest remainders, so they add to `total`."""
    out = {key: math.floor(value) for key, value in shares.items()}
    left = total - sum(out.values())
    for key in sorted(shares, key=lambda k: shares[k] - math.floor(shares[k]), reverse=True)[:left]:
        out[key] += 1
    return out


def test_the_hoards_items_and_upgrades_are_the_scripts():
    script = _script()
    tiers = list(script["TIERS"])
    assert tiers == list(range(1, 9)), "The script no longer measures tiers 1 to 8; the header's tables are by tier."
    assert _table("ItemsByTier") == [script["ROWS"][tier]["hoard"] for tier in tiers], (
        "`FCataclysmHoard::ItemsByTier` is not the script's hoard by tier.")
    assert _table("UpgradesByTier") == [script["PROPOSED_UPGRADES"][tier] for tier in tiers], (
        "`FCataclysmHoard::UpgradesByTier` is not the script's `PROPOSED_UPGRADES`.")


def test_the_hoards_materials_are_the_floors_split_by_the_rarity_that_drops_them():
    script = _script()
    killed = script["kills"](script["TODAY"], script["KILL_SHARE"])
    shares = {rarity: count * loot.expected_material_drops(rarity) for rarity, count in killed.items() if count > 0.0}
    assert set(shares) == set(MATERIAL_CONSTANTS), (
        f"The floors' materials now come from {sorted(shares)}; the header splits them by {sorted(MATERIAL_CONSTANTS)}.")
    assert sum(shares.values()) == script["MATERIALS_KILLED"]
    whole = round(script["MATERIALS_KILLED"])
    expected = _largest_remainder(shares, whole)
    held = {rarity: _count(name) for rarity, name in MATERIAL_CONSTANTS.items()}
    assert held == expected, f"The header's materials by rarity are {held}; the script's, split to {whole}, {expected}."
    assert sum(held.values()) == whole


def test_rounding_each_rarity_on_its_own_would_lose_a_material():
    """CONTROL: why the split is by largest remainder. Each rarity rounded alone gives 1,684, not the floors' 1,685."""
    script = _script()
    killed = script["kills"](script["TODAY"], script["KILL_SHARE"])
    shares = {rarity: count * loot.expected_material_drops(rarity) for rarity, count in killed.items() if count > 0.0}
    alone = sum(round(value) for value in shares.values())
    assert alone != round(script["MATERIALS_KILLED"]), (
        "Rounding each rarity alone now adds to the whole; the largest remainder split is no longer what tells them apart.")
