"""Every renamed affix row points at a row that exists, in one step. Fervour slice B, 2026-12-18.

`FCataclysmAffixRenames::Aliases()` maps the affix row name a save may hold to the row it means now. The save loader
applies it to every record it reads, and the loot filter file's reader applies it to the filter rules. Three mistakes
in that table would each leave a saved item, a learned affix or a filter rule naming an affix that finds nothing,
silently:

- a target that is not a current row, which moves the name from one dead row to another;
- a target that is itself an old name, a chain, which the loader follows only one step;
- an old name that is still a current row, which would move a name off a row that still exists.

The table is READ FROM THE ENGINE'S SOURCE rather than restated, so this checks the table the game uses. Each refusal
is also exercised on a made-up table, so the checks cannot pass by reading a table that happens to be clean.
"""

from __future__ import annotations

import csv
import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
AFFIXES_CSV = REPO_ROOT / "game" / "Data" / "Affixes.csv"
AFFIX_RENAMES_CPP = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Items" / "CataclysmAffixRenames.cpp"

sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables as gen  # noqa: E402  the enchantment table's own pair pattern, so the two cannot differ

#: The shape of the table, so a rename of the accessor fails loudly here rather than reading nothing.
_AFFIX_ALIASES = re.compile(
    r"FCataclysmAffixRenames::Aliases\(\)\s*\{.*?"
    r"static const TMap<FName, FName> Table = \{(?P<body>.*?)\n\t\};",
    re.S)

#: The one rename on 2026-12-18: the coordinating session's ruling of 2026-12-17 that every player-visible
#: "class resource" says Fervour.
FLAT_FERVOUR = ("Stat_Flat_maximum_class_resource", "Stat_Flat_maximum_Fervour")


def affix_aliases() -> dict[str, str]:
    """Old row name to new, from the engine's table. Raises rather than returning empty, so no check reads nothing."""
    assert AFFIX_RENAMES_CPP.is_file(), f"{AFFIX_RENAMES_CPP} is missing"
    found = _AFFIX_ALIASES.search(AFFIX_RENAMES_CPP.read_text(encoding="utf-8", errors="replace"))
    assert found, f"FCataclysmAffixRenames::Aliases() was not found in {AFFIX_RENAMES_CPP.name} in its expected shape"
    pairs = gen._ALIAS_PAIR.findall(found.group("body"))
    assert pairs, "FCataclysmAffixRenames::Aliases() parsed to no pair"
    aliases: dict[str, str] = {}
    for old, new in pairs:
        assert old not in aliases, f"{old} is renamed twice in the alias table"
        aliases[old] = new
    return aliases


def faults(aliases: dict[str, str], current: set[str]) -> list[str]:
    """What is wrong with this alias table against these current row names."""
    out = []
    for old, new in sorted(aliases.items()):
        if new not in current:
            out.append(f"{old} -> {new}: the target is not a current row")
        if new in aliases:
            out.append(f"{old} -> {new}: the target is itself renamed, a chain")
        if old in current:
            out.append(f"{old} -> {new}: the old name is still a current row")
    return out


@pytest.fixture(scope="module")
def current() -> set[str]:
    if not AFFIXES_CSV.is_file():
        pytest.skip(f"{AFFIXES_CSV.name} has not been generated")
    with AFFIXES_CSV.open(encoding="utf-8-sig", newline="") as handle:
        names = {row["Name"] for row in csv.DictReader(handle)}
    assert len(names) > 20, f"only {len(names)} affix rows read, so the check below covered too little"
    return names


def test_every_alias_points_at_a_current_row_in_one_step(current):
    aliases = affix_aliases()
    assert not faults(aliases, current), "; ".join(faults(aliases, current))


def test_the_flat_fervour_affix_of_an_old_save_resolves(current):
    """An item saved before 2026-12-18 holds the old row name; the table takes it to the Fervour row in one step."""
    old, new = FLAT_FERVOUR
    assert affix_aliases().get(old) == new, f"{old} resolves to {affix_aliases().get(old)!r}, not {new!r}"
    assert old not in current, f"{old} is still a current row"
    assert new in current, f"{new} is not a current row"


def test_the_checks_refuse_each_mistake():
    """On a made-up table, so the three refusals are exercised whatever the real one holds."""
    current = {"Stat_New", "Stat_Kept"}
    assert faults({"Stat_Old": "Stat_New"}, current) == []
    assert faults({"Stat_Old": "Stat_Gone"}, current) == ["Stat_Old -> Stat_Gone: the target is not a current row"]
    assert "Stat_Old -> Stat_Mid: the target is itself renamed, a chain" in faults(
        {"Stat_Old": "Stat_Mid", "Stat_Mid": "Stat_New"}, current | {"Stat_Mid"})
    assert faults({"Stat_Kept": "Stat_New"}, current) == ["Stat_Kept -> Stat_New: the old name is still a current row"]
