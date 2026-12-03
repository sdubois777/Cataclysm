"""Copies of the design workbook and the Saboteur's tree file with the Saboteur rework's slice (a) of 2026-12-02 taken out.

WHY. Several tests hold an earlier script to reproducing the repository's files from the state that script was
written against: `test_war_vows_v5b1_scripts.py` (Scrap Mines' two rows), `test_war_saboteur_rows_scripts.py`
(Tinkerer's), `test_war_saboteur_thin_air_scripts.py` (Thin Air's) and `test_war_gadget_reserves_scripts.py` (the
War machines' reserves of 5). The rework (`tools/reapply_saboteur_rework_workbook.py`) came after them and rewrites
cells they wrote. So those tests compare with a copy that has it taken out -- by the script's own `take_out`, which
refuses a file that does not hold the rework -- and the rework itself is held by
`test_reapply_saboteur_rework_workbook.py`.

THE GENERATED TABLES ARE NOT TAKEN BACK: they are generated from the repository's workbook, so a test reading one of
them holds what the rework left. `REPLACED` names the passive rows the rework took out or rewrote, so such a test can
hold that each is gone rather than skip it.
"""

from __future__ import annotations

import functools
import pathlib
import shutil
import sys
import tempfile

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import reapply_saboteur_rework_workbook as rework  # noqa: E402

DOCS = REPO_ROOT / "docs"

#: (node, stat, action event) of each passive row the rework took out or rewrote to another stat. Tinkerer's
#: `minion_duration` became `minion_health`; Thin Air's two stats became evasion and the 10 metres; Scrap Mines lost
#: its `gadget_expired` row.
REPLACED = {
    (rework.TINKERER, "minion_duration", ""),
    (rework.THIN_AIR, "cannot_be_targeted_while_moving", ""),
    (rework.THIN_AIR, "cannot_be_targeted_broken_seconds", ""),
    (rework.OATH, "", "gadget_expired"),
}

#: Each enchantment row name the rework changed, old to new: "Gadgets last 30%-60% longer" was replaced, and its row
#: name changed with its sentence.
RENAMED = {rework.OLD_LONGER: rework.NEW_LONGER}


@functools.lru_cache(maxsize=1)
def docs() -> pathlib.Path:
    """A folder holding the workbook and the Saboteur's tree file, the rework taken out. Made once a run."""
    folder = pathlib.Path(tempfile.mkdtemp(prefix="without_saboteur_rework_"))
    shutil.copyfile(DOCS / "All_Things_Cataclysm.xlsx", folder / "All_Things_Cataclysm.xlsx")
    shutil.copyfile(DOCS / rework.TREE, folder / rework.TREE)
    rework.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    return folder


def workbook() -> pathlib.Path:
    return docs() / "All_Things_Cataclysm.xlsx"
