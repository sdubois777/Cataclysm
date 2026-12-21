"""`tools/reapply_death_finish_c_workbook.py`, the Necromancer's detonation rows (the finishing of the Death Cataclysm,
slice C, 2026-11-26), checked on the committed workbook and on copies of it.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

The committed workbook holds the rows; a copy with them taken out gets back exactly the committed sheet; a second run
writes nothing; `--check` writes nothing; a row somebody changed is refused; and every node it names is a Necromancer
node, a capstone row naming the option the tree gives that name.
"""

from __future__ import annotations

import csv
import pathlib
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import reapply_death_finish_c_workbook as reapply  # noqa: E402
import without_the_every_point_pays_batch  # noqa: E402

# THE WORKBOOK WITH THE "EVERY POINT PAYS" BATCH (2026-12-20) TAKEN OUT, which rewrote Lingering Rot's rows;
# `without_the_every_point_pays_batch.py` says why.
WORKBOOK = without_the_every_point_pays_batch.workbook()
NODES_CSV = REPO_ROOT / "game" / "Data" / "PassiveNodes.csv"
SHEET = reapply.EFFECTS_SHEET


def test_the_committed_workbook_holds_every_detonation_row():
    plan = reapply.base.plan_effects(openpyxl.load_workbook(WORKBOOK)[SHEET], reapply.NODES)
    assert plan.changed == 0, ("docs/All_Things_Cataclysm.xlsx does not hold the detonation rows; run "
                               "python tools/reapply_death_finish_c_workbook.py\n" + "\n".join(plan.report))


def test_every_node_is_a_necromancer_node_and_each_option_is_the_one_named():
    with NODES_CSV.open(encoding="utf-8", newline="") as handle:
        nodes = {row["Name"]: row for row in csv.DictReader(handle)}
    for node in reapply.NODES:
        assert node.key.startswith("Necromancer_"), node.key
        assert node.key in nodes, node.key
        if node.option:
            assert nodes[node.key][f"Option{node.option}Name"] == node.label, node.key
        else:
            assert nodes[node.key]["NodeName"] == node.label, node.key


def test_every_charnel_node_holds_a_row_now():
    """THE CHARNEL LIMB IS WHOLE: every `Necromancer_*_ch_*` node has a row, in this script or the Death trees' own.
    THE CONTROL is that the limb has the thirteen nodes the tree draws."""
    with NODES_CSV.open(encoding="utf-8", newline="") as handle:
        charnel = [row["Name"] for row in csv.DictReader(handle)
                   if row["Name"].startswith("Necromancer_") and "_ch_" in row["Name"]]
    assert len(charnel) == 13
    effects_csv = REPO_ROOT / "game" / "Data" / "PassiveEffects.csv"
    with effects_csv.open(encoding="utf-8", newline="") as handle:
        with_rows = {row["Node"] for row in csv.DictReader(handle)}
    assert [name for name in charnel if name not in with_rows] == []
