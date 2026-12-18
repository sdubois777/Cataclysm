"""`tools/tests/enchantment_scripts_in_order.py` lists every skill enchantment script, in the order they wrote.

The tests that run a round trip (the shared scripts' and the newest's, since 2026-12-11) take the later scripts
out of a copy of the workbook from that list, so the list is all that says what came after what. A script missing
from it would never be taken out, and a shared script's round trip would then compare with a workbook holding rows
its script never saw; a list out of order would take a script out before a later one that appended after it.
"""

from __future__ import annotations

import ast
import importlib
import pathlib
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))

import enchantment_scripts_in_order as order  # noqa: E402

WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"


def _scripts_with_the_shared_take_out() -> set[str]:
    """Every module in `tools/` whose `take_out` is the shared one, `take_out_rows`, or that defines it."""
    found = set()
    for path in (REPO_ROOT / "tools").glob("*.py"):
        tree = ast.parse(path.read_text(encoding="utf-8"))
        for node in tree.body:
            if isinstance(node, ast.FunctionDef) and node.name == "take_out":
                calls = {each.func.id for each in ast.walk(node)
                         if isinstance(each, ast.Call) and isinstance(each.func, ast.Name)}
                if "take_out_rows" in calls:
                    found.add(path.stem)
    return found


def test_every_script_with_the_shared_take_out_is_listed_once():
    assert len(set(order.APPEND_ORDER)) == len(order.APPEND_ORDER), order.APPEND_ORDER
    assert set(order.APPEND_ORDER) == _scripts_with_the_shared_take_out()


def test_the_list_is_the_order_of_the_rows_in_the_workbook():
    """Each script's effect rows sit after the previous script's, because each appended after the last row there."""
    book = openpyxl.load_workbook(WORKBOOK, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    column = list(rows[0]).index("Enchantment")
    first_row = {}
    for name in order.APPEND_ORDER:
        module = importlib.import_module(name)
        # A script writes benefits (`SKILL_ENCHANTMENTS`) or, since 2026-12-18, drawbacks (`DRAWBACKS`).
        keys = {each.key for each in getattr(module, "SKILL_ENCHANTMENTS", getattr(module, "DRAWBACKS", ()))}
        where = [index for index, row in enumerate(rows) if row[column] in keys]
        assert where, f"{name}: none of its rows is in the workbook"
        first_row[name] = min(where)
    assert sorted(order.APPEND_ORDER, key=first_row.get) == list(order.APPEND_ORDER), first_row


def test_after_gives_the_later_scripts_latest_first():
    assert order.after(order.APPEND_ORDER[-1]) == ()
    assert order.after(order.APPEND_ORDER[-2]) == (order.APPEND_ORDER[-1],)
    assert order.after(None) == tuple(reversed(order.APPEND_ORDER))
    assert order.after(order.APPEND_ORDER[0]) == tuple(reversed(order.APPEND_ORDER[1:]))


def _calls(path: pathlib.Path) -> set[str]:
    """The names every call in `path` is made through, `f(...)` and `module.f(...)` alike; comments and strings are not
    calls, so a name that only appears in one is not counted."""
    found = set()
    for each in ast.walk(ast.parse(path.read_text(encoding="utf-8"))):
        if isinstance(each, ast.Call):
            if isinstance(each.func, ast.Name):
                found.add(each.func.id)
            elif isinstance(each.func, ast.Attribute):
                found.add(each.func.attr)
    return found


def test_only_the_shared_scripts_and_the_newest_keep_their_round_trip():
    """The owner's choice of 2026-12-11: a merged script's test keeps only the check on the repository's workbook, and
    the newest script, the last in the list, keeps its round trip. A round trip starts with `take_out_after`, so a test
    file that calls it runs one."""
    assert set(order.SHARED_PLANNERS) <= set(order.APPEND_ORDER)
    wrong = []
    for name in order.APPEND_ORDER:
        path = order.the_test_file(name)
        assert path.is_file(), f"{name}: no test file at {path.relative_to(REPO_ROOT)}"
        runs_one = "take_out_after" in _calls(path)
        if runs_one != order.keeps_its_round_trip(name):
            wrong.append(f"{path.name} {'runs' if runs_one else 'does not run'} a round trip and "
                         f"{'should not' if runs_one else 'should'}")
    assert not wrong, ("; ".join(wrong) + ". Only the scripts in SHARED_PLANNERS and the last in APPEND_ORDER keep "
                       "theirs: a new script's pull request removes the previous newest one's round trip.")
