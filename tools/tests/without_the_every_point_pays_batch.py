"""Copies of the design workbook and the class tree files with the "every point pays" batch of 2026-12-20 taken out.

WHY. Several tests hold an earlier script to reproducing the repository's files from the state that script was written
against: the Necromancer's (`test_death_finish_b_scripts.py`, `test_death_remains_rows.py`,
`test_reapply_death_finish_c_workbook.py`), the Masochist's (`test_reapply_demonic_tree_rework_workbook.py`) and the
Berserker's (`test_war_data_rows_scripts.py`, `test_war_riposte_discharge_tide_scripts.py`). The batch
(`tools/reapply_every_point_pays_workbook.py`) came after them and turns each of their "for every N points" ladders into
one per-point row, and its sentence with it. So those tests compare with a copy that has it taken out -- by the script's
own `take_out`, which refuses a file that does not hold the whole batch -- and the batch itself is held by
`test_reapply_every_point_pays_workbook.py`.

THE PATTERN OF `without_the_saboteur_rework.py`, and THE LATEST CHANGE OF ALL: the other copies of this kind
(`without_the_war_trees_rows.py`, `without_the_saboteur_rework.py`, `without_the_aura_reservation.py`) start from this
one, since their own `take_out`s expect the state before the batch.

THE GENERATED TABLES ARE NOT TAKEN BACK: they are generated from the repository's workbook, so a test reading one of them
holds what the batch left. `REPLACED` names the nodes whose rows the batch rewrote, so such a test can hold that the old
rows are gone rather than skip them.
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
import apply_masochist_tree_edit_2026_12_21 as masochist_tree_edit  # noqa: E402
import apply_necromancer_tree_edit_2026_12_21 as necromancer_tree_edit  # noqa: E402
import apply_ravager_capstones_2026_12_22 as ravager_capstones  # noqa: E402
import apply_ravager_tree_edit_2026_12_21 as ravager_tree_edit  # noqa: E402
import apply_saboteur_tree_edit_2026_12_21 as saboteur_tree_edit  # noqa: E402
import reapply_every_point_pays_workbook as batch  # noqa: E402
import reapply_maw_tree_workbook as maw_tree  # noqa: E402
import reapply_singularity_tree_workbook as singularity_tree  # noqa: E402

DOCS = REPO_ROOT / "docs"

#: Every node whose rows the batch rewrote.
REPLACED = frozenset(node.key for node in batch.NODES)


@functools.lru_cache(maxsize=1)
def docs() -> pathlib.Path:
    """A folder holding the workbook and every class tree file, the batch taken out. Made once a run."""
    folder = pathlib.Path(tempfile.mkdtemp(prefix="without_every_point_pays_"))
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
    # War trees' rows and vows scripts wrote, and every copy of this kind starts from this one.
    berserker_tree_edit.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    bulwark_tree_edit.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    batch.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    return folder


def workbook() -> pathlib.Path:
    return docs() / "All_Things_Cataclysm.xlsx"


def every_tree() -> pathlib.Path:
    """The folder of class tree files, the batch's sentences put back."""
    return docs()


def sentence_now(sentence: str) -> str:
    """`sentence` as the repository holds it: the batch's own sentence where the batch rewrote it, else itself."""
    return next((each.after for each in batch.SENTENCES if each.before == sentence), sentence)


_COMPARED = ("stat", "kind", "value", "tags", "cond", "cond_value", "scale", "step", "min_points", "cap")


def _fields(row) -> tuple:
    def plain(name: str):
        value = getattr(row, name, None)
        if name in ("value", "cond_value", "step", "min_points", "cap"):
            return float(value or 0)
        return value or ""
    return tuple(plain(name) for name in _COMPARED)


def batch_still_writes(node: str, row) -> bool:
    """Whether the batch's own rows for `node` include `row`, an older script's row of any row type, compared on the
    columns every row type has: true for a row the batch kept as it was (Crimson Tide's 5-point instant leech), false
    for a ladder step it replaced. Only for a node in `REPLACED`."""
    (ours,) = [each for each in batch.NODES if each.key == node]
    return _fields(row) in {_fields(mine) for mine in ours.rows}


def sentence_before(node: str) -> str:
    """The sentence the batch replaced on `node`, for a test that reads the generated node table (which is not taken
    back) and holds an older script to its own slice's words. Only for a node in `REPLACED`."""
    (found,) = [each.before for each in batch.SENTENCES if each.node == node]
    return found
