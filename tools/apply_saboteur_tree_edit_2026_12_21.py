"""The Saboteur tree edit of 2026-12-21, in the Saboteur's and the Ritualist's tree files: apply it, or take it out for tests.

    python tools/apply_saboteur_tree_edit_2026_12_21.py            # write the sentences into docs/
    python tools/apply_saboteur_tree_edit_2026_12_21.py --check    # say whether docs/ holds them

WHAT IT WRITES. The 26 sentences of `docs/Saboteur_Class_Tree_Final.json` the owner approved on 2026-12-21 ("saboteur changes
look good to me."), word for word as the page states them, and the eight of `docs/Ritualist_Class_Tree_Final.json` that count
the character's minions, each of which now says "not counting traps and gadgets" (the owner's answer to question 7 of that
page). The Ritualist's Fervour says besides that a trap's or gadget's death pays its 5 as a minion's does, because only the
count leaves them out. Each is an exact piece of text before and after; nothing else in the files changes. The rows behind
the sentences are `tools/reapply_saboteur_tree_edit_workbook.py`'s, and `docs/DECISIONS.md` has the record.

`take_out` IS FOR TESTS. Earlier scripts are held to reproduce the repository's files from the state they were written
against, and this edit rewrites rows and sentences theirs wrote. They compare against copies with later scripts taken
out, made by `tools/tests/without_the_war_trees_rows.py` and its siblings, which take this one out first because it is
the latest. A tree file that does not hold every sentence of the edit is refused rather than half undone. In the workbook
the rows are put back as they were; a workbook that does not yet hold the edit's rows is left as it is, because the
workbook is written after the code merges.
"""

from __future__ import annotations

import argparse
import pathlib
import sys

import openpyxl

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import reapply_saboteur_tree_edit_workbook as rows  # noqa: E402

base = rows.base

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
DOCS = REPO_ROOT / "docs"
TREE = "Saboteur_Class_Tree_Final.json"
RITUALIST_TREE = "Ritualist_Class_Tree_Final.json"


class EditError(Exception):
    """A file that does not hold what the edit expects, so it is refused rather than half changed."""


#: (before, after): exact pieces of the Saboteur's tree file, in the order of the lines of the page. Each must occur exactly
#: once. Lines 5 and 20 changed no sentence.
SABOTEUR: tuple[tuple[str, str], ...] = (
    # 1. SATURATION.
    ('"description": "+5% evasion chance for each of your active traps, up to 5 traps."',
     '"description": "Each hit you evade leaves at your feet an armed copy of the last trap you placed, no more than '
     'once a second. The copy reserves 1 Fervour and lasts 4 seconds; with no room, none appears. Traps from '
     'Ultimates and Movement skills do not count."'),
    # 2. OVERWHELMING PRESENCE.
    ('"description": "While your Fervour has no room to reserve another trap, you deal 50% more trap damage and trap '
     'trigger radius is doubled."',
     '"description": "When your Fervour has no room for a trap you place, your oldest traps that reserve Fervour '
     'disappear until it fits, and the new trap deals 50% more damage. If that would not make enough room, none of '
     'them disappears."'),
    # 3. MECHANICAL FAMILIAR.
    ('"description": "Your gadgets reserve 15% reduced Fervour. Your gadgets gain +1% bonus damage and +5% bonus HP '
     'per 10 Fervour."',
     '"description": "Your gadgets evade hits with your own evasion chance. A hit that one of them evades counts as '
     'one you evaded, no more than once a second."'),
    # 4. ARMY OF ONE.
    ('"description": "Each active gadget on the battlefield grants you +15% damage, +8% evasion chance, and +15 '
     'maximum Fervour. These bonuses update in real time as gadgets are deployed or destroyed."',
     '"description": "When one of your gadgets hits an enemy, you also strike the enemy nearest to you, within 10 '
     'metres, for 25% of that hit\'s damage, no more than once a second for each gadget. This strike sets off no '
     'other effect."'),
    # 6. TRAIL OF WIRE (THE SECOND OATH, OPTION 1).
    ('"description": "Each time you use your movement skill, the last trap you placed is placed again where the '
     'movement began, armed at once."',
     '"description": "Each time you use your movement skill, an armed copy of the last trap you placed appears where '
     'the movement began. The copy reserves 1 Fervour and lasts 4 seconds; with no room, none appears. Traps from '
     'Ultimates and Movement skills do not count."'),
    # 7. WHERE THEY FALL (THE FINAL OATH, OPTION 1).
    ('"description": "An enemy killed within 10 metres of one of your traps or gadgets leaves an armed copy of the '
     'last trap you placed where it fell. The copy reserves 1 Fervour and lasts 4 seconds."',
     '"description": "An enemy killed within 10 metres of your traps or gadgets leaves an armed copy of the last trap'
     ' you placed. The copy reserves 1 Fervour and lasts 4 seconds; with no room, none appears. Traps from Ultimates '
     'and Movement skills do not count."'),
    # 8. SCATTERSHOT.
    ('"description": "When you deploy a trap, there is a 10% chance per point to deploy an additional trap at a '
     'random nearby location, which reserves Fervour as normal."',
     '"description": "When you place a trap, you have a 10% chance per point to place a second one nearby, which '
     'reserves Fervour as any trap does. Traps from Ultimates and Movement skills do not count."'),
    # 9. PRECISION PLACEMENT. Its last sentence, on Scrap Mines, is not the page's: accepted by the coordinating session on
    # 2026-12-22.
    ('"description": "You may only have one active trap at a time. That trap gains +10% damage and +25% area of '
     'effect for every 4 traps your maximum Fervour could hold. Anything that lowers what your traps reserve, or '
     'raises your maximum Fervour, still counts toward it."',
     '"description": "Only one trap you placed can stand at a time; placing another removes it. That trap and any '
     'copies gain +10% damage and +25% area of effect for every 4 traps your maximum Fervour could hold, counting '
     'everything that lowers what a trap reserves. The shot of a trap that Scrap Mines leaves gains this too."'),
    # 10. COORDINATED STRIKE.
    ('"description": "Once per second when you hit an enemy your nearest active gadget also attacks that enemy '
     'dealing +8% bonus damage per point. At 4 points: This effect triggers for all active gadgets simultaneously."',
     '"description": "Once every 3 seconds, when you hit an enemy, your nearest gadget also attacks that enemy for 8%'
     ' more damage per point. At 4 points: All your gadgets do."'),
    # 11. SYNCHRONIZED.
    ('"description": "When one of your traps is triggered, the nearest active gadget immediately fires at the '
     'triggering enemy. When one of your gadgets is destroyed, the nearest active trap triggers instantly."',
     '"description": "When one of your traps is triggered, the nearest active gadget immediately fires at the '
     'triggering enemy, no more than once a second. When one of your gadgets is destroyed, the nearest active trap '
     'triggers instantly."'),
    # 12. EFFICIENT DESIGN.
    ('"description": "A gadget you place reserves 1% reduced Fervour per point for each other gadget you have '
     'active."',
     '"description": "A gadget you place reserves 1% reduced Fervour per point for each other gadget you have active,'
     ' up to 5."'),
    # 13. REINFORCED HOUSING.
    ('"description": "Traps are not consumed when triggered. After its first trigger a trap reserves 15 more Fervour '
     'while it stands, reduced by 1 per point; with no room for that reserve, the trap is used up. At 5 points: Each '
     'subsequent trigger deals 20% more damage than the last."',
     '"description": "A triggered trap stays and reserves 15 more Fervour once, reduced by 1 per point; with no room,'
     ' it is used up. It can trigger again only after 3 seconds. At 5 points: Each earlier trigger gives it 20% more '
     'damage, up to 100% more."'),
    # 14. HAIR TRIGGER.
    ('"description": "+10% trap trigger radius per point. At 5 points: Traps arm instantly upon placement instead of '
     'after a 1 second delay."',
     '"description": "+10% trap trigger radius per point. At 5 points: +100% trap arming speed."'),
    # 15. VOLATILE CASING.
    ('"description": "Each active trap on the battlefield reduces the arming delay of all your other traps by 0.1 '
     'seconds per point, to a minimum of 0.1 seconds."',
     '"description": "Your traps deal 1% increased damage per point for each trap you have active, up to 10."'),
    # 16. PRESSURE SENSITIVE.
    ('"description": "Traps apply a 20% slow per point to triggered enemies for 2 seconds. At 4 points: Enemies '
     'slowed by your traps also take +15% increased damage from all trap sources."',
     '"description": "Traps apply a 12% slow per point to triggered enemies for 2 seconds. At 4 points: Enemies '
     'slowed by your traps also take +15% increased damage from all trap sources."'),
    # 17. STEADY POWER.
    ('"description": "Each active gadget reserves 2 more Fervour while it stands. Your gadgets gain +4% damage per '
     'point for each point of Fervour above 50% of your maximum that you currently have."',
     '"description": "Each active gadget reserves 2 more Fervour while it stands. Your gadgets gain +0.5% damage per '
     'point for each point of Fervour above 50% of your maximum that you currently have."'),
    # 18. VOLATILE MIXTURE.
    ('"description": "+3% trap and explosive area of effect per point. At 5 points: Trap explosions leave a burning '
     'patch for 2 seconds dealing 10% of their damage per second."',
     '"description": "+3% trap area of effect per point. At 5 points: Trap explosions leave a burning patch for 2 '
     'seconds dealing 10% of their damage per second."'),
    # 19. DEATH GROUND.
    ('"description": "+3% DoT damage per point applied by traps. At 6 points: Enemies standing in an area where a '
     'trap was triggered continue to take DoT damage for 3 seconds."',
     '"description": "+3% DoT damage per point applied by traps. At 6 points: Damage over time from your traps lasts '
     '50% longer."'),
    # 21. TINKERER.
    ('"description": "+3% gadget damage per point. At 6 points: Gadgets have 8% increased HP per point invested '
     'beyond 6."',
     '"description": "+3% gadget damage per point. From 6 points: Your gadgets have 8% increased HP for the sixth '
     'point and each one after it."'),
    # 22. FIELD ENGINEER.
    ('"description": "+12% gadget attack speed per point. At 4 points: Deploying a gadget does not interrupt any '
     'action you are currently performing."',
     '"description": "+12% gadget attack speed per point. At 4 points: You can use a skill that places a gadget while'
     ' you are using another skill."'),
    # 23. COMBAT ENGINEER.
    ('"description": "+8% gadget attack range per point for each active gadget on the battlefield. At 5 points: '
     'Gadgets can attack enemies through terrain within their range."',
     '"description": "+8% gadget attack range per point for each gadget you have active, up to 5. At 5 points: Your '
     'gadgets\' shots pass through walls."'),
    # 24. TRAPSMITH.
    ('"description": "+6% trap arming speed per point. At 4 points: Traps can be placed while moving without '
     'interrupting your movement."',
     '"description": "+6% trap arming speed per point. At 4 points: +10% movement speed for 2 seconds after you place'
     ' a trap."'),
    # 25. BOLTED TOGETHER (THE THIRD OATH, OPTION 2).
    ('"description": "A gadget you place within 4 metres of another of yours is bolted onto it: one gadget, with '
     'their health added together, that fires all their attacks with 10% more damage for each gadget in it."',
     '"description": "A gadget you place within 4 metres of another of yours is bolted onto it: one gadget, with '
     'their health added together, that fires all their attacks with 10% more damage for each gadget in it. The '
     'damage from Overcharge and the attack speed from Overclock count only once."'),
    # 26. JURY RIGGED.
    ('"description": "Your gadgets cannot be destroyed. Instead, when they would be destroyed they are reduced to 1 '
     'HP and gain +100% damage and +100% attack speed until repaired to full HP. Can only trigger once per gadget per'
     ' deployment."',
     '"description": "The first time a gadget would be destroyed, it stays at 1 HP instead. From then on it has 100% '
     'increased damage and attack speed while it is below full HP."'),
    # 27. OVERCAUTIOUS.
    ('"description": "+4% evasion chance per point while any of your gadgets are under attack."',
     '"description": "+4% evasion chance per point for 2 seconds after one of your gadgets is hit."'),
    # 28. FERVOUR.
    ('"description": "Placing a trap or a gadget generates Fervour, and so does one of them dealing damage or '
     'triggering: 1 for each trap placed, 1 for each gadget placed, 1 each time a trap triggers and 1 for each blow '
     'one of them lands. It adds no rule about emptying, so your Fervour does not decay on its own."',
     '"description": "Placing a trap or a gadget generates Fervour, and so does one of them dealing damage or '
     'triggering: 1 for each trap placed, 1 for each gadget placed, 1 each time a trap triggers and 1 for each blow '
     'one of them lands. Your Fervour decays only if another class of yours makes it decay."'),
)

#: The same of the Ritualist's tree file.
RITUALIST: tuple[tuple[str, str], ...] = (
    # FERVOUR.
    ('"description": "Your minions generate Fervour: 1 per second for each minion you have, and 5 when one of them '
     'dies. An enemy that dies carrying a curse you laid on it rises as a lesser imp that fights for you for 20 '
     'seconds and reserves 10 Fervour while it is out, if your maximum Fervour has room for it. While you have this, '
     'Fervour does not decay, so what you hold is held until you spend it or reserve it."',
     '"description": "Your minions generate Fervour: 1 per second for each minion you have, not counting traps and '
     'gadgets, and 5 when a minion, trap or gadget of yours dies. An enemy that dies carrying a curse you laid on it '
     'rises as a lesser imp that fights for you for 20 seconds and reserves 10 Fervour while it is out, if your '
     'maximum Fervour has room for it. While you have this, Fervour does not decay, so what you hold is held until '
     'you spend it or reserve it."'),
    # ATTENDANT.
    ('"description": "+1% increased Spell Damage per point for each minion you have."',
     '"description": "+1% increased Spell Damage per point for each minion you have, not counting traps and gadgets."'),
    # PRESS THE ADVANTAGE.
    ('"description": "+2% increased Spell Damage per point for each minion you have."',
     '"description": "+2% increased Spell Damage per point for each minion you have, not counting traps and gadgets."'),
    # LEGION.
    ('"description": "+1% increased Minion Damage per point for each minion you have."',
     '"description": "+1% increased Minion Damage per point for each minion you have, not counting traps and '
     'gadgets."'),
    # BOUND SERVANTS (THE FIRST PACT, OPTION 1).
    ('"description": "Your minions deal 5% increased damage and have 5% increased health for each minion you have."',
     '"description": "Your minions deal 5% increased damage and have 5% increased health for each minion you have, '
     'not counting traps and gadgets."'),
    # WALL OF SERVANTS (THE SECOND PACT, OPTION 2).
    ('"description": "You take 1% less damage for each minion you have, up to 20% less."',
     '"description": "You take 1% less damage for each minion you have, not counting traps and gadgets, up to 20% '
     'less."'),
    # SET THE PACK ON (THE THIRD PACT, OPTION 1).
    ('"description": "Enemies you have damaged in the last 2 seconds take 3% more damage from your minions for each '
     'minion you have."',
     '"description": "Enemies you have damaged in the last 2 seconds take 3% more damage from your minions for each '
     'minion you have, not counting traps and gadgets."'),
    # HOLLOW CROWN (THE FINAL PACT, OPTION 2).
    ('"description": "Each minion you have grants you 4% more damage and 4% increased Maximum Energy Shield."',
     '"description": "Each minion you have, not counting traps and gadgets, grants you 4% more damage and 4% '
     'increased Maximum Energy Shield."'),
)

#: Every tree file the edit writes, with its pairs.
TREES: dict[str, tuple[tuple[str, str], ...]] = {TREE: SABOTEUR, RITUALIST_TREE: RITUALIST}

#: Every pair, whichever file it is of.
SENTENCES = SABOTEUR + RITUALIST

#: What stands before a sentence in each piece above; a quotation mark stands after it.
_KEY = '"description": "'

#: Every pair as plain sentences, for tests that read the generated node table.
WORDS = tuple((before[len(_KEY):-1], after[len(_KEY):-1]) for before, after in SENTENCES)


def _swap(text: str, pairs, backwards: bool, where: str) -> str:
    for before, after in pairs:
        find, put = (after, before) if backwards else (before, after)
        count = text.count(find)
        if count != 1:
            raise EditError(f"{where}: expected one {find[:70]!r} and found {count}")
        text = text.replace(find, put)
    return text


def apply(folder: pathlib.Path = DOCS, check_only: bool = False) -> bool:
    """Write the edit into the two tree files in `folder`; return whether anything was (or would be) written. Neither file is
    written when one of them is refused."""
    written = {}
    for name, pairs in TREES.items():
        path = folder / name
        text = path.read_bytes().decode("utf-8")
        # A SENTENCE ALREADY WRITTEN IS LEFT ALONE; every other must be found exactly once as it was.
        pending = tuple(pair for pair in pairs if text.count(pair[1]) != 1)
        if pending:
            written[path] = _swap(text, pending, backwards=False, where=str(path))
    if not check_only:
        for path, text in written.items():
            path.write_bytes(text.encode("utf-8"))
    return bool(written)


def take_out(workbook: pathlib.Path, folder: pathlib.Path) -> None:
    """Put the tree files in `folder`, and the workbook's rows and enchantment if it holds them, back as before the edit."""
    for name, pairs in TREES.items():
        path = folder / name
        text = path.read_bytes().decode("utf-8")
        path.write_bytes(_swap(text, pairs, backwards=True, where=str(path)).encode("utf-8"))

    backwards = tuple(base.Node(node.key, node.label, node.before[0], node.option, before=(node.rows,))
                      for node in rows.NODES)
    book = openpyxl.load_workbook(workbook)
    effects = base.plan_effects(book[base.EFFECTS_SHEET], backwards, any_tree=True)
    cells = rows.enchantment_cells(book, backwards=True)
    changed, whole = effects.changed + len(cells), len(rows.NODES) + len(rows.ENCHANTMENT_CELLS)
    if changed not in (0, whole):
        raise EditError(f"{changed} of the edit's {whole} changes would be taken out; the workbook holds part of the edit")
    if changed:
        base._write(book[base.EFFECTS_SHEET], effects)
        for title, row, column, value in cells:
            book[title].cell(row, column).value = value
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
