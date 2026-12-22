"""What the owner's Bulwark tree edit of 2026-12-21 rewrote, for tests that read the generated tables.

WHY. Several tests hold an earlier script's rows and sentences against `game/Data/PassiveEffects.csv` and
`PassiveNodes.csv`: the War trees' data rows (`test_war_trees_data_rows_scripts.py`) and the War vows
(`test_war_vows_v1_scripts.py` and its siblings). The edit (`tools/reapply_bulwark_tree_edit_workbook.py` and
`tools/apply_bulwark_tree_edit_2026_12_21.py`) came after them and rewrote some of those rows and sentences. The workbook
and tree file copies those tests read have the edit taken out (`without_the_every_point_pays_batch.docs()` and
`without_the_war_trees_rows.docs()` call its `take_out` first), but the generated tables are not taken back, so a test
reading one holds what the edit left: `replaced` says which of an older script's rows are gone, and `sentence_before`
gives the sentence a test of the tree file's copy reads.

AND A WORKBOOK WITHOUT THE EDIT. The War vows scripts' own checks (`test_war_vows_v1_scripts.py` and
`test_war_vows_v2b_scripts.py`) run their scripts on the workbook, and the scripts refuse a capstone option holding rows
they did not write. Since the edit was written into the real workbook (2026-12-21) they read `workbook()`, a copy with
only this edit and those of the same day that came after it, the Berserker's, the Ravager's, the Singularity's, the
Necromancer's, the Masochist's and the Saboteur's, taken out, made once a run.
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
import apply_bulwark_tree_edit_2026_12_21 as sentences  # noqa: E402
import apply_masochist_tree_edit_2026_12_21 as masochist_tree_edit  # noqa: E402
import apply_necromancer_tree_edit_2026_12_21 as necromancer_tree_edit  # noqa: E402
import apply_ravager_capstones_2026_12_22 as ravager_capstones  # noqa: E402
import apply_ravager_tree_edit_2026_12_21 as ravager_tree_edit  # noqa: E402
import apply_saboteur_tree_edit_2026_12_21 as saboteur_tree_edit  # noqa: E402
import reapply_bulwark_tree_edit_workbook as edit  # noqa: E402
import reapply_maw_tree_workbook as maw_tree  # noqa: E402
import reapply_singularity_tree_workbook as singularity_tree  # noqa: E402

#: Every (node, option) whose rows the edit rewrote; option 0 for a node with no options.
REPLACED = frozenset((node.key, node.option) for node in edit.NODES)

#: Every node the edit rewrote rows on, whatever the option.
REPLACED_NODES = frozenset(node.key for node in edit.NODES)



@functools.lru_cache(maxsize=1)
def workbook() -> pathlib.Path:
    """A copy of the real workbook, with every class tree file beside it, this edit and the seven after it, the
    Berserker's, the Ravager's, the four nodes the Singularity's tree rewrote, the Necromancer's, the Masochist's, the
    Saboteur's and the Ravager's six new capstone options, taken out. Made once a run."""
    docs = REPO_ROOT / "docs"
    folder = pathlib.Path(tempfile.mkdtemp(prefix="without_bulwark_tree_edit_"))
    shutil.copyfile(docs / "All_Things_Cataclysm.xlsx", folder / "All_Things_Cataclysm.xlsx")
    for tree in docs.glob("*_Class_Tree_*.json"):
        shutil.copyfile(tree, folder / tree.name)
    maw_tree.take_out(folder / "All_Things_Cataclysm.xlsx")
    ravager_capstones.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    saboteur_tree_edit.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    masochist_tree_edit.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    necromancer_tree_edit.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    singularity_tree.take_out(folder / "All_Things_Cataclysm.xlsx")
    ravager_tree_edit.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    berserker_tree_edit.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    sentences.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    return folder / "All_Things_Cataclysm.xlsx"


_COMPARED = ("stat", "kind", "value", "cond", "cond_value", "scale", "step", "min_points", "cap", "action", "event")


def _fields(row) -> tuple:
    def plain(name: str):
        value = getattr(row, name, None)
        if value is None and name == "event":
            value = getattr(row, "action_event", None)
        if name in ("value", "cond_value", "step", "min_points", "cap"):
            return float(value or 0)
        return value or ""
    return tuple(plain(name) for name in _COMPARED)


def rows_now(node: str, option: int = 0) -> tuple:
    """The rows the edit writes on `node` (and `option`)."""
    (found,) = [each.rows for each in edit.NODES if (each.key, each.option) == (node, option)]
    return found


def replaced(node: str, option: int, row) -> bool:
    """Whether an older script's `row` on `node` (and `option`) is gone from the generated table: true when the edit
    rewrote that node's rows and its own rows do not include it."""
    if (node, option) not in REPLACED:
        return False
    return _fields(row) not in {_fields(mine) for mine in rows_now(node, option)}


def sentence_now(sentence: str) -> str:
    """`sentence` as the repository's tree file holds it: the edit's own where the edit rewrote it, else itself."""
    for before, after in sentences.SENTENCES:
        if before == f'"description": "{sentence}"':
            return after[len('"description": "'):-1]
    return sentence
