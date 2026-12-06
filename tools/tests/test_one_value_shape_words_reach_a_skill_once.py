"""At most one row that can reach a skill sets its movement Mode, and at most one sets its Terrain. Issue #3098.

THE OWNER'S RULE, 2026-12-05, verbatim: "Yeah obviously certain stuff doesnt work right, however that should be managed
by the skill enchantments available. So you shouldn't have one for a movement skill that changes it to a charge, and
another that changes it to a teleport. One or the other, offering both is just inviting problems".

WHY THESE TWO. A skill-shape setting that an enchantment changes combines with others where it can: numbers add, and
lists such as ForcedMovement, Immune and OnDeath gain every word. Two settings cannot hold two values at once:
  - Mode, because a movement skill moves its caster along one path in one use (Leap, Charge, Blink, Recall, Flicker);
  - Terrain, because a cell of terrain is one kind (Pit, Wall, Fissure, Thicket).
So the conflict is prevented here, in the data, rather than settled at run time. The game keeps the skill's own value
and logs a warning if two words still meet (`UCataclysmShapeParamRows`).

A ROW SETS ONE when its stat begins `shape_mode_` or `shape_terrain_`, the prefixes `UCataclysmShapeParamRows` reads.

EVERY TABLE THAT CAN GIVE THE PLAYER A STAT IS READ, scoped or not, listed in `TABLES` with the columns read. Tables
with no scope column reach every skill. A row that sets Mode or Terrain must be scoped to a skill, because changing
every skill's movement or ground at once is never intended, so such a row fails on its own.
`EmpireTreeEffects.csv` has no stat column: its `Effect` names come from a closed set that C++ maps by hand, so it is
read for the prefixes only, to keep the scope stated.

REACH is the stat pipeline's: a row reaches a skill when the skill holds every required tag, a held child tag counting
for its parent (`FGameplayTagContainer::HasTag` in `UCataclysmStatPipeline::ModifierApplies`), and `Scope.Global`
required by nobody.
"""

from __future__ import annotations

import csv
import pathlib

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DATA = REPO_ROOT / "game" / "Data"
SHAPE_PARAM_ROWS_CPP = (REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem"
                        / "CataclysmShapeParamRows.cpp")

ONE_VALUE_PREFIXES = {"Mode": "shape_mode_", "Terrain": "shape_terrain_"}
GLOBAL_SCOPE = "Scope.Global"

# (file, the columns that can name a stat, the column that scopes the row or None)
TABLES: tuple[tuple[str, tuple[str, ...], str | None], ...] = (
    ("EnchantmentEffects.csv", ("Stat",), "RequiredTags"),
    ("PassiveEffects.csv", ("Stat",), "RequiredTags"),
    ("EmpireTreeEffects.csv", ("Effect",), None),
    ("Affixes.csv", ("Stat",), None),
    ("Gems.csv", ("Stat",), None),
    ("ItemBases.csv", ("Implicit1Stat", "Implicit2Stat"), None),
    ("ClassStats.csv", ("Stat",), None),
    ("Attributes.csv", ("Stat",), None),
    ("MinionScaling.csv", ("Stat",), "RequiresTag"),
    ("StatusEffects.csv", ("MovesStat",), None),
)


def _split(cell: str | None) -> list[str]:
    return [part.strip() for part in (cell or "").split(",") if part.strip()]


def _read(name: str) -> list[dict[str, str]]:
    with (DATA / name).open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def reaches(required: list[str], skill_tags: list[str]) -> bool:
    """`ModifierApplies`: every required tag other than `Scope.Global` is held, or a child of it is."""
    return all(any(tag == need or tag.startswith(need + ".") for tag in skill_tags)
               for need in required if need != GLOBAL_SCOPE)


def setters(tables: dict[str, list[dict[str, str]]]) -> list[tuple[str, str, str, str, list[str] | None]]:
    """(setting, table, row name, stat, required tags or None when the table has no scope) for each row that sets one."""
    found = []
    for name, columns, scope in TABLES:
        for row in tables.get(name, []):
            for column in columns:
                for stat in _split(row.get(column)):
                    for setting, prefix in ONE_VALUE_PREFIXES.items():
                        if stat.lower().startswith(prefix):
                            required = None if scope is None else _split(row.get(scope))
                            found.append((setting, name, row.get("Name", "?"), stat, required))
    return found


def one_value_problems(tables: dict[str, list[dict[str, str]]], skills: list[dict[str, str]]) -> list[str]:
    problems = []
    scoped = []
    for setting, table, row, stat, required in setters(tables):
        if not [tag for tag in (required or []) if tag != GLOBAL_SCOPE]:
            problems.append(f"{table} {row} sets {setting} ({stat}) and reaches every skill: a row setting "
                            f"{setting} must be scoped to a skill")
        else:
            scoped.append((setting, table, row, stat, required))
    for skill in skills:
        if not skill.get("SkillName", "").strip():
            continue
        tags = _split(skill.get("Tags"))
        for setting in ONE_VALUE_PREFIXES:
            reaching = [entry for entry in scoped if entry[0] == setting and reaches(entry[4], tags)]
            if len(reaching) > 1:
                named = ", ".join(f"{table} {row} ({stat})" for _, table, row, stat, _ in reaching)
                problems.append(f"{skill['Name']} ({skill['SkillName']}) is reached by {len(reaching)} rows "
                                f"setting {setting}: {named}")
    return problems


def shipped_tables() -> dict[str, list[dict[str, str]]]:
    return {name: _read(name) for name, _, _ in TABLES}


def test_every_table_read_has_the_columns_read():
    """The control: a renamed column would be read as empty and pass everything below."""
    for name, columns, scope in TABLES:
        with (DATA / name).open(encoding="utf-8-sig", newline="") as handle:
            header = next(csv.reader(handle))
        for column in columns + ((scope,) if scope else ()):
            assert column in header, f"{name} has no column {column!r}; its header is {header}"


def test_the_prefixes_are_the_ones_the_game_reads():
    """The prefixes above are the ones `UCataclysmShapeParamRows` builds its stat names from."""
    source = SHAPE_PARAM_ROWS_CPP.read_text(encoding="utf-8")
    for prefix in ONE_VALUE_PREFIXES.values():
        assert f'TEXT("{prefix}")' in source, f"{SHAPE_PARAM_ROWS_CPP.name} does not name {prefix!r}"


def test_no_skill_is_reached_by_two_rows_setting_its_mode_or_its_terrain():
    """The check itself, on the shipped tables.

    WHAT TO DO WHEN THIS FAILS: the owner's rule is one or the other. Remove or rescope one of the rows named, in
    the design workbook, and regenerate. Do not teach the game to choose between them.
    """
    problems = one_value_problems(shipped_tables(), _read("WeaponSkills.csv"))
    read = ", ".join(name for name, _, _ in TABLES)
    assert not problems, (f"{len(problems)} problem(s), reading {read}:\n"
                          + "\n".join(f"  {line}" for line in problems))


def test_the_rules_fire_on_rows_that_break_them():
    lunge = {"Name": "War_Sword_Movement", "SkillName": "Lunge",
             "Tags": "Item.Weapon.Sword, Element.War, Type.Movement.Dash, Slot.Movement"}
    cleave = {"Name": "War_Sword_Heavy", "SkillName": "Cleave", "Tags": "Item.Weapon.Sword, Element.War, Slot.Heavy"}
    skills = [lunge, cleave]
    lunge_tags = "Item.Weapon.Sword, Element.War, Slot.Movement"

    def table(name: str, *rows: dict[str, str]) -> dict[str, list[dict[str, str]]]:
        return {name: list(rows)}

    charge = {"Name": "Lunge_charges#1", "Stat": "shape_mode_charge", "RequiredTags": lunge_tags}
    blink = {"Name": "Lunge_blinks#1", "Stat": "shape_mode_blink", "RequiredTags": lunge_tags}
    pit = {"Name": "Lunge_pits#1", "Stat": "shape_terrain_pit", "RequiredTags": lunge_tags}
    assert one_value_problems(table("EnchantmentEffects.csv", charge, pit), skills) == []

    two = one_value_problems(table("EnchantmentEffects.csv", charge, blink), skills)
    assert len(two) == 1 and "War_Sword_Movement" in two[0] and "Lunge_charges#1" in two[0] \
        and "Lunge_blinks#1" in two[0], two

    # A parent tag reaches the child the skill holds, so a row scoped to every movement skill meets the skill's own.
    every_dash = {"Name": "Dashes_blink#1", "Stat": "shape_mode_blink", "RequiredTags": "Type.Movement"}
    across = one_value_problems({"EnchantmentEffects.csv": [charge], "PassiveEffects.csv": [every_dash]}, skills)
    assert len(across) == 1 and "PassiveEffects.csv Dashes_blink#1" in across[0], across

    # A row scoped to another skill does not reach this one.
    elsewhere = dict(blink, Name="Cleave_blinks#1", RequiredTags="Item.Weapon.Sword, Element.War, Slot.Heavy")
    assert one_value_problems(table("EnchantmentEffects.csv", charge, elsewhere), skills) == []

    for unscoped in (table("Affixes.csv", {"Name": "Affix_blink", "Stat": "shape_mode_blink"}),
                     table("EnchantmentEffects.csv", dict(charge, RequiredTags="")),
                     table("EnchantmentEffects.csv", dict(pit, RequiredTags=GLOBAL_SCOPE)),
                     table("EmpireTreeEffects.csv", {"Name": "Tree_pit", "Effect": "shape_terrain_pit"})):
        problems = one_value_problems(unscoped, skills)
        assert len(problems) == 1 and "reaches every skill" in problems[0], (unscoped, problems)
