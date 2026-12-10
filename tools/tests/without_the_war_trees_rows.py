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

import apply_conflagration_burn_count_2026_12_06 as conflagration  # noqa: E402
import apply_none_spared_kill_throws_2026_12_09 as none_spared  # noqa: E402
import apply_war_skill_enchantments_batch1_2026_12_09 as war_batch1  # noqa: E402
import apply_skill_enchantments_batch2_2026_12_09 as batch2  # noqa: E402
import apply_skill_enchantments_batch3_2026_12_09 as batch3  # noqa: E402
import apply_thrown_mine_2026_12_10 as thrown_mine  # noqa: E402
import apply_shield_bash_throw_2026_12_09 as shield_bash  # noqa: E402
import apply_skirmish_split_2026_12_09 as skirmish_split  # noqa: E402
import apply_death_skill_enchantments_slice1_2026_12_05 as death_skill_enchantments  # noqa: E402
import apply_death_skill_enchantments_slice2_2026_12_05 as death_skill_enchantments_slice2  # noqa: E402
import apply_shotgun_enchantments_2026_12_05 as shotgun  # noqa: E402
import apply_siege_bolt_end_burst_2026_12_06 as siege_bolt  # noqa: E402
import apply_skill_enchantments_2026_12_04 as skill_enchantments  # noqa: E402
import apply_war_trees_sentences_2026_11_27 as sentences  # noqa: E402
import reapply_war_class_stats_workbook as class_lines  # noqa: E402
import reapply_war_trees_data_rows_workbook as rows  # noqa: E402
import without_the_saboteur_rework  # noqa: E402

DOCS = REPO_ROOT / "docs"


@functools.lru_cache(maxsize=1)
def docs() -> pathlib.Path:
    """A folder holding the workbook and every class tree file, the War trees' rows taken out. Made once a run."""
    folder = pathlib.Path(tempfile.mkdtemp(prefix="without_war_trees_rows_"))
    shutil.copyfile(DOCS / "All_Things_Cataclysm.xlsx", folder / "All_Things_Cataclysm.xlsx")
    for tree in DOCS.glob("*_Class_Tree_*.json"):
        shutil.copyfile(tree, folder / tree.name)
    # THE SHIELD BASH THROW OF 2026-12-09 FIRST, the latest: it appends after the thrown mine.
    shield_bash.take_out(folder / "All_Things_Cataclysm.xlsx")
    # THEN THE THROWN MINE OF 2026-12-10: it appends after batch 3.
    thrown_mine.take_out(folder / "All_Things_Cataclysm.xlsx")
    # THEN BATCH 3 OF SKILL ENCHANTMENTS OF 2026-12-09: it appends after Skirmish's split.
    batch3.take_out(folder / "All_Things_Cataclysm.xlsx")
    # THEN SKIRMISH'S SPLIT OF 2026-12-09: it appends after batch 2.
    skirmish_split.take_out(folder / "All_Things_Cataclysm.xlsx")
    # THEN BATCH 2 OF SKILL ENCHANTMENTS OF 2026-12-09: it appends after War's batch 1.
    batch2.take_out(folder / "All_Things_Cataclysm.xlsx")
    # THEN WAR'S BATCH 1 OF SKILL ENCHANTMENTS OF 2026-12-09: it appends after None Spared's kill throws.
    war_batch1.take_out(folder / "All_Things_Cataclysm.xlsx")
    # THEN NONE SPARED'S KILL THROWS OF 2026-12-09: it appends after Conflagration's burn count.
    none_spared.take_out(folder / "All_Things_Cataclysm.xlsx")
    # THEN CONFLAGRATION'S BURN COUNT OF 2026-12-06: it appends after Siege Bolt's end burst.
    conflagration.take_out(folder / "All_Things_Cataclysm.xlsx")
    # THEN SIEGE BOLT'S END BURST OF 2026-12-06: it appends after the shotgun three.
    siege_bolt.take_out(folder / "All_Things_Cataclysm.xlsx")
    # THEN THE THREE SHOTGUN ENCHANTMENTS OF 2026-12-05: they append after slice 2's three.
    shotgun.take_out(folder / "All_Things_Cataclysm.xlsx")
    # THEN DEATH'S THREE PULL-TOWARD-THE-CAST-POINT ENCHANTMENTS OF 2026-12-05 (slice 2): they append after slice 1's
    # nine.
    death_skill_enchantments_slice2.take_out(folder / "All_Things_Cataclysm.xlsx")
    # THEN DEATH'S NINE SKILL-SPECIFIC ENCHANTMENTS OF 2026-12-05 (slice 1): they append after the five.
    death_skill_enchantments.take_out(folder / "All_Things_Cataclysm.xlsx")
    # THEN THE FIVE SKILL-SPECIFIC ENCHANTMENTS OF 2026-12-04, the next latest: they append benefits and
    # effect rows after the aura reservation's, so its round trip (`test_apply_aura_reservation.py`) would append its
    # own after theirs. Issue #2882.
    skill_enchantments.take_out(folder / "All_Things_Cataclysm.xlsx")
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
