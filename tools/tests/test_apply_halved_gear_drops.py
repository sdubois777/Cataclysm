"""`tools/apply_halved_gear_drops.py` writes the halved Gear Drops column into the design workbook, and only that.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

WHY THIS EXISTS. Issue #2853: the owner halved the gear drop column on 2026-11-24, and the branch that made the change
was told not to edit `docs/All_Things_Cataclysm.xlsx`, which other branches held. It carries the generated
`game/Data/EnemyDrops.csv` and this script, which makes the workbook agree when it is free. These checks hold the
script's figures to the CSV, the simulation and the design document, and run it on a copy of the workbook -- put back to
the figures before #2853 if the committed one already holds the new ones -- so the real file is never touched.
"""

from __future__ import annotations

import csv
import importlib.util
import pathlib
import sys


REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SCRIPT = REPO_ROOT / "tools" / "apply_halved_gear_drops.py"

for folder in ("sim", "tools"):
    if str(REPO_ROOT / folder) not in sys.path:
        sys.path.insert(0, str(REPO_ROOT / folder))

from cataclysm_sim import loot  # noqa: E402
from generate_datatables import SHORT_DUNGEON_PAY  # noqa: E402


def load():
    spec = importlib.util.spec_from_file_location("apply_halved_gear_drops", SCRIPT)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def committed_csv() -> dict[str, dict[str, str]]:
    with (REPO_ROOT / "game" / "Data" / "EnemyDrops.csv").open(encoding="utf-8", newline="") as handle:
        return {row["EnemyRarity"]: row for row in csv.DictReader(handle)}


def test_the_new_figures_are_half_the_old_and_are_the_csvs_and_the_simulations() -> None:
    script = load()
    table = committed_csv()
    for rarity, (old, new) in script.GEAR_DROPS.items():
        assert new == old / 2, rarity
        # FOUR THIRDS OF THE WORKBOOK'S SINCE 2027-01-01, a Cataclysm boss's apart: `SHORT_DUNGEON_PAY` in the generator.
        paid = round(new * (1.0 if rarity == "Cataclysm Boss" else SHORT_DUNGEON_PAY), 6)
        assert float(table[rarity]["GearDrops"]) == paid, (
            f"game/Data/EnemyDrops.csv gives a {rarity} {table[rarity]['GearDrops']} gear, not the {paid} that follows "
            f"from the {new} the script writes into the workbook")
        assert loot.ENEMY_GEAR_DROPS[rarity] == paid, rarity
    assert set(script.GEAR_DROPS) == set(loot.ENEMY_GEAR_DROPS)


def test_the_repository_holds_the_halved_column() -> None:
    """The committed workbook already holds the halved Gear Drops column and the new note: the check that still fails
    if a later edit changes a cell this script wrote."""
    assert load().check(), "the committed workbook does not hold what apply_halved_gear_drops.py writes"
