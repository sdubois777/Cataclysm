"""Copies of the design workbook and the Saboteur's tree file with the Saboteur rework's slice (a) of 2026-12-02 taken out.

WHY. Several tests hold an earlier script to reproducing the repository's files from the state that script was
written against: `test_war_vows_v5b1_scripts.py` (Scrap Mines' two rows), `test_war_saboteur_rows_scripts.py`
(Tinkerer's), `test_war_saboteur_thin_air_scripts.py` (Thin Air's) and `test_war_gadget_reserves_scripts.py` (the
War machines' reserves of 5). The rework (`tools/reapply_saboteur_rework_workbook.py`) came after them and rewrites
cells they wrote. So those tests compare with a copy that has it taken out -- by the script's own `take_out`, which
refuses a file that does not hold the rework -- and the rework itself is held by
`test_reapply_saboteur_rework_workbook.py`.

THE HEAVY SCRIPT OF 2026-12-16 IS TAKEN OUT FIRST (`before_heavy_no_cooldown.py`): it repriced the two Heavy traps the
rework wrote, Gut Wire and Impaler, so the rework's `take_out` refuses the repository's workbook until it is. The two
are taken out in the reverse of the order they were written.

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
    # AND SLICE (b), 2026-12-03, each row rewritten in its stat, value or scale: Steady Power's drain became a reserve,
    # Overcharge's and Overclock's actions reserve 1 a point and their rows give 10% a Fervour, Rapid Deployment's
    # 1 a point became 0.5, and Hot Deploy reads what the gadgets reserve.
    (rework.STEADY_POWER, "fervour_drain_per_second", ""),
    (rework.OVERCHARGE, "", "gadget_placed"),
    (rework.OVERCHARGE, "attack_damage", ""),
    (rework.OVERCHARGE, "spell_damage", ""),
    (rework.OVERCLOCK, "", "gadget_placed"),
    (rework.OVERCLOCK, "minion_attack_speed", ""),
    (rework.RAPID_DEPLOYMENT, "gadget_empower_cost_less", ""),
    (rework.HOT_DEPLOY, "minion_attack_speed", ""),
}

#: Each enchantment row name the rework changed, old to new: "Gadgets last 30%-60% longer" was replaced, and its row
#: name changed with its sentence.
RENAMED = {rework.OLD_LONGER: rework.NEW_LONGER}


@functools.lru_cache(maxsize=1)
def docs() -> pathlib.Path:
    """A folder holding the workbook and the Saboteur's tree file, the rework taken out. Made once a run."""
    from before_heavy_no_cooldown import workbook as before_heavy
    # FROM A COPY WITH THE "EVERY POINT PAYS" BATCH (2026-12-20) TAKEN OUT, the latest of all: it rewrote Overkill's and
    # Chain Reaction's rows and sentences, which the War trees' data rows wrote.
    from without_the_every_point_pays_batch import docs as without_every_point_pays

    source = without_every_point_pays()
    folder = pathlib.Path(tempfile.mkdtemp(prefix="without_saboteur_rework_"))
    shutil.copyfile(before_heavy(folder, source / "All_Things_Cataclysm.xlsx"), folder / "All_Things_Cataclysm.xlsx")
    shutil.copyfile(source / rework.TREE, folder / rework.TREE)
    rework.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    return folder


def workbook() -> pathlib.Path:
    return docs() / "All_Things_Cataclysm.xlsx"


@functools.lru_cache(maxsize=1)
def every_tree() -> pathlib.Path:
    """A folder holding every class tree file, the Saboteur's with the rework taken out. Made once a run."""
    from without_the_every_point_pays_batch import every_tree as without_every_point_pays

    folder = pathlib.Path(tempfile.mkdtemp(prefix="without_saboteur_rework_trees_"))
    for tree in without_every_point_pays().glob("*_Class_Tree_*.json"):
        shutil.copyfile(tree, folder / tree.name)
    shutil.copyfile(docs() / rework.TREE, folder / rework.TREE)
    return folder


def sentence_now(sentence: str) -> str:
    """`sentence` as the repository holds it: the rework's own sentence where the rework rewrote it, else itself."""
    return next((each.after for each in rework.SENTENCES if each.before == sentence), sentence)
