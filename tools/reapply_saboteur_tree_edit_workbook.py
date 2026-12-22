"""Write the Saboteur tree edit of 2026-12-21 into the design workbook: its rows, the Ritualist's, and two enchantments.

    python tools/reapply_saboteur_tree_edit_workbook.py
    python tools/reapply_saboteur_tree_edit_workbook.py --check
    python tools/reapply_saboteur_tree_edit_workbook.py --workbook <copy.xlsx> --no-generate

THE OWNER APPROVED THE CHANGES TO THE SABOTEUR'S TREE ON 2026-12-21 ("saboteur changes look good to me."), with the
recommended answer to each of the proposal's seven questions. The sentences are in `docs/Saboteur_Class_Tree_Final.json` and
`docs/Ritualist_Class_Tree_Final.json`, and `docs/DECISIONS.md` has the record. Each node or capstone option below is
rewritten only when it holds exactly the rows it held before (its `before`), left alone when it already holds the new rows,
and refused otherwise. Precision Placement, Reinforced Housing, Bolted Together, Jury Rigged, Overcautious, Scattershot and
the Saboteur's Fervour changed their sentences, most of them the game's code as well, and not their rows, so none of them has
an entry.

THE RITUALIST'S EIGHT NODES AND OPTIONS that grow with "each minion you have" no longer count traps and gadgets (question 7):
their rows keep their figures and take another scale, `minions_held_besides_devices`.

AND TWO ENCHANTMENTS. "When a trap is triggered near an active gadget, the gadget fires an immediate bonus shot at the
triggering enemy": the action it shares with Synchronized now reaches every gadget, so it takes Synchronized's limit, once a
second, and says so. "Triggered traps have a 25%-50% chance to reset and rearm instead of being consumed": every trap that is
kept waits 3 seconds since this edit, and the sentence says so too (accepted by the coordinating session on 2026-12-22). A
sentence stands in two cells, the Enchantments sheet's and its row's in the Enchantment Effects sheet, and the first one's
limit in a third, the row's Trigger Cooldown. Both rows keep their names, which are built from the first 48 characters. ALL
THREE SHEETS ARE WRITTEN IN ONE SAVE.

A NEW ROW COMES AFTER THE NODE'S OLD ONES, because Unreal tests read the older rows by their number.

THE WORKBOOK CANNOT BE MERGED, so this script is how the change reaches it. It uses the machinery of
`tools/reapply_death_trees_workbook.py` (`plan_effects` with `any_tree`, as `tools/reapply_berserker_tree_edit_workbook.py`
does), checks by reading the workbook back that no other sheet or cell moved, and `--check` writes nothing and exits 1
when something would be written.

AFTERWARDS the DataTable assets need the editor step,
`python tools/run_editor_python.py tools/generate_datatable_assets.py`.
"""

from __future__ import annotations

import argparse
import dataclasses
import pathlib
import subprocess
import sys

import openpyxl

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import reapply_death_trees_workbook as base  # noqa: E402

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"
GENERATOR = REPO_ROOT / "tools" / "generate_datatables.py"

ReapplyError = base.ReapplyError
R = base.R
A = base.A
Node = base.Node
damage = base.damage
SAB = "Saboteur_"
RIT = "Ritualist_"

#: What names a player's traps, and what names their gadgets.
TRAP = "Type.Trap"
GADGET = "Type.Gadget"
#: "For each trap you have active", "for each gadget you have active".
EACH_TRAP = dict(scale="traps_active", step=1)
EACH_GADGET = dict(scale="gadgets_active", step=1)
#: "For each minion you have", traps and gadgets among them; and "for each minion you have, not counting traps and gadgets".
EACH_MINION = dict(scale=base.MINIONS, step=1)
EACH_MINION_BESIDES_DEVICES = dict(scale="minions_held_besides_devices", step=1)

#: "The copy reserves 1 Fervour and lasts 4 seconds": the action's Value is the seconds, and the engine holds the reserve.
COPY_SECONDS = 4
#: "No more than once a second", three sentences and the enchantment's.
ONCE_A_SECOND = 1
#: "Within 10 metres of your traps or gadgets".
WHERE_THEY_FALL_METRES = 10
#: "Once every 3 seconds" and "for 8% more damage per point".
COORDINATED_STRIKE_SECONDS = 3
COORDINATED_STRIKE_PERCENT = 8
#: "Up to 5", the gadgets that Efficient Design and Combat Engineer count.
MOST_GADGETS_COUNTED = 5
#: "Up to 10", the traps that Volatile Casing counts.
MOST_TRAPS_COUNTED = 10


def _symbiosis(stats: tuple) -> tuple:
    """Symbiosis' "+2% per point for each second ... up to a maximum of 20 seconds" on each of `stats`."""
    return tuple(R(stat, "increased", 2, tags=GADGET, scale="minion_seconds_active", step=1, cap=20) for stat in stats)


def _persistent(stats: tuple) -> tuple:
    """Persistent Systems' "Gadgets that survive for 20 seconds gain a permanent +10% damage stack" on each of `stats`."""
    return tuple(R(stat, "increased", 10, tags=GADGET, scale="minion_seconds_active", step=20, cap=1, min_points=4)
                 for stat in stats)


def _steady(value: float) -> tuple:
    """Steady Power's two rows of damage for each point of Fervour above half, at `value` a point."""
    return damage("increased", value, tags=GADGET, scale="class_resource_above_half", step=1)


_REGENERATES = R("gadget_regen_percent_above_half", "flat", 1.5)
_STEADY_RESERVE = R("gadget_extra_reserve", "flat", 2, min_points=1)
_NEAREST_TRAP_GOES_OFF = A("trigger_traps_nearby", 30, event="gadget_destroyed", cap=1, min_points=1)
_ALL_GADGETS_STRIKE = R("coordinated_strike_all_gadgets", "flat", 1, min_points=4)
_MORE_FROM_ALL_TRAPS = R("minion_damage", "increased", 15, tags=TRAP, cond="target_carries_cripple", min_points=4)
_GADGET_HEALTH = R("minion_health", "increased", 8, tags=GADGET)
_TINKERERS_DAMAGE = damage("increased", 3, tags=GADGET)
_RESERVE_FOR_EACH_GADGET = R("minion_reserve_percent_less", "flat", 1, tags=GADGET, **EACH_GADGET)
_TRIGGER_RADIUS = R("trap_trigger_radius", "increased", 10)


def _slow(percent: float) -> base.Row:
    """Pressure Sensitive's slow on the enemy that sets a trap off, for 2 seconds."""
    return A("slow_for_seconds", percent, event="trap_triggered", tags=TRAP, stack_seconds=2)


#: Each node and capstone option of the Saboteur's tree this edit rewrites, with the rows it held before. In the order of the
#: lines of the page the owner approved.
SABOTEUR: tuple[Node, ...] = (
    # 1. SATURATION: evasion for each trap becomes a copy of the last trap for each evaded hit. NO METRES: the copy stands at
    # the player's feet.
    Node(SAB + "basic_trap_qty_003", "Saturation",
         (A("copy_last_trap", COPY_SECONDS, event="dodge", trigger_cooldown=ONCE_A_SECOND),),
         before=((R("evasion", "flat", 5, cap=5, **EACH_TRAP),),)),
    # 2. OVERWHELMING PRESENCE: damage while the pool is full becomes room made by the oldest traps.
    Node(SAB + "keystone_trap_qty", "Overwhelming Presence",
         (R("trap_replaces_oldest_more_percent", "flat", 50),),
         before=((R("minion_damage", "more", 50, tags=TRAP, cond="no_room_for_a_trap"),
                  R("trap_trigger_radius", "more", 100, cond="no_room_for_a_trap")),)),
    # 3. MECHANICAL FAMILIAR.
    Node(SAB + "keystone_gadget_deep_001", "Mechanical Familiar",
         (R("gadgets_evade_with_your_evasion", "flat", 1),),
         before=((R("minion_reserve_percent_less", "flat", 15, tags=GADGET),)
                 + damage("increased", 1, tags=GADGET, scale=base.HELD, step=10)
                 + (R("minion_health", "increased", 5, tags=GADGET, scale=base.HELD, step=10),),)),
    # 4. ARMY OF ONE.
    Node(SAB + "keystone_gadget_deep_002", "Army of One",
         (R("strike_with_gadgets_percent", "flat", 25),),
         before=(damage("increased", 15, **EACH_GADGET)
                 + (R("evasion", "flat", 8, **EACH_GADGET), R("class_resource", "flat", 15, **EACH_GADGET)),)),
    # 5. SYMBIOSIS AND PERSISTENT SYSTEMS: gadget damage as Tinkerer states it, so it reaches the skills a gadget casts as well
    # as a gadget's own blow.
    Node(SAB + "basic_gadget_sus_004", "Symbiosis", _symbiosis(("attack_damage", "spell_damage")),
         before=(_symbiosis(("minion_damage",)),)),
    Node(SAB + "basic_gadget_sus_002", "Persistent Systems",
         (_REGENERATES,) + _persistent(("attack_damage", "spell_damage")),
         before=((_REGENERATES,) + _persistent(("minion_damage",)),)),
    # 6. TRAIL OF WIRE: the last trap placed again, with its whole reserve, becomes one copy of the kind 1 and 7 leave.
    Node(SAB + "capstone_50", "Trail of Wire", (A("copy_last_trap", COPY_SECONDS, event="movement_skill"),), option=1,
         before=((A("place_last_trap_again", 100, event="movement_skill"),),)),
    # 7. WHERE THEY FALL: the same action, by its new name.
    Node(SAB + "capstone_200", "Where They Fall",
         (A("copy_last_trap", COPY_SECONDS, event="kill", event_value=WHERE_THEY_FALL_METRES),), option=1,
         before=((A("copy_last_trap_at_kill", 4, event="kill", event_value=10),),)),
    # 10. COORDINATED STRIKE: every 3 seconds where it was every second.
    Node(SAB + "basic_gadget_deep_002", "Coordinated Strike",
         (A("gadgets_attack_hit_enemy", COORDINATED_STRIKE_PERCENT, event="hit_dealt",
            trigger_cooldown=COORDINATED_STRIKE_SECONDS), _ALL_GADGETS_STRIKE),
         before=((A("gadgets_attack_hit_enemy", 8, event="hit_dealt", trigger_cooldown=1), _ALL_GADGETS_STRIKE),)),
    # 11. SYNCHRONIZED: the shot at most once a second. The trap that a destroyed gadget sets off has no limit.
    Node(SAB + "basic_gadget_mid_003", "Synchronized",
         (A("gadget_fires_at_trap_enemy", 100, event="trap_triggered", trigger_cooldown=ONCE_A_SECOND),
          _NEAREST_TRAP_GOES_OFF),
         before=((A("gadget_fires_at_trap_enemy", 100, event="trap_triggered"), _NEAREST_TRAP_GOES_OFF),)),
    # 12. EFFICIENT DESIGN: at most 5 gadgets counted.
    Node(SAB + "basic_gadget_stem_003", "Efficient Design",
         (dataclasses.replace(_RESERVE_FOR_EACH_GADGET, cap=MOST_GADGETS_COUNTED),),
         before=((_RESERVE_FOR_EACH_GADGET,),)),
    # 14. HAIR TRIGGER: traps armed at once become traps arming at twice the speed.
    Node(SAB + "basic_trunk_001", "Hair Trigger",
         (_TRIGGER_RADIUS, R("trap_arming_speed", "increased", 100, min_points=5)),
         before=((_TRIGGER_RADIUS, R("traps_arm_instantly", "flat", 1, min_points=5)),)),
    # 15. VOLATILE CASING: less arming time for each other trap becomes damage for each trap.
    Node(SAB + "basic_trap_stem_003", "Volatile Casing",
         (R("minion_damage", "increased", 1, tags=TRAP, cap=MOST_TRAPS_COUNTED, **EACH_TRAP),),
         before=((R("trap_arming_seconds_less_per_other_trap", "flat", 0.1),),)),
    # 16. PRESSURE SENSITIVE: 12% a point, so that the sixth still pays under the limit of 80%.
    Node(SAB + "basic_trap_mid_001", "Pressure Sensitive", (_slow(12), _MORE_FROM_ALL_TRAPS),
         before=((_slow(20), _MORE_FROM_ALL_TRAPS),)),
    # 17. STEADY POWER.
    Node(SAB + "basic_gadget_sus_001", "Steady Power", (_STEADY_RESERVE,) + _steady(0.5),
         before=((_STEADY_RESERVE,) + _steady(4),)),
    # 18. VOLATILE MIXTURE: the burning patch, which had no row.
    Node(SAB + "basic_trunk_007", "Volatile Mixture",
         (R("area_of_effect", "increased", 3, tags=TRAP), R("trap_burning_patch_seconds", "flat", 2, min_points=5)),
         before=((R("area_of_effect", "increased", 3, tags=TRAP),),)),
    # 19. DEATH GROUND: longer damage over time, where the old clause had no row.
    Node(SAB + "basic_trap_deep_002", "Death Ground",
         (R("dot_damage", "increased", 3, tags=TRAP), R("dot_duration", "increased", 50, tags=TRAP, min_points=6)),
         before=((R("dot_damage", "increased", 3, tags=TRAP),),)),
    # 20. REINFORCED FRAME: "gain 10 Fervour", which had no row. Once from 5 points, not for each point.
    Node(SAB + "basic_gadget_stem_002", "Reinforced Frame",
         (_GADGET_HEALTH, A("class_resource", 10, event="gadget_destroyed", fraction_of="points", min_points=5)),
         before=((_GADGET_HEALTH,),)),
    # 21. TINKERER: the health counts from the sixth point, where it counted from the seventh.
    Node(SAB + "basic_trunk_008", "Tinkerer",
         _TINKERERS_DAMAGE + (dataclasses.replace(_GADGET_HEALTH, min_points=6, per_point_from=6),),
         before=(_TINKERERS_DAMAGE + (dataclasses.replace(_GADGET_HEALTH, min_points=7, per_point_from=7),),)),
    # 22. FIELD ENGINEER: placing a gadget during another skill, which had no row.
    Node(SAB + "basic_gadget_stem_001", "Field Engineer",
         (R("minion_attack_speed", "increased", 12, tags=GADGET), R("gadget_skills_never_wait", "flat", 1, min_points=4)),
         before=((R("minion_attack_speed", "increased", 12, tags=GADGET),),)),
    # 23. COMBAT ENGINEER: at most 5 gadgets counted, and shots through walls, which had no row.
    Node(SAB + "basic_gadget_deep_001", "Combat Engineer",
         (R("minion_range", "increased", 8, tags=GADGET, cap=MOST_GADGETS_COUNTED, **EACH_GADGET),
          R("gadget_shots_pass_through_walls", "flat", 1, min_points=5)),
         before=((R("minion_range", "increased", 8, tags=GADGET, **EACH_GADGET),),)),
    # 24. TRAPSMITH: movement speed after placing a trap, one stack, as Sprung's row states it.
    Node(SAB + "basic_trap_stem_001", "Trapsmith",
         (R("trap_arming_speed", "increased", 6),
          R("movement_speed", "increased", 10, event="trap_placed", scale=base.OWN, step=1, cap=1, stack_seconds=2,
            min_points=4)),
         before=((R("trap_arming_speed", "increased", 6),),)),
)


def _ritualist(key: str, label: str, rows, option: int = 0, others: tuple = ()) -> Node:
    """A node or option whose `rows` count minions, with traps and gadgets before and without them now. `others` are its rows
    that count nothing; they come after, as they do in the workbook."""
    return Node(RIT + key, label, tuple(rows(EACH_MINION_BESIDES_DEVICES)) + others, option=option,
                before=(tuple(rows(EACH_MINION)) + others,))


#: The Ritualist's eight nodes and options that grow with the minions held.
RITUALIST: tuple[Node, ...] = (
    _ritualist("basic_spine_000", "Fervour", lambda each: (R("fervour_from_minions", "flat", 1, **each),),
               others=(R("fervour_on_minion_death", "flat", 5), R("curse_death_raises_imp", "flat", 1))),
    _ritualist("basic_spine_010", "Attendant", lambda each: (R("spell_damage", "increased", 1, **each),)),
    _ritualist("basic_a_b2", "Press the Advantage", lambda each: (R("spell_damage", "increased", 2, **each),)),
    _ritualist("basic_b_a2", "Legion", lambda each: (R("minion_damage", "increased", 1, **each),)),
    _ritualist("capstone_25", "Bound Servants",
               lambda each: (R("minion_damage", "increased", 5, **each), R("minion_health", "increased", 5, **each)), option=1),
    _ritualist("capstone_50", "Wall of Servants", lambda each: (R("damage_taken", "more", -1, cap=20, **each),), option=2),
    _ritualist("capstone_100", "Set the Pack On",
               lambda each: (R("minion_damage", "more", 3, cond="target_damaged_by_you_within_seconds", cond_value=2,
                               **each),), option=1),
    _ritualist("capstone_200", "Hollow Crown",
               lambda each: damage("more", 4, **each) + (R("max_energy_shield", "increased", 4, **each),), option=2),
)

NODES: tuple[Node, ...] = SABOTEUR + RITUALIST

ENCHANTMENTS_SHEET = "Enchantments"
ENCHANTMENT_EFFECTS_SHEET = "Enchantment Effects"
#: The enchantment's row, and its sentence before and after.
SHOT_ENCHANTMENT = "Positive_When_a_trap_is_triggered_near_an_active_gadget"
SHOT_SENTENCE_BEFORE = ("When a trap is triggered near an active gadget, the gadget fires an immediate bonus shot at the "
                        "triggering enemy")
SHOT_SENTENCE = SHOT_SENTENCE_BEFORE + ", no more than once a second"
#: The other one's. Its row's figures stay.
REARM_ENCHANTMENT = "Positive_Triggered_traps_have_a_25_50_chance_to_reset_a"
REARM_SENTENCE_BEFORE = "Triggered traps have a 25%-50% chance to reset and rearm instead of being consumed"
REARM_SENTENCE = "Triggered traps have a 25%-50% chance to reset and rearm after 3 seconds instead of being consumed"

#: (sheet, header of the column that finds the row, what stands there, header of the cell to write, before, after). The
#: sentence of the Enchantments sheet finds itself, so it is looked for as it was and as it will be.
ENCHANTMENT_CELLS = (
    (ENCHANTMENTS_SHEET, "Positives", None, "Positives", SHOT_SENTENCE_BEFORE, SHOT_SENTENCE),
    (ENCHANTMENT_EFFECTS_SHEET, "Enchantment", SHOT_ENCHANTMENT, "Effect", SHOT_SENTENCE_BEFORE, SHOT_SENTENCE),
    (ENCHANTMENT_EFFECTS_SHEET, "Enchantment", SHOT_ENCHANTMENT, "Trigger Cooldown", None, ONCE_A_SECOND),
    (ENCHANTMENTS_SHEET, "Positives", None, "Positives", REARM_SENTENCE_BEFORE, REARM_SENTENCE),
    (ENCHANTMENT_EFFECTS_SHEET, "Enchantment", REARM_ENCHANTMENT, "Effect", REARM_SENTENCE_BEFORE, REARM_SENTENCE),
)


def _said(value):
    """A cell's value, with an empty one and a blank text as none."""
    return None if value is None or (isinstance(value, str) and not value.strip()) else value


def enchantment_cells(book, backwards: bool = False) -> list[tuple[str, int, int, object]]:
    """The (sheet, row, column, value) of every cell of the enchantments still to write; `backwards` to put them back. Refused
    when a row is not found once, or a cell holds neither what it held nor what this writes."""
    pending = []
    for title, find_by, wanted, header, before, after in ENCHANTMENT_CELLS:
        find, put = (after, before) if backwards else (before, after)
        sheet = book[title]
        columns = {cell.value: cell.column for cell in reversed(sheet[1]) if cell.value is not None}
        looked_for = {before, after} if wanted is None else {wanted}
        found = [row for row in range(2, sheet.max_row + 1) if sheet.cell(row, columns[find_by]).value in looked_for]
        if len(found) != 1:
            raise ReapplyError(f"{title!r} holds {len(found)} rows of {wanted or before!r}, not 1")
        held = _said(sheet.cell(found[0], columns[header]).value)
        if held == put:
            continue
        if held != find:
            raise ReapplyError(f"{title!r} row {found[0]}, {header!r}: holds {held!r}, which is not what this script writes; "
                               f"somebody has changed it, so a person has to look")
        pending.append((title, found[0], columns[header], put))
    return pending


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Rewrite the edited nodes' and options' rows and the enchantments in the workbook at `path`; return the report."""
    book = openpyxl.load_workbook(path)
    base.refuse_what_a_save_would_lose(book)
    effects = base.plan_effects(book[base.EFFECTS_SHEET], NODES, any_tree=True)
    cells = enchantment_cells(book)
    changes = effects.changed + len(cells)
    if not changes:
        return ["every row of the Saboteur tree edit is already written; nothing written"]
    report = effects.report + [f"{title} row {row}, column {column}: {value!r}" for title, row, column, value in cells]
    if check_only:
        return report + [f"{changes} change(s) to make; nothing written (--check)"]

    expected = {sheet.title: base._snapshot(sheet) for sheet in book.worksheets if sheet.title != base.EFFECTS_SHEET}
    for title, row, column, value in cells:
        book[title].cell(row, column).value = value
        expected[title][(row, column)] = value
    if effects.changed:
        base._write(book[base.EFFECTS_SHEET], effects)
    book.save(path)

    # READ BACK FROM DISK: the enchantments as written, every other sheet as it was, and the rows as planned.
    after = openpyxl.load_workbook(path)
    if [s.title for s in after.worksheets] != [s.title for s in book.worksheets]:
        raise ReapplyError("the sheets changed order or name on saving")
    for title, held in expected.items():
        if base._snapshot(after[title]) != held:
            raise ReapplyError(f"the workbook WAS SAVED, and the sheet {title!r} did not read back as expected")
    base._read_back(after, effects, base.EFFECTS_SHEET)
    return report + [f"wrote {changes} change(s); {base.EFFECTS_SHEET!r} now holds {len(effects.new)} rows (was "
                     f"{len(effects.old)}), and no other cell changed"]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--check", action="store_true",
                        help="report what would change and write nothing; exit 1 if anything would")
    parser.add_argument("--no-generate", action="store_true", help="write the rows without regenerating the CSVs")
    args = parser.parse_args(argv)
    try:
        report = apply(args.workbook, check_only=args.check)
    except ReapplyError as error:
        print(f"Refused: {error}", file=sys.stderr)
        return 2
    for line in report:
        print(line, flush=True)
    if args.check:
        return 1 if report[-1].endswith("(--check)") else 0
    if args.no_generate:
        return 0
    return subprocess.run([sys.executable, str(GENERATOR)], cwd=REPO_ROOT).returncode


if __name__ == "__main__":
    sys.exit(main())
