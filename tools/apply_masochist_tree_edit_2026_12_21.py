"""The Masochist tree edit of 2026-12-21, in two tree files: apply it, or take it out for tests.

    python tools/apply_masochist_tree_edit_2026_12_21.py            # write the sentences into docs/
    python tools/apply_masochist_tree_edit_2026_12_21.py --check    # say whether docs/ holds them

WHAT IT WRITES. The sentences the owner approved on 2026-12-21: twenty-six in `docs/Masochist_Class_Tree_Final.json` and one
in the Ritualist's file (Broken Will, which passes debuffs on as Empathic Link does and leaves out a stun as it does). Each
is an exact piece of text before and after; nothing else in the files changes. The rows behind the sentences are
`tools/reapply_masochist_tree_edit_workbook.py`'s, and `docs/DECISIONS.md` has the record.

`take_out` IS FOR TESTS. Earlier scripts are held to reproduce the repository's files from the state they were written
against, and this edit rewrites rows and sentences theirs wrote. They compare against copies with later scripts taken
out, made by `tools/tests/without_the_every_point_pays_batch.py` and its siblings, which take this one out first because
it is the latest. A tree file that does not hold every sentence of the edit is refused rather than half undone. In the
workbook the rows are put back as they were; a workbook that does not yet hold the edit's rows is left as it is.
"""

from __future__ import annotations

import argparse
import pathlib
import sys

import openpyxl

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import reapply_masochist_tree_edit_workbook as rows  # noqa: E402

base = rows.base

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
DOCS = REPO_ROOT / "docs"
MASOCHIST = "Masochist_Class_Tree_Final.json"
RITUALIST = "Ritualist_Class_Tree_Final.json"


class EditError(Exception):
    """A file that does not hold what the edit expects, so it is refused rather than half changed."""


#: What every sentence about damage that is not a hit says of it.
_NOT_A_HIT = " It is not a hit: it cannot critically strike, leech, apply ailments or provoke retaliation."

#: The sentence of each node or capstone option, before and after, by tree file. The first eighteen are numbered as on the
#: owner's page.
WORDS: dict[str, tuple[tuple[str, str], ...]] = {
    MASOCHIST: (
        # 1. COMMUNION OF PAIN.
        ("While you have 100 or more Fervour, you deal 20% more damage.",
         "Every second, Fervour gained above your maximum becomes a nova that deals 5% of your weapon damage for each "
         "Fervour, up to 100%, to enemies within 6 metres. The rest is lost." + _NOT_A_HIT),
        # 2. RECIPROCITY.
        ("Your Retaliation damage is increased by 1% for each point of Fervour you currently hold.",
         "Your retaliation can critically strike and applies your ailments, as your own hits do."),
        # 3. FLESH CRAVER.
        ("30% more Fervour gained from health lost to damage.",
         "Your melee hits give back, as Life Leech, a quarter of the health enemy hits took from you since your last melee "
         "hit, counting only the last 5 seconds."),
        # 4. DOCTRINE OF PAIN.
        ("You deal 4% more damage for each unique debuff on you.",
         "Every second, each enemy within 6 metres takes 15% of your weapon damage for each debuff on you that it also "
         "carries, up to 100%." + _NOT_A_HIT),
        # 5. EXSANGUINATE.
        ("A skill that costs health deals 30% more damage.",
         "When a skill costs health, paid or owed, it also strikes the three enemies nearest to you within 8 metres, each "
         "for 15% of your weapon damage for every 1% of your maximum health it cost, up to 100%. These are hits, but not "
         "melee hits."),
        # 6. BLOOD TITHE.
        ("30% more Fervour gained from health spent as an ability cost.",
         "Each time your skills have cost 10% of your maximum health in total, paid or owed, 1 second is taken off the "
         "cooldown of every skill except the one you just used."),
        # 7. STIGMATIC (25 POINTS, OPTION 3).
        ("Each debuff on you grants 4% increased damage and 4% increased health regeneration.",
         "While you carry a debuff that a cleanse can remove, a hit that would take more than 10% of your maximum health "
         "removes the oldest one and deals a third less damage, at most once every 5 seconds. The Breaking Point's Bleeding "
         "is never removed."),
        # 8. DEFICIT (100 POINTS, OPTION 1).
        ("Your damage is increased by 1% for every 2% of your maximum health you are missing or owe.",
         "Half of every health cost is owed instead of taken at once, added to Deferred Payment's share, up to the whole "
         "cost. 3 seconds after you begin to owe, all you owe drains over 5 seconds. Health you owe counts as missing for "
         "everything that asks how low your health is."),
        # 9. GLUTTON (100 POINTS, OPTION 2).
        ("You deal 1% more damage for every 10 Fervour you hold.",
         "Healing you have no room for, except health regeneration, fills a barrier of up to 1% of your maximum health for "
         "every 5 Fervour you hold; the limit falls with your Fervour. It takes damage before your health and is lost 4 "
         "seconds after such healing stops."),
        # 10. DOCTRINE MADE FLESH (100 POINTS, OPTION 3).
        ("Each debuff on you grants 3% more damage and reduces the damage that debuff deals to you by 10%.",
         "Every second, every debuff on you except a stun or Madness is also put on each enemy within 6 metres, for 2 "
         "seconds."),
        # 11. WATER TO BLOOD (25 POINTS, OPTION 1).
        ("You no longer have a mana pool. All maximum mana is converted into added maximum health, and every ability costs "
         "health instead of mana.",
         "You no longer have a mana pool. All maximum mana is converted into added maximum health, and every ability costs "
         "health instead of mana. This is a health cost like any other, with two limits: a skill cannot be used when this "
         "cost would take your last health at once, or when it is higher than your maximum health."),
        # 12. DEFERRED PAYMENT.
        ("10% per point of the health a skill costs is not taken when the skill is used. It is taken 3 seconds later.",
         "10% per point of a skill's health cost is owed instead of taken at once. 3 seconds after you begin to owe, all "
         "you owe drains over 5 seconds, later costs included. +0.1% Damage Reduction per point for every 5% of your "
         "maximum health you owe."),
        # 13. ROLLING DEBT.
        ("Paying a health cost while one is still owed extends the delay on what is owed by 0.5 seconds per point, to a "
         "maximum of 3 seconds.",
         "Paying a health cost while one is still owed extends the delay on what is owed by 0.5 seconds per point, to a "
         "maximum of 3 seconds. With The Reckoning, you begin to bleed out 0.5 seconds later per point."),
        # 14. UNSTABLE AURA.
        ("While you are at or below 50% health, you release a nova every 3 seconds dealing 10% of your weapon damage per "
         "point to enemies within 6 metres.",
         "While you are at or below 50% health, you release a nova every 3 seconds dealing 10% of your weapon damage per "
         "point to enemies within 6 metres." + _NOT_A_HIT),
        # 15. SANGUINE LEDGER.
        ("Healing never takes your Fervour below 50.",
         "When you have too little Fervour for your Ultimate, you can still use it, once every 20 seconds. Each Fervour you "
         "are short costs 1% of your current health, a health cost like any other."),
        # 16. WOUNDS THAT FEED.
        ("Healing from Life Leech does not remove Fervour.",
         "Every second, each enemy within 4 metres takes damage equal to the health your Life Leech restored in that second, "
         "up to 100% of your weapon damage." + _NOT_A_HIT),
        # 17. FLAGELLANT.
        ("Every debuff on you grants 5 Fervour per second for as long as it lasts.",
         "When an enemy carries a debuff you also carry and your damage over time on it is enough to kill it, all that "
         "damage is dealt at once. It deals no more than your damage over time had left to deal."),
        # 18. LOW LIFE.
        ("While at or below 35% health you gain 10 Fervour per second.",
         "While you are at or below 35% health, the first 100 Fervour you hold count twice for everything that counts the "
         "Fervour you hold. What you can spend, and when your Fervour is full, do not change."),
        # CEASELESS PENANCE (50 POINTS, OPTION 3), the owner's answer about a stun.
        ("Debuffs on you no longer expire while you are above 50% health.",
         "Debuffs on you, except a stun, no longer expire while you are above 50% health."),

        # ---- SEVEN SENTENCES THAT DID NOT SAY WHAT THE NODE DOES, their rows as they were; the last two with changed code
        # behind them.
        # FERVOUR, THE STARTING NODE.
        ("Health you lose generates Fervour: 1 per 1% of maximum health lost to damage, and 1 per 1% of maximum health spent "
         "as an ability cost. While you have this, healing removes Fervour at the same rate, 1 per 1% of maximum health "
         "restored, so your health regeneration is what empties it rather than a timer.",
         "Health you lose generates Fervour: 1 for each 1% of maximum health lost to damage or spent on a skill's cost, paid "
         "or owed. Damage to your energy shield or barrier counts as health lost. While you have this, healing, health "
         "regeneration included, removes 1 Fervour for each 1% of maximum health restored."),
        # DEEPER CUTS.
        ("Your skills also cost 0.5% of your current health per point, in addition to any other cost. This cost generates "
         "Fervour like any other.",
         "Your skills also cost 0.5% of your current health per point, in addition to any other cost. This cost generates "
         "Fervour like any other. Your basic attack never costs health."),
        # THE BREAKING POINT.
        ("Dropping below 50% health converts all damage you take into Bleeding over 5 seconds. The conversion lasts 3 "
         "seconds, and 0.5 seconds longer per point, and cannot happen more than once every 10 seconds.",
         "When you drop below 50% health, damage that would reach your health, except damage over time, becomes Bleeding "
         "over 5 seconds. The conversion lasts 3 seconds, plus 0.5 per point, at most once every 10 seconds. Your defences "
         "and debuff nodes do not change the Bleeding's total."),
        # THE EDGE.
        ("While at or below 20% health you take 25% less damage and your Fervour does not decrease.",
         "While at or below 20% health you take 25% less damage and healing does not remove your Fervour."),
        # BEACON OF DESPAIR.
        ("You radiate an aura that applies a random debuff to enemies within 6 metres every 3 seconds, lasting 4% longer per "
         "point. You deal 1% increased damage per point to enemies for each debuff they carry. Your auras reserve 2% reduced "
         "mana per point.",
         "Every 3 seconds, enemies within 6 metres receive one random debuff you carry, except a stun or Madness, lasting 4% "
         "longer per point. You deal 1% increased damage per point to an enemy for each debuff it carries. Your auras "
         "reserve 2% reduced mana per point."),
        # CONTAGIOUS TORMENT.
        ("When a debuff on you deals damage, enemies within 6 metres have a 5% chance per point to receive a random debuff "
         "you carry.",
         "When a debuff on you deals damage, enemies within 6 metres have a 5% chance per point to receive a random debuff "
         "you carry, except a stun or Madness."),
        # EMPATHIC LINK.
        ("When an enemy dies, its debuffs have a 10% chance per point to pass to a random enemy within 6 metres.",
         "When an enemy dies, each of its debuffs, except a stun, has a 10% chance per point to pass to a random enemy within "
         "6 metres."),
    ),
    RITUALIST: (
        # BROKEN WILL.
        ("+2% increased Spell Damage per point against enemies below half health. At 4 points: when an enemy dies, each "
         "debuff it carries has a 50% chance to pass to a random enemy within 6 metres.",
         "+2% increased Spell Damage per point against enemies below half health. At 4 points: when an enemy dies, each "
         "debuff it carries, except a stun, has a 50% chance to pass to a random enemy within 6 metres."),
    ),
}

#: (before, after): exact pieces of each tree file. Each must occur exactly once.
SENTENCES: dict[str, tuple[tuple[str, str], ...]] = {
    tree: tuple((f'"description": "{before}"', f'"description": "{after}"') for before, after in pairs)
    for tree, pairs in WORDS.items()}


def _swap(text: str, pairs, backwards: bool, where: str) -> str:
    for before, after in pairs:
        find, put = (after, before) if backwards else (before, after)
        count = text.count(find)
        if count != 1:
            raise EditError(f"{where}: expected one {find[:70]!r} and found {count}")
        text = text.replace(find, put)
    return text


def apply(folder: pathlib.Path = DOCS, check_only: bool = False) -> bool:
    """Write the edit into the tree files in `folder`; return whether anything was (or would be) written."""
    written: dict[pathlib.Path, str] = {}
    for tree, sentences in SENTENCES.items():
        path = folder / tree
        text = path.read_bytes().decode("utf-8")
        # A SENTENCE ALREADY WRITTEN IS LEFT ALONE; every other must be found exactly once as it was.
        pending = tuple(pair for pair in sentences if text.count(pair[1]) != 1)
        if pending:
            written[path] = _swap(text, pending, backwards=False, where=str(path))
    # EVERY FILE IS READ AND CHECKED BEFORE THE FIRST IS WRITTEN, so a refusal leaves both as they were.
    if not check_only:
        for path, text in written.items():
            path.write_bytes(text.encode("utf-8"))
    return bool(written)


def take_out(workbook: pathlib.Path, folder: pathlib.Path) -> None:
    """Put the tree files in `folder`, and the workbook's rows if it holds them, back as before the edit."""
    for tree, sentences in SENTENCES.items():
        path = folder / tree
        text = path.read_bytes().decode("utf-8")
        path.write_bytes(_swap(text, sentences, backwards=True, where=str(path)).encode("utf-8"))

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
