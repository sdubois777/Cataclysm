"""The Consumption Threshold table in the design document, against the model.

WHY THIS EXISTS. `docs/Cataclysm_GDD_v2.md` states one Consumption Threshold per
difficulty tier, in the Worn Residue and Consumption subsection of section VII.
`sim/cataclysm_sim/residue.py` works them out from the residue a drop carries and
the best rarity each tier drops: 1.1 times a full set, since 2026-12-30. So the
document holds a copy of a computed result, and a retuned drop band would move
every threshold while the document went on stating the old ones.

WHICH IS AUTHORITATIVE. The model, uniquely for this table. When this fails,
reprint the table rather than editing the model to match the document:

    cd sim && python -m cataclysm_sim.residue
"""

from __future__ import annotations

import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DESIGN_DOCUMENT = REPO_ROOT / "docs" / "Cataclysm_GDD_v2.md"

#: The header of the table this file checks, used to find it.
TABLE_HEADER = "| Difficulty tier | Consumption Threshold |"

#: A row: `| 3 | 6,000 | Mythical | 5,400 |`
ROW = re.compile(r"^\|\s*(\d)\s*\|\s*([\d,]+)\s*\|\s*(\w+)\s*\|\s*([\d,]+)\s*\|\s*$")


@pytest.fixture(scope="module")
def document() -> str:
    if not DESIGN_DOCUMENT.is_file():
        pytest.skip(f"{DESIGN_DOCUMENT.name} is not present")
    return DESIGN_DOCUMENT.read_text(encoding="utf-8")


@pytest.fixture(scope="module")
def model():
    if str(REPO_ROOT / "sim") not in sys.path:
        sys.path.insert(0, str(REPO_ROOT / "sim"))
    from cataclysm_sim import residue
    return residue


@pytest.fixture(scope="module")
def stated(document) -> dict[int, tuple[int, str, int]]:
    """Tier against (threshold, best rarity, a full set of it), read out of the document."""
    assert TABLE_HEADER in document, (
        f"{DESIGN_DOCUMENT.name} no longer has a table headed "
        f"{TABLE_HEADER!r}. Either the Consumption Threshold table was removed "
        "or its header was reworded, and every comparison below would pass "
        "having compared nothing.")

    after = document[document.index(TABLE_HEADER):]
    rows: dict[int, tuple[int, str, int]] = {}
    for line in after.splitlines()[1:]:
        match = ROW.match(line)
        if not match:
            if line.startswith("|"):
                continue          # the alignment row
            break                 # the table has ended
        rows[int(match.group(1))] = (int(match.group(2).replace(",", "")),
                                     match.group(3),
                                     int(match.group(4).replace(",", "")))
    return rows


def test_the_parser_found_a_row_for_every_tier(stated) -> None:
    """Guarded first: a regular expression that matched nothing would make the
    comparison below vacuous."""
    assert sorted(stated) == list(range(1, 9)), (
        f"the Consumption Threshold table in {DESIGN_DOCUMENT.name} has rows "
        f"for tiers {sorted(stated)}, and there are eight difficulty tiers.")


def test_every_stated_threshold_matches_the_model(stated, model) -> None:
    wrong = [
        f"tier {tier}: document {stated[tier][0]:,}, "
        f"model {model.consumption_threshold(tier):,}"
        for tier in sorted(stated)
        if stated[tier][0] != model.consumption_threshold(tier)
    ]
    assert not wrong, (
        f"{DESIGN_DOCUMENT.name} states Consumption Thresholds that "
        "sim/cataclysm_sim/residue.py no longer gives: " + "; ".join(wrong)
        + ". These are computed from the drop residue bands and the best "
          "rarity a tier drops, so one of those moved. Reprint the table with `cd sim && python -m "
          "cataclysm_sim.residue`.")


def test_every_stated_set_matches_the_model(stated, model) -> None:
    """The other two columns: the best rarity and what a full set of it carries, which is what the threshold is 1.1 times."""
    wrong = [f"tier {tier}: document {stated[tier][1:]}, model {(rarity, worn)}"
             for tier, rarity, worn, _threshold in model.table() if stated[tier][1:] != (rarity, worn)]
    assert not wrong, f"{DESIGN_DOCUMENT.name}'s Consumption Threshold table is not the model's: " + "; ".join(wrong)


def test_the_document_no_longer_says_the_number_does_not_exist(document) -> None:
    """Two sentences said the Consumption Threshold was undecided, one in
    section VI and one in section VII. Both are wrong now, and a stale
    "to be tuned" beside a table of eight tuned numbers is worse than either."""
    for stale in ("A single fixed number, to be tuned",
                  "The number that decides whether all this is dangerous does "
                  "not exist yet"):
        assert stale not in document, (
            f"{DESIGN_DOCUMENT.name} still says {stale!r}, and the Consumption "
            "Threshold is now derived per difficulty tier.")


def test_the_document_no_longer_states_the_rule_of_2026_08_18(document) -> None:
    """85% of the least a character could reach the expected gear with, by crafting the worst drops all the way up: at
    tier 1 that was 1,950, which the owner's first full set was already at (2026-12-28)."""
    for stale in ("set at 85% of", "The cheapest route uses the worst drops", "already over the threshold before any crafting"):
        assert stale not in document, f"{DESIGN_DOCUMENT.name} still says {stale!r}"
