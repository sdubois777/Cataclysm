"""Every built skill enchantment says, in the workbook, what its line in `docs/Skill_Enchantments.md` says.

WHY. The pool is the design and the scripts write what the rulings made of it, and the two drift apart when a ruling
rewords a sentence and nobody carries the new words back. Shield Bash's throw (WAR-SHD-H-1) was built on 2026-12-10
saying "stunning each for 1.5 seconds as the bash does" while its pool line still said "for 0.5 seconds"; the pool
line now says what was built. When this check was first run that day, 24 other built rows differed from their pool
lines, listed in `DIFFERENT_FROM_THE_POOL`; they were reported to the coordinating session and are not fixed here,
because which side is right is a ruling for each.

HOW TO MOVE IT. A new script's rows must match their pool lines, or be added to the table with the reason. A pool line
corrected to match must leave the table, because the test asserts the table holds exactly the rows that differ.
"""

from __future__ import annotations

import importlib
import pathlib
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))

from enchantment_scripts_in_order import APPEND_ORDER  # noqa: E402

POOL = REPO_ROOT / "docs" / "Skill_Enchantments.md"

#: Built rows with no line in the pool tables: the three shotgun enchantments were ruled as a family in
#: `docs/DECISIONS.md` (its SHOTGUN- table) rather than drawn from the pool.
NOT_IN_THE_POOL = frozenset({"SHOTGUN-PROJECTILE", "SHOTGUN-TRAP", "SHOTGUN-MINION"})

#: Built rows whose sentence differs from their pool line, as found on 2026-12-10 and reported, not ruled.
DIFFERENT_FROM_THE_POOL = frozenset({
    "DEM-HAM-S-6", "DEM-SPR-P-7", "DEM-SPR-S-7", "DEM-WHP-S-5",
    "DTH-DAG-H-7", "DTH-GAX-H-8", "DTH-GAX-M-6", "DTH-SW-H-2", "DTH-XB-M-2",
    "WAR-2HXB-H-4", "WAR-2HXB-S-3", "WAR-AXE-S-7", "WAR-AXE-U-5", "WAR-DAG-H-7",
    "WAR-GS-H-4", "WAR-GS-M-2", "WAR-GS-P-5", "WAR-HAM-H-2", "WAR-HAM-M-5",
    "WAR-SHD-H-4", "WAR-SHD-U-1", "WAR-SW-P-4", "WAR-WHP-H-3", "WAR-WHP-U-4",
})


def pool_sentences(text: str) -> dict[str, list[str]]:
    """Pool ID to the sentence on each of its lines, read only from tables headed "| ID | Enchantment (player
    sentence) |", so the document's other tables, some of which also start with an ID, are not mistaken for it."""
    found: dict[str, list[str]] = {}
    header = None
    for line in text.splitlines():
        if not line.startswith("|"):
            header = None
            continue
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if header is None:
            header = cells
            continue
        if header[:2] == ["ID", "Enchantment (player sentence)"] and not set(cells[0]) <= set("-:"):
            found.setdefault(cells[0], []).append(cells[1])
    return found


def _built() -> list[tuple[str, str]]:
    return [(each.pool_id, each.sentence)
            for name in APPEND_ORDER for each in importlib.import_module(name).SKILL_ENCHANTMENTS]


def test_the_pool_reader_finds_one_line_per_id():
    pool = pool_sentences(POOL.read_text(encoding="utf-8"))
    assert len(pool) > 1000, len(pool)
    assert not [key for key, lines in pool.items() if len(lines) > 1]


def test_every_built_row_says_what_its_pool_line_says():
    pool = pool_sentences(POOL.read_text(encoding="utf-8"))
    built = _built()
    assert len(built) == len({key for key, _ in built}), "a pool ID is built twice"
    missing = {key for key, _ in built if key not in pool}
    assert missing == NOT_IN_THE_POOL
    differ = {key for key, sentence in built if key in pool and pool[key][0] != sentence}
    assert differ - DIFFERENT_FROM_THE_POOL == set(), [(key, sentence) for key, sentence in built
                                                       if key in differ - DIFFERENT_FROM_THE_POOL]
    assert DIFFERENT_FROM_THE_POOL - differ == set(), "now matching its pool line: take it out of the table"


def test_shield_bash_throws_pool_line_is_the_built_sentence():
    pool = pool_sentences(POOL.read_text(encoding="utf-8"))
    assert pool["WAR-SHD-H-1"] == [dict(_built())["WAR-SHD-H-1"]]
