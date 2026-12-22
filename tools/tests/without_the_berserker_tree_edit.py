"""What the owner's Berserker tree edit of 2026-12-21 rewrote, for tests that read the generated tables.

WHY. The same reason as `without_the_bulwark_tree_edit.py`, whose shape this has: tests hold an earlier script's rows and
sentences against `game/Data/PassiveEffects.csv` and `PassiveNodes.csv`, and the edit
(`tools/reapply_berserker_tree_edit_workbook.py` and `tools/apply_berserker_tree_edit_2026_12_21.py`) came after them and
rewrote some of those rows and sentences. The workbook and tree file copies those tests read have the edit taken out,
before the Bulwark's, by `without_the_every_point_pays_batch.docs()`, `without_the_war_trees_rows.docs()` and
`without_the_bulwark_tree_edit.workbook()`. The generated tables are not taken back, so a test reading one holds what the
edit left: `replaced` says which of an older script's rows are gone, and `sentence_now` which sentence stands in the
place of one.
"""

from __future__ import annotations

import pathlib
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_berserker_tree_edit_2026_12_21 as sentences  # noqa: E402
import reapply_berserker_tree_edit_workbook as edit  # noqa: E402
from without_the_bulwark_tree_edit import _fields  # noqa: E402

#: Every (node, option) whose rows the edit rewrote; option 0 for a node with no options.
REPLACED = frozenset((node.key, node.option) for node in edit.NODES)

#: Every node the edit rewrote rows on, whatever the option.
REPLACED_NODES = frozenset(node.key for node in edit.NODES)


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
