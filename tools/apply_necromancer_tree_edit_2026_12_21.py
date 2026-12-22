"""The Necromancer tree edit of 2026-12-21, in the class tree file: apply it, or take it out for tests.

    python tools/apply_necromancer_tree_edit_2026_12_21.py            # write the sentences into docs/
    python tools/apply_necromancer_tree_edit_2026_12_21.py --check    # say whether docs/ holds them

WHAT IT WRITES. The 27 sentences the owner approved on 2026-12-21, in `docs/Necromancer_Class_Tree_Final.json`. Each is an
exact piece of text before and after; nothing else in the file changes. The rows behind the sentences are
`tools/reapply_necromancer_tree_edit_workbook.py`'s, and `docs/DECISIONS.md` has the record.

`take_out` IS FOR TESTS. Earlier scripts are held to reproduce the repository's files from the state they were written
against, and this edit rewrites rows and sentences theirs wrote. They compare against copies with later scripts taken
out, made by `tools/tests/without_the_every_point_pays_batch.py` and its siblings, which take this one out first because
it is the latest. A tree file that does not hold every sentence of the edit is refused rather than half undone. In the
workbook the rows are put back as they were and the tag the edit declared is removed; a workbook that does not yet hold
the edit is left as it is.
"""

from __future__ import annotations

import argparse
import pathlib
import sys

import openpyxl

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import reapply_necromancer_tree_edit_workbook as rows  # noqa: E402

base = rows.base

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
DOCS = REPO_ROOT / "docs"
TREE = "Necromancer_Class_Tree_Final.json"


class EditError(Exception):
    """A file that does not hold what the edit expects, so it is refused rather than half changed."""


#: The sentence of each node or capstone option, before and after, in the order of the owner's page.
WORDS: tuple[tuple[str, str], ...] = (
    # GRAVE PACT.
    ("Your minions take 30% less damage.",
     "When damage would kill one of your permanent minions, the minion nearest to it that has a lifespan, within 8 "
     "metres, dies instead, and the permanent one is restored to 30% of its maximum health."),
    # GRAVE ROBBER.
    ("Raising a minion on remains refunds 5 Fervour: you gain 5, on top of the 3 Bone Fuse gives for the raise.",
     "Minions raised on an Elite's, Legendary's or Herald's remains have that rarity's size and extra health and "
     "damage, and reserve 1.5, 2 or 3 times the Fervour. A Boss counts as a Herald. The nearest remains you have room "
     "for are used; their tag shows the rarity."),
    # BONE ARMOUR.
    ("Each minion you have alive gives you 1% less damage taken, up to 20%.",
     "A hit of more than 10% of your maximum health, counted before your defences, is taken for you by your nearest "
     "minion within 6 metres that can. Each minion can do this once every 20 seconds, all of them together once every "
     "4 seconds."),
    # STRENGTH IN NUMBERS (25 POINTS, OPTION 3).
    ("1% more damage and 1% less damage taken for each minion alive, up to 20.",
     "When you hit an enemy, each of your minions within 10 metres of it strikes it too, at most once a second each, "
     "for 25% of the damage of that minion's own hits. These strikes count as the minions' own hits and kills and "
     "never set off more of them."),
    # GATHERING DARK (50 POINTS, OPTION 3).
    ("Your skills gain 2% area for each minion alive.",
     "Your Heavy skills start from you or from a minion of yours within 15 metres, whichever is nearest to where you "
     "aim, and do not detonate that minion. All your skills gain 2% area for each minion you have."),
    # BOUND BONES (100 POINTS, OPTION 3).
    ("Each minion gains 5% of your maximum health for every other minion alive.",
     "Each hit one of your minions takes, up to that minion's maximum health, is divided among all your minions in "
     "proportion to their maximum health. Damage over time is not divided."),
    # MADE ROOM.
    ("A minion of yours that is released to make room for another detonates as it goes, with the radius and damage of "
     "the skill that raised it. Your minions' detonations have +2% increased area and deal +2% increased damage per "
     "point.",
     "A minion of yours that is released to make room for a thrall or your Abomination detonates as it goes, with the "
     "radius and damage of the summon skill that raised it, or for three times its own hit if no summon skill did. A "
     "thrall, the Abomination or the Bone Colossus only disappears. Your minions' detonations have +2% increased area "
     "and deal +2% increased damage per point."),
    # MARROW FEAST.
    ("When one of your minions dies or is detonated, you recover 1% of your maximum health, up to 10% each second.",
     "When one of your minions dies or is detonated, you recover 1% of your maximum health."),
    # FERVOUR, THE STARTING NODE.
    ("Deaths around you generate Fervour: 1 each time an enemy dies within 10 metres of you or to one of your minions. "
     "While you have this, Fervour does not decay, so what you hold is held until you spend it or your minions reserve "
     "it.",
     "Deaths around you generate Fervour: 1 each time an enemy dies within 10 metres of you or to one of your minions. "
     "Your Fervour decays only if another class of yours makes it decay."),
    # SHIELDING RANKS.
    ("+1% increased Damage Reduction per point while five or more of your minions are within 6 metres of you.",
     "+1% Damage Reduction per point while five or more of your minions are within 6 metres of you."),
    # DEATH WARD.
    ("+2% increased Damage Reduction per point for 3 seconds after one of your minions dies within 6 metres of you.",
     "+2% Damage Reduction per point for 3 seconds after one of your minions dies within 6 metres of you."),
    # STEADFAST AMONG THEM.
    ("+2% increased Crowd Control Resistance per point, doubled while five or more of your minions are within 6 metres "
     "of you.",
     "+2 Crowd Control Resistance per point, doubled while five or more of your minions are within 6 metres of you."),
    # BONE KNIT.
    ("+3% increased Health Regeneration per point while one of your minions has died in the last 3 seconds.",
     "You regenerate 0.25% of your maximum health each second per point while one of your minions has died in the last "
     "3 seconds."),
    # MANY MADE ONE.
    ("Your Abomination rises sooner: each point takes 2 off the percentage of a floor's starting creatures you must "
     "kill, from 50% down to 34% at 8 points.",
     "Your permanent minions and your Abomination have +2% increased health per point. Your Abomination rises sooner: "
     "each point takes 2 off the percentage of a floor's starting creatures you must kill, from 50% down to 34% at 8 "
     "points."),
    # REFORGED.
    ("Using a summon skill when your Fervour has no room for another permanent minion restores 10% per point of the "
     "health of your most wounded permanent minion, rather than raising nothing.",
     "A skill that raises permanent minions costs no Fervour when too much of your Fervour is reserved to pay for it. "
     "With no room for another, it restores 10% per point of the maximum health of your most wounded permanent minion."),
    # RINGED IN BONE.
    ("While five or more of your minions are within 6 metres of you, you cannot be stunned, slowed or knocked back.",
     "While five or more of your minions are within 6 metres of you, nothing lowers your Movement Speed except using a "
     "skill, and no crowd control can be applied to you."),
    # THE RESTLESS DEAD (25 POINTS, OPTION 1).
    ("Enemies you or your minions kill have a chance to rise on their own as weak skeletons for 8 seconds, each with a "
     "quarter of a husk's health and damage. Each reserves 3 Fervour, so your pool is the limit and there is no "
     "separate cap.",
     "Enemies you or your minions kill have a 20% chance to rise on their own as weak skeletons for 8 seconds, each "
     "with a quarter of a husk's health and damage. Each reserves 3 Fervour, so your pool is the limit and there is no "
     "separate cap."),
    # BONE COLOSSUS (25 POINTS, OPTION 2).
    ("One giant you feed remains to over a floor; it grows with each creature's remains and shrinks when hurt.",
     "Dead creatures leave remains. The next remains rise as one giant minion that reserves 20 Fervour until it dies "
     "or you leave the floor, if your Fervour has room for it. Remains that land within 6 metres of it are consumed "
     "and raise its health, a rarer creature's more. Its size and damage follow its health."),
    # GRAVE SWAP (50 POINTS, OPTION 1).
    ("Your movement skill can swap places with any of your minions, so your army is your escape route.",
     "Aim your Movement skill within 2 metres of a minion of yours, in range and in sight, and you swap places with "
     "it. Movement skills that run for a set time or return to a mark, such as Wraithwalk and Grave Return, do not "
     "swap."),
    # SHARED FLESH (100 POINTS, OPTION 2).
    ("Damage you take is split evenly between you and your minions.",
     "Each hit you take is split evenly between you and your minions. Damage over time is not split."),
    # THE HORDE ASCENDANT (200 POINTS, OPTION 3).
    ("Whenever you cast a skill, every minion within 10 metres casts it too, at 10% of its damage.",
     "Whenever you cast a skill, every minion of yours within 10 metres of you casts it too, at 10% of its damage. "
     "They do not copy your basic attack, skills that move you, summons, gadgets, auras, buffs, channelled or charged "
     "skills, or skills that cost health, need a condition or disarm you. A copy detonates none of your minions."),
    # LIT FUSE.
    ("Your weapon skills that land on one of your own minions detonate it, whatever kind it is.",
     "Your weapon skills that land on one of your own minions detonate it, whatever kind it is, except a thrall, the "
     "Abomination or the Bone Colossus. Your basic attack does not."),
    # MASS GRAVE.
    ("Detonating a minion detonates every other minion of yours within 3 metres, each for 40% damage.",
     "Detonating a minion detonates every other minion of yours within 3 metres, each for 40% damage. Those set off no "
     "others. Thralls, the Abomination and the Bone Colossus never detonate."),
    # LIVING BOMBS (50 POINTS, OPTION 2).
    ("Your minions run at the nearest enemy and detonate on contact, and each detonation has a 50% chance to raise a "
     "husk that lasts 8 seconds where it went off.",
     "Your minions, except thralls, the Abomination and the Bone Colossus, run at the nearest enemy and detonate on "
     "contact. Each detonation has a 50% chance to raise a husk that lasts 8 seconds where it went off, if your "
     "Fervour has room for it."),
    # MANTLE OF BONE.
    ("Your weapon skills that land on remains detonate them, dealing 0.5% per point of the dead creature's maximum "
     "health to enemies within 3 metres. +0.5% increased Armor per point for each creature's remains within 6 metres "
     "of you, up to 10.",
     "Your weapon skills that land on remains detonate them, dealing 0.5% per point of the dead creature's maximum "
     "health to enemies within 3 metres. Your basic attack does not. +0.5% increased Armor per point for each "
     "creature's remains within 6 metres of you, up to 10."),
    # RIPENED.
    ("A minion of yours whose lifespan ends without being detonated has a 10% chance per point to explode anyway, for "
     "full damage, so at 10 points every one does.",
     "A minion of yours whose lifespan ends without being detonated has a 10% chance per point to explode for three "
     "times its own hit, so at 10 points every one does. This explosion is no detonation."),
    # FESTERING.
    ("Detonated remains deal +2% increased damage per point for each ailment their creature died with.",
     "Your weapon skills that land on remains detonate them, dealing 0.25% per point of the dead creature's maximum "
     "health to enemies within 3 metres. Your basic attack does not. Detonated remains deal +2% increased damage per "
     "point for each ailment their creature died with."),
)

#: (before, after): exact pieces of the tree file. Each must occur exactly once.
SENTENCES: tuple[tuple[str, str], ...] = tuple(
    (f'"description": "{before}"', f'"description": "{after}"') for before, after in WORDS)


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
    written = _swap(text, pending, backwards=False, where=str(path))
    if not check_only:
        path.write_bytes(written.encode("utf-8"))
    return True


def take_out_the_sentences(folder: pathlib.Path) -> None:
    """Put the tree file in `folder` back as before the edit."""
    path = folder / TREE
    text = path.read_bytes().decode("utf-8")
    path.write_bytes(_swap(text, SENTENCES, backwards=True, where=str(path)).encode("utf-8"))


def take_out(workbook: pathlib.Path, folder: pathlib.Path) -> None:
    """Put the tree file in `folder`, and the workbook's rows and tag if it holds them, back as before the edit."""
    take_out_the_sentences(folder)
    backwards = tuple(base.Node(node.key, node.label, node.before[0], node.option, before=(node.rows,))
                      for node in rows.NODES)
    book = openpyxl.load_workbook(workbook)
    effects = base.plan_effects(book[base.EFFECTS_SHEET], backwards, any_tree=True)
    tag_rows = rows.tag_rows(book[rows.TAGS_SHEET])
    if (effects.changed, len(tag_rows)) not in ((0, 0), (len(rows.NODES), 1)):
        raise EditError(f"{effects.changed} of the edit's {len(rows.NODES)} nodes would be taken out and its tag is "
                        f"declared {len(tag_rows)} times; the workbook holds part of the edit")
    if effects.changed:
        base._write(book[base.EFFECTS_SHEET], effects)
        book[rows.TAGS_SHEET].delete_rows(tag_rows[0])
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
