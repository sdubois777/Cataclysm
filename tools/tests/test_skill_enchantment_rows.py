"""A skill-specific enchantment's tags name one skill, and its effect rows act on that skill. Issue #2882.

THE ROLL READS THE ENCHANTMENT ROW'S OWN TAGS (`UCataclysmDropRoll::EnchantmentScopeOf`): one `Item.Weapon.` tag, one
`Element.` tag and one `Slot.` tag other than `Slot.Aura` is one skill's; one `Element.` tag and `Slot.Aura` with no
weapon tag is one aura's; anything else is generic. A weapon then favours the rows of its own weapon type and damage
types, and compares its base's weapon type with the tag by removing the type's spaces ("2H Crossbow" against
`Item.Weapon.2HCrossbow`).

WHAT IS HELD, each the thing the C++ trusts without checking:
  - every skill or aura enchantment's effect rows are scoped by the same skill tags, so the skill the roll favours is
    the skill the row acts on. OR GRANTED BY THAT SKILL'S USE: an own-stack row whose Event Tags are the skill's tags
    acts when that skill is used, whatever its stat's Required Tags reach ("Using Recoil Dash grants your heavy attack
    30% increased attack speed for 3 seconds", 2026-12-16, the first such row);
  - every skill enchantment's three tags name exactly one weapon skill, and every aura enchantment's an aura;
  - every weapon skill's weapon tag is its weapon type without spaces, and its element tag its damage type;
  - no enchantment carries a weapon type tag and is still read as generic, which would let it roll on any slot.

`scope_of` mirrors the C++ and is imported by `test_enchantment_weight_row_counts.py`.
"""

from __future__ import annotations

import csv
import pathlib

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DATA = REPO_ROOT / "game" / "Data"
DROP_ROLL = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Items" / "CataclysmDropRoll.cpp"

WEAPON = "Item.Weapon."
ELEMENT = "Element."
SLOT = "Slot."
AURA = "Slot.Aura"


def tags_of(text: str | None) -> list[str]:
    return [t.strip() for t in (text or "").split(",") if t.strip()]


def scope_of(tags: str | None) -> tuple[str, frozenset[str]]:
    """("skill" | "aura" | "generic", the tags that name the skill), as `EnchantmentScopeOf` reads them."""
    each = tags_of(tags)
    weapons = [t for t in each if t.startswith(WEAPON)]
    elements = [t for t in each if t.startswith(ELEMENT)]
    slots = [t for t in each if t.startswith(SLOT)]
    aura = any(t.lower() == AURA.lower() for t in slots)
    if len(elements) != 1 or len(slots) != 1:
        return "generic", frozenset()
    if len(weapons) == 1 and not aura:
        return "skill", frozenset(weapons + elements + slots)
    if not weapons and aura:
        return "aura", frozenset(elements + slots)
    return "generic", frozenset()


def _read(name: str) -> list[dict]:
    with (DATA / name).open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


@pytest.fixture(scope="module")
def enchantments() -> list[dict]:
    return _read("EnchantmentsPositive.csv") + _read("EnchantmentsNegative.csv")


@pytest.fixture(scope="module")
def scoped(enchantments) -> list[tuple[dict, str, frozenset[str]]]:
    out = []
    for row in enchantments:
        kind, named = scope_of(row["Tags"])
        if kind != "generic":
            out.append((row, kind, named))
    return out


@pytest.fixture(scope="module")
def skills() -> list[dict]:
    return _read("WeaponSkills.csv")


def test_the_mirror_reads_the_shapes_the_roll_reads():
    """The rule itself, on hand-written tags, so a change to the mirror shows here before it shows in the data."""
    assert scope_of("Item.Weapon.Axe, Element.War, Slot.Ultimate")[0] == "skill"
    assert scope_of("Item.Weapon.Axe, Element.War, Slot.Ultimate, Trigger.OnKill")[0] == "skill"
    assert scope_of("Element.War, Slot.Aura")[0] == "aura"
    assert scope_of("Slot.Aura, Stat.Resource.Mana")[0] == "generic"
    assert scope_of("Item.Weapon.Axe, Element.War, Element.Demonic, Slot.Ultimate")[0] == "generic"
    assert scope_of("Item.Slot.Weapon, Stat.Offense.Global")[0] == "generic"
    assert scope_of("Item.Weapon.Axe, Element.War, Slot.Aura")[0] == "generic"


def test_the_mirror_names_the_prefixes_the_cpp_names():
    """The mirror's four tag prefixes are the ones `EnchantmentScopeOf` names, read from the C++ source."""
    source = DROP_ROLL.read_text(encoding="utf-8")
    body = source[source.index("UCataclysmDropRoll::EnchantmentScopeOf"):]
    body = body[:body.index("\n}\n")]  # read_text turns the file's CRLF into "\n"
    for literal in (WEAPON, ELEMENT, SLOT, AURA):
        assert f'TEXT("{literal}")' in body, literal


def test_there_are_skill_specific_enchantments_to_check(scoped):
    """The control: with none, every test below passes on an empty list."""
    assert len(scoped) >= 5, [row["Name"] for row, _, _ in scoped]


def _effects_by_enchantment() -> dict[str, list[dict]]:
    effects: dict[str, list[dict]] = {}
    for row in _read("EnchantmentEffects.csv"):
        effects.setdefault(row["Enchantment"], []).append(row)
    return effects


def test_every_effect_row_acts_on_the_skill_its_enchantment_names(scoped):
    """Scoped by the skill's tags, or granted only by the skill's use: its Event Tags are the skill's tags."""
    effects = _effects_by_enchantment()
    for row, kind, named in scoped:
        rows = effects.get(row["Name"], [])
        assert rows, f"{row['Name']} is {kind}-specific and has no effect row"
        for effect in rows:
            acts_on = frozenset(tags_of(effect["RequiredTags"]))
            granted_by = frozenset(tags_of(effect["EventTags"]))
            assert named in (acts_on, granted_by), (
                f"{effect['Name']} acts on {effect['RequiredTags']!r} and is granted by {effect['EventTags']!r}, but "
                f"its enchantment's tags name {sorted(named)}: the roll would favour one skill and the row act on "
                f"another")


def test_a_row_granted_by_its_skills_use_is_among_those_checked(scoped):
    """The control for the Event Tags half of the rule above: Recoil Dash's row passes by it, and passes by it alone."""
    effects = _effects_by_enchantment()
    by_use = [effect["Name"] for row, _, named in scoped for effect in effects.get(row["Name"], [])
              if frozenset(tags_of(effect["EventTags"])) == named
              and frozenset(tags_of(effect["RequiredTags"])) != named]
    assert by_use == ["Positive_Using_Recoil_Dash_grants_your_heavy_attack_30_i#1"], by_use


def test_every_skill_enchantment_names_exactly_one_weapon_skill(scoped, skills):
    for row, kind, named in scoped:
        holders = [s["Name"] for s in skills if named <= frozenset(tags_of(s["Tags"]))]
        expected = 1 if kind == "skill" else None
        if expected:
            assert len(holders) == 1, f"{row['Name']} names {sorted(named)}, carried by {holders}"
        else:
            assert holders, f"{row['Name']} names the aura {sorted(named)}, which no weapon skill carries"


def test_every_weapon_skill_spells_its_weapon_tag_as_the_roll_compares_it(skills):
    checked = 0
    for skill in skills:
        tags = tags_of(skill["Tags"])
        weapons = [t for t in tags if t.startswith(WEAPON)]
        if not weapons:
            continue
        checked += 1
        assert weapons == [WEAPON + skill["WeaponType"].replace(" ", "")], skill["Name"]
        assert [t for t in tags if t.startswith(ELEMENT)] == [ELEMENT + skill["DamageType"]], skill["Name"]
    assert checked >= 100, checked


def test_no_enchantment_names_a_weapon_type_and_is_read_as_generic(enchantments):
    """Such a row is a skill row written wrongly: it would roll on every slot as a generic one.

    ONLY A WEAPON TYPE TAG COUNTS. "This weapon has 2-4 damage types" carries every element, two minion rows carry one
    element with `Type.Minion`, and rows such as "Your heavy attack deals 30%-60% increased damage" carry a skill's
    `Slot.` tag; each is generic on purpose. Only a skill row carries an `Item.Weapon.` tag.
    """
    flagged = []
    for row in enchantments:
        tags = tags_of(row["Tags"])
        if any(t.startswith(WEAPON) for t in tags) and scope_of(row["Tags"])[0] == "generic":
            flagged.append(f"{row['Name']} carries {tags}")
    assert not flagged, f"read as generic: {flagged}"


def test_the_generic_check_flags_a_skill_row_written_wrongly():
    """The control for the test above, on hand-written tags: two elements on a skill row, and a weapon with no slot."""
    for tags in ("Item.Weapon.Axe, Element.War, Element.Death, Slot.Ultimate", "Item.Weapon.Axe, Element.War"):
        assert any(t.startswith(WEAPON) for t in tags_of(tags)) and scope_of(tags)[0] == "generic", tags
