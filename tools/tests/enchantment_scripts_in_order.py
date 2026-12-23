"""The skill enchantment scripts that append rows to the design workbook, in the order they wrote it.

WHY. Each script's test compares a round trip with the workbook as that script found it, so every script that wrote
after it has to be taken out of a copy first, the latest first: a script appends its rows after the last ones there.
Until 2026-12-10 each test listed the later scripts itself, so a new script meant the same edit in thirteen files
(the earlier scripts' tests and `without_the_war_trees_rows.py`) and a rewritten docstring in each.

A NEW SCRIPT GOES AT THE END OF `APPEND_ORDER`, and nowhere else. Its own test calls `take_out_after` like the others,
and `test_enchantment_scripts_in_order.py` fails until the script is listed, and fails if the list's order is not the
order of the rows in the workbook.

THE WORK IS DONE ONCE PER TEST SESSION, since 2026-12-11. Until then every script's test walked the chain itself, so
the earliest script's test took 16 later scripts out of its own copy, the next one 15, and so on: 138.5 seconds of the
fast suite, measured on `7fbb10385`, growing by about 0.85 seconds for every earlier script each time a script was
added. `take_out_after` now walks the chain once for a given workbook, latest first, keeps the workbook as each script
found it, and gives later callers a byte copy. `take_out_once` does the same for one script's own `take_out`, which a
test file's `taken_out` fixture ran once per test. THE RESULT IS THE SAME WORKBOOK: the same `take_out` calls on the
same contents in the same order, kept only for a workbook whose bytes match; any other workbook is worked on afresh.
A `take_out` that refuses is not kept, so it refuses every time.

ONLY THREE SCRIPTS' TESTS RUN THE ROUND TRIP, since 2026-12-11, by the owner's choice recorded in `docs/DECISIONS.md`
that day (the workbook-script tests): the two in `SHARED_PLANNERS`, whose planners the later scripts import, and the
NEWEST, which is the last script in `APPEND_ORDER`. Every other script's test keeps only the check that the
repository's workbook already holds its rows. A NEW SCRIPT AT THE END OF THE LIST BECOMES THE NEWEST, and in the same
pull request the script that was newest before it loses its round trip:
`test_only_the_shared_scripts_and_the_newest_keep_their_round_trip` fails until it has. The shared scripts' tests
still take every later script out of a copy, so every listed script's `take_out` still runs each session.
"""

from __future__ import annotations

import hashlib
import importlib
import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

#: Module names in `tools/`, the earliest first.
APPEND_ORDER = (
    "apply_skill_enchantments_2026_12_04",
    "apply_death_skill_enchantments_slice1_2026_12_05",
    "apply_death_skill_enchantments_slice2_2026_12_05",
    "apply_shotgun_enchantments_2026_12_05",
    "apply_siege_bolt_end_burst_2026_12_06",
    "apply_conflagration_burn_count_2026_12_06",
    "apply_none_spared_kill_throws_2026_12_09",
    "apply_war_skill_enchantments_batch1_2026_12_09",
    "apply_skill_enchantments_batch2_2026_12_09",
    "apply_skirmish_split_2026_12_09",
    "apply_skill_enchantments_batch3_2026_12_09",
    "apply_thrown_mine_2026_12_10",
    "apply_shield_bash_throw_2026_12_09",
    "apply_ballista_fan_2026_12_10",
    "apply_earthquake_star_2026_12_10",
    "apply_flaying_lash_echo_2026_12_10",
    "apply_rending_strike_line_2026_12_11",
    "apply_code_built_rows_2026_12_11",
    "apply_thrown_axe_gravepoint_emberhaul_2026_12_12",
    "apply_bolas_spirits_echo_2026_12_12",
    "apply_recoil_reaping_groundbreaker_2026_12_12",
    "apply_warcry_gallows_carom_2026_12_12",
    "apply_cleave_cinder_veilstep_2026_12_13",
    "apply_plough_plunge_swing_2026_12_13",
    "apply_imp_snare_reaping_2026_12_13",
    "apply_orbit_ring_sink_2026_12_13",
    "apply_skip_held_bank_2026_12_13",
    "apply_data_only_skill_enchantments_2026_12_14",
    "apply_code_built_rows_batch2_2026_12_14",
    "apply_demonic_data_only_enchantments_2026_12_14",
    "apply_code_built_rows_batch3_2026_12_14",
    "apply_bolt_turret_fan_2026_12_14",
    "apply_code_built_rows_batch4_2026_12_14",
    "apply_code_built_rows_batch5_2026_12_16",
    "apply_code_built_rows_batch6_2026_12_17",
    "apply_data_only_drawbacks_2026_12_18",
    "apply_code_built_rows_batch7_2026_12_18",
    "apply_molten_cleave_line_across_arc_2026_12_18",
    "apply_pale_vault_fissure_2026_12_19",
    "apply_code_built_rows_batch8_2026_12_19",
    "apply_code_built_rows_batch9_2026_12_19",
    "apply_code_built_rows_batch10_2026_12_19",
    "apply_code_built_rows_batch11_2026_12_20",
    "apply_code_built_rows_batch12_2026_12_21",
    "apply_code_built_rows_batch13_2026_12_21",
    "apply_code_built_rows_batch14_2026_12_22",
    "apply_void_skill_enchantments_batch1_2026_12_23",
)

#: The scripts whose planners later scripts import: `_Plan`, `RulingError` and `take_out_rows` from the first,
#: `SkillEnchantment`, `_enchantments` and `_effects` from the second. Their tests keep the whole round trip.
SHARED_PLANNERS = (
    "apply_skill_enchantments_2026_12_04",
    "apply_death_skill_enchantments_slice1_2026_12_05",
)


def keeps_its_round_trip(name: str) -> bool:
    """Whether the test of the script `name` runs it on a copy: a shared one's does, and the newest's."""
    return name in SHARED_PLANNERS or name == APPEND_ORDER[-1]


def the_test_file(name: str) -> pathlib.Path:
    """The test file of the script `name`: its module name without the date, `test_` in front."""
    stem = re.sub(r"_\d{4}_\d{2}_\d{2}$", "", name)
    return REPO_ROOT / "tools" / "tests" / f"test_{stem}.py"


def after(name: str | None) -> tuple[str, ...]:
    """The scripts that wrote after `name`, the latest first; every one of them for None."""
    later = APPEND_ORDER if name is None else APPEND_ORDER[APPEND_ORDER.index(name) + 1:]
    return tuple(reversed(later))


#: The workbook as each script found it, by the SHA-256 of the workbook the chain was walked from, then by the script's
#: name (None for the workbook with every script taken out). Filled by `take_out_after` only as far as a caller asked.
_FOUND_BY: dict[str, dict[str | None, bytes]] = {}

#: A workbook's bytes after one script's own `take_out`, by the script's name and the SHA-256 of the bytes before.
_TAKEN_OUT: dict[tuple[str, str], bytes] = {}


def _digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def take_out_after(name: str | None, workbook: pathlib.Path) -> None:
    """Take every script that wrote after `name` out of `workbook`, the latest first, by each script's own `take_out`,
    which refuses a copy that does not hold what it wrote. None takes every one out.

    Each stage of the chain is worked out once per test session for a workbook's contents and kept: a later call for
    the same contents goes on from the deepest stage kept rather than from the start, and a call that needs no new
    stage only writes the kept one over `workbook`."""
    before = workbook.read_bytes()
    stages = _FOUND_BY.setdefault(_digest(before), {APPEND_ORDER[-1]: before})
    if name not in stages:
        # The deepest stage kept so far, and the scripts still to take out to reach `name`, the latest first.
        deepest = min((APPEND_ORDER.index(each) for each in stages if each is not None), default=len(APPEND_ORDER) - 1)
        workbook.write_bytes(stages[APPEND_ORDER[deepest]])
        for index in range(deepest, -1, -1):
            if APPEND_ORDER[index] == name:
                break
            importlib.import_module(APPEND_ORDER[index]).take_out(workbook)
            stages[APPEND_ORDER[index - 1] if index else None] = workbook.read_bytes()
    workbook.write_bytes(stages[name])


def take_out_once(script, workbook: pathlib.Path) -> None:
    """`script.take_out(workbook)`, done once per test session for each contents and copied after that."""
    before = workbook.read_bytes()
    key = (script.__name__, _digest(before))
    if key not in _TAKEN_OUT:
        script.take_out(workbook)
        _TAKEN_OUT[key] = workbook.read_bytes()
        return
    workbook.write_bytes(_TAKEN_OUT[key])
