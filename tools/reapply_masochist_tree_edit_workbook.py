"""Write the Masochist tree edit of 2026-12-21 into the design workbook's Passive Effects sheet.

    python tools/reapply_masochist_tree_edit_workbook.py
    python tools/reapply_masochist_tree_edit_workbook.py --check
    python tools/reapply_masochist_tree_edit_workbook.py --workbook <copy.xlsx> --no-generate

THE OWNER APPROVED A PROPOSAL FOR THE MASOCHIST TREE ON 2026-12-21, with the proposal's recommendation for each of its five
questions. The sentences are in `docs/Masochist_Class_Tree_Final.json` and `docs/Ritualist_Class_Tree_Final.json`;
`docs/DECISIONS.md` has the record. Each node or capstone option below is rewritten only when it holds exactly the rows it
held on `feat/singularity-tree` a7a7eb685 (its `before`), left alone when it already holds the new rows, and refused
otherwise. Water to Blood, Rolling Debt, Unstable Aura and Ceaseless Penance changed their sentences and what the game does
with their rows, and not their rows, so none of them has an entry; nor has a node of which only the sentence changed.

THE WORKBOOK CANNOT BE MERGED, so this script is how the change reaches it. It uses the machinery of
`tools/reapply_death_trees_workbook.py` (`plan_effects` with `any_tree`, as `tools/reapply_ravager_tree_edit_workbook.py`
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
Node = base.Node
damage = base.damage
MAS = "Masochist_"

#: Communion of Pain's "a nova that deals 5% of your weapon damage for each Fervour". Its limit of 100% is the game's
#: (`UCataclysmNova::MostPerSecondPercent`), shared with Doctrine of Pain and Wounds That Feed, whose sentences repeat it.
COMMUNION_PERCENT_PER_FERVOUR = 5

#: Flesh Craver's "a quarter of the health enemy hits took from you since your last melee hit".
FLESH_CRAVER_PERCENT = 25

#: Doctrine of Pain's "15% of your weapon damage for each debuff on you that it also carries".
DOCTRINE_PERCENT_PER_DEBUFF = 15

#: Exsanguinate's "15% of your weapon damage for every 1% of your maximum health it cost".
EXSANGUINATE_PERCENT_PER_PERCENT = 15

#: Blood Tithe's "1 second is taken off the cooldown of every skill except the one you just used".
BLOOD_TITHE_SECONDS = 1

#: Deficit's "Half of every health cost is owed instead of taken at once, added to Deferred Payment's share".
DEFICIT_OWED_PERCENT = 50

#: Glutton's "a barrier of up to 1% of your maximum health for every 5 Fervour you hold".
GLUTTON_PERCENT = 1
GLUTTON_FERVOUR_STEP = 5

#: Doctrine Made Flesh's "is also put on each enemy within 6 metres, for 2 seconds".
COPIED_SECONDS = 2

#: Deferred Payment's "10% per point of a skill's health cost is owed" and "+0.1% Damage Reduction per point for every 5% of
#: your maximum health you owe".
DEFERRED_PERCENT = 10
DEFERRED_REDUCTION = 0.1
DEFERRED_OWED_STEP = 5

#: Low Life's "While you are at or below 35% health, the first 100 Fervour you hold count twice".
LOW_LIFE_HEALTH_PERCENT = 35
LOW_LIFE_FERVOUR = 100

#: A sentence that is a switch: any value above nought is yes.
YES = 1

_FOR_EACH_DEBUFF = dict(scale="debuffs_carried", step=1)

#: Each node and capstone option this edit rewrites, with the rows it held on feat/singularity-tree a7a7eb685.
NODES: tuple[Node, ...] = (
    # 1. COMMUNION OF PAIN: 20% more damage at 100 Fervour becomes a nova of what overflows (`UCataclysmNova::EachSecond`).
    Node(MAS + "keystone_spine_001", "Communion of Pain",
         (R("overflow_nova_damage_per_fervour", "flat", COMMUNION_PERCENT_PER_FERVOUR),),
         before=(damage("more", 20, cond="class_resource_points_at_least", cond_value=100),)),
    # 2. RECIPROCITY: 1% more retaliation for each Fervour held becomes retaliation that strikes as the character's own hits
    # do (`UCataclysmRetaliation::StrikesAsYourOwnHitsFor`).
    Node(MAS + "keystone_spine_003", "Reciprocity",
         (R("retaliation_strikes_as_your_own_hits", "flat", YES),),
         before=((R("retaliation", "increased", 1, scale=base.HELD, step=1),),)),
    # 3. FLESH CRAVER: more Fervour from damage becomes health given back by the next melee hit (`UCataclysmLeech`).
    Node(MAS + "keystone_fc_kC", "Flesh Craver",
         (R("melee_hits_return_damage_taken_percent", "flat", FLESH_CRAVER_PERCENT),),
         before=((R("fervour_from_damage", "more", 30),),)),
    # 4. DOCTRINE OF PAIN: more damage for each debuff becomes damage each second to whoever shares them (`UCataclysmNova`).
    Node(MAS + "keystone_fl_kB", "Doctrine of Pain",
         (R("aura_damage_per_shared_debuff", "flat", DOCTRINE_PERCENT_PER_DEBUFF),),
         before=(damage("more", 4, **_FOR_EACH_DEBUFF),)),
    # 5. EXSANGUINATE: 30% more damage becomes strikes at the three nearest (`NoteHealthCostPaid`).
    Node(MAS + "keystone_bt_kB", "Exsanguinate",
         (R("health_cost_strike_damage_per_percent", "flat", EXSANGUINATE_PERCENT_PER_PERCENT),),
         before=(damage("more", 30, cond="skill_health_cost_above", cond_value=0),)),
    # 6. BLOOD TITHE: more Fervour from costs becomes seconds off every other cooldown (`NoteHealthCostPaid`).
    Node(MAS + "keystone_bt_kC", "Blood Tithe",
         (R("health_cost_takes_off_cooldowns_seconds", "flat", BLOOD_TITHE_SECONDS),),
         before=((R("fervour_from_cost", "more", 30),),)),
    # 7. THE FIRST VOW'S STIGMATIC: damage and regeneration for each debuff becomes the oldest one given for a third of a big
    # hit (`UCataclysmDebuffs::SpendOneOnABigHit`).
    Node(MAS + "capstone_25", "The First Vow",
         (R("debuff_spent_on_a_big_hit", "flat", YES),),
         option=3,
         before=((R("attack_damage", "increased", 4, **_FOR_EACH_DEBUFF),
                  R("spell_damage", "increased", 4, **_FOR_EACH_DEBUFF),
                  R("health_regen", "increased", 4, **_FOR_EACH_DEBUFF)),)),
    # 8. THE THIRD VOW'S DEFICIT: damage for health missing or owed becomes half of every cost owed, and what is owed counts
    # as missing (`UCataclysmHealthDebt`).
    Node(MAS + "capstone_100", "The Third Vow",
         (R("deferred_health_cost_share", "flat", DEFICIT_OWED_PERCENT),
          R("health_owed_counts_as_missing", "flat", YES)),
         option=1,
         before=(damage("increased", 1, scale="health_missing", step=2)
                 + damage("increased", 1, scale="health_owed", step=2),)),
    # 9. THE THIRD VOW'S GLUTTON: damage for Fervour held becomes a barrier of healing without room, whose limit follows it.
    Node(MAS + "capstone_100", "The Third Vow",
         (R("healing_overflow_barrier_cap_percent", "flat", GLUTTON_PERCENT, scale=base.HELD, step=GLUTTON_FERVOUR_STEP),),
         option=2,
         before=(damage("more", 1, scale=base.HELD, step=10),)),
    # 10. THE THIRD VOW'S DOCTRINE MADE FLESH: damage for each debuff becomes each debuff laid on whoever is near
    # (`UCataclysmContagion::CopyEveryDebuff`).
    Node(MAS + "capstone_100", "The Third Vow",
         (R("debuffs_copied_seconds", "flat", COPIED_SECONDS),),
         option=3,
         before=(damage("more", 3, **_FOR_EACH_DEBUFF) + (R("damage_over_time_taken", "increased", -10),),)),
    # 12. DEFERRED PAYMENT: its share stays, and what is owed lowers the damage taken.
    Node(MAS + "basic_bt_a0", "Deferred Payment",
         (R("deferred_health_cost_share", "flat", DEFERRED_PERCENT),
          R("damage_reduction", "flat", DEFERRED_REDUCTION, scale="health_owed", step=DEFERRED_OWED_STEP)),
         before=((R("deferred_health_cost_share", "flat", 10),),)),
    # 15. SANGUINE LEDGER: a floor under Fervour becomes an Ultimate whose missing Fervour health pays for
    # (`UCataclysmGameplayAbility::FervourShortfallPaidFromHealth`).
    Node(MAS + "keystone_spine_002", "Sanguine Ledger",
         (R("ultimate_fervour_shortfall_paid_from_health", "flat", YES),),
         before=((R("fervour_floor_against_healing", "flat", 50),),)),
    # 16. WOUNDS THAT FEED: Fervour kept from leech becomes damage equal to what leech restored (`UCataclysmNova`).
    Node(MAS + "keystone_fc_kB", "Wounds That Feed",
         (R("leech_restored_harms_enemies_near", "flat", YES),),
         before=((R("fervour_loss_suppressed", "flat", 1, tags="Keyword.Leech"),),)),
    # 17. FLAGELLANT: Fervour each second for each debuff becomes the rest of a killing damage over time at once
    # (`UCataclysmSkillEffects::DealAtOnceWhatWouldKill`).
    Node(MAS + "keystone_fl_kC", "Flagellant",
         (R("damage_over_time_dealt_at_once_when_it_would_kill", "flat", YES),),
         before=((R("fervour_per_second", "flat", 5, **_FOR_EACH_DEBUFF),),)),
    # 18. LOW LIFE: Fervour each second becomes the first hundred held counted twice
    # (`UCataclysmAbilitySystemComponent::FervourCountedAsHeld`).
    Node(MAS + "keystone_ll_kC", "Low Life",
         (R("fervour_held_counts_twice_up_to", "flat", LOW_LIFE_FERVOUR, cond="health_at_or_below",
            cond_value=LOW_LIFE_HEALTH_PERCENT),),
         before=((R("fervour_per_second", "flat", 10, cond="health_at_or_below", cond_value=35),),)),
)


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Rewrite the edited nodes' and options' rows in the workbook at `path`; return the report."""
    book = openpyxl.load_workbook(path)
    base.refuse_what_a_save_would_lose(book)
    effects = base.plan_effects(book[base.EFFECTS_SHEET], NODES, any_tree=True)
    if not effects.changed:
        return ["every row of the Masochist tree edit is already written; nothing written"]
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
