"""Copies of the design workbook and the class tree files with the War trees' rows of 2026-11-27 taken out.

WHY. Several tests hold an earlier script to reproducing the repository's files from the state that script was
written against (`test_apply_aura_reservation.py`, and the tests that use `without_the_aura_reservation.py`). The War
trees' data rows (`tools/reapply_war_trees_data_rows_workbook.py`) and their two ruled sentences
(`tools/apply_war_trees_sentences_2026_11_27.py`) came after them and append rows after theirs. So those tests compare
with copies that have them taken out -- by each script's own `take_out`, which refuses a file that does not hold what
the script wrote -- and the two scripts themselves are held by `test_war_trees_data_rows_scripts.py`.
"""

from __future__ import annotations

import functools
import pathlib
import shutil
import sys
import tempfile

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_berserker_tree_edit_2026_12_21 as berserker_tree_edit  # noqa: E402
import apply_bulwark_tree_edit_2026_12_21 as bulwark_tree_edit  # noqa: E402
import apply_heavy_cooldown_rows_to_attack_speed_2026_12_16 as heavy_rows  # noqa: E402
import apply_heavy_no_cooldown_2026_12_16 as no_cooldown  # noqa: E402
import apply_masochist_tree_edit_2026_12_21 as masochist_tree_edit  # noqa: E402
import apply_necromancer_tree_edit_2026_12_21 as necromancer_tree_edit  # noqa: E402
import apply_ravager_capstones_2026_12_22 as ravager_capstones  # noqa: E402
import apply_ravager_tree_edit_2026_12_21 as ravager_tree_edit  # noqa: E402
import apply_ritualist_tree_edit_2026_12_20 as ritualist_tree_edit  # noqa: E402
import apply_saboteur_tree_edit_2026_12_21 as saboteur_tree_edit  # noqa: E402
import apply_war_trees_sentences_2026_11_27 as sentences  # noqa: E402
import reapply_maw_tree_workbook as maw_tree  # noqa: E402
import reapply_singularity_tree_workbook as singularity_tree  # noqa: E402
import reapply_war_class_stats_workbook as class_lines  # noqa: E402
import reapply_war_trees_data_rows_workbook as rows  # noqa: E402
import without_the_every_point_pays_batch  # noqa: E402
import without_the_saboteur_rework  # noqa: E402
from enchantment_scripts_in_order import take_out_after  # noqa: E402

DOCS = REPO_ROOT / "docs"


@functools.lru_cache(maxsize=1)
def docs() -> pathlib.Path:
    """A folder holding the workbook and every class tree file, the War trees' rows taken out. Made once a run."""
    folder = pathlib.Path(tempfile.mkdtemp(prefix="without_war_trees_rows_"))
    shutil.copyfile(DOCS / "All_Things_Cataclysm.xlsx", folder / "All_Things_Cataclysm.xlsx")
    for tree in DOCS.glob("*_Class_Tree_*.json"):
        shutil.copyfile(tree, folder / tree.name)
    # THE MAW'S TREE OF 2026-12-22 BEFORE ALL OF THEM: a second row on Reaper's Edge, and the class's stats at the end.
    maw_tree.take_out(folder / "All_Things_Cataclysm.xlsx")
    # THE RAVAGER'S SIX NEW CAPSTONE OPTIONS OF 2026-12-22 NEXT: they rewrote rows and sentences the
    # Demonic tree rework and the Ravager tree edit wrote.
    ravager_capstones.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    # THE OWNER'S SABOTEUR TREE EDIT OF 2026-12-21 NEXT: it rewrote rows and sentences the War trees'
    # scripts and the Saboteur rework wrote, and those of eight Ritualist nodes.
    saboteur_tree_edit.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    # THE OWNER'S MASOCHIST TREE EDIT OF THE SAME DAY NEXT: it rewrote rows and sentences the Demonic
    # tree rework and the "every point pays" batch wrote, and one sentence of the Ritualist's.
    masochist_tree_edit.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    # THE OWNER'S NECROMANCER TREE EDIT OF THE SAME DAY NEXT: it rewrote rows and sentences the Death trees' scripts
    # wrote, and declared a tag.
    necromancer_tree_edit.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    # THE SINGULARITY'S TREE OF THE SAME DAY NEXT: it rewrote the rows of four nodes of other classes, so that each reaches
    # every class's Fervour decay.
    singularity_tree.take_out(folder / "All_Things_Cataclysm.xlsx")
    # THE OWNER'S RAVAGER TREE EDIT OF THE SAME DAY NEXT: it rewrote rows and sentences the Demonic tree rework wrote, one
    # sentence of the Bulwark's and three of the Shadow's.
    ravager_tree_edit.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    # THE OWNER'S BERSERKER TREE EDIT OF THE SAME DAY NEXT, and the Bulwark's after it: they rewrote rows and sentences the
    # War trees' rows and vows scripts wrote (`tools/apply_berserker_tree_edit_2026_12_21.py` and
    # `tools/apply_bulwark_tree_edit_2026_12_21.py` say how their rows are handled).
    berserker_tree_edit.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    bulwark_tree_edit.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    # THE "EVERY POINT PAYS" BATCH OF 2026-12-20 NEXT, merged after the Ritualist edit: it rewrote
    # the Masochist's and Berserker's ladders, which the Demonic tree rework and the War data rows wrote, and their
    # sentences.
    without_the_every_point_pays_batch.batch.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    # THE OWNER'S RITUALIST TREE EDIT OF 2026-12-20 NEXT: it renames and rewords Ritualist nodes the Demonic tree rework
    # wrote (`tools/apply_ritualist_tree_edit_2026_12_20.py` says how its rows are handled).
    ritualist_tree_edit.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    # THE HEAVY NO-COOLDOWN SCRIPT OF 2026-12-16 NEXT, the latest before it: it repriced Gut Wire and Impaler, which the
    # Saboteur rework wrote, and rewrote the Berserker tree's keystone sentence, so the rework's `take_out` below
    # refuses the workbook until it is out.
    no_cooldown.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    # THE HEAVY COOLDOWN ROWS OF 2026-12-16 NEXT, the latest script before it: they rewrote Wind Up's passive
    # row and its sentence in the Ravager's tree file, which the Demonic tree rework wrote and its tests compare with
    # (`test_apply_demonic_tree_rework_2026_11_24.py`, `test_reapply_demonic_tree_rework_workbook.py`). They also
    # reworded four generic enchantments and inserted one effect row among the rows no script wrote, which no earlier
    # script's check reads; they are taken out with the rest. Row 746 stays, as the batch 1 script now writes it.
    heavy_rows.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    # EVERY SKILL ENCHANTMENT SCRIPT NEXT, the latest first, from the one list in `enchantment_scripts_in_order.py`:
    # they append benefits and effect rows after the aura reservation's, so its round trip
    # (`test_apply_aura_reservation.py`) would append its own after theirs. Issue #2882.
    take_out_after(None, folder / "All_Things_Cataclysm.xlsx")
    # AND THE SABOTEUR REWORK NEXT, the latest out first: its slice (b) (2026-12-03) rewrote Reinforced Housing's sentence,
    # which the War trees' sentence script wrote, so that script's `take_out` finds its sentence only once the rework's
    # is taken back.
    without_the_saboteur_rework.rework.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    rows.take_out(folder / "All_Things_Cataclysm.xlsx")
    # AND THE THREE WAR CLASS LINES (issue #932, 2026-11-27), which came after every earlier script's class lines.
    class_lines.take_out(folder / "All_Things_Cataclysm.xlsx")
    sentences.take_out(folder)
    return folder


def workbook() -> pathlib.Path:
    return docs() / "All_Things_Cataclysm.xlsx"
