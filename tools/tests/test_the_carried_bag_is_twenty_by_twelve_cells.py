"""The carried inventory's size, checked from the design document to the C++.

WHY THIS EXISTS. The bag's capacity is the one number in `UCataclysmInventoryComponent`
that the design fixes rather than leaves to be tuned in play: "240 cells, twelve rows of
twenty, and nothing increases it", from the Storage section of
`docs/Cataclysm_GDD_v2.md`. It was 48 slots until 2026-12-31 (issues #714 and #880).

WHY IT IS CHECKED FROM PYTHON RATHER THAN BY A `static_assert`. Continuous
integration compiles no C++ at all, so an assertion beside the constant would
never run on a pull request. A test that reads the number out of the source as
text does. That is the same arrangement
`tools/tests/test_difficulty_tier_matches_the_model.py` uses for the difficulty
tier range, and its header says why.

WHAT IS PINNED AND WHAT IS NOT. The number is not asserted as 240 anywhere below. It is
read out of the design document, and the C++ constants and the save system's record size
are checked against whatever that sentence says. Changing it in one place and not the
others fails, and so does losing the rule that nothing increases it.
"""

from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
GDD = REPO_ROOT / "docs" / "Cataclysm_GDD_v2.md"
SAVE_SYSTEM = REPO_ROOT / "docs" / "Save_System_Design.md"
INVENTORY_HEADER = (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Items"
                    / "CataclysmInventoryComponent.h")

#: The sentence the size is read from. Every other check reads its numbers, so
#: the count and the grid shape live in one place.
SIZE = re.compile(
    r"The carried inventory is (\d+) cells, (\w+) rows of (\w+), "
    r"and nothing increases it")

#: Written-out numbers the sentence above uses for the grid.
WORDS = {"two": 2, "three": 3, "four": 4, "five": 5, "six": 6,
         "eight": 8, "ten": 10, "twelve": 12, "sixteen": 16, "twenty": 20}


def flat(path: pathlib.Path) -> str:
    """The file as one line, so a sentence broken across a wrap still matches."""
    if not path.is_file():
        pytest.skip(f"{path.name} is not present")
    return " ".join(path.read_text(encoding="utf-8").split())


def constant(name: str) -> int:
    """The value of a `static constexpr int32 <name> = <number>;` line."""
    if not INVENTORY_HEADER.is_file():
        pytest.fail(
            f"{INVENTORY_HEADER.relative_to(REPO_ROOT)} does not exist. The "
            f"carried inventory is issue #714; if the component was renamed, "
            f"rename it here too.")

    match = re.search(
        rf"static\s+constexpr\s+int32\s+{re.escape(name)}\s*=\s*(-?\d+)\s*;",
        INVENTORY_HEADER.read_text(encoding="utf-8"))
    if match is None:
        pytest.fail(
            f"{INVENTORY_HEADER.relative_to(REPO_ROOT)} has no "
            f"'static constexpr int32 {name} = <number>;' line. If it became an "
            f"expression, write it as a number again: "
            f"continuous integration compiles no C++, so this text read is the "
            f"only thing that checks the capacity on a pull request.")
    return int(match.group(1))


@pytest.fixture(scope="module")
def designed() -> tuple[int, int, int]:
    """The cell count, rows and columns, read out of the design document."""
    match = SIZE.search(flat(GDD))
    if match is None:
        pytest.fail(
            "The Storage section of docs/Cataclysm_GDD_v2.md no longer says "
            "'The carried inventory is N cells, R rows of C, and nothing "
            "increases it'. That sentence is where this test reads the size "
            "from.")

    count = int(match.group(1))
    rows = WORDS.get(match.group(2).lower())
    columns = WORDS.get(match.group(3).lower())
    assert rows is not None, f"unrecognised row count word: {match.group(2)!r}"
    assert columns is not None, \
        f"unrecognised column count word: {match.group(3)!r}"
    return count, rows, columns


def test_the_grid_multiplies_out_to_the_cell_count(designed) -> None:
    """Twelve rows of twenty is 240. The document has to be self-consistent first,
    or there is no single number for the engine to be checked against."""
    count, rows, columns = designed
    assert rows * columns == count, (
        f"docs/Cataclysm_GDD_v2.md says {rows} rows of {columns}, which is "
        f"{rows * columns}, but calls the inventory {count} cells.")


def test_the_engine_carries_what_the_design_says(designed) -> None:
    _, rows, columns = designed
    assert constant("Rows") == rows
    assert constant("Columns") == columns


def test_the_save_record_holds_the_same_number(designed) -> None:
    """`docs/Save_System_Design.md` sizes a character record from this count."""
    count, _, _ = designed
    assert f"a bag of {count} cells" in flat(SAVE_SYSTEM), (
        f"docs/Save_System_Design.md does not mention 'a bag of {count} cells'. "
        f"It sizes an ordinary character record from the carried inventory, so "
        f"the two documents have to agree on how big one is.")


def test_nothing_grants_a_slot(designed) -> None:
    """The rule, not the number. This is the half the decision of 2026-08-05
    calls fixed, and an empire node or affix granting slots would contradict it
    without changing any number this file reads."""
    text = flat(GDD)

    assert ("No empire upgrade node grants slots, no affix grants slots, and "
            "no city upgrade grants slots.") in text, (
        "The Storage section of docs/Cataclysm_GDD_v2.md no longer rules out "
        "every source of extra inventory slots. The decision of 2026-08-05 in "
        "docs/DECISIONS.md is that the size is a tuning value and that nothing "
        "increasing it is the rule.")


def test_an_item_that_does_not_fit_stays_on_the_floor() -> None:
    """What a full inventory means, which is what makes the engine's refusal
    correct rather than a limitation. Decision of 2026-08-14, issue #323."""
    text = flat(GDD)

    assert ("an item that will not fit stays on the floor") in text, (
        "docs/Cataclysm_GDD_v2.md no longer says an item that will not fit "
        "stays on the floor. UCataclysmInventoryComponent::AddItem answers "
        "INDEX_NONE rather than making room, and this sentence is why.")
