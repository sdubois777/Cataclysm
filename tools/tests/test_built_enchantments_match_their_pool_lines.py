"""Every built skill enchantment says, in the workbook, what its line in `docs/Skill_Enchantments.md` says.

WHY. The pool is the design and the scripts write what the rulings made of it, and the two drift apart when a ruling
rewords a sentence and nobody carries the new words back. Shield Bash's throw (WAR-SHD-H-1) was built on 2026-12-10
saying "stunning each for 1.5 seconds as the bash does" while its pool line still said "for 0.5 seconds"; the pool
line now says what was built. When this check was first run that day, 24 other built rows differed from their pool
lines. Each was reported to the coordinating session, and the same day each pool line was given its built sentence,
citing the `docs/DECISIONS.md` entry that set it (the last, Siege Bolt's end burst, by a ruling of 2026-12-10), so
`DIFFERENT_FROM_THE_POOL` is empty. It stays, with its exact-equality assert, so any new difference fails here.

HOW TO MOVE IT. A new script's rows must match their pool lines, or be added to the table with the reason. A pool line
corrected to match must leave the table, because the test asserts the table holds exactly the rows that differ.

THE STATUS CELLS TOO, since 2026-12-11. The sentence check above never read the Status column, so a stale cell passed:
Conflagration's (DEM-ALL-A-1) said PARTIAL for five days after its row was written, four written rows said nothing of
it, and three cells said BUILT where only the code was, with no workbook row. The coordinating session ruled the words
that day, and the document's "Status words" defines them: BUILT means a script in `APPEND_ORDER` writes the row, and
CODE BUILT means the game has the stat and the workbook row waits. NOT BUILT is a batch's note and claims nothing. Only
the word is checked; a cell's date and the stats it names are not compared with the script.
"""

from __future__ import annotations

import importlib
import pathlib
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))

import re  # noqa: E402

from enchantment_scripts_in_order import APPEND_ORDER  # noqa: E402

POOL = REPO_ROOT / "docs" / "Skill_Enchantments.md"

#: Built rows with no line in the pool tables: the three shotgun enchantments were ruled as a family in
#: `docs/DECISIONS.md` (its SHOTGUN- table) rather than drawn from the pool.
NOT_IN_THE_POOL = frozenset({"SHOTGUN-PROJECTILE", "SHOTGUN-TRAP", "SHOTGUN-MINION"})

#: Built rows whose sentence differs from their pool line, each with a reason in a comment. Empty since 2026-12-10.
DIFFERENT_FROM_THE_POOL: frozenset[str] = frozenset()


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


#: BUILT as a claim that the row is written: the word, but not the second word of "CODE BUILT" or "NOT BUILT". What
#: follows it is not read: 64 cells written before 2026-12-11 say "BUILT in batch 2 of skill enchantments", "BUILT in
#: Death's slice 1 (#2971, ...)" or "BUILT in War's batch 1", and the rest "BUILT <date> as `<stat>`".
WRITTEN = re.compile(r"(?<!CODE )(?<!NOT )\bBUILT\b")
#: "CODE BUILT <date>": the game has the stat and the workbook row waits.
CODE_ONLY = re.compile(r"\bCODE BUILT 20\d\d-\d\d-\d\d\b")

#: The pool's tables, counted on `385bee22b` (2026-12-11): every one is headed with a Status column.
#: 177 since 2026-12-23: the Void's nine, one for each weapon and one for its aura.
POOL_TABLES = 177


def pool_statuses(text: str) -> dict[str, str]:
    """Pool ID to its Status cell, read from the same tables `pool_sentences` reads, by the column's header name."""
    found: dict[str, str] = {}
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
            found[cells[0]] = cells[header.index("Status")]
    return found


def status_problems(statuses: dict[str, str], written: set[str]) -> list[str]:
    """Every cell that disagrees with what the scripts write, naming its pool ID and quoting the cell.

    A: a row a script writes says BUILT. B: a cell saying BUILT names a row a script writes.
    C: a cell saying "CODE BUILT <date>" names a row no script writes; once one does, the cell must become BUILT.
    """
    problems = []
    for key in sorted(written & statuses.keys()):
        if not WRITTEN.search(statuses[key]) and not CODE_ONLY.search(statuses[key]):  # C reports a CODE BUILT one
            problems.append(f"A {key}: a script writes this row and its cell does not say BUILT: "
                            f"{statuses[key]!r}")
    for key, cell in sorted(statuses.items()):
        if WRITTEN.search(cell) and key not in written:
            problems.append(f"B {key}: the cell says BUILT and no script writes this row: {cell!r}")
        if CODE_ONLY.search(cell) and key in written:
            problems.append(f"C {key}: the cell says CODE BUILT and a script now writes this row, so it is BUILT: "
                            f"{cell!r}")
    return problems


def _built() -> list[tuple[str, str]]:
    """Every skill enchantment a script in `APPEND_ORDER` writes. A script that writes drawbacks only
    (`apply_data_only_drawbacks_2026_12_18`, whose rows are `DRAWBACKS`) has no `SKILL_ENCHANTMENTS` and writes no row of
    the pool, so it adds nothing here."""
    return [(each.pool_id, each.sentence)
            for name in APPEND_ORDER for each in getattr(importlib.import_module(name), "SKILL_ENCHANTMENTS", ())]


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


def test_the_status_reader_finds_every_table_and_one_cell_per_id():
    text = POOL.read_text(encoding="utf-8")
    headers = [line for line in text.splitlines() if line.startswith("| ID | Enchantment (player sentence) |")]
    assert len(headers) == POOL_TABLES
    assert all("| Status |" in line for line in headers)
    assert pool_statuses(text).keys() == pool_sentences(text).keys()


def test_every_status_cell_says_built_exactly_when_a_script_writes_its_row():
    statuses = pool_statuses(POOL.read_text(encoding="utf-8"))
    assert status_problems(statuses, {key for key, _ in _built()}) == []


@pytest.mark.parametrize("statuses, written, rule", [
    ({"X-1": "NEW when proposed."}, {"X-1"}, "A X-1"),
    ({"X-1": "NEW when proposed. CODE BUILT 2026-12-10 as `s`"}, {"X-1"}, "C X-1"),
    ({"X-1": "NEW when proposed. BUILT 2026-12-10 as `s`"}, set(), "B X-1"),
    ({"X-1": "EXISTS: a row. BUILT in batch 2 of skill enchantments"}, set(), "B X-1"),
])
def test_each_rule_names_the_pool_id_and_quotes_the_cell(statuses, written, rule):
    problems = status_problems(statuses, written)
    assert len(problems) == 1
    assert problems[0].startswith(rule)
    assert repr(statuses["X-1"]) in problems[0]


@pytest.mark.parametrize("cell", [
    "NEW when proposed. CODE BUILT 2026-12-10 as `s`; its workbook row waits",
    "EXISTS: a row. NOT BUILT in War's batch 1 (2026-12-09), the coordinating session's ruling",
    "PARTIAL",
])
def test_code_built_and_not_built_claim_no_written_row(cell):
    assert status_problems({"X-1": cell}, set()) == []
