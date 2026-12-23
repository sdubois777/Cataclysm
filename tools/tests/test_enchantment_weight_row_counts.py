"""How often each enchantment row is drawn, on every gear slot, against the
ladder of 1, 4, 16 and 64 its weight sets.

WHAT CHANGED ON 2026-12-17, AND WHAT DID NOT. Slot-specific enchantments (the
owner's request of that day) give every ordinary row the gear slots it rolls
on, so each slot draws from its own pool. Under the old draw -- a band first at
1, 4, 16 and 64, then a row inside it -- a row's odds depended on how many rows
of its band that slot happened to see, and the #1458 check below that a
commoner band never holds fewer rows failed on 10 of the 22 slot pools. The
coordinating session ruled the same day (option A) that each row is weighed on
its own: its band's frequency shared over the rows the WHOLE table writes at
that band (`UCataclysmDropRoll::EnchantmentRowDrawWeight`). The owner's intent
in #1458 -- a commoner band's row is drawn more often than a rarer band's, and
no row repeats far more than its fair share -- is kept; its form changed from a
count of rows to each row's chance. So this file now checks, on all eleven
slots:

    every band has a row on every slot, on both sides
    each row's draw weight follows the ladder: every row of a commoner band is
        drawn at least as often as every row of a rarer band, on every slot
    over the whole table the four bands still come up at 1, 4, 16 and 64

and prints every slot's per-row chances (`-s` shows them). The text below is the
history of the check this replaced, kept because its measurements are why it
exists.

THE DRAWBACK'S LADDER IS ITS DRAW WEIGHT, NOT ITS OVERALL CHANCE. A drawback is
drawn from weight 1 up to the benefit's weight (the owner's floor of
2026-09-07), so a weight 4 drawback can only pay for a weight 4 benefit while a
weight 1 drawback pays for all four. Overall, a weight 2 drawback row therefore
comes up more often than a weight 3 one on every slot -- and did under the old
draw too: 0.50% against 0.40% per row over the whole table. What follows the
ladder is the weight each drawback row is drawn by when its band is offered,
which is what is checked.

HOW MANY ENCHANTMENT ROWS ARE WRITTEN AT EACH WEIGHT, against how often that
weight is drawn: the check this file held until 2026-12-17.

WHY THIS EXISTS. Issue #1458. An enchantment's `Weight` is two things at once:
the strength tier that decides which drawback may be paired with it, and the
band the draw prices. Since
[#1457](https://github.com/sdubois777/Cataclysm/pull/1457) the 1/4/16/64 step
prices the whole BAND rather than the individual row, so the four weights come
up at 1.2%, 4.7%, 18.8% and 75.3% whatever the sheet holds.

The sheet held the opposite shape. Measured on 2026-09-07, before the
redistribution this file guards:

    benefit rows   39, 154, 113, 28   for weights 1 to 4 on a chest piece
    drawback rows  22,  80,  58, 22

**The band the player met most often was the smallest pool written.** Weight 4
carried 75.3% of benefit appearances out of 28 rows while weight 2 carried 4.7%
out of 154, so one written weight 4 row was drawn 88 times as often as one
written weight 2 row, and a player who inspected 40 pairs met about 30 weight 4
benefits drawn from 28 rows. Repeats started immediately.

WHAT THIS GUARDS, AND WHAT IT DELIBERATELY DOES NOT. It does not check the
ladder's steepness against a number written here. The step of four is the
project owner's ruling of 2026-09-07 and the shares follow from it, so this file
READS the step out of `CataclysmDropRoll.h` and measures the row counts against
whatever ladder that gives. Change the step and these checks re-aim themselves;
they only ever complain about the row counts, which is what #1458 is about.

    every weight band has rows written at it
    a band drawn more often never holds fewer rows than a band drawn less often
    no single written row carries more than twice its flat share of the draws

THE THIRD IS THE ONE WITH A NUMBER IN IT, and the number is a bound rather than
a target. A row's flat share is what it would be drawn at if every row on its
side were equally likely -- one in 337 for benefits, one in 182 for drawbacks.
The old sheet's worst row sat at 9.06 times flat on the benefit side and 4.69
times on the drawback side. It now sits at 1.68 and 1.31. Two is a ceiling with
room to add content under it, not a line the sheet is balanced on.

WHY THERE IS NO FLOOR AS WELL. The rare end is still thin -- a weight 2 benefit
row is drawn at 0.29 times flat -- so a symmetric floor would fail today.
Repetition at the common end is what #1458 measured and what the redistribution
fixed. The rare end needs rows written rather than rows moved, which is that
issue's first option and was not the one the project owner took.

THE MEASUREMENT MIRRORS THE DRAW, and it has to. `UCataclysmDropRoll` leaves every
`Set` row out of the ORDINARY pool by its type: since issue
[#1443](https://github.com/sdubois777/Cataclysm/issues/1443) the 56 of them carry
the ordinary weight 1 and their set number in a column of their own, so their
weight no longer keeps them out. Excluding them the way the draw does is this
file's business. Counting them would put 42 phantom benefit rows into band 1.

A SET IS DRAWN, JUST NOT AS A LOOSE ROW IN A BAND. Until 2026-09-08 no set could
be drawn at all: `EnchantmentSuitsSlot` refused every `Set` row on the reading
that some other mechanism handed a set out whole, and no such mechanism was ever
written. The project owner ruled that a set IS an enchantment, and
`EnchantmentSetsFor` now offers each complete set as ONE option inside the weight
1 band. So the band counts below are still the right measurement -- a set is not
a row in a band -- but "a set row cannot drop" is no longer true and this file
must not be read as saying it.
"""

from __future__ import annotations

import csv
import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import enchantment_slots  # noqa: E402
import generate_datatables as gen  # noqa: E402

sys.path.insert(0, str(REPO_ROOT / "sim"))
from cataclysm_sim import enchantment_power as ep  # noqa: E402
from cataclysm_sim.affixes import RARITY_COMPOSITION  # noqa: E402

sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))
from test_skill_enchantment_rows import scope_of  # noqa: E402
POSITIVE = REPO_ROOT / "game" / "Data" / "EnchantmentsPositive.csv"
NEGATIVE = REPO_ROOT / "game" / "Data" / "EnchantmentsNegative.csv"
DROP_ROLL_H = (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Items"
               / "CataclysmDropRoll.h")

#: The weights the draw can price. `LowestEnchantmentWeight` to
#: `HighestEnchantmentWeight` in CataclysmDropRoll.h.
WEIGHTS = (1, 2, 3, 4)

#: How much of the flat rate one written row may carry. See the docstring: a
#: ceiling with headroom, not the value the sheet sits at.
REPETITION_CEILING = 2.0

#: Every gear slot. Since slot-specific enchantments (2026-12-17) each slot draws
#: from its own pool, so no slot stands for another.
SLOTS = enchantment_slots.GEAR_SLOTS

#: The slots the repetition ceiling is held on: the three it has been held on
#: since #1458. MEASURED 2026-12-17 under row weights: Belt's commonest benefit
#: row is drawn 2.04 times its flat share (2.16 under the old draw), so the
#: ceiling does not hold on all eleven, and widening it is a ruling not taken
#: here. `test_the_per_row_chances_are_printed` prints every slot's figure.
REPETITION_SLOTS = ("Chest", "Weapon", "Gloves")

#: The most enchantment pairs one piece holds: a Cataclysmic piece's four (`RarityComposition` in CataclysmItem.cpp,
#: mirrored by the simulation's `RARITY_COMPOSITION`).
PAIRS_PER_PIECE = max(enchantments for enchantments, _ in RARITY_COMPOSITION.values())

#: A slot held below PAIRS_PER_PIECE drawbacks at weight 1, by the coordinating session's ruling of 2026-12-17 (option
#: 1). The table writes 8 ordinary weight 1 drawbacks, and only 3 hurt what a weapon does: no experience, enemies made
#: immune after 15 seconds, and no mana. So a weapon that already holds three weight 1 pairs is offered no fourth
#: weight 1 benefit, and that pair comes from weights 2 to 4. No drawback is ever milder than its benefit. A new weight 1
#: weapon drawback, if the owner wants one, is a later row; then this entry goes.
DRAWBACK_FLOOR_BELOW_PAIRS = {"Weapon": 3}


def read_rows(path: pathlib.Path) -> list[dict]:
    if not path.is_file():
        pytest.skip(f"{path.name} is not present")
    return list(csv.DictReader(path.read_text(encoding="utf-8-sig").splitlines()))


def suits_slot(row: dict, slot: str) -> bool:
    """Mirror `UCataclysmDropRoll::EnchantmentSuitsSlot`, plus the set exclusion.

    A row carrying one or more `Item.Slot.` tags is restricted to those slots and
    a row carrying none may appear anywhere -- the project owner's 2026-09-07
    ruling that a tag says what an enchantment AFFECTS rather than where it may
    sit. That part is what the C++ function does.

    THE SET EXCLUSION IS NOT THAT FUNCTION'S ANY MORE. `EnchantmentSuitsSlot`
    refused every `Set` row until 2026-09-08; now `EnchantmentCandidatesFor` keeps
    them out of the ordinary bands by their type, since issue #1443 gave them the
    ordinary weight 1. It is kept here because these are per-band counts and a
    set is not a member of a band.
    """
    if row["EnchantmentType"].strip().lower() == "set":
        return False

    # NOR IS A ROW THAT WAITS FOR ITS LOOK in any pool, ruled 2026-12-23 (`FCataclysmEnchantmentRow::WaitsForItsLook`):
    # `EnchantmentCandidatesFor` and `EnchantmentRowsPerBand` both leave it out.
    if row["WaitsForItsLook"] == "True":
        return False

    # AND A SKILL-SPECIFIC ROW IS NOT IN A SLOT'S ORDINARY POOL, issue #2882: it is a candidate only on a weapon of its
    # own skill or a ring, at a weight read from what the item favours (`UCataclysmDropRoll::EnchantmentRowWeightOn`),
    # so on these counts' item -- one the draw is told nothing about -- it is not drawn at all.
    if scope_of(row["Tags"])[0] != "generic":
        return False

    prefix = "item.slot."
    has_slot_tag = False
    for tag in row["Tags"].split(","):
        tag = tag.strip()
        if not tag.lower().startswith(prefix):
            continue
        has_slot_tag = True
        if tag[len(prefix):].lower() == slot.lower():
            return True
    return not has_slot_tag


def band_of(row: dict) -> int | None:
    """The row's weight band, or None when the draw cannot price it.

    Mirrors `UCataclysmDropRoll::EnchantmentDrawWeight` returning zero: a weight
    that is not a whole number from 1 to 4 takes the row out of the draw rather
    than being priced wrongly.
    """
    try:
        weight = float(row["Weight"])
    except (TypeError, ValueError):
        return None
    nearest = round(weight)
    if abs(nearest - weight) > 1e-6 or nearest not in WEIGHTS:
        return None
    return nearest


def counts_for(rows: list[dict], slot: str) -> dict[int, int]:
    """How many drawable rows sit in each band, for one gear slot."""
    found = {weight: 0 for weight in WEIGHTS}
    for row in rows:
        if not suits_slot(row, slot):
            continue
        band = band_of(row)
        if band is not None:
            found[band] += 1
    return found


@pytest.fixture(scope="module")
def step() -> float:
    """`EnchantmentWeightStep` read out of the header, not copied into here.

    A second hand-maintained copy of a tuning value is the mistake CLAUDE.md
    records the scoring port making twice. Reading it means a retune of the
    ladder re-aims these checks instead of making them lie.
    """
    if not DROP_ROLL_H.is_file():
        pytest.skip("CataclysmDropRoll.h is not present")
    match = re.search(
        r"EnchantmentWeightStep\s*=\s*([0-9]+(?:\.[0-9]+)?)f?\s*;",
        DROP_ROLL_H.read_text(encoding="utf-8"))
    assert match, (
        "CataclysmDropRoll.h no longer declares EnchantmentWeightStep as a "
        "literal. This file reads the ladder from it rather than holding a "
        "second copy; give it the value some other way before deleting this.")
    return float(match.group(1))


@pytest.fixture(scope="module")
def benefit_share(step) -> dict[int, float]:
    """What share of benefit draws each band takes.

    The band's own frequency over the total, which is what per-band pricing
    means. At a step of four this is 1.2%, 4.7%, 18.8% and 75.3%.
    """
    raw = {weight: step ** (weight - 1) for weight in WEIGHTS}
    total = sum(raw.values())
    return {weight: value / total for weight, value in raw.items()}


@pytest.fixture(scope="module")
def drawback_share(benefit_share, step) -> dict[int, float]:
    """What share of drawback draws each band takes.

    DERIVED FROM THE FLOOR RATHER THAN CHOSEN. The drawback is drawn from weight
    1 up to the benefit's weight, on the same ladder renormalised over that
    range, so every benefit tier can reach a weight 1 drawback while only the
    top tier can reach a weight 1 benefit. At a step of four this is 3.9%,
    10.9%, 28.5% and 56.7%.
    """
    out = {weight: 0.0 for weight in WEIGHTS}
    for benefit in WEIGHTS:
        allowed = [weight for weight in WEIGHTS if weight <= benefit]
        total = sum(step ** (weight - 1) for weight in allowed)
        for weight in allowed:
            out[weight] += benefit_share[benefit] * (step ** (weight - 1)) / total
    return out


@pytest.fixture(scope="module")
def sides(benefit_share, drawback_share) -> list[tuple[str, list[dict], dict]]:
    return [("benefit", read_rows(POSITIVE), benefit_share),
            ("drawback", read_rows(NEGATIVE), drawback_share)]


class TestTheMeasurementMirrorsTheDraw:
    """A count that includes rows the draw never reaches is not a measurement."""

    def test_set_rows_are_excluded_from_the_bands(self, sides):
        """A filter that excludes nothing is a filter that is not running.

        A set is drawn as ONE option inside the weight 1 band rather than as a
        loose row in it, so its rows must stay out of these per-band counts. If
        the sheet stopped spelling the type that way this filter would quietly
        pass everything through and the bands would gain 56 rows that are not
        band members.

        THIS IS NOT "A SET CANNOT DROP". It could not until 2026-09-08 and now
        it can; what stays true is that a set row is not priced by the band
        counts measured here.
        """
        for name, rows, _ in sides:
            excluded = [row for row in rows
                        if row["EnchantmentType"].strip().lower() == "set"]
            assert excluded, (
                f"no {name} row has EnchantmentType 'Set', so the exclusion "
                f"this file shares with "
                f"UCataclysmDropRoll::EnchantmentDrawWeight is not being "
                f"exercised and these counts prove nothing.")

    def test_every_row_that_is_not_a_set_can_be_drawn(self, sides):
        # A RETIRED ROW IS THE OTHER EXCEPTION, and on purpose: weight 0 on an
        # ordinary enchantment means it stays in the table and never drops.
        # Issue #1833, ruled 2026-09-25. Judged by the generator's own
        # `is_retired`, so this file and the generator cannot disagree.
        tables = {"benefit": "EnchantmentsPositive", "drawback": "EnchantmentsNegative"}
        for name, rows, _ in sides:
            for row in rows:
                if row["EnchantmentType"].strip().lower() == "set":
                    continue
                if gen.is_retired(tables[name], row):
                    continue
                assert band_of(row) is not None, (
                    f"{name} row {row['Name']!r} has Weight "
                    f"{row['Weight']!r}, which is not a whole 1 to 4, so "
                    f"UCataclysmDropRoll::EnchantmentDrawWeight prices it at "
                    f"zero and it can never drop. Only the set rows of issue "
                    f"#1443 and rows retired with a weight of 0 are allowed to "
                    f"do that.")


class TestTheLadderIsUnchanged:
    """The shares are the owner's ruling. Row counts are measured against them."""

    def test_the_step_is_four(self, step):
        """The project owner ruled the step of four on 2026-09-07, and issue
        #1458 records that they chose to redistribute rows rather than change
        it. Changing it moves every share this file measures against, and it is
        a design decision rather than a way to make a count fit."""
        assert step == 4.0

    def test_the_benefit_shares_are_the_documented_ones(self, benefit_share):
        rounded = [round(benefit_share[weight] * 100, 1) for weight in WEIGHTS]
        assert rounded == [1.2, 4.7, 18.8, 75.3]

    def test_the_drawback_shares_are_the_documented_ones(self, drawback_share):
        rounded = [round(drawback_share[weight] * 100, 1) for weight in WEIGHTS]
        assert rounded == [3.9, 10.9, 28.5, 56.7]


@pytest.fixture(scope="module")
def pool() -> ep.Pool:
    if not (POSITIVE.is_file() and NEGATIVE.is_file()):
        pytest.skip("the enchantment tables are not present")
    return ep.load_pool()


def generic_weights(pool: ep.Pool, slot: str) -> dict[str, dict[int, list[float]]]:
    """Each generic row's draw weight on `slot`, by side and band, from `ep.row_draw_weight`, the simulation's copy of
    `UCataclysmDropRoll::EnchantmentRowDrawWeight`. A skill or aura row is left out: its weight is multiplied by what
    the item favours, which is #2882's ruling and not the ladder."""
    out: dict[str, dict[int, list[float]]] = {}
    for name, rows, sets in (("benefit", pool.positives, ep.every_set(pool)), ("drawback", pool.negatives, 0)):
        per_band = ep.rows_per_band(rows, sets)
        bands: dict[int, list[float]] = {weight: [] for weight in WEIGHTS}
        for row in rows:
            weight = ep.row_draw_weight(row, slot, per_band, favoured=())
            if weight > 0 and ep.scope_of(row)[0] == "generic":
                bands[row.weight].append(weight)
        out[name] = bands
    return out


def chances(pool: ep.Pool, slot: str) -> dict[str, dict[int, list[float]]]:
    """Each generic row's chance of being drawn on `slot`, by side and band. A benefit's is its share of the benefit
    draw (sets and skill rows included in the total). A drawback's is overall: summed over the benefit weights that
    can draw it, as `ep.draw_on` gives them."""
    draw = ep.draw_on(slot, pool, favoured=())
    benefit: dict[int, list[float]] = {weight: [] for weight in WEIGHTS}
    by_weight: dict[int, float] = {}
    for row, p in draw.benefits:
        by_weight[row.weight] = by_weight.get(row.weight, 0.0) + p
        if ep.scope_of(row)[0] == "generic":
            benefit[row.weight].append(p)
    overall: dict[str, tuple[int, float]] = {}
    for weight, p in by_weight.items():
        for row, q in draw.drawbacks_for[weight]:
            band, before = overall.get(row.name, (row.weight, 0.0))
            overall[row.name] = (band, before + p * q)
    drawback: dict[int, list[float]] = {weight: [] for weight in WEIGHTS}
    for band, chance in overall.values():
        drawback[band].append(chance)
    return {"benefit": benefit, "drawback": drawback}


class TestEveryRowIsDrawnByItsBandsOdds:
    """Issue #1458's intent, measured per row since slot-specific enchantments (2026-12-17)."""

    @pytest.mark.parametrize("slot", SLOTS)
    def test_every_band_has_rows_on_every_slot(self, sides, slot):
        """An empty band is not a gap, it is a change to the ladder: its rows' share of the draw goes to the others."""
        for name, rows, _ in sides:
            found = counts_for(rows, slot)
            empty = [weight for weight in WEIGHTS if not found[weight]]
            assert not empty, (
                f"on a {slot} no {name} row is written at weight {empty}, so that slot never draws that band. "
                f"Counts are {found}.")

    @pytest.mark.parametrize("slot", SLOTS)
    def test_a_commoner_bands_row_is_drawn_at_least_as_often_as_a_rarer_bands(self, pool, slot):
        """The ladder, row by row: every weight 4 row outweighs every weight 3 row on this slot, and so on down.

        Read on the draw weight, which is what the chance is in proportion to; for a drawback, the weight it is drawn
        by whenever its band is offered (see the module docstring for why its overall chance is not the ladder's).
        """
        for name, bands in generic_weights(pool, slot).items():
            for lower, higher in zip(WEIGHTS, WEIGHTS[1:], strict=False):
                if not bands[lower] or not bands[higher]:
                    continue
                assert min(bands[higher]) >= max(bands[lower]), (
                    f"on a {slot} a weight {higher} {name} row is drawn by {min(bands[higher]):.4f} and a weight "
                    f"{lower} row by {max(bands[lower]):.4f}, so the commoner band's row is the rarer draw. Issue "
                    f"#1458; the ladder is 1, 4, 16 and 64.")

    def test_over_the_whole_table_the_bands_come_up_at_the_ladder(self, pool, step):
        """Row weights share each band's frequency over the table's rows, so summed over every row the table writes
        the four bands come up at exactly 1, 4, 16 and 64 -- the documented shares are still true of the table."""
        for name, rows, sets in (("benefit", pool.positives, ep.every_set(pool)), ("drawback", pool.negatives, 0)):
            per_band = ep.rows_per_band(rows, sets)
            mass = {weight: 0.0 for weight in WEIGHTS}
            for row in rows:
                if not row.is_set and row.weight in mass:
                    mass[row.weight] += ep.BAND_ODDS[row.weight] / per_band[row.weight]
            mass[1] += sets * ep.BAND_ODDS[1] / per_band[1]
            for weight in WEIGHTS:
                assert mass[weight] == pytest.approx(step ** (weight - 1)), (name, weight, mass)

    def test_the_per_row_chances_are_printed(self, pool):
        """Every slot's per-row chance, band by band, for both sides; run with `-s` to read them."""
        lines = []
        for slot in SLOTS:
            per = chances(pool, slot)
            for name in ("benefit", "drawback"):
                cells = []
                for weight in WEIGHTS:
                    values = per[name][weight]
                    cells.append(f"w{weight} {len(values):3d} rows {100 * min(values):.3f}-{100 * max(values):.3f}%"
                                 if values else f"w{weight}   0 rows")
                flat = 1.0 / sum(len(v) for v in per[name].values())
                worst = max(max(v) for v in per[name].values() if v) / flat
                lines.append(f"{slot:9} {name:8} " + " | ".join(cells) + f" | worst {worst:.2f} x flat")
        print("\nPER-ROW CHANCES (generic rows; a drawback's overall)\n" + "\n".join(lines))
        assert len(lines) == 2 * len(SLOTS)


class TestEverySlotCanPayForEveryPairAPieceHolds:
    """A drawback is never milder than its benefit (the owner, 2026-09-07: "A NEGATIVE IS NEVER MILDER THAN THE
    POSITIVE IT IS PAIRED WITH"), and a drop offers a benefit only while a drawback at or below its weight is left. So
    a slot with fewer than four weight 1 drawbacks could not offer a fourth weight 1 benefit on a Cataclysmic piece,
    and that piece would be drawn from the other weights more often than designed. The coordinating session ruled on
    2026-12-17 that every slot holds enough at every weight that this never happens, except Weapon, held at three
    (`DRAWBACK_FLOOR_BELOW_PAIRS`), and that no drawback is ever drawn above its benefit to make up for a slot that
    does not."""

    def test_a_piece_holds_four_pairs(self):
        assert PAIRS_PER_PIECE == 4, (
            f"a piece now holds {PAIRS_PER_PIECE} enchantment pairs. Each slot needs that many drawbacks at weight 1 "
            f"(see the test below); check the counts it prints before changing this.")

    @pytest.mark.parametrize("slot", SLOTS)
    def test_every_band_has_as_many_drawbacks_at_or_below_it_as_a_piece_has_pairs(self, sides, slot):
        drawbacks = next(rows for name, rows, _ in sides if name == "drawback")
        found = counts_for(drawbacks, slot)
        at_or_below = {weight: sum(found[w] for w in WEIGHTS if w <= weight) for weight in WEIGHTS}
        print(f"\nDRAWBACKS AT OR BELOW EACH WEIGHT on a {slot}: {at_or_below}")
        floor = DRAWBACK_FLOOR_BELOW_PAIRS.get(slot, PAIRS_PER_PIECE)
        short = {weight: count for weight, count in at_or_below.items() if count < floor}
        assert not short, (
            f"on a {slot} only {short} ordinary drawbacks are written at or below those weights, and it must hold "
            f"{floor} (a piece holds {PAIRS_PER_PIECE} pairs), so a {slot} cannot always offer a benefit of that "
            f"weight. Place another existing drawback there by what it hurts (`FLOOR_SLOTS` in "
            f"tools/enchantment_slots.py).")

    def test_only_the_ruled_slot_is_held_below_a_pieces_pairs(self):
        """The exception is the ruled one and no wider: a slot added here needs a ruling of its own."""
        assert DRAWBACK_FLOOR_BELOW_PAIRS == {"Weapon": 3}


class TestNoRowRepeatsFarMoreThanItsShare:
    """Issue #1458's repetition bound, on the row weights."""

    @pytest.mark.parametrize("slot", REPETITION_SLOTS)
    def test_no_row_carries_more_than_twice_its_flat_share(self, pool, slot):
        """A row's flat share is one over the number of generic rows on its side on this slot. Before the
        redistribution of 2026-09-08 the worst benefit row sat at 9.06 times flat."""
        for name, bands in chances(pool, slot).items():
            values = [(chance, weight) for weight in WEIGHTS for chance in bands[weight]]
            flat = 1.0 / len(values)
            chance, weight = max(values)
            assert chance / flat <= REPETITION_CEILING, (
                f"on a {slot} one weight {weight} {name} row is drawn {chance / flat:.2f} times as often as it would "
                f"be if every {name} row were equally likely, over the ceiling of {REPETITION_CEILING}.")
