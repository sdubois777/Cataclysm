"""The design workbook's corrections of bug batch 10, 2026-12-23. `docs/DECISIONS.md` has the entry.

    python tools/reapply_bug_batch_10_workbook.py            # write, then run tools/generate_datatables.py
    python tools/reapply_bug_batch_10_workbook.py --check    # say what would change, write nothing

WHY A SCRIPT: `docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge, so whichever workbook development holds when
the branch lands, this is run on it and redoes these cells and nothing else.

WHAT IT WRITES:

- WEAPON SKILLS, TAGS: ten skills that strike or curse everything in a circle get `Type.AOE.PointBlank`, so the circle grows
  with area of effect. Grapple is not among them: only the mine it leaves grows, and the code gives the mine the tag.
- WEAPON SKILLS, DESCRIPTIONS: the pits of Crater and Open Grave are 10 metres across, as they always were.
- WEAPON SKILLS, SHAPE PARAMS: six skills of War do what their sentences say. Shield Bash adds what was blocked, and its last
  sentence says which block: the largest of the 3 seconds. Ballista's
  bolts pin, Shockwave Leap and Whip Swing stun whom they name, Iron Fortress stands round its user, Gut Wire is a wire.
- ENCHANTMENTS and ENCHANTMENT EFFECTS: Earthquake and Gravepoint strike "twice" and no longer "twice at once", and
  Quench's second cut "follows" and no longer "follows at once", because a repeat starts when the first blow has landed.
  The three rows get a new name by it (`FCataclysmEnchantmentRenames`).
- ENCHANTMENTS and ENCHANTMENT EFFECTS: the four lines that turn the special or the ultimate ability into a trap or a gadget
  name the one skill they leave alone, Trade Places and Under Its Skin.

Rows are found by name, never by position. It refuses a cell that holds neither the old nor the new, reads the file back
and refuses if any other cell changed. Run on a workbook that already holds the edit, it finds nothing to write.
"""

from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys

import openpyxl

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from generate_datatables import row_name  # noqa: E402
from reapply_skill_damage_workbook import refuse_what_a_save_would_lose, snapshot  # noqa: E402

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"

AREA = "Type.AOE.PointBlank"
ELEMENT = "Element."
GROWS = ("Impaler", "Nightshade", "Grasping Dead", "Veilstep", "Lurch", "Death Rattle", "Soul Snare", "Unmaking",
         "Dread Whisper", "Hex of Cinders")

PITS = (("Crater", "a pit 5 meters across", "a pit 10 meters across"),
        ("Open Grave", "a grave 5 meters across", "a grave 10 meters across"))

TWICE = (("Your Earthquake strikes twice at once, the second strike dealing 50% of its damage",
          "Your Earthquake strikes twice, the second strike dealing 50% of its damage"),
         ("Gravepoint strikes twice at once, but deals 25% less damage",
          "Gravepoint strikes twice, but deals 25% less damage"),
         ("Quench cuts twice: a second cut follows at once for 60% of the damage",
          "Quench cuts twice: a second cut follows for 60% of the damage"))

#: (how the line starts, the skill of that slot no trap and no gadget holds)
CONVERTS = (("Your special ability is converted into a placeable trap.", "Trade Places"),
            ("Your special ability is converted into a deployable gadget ", "Trade Places"),
            ("Your ultimate ability is converted into a placeable trap.", "Under Its Skin"),
            ("Your ultimate ability is converted into a deployable gadget ", "Under Its Skin"))


#: Shield Bash's last sentence, before and after the coordinating session's ruling of 2026-12-23.
BASH_SENTENCE = (
    "the bash also deals bonus damage equal to the amount blocked.",
    "the bash also deals bonus damage equal to the largest amount you blocked in that time.",
)

#: (the skill, its Shape Params cell before, the cell after)
WAR = (
    ("Shield Bash", "Radius=2.5; Angle=60; MaxTargets=1; Effect=Stun; StunSeconds=1.5",
     "Radius=2.5; Angle=60; MaxTargets=1; Effect=Stun; StunSeconds=1.5; BlockedDamageWithin=3"),
    ("Ballista", "Count=1; Minions=Ballista:1; FervourReserve=20",
     "Count=1; Minions=Ballista:1; FervourReserve=20; ForcedMovement=Pin; ForcedMovementDuration=1"),
    ("Shockwave Leap", "Mode=Leap; Range=9; Radius=5; Knockback=3; Effect=Stun; StunSeconds=1",
     "Mode=Leap; Range=9; Radius=5; Knockback=3; Effect=Stun; StunSeconds=1; StunRadius=1.5"),
    ("Whip Swing", "Mode=Blink; Range=10; Radius=1.5; Effect=Stun; StunSeconds=0.75",
     "Mode=Blink; Range=10; Radius=1.5; Effect=Stun; StunSeconds=0.75; StunRadius=1.5; StunTargets=1"),
    ("Iron Fortress", "Minions=Ballista:2, SpikeTrap:3; FervourReserve=20; TrapFervourReserve=5; HealthPercent=150",
     "Minions=Ballista:2, SpikeTrap:3; RingRadius=2.5; FervourReserve=20; TrapFervourReserve=5; HealthPercent=150"),
    ("Gut Wire", "PlacesTrap=1; ArmingSeconds=0; TriggerRadius=1.5; Radius=1; Angle=360; MaxTargets=1; Ailment=Bleed; "
     "AilmentMagnitude=2",
     "PlacesTrap=1; ArmingSeconds=0; LaidAsWire=1; LaidAhead=1; TriggerRadius=1.25; Radius=1; Angle=360; MaxTargets=1; "
     "Ailment=Bleed; AilmentMagnitude=2"),
)


class ApplyError(RuntimeError):
    """The workbook does not hold what this expects."""


def with_the_area_tag(tags: str) -> str:
    """The cell with the tag put behind its element's, or unchanged when it holds it."""
    held = [tag.strip() for tag in tags.split(",")]
    if AREA in held:
        return tags
    elements = [index for index, tag in enumerate(held) if tag.startswith(ELEMENT)]
    if len(elements) != 1:
        raise ApplyError(f"{tags!r} names {len(elements)} elements")
    held.insert(elements[0] + 1, AREA)
    return ", ".join(held)


def plan(book) -> dict[tuple[str, int, int], object]:
    """Every cell to write, by sheet, row and column, with its new value."""
    refuse_what_a_save_would_lose(book)
    writes: dict[tuple[str, int, int], object] = {}

    skills = book["Weapon Skills"]
    at = {cell.value: cell.column for cell in skills[1] if cell.value is not None}

    def the_row_of(name: str) -> int:
        rows = [row for row in range(2, skills.max_row + 1) if skills.cell(row, at["Skill Name"]).value == name]
        if len(rows) != 1:
            raise ApplyError(f"{name} is on {len(rows)} rows of Weapon Skills")
        return rows[0]

    for name in GROWS:
        row = the_row_of(name)
        held = skills.cell(row, at["Tags"]).value
        wanted = with_the_area_tag(held)
        if wanted != held:
            writes["Weapon Skills", row, at["Tags"]] = wanted
    for name, old, new in PITS:
        row = the_row_of(name)
        text = skills.cell(row, at["Skill Description"]).value
        if text.count(old) == 1:
            writes["Weapon Skills", row, at["Skill Description"]] = text.replace(old, new)
        elif new not in text:
            raise ApplyError(f"{name} says neither size: {text}")

    for name, old, new in WAR:
        row = the_row_of(name)
        held = skills.cell(row, at["Shape Params"]).value
        if held == old:
            writes["Weapon Skills", row, at["Shape Params"]] = new
        elif held != new:
            raise ApplyError(f"{name} holds {held!r}")

    bash = the_row_of("Shield Bash")
    text = skills.cell(bash, at["Skill Description"]).value
    old, new = BASH_SENTENCE
    if text.endswith(old):
        writes["Weapon Skills", bash, at["Skill Description"]] = text.removesuffix(old) + new
    elif not text.endswith(new):
        raise ApplyError(f"Shield Bash's description ends {text[-80:]!r}")

    lines = book["Enchantments"]
    effects = book["Enchantment Effects"]
    for old, new in TWICE:
        names = {row_name("Positive", old[:48]): row_name("Positive", new[:48])}
        found = 0
        for row in range(2, lines.max_row + 1):
            if lines.cell(row, 1).value == old:
                writes["Enchantments", row, 1] = new
            found += lines.cell(row, 1).value in (old, new)
        if found != 1:
            raise ApplyError(f"{new!r} is on {found} rows of Enchantments")
        found = 0
        for row in range(2, effects.max_row + 1):
            found += effects.cell(row, 2).value in (old, new)
            if effects.cell(row, 2).value == old:
                writes["Enchantment Effects", row, 2] = new
            if effects.cell(row, 1).value in names:
                writes["Enchantment Effects", row, 1] = names[effects.cell(row, 1).value]
        if not found:
            raise ApplyError(f"{new!r} has no row on Enchantment Effects")
    for start, stays in CONVERTS:
        sentence = f" {stays} stays an ordinary skill."
        for name, column in (("Enchantments", 1), ("Enchantment Effects", 2)):
            sheet = book[name]
            rows = [row for row in range(2, sheet.max_row + 1)
                    if str(sheet.cell(row, column).value or "").startswith(start)]
            if not rows:
                raise ApplyError(f"no row of {name} starts with {start!r}")
            for row in rows:
                text = sheet.cell(row, column).value
                if not text.endswith(sentence):
                    writes[name, row, column] = text + sentence
    return writes


def apply(path: pathlib.Path) -> dict[tuple[str, int, int], object]:
    book = openpyxl.load_workbook(path)
    before = snapshot(book)
    writes = plan(book)
    if not writes:
        return writes
    for (sheet, row, column), value in writes.items():
        book[sheet].cell(row, column).value = value
    book.save(path)
    after = snapshot(openpyxl.load_workbook(path))
    changed = {key for key in before.keys() | after.keys() if before.get(key) != after.get(key)}
    if changed != set(writes):
        raise ApplyError(f"the save changed {sorted(changed - set(writes))} and missed {sorted(set(writes) - changed)}")
    return writes


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--no-generate", action="store_true")
    args = parser.parse_args(argv)
    if args.check:
        writes = plan(openpyxl.load_workbook(args.workbook))
    else:
        writes = apply(args.workbook)
    for (sheet, row, column), value in writes.items():
        print(f"{sheet}, row {row}, column {column}: {str(value)[:110]}")
    print(f"{len(writes)} cells {'would change' if args.check else 'written'}")
    if writes and not args.check and not args.no_generate:
        subprocess.run([sys.executable, str(REPO_ROOT / "tools" / "generate_datatables.py")], check=True)
    return 1 if args.check and writes else 0


if __name__ == "__main__":
    raise SystemExit(main())
