"""Every scale source the generator knows is named by an effect row, or is listed
here as built ahead of its row on purpose.

WHY THIS EXISTS. Issue #1988. A scale source is the other half of the same
vocabulary as a condition: a condition decides WHETHER a bonus applies and a
scale source decides HOW BIG it is, both are read out of the same two tables by
the same generator, and both are cheap to add ahead of the data row that needs
them. `tools/tests/test_every_condition_has_a_row_or_is_listed_as_built_ahead.py`
has held the condition half since issue #1650. Nothing held this half.

WHAT THAT COST. On 2026-09-18 two scale sources landed with no row naming them,
`metres_to_target` and `seconds_stationary` -- the first time the project had
had any. Their rows followed the same day, so nothing shipped wrong, but that
was a schedule rather than a check: the condition half of the very same change
was caught by the existing check and had to list four names, and the scale half
was noticed only because somebody looked.

WHY A SEPARATE FILE RATHER THAN ONE FILE READING BOTH COLUMNS. Issue #1988 asked
for that to be decided rather than assumed. Two files, because this repository
names a test file after the invariant it holds, and a failure should name the
vocabulary that is wrong without the reader having to work out which half fired.
The condition file also carries a long comment history of measurements about
conditions; folding scales into it would put two histories under one heading.
The duplicated part is about fifteen lines of reader.

IMPORTED, NOT GREPPED. `SCALES` is a dict whose keys are the names. A pattern
reading snake_case words out of the file's text also collects stat names and
sentence fragments from the comments beside them, which is how a count of 33 was
once reported for a dict of 20 on the condition side.

THE CONTROL. `debuffs_carried` is named by fifteen effect rows. If it ever reads
as unused, the reader is broken and the rest of this file means nothing.

THE BUILT-AHEAD LIST STARTS EMPTY, AND THAT MAKES ONE TEST HERE VACUOUS TODAY.
`test_the_built_ahead_list_holds_nothing_a_row_now_names` passes over an empty
set without reading anything. It is here because the list will not stay empty:
the moment somebody lands a scale source ahead of its row they add a name, and
that test is what makes them take it out again when the row arrives. The test
that is doing work today is
`test_every_scale_source_is_named_by_a_row_or_listed_as_built_ahead`.

IT DID NOT STAY EMPTY FOR LONG. On 2026-09-23 the two combat clocks of issue
#1815 were listed, and left it with their rows in the same change; three more
scales from the same issue followed them.
"""

from __future__ import annotations

import csv
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

import generate_datatables as gen  # noqa: E402

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
EFFECT_TABLES = (REPO_ROOT / "game" / "Data" / "EnchantmentEffects.csv",
                 REPO_ROOT / "game" / "Data" / "PassiveEffects.csv")

#: Scale sources the generator knows that no effect row names today, each with
#: why it was landed ahead of its row.
#:
#: EMPTY, AND MEASURED EMPTY. On `origin/development` at `0e606610`, 2026-09-18:
#: 16 scale sources, 16 named by a row, none unnamed. The two that had no row
#: earlier that day, `metres_to_target` and `seconds_stationary`, gained theirs
#: with the thirteen enchantment rows.
#:
#: TWO JOINED ON 2026-09-23, the combat clocks for issue #1815, and LEFT with
#: their rows in the same change. THREE MORE JOINED THE SAME DAY for issue
#: #1815's section C, and left with theirs.
#:
#: ONE JOINED ON 2026-09-23 for issue #1833, `own_stacks`, landed as an
#: engine change ahead of its seven rows, which wait for the design workbook
#: and take it off this list.
#: AND ONE ON 2026-09-23 for issue #1686, `auras_held`, which LEFT with its
#: row, "Take 5%-15% more damage per active aura", in issue #1686's first
#: window.
#:
#: AND `class_points_spent` JOINED THE SAME DAY for issue #1686's second
#: window. Its three rows wait for the design workbook and it leaves with them.
#:
#: `own_stacks` LEFT on 2026-09-24 with its seven enchantments, issue #1833.
#:
#: `consecutive_hits` JOINED on 2026-09-24 for issue #1833's phase 2, as an
#: engine commit ahead of its rows' commit on the same branch, and LEFT with
#: those rows.
#:
#: `run_kills` and `character_kills` JOINED on 2026-09-25 for issue #1833's
#: kill counter, as an engine commit ahead of the rows. `run_kills` leaves with
#: its rows' commit on the same branch. `character_kills` stays until window B,
#: which adds the column that rolls a step with the value that its one sentence
#: needs: "You lose 1-4% max resistances for every 100,000 - 500,000 kills".
#: `run_kills` LEFT with its three rows, issue #1833.
#:
#: `weapon_kills` JOINED on 2026-09-25 for the kill counter's window B, as an
#: engine commit ahead of its row, "This weapon has 5-20% more damage for every
#: 100,000-500,000 kills", and leaves with it; so does `character_kills`.
#: `weapon_kills` and `character_kills` LEFT with their rows, issue #1833.
#:
#: `minion_seconds_active` JOINED on 2026-09-25 for deployable Part 2, as an
#: engine commit ahead of its two rows, and leaves with them.
#: `minion_seconds_active` LEFT with its two rows, issue #1833.
#: `deployables_active` JOINED the same day for deployable Part 3, and leaves
#: with its row.
#: `deployables_active` LEFT with its row, issue #1833.
#: FOUR JOINED ON 2026-09-30 for issue #1833 group C part 3c, built ahead of
#: their rows while the design workbook is with another session, and leave with
#: them.
#: THE FOUR LEFT with their rows, issue #1833, and the list is empty again.
#: TWO JOINED ON 2026-10-07, `traps_active` and `gadgets_active`, ruled that
#: day and built ahead of their rows while the design workbook is with another
#: session. `docs/DECISIONS.md` of that day gives the three sentences they are
#: for and the shape of each row. Each leaves with its rows.
#: THE TWO LEFT with their three rows, issue #2284, and the list is empty again.
#: ONE JOINED THE SAME DAY, `seconds_leeching`, for "While leeching,
#: reduce your max resistances by 1%-3% per second", on the same terms. It leaves
#: with its row.
#: IT LEFT with its row, issue #1833, and the list is empty again.
#: ONE JOINED ON 2026-10-08, `share_of_range_moved`, ruled that day for
#: "Charge skills deal 30%-60% bonus damage proportional to distance traveled"
#: and built ahead of its two rows while the design workbook is with another
#: session. `docs/DECISIONS.md` of that day gives the shape of each row. It
#: leaves with them, and `EXPECTED_NAMED_BY_A_ROW` below moves then and not
#: before.
#: IT LEFT with its two rows, issue #1833, and the list is empty again.
#: ONE JOINED ON 2026-10-17, `enemies_in_reach_while_own_stack`, ruled by the
#: project owner that day for Warlord's Will's ten-piece bonus, "This bonus
#: scales with the number of enemies in the area", and built ahead of its two
#: rows. `docs/DECISIONS.md` of that day gives the shape of each row. It leaves
#: with them.
#: IT LEFT with its two rows on 2026-10-18, in the layer above its mechanism in
#: the same build window, and the list is empty again.
#: ONE JOINED ON 2026-11-24, `increased_movement_speed`, for the Ravager tree
#: rework's Relentless, "you gain 1% increased Attack Speed for every 2%
#: increased Movement Speed you have", built ahead of its row while the design
#: workbook is with the session writing the rework's rows. It leaves with that
#: row, and `EXPECTED_NAMED_BY_A_ROW` below moves then and not before.
#: IT LEFT THE SAME DAY with that row, and in the same change `damage_reduction`
#: JOINED, NOT BUILT AHEAD BUT LEFT BEHIND: its one row was the Ravager's Weight
#: Against Them, "+1% increased Attack Damage for every 2% of Damage Reduction you
#: have", which the rework replaced with Thronged. The engine still reads the
#: scale, and a row may name it again. So `EXPECTED_NAMED_BY_A_ROW` does not
#: move: one name gained its row and one lost its only one.
#: AND `class_resource_spent_recently` JOINED ON 2026-12-03, LEFT BEHIND as
#: `damage_reduction` was: its one row was Hot Deploy's, "for every 10 Fervour
#: spent in the last 5 seconds", which the Saboteur rework's slice (b) moved to
#: `gadget_reserved_fervour`. Kept, not deleted, by the coordinating session's
#: ruling of that day. `EXPECTED_NAMED_BY_A_ROW` does not move: one name lost its
#: only row and the new one gained it.
#: AND `skills_ready` JOINED ON 2026-12-18, BUILT AHEAD: "for each of your skills
#: that is ready to use", the new-code drawbacks' slice 3 (D2-6), which the
#: coordinating session had built and tested with hand-built pool actions and no
#: workbook rows. Its row lands in the one workbook slice that carries all
#: fourteen new-code drawbacks, and it leaves with that row.
#: AND `minions_held_besides_devices` JOINED ON 2026-12-22, BUILT AHEAD: "for
#: each minion you have, not counting traps and gadgets", the Ritualist's eight
#: nodes and options (the owner's answer of 2026-12-21 to question 7 of the
#: Saboteur's changes). IT LEFT with their rows on the same branch.
BUILT_AHEAD_OF_THEIR_ROWS: set[str] = {"damage_reduction", "class_resource_spent_recently", "skills_ready"}

#: A scale source many effect rows name. The control.
KNOWN_USED = "debuffs_carried"

#: What the control expects to find, so a reader that returns a handful of names
#: rather than all of them is caught as well as one that returns none.
#: Measured with the figures above: 16 of 16 named.
#:
#: AND 17 OF 17 ON 2026-09-18, when `max_health` was added for
#: `Ravager_keystone_a_kC` Weight Bearing -- "1 Armor for every 10 maximum
#: health you have". It is named by that node's row in the same change that adds
#: it, so it never needed a place on the built-ahead list.
#:
#: AND 19 OF 19 ON 2026-09-23, when the two combat clocks of issue #1815 gained
#: their rows: `seconds_in_combat` and `seconds_out_of_combat`.
#:
#: AND 22 OF 22 THE SAME DAY, when section C's three gained their rows:
#: `target_debuffs`, `buffs_held` and `mana_held_percent`.
#:
#: AND 23 OF 23 THE SAME DAY, when `auras_held` gained its row for issue #1686.
#:
#: AND 24 OF 24 WHEN `class_points_spent` GAINED ITS ROWS, issue #1686.
#:
#: AND 25 OF 25 WHEN `own_stacks` GAINED ITS TEN ROWS, issue #1833.
#:
#: AND 26 OF 26 WHEN `consecutive_hits` GAINED ITS FOUR ROWS, issue #1833.
#:
#: AND 27 OF 27 WHEN `run_kills` GAINED ITS THREE ROWS, issue #1833.
#:
#: AND 29 OF 29 WHEN `weapon_kills` AND `character_kills` GAINED THEIR ROWS, issue #1833.
#:
#: AND 30 OF 30 WHEN `minion_seconds_active` GAINED ITS TWO ROWS, issue #1833.
#:
#: AND 31 OF 31 WHEN `deployables_active` GAINED ITS ROW, issue #1833.
#: AND 35 SINCE THE SCALES OF ISSUE #1833 GROUP C PART 3c,
#: from 31: seconds_on_floor, floors_cleared, armor and
#: cataclysm_bosses_defeated.
#:
#: AND 36 WHEN `leech_pools_in_flight` ARRIVED WITH ITS ROW, 2026-10-07, for
#: Starvation's six-piece bonus.
#:
#: AND 38 WHEN `traps_active` AND `gadgets_active` GAINED THEIR THREE ROWS,
#: issue #2284, 2026-10-07.
#:
#: AND 39 WHEN `seconds_leeching` GAINED ITS ROW, issue #1833.
#:
#: AND 40 WHEN `share_of_range_moved` GAINED ITS TWO ROWS, issue #1833.
#:
#: AND 41 WHEN `enemies_in_reach_while_own_stack` GAINED ITS TWO ROWS, 2026-10-18,
#: for Warlord's Will's ten-piece bonus.
#:
#: AND 42 WHEN `enemies_in_siphon` GAINED ITS ROWS, 2026-11-25, for the Soul
#: Collector's Siphon (the Death trees' slice C2).
#:
#: AND 43 WHEN `fervour_thresholds_reached` GAINED ITS TWO ROWS, 2026-11-25, for
#: the Soul Collector's Steady Count (the Death trees' slice C3d).
#:
#: AND 44 WHEN `seconds_poisoned_by_you` GAINED ITS FIVE ROWS, 2026-11-25, for
#: the Shadow's Festering (the Death trees' slice C6b4).
#:
#: AND 45 WHEN `fervour_overflow_stacks` GAINED ITS ROW, 2026-11-25, for the
#: Soul Collector's Overflow (the Death trees' slice C6c).
#:
#: AND 48 WHEN THE WAR LINE MET THE DEATH LINE (the Death trees' bundle 3 merge,
#: 2026-11-25), whose three arrived on the War line the same day:
#: `max_class_resource` and `block_chance` with the War vow options' second
#: slice (Unbridled and Titan, and Bastion), and `current_health` with the
#: third slice's second half, V3b (Colossus Eternal).
#:
#: AND 49 WHEN `minions_near_the_minion` WAS ADDED WITH ITS ROW, 2026-11-26, for
#: the Necromancer's Close Packed (the finishing of the Death Cataclysm, slice
#: C). Swollen's `minion_seconds_active` was already named by two enchantment rows.
#:
#: AND 50 WHEN SLICE D JOINED THE DEATH FINISH BUNDLE (2026-11-26): `remains_in_reach`, Mantle of Bone's armour for each
#: of your own remains within 6 metres.
#:
#: AND 51 WHEN SLICE B JOINED THE DEATH FINISH BUNDLE (2026-11-26): `minion_kinds_beyond_the_first`, the
#: Necromancer's Motley Host.
#: AND 57 WHEN THE WAR TREES' ENGINE SLICE E1 JOINED (2026-11-27): its six new scales, each named by one of its rows --
#: `bleeding_enemies_in_reach`, `class_resource_held_percent`, `target_health_missing`, `increased_max_health`,
#: `enemies_struck_recently` and `enemies_that_struck_you_recently`. 58 sources; `damage_reduction` is still the one
#: no row names.
#: AND 58 WHEN ENGINE SLICE E3 JOINED (2026-11-27): `max_health_from_other_sources`, Colossus's (R3), and 59 with
#: `combat_seconds_held`, Grinding Advance's. 60 sources.
#: AND 68 WHEN THE WAR TREES' WINDOW 2 JOINED (2026-11-28): its nine new scales, each named by a Saboteur row --
#: `class_resource_spent_recently`, `class_resource_above_half`, `evasion`, `evasion_before_removal`,
#: `trap_kinds_active`, `player_seconds_stationary`, `gadget_empowered_fervour`, `gadget_overclock_fervour` and
#: `traps_maximum_fervour_could_hold`. 69 sources; `damage_reduction` is still the one no row names.
#: STILL 68 AFTER THE SABOTEUR REWORK'S SLICE (b) (2026-12-03): `gadget_reserved_fervour` arrived with Hot Deploy's row
#: and `class_resource_spent_recently` lost it. 70 sources; those two are the ones no row names.
#: AND 69 WITH THE OWNER'S RITUALIST TREE EDIT (2026-12-20): `energy_shield_before_removal`, For the Horde's. 72 sources;
#: those two and one more are the ones no row names.
#: AND 67 WITH THE OWNER'S BERSERKER TREE EDIT (2026-12-21): `class_resource_held_percent` and `increased_max_health` lost
#: their last rows, Thick Skin's and Iron Will's, and were removed from the game with them. 70 sources.
#: AND 68 WITH THE OWNER'S SABOTEUR TREE EDIT (2026-12-21): `minions_held_besides_devices`, the Ritualist's eight nodes and
#: options. `minions_held` keeps the Necromancer's rows, so none lost its last. 71 sources.
#: AND 69 WITH THE SINGULARITY'S TREE, STAGE 2 (2026-12-22): `target_neighbours`, Packed Tight's and Bone on Bone's.
#: AND 70 WITH THE RAVAGER'S SIX NEW CAPSTONE OPTIONS (2026-12-22): `metres_moved_since_melee_attack`, Headlong's, and
#: `armour_taken_from_enemies`, Rendering Blows'. 73 sources; none lost its last row.
#: AND 71 WITH BOTH, in the joined branch.
#: AND 72 WITH THE SINGULARITY'S STAGE 3 (2026-12-22): `percent_nearer_the_centre_of_area`, Heavy Centre's.
#: AND 74 WITH THE AVATAR OF MADNESS' STEP 1 (the same day): `mad_enemies_near` and `target_madness_stacks`.
#: AND 76 WITH THE MAW'S BELLY (the same day): `meals_held` and `meals_digested_by_ultimate`.
EXPECTED_NAMED_BY_A_ROW = 76


def scales_named_by_a_row() -> set[str]:
    used: set[str] = set()
    for table in EFFECT_TABLES:
        with table.open(newline="", encoding="utf-8") as handle:
            for row in csv.DictReader(handle):
                name = (row.get("Scale") or "").strip().lower()
                if name:
                    used.add(name)
    return used


def test_the_reader_sees_a_scale_source_that_rows_do_name() -> None:
    """The control: a reader finding nothing would make every name look unused."""
    assert KNOWN_USED in gen.SCALES, f"{KNOWN_USED} is no longer a scale source"
    assert KNOWN_USED in scales_named_by_a_row(), (
        f"{KNOWN_USED} is named by effect rows and was not read as used; the "
        f"reader is broken, so the check below cannot be trusted")


def test_the_reader_finds_the_measured_number_of_used_names() -> None:
    """A reader that returns SOME names passes the control above and still hides
    most of the vocabulary. This says how many it should find."""
    named = set(gen.SCALES) & scales_named_by_a_row()
    assert len(named) == EXPECTED_NAMED_BY_A_ROW, (
        f"{len(named)} of the generator's {len(gen.SCALES)} scale sources are "
        f"named by a row, and {EXPECTED_NAMED_BY_A_ROW} were measured. If a row "
        f"was added or removed on purpose, move this number with it; if not, "
        f"the reader or the tables changed underneath this file.")


def test_every_scale_source_is_named_by_a_row_or_listed_as_built_ahead() -> None:
    unused = set(gen.SCALES) - scales_named_by_a_row()
    forgotten = unused - BUILT_AHEAD_OF_THEIR_ROWS
    assert not forgotten, (
        f"no row in EnchantmentEffects.csv or PassiveEffects.csv names "
        f"{sorted(forgotten)}. A scale source nothing names cannot be reached in "
        f"play. Author its row, or add the name to BUILT_AHEAD_OF_THEIR_ROWS in "
        f"this file with the reason it landed first. Issue #1988.")


def test_the_built_ahead_list_holds_nothing_a_row_now_names() -> None:
    """A name that gained its row must leave the list, or the list rots."""
    now_used = BUILT_AHEAD_OF_THEIR_ROWS & scales_named_by_a_row()
    assert not now_used, (
        f"{sorted(now_used)} are listed as built ahead of their rows and a row "
        f"now names them; delete them from BUILT_AHEAD_OF_THEIR_ROWS.")
    unknown = BUILT_AHEAD_OF_THEIR_ROWS - set(gen.SCALES)
    assert not unknown, (
        f"{sorted(unknown)} are listed here and are not scale sources the "
        f"generator knows; delete them from BUILT_AHEAD_OF_THEIR_ROWS.")
