"""Write the Bulwark tree edit of 2026-12-21 into the design workbook's Passive Effects sheet.

    python tools/reapply_bulwark_tree_edit_workbook.py
    python tools/reapply_bulwark_tree_edit_workbook.py --check
    python tools/reapply_bulwark_tree_edit_workbook.py --workbook <copy.xlsx> --no-generate

THE OWNER APPROVED A PROPOSAL FOR THE BULWARK TREE ON 2026-12-21 ("Other than that, this looks really good"), with Last
Resort's heal lowered by the coordinating session's ruling the same day. The sentences are in
`docs/Bulwark_Class_Tree_Final.json`; `docs/DECISIONS.md` has the record. Each node or capstone option below is
rewritten only when it holds exactly the rows it held on `development` 960a577c7 (its `before`), left alone when it
already holds the new rows, and refused otherwise. Four other nodes changed only their sentences and have no entry.

THE WORKBOOK CANNOT BE MERGED, so this script is how the change reaches it. It uses the machinery of
`tools/reapply_death_trees_workbook.py` (`plan_effects` with `any_tree`, as `tools/reapply_every_point_pays_workbook.py`
does), checks by reading the workbook back that no other sheet or cell moved, and `--check` writes nothing and exits 1
when something would be written.

AFTERWARDS the DataTable assets need the editor step,
`python tools/run_editor_python.py tools/generate_datatable_assets.py`.
"""

from __future__ import annotations

import argparse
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
B = "Bulwark_"

#: Battle Scars' "out of combat, your Fervour decays at 2.5 per second rather than 5": the Fervour node's 5 a second
#: (`Bulwark_basic_trunk_000`) less this, once 8 points are spent.
BATTLE_SCARS_DECAY_CUT = -2.5

#: Meat Shield's "+0.25 maximum Fervour per point for each 1,000 Maximum HP": 3 at its 12 points, the figure its
#: sentence stated before the edit, which the row gave per point instead (36 at 12 points).
MEAT_SHIELD_FERVOUR_PER_THOUSAND = 0.25

#: Blood and Sweat's "Every second, if you have been hit in the last 4 seconds, gain 3 Fervour".
BLOOD_AND_SWEAT_PER_SECOND = 3
BLOOD_AND_SWEAT_WINDOW_SECONDS = 4

#: Mountain's Wrath's "Every third hit you deal within 4 seconds also strikes every enemy within 4 metres of you for 3%
#: of your Maximum HP": the share, the count, its window and the reach.
MOUNTAINS_WRATH_SHARE = 3
MOUNTAINS_WRATH_EVERY_NTH = 3
MOUNTAINS_WRATH_WINDOW_SECONDS = 4
MOUNTAINS_WRATH_METRES = 4

#: Titan's Blood's "For every 10 seconds in continuous combat, you have 10% more Maximum HP, up to 50% more".
TITANS_BLOOD_MORE_PER_STEP = 10
TITANS_BLOOD_STEP_SECONDS = 10
TITANS_BLOOD_STEPS = 5

#: Last Resort's "heal 0.25% of your Maximum HP for each Fervour spent, up to 30% of your Maximum HP".
LAST_RESORT_PERCENT_PER_FERVOUR = 0.25
LAST_RESORT_CAP_PERCENT = 30

#: Flesh Oath's "regenerate health equal to 2% of the damage your Armor and damage reduction prevented".
FLESH_OATH_SHARE_PERCENT = 2

#: Unbroken's "15% of the damage of each hit you take is taken from your Fervour instead of your health".
UNBROKEN_SHARE_PERCENT = 15

#: Each node and capstone option this edit rewrites, with the rows it held on development 960a577c7.
NODES: tuple[Node, ...] = (
    # BATTLE SCARS: the threshold that did nothing (the Bulwark's Fervour never decays in combat) becomes a slower
    # decay out of combat. A row with Min Points and no Per Point From is the flat figure once the points are spent.
    Node(B + "basic_trunk_005", "Battle Scars",
         (R("class_resource", "increased", 10),
          R("fervour_decay_out_of_combat_per_second", "flat", BATTLE_SCARS_DECAY_CUT, min_points=8)),
         before=((R("class_resource", "increased", 10),),)),
    # MEAT SHIELD: the row's figure becomes the sentence's, a point at a time.
    Node(B + "basic_jg_stem_001", "Meat Shield",
         (R("max_health", "increased", 4),
          R("class_resource", "flat", MEAT_SHIELD_FERVOUR_PER_THOUSAND, scale="max_health", step=1000)),
         before=((R("max_health", "increased", 4),
                  R("class_resource", "flat", 3, scale="max_health", step=1000)),)),
    # BLOOD AND SWEAT: a Fervour a kill, which the base node already gives, becomes Fervour every second while being
    # hit. The per-second stat Eye of the Storm uses, under the window after a hit taken.
    Node(B + "keystone_trunk_002", "Blood and Sweat",
         (R("fervour_per_second", "flat", BLOOD_AND_SWEAT_PER_SECOND,
            cond="seconds_after_hit_taken", cond_value=BLOOD_AND_SWEAT_WINDOW_SECONDS),),
         before=((A("class_resource", 1, event="kill", fraction_of="points", trigger_cooldown=0.2),),)),
    # MOUNTAIN'S WRATH: a bonus on the next attack every 10 seconds becomes a blow on every enemy near on every third
    # hit inside a window. `next_attack_bonus_of_max_health` had no other row and is removed from the game.
    Node(B + "keystone_jg_t2", "Mountain's Wrath",
         (A("smite_nearby_of_max_health", MOUNTAINS_WRATH_SHARE, event="hit_dealt",
            every_nth=MOUNTAINS_WRATH_EVERY_NTH, stack_seconds=MOUNTAINS_WRATH_WINDOW_SECONDS,
            event_value=MOUNTAINS_WRATH_METRES),),
         before=((A("next_attack_bonus_of_max_health", 5, event="every_seconds", every_seconds=10),),)),
    # THE FIRST OATH'S SHIELD OATH: block twice as often, and each block removes half as much (25% rather than the
    # 50% of `UCataclysmCombatAttributeSet::BlockDamageReduction`).
    Node(B + "capstone_25", "First Oath",
         (R("block_chance", "more", 100), R("block_damage_reduction", "more", -50)),
         option=1,
         before=((A("health", 2, event="block", fraction_of="maximum"),),)),
    # THE SECOND OATH'S TITAN'S BLOOD: maximum health that grows with the seconds of one combat, refreshed at each
    # regeneration step by `RefreshLiveMaximumHealth`.
    Node(B + "capstone_50", "Second Oath",
         (R("max_health", "more", TITANS_BLOOD_MORE_PER_STEP, scale="seconds_in_combat",
            step=TITANS_BLOOD_STEP_SECONDS, cap=TITANS_BLOOD_STEPS),),
         option=2,
         before=((R("health_regen", "more", 100),),)),
    # SLICE 3, LAST RESORT: 50 Fervour gained below 20% health becomes all Fervour spent for a heal, 0.25% of maximum
    # health for each, at most 30% of it, once a minute. A heal on a fall below a threshold, so it also saves a killing
    # blow, by the Archon's Aegis ruling of 2026-09-30, while Fervour is held.
    Node(B + "keystone_trunk_003", "Last Resort",
         (A("health", LAST_RESORT_PERCENT_PER_FERVOUR, event="health_falls_below", event_value=20,
            fraction_of="for_each_fervour_held_spent", trigger_cooldown=60),
          R("fervour_spent_heal_cap_percent", "flat", LAST_RESORT_CAP_PERCENT)),
         before=((A("class_resource", 50, event="health_falls_below", event_value=20, fraction_of="points",
                    trigger_cooldown=60),),)),
    # SLICE 4, FLESH OATH (THE FIRST OATH, OPTION 2): 1% of current health a second becomes regeneration of a share
    # of what armour and damage reduction removed from hits in the last 10 seconds, added to the health regeneration
    # rate (`UCataclysmRegeneration::MitigationRegenerationRatePerSecond`).
    Node(B + "capstone_25", "First Oath",
         (R("regeneration_of_mitigated_from_hits", "flat", FLESH_OATH_SHARE_PERCENT),),
         option=2,
         before=((A("health", 1, event="every_seconds", fraction_of="current", every_seconds=1),),)),
    # SLICE 5, BLOOD OATH (THE FIRST OATH, OPTION 3): retaliation that ignores 25% of resistances becomes all the
    # retaliation dealt added to the next attack. `retaliation_penetration` had no other row and is removed.
    Node(B + "capstone_25", "First Oath",
         (A("next_attack_bonus_of_retaliation_dealt", 100, event="retaliation_dealt"),),
         option=3,
         before=((R("retaliation_penetration", "flat", 25),),)),
    # SLICE 2, THE FERVOUR SOAK. UNBROKEN keeps its stun immunity above 50 Fervour and gains the share of each hit
    # taken from Fervour, under the same condition (`FCataclysmWarFervour::SoakHitWithFervour`).
    Node(B + "keystone_trunk_001", "Unbroken",
         (R("immune_to_stun", "flat", 1, cond="class_resource_points_above", cond_value=50),
          R("hit_share_taken_from_fervour", "flat", UNBROKEN_SHARE_PERCENT,
            cond="class_resource_points_above", cond_value=50)),
         before=((R("immune_to_stun", "flat", 1, cond="class_resource_points_above", cond_value=50),),)),
    # THE THIRD OATH'S BLOODIED BUT UNBROKEN: retaliation increased by the health missing becomes the flag that pays a
    # killing hit's damage past 1 health from Fervour (`FCataclysmWarFervour::PayLethalOverflowWithFervour`).
    Node(B + "capstone_100", "Third Oath",
         (R("lethal_hit_paid_from_fervour", "flat", 1),),
         option=2,
         before=((R("retaliation", "increased", 1, scale="health_missing", step=1),),)),
)


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Rewrite the edited nodes' and options' rows in the workbook at `path`; return the report."""
    book = openpyxl.load_workbook(path)
    base.refuse_what_a_save_would_lose(book)
    effects = base.plan_effects(book[base.EFFECTS_SHEET], NODES, any_tree=True)
    if not effects.changed:
        return ["every row of the Bulwark tree edit is already written; nothing written"]
    if check_only:
        return effects.report + [f"{effects.changed} change(s) to make; nothing written (--check)"]

    others = {s.title: base._snapshot(s) for s in book.worksheets if s.title != base.EFFECTS_SHEET}
    base._write(book[base.EFFECTS_SHEET], effects)
    book.save(path)

    # READ BACK FROM DISK: every other sheet as it was, and the rows as planned.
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
