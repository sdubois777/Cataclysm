"""Give every built skill the tags its shape and parameters call for: 81 tags on 70 rows of the Weapon Skills sheet.

    python tools/apply_skill_tags_2026_12_10.py            # write the tags, then regenerate the CSVs
    python tools/apply_skill_tags_2026_12_10.py --check    # say what would change, write nothing
    python tools/apply_skill_tags_2026_12_10.py --workbook <copy.xlsx> --no-generate

WHY. The owner, 2026-12-09, on the skill tags: every skill should carry its full set of tags ("It's weird that was
missed"), because tags tie systems together and the player sees them: a row such as "projectile skills get +3
projectiles" must reach every skill tagged `Type.Projectile`. The owner's examples: "leap slam would be melee, barrow
guard would be minion, burning ground would be dot". The C++ half (ground as damage over time, a summon's arrival blow
as minion damage, a ranged basic attack's projectile tags) landed in pull request 3244; this is the workbook half.

WHAT IT WRITES into `docs/All_Things_Cataclysm.xlsx`, and nothing else: tags appended to the Tags cell of 70 rows of
the Weapon Skills sheet, each row found by its Skill Name. A Tags cell holds the authored tags only; the generator
appends the row's `Slot.*` tag. `tools/tests/test_every_skill_carries_the_tags_its_shape_requires.py` holds the rules
that decide each tag, so a skill built later is held to them as well.

  Type.Melee            22   Strike shape, Charge or Flicker movement, and a classless Leap, Blink or Recall that
                             strikes; never a `Type.Spell` strike or charge, a trap, or Echo
  Keyword.CC            28   Knockback, StunSeconds, ForcedMovement, or a Stun or Cripple effect
  Type.Buff             14   SelfBuff shape
  Keyword.Charge         6   Charge movement
  Type.Projectile        4   Projectile shape
  Type.Ranged            2   Type.Projectile always comes with Type.Ranged
  Keyword.Stagger        3   a Stagger parameter
  Type.AOE.Persistent    1   ground with a radius and a duration
  Type.Debuff            1   Debuff shape

NO TAG IS REMOVED. IT IS IDEMPOTENT: a cell already holding its new text is left alone. IT REFUSES RATHER THAN GUESSES:
a cell holding anything but its old or its new text was changed by somebody else, and nothing is written. Every other
cell of every sheet is checked unchanged by reading the workbook back.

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

import reapply_bug_batch_10_workbook as batch_10  # noqa: E402
import reapply_demonic_tree_rework_workbook as helpers  # noqa: E402
import reapply_four_area_skills_workbook_edit as four_area  # noqa: E402

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"
GENERATOR = REPO_ROOT / "tools" / "generate_datatables.py"
SHEET = "Weapon Skills"
ReapplyError = helpers.ReapplyError

#: CELLS A LATER RULING CHANGED AFTER THIS SCRIPT WROTE THEM, by skill name: the later script's text, accepted as done
#: only where that script's text before its edit is this script's text after. The owner's ruling of 2026-12-10 that
#: Ashwalk's first blow is an area attack added `Type.AOE.PointBlank` to the cell this script wrote
#: (`tools/reapply_four_area_skills_workbook_edit.py`).
LATER: dict[str, tuple[str, str]] = {name: (old, new) for name, old, new in four_area.EDITS}
#: AND BUG BATCH 10's AREA TAG OF 2026-12-23 (`tools/reapply_bug_batch_10_workbook.py`), on four of the skills below.
for _name, _held in (
        ("Death Rattle", "Item.Weapon.Greataxe, Element.Death, Type.Debuff, Type.Minion, Keyword.Summon, Trigger.OnDeath, "
                         "Type.Ranged, Keyword.CC"),
        ("Nightshade", "Item.Weapon.Fist, Element.Death, Type.Projectile, Keyword.DoT.Poison, Type.Debuff, Type.Ranged, "
                       "Keyword.CC"),
        ("Grasping Dead", "Item.Weapon.Staff, Element.Death, Type.Spell, Type.Debuff, Keyword.CC, Type.Ranged, "
                          "Type.Projectile"),
        ("Lurch", "Item.Weapon.Whip, Element.Chaos, Keyword.Stagger, Type.Melee, Keyword.CC")):
    LATER[_name] = (_held, batch_10.with_the_area_tag(_held))

#: (Skill Name, the Tags cell before, the tags appended to it).
ADDITIONS: tuple[tuple[str, str, tuple[str, ...]], ...] = (
    ("Executioner's Arc",
     'Item.Weapon.Greatsword, Element.War, Type.AOE.PointBlank, Type.Strike, Type.Melee, Keyword.CC',
     ('Keyword.Stagger',)),
    ('Pale Stride',
     'Item.Weapon.Sword, Element.Death, Type.Strike, Type.Melee, Keyword.Charge, Type.Debuff, Trigger.OnKill',
     ('Keyword.CC',)),
    ('Touch Off',
     'Item.Weapon.Sword, Element.Demonic, Type.AOE.PointBlank, Keyword.Consume, Keyword.DoT.Burn',
     ('Type.Melee',)),
    ('Earthquake',
     'Item.Weapon.Warhammer, Element.War, Type.AOE.PointBlank, Type.AOE.Persistent, Keyword.CC, Stat.Defense.Armor',
     ('Type.Melee', 'Keyword.Stagger')),
    ('Death Warrant',
     'Item.Weapon.Sword, Element.Death, Type.Debuff, Stat.Resource.ClassResource, Trigger.OnDeath, Type.Ranged',
     ('Keyword.CC',)),
    ('Grave Muster',
     'Item.Weapon.Greatsword, Element.Death, Type.Buff, Type.AOE.Aura, Type.Debuff, Keyword.Summon, Stat.Offense.Global',
     ('Keyword.CC',)),
    ('Barrow Guard',
     'Item.Weapon.Greatsword, Element.Death, Type.Minion, Type.Summon, Keyword.Summon, Type.AOE.PointBlank, Type.Debuff, Stat.Resource.ClassResource',
     ('Keyword.CC',)),
    ('Inexorable',
     'Item.Weapon.Greatsword, Element.Demonic, Type.Strike, Type.Melee, Keyword.Charge, Keyword.Stagger, Keyword.DoT.Burn',
     ('Keyword.CC',)),
    ('Fall Inward',
     'Item.Weapon.Greatsword, Element.Void, Type.AOE.PointBlank, Keyword.CC',
     ('Type.Melee',)),
    ('Barrow Leap',
     'Item.Weapon.Greatsword, Element.Death, Type.AOE.PointBlank, Type.Debuff, Keyword.Summon',
     ('Type.Melee', 'Keyword.CC')),
    ('Ashwalk',
     'Item.Weapon.Dagger, Element.Demonic, Type.AOE.Persistent, Keyword.DoT.Burn',
     ('Type.Melee',)),
    ('Savage Leap',
     'Item.Weapon.Greataxe, Element.War, Type.AOE.PointBlank, Keyword.DoT.Bleed, Keyword.CC',
     ('Type.Melee', 'Keyword.Stagger')),
    ('Recoil Dash',
     'Item.Weapon.2HCrossbow, Element.War, Type.AOE.PointBlank, Keyword.CC',
     ('Type.Melee',)),
    ('Leaping Cleave',
     'Item.Weapon.Greatsword, Element.War, Type.AOE.PointBlank, Keyword.CC',
     ('Type.Melee',)),
    ('Shockwave Leap',
     'Item.Weapon.Warhammer, Element.War, Type.AOE.PointBlank, Keyword.CC',
     ('Type.Melee',)),
    ('Headlong Charge',
     'Item.Weapon.Axe, Element.War, Type.Strike, Type.Melee, Keyword.DoT.Bleed',
     ('Keyword.CC', 'Keyword.Charge')),
    ('Grapple',
     'Item.Weapon.Crossbow, Element.War, Keyword.CC, Type.Trap',
     ('Type.Melee', 'Keyword.Charge')),
    ('Bull Rush',
     'Item.Weapon.Fist, Element.War, Type.Strike, Type.Melee, Keyword.CC',
     ('Keyword.Charge',)),
    ('Death Rattle',
     'Item.Weapon.Greataxe, Element.Death, Type.Debuff, Type.Minion, Keyword.Summon, Trigger.OnDeath, Type.Ranged',
     ('Keyword.CC',)),
    ('Shield Charge',
     'Item.Weapon.Shield, Element.War, Type.Strike, Type.Melee, Keyword.CC',
     ('Keyword.Charge',)),
    ('Cavalry Charge',
     'Item.Weapon.Spear, Element.War, Type.Strike, Type.Melee, Keyword.CC, Type.Trap',
     ('Keyword.Charge',)),
    ('Infernal Plunge',
     'Item.Weapon.Greataxe, Element.Demonic, Type.AOE.PointBlank, Keyword.DoT.Burn, Type.AOE.Persistent',
     ('Type.Melee',)),
    ('Lunge',
     'Item.Weapon.Sword, Element.War, Type.Strike, Type.Melee, Keyword.CC',
     ('Keyword.Charge',)),
    ('Open Grave',
     'Item.Weapon.Greataxe, Element.Death, Type.AOE.PointBlank, Type.AOE.Persistent, Keyword.Stagger, Keyword.CC, Keyword.Summon',
     ('Type.Melee',)),
    ('Whip Swing',
     'Item.Weapon.Whip, Element.War, Keyword.CC',
     ('Type.Melee',)),
    ('Grim Reach',
     'Item.Weapon.Spear, Element.Death, Type.Buff, Stat.Offense.Range, Type.Debuff, Trigger.OnHit',
     ('Keyword.CC',)),
    ('Bolt Trap',
     'Item.Weapon.2HCrossbow, Element.War, Keyword.CC, Type.Trap',
     ('Type.Projectile', 'Type.Ranged')),
    ('Pale Rider',
     'Item.Weapon.Spear, Element.Death, Type.Strike, Type.Melee, Keyword.Charge, Type.Debuff, Stat.Resource.ClassResource, Trigger.OnKill',
     ('Keyword.CC',)),
    ('Pale Vault',
     'Item.Weapon.Spear, Element.Death, Type.AOE.PointBlank, Type.Debuff',
     ('Type.Melee', 'Keyword.CC')),
    ('Searing Hook',
     'Item.Weapon.Fist, Element.Demonic, Type.Strike, Type.Melee, Keyword.Stagger, Keyword.DoT.Burn, Trigger.LowLife',
     ('Keyword.CC',)),
    ('Septic Hook',
     'Item.Weapon.Fist, Element.Pestilence, Type.Strike, Type.Melee, Keyword.Stagger, Keyword.DoT.Poison, Type.Debuff, Stat.Defense.Resist',
     ('Keyword.CC',)),
    ('Cinder Rush',
     'Item.Weapon.Fist, Element.Demonic, Type.Strike, Type.Melee, Keyword.Charge, Keyword.DoT.Burn, Type.AOE.Persistent',
     ('Keyword.CC',)),
    ('Retch Rush',
     'Item.Weapon.Fist, Element.Pestilence, Type.Strike, Type.Melee, Keyword.Charge, Keyword.DoT.Poison, Type.AOE.Persistent',
     ('Keyword.CC',)),
    ('Shield Wall',
     'Item.Weapon.Shield, Element.War, Stat.Defense.Global, Stat.Defense.Ranged',
     ('Type.Buff',)),
    ('Severing Rush',
     'Item.Weapon.Fist, Element.Death, Type.Strike, Type.Melee, Keyword.Charge, Keyword.DoT.Bleed',
     ('Keyword.CC',)),
    ('Nightshade',
     'Item.Weapon.Fist, Element.Death, Type.Projectile, Keyword.DoT.Poison, Type.Debuff, Type.Ranged',
     ('Keyword.CC',)),
    ('Blood Frenzy',
     'Item.Weapon.Greataxe, Element.War, Stat.Offense.Global, Keyword.DoT.Bleed',
     ('Type.Buff',)),
    ('Requiem',
     'Item.Weapon.Wand, Element.Death, Type.Spell, Type.AOE.PointBlank, Type.Debuff, Stat.Offense.Global, Stat.Resource.ClassResource',
     ('Keyword.CC',)),
    ('Fortify',
     'Item.Weapon.2HCrossbow, Element.War, Stat.Defense.Armor, Stat.Offense.Global',
     ('Type.Buff',)),
    ('Grave Return',
     'Item.Weapon.Wand, Element.Death, Type.Spell, Type.AOE.PointBlank, Keyword.Summon',
     ('Keyword.CC',)),
    ('War Shout',
     'Item.Weapon.Greatsword, Element.War, Stat.Offense.Global, Stat.Defense.Armor',
     ('Type.Buff',)),
    ('Warcry',
     'Item.Weapon.Warhammer, Element.War, Stat.Defense.Global, Stat.Offense.Global',
     ('Type.Buff',)),
    ('Grasping Dead',
     'Item.Weapon.Staff, Element.Death, Type.Spell, Type.Debuff, Keyword.CC, Type.Ranged',
     ('Type.Projectile',)),
    ('Battle Rage',
     'Item.Weapon.Axe, Element.War, Stat.Offense.Global, Stat.Offense.Speed, Trigger.OnKill',
     ('Type.Buff',)),
    ('Suppressing Fire',
     'Item.Weapon.Crossbow, Element.War, Type.AOE.Persistent, Keyword.CC, Stat.Offense.Global, Type.Ranged',
     ('Type.Projectile',)),
    ('Bone Choir',
     'Item.Weapon.Staff, Element.Death, Type.Spell, Type.Minion, Type.Summon, Keyword.Summon, Type.AOE.PointBlank, Type.Debuff, Stat.Resource.ClassResource, Type.Ranged',
     ('Keyword.CC',)),
    ('Smoke Bomb',
     'Item.Weapon.Dagger, Element.War, Type.AOE.PointBlank, Stat.Defense.Evasion, Keyword.CC',
     ('Type.AOE.Persistent', 'Type.Buff')),
    ('Wraithwalk',
     'Item.Weapon.Staff, Element.Death, Type.Spell, Keyword.Charge, Type.Debuff, Stat.Defense.Evasion',
     ('Keyword.CC',)),
    ('Iron Skin',
     'Item.Weapon.Fist, Element.War, Stat.Defense.Armor, Stat.Offense.Global',
     ('Type.Buff',)),
    ('Braced Guard',
     'Item.Weapon.Shield, Element.War, Stat.Defense.Block, Stat.Offense.Global',
     ('Type.Buff',)),
    ('Phalanx Stance',
     'Item.Weapon.Spear, Element.War, Stat.Defense.Melee, Stat.Offense.Global',
     ('Type.Buff',)),
    ('Combat Stance',
     'Item.Weapon.Sword, Element.War, Stat.Defense.Block, Stat.Offense.Global',
     ('Type.Buff',)),
    ('Entangle',
     'Item.Weapon.Whip, Element.War, Keyword.CC, Stat.Offense.Global',
     ('Type.Debuff',)),
    ('Soul Herd',
     'Item.Weapon.Whip, Element.Death, Type.AOE.PointBlank, Keyword.CC',
     ('Type.Melee',)),
    ('Lurch',
     'Item.Weapon.Whip, Element.Chaos, Keyword.Stagger',
     ('Type.Melee', 'Keyword.CC')),
    ('Annihilator',
     'Item.Weapon.Greataxe, Element.War, Type.AOE.PointBlank, Type.Channel, Keyword.DoT.Bleed, Stat.Defense.Armor',
     ('Type.Melee',)),
    ("Warlord's Decree",
     'Item.Weapon.Greatsword, Element.War, Type.AOE.PointBlank, Keyword.CC, Stat.Offense.Global',
     ('Type.Melee',)),
    ('Worldbreaker',
     'Item.Weapon.Warhammer, Element.War, Type.AOE.PointBlank, Type.AOE.Persistent, Keyword.CC, Stat.Defense.Armor',
     ('Type.Projectile', 'Type.Ranged')),
    ('Death by a Thousand Cuts',
     'Item.Weapon.Dagger, Element.War, Type.AOE.PointBlank, Keyword.DoT.Bleed, Stat.Defense.Evasion, Type.Trap',
     ('Type.Buff',)),
    ('Aegis of Dawn',
     'Item.Weapon.Warhammer, Element.Celestial, Type.Buff, Type.AOE.Aura, Keyword.Stagger',
     ('Keyword.CC',)),
    ('Sentence',
     'Item.Weapon.Warhammer, Element.Celestial, Type.Strike, Type.Melee, Keyword.Stagger, Type.Debuff, Stat.Defense.Resist',
     ('Keyword.CC',)),
    ('Molten Crush',
     'Item.Weapon.Warhammer, Element.Demonic, Type.Strike, Type.Melee, Keyword.Stagger, Keyword.DoT.Burn',
     ('Keyword.CC',)),
    ('Unchained Fury',
     'Item.Weapon.Fist, Element.War, Stat.Defense.Life, Keyword.DoT.Bleed',
     ('Type.Buff',)),
    ('Fortress',
     'Item.Weapon.Shield, Element.War, Stat.Defense.Block, Stat.Defense.Global',
     ('Type.Buff',)),
    ('Descent',
     'Item.Weapon.Warhammer, Element.Celestial, Type.AOE.PointBlank, Keyword.CC, Keyword.Stagger',
     ('Type.Melee',)),
    ('Crater',
     'Item.Weapon.Warhammer, Element.Demonic, Type.AOE.PointBlank, Type.AOE.Persistent, Keyword.Stagger, Keyword.CC, Keyword.DoT.Burn',
     ('Type.Melee',)),
    ('Upthrust',
     'Item.Weapon.Warhammer, Element.Demonic, Type.AOE.Persistent, Keyword.Stagger, Stat.Defense.Ranged, Keyword.DoT.Burn, Type.Melee',
     ('Keyword.CC',)),
    ('Bladestorm',
     'Item.Weapon.Sword, Element.War, Type.AOE.PointBlank, Keyword.DoT.Bleed, Stat.Defense.Armor',
     ('Type.Melee',)),
    ('Whirlwind of Steel',
     'Item.Weapon.Whip, Element.War, Type.AOE.Aura, Keyword.DoT.Bleed',
     ('Type.Melee', 'Keyword.CC')),
    ('Parting Shot',
     'Item.Weapon.Crossbow, Element.Death, Type.Debuff, Type.Ranged',
     ('Keyword.CC',)),
)


def _tags(text) -> list[str]:
    return [tag.strip() for tag in str(text or "").split(",") if tag.strip()]


def after_text(before: str, added: tuple[str, ...]) -> str:
    """The cell's new text: its tags, then the added ones, joined as the sheet writes them."""
    return ", ".join(_tags(before) + list(added))


def plan(book) -> list[tuple[object, str, str]]:
    """(cell, new text, what it is) for every cell to write; refuses a cell somebody changed."""
    sheet = book[SHEET]
    header = [cell.value for cell in sheet[1]]
    name_at, tags_at = header.index("Skill Name"), header.index("Tags")
    writes = []
    for skill, before, added in ADDITIONS:
        found = [row for row in sheet.iter_rows(min_row=2) if row[name_at].value == skill]
        if len(found) != 1:
            raise ReapplyError(f"{SHEET!r}: {len(found)} rows are named {skill!r}, not one. Nothing was written")
        cell = found[0][tags_at]
        after = after_text(before, added)
        if _tags(cell.value) == _tags(after):
            continue
        later = LATER.get(skill)
        if later and _tags(later[0]) == _tags(after) and _tags(cell.value) == _tags(later[1]):
            continue
        if _tags(cell.value) != _tags(before):
            raise ReapplyError(f"{skill}'s Tags read {cell.value!r}, neither {before!r} nor {after!r}: somebody has "
                               f"changed them since. Nothing was written")
        writes.append((cell, after, f"{skill}: + {', '.join(added)}"))
    return writes


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Append the tags the workbook at `path` lacks; return the report."""
    book = openpyxl.load_workbook(path)
    helpers.refuse_what_a_save_would_lose(book)
    writes = plan(book)
    if not writes:
        return ["every skill already carries these tags; nothing written"]
    report = [what for _, _, what in writes]
    if check_only:
        return report + [f"{len(writes)} cell(s) to write; nothing written (--check)"]
    before = {sheet.title: helpers._snapshot(sheet) for sheet in book.worksheets}
    changed = {(cell.parent.title, cell.row, cell.column): text for cell, text, _ in writes}
    for cell, text, _ in writes:
        cell.value = text
    book.save(path)
    after = openpyxl.load_workbook(path)
    for title, cells in before.items():
        expected = dict(cells)
        for (sheet_title, row, column), text in changed.items():
            if sheet_title == title:
                expected[(row, column)] = text
        if helpers._snapshot(after[title]) != expected:
            raise ReapplyError(f"the sheet {title!r} did not read back as written")
    if plan(after):
        raise ReapplyError("the workbook did not read back with the tags written")
    return report + [f"wrote {len(writes)} cell(s); no other cell or sheet changed"]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--check", action="store_true",
                        help="report what would change and write nothing; exit 1 if anything would")
    parser.add_argument("--no-generate", action="store_true", help="write the tags without regenerating the CSVs")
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
    return subprocess.run([sys.executable, str(GENERATOR), "--workbook", str(args.workbook)],
                          cwd=REPO_ROOT).returncode


if __name__ == "__main__":
    sys.exit(main())
