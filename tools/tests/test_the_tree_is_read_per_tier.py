"""No production file reads a per-tier tree field directly. Issue #1397.

**THE DEFECT THIS EXISTS TO PREVENT HAS ALREADY HAPPENED TWICE**, in the same
shape both times: a number that looks complete and is not.

  * Issue #1288 found a factor in `TREE_ARCHITECT_AS_DESIGNED` that matched no
    node in the design document at all.
  * Issue #1386 found `TREE_EXPLORER_AS_DESIGNED` removing 70 flat days where
    the branch removes 60, and crediting it with none of its depth nodes.

Issue #1397 makes a third instance possible and cheap to write by accident.
A node in `docs/Empire_Development_Tree_Final.json` that pays per ACTIVE
CATACLYSM TYPE makes `EmpireTree.city_damage_mult` only the tier-INDEPENDENT
half of an answer. A caller that reads it directly gets a smaller number and no
warning:

    hit = bite * cfg.tree.city_damage_mult        # WRONG: misses Unyielding Defense
    hit = bite * cfg.tree.damage_taken(active)    # right

**IT WAS THREE FIELDS UNTIL 2027-01-01.** The walk and the floors had a half
each as well; no node takes whole days off or moves floors since then.

**A TEST OF BEHAVIOUR CANNOT COVER THIS AND THAT IS WHY THIS FILE IS A SOURCE
SEARCH.** A new call site added tomorrow in a branch nobody has written a
campaign test for would read the raw field, be wrong at every tier above 1, and
pass everything. `tools/tests/test_the_explorer_preset_matches_the_tree.py`
covers the walk, end to end through the engine; this covers the readers that do
not exist yet.

WHAT IT DELIBERATELY DOES NOT COVER. Tests, which construct trees with keyword
arguments of the same names and legitimately assert on the raw fields, and
`config.py` itself, which is where the accessors live. The keyword arguments are
NOT renamed on purpose: `EmpireTree(city_damage_mult=0.5)` still means half the
damage at every tier, which is exactly what a test that writes it wants.
"""

from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]

#: The fields that are half an answer, and the accessor that gives the whole
#: one. Named rather than derived, so adding a second per-type field without
#: adding it here is a decision somebody makes rather than an omission.
HALF_ANSWERS = {
    "city_damage_mult": "damage_taken(active_types)",
}

#: Where `EmpireTree` and its accessors are defined. The arithmetic has to read
#: the fields somewhere, and this is that somewhere.
DEFINITION = REPO_ROOT / "sim" / "cataclysm_sim" / "config.py"

#: Every Python file the simulation actually runs. Tests are excluded above.
def production_files() -> list[pathlib.Path]:
    sim = REPO_ROOT / "sim"
    files = sorted(p for p in sim.rglob("*.py")
                   if "tests" not in p.parts
                   and "__pycache__" not in p.parts
                   and p != DEFINITION)
    assert files, "found no production files to search; the layout moved"
    return files


#: `something.city_damage_mult` where `something` is not a keyword argument. A
#: keyword argument is `city_damage_mult=`, with no dot before it, so requiring the
#: dot is what separates a read from a construction.
def reads_of(text: str, field: str) -> list[str]:
    """Lines reading `<something>.<field>`, EXCEPT `self.<field>`.

    `self.city_damage_mult` is a class reading its own attribute, which
    `EmpireTree` does inside its accessor. `self.tree.city_damage_mult` still
    matches, because the dot before the field follows `tree` and not `self`.
    """
    pattern = re.compile(rf"(?<!self)\.\s*{re.escape(field)}\b")
    return [line.strip() for line in text.splitlines() if pattern.search(line)]


@pytest.mark.parametrize("field,accessor", sorted(HALF_ANSWERS.items()))
def test_no_production_file_reads_it_directly(field, accessor):
    offenders = []
    for path in production_files():
        for line in reads_of(path.read_text(encoding="utf-8"), field):
            offenders.append(f"  {path.relative_to(REPO_ROOT).as_posix()}: {line}")

    assert not offenders, (
        f"`{field}` is read directly in production code:\n"
        + "\n".join(offenders)
        + f"\n\nIt is only the tier-INDEPENDENT half of the answer since issue "
          f"#1397. A node in the design document pays per active Cataclysm "
          f"type, so read `EmpireTree.{accessor}` instead, passing "
          f"`cfg.active_cataclysm_count()`. Every existing call site already "
          f"has a config in scope.")


def test_the_search_finds_a_read_when_there_is_one():
    """**THE CONTROL.** A search that matched nothing because it was broken
    would report a clean tree, which is the failure this whole file is about.
    """
    sample = chr(10).join([
        "hit = bite * cfg.tree.city_damage_mult",
        "tree = EmpireTree(name='x', city_damage_mult=0.5)",
    ])
    hits = reads_of(sample, "city_damage_mult")

    assert len(hits) == 1, (
        f"the search found {len(hits)} reads in a sample that holds exactly "
        "one read and one keyword argument")
    assert "cfg.tree.city_damage_mult" in hits[0]
    assert "EmpireTree" not in hits[0], (
        "the search counted a constructor keyword argument as a read; those "
        "are legitimate and are how every preset and test builds a tree")


def test_the_accessors_exist_and_take_the_active_count():
    """The names this file tells people to use are the names that exist."""
    import inspect

    from cataclysm_sim.config import EmpireTree

    for accessor in ("damage_taken",):
        method = getattr(EmpireTree, accessor, None)
        assert callable(method), (
            f"EmpireTree has no {accessor}. This file's failure message tells "
            "people to call it; if it was renamed, rename it here too.")
        params = list(inspect.signature(method).parameters)
        assert params == ["self", "active_types"], (
            f"EmpireTree.{accessor} takes {params}, and this file tells people "
            "to pass the active Cataclysm count")


def test_the_definition_file_is_the_one_place_that_reads_them():
    """`config.py` is excluded from the search above, so this states why and
    checks the exclusion is still earning itself."""
    text = DEFINITION.read_text(encoding="utf-8")

    # `self.<field>`, WHICH IS THE FORM `reads_of` DELIBERATELY IGNORES. The
    # accessors are methods on `EmpireTree`, so that is how they read their own
    # fields, and it is the one place in the project that should.
    for field, _accessor in sorted(HALF_ANSWERS.items()):
        assert f"self.{field}" in text, (
            f"`self.{field}` no longer appears in {DEFINITION.name}, so either "
            "the accessor stopped using the field or the field was removed. If "
            "it is gone, take it out of HALF_ANSWERS here.")
