"""The Bulwark tree edit of 2026-12-21, in the Bulwark's tree file: apply it, or take it out for tests.

    python tools/apply_bulwark_tree_edit_2026_12_21.py            # write the sentences into docs/
    python tools/apply_bulwark_tree_edit_2026_12_21.py --check    # say whether docs/ holds them

WHAT IT WRITES. The sentences of `docs/Bulwark_Class_Tree_Final.json` the owner approved on 2026-12-21 ("Other
than that, this looks really good"), with Last Resort's heal as the coordinating session ruled it the same day and
Titan's Blood's last sentence as it accepted it. Each is an exact piece of text before and after; nothing else in the
file changes. The rows behind the sentences are `tools/reapply_bulwark_tree_edit_workbook.py`'s, and `docs/DECISIONS.md`
has the record.

`take_out` IS FOR TESTS. Earlier scripts are held to reproduce the repository's files from the state they were written
against (`tools/tests/test_war_trees_data_rows_scripts.py`, `test_war_vows_v1_scripts.py` and their siblings), and this
edit rewrites rows and sentences theirs wrote. They compare against copies with later scripts taken out, made by
`tools/tests/without_the_war_trees_rows.py`, which takes this one out first because it is the latest. A tree file that
does not hold every sentence of the edit is refused rather than half undone. In the workbook the rows are put back as
they were; a workbook that does not yet hold the edit's rows is left as it is, because the workbook is written after the
code merges.
"""

from __future__ import annotations

import argparse
import pathlib
import sys

import openpyxl

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import reapply_bulwark_tree_edit_workbook as rows  # noqa: E402

base = rows.base

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
DOCS = REPO_ROOT / "docs"
TREE = "Bulwark_Class_Tree_Final.json"


class EditError(Exception):
    """A file that does not hold what the edit expects, so it is refused rather than half changed."""


#: (before, after): exact pieces of the tree file. Each must occur exactly once.
SENTENCES: tuple[tuple[str, str], ...] = (
    # BATTLE SCARS.
    ('"description": "+10% Maximum Fervour per point. At 8 points: Fervour no longer decays while you are in '
     'combat."',
     '"description": "+10% Maximum Fervour per point. At 8 points: out of combat, your Fervour decays at 2.5 per '
     'second rather than 5."'),
    # BLOOD AND SWEAT.
    ('"description": "Killing an enemy generates 1 Fervour, up to 5 per second."',
     '"description": "Every second, if you have been hit in the last 4 seconds, gain 3 Fervour."'),
    # MEAT SHIELD.
    ('"description": "+4% Maximum HP per point. Each 1,000 Maximum HP increases your maximum Fervour by 3."',
     '"description": "+4% Maximum HP per point. +0.25 maximum Fervour per point for each 1,000 Maximum HP you '
     'have."'),
    # MOUNTAIN'S WRATH.
    ('"description": "Once every 10 seconds, your next attack deals bonus damage equal to 5% of your Maximum HP."',
     '"description": "Every third hit you deal within 4 seconds also strikes every enemy within 4 metres of you '
     'for 3% of your Maximum HP."'),
    # AURA OF PAIN.
    ('"description": "+5% aura retaliation damage per point. Enemies within 3 meters take retaliation damage '
     'equal to a percentage of damage dealt to you. Your auras reserve 2% reduced mana per point."',
     '"description": "+5% retaliation damage per point. Your retaliation also strikes every enemy within 3 metres '
     'of you, not only your attacker. Your auras reserve 2% reduced mana per point."'),
    # SPREADING THORNS.
    ('"description": "+1 meter to retaliation aura radius per point. At 4 points: Enemies killed within the aura '
     'explode, dealing 100% of your retaliation damage to every enemy within 4 meters."',
     '"description": "+1 metre to your retaliation radius per point. At 4 points: Enemies killed within that '
     'radius explode, dealing 100% of your retaliation damage to every enemy within 4 metres."'),
    # WRATHFUL PRESENCE.
    ('"description": "Your retaliation aura now pulses every second, dealing damage equal to 5% of all damage you '
     'have taken in the last 5 seconds to all nearby enemies."',
     '"description": "Every second, you strike every enemy within 4 metres (or your retaliation radius, if '
     'larger) for 5% of the damage that hits have dealt you in the last 5 seconds. Damage over time does not '
     'count."'),
    # BLOOD FOR BLOOD.
    ('"description": "50% of all damage you take is reflected back to the attacker. This reflection ignores '
     'resistances, armour and damage reduction and cannot be blocked or evaded. The reflection percentage '
     'increases by 1% for every 2% of your maximum Fervour currently held, up to 100% at full Fervour."',
     '"description": "50% of the damage of every hit you take is reflected back to the attacker. Auras and damage '
     'over time are not reflected. This reflection ignores resistances, armour and damage reduction and cannot be '
     'blocked or evaded. The reflection percentage increases by 1% for every 2% of your maximum Fervour currently '
     'held, up to 100% at full Fervour."'),
    # SHIELD OATH (THE FIRST OATH, OPTION 1).
    ('"description": "Blocking an attack restores 2% of your Maximum HP."',
     '"description": "Your Block Chance is doubled. Each block removes half as much of the hit as it otherwise '
     'would."'),
    # TITAN'S BLOOD (THE SECOND OATH, OPTION 2).
    ('"description": "Your HP regeneration is doubled."',
     '"description": "For every 10 seconds in continuous combat, you have 10% more Maximum HP, up to 50% more. '
     'Leaving combat loses it. The extra Maximum HP starts empty; health above your Maximum HP when it is lost is '
     'lost."'),
    # SLICE 2, THE FERVOUR SOAK.
    # UNBROKEN.
    ('"description": "You cannot be stunned while above 50 Fervour."',
     '"description": "While above 50 Fervour, you cannot be stunned, and 15% of the damage of each hit you take '
     'is taken from your Fervour instead of your health: 1 Fervour for each 1% of your Maximum HP."'),
    # BLOODIED BUT UNBROKEN (THE THIRD OATH, OPTION 2).
    ('"description": "Your retaliation damage is increased by 1% for every 1% of your Maximum HP you are '
     'missing."',
     '"description": "While you hold Fervour, a hit cannot take your health below 1. The damage it would have '
     'dealt past that is taken from your Fervour instead, 1 Fervour for each 1% of your Maximum HP. If your '
     'Fervour cannot pay all of it, the hit kills you."'),
    # SLICE 3, LAST RESORT.
    # LAST RESORT.
    ('"description": "When you drop below 20% HP, instantly gain 50 Fervour. Can only trigger once every 60 '
     'seconds."',
     '"description": "When you drop below 20% HP, spend all your Fervour and heal 0.25% of your Maximum HP for '
     'each Fervour spent, up to 30% of your Maximum HP. Can only trigger once every 60 seconds."'),
    # SLICE 4.
    # FLESH OATH (THE FIRST OATH, OPTION 2).
    ('"description": "Regenerate 1% of your current HP per second."',
     '"description": "Every second, regenerate health equal to 2% of the damage your Armor and damage reduction '
     'prevented from hits in the last 10 seconds."'),
    # SLICE 5.
    # BLOOD OATH (THE FIRST OATH, OPTION 3).
    ('"description": "Your retaliation damage ignores 25% of enemy resistances."',
     '"description": "Each attack you make also deals, to its target, all the retaliation damage you have dealt '
     'since your previous attack."'),
)


def _swap(text: str, pairs, backwards: bool, where: str) -> str:
    for before, after in pairs:
        find, put = (after, before) if backwards else (before, after)
        count = text.count(find)
        if count != 1:
            raise EditError(f"{where}: expected one {find[:70]!r} and found {count}")
        text = text.replace(find, put)
    return text


def apply(folder: pathlib.Path = DOCS, check_only: bool = False) -> bool:
    """Write the edit into the tree file in `folder`; return whether anything was (or would be) written."""
    path = folder / TREE
    text = path.read_bytes().decode("utf-8")
    # A SENTENCE ALREADY WRITTEN IS LEFT ALONE; every other must be found exactly once as it was.
    pending = tuple(pair for pair in SENTENCES if text.count(pair[1]) != 1)
    if not pending:
        return False
    if not check_only:
        path.write_bytes(_swap(text, pending, backwards=False, where=str(path)).encode("utf-8"))
    return True


def take_out(workbook: pathlib.Path, folder: pathlib.Path) -> None:
    """Put the tree file in `folder`, and the workbook's rows if it holds them, back as before the edit."""
    path = folder / TREE
    text = path.read_bytes().decode("utf-8")
    path.write_bytes(_swap(text, SENTENCES, backwards=True, where=str(path)).encode("utf-8"))

    backwards = tuple(base.Node(node.key, node.label, node.before[0], node.option, before=(node.rows,))
                      for node in rows.NODES)
    book = openpyxl.load_workbook(workbook)
    effects = base.plan_effects(book[base.EFFECTS_SHEET], backwards, any_tree=True)
    if effects.changed not in (0, len(rows.NODES)):
        raise EditError(f"{effects.changed} of the edit's {len(rows.NODES)} nodes would be taken out; the workbook "
                        f"holds part of the edit")
    if effects.changed:
        base._write(book[base.EFFECTS_SHEET], effects)
        book.save(workbook)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="write nothing; exit 1 if docs/ lacks the edit")
    args = parser.parse_args(argv)
    try:
        changed = apply(check_only=args.check)
    except EditError as error:
        print(f"Refused: {error}", file=sys.stderr)
        return 2
    print(("would write" if args.check else "wrote") + " the edit" if changed else "docs/ already holds the edit")
    return 1 if (args.check and changed) else 0


if __name__ == "__main__":
    sys.exit(main())
