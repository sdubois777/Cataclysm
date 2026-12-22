"""`tools/measure_prime_helix_clips.py`, checked without the editor.

WHY THIS EXISTS. That script measures the Void Nexus's body and clips inside the Unreal editor, which never runs
in continuous integration, and it borrows functions by name from `tools/measure_greystone_clips.py`. A borrowed
name that has gone, a clip the pack does not have, or a call that writes would show only in the editor's log,
after the one editor on this machine had been taken for it.
"""

from __future__ import annotations

import ast
import pathlib
import re

import pytest

from test_greystone_clip_measurement import WRITING_CALLS

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SCRIPT = REPO_ROOT / "tools" / "measure_prime_helix_clips.py"
GREYSTONE = REPO_ROOT / "tools" / "measure_greystone_clips.py"
RULES = REPO_ROOT / "tools" / "measure_attack_impact.py"
PACK = REPO_ROOT / "game" / "Content" / "ParagonMinions"


def constants():
    """The script's plain constants, read without running it."""
    found = {}
    for node in ast.parse(SCRIPT.read_text(encoding="utf-8")).body:
        if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name):
            found[node.targets[0].id] = eval(  # noqa: S307 - this repository's file
                compile(ast.Expression(node.value), str(SCRIPT), "eval"), {}, dict(found))
    return found


def functions_of(path):
    return {node.name for node in ast.parse(path.read_text(encoding="utf-8")).body if isinstance(node, ast.FunctionDef)}


def test_everything_it_borrows_still_exists():
    text = SCRIPT.read_text(encoding="utf-8")
    from_greystone = set(re.findall(r'shared\["(\w+)"\]', text))
    from_the_rules = set(re.findall(r'rules\["(\w+)"\]', text))
    assert from_greystone == {"vector", "list_every_clip", "impact_rules", "report_movement"}, from_greystone
    assert from_greystone <= functions_of(GREYSTONE)
    assert from_the_rules == {"report", "control"}, from_the_rules
    assert from_the_rules <= functions_of(RULES)
    assert "say" in functions_of(GREYSTONE)
    assert re.search(r"^FOLDER = ", GREYSTONE.read_text(encoding="utf-8"), re.MULTILINE)
    for path in (GREYSTONE, RULES):
        assert path.read_text(encoding="utf-8").rstrip().endswith("main()"), path


def test_the_script_writes_saves_and_sets_nothing():
    calls = []
    for node in ast.walk(ast.parse(SCRIPT.read_text(encoding="utf-8"))):
        if isinstance(node, ast.Call):
            name = node.func.attr if isinstance(node.func, ast.Attribute) else getattr(node.func, "id", None)
            if name in WRITING_CALLS or name == "open":
                calls.append("{0} on line {1}".format(name, node.lineno))
    assert not calls, "the script must read and report only: {0}".format(calls)


def test_every_clip_it_measures_is_in_the_pack():
    if not PACK.is_dir():
        pytest.skip("the ParagonMinions pack is not in this checkout ({0}); it is gitignored".format(PACK))
    named = constants()
    content = REPO_ROOT / "game" / "Content"
    assert (content / (named["BODY"].split(".")[0][len("/Game/"):] + ".uasset")).is_file(), named["BODY"]
    for name in (*named["ATTACKS"], *named["MOVERS"], named["CONTROL"]):
        assert (content / named["FOLDER"][len("/Game/"):] / (name + ".uasset")).is_file(), name
