"""Write the Necromancer tree edit of 2026-12-21 into the design workbook: its rows and the one tag they need.

    python tools/reapply_necromancer_tree_edit_workbook.py
    python tools/reapply_necromancer_tree_edit_workbook.py --check
    python tools/reapply_necromancer_tree_edit_workbook.py --workbook <copy.xlsx> --no-generate

THE OWNER APPROVED A PROPOSAL FOR THE NECROMANCER TREE ON 2026-12-21, with the proposal's recommendation for each of its
five questions. The sentences are in `docs/Necromancer_Class_Tree_Final.json` and `docs/DECISIONS.md` has the record. Each
node or capstone option below is rewritten only when it holds exactly the rows it held at a7a7eb685 (its `before`), left
alone when it already holds the new rows, and refused otherwise. Made Room, Reforged, The Restless Dead, Bone Colossus,
Grave Swap, Living Bombs, Shared Flesh, The Horde Ascendant, Lit Fuse, Mass Grave, Mantle of Bone and Ripened changed their
sentences, some of them the game's code as well, and not their rows, so none of them has an entry.

AND ONE TAG, `Minion.Abomination`, appended to the Tags sheet: Many Made One's row for the Abomination's health requires it,
and the generator refuses a row naming a tag the sheet does not declare. BOTH SHEETS ARE WRITTEN IN ONE SAVE.

A SECOND ROW COMES AFTER THE FIRST on Many Made One, Festering and Fervour: the Unreal tests read those nodes' older rows by
their number.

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
#: Writes `game/Config/Tags/CataclysmTags.ini` from the Tags sheet, which the generator above does not.
TAG_LIST = REPO_ROOT / "tools" / "generate_gameplay_tags.py"

ReapplyError = base.ReapplyError
R = base.R
A = base.A
Node = base.Node
NEC = "Necromancer_"

TAGS_SHEET = "Tags"
#: The tag only the Abomination carries, and what the Tags sheet says of it.
ABOMINATION_TAG = "Minion.Abomination"
ABOMINATION_DESCRIPTION = ("The Necromancer's Abomination and no other minion. Many Made One's row for its health "
                           "requires it.")
#: The tag of a minion with no lifespan, a thrall included. Neither giant carries it.
PERMANENT_TAG = "Minion.Permanent"

#: "While five or more of your minions are within 6 metres of you", four sentences.
FIVE_NEAR = dict(cond="minions_in_reach_at_least", cond_value=5, reach=6)
#: "For each minion you have", with no limit, and the two old rows that stopped at 20.
EACH_MINION = dict(scale="minions_held", step=1)

#: Grave Pact's "the permanent one is restored to 30% of its maximum health".
GRAVE_PACT_RESTORES_PERCENT = 30
#: Bone Armour's "A hit of more than 10% of your maximum health".
BONE_ARMOUR_HEALTH_PERCENT = 10
#: Strength in Numbers' "for 25% of the damage of that minion's own hits".
STRENGTH_IN_NUMBERS_PERCENT = 25
#: Gathering Dark's "from a minion of yours within 15 metres" and "2% area for each minion you have".
GATHERING_DARK_METRES = 15
GATHERING_DARK_AREA_PERCENT = 2
#: Marrow Feast's "you recover 1% of your maximum health", each time.
MARROW_FEAST_PERCENT = 1
#: Bone Knit's "0.25% of your maximum health each second": 0.01 for every 4, because only whole steps of a scale count.
BONE_KNIT_REGENERATION = 0.01
BONE_KNIT_STEP = 4
#: Many Made One's "+2% increased health per point", beside the 2 it takes off the Abomination's percentage.
MANY_MADE_ONE_HEALTH_PERCENT = 2
MANY_MADE_ONE_KILL_PERCENT = 2
#: Festering's "0.25% per point of the dead creature's maximum health", half of Mantle of Bone's.
FESTERING_DETONATION_PERCENT = 0.25
FESTERING_AILMENT_PERCENT = 2

_AFTER_A_DEATH_NEAR = dict(cond="minion_death_in_reach_within_seconds", cond_value=3, reach=6)
_AFTER_A_DEATH = dict(cond="seconds_after_minion_death", cond_value=3)
_AREA_FOR_EACH = R("area_of_effect", "increased", GATHERING_DARK_AREA_PERCENT, **EACH_MINION)


def _feast(wait: float) -> base.Row:
    """Marrow Feast's row with a wait between two recoveries: 0.1 seconds before the edit, none after."""
    return A("health", MARROW_FEAST_PERCENT, event="minion_death", fraction_of="maximum", trigger_cooldown=wait)


#: Each node and capstone option this edit rewrites, with the rows it held at a7a7eb685.
NODES: tuple[Node, ...] = (
    # FERVOUR: an enemy a minion kills beyond 10 metres pays as well. The flag adds no number of its own: the amount is the
    # row above it, so the two classes that share that stat keep their 10 metres (`UCataclysmFervour`).
    Node(NEC + "basic_spine_000", "Fervour",
         (R("fervour_on_enemy_death_nearby", "flat", 1),
          R("fervour_on_far_enemy_death_to_a_minion", "flat", 1)),
         before=((R("fervour_on_enemy_death_nearby", "flat", 1),),)),
    # GRAVE PACT: 30% less damage on every minion becomes a brief minion that dies for a permanent one.
    Node(NEC + "keystone_lg_kC", "Grave Pact",
         (R("another_minion_dies_for_a_permanent_one_restoring_percent", "flat", GRAVE_PACT_RESTORES_PERCENT),),
         before=((R("minion_damage_taken", "more", -30),),)),
    # MANY MADE ONE: pays from the first point without the Abomination. The new rows come after the old one.
    Node(NEC + "basic_lg_d0", "Many Made One",
         (R("abomination_kill_percent_less", "flat", MANY_MADE_ONE_KILL_PERCENT),
          R("minion_health", "increased", MANY_MADE_ONE_HEALTH_PERCENT, tags=PERMANENT_TAG),
          R("minion_health", "increased", MANY_MADE_ONE_HEALTH_PERCENT, tags=ABOMINATION_TAG)),
         before=((R("abomination_kill_percent_less", "flat", 2),),)),
    # GRAVE ROBBER: 5 Fervour for a raise becomes the dead creature's rarity, at the price a thrall of it has.
    Node(NEC + "keystone_os_kB", "Grave Robber",
         (R("minion_on_remains_takes_rarity", "flat", 1),),
         before=((A("class_resource", 5, event="minion_raised_on_remains", fraction_of="points", trigger_cooldown=0),),)),
    # FESTERING: detonates remains by itself, as Mantle of Bone does. The new rows come after the old one.
    Node(NEC + "basic_os_c0", "Festering",
         (R("remains_detonation_increased_per_ailment", "flat", FESTERING_AILMENT_PERCENT),
          R("weapon_skills_detonate_remains", "flat", 1),
          R("remains_detonation_percent_of_maximum_health", "flat", FESTERING_DETONATION_PERCENT)),
         before=((R("remains_detonation_increased_per_ailment", "flat", 2),),)),
    # BONE ARMOUR: 1% less damage for each minion becomes one big hit a minion takes for its commander.
    Node(NEC + "keystone_gr_kA", "Bone Armour",
         (R("minion_takes_hits_above_health_percent", "flat", BONE_ARMOUR_HEALTH_PERCENT),),
         before=((R("damage_taken", "more", -1, cap=20, **EACH_MINION),),)),
    # MARROW FEAST: every death pays, where a wait of a tenth of a second let one of ten together pay.
    Node(NEC + "keystone_gr_kB", "Marrow Feast", (_feast(0),), before=((_feast(0.1),),)),
    # RINGED IN BONE: 100 Crowd Control Resistance, which other effects take away, becomes an immunity.
    Node(NEC + "keystone_gr_kC", "Ringed in Bone",
         (R("immune_to_crowd_control", "flat", 1, **FIVE_NEAR), R("immune_to_slow", "flat", 1, **FIVE_NEAR)),
         before=((R("crowd_control_resistance", "flat", 100, **FIVE_NEAR), R("immune_to_slow", "flat", 1, **FIVE_NEAR)),)),
    # SHIELDING RANKS, DEATH WARD AND STEADFAST AMONG THEM: plain points, not a share of the few the character has.
    Node(NEC + "basic_gr_a0", "Shielding Ranks",
         (R("damage_reduction", "flat", 1, **FIVE_NEAR),),
         before=((R("damage_reduction", "increased", 1, **FIVE_NEAR),),)),
    Node(NEC + "basic_gr_b1", "Death Ward",
         (R("damage_reduction", "flat", 2, **_AFTER_A_DEATH_NEAR),),
         before=((R("damage_reduction", "increased", 2, **_AFTER_A_DEATH_NEAR),),)),
    Node(NEC + "basic_gr_c0", "Steadfast Among Them",
         (R("crowd_control_resistance", "flat", 2), R("crowd_control_resistance", "flat", 2, **FIVE_NEAR)),
         before=((R("crowd_control_resistance", "increased", 2),
                  R("crowd_control_resistance", "increased", 2, **FIVE_NEAR)),)),
    # BONE KNIT: a share of maximum health each second, not of the little regeneration the character has.
    Node(NEC + "basic_gr_b2", "Bone Knit",
         (R("health_regen", "flat", BONE_KNIT_REGENERATION, scale="max_health", step=BONE_KNIT_STEP, **_AFTER_A_DEATH),),
         before=((R("health_regen", "increased", 3, **_AFTER_A_DEATH),),)),
    # THE FIRST RITE'S STRENGTH IN NUMBERS: a percentage for each minion becomes the strike of each minion near what you hit.
    Node(NEC + "capstone_25", "Strength in Numbers",
         (R("minions_strike_what_you_hit_percent", "flat", STRENGTH_IN_NUMBERS_PERCENT),),
         option=3,
         before=((R("attack_damage", "more", 1, cap=20, **EACH_MINION),
                  R("spell_damage", "more", 1, cap=20, **EACH_MINION),
                  R("damage_taken", "more", -1, cap=20, **EACH_MINION)),)),
    # THE SECOND RITE'S GATHERING DARK: keeps its area, and a Heavy skill may start from a minion.
    Node(NEC + "capstone_50", "Gathering Dark",
         (_AREA_FOR_EACH,
          R("skill_starts_from_a_minion_within_metres", "flat", GATHERING_DARK_METRES, tags="Slot.Heavy")),
         option=3,
         before=((_AREA_FOR_EACH,),)),
    # THE THIRD RITE'S BOUND BONES: health for each other minion becomes a hit divided among all of them.
    Node(NEC + "capstone_100", "Bound Bones",
         (R("minion_hits_divided_among_minions", "flat", 1),),
         option=3,
         before=((R("minion_health_percent_of_yours_per_other_minion", "flat", 5),),)),
)


def tag_rows(sheet) -> list[int]:
    """The rows of the Tags sheet that declare `Minion.Abomination`."""
    return [row[0].row for row in sheet.iter_rows(min_row=2, max_col=1)
            if isinstance(row[0].value, str) and row[0].value.strip() == ABOMINATION_TAG]


def _tag_to_write(sheet) -> int:
    """The row to declare the tag on, or 0 when the sheet declares it as this script does."""
    held = tag_rows(sheet)
    if len(held) > 1:
        raise ReapplyError(f"{TAGS_SHEET!r} declares {ABOMINATION_TAG} {len(held)} times")
    if held:
        said = sheet.cell(held[0], 2).value
        if said != ABOMINATION_DESCRIPTION:
            raise ReapplyError(f"{TAGS_SHEET!r} declares {ABOMINATION_TAG} as {said!r}, which is not what this script "
                               f"writes; somebody has changed it, so a person has to look")
        return 0
    return 1 + max((cell.row for row in sheet.iter_rows(min_row=2, max_col=2) for cell in row
                    if cell.value is not None), default=1)


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Rewrite the edited nodes' and options' rows and declare the tag in the workbook at `path`; return the report."""
    book = openpyxl.load_workbook(path)
    base.refuse_what_a_save_would_lose(book)
    effects = base.plan_effects(book[base.EFFECTS_SHEET], NODES, any_tree=True)
    tag_row = _tag_to_write(book[TAGS_SHEET])
    changes = effects.changed + (1 if tag_row else 0)
    if not changes:
        return ["every row of the Necromancer tree edit and its tag are already written; nothing written"]
    report = effects.report + ([f"{TAGS_SHEET}: + {ABOMINATION_TAG}"] if tag_row else [])
    if check_only:
        return report + [f"{changes} change(s) to make; nothing written (--check)"]

    expected = {sheet.title: base._snapshot(sheet) for sheet in book.worksheets if sheet.title != base.EFFECTS_SHEET}
    if tag_row:
        for column, value in ((1, ABOMINATION_TAG), (2, ABOMINATION_DESCRIPTION)):
            book[TAGS_SHEET].cell(tag_row, column).value = value
            expected[TAGS_SHEET][(tag_row, column)] = value
    if effects.changed:
        base._write(book[base.EFFECTS_SHEET], effects)
    book.save(path)

    # READ BACK FROM DISK: the tag as written, every other sheet as it was, and the rows as planned.
    after = openpyxl.load_workbook(path)
    if [s.title for s in after.worksheets] != [s.title for s in book.worksheets]:
        raise ReapplyError("the sheets changed order or name on saving")
    for title, cells in expected.items():
        if base._snapshot(after[title]) != cells:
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
    # THE TAG LIST FIRST: the generator checks every tag a row names against it.
    return (subprocess.run([sys.executable, str(TAG_LIST)], cwd=REPO_ROOT).returncode
            or subprocess.run([sys.executable, str(GENERATOR)], cwd=REPO_ROOT).returncode)


if __name__ == "__main__":
    sys.exit(main())
