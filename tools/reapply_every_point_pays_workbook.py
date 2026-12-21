"""Write the "every point pays" batch's rows into the design workbook's Passive Effects sheet.

    python tools/reapply_every_point_pays_workbook.py
    python tools/reapply_every_point_pays_workbook.py --check
    python tools/reapply_every_point_pays_workbook.py --workbook <copy.xlsx> --no-generate

THE OWNER'S RULE OF 2026-12-20: every point put into a passive node must give something. A threshold bonus ("At 8
points: ...") is welcome as a reason to invest more, but a node whose first points give nothing is not. Seventeen nodes
in four trees broke it, listed in `.claude/windows/every_point_pays_batch_2026-12-20.md`:

- SECTION B, a ladder of thresholds ("1% for every 2 points", rows at 2, 4, 6 and 8 points) becomes ONE per-point row
  with the same total at full points ("0.5% per point").
- SECTION A, a node whose only per-point part was missing, gains one; its threshold stays. Its figures are the
  coordinating session's to rule, so they are added here only once ruled.

`docs/DECISIONS.md` has the record; the sentences are in `docs/<Class>_Class_Tree_Final.json`.

THE WORKBOOK CANNOT BE MERGED, so this script is how the change reaches it: it rewrites a node only when it holds exactly
the rows it held on `development` a46701b23 (each node's `before`), leaves alone one already holding the new rows, and
refuses anything else. It uses the machinery of `tools/reapply_death_trees_workbook.py` (`plan_effects`, told that the
nodes may be of any tree), checks by reading the workbook back that no other sheet or cell moved, and `--check` writes
nothing and exits 1 when something would be written.

OLDER SCRIPTS OWN SOME OF THESE NODES' ROWS AND SENTENCES and are left as they were written: their tests compare with a
copy of the workbook and the tree files that has this batch taken out (`take_out`, through
`tools/tests/without_the_every_point_pays_batch.py`), the pattern of `tools/tests/without_the_saboteur_rework.py`.

THE SENTENCES ARE COMMITTED in the tree files; `SENTENCES` records each one before and after, so `take_out` can put them
back and a test can hold that the tree files say what the rows do.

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

R = base.R
A = base.A
Node = base.Node

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
DOCS = REPO_ROOT / "docs"
WORKBOOK = DOCS / "All_Things_Cataclysm.xlsx"
GENERATOR = REPO_ROOT / "tools" / "generate_datatables.py"

ReapplyError = base.ReapplyError

MELEE = "Type.Melee"
PERMANENT = "Minion.Permanent"
AT_OR_BELOW_HALF = {"cond": "health_at_or_below", "cond_value": 50}


def _ladder(stat: str, kind: str, steps: tuple[int, ...], value: float = 1, **more) -> tuple:
    """The rows of a threshold ladder as development holds them: `value` once at each of `steps` points."""
    return tuple(R(stat, kind, value, min_points=step, **more) for step in steps)


# ---- SECTION B: one per-point row, the same total at full points ----
SECTION_B: tuple[Node, ...] = (
    # Berserker. "+1% life leech on all melee attacks for every 3 points" at 8 points: 2%, so 0.25% a point.
    Node("Berserker_trunk_002", "Bloodthirst",
         (R("life_leech", "flat", 0.25, tags=MELEE),),
         before=(_ladder("life_leech", "flat", (3, 6), tags=MELEE),)),
    # "+1% life leech for every 2 points" and "1% of your maximum HP for every 2 points" at 8 points: 4 each, so 0.5 a
    # point. The 5-point instant leech is a threshold the owner keeps.
    Node("Berserker_leech_001", "Crimson Tide",
         (R("life_leech", "flat", 0.5, tags=MELEE),
          R("leech_payout_rate", "flat", 1100, min_points=5),
          R("health_percent_per_ten_fervour_spent", "flat", 0.5)),
         before=(_ladder("life_leech", "flat", (2, 4, 6, 8), tags=MELEE)
                 + (R("leech_payout_rate", "flat", 1100, min_points=5),)
                 + _ladder("health_percent_per_ten_fervour_spent", "flat", (2, 4, 6, 8)),)),
    # Masochist. Each "for every 2 points" is 0.5 a point, and "for every 3 points" a third of one.
    Node("Masochist_basic_spine_004", "Brutal Determination",
         (R("life_leech", "flat", 0.5),),
         before=(_ladder("life_leech", "flat", (2, 4, 6, 8, 10)),)),
    Node("Masochist_basic_spine_007", "Deeper Cuts",
         (R("added_health_cost_of_current", "flat", 0.5),),
         before=(_ladder("added_health_cost_of_current", "flat", (2, 4, 6, 8, 10)),)),
    Node("Masochist_basic_fc_b0", "Battle-Scarred",
         (R("life_leech", "flat", 0.5, **AT_OR_BELOW_HALF),),
         before=(_ladder("life_leech", "flat", (2, 4, 6, 8), **AT_OR_BELOW_HALF),)),
    Node("Masochist_basic_ll_b1", "The Breaking Point",
         (R("damage_to_bleeding_on_low_health", "flat", 1),
          R("damage_to_bleeding_window", "flat", 0.5)),
         before=((R("damage_to_bleeding_on_low_health", "flat", 1),)
                 + _ladder("damage_to_bleeding_window", "flat", (2, 4, 6, 8)),)),
    Node("Masochist_basic_ll_c0", "Bloodletting",
         (R("fervour_per_second", "flat", 0.5, **AT_OR_BELOW_HALF),),
         before=(_ladder("fervour_per_second", "flat", (2, 4, 6, 8), **AT_OR_BELOW_HALF),)),
    # A THIRD OF A FERVOUR A POINT has no exact decimal: 0.3333, so 3.9996 at 12 points, which the game shows as 4.
    Node("Masochist_basic_bt_stem0", "Blood Coin",
         (R("fervour_per_cast", "flat", 0.3333),),
         before=(_ladder("fervour_per_cast", "flat", (3, 6, 9, 12)),)),
    Node("Masochist_basic_bt_a2", "Rolling Debt",
         (R("health_debt_delay_extension", "flat", 0.5),),
         before=(_ladder("health_debt_delay_extension", "flat", (2, 4, 6)),)),
    # Necromancer.
    Node("Necromancer_basic_lg_c0", "Mending Dead",
         (R("minion_health_regen_percent_per_second", "flat", 0.5, tags=PERMANENT),),
         before=(_ladder("minion_health_regen_percent_per_second", "flat", (2, 4, 6), tags=PERMANENT),)),
    # NOT 0.5 SECONDS A POINT: rot ground of half a second is gone before its first damage, a second after it appears
    # (`ACataclysmGroundZone`), so the first point would give nothing. The ground lasts 4 seconds from the first point
    # and its damage is the per-point part: 1.25% a point, 10% at 8. Proposed to the coordinating session 2026-12-20.
    Node("Necromancer_basic_ch_a1", "Lingering Rot",
         (R("minion_detonation_rot_seconds", "flat", 4, min_points=1),
          R("minion_detonation_rot_percent", "flat", 1.25)),
         before=(_ladder("minion_detonation_rot_seconds", "flat", (2, 4, 6, 8))
                 + (R("minion_detonation_rot_percent", "flat", 10, min_points=2),),)),
    Node("Necromancer_basic_os_a0", "Mantle of Bone",
         (R("weapon_skills_detonate_remains", "flat", 1),
          R("remains_detonation_percent_of_maximum_health", "flat", 0.5),
          R("armor", "increased", 0.5, scale="remains_in_reach", step=1, reach=6, cap=10)),
         before=((R("weapon_skills_detonate_remains", "flat", 1),)
                 + _ladder("remains_detonation_percent_of_maximum_health", "flat", (2, 4, 6, 8, 10, 12))
                 + _ladder("armor", "increased", (2, 4, 6, 8, 10, 12), scale="remains_in_reach", step=1, reach=6,
                           cap=10),)),
    Node("Necromancer_basic_os_b1", "Picked Clean",
         (A("health", 0.25, event="remains_consumed", fraction_of="maximum", trigger_cooldown=0),),
         before=(tuple(A("health", 1, event="remains_consumed", fraction_of="maximum", trigger_cooldown=0,
                         min_points=step) for step in (3, 6)),)),
)

# ---- SECTION A: a per-point part added. The coordinating session's rulings of 2026-12-20, each as proposed. ----
FULL_FERVOUR_ABOVE_HALF = {"cond": "class_resource_above", "cond_value": 50}
OVERKILL_STACKS = {"scale": "fervour_overflow_stacks", "step": 1, "cap": 4}
TRAP = "Type.Trap"

SECTION_A: tuple[Node, ...] = (
    # Necromancer. "At 8 points: 1%" had nothing below 8; the threshold is removed as ruled: 0.125% a point, 1% at 8.
    Node("Necromancer_basic_gr_b0", "Shared Leech",
         (R("minion_damage_leeched_to_you_percent", "flat", 0.125),),
         before=((R("minion_damage_leeched_to_you_percent", "flat", 1, min_points=8),),)),
    # Bulwark. 50% Maximum HP from the first point did not grow: 20% from the first point and 5% a point, 50% at 6.
    # The cost's threshold at 6 points stays, as the owner's rule allows once every point pays.
    Node("Bulwark_basic_jg_resolve_001", "Blood Tithe",
         (R("max_health", "increased", 20, min_points=1, **FULL_FERVOUR_ABOVE_HALF),
          R("max_health", "increased", 5, **FULL_FERVOUR_ABOVE_HALF),
          R("fervour_lost_to_regeneration", "flat", 5, min_points=1),
          R("fervour_lost_to_regeneration", "flat", -4, min_points=6),
          R("regeneration_per_fervour_loss", "flat", 100, min_points=1),
          R("regeneration_per_fervour_loss", "flat", 50, min_points=6)),
         before=((R("max_health", "increased", 50, min_points=1, **FULL_FERVOUR_ABOVE_HALF),
                  R("fervour_lost_to_regeneration", "flat", 5, min_points=1),
                  R("fervour_lost_to_regeneration", "flat", -4, min_points=6),
                  R("regeneration_per_fervour_loss", "flat", 100, min_points=1),
                  R("regeneration_per_fervour_loss", "flat", 50, min_points=6)),)),
    # Saboteur. 5% a stack from the first point did not grow: 0.625% a stack a point, 5% at 8.
    Node("Saboteur_basic_trunk_002", "Overkill",
         (R("attack_damage", "increased", 0.625, **OVERKILL_STACKS),
          R("spell_damage", "increased", 0.625, **OVERKILL_STACKS),
          R("fervour_overflow_attack_speed_seconds", "flat", 2, min_points=1)),
         before=((R("attack_damage", "increased", 5, min_points=1, **OVERKILL_STACKS),
                  R("spell_damage", "increased", 5, min_points=1, **OVERKILL_STACKS),
                  R("fervour_overflow_attack_speed_seconds", "flat", 2, min_points=1)),)),
    # The 8 metre chain stays fixed from the first point, and trap damage is the per-point part: 3% a point, written as
    # every other trap damage row of this tree is, `minion_damage` under `Type.Trap`. "At 4 points: This chain can occur
    # once per second" is taken out of the sentence: the generator refuses a trigger cooldown on this action, so the
    # game does not do it (the War trees' engine slice E2, unbuilt).
    Node("Saboteur_basic_trap_qty_002", "Chain Reaction",
         (A("trigger_traps_nearby", 8, event="trap_triggered", min_points=1, cap=1),
          R("minion_damage", "increased", 3, tags=TRAP)),
         before=((A("trigger_traps_nearby", 8, event="trap_triggered", min_points=1, cap=1),),)),
)

NODES: tuple[Node, ...] = SECTION_B + SECTION_A


@dataclasses.dataclass(frozen=True)
class Sentence:
    """One node's sentence in its tree file, as `development` a46701b23 holds it and as this batch writes it."""
    tree: str
    node: str
    before: str
    after: str


SENTENCES: tuple[Sentence, ...] = (
    Sentence("Berserker", "Berserker_trunk_002",
             "+1% life leech on all melee attacks for every 3 points.",
             "+0.25% life leech on all melee attacks per point."),
    Sentence("Berserker", "Berserker_leech_001",
             "+1% life leech on melee attacks for every 2 points. At 5 points: Life leech is applied instantly rather "
             "than over time. Every 10 Fervour you spend or drain generates a heal equal to 1% of your maximum HP for "
             "every 2 points.",
             "+0.5% life leech on melee attacks per point. At 5 points: Life leech is applied instantly rather than over "
             "time. Every 10 Fervour you spend or drain generates a heal equal to 0.5% of your maximum HP per point."),
    Sentence("Masochist", "Masochist_basic_spine_004",
             "+1% Life Leech for every 2 points. The Masochist has no Life Leech of its own, so this is what the tree's "
             "other Life Leech nodes increase.",
             "+0.5% Life Leech per point. The Masochist has no Life Leech of its own, so this is what the tree's other "
             "Life Leech nodes increase."),
    Sentence("Masochist", "Masochist_basic_spine_007",
             "Your skills also cost 1% of your current health for every 2 points, in addition to any other cost. This "
             "cost generates Fervour like any other.",
             "Your skills also cost 0.5% of your current health per point, in addition to any other cost. This cost "
             "generates Fervour like any other."),
    Sentence("Masochist", "Masochist_basic_fc_b0",
             "While you are at or below 50% health, +1% Life Leech for every 2 points.",
             "While you are at or below 50% health, +0.5% Life Leech per point."),
    Sentence("Masochist", "Masochist_basic_ll_b1",
             "Dropping below 50% health converts all damage you take into Bleeding over 5 seconds. The conversion lasts "
             "3 seconds, and 1 second longer for every 2 points, and cannot happen more than once every 10 seconds.",
             "Dropping below 50% health converts all damage you take into Bleeding over 5 seconds. The conversion lasts "
             "3 seconds, and 0.5 seconds longer per point, and cannot happen more than once every 10 seconds."),
    Sentence("Masochist", "Masochist_basic_ll_c0",
             "While you are at or below 50% health, you gain 1 Fervour per second for every 2 points.",
             "While you are at or below 50% health, you gain 0.5 Fervour per second per point."),
    Sentence("Masochist", "Masochist_basic_bt_stem0",
             "Each skill you cast grants 1 Fervour for every 3 points.",
             "Each skill you cast grants 0.3333 Fervour per point."),
    Sentence("Masochist", "Masochist_basic_bt_a2",
             "Paying a health cost while one is still owed extends the delay on what is owed by 1 second for every 2 "
             "points, to a maximum of 3 seconds.",
             "Paying a health cost while one is still owed extends the delay on what is owed by 0.5 seconds per point, "
             "to a maximum of 3 seconds."),
    Sentence("Necromancer", "Necromancer_basic_lg_c0",
             "Your permanent minions regenerate 1% of their maximum health per second for every 2 points.",
             "Your permanent minions regenerate 0.5% of their maximum health per second per point."),
    Sentence("Necromancer", "Necromancer_basic_ch_a1",
             "A minion's detonation leaves rotting ground for 1 second for every 2 points, dealing 10% of the "
             "detonation's damage each second to enemies standing in it.",
             "A minion's detonation leaves rotting ground for 4 seconds, dealing 1.25% of the detonation's damage each "
             "second per point to enemies standing in it."),
    Sentence("Necromancer", "Necromancer_basic_os_a0",
             "Your weapon skills that land on remains detonate them, dealing 1% for every 2 points of the dead "
             "creature's maximum health to enemies within 3 metres. +1% increased Armor for every 2 points for each "
             "creature's remains within 6 metres of you, up to 10.",
             "Your weapon skills that land on remains detonate them, dealing 0.5% per point of the dead creature's "
             "maximum health to enemies within 3 metres. +0.5% increased Armor per point for each creature's remains "
             "within 6 metres of you, up to 10."),
    Sentence("Necromancer", "Necromancer_basic_os_b1",
             "Consuming remains, by raising a minion on them or by detonating them, restores 1% of your maximum health "
             "for every 3 points.",
             "Consuming remains, by raising a minion on them or by detonating them, restores 0.25% of your maximum "
             "health per point."),
    # Section A.
    Sentence("Necromancer", "Necromancer_basic_gr_b0",
             "At 8 points: 1% of the damage your minions deal is leeched to you as health.",
             "0.125% per point of the damage your minions deal is leeched to you as health."),
    Sentence("Bulwark", "Bulwark_basic_jg_resolve_001",
             "Lose 5 Fervour for every 100 flat HP regenerated. While above 50% Fervour, gain 50% Maximum HP. At 6 "
             "points: The Fervour cost is reduced to 1 per 150 HP regenerated.",
             "Lose 5 Fervour for every 100 flat HP regenerated. While above 50% Fervour, gain 20% Maximum HP, plus 5% "
             "per point. At 6 points: The Fervour cost is reduced to 1 per 150 HP regenerated."),
    Sentence("Saboteur", "Saboteur_basic_trunk_002",
             "When Fervour is generated while already at maximum, gain a stack of Overkill granting +5% damage. Stacks "
             "up to 4 times and lasts 2 seconds.",
             "When Fervour is generated while already at maximum, gain a stack of Overkill granting +0.625% damage per "
             "point. Stacks up to 4 times and lasts 2 seconds."),
    Sentence("Saboteur", "Saboteur_basic_trap_qty_002",
             "When a trap is triggered, the nearest inactive trap within 8 meters is also triggered. At 4 points: This "
             "chain can occur once per second.",
             "When a trap is triggered, the nearest inactive trap within 8 meters is also triggered. +3% trap damage per "
             "point."),
)


def tree_file(tree: str) -> str:
    return f"{tree}_Class_Tree_Final.json"


def _swap_sentences(folder: pathlib.Path, backwards: bool) -> None:
    """Each sentence from its before to its after (or the reverse) in the tree files in `folder`. A file holding
    neither, or the one wanted already where the other is expected, is refused rather than half changed."""
    for tree in sorted({each.tree for each in SENTENCES}):
        path = folder / tree_file(tree)
        text = path.read_bytes().decode("utf-8")
        for each in (s for s in SENTENCES if s.tree == tree):
            old, new = (each.after, each.before) if backwards else (each.before, each.after)
            found = text.count(f'"description": "{old}"')
            if found != 1:
                raise ReapplyError(f"{path.name}: {each.node}'s sentence {old!r} occurs {found} times, not once")
            text = text.replace(f'"description": "{old}"', f'"description": "{new}"')
        path.write_bytes(text.encode("utf-8"))


def take_out(path: pathlib.Path, folder: pathlib.Path | None = None) -> None:
    """Put a workbook, and the tree files in `folder` when given, back as `development` a46701b23 held them.

    THE BATCH READ BACKWARDS, FOR TESTS, as `tools/reapply_saboteur_rework_workbook.py`'s `take_out` is: a test that
    holds an older script to reproducing the repository's files compares against a copy with this batch taken out
    (`tools/tests/without_the_every_point_pays_batch.py`). Every node must hold this batch's rows, so a copy that does
    not is refused rather than half undone. Each node's rows sat together in the sheet, so they go back where they were.

    A WORKBOOK HOLDING NONE OF THE BATCH IS LEFT AS IT IS: the design workbook is written after the tree files and the
    tables are committed, so until then the repository's workbook is already the state this returns. The tree files
    are committed with the batch, so their sentences are always put back.
    """
    book = openpyxl.load_workbook(path)
    backwards = tuple(Node(node.key, node.label, node.before[0], node.option, before=(node.rows,)) for node in NODES)
    effects = base.plan_effects(book[base.EFFECTS_SHEET], backwards, any_tree=True)
    if effects.changed not in (0, len(NODES)):
        raise ReapplyError(f"{effects.changed} of the batch's {len(NODES)} nodes would be taken out; the workbook holds "
                           f"part of the batch")
    if effects.changed:
        base._write(book[base.EFFECTS_SHEET], effects)
        book.save(path)
    if folder is not None:
        _swap_sentences(folder, backwards=True)


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Rewrite the batch's nodes' rows in the workbook at `path`; return the report."""
    book = openpyxl.load_workbook(path)
    base.refuse_what_a_save_would_lose(book)
    effects = base.plan_effects(book[base.EFFECTS_SHEET], NODES, any_tree=True)
    if not effects.changed:
        return ["every row of the every-point-pays batch is already written; nothing written"]
    if check_only:
        return effects.report + [f"{effects.changed} change(s) to make; nothing written (--check)"]

    others = {s.title: base._snapshot(s) for s in book.worksheets if s.title != base.EFFECTS_SHEET}
    base._write(book[base.EFFECTS_SHEET], effects)
    book.save(path)

    after = openpyxl.load_workbook(path)
    if [s.title for s in after.worksheets] != [s.title for s in book.worksheets]:
        raise ReapplyError("the sheets changed order or name on saving")
    for title, cells in others.items():
        if base._snapshot(after[title]) != cells:
            raise ReapplyError(f"the sheet {title!r} changed on saving, and it was not written")
    base._read_back(after, effects, base.EFFECTS_SHEET)
    return effects.report + [f"wrote {effects.changed} change(s); {base.EFFECTS_SHEET!r} now holds "
                             f"{len(effects.new)} rows (was {len(effects.old)}), and no other sheet changed"]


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
