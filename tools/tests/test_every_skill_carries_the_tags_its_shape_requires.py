"""Every built skill carries the tags its shape and parameters call for, and every skill that strikes directly carries
a delivery tag: `Type.Melee`, `Type.Ranged` or `Type.Spell`.

WHY THIS EXISTS. The owner, 2026-12-09: every skill should carry its full set of tags ("It's weird that was missed"),
because tags tie systems together and the player sees them. A row scoped to `Type.Projectile` must reach every skill
that fires projectiles, and a row scoped to `Type.Melee` every skill that strikes in melee. Before
`tools/apply_skill_tags_2026_12_10.py` the sheet was 81 tags short on 70 skills: Earthquake, the owner's example, struck
in melee without `Type.Melee`, and Bolt Trap fired projectiles without `Type.Projectile`.

WHAT IS CHECKED. `game/Data/WeaponSkills.csv`, every row with a Shape (a row without one is a placeholder, granted as
an undesigned skill with no tags). The CSV's Tags are the sheet's Tags cell plus the generator's `Slot.*` tag.

THE RULES, each a tag that something in the row's Shape or ShapeParams requires:

| Shape or parameter | Tag |
|---|---|
| Strike shape, not a trap, not `Type.Spell` | Type.Melee |
| Charge or Flicker movement, not `Type.Spell` | Type.Melee |
| Leap, Blink or Recall movement with a Radius, carrying no delivery tag yet | Type.Melee |
| Projectile shape | Type.Projectile |
| Type.Projectile | Type.Ranged |
| Charge movement | Keyword.Charge |
| Aura shape | Type.AOE.Aura |
| GroundRadius and GroundDuration | Type.AOE.Persistent |
| Burn=1 | Keyword.DoT.Burn |
| Knockback, StunSeconds, ForcedMovement, or a Stun or Cripple Effect | Keyword.CC |
| Stagger | Keyword.Stagger |
| Minions | Type.Minion |
| Summon, SelfBuff, Debuff or Deployable shape | Type.Summon, Type.Buff, Type.Debuff or Type.Deployable |
| a trap parameter | Type.Trap |

WHERE THE RULES COME FROM. The shape-to-tag table is the skill tag plan the owner approved on 2026-12-09. The
movement rules are the owner's "leap slam would be melee" and the coordinating session's rulings of 2026-12-10:
- a classless Blink or Recall that strikes is Melee, as Veilstep already was (a judgement);
- a `Type.Spell` strike or charge does not also become Melee. The Spear's Grim Reach adds its 3 m to any strike tagged
  `Type.Melee` (`UCataclysmSkillTemplate::MeleeReachBonusCm`), and Follow Through repeats any melee attack that kills;
- Echo stays without a delivery tag, because Follow Through excludes only the Movement slot, and Echo is a Special.
  With Melee, a kill by its arrival burst would cast it a second time for free, which nobody ruled.

A DELIVERY TAG ON EVERY STRIKE, PROJECTILE AND MOVEMENT SKILL, except those named in `NO_DELIVERY_TAG` with a reason.
Aura, SelfBuff, Summon, Debuff and Deployable skills are not held to it: an aura scales through its element and damage
over time, and a summon's arrival blow is priced as minion damage (pull request 3244). That is why Death by a
Thousand Cuts, a SelfBuff that lays traps, needs no entry here.

ISSUE #944 asked that skills carry the element and weapon tags their own row states. Every built row now does: the
element is held by `test_weapon_skill_rows_carry_one_element_tag.py`, and the weapon by
`test_every_built_skill_carries_its_weapon_tag` below. The eight built rows whose WeaponType is `All` are auras that
belong to no weapon and carry none. A placeholder row is held to both once it is given a Shape.

THE RULES ARE PROVED TO FIRE on hand-made rows below, as well as run on the shipped sheet.
"""
from __future__ import annotations

import csv
import pathlib

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SKILLS_CSV = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"

DELIVERY = ("Type.Melee", "Type.Ranged", "Type.Spell")

#: Skills that strike, fire or move without a delivery tag, each with the reason. Each must still need its entry.
NO_DELIVERY_TAG = {
    "Echo": "a Special-slot recall; with Melee, Follow Through would recast it on a kill (ruled 2026-12-10)",
    "Vanishing Trap": "its only blow is the trap it leaves; trap-only (ruled 2026-12-10)",
    "Proximity Mine": "its only blow is the mine it places; trap-only",
    "Snare Line": "its only blow is the snare it lays; trap-only",
}

TRAP_PARAMETERS = ("PlacesTrap", "LeavesTrapAtDeparture", "LeavesTrapWhereItLands", "LeavesTrapsInARing",
                   "TrapBlastRadius")


def _parameters(text: str) -> dict[str, str]:
    pairs = (part.split("=", 1) for part in text.split(";") if "=" in part)
    return {key.strip(): value.strip() for key, value in pairs}


def _tags(text: str) -> list[str]:
    return [tag.strip() for tag in text.split(",") if tag.strip()]


def _set(value: str | None) -> bool:
    return value not in (None, "", "0", "0.0")


def required_tags(row: dict) -> list[str]:
    """Every tag the row's Shape and ShapeParams call for, in the order of the docstring's table."""
    shape, parameters, tags = row["Shape"], _parameters(row["ShapeParams"]), set(_tags(row["Tags"]))
    mode = parameters.get("Mode", "")
    trap = any(name in parameters for name in TRAP_PARAMETERS)
    spell = "Type.Spell" in tags
    need = []
    if shape == "Strike" and not trap and not spell:
        need.append("Type.Melee")
    if shape == "Movement" and mode in ("Charge", "Flicker") and not spell:
        need.append("Type.Melee")
    if (shape == "Movement" and mode in ("Leap", "Blink", "Recall") and _set(parameters.get("Radius"))
            and not tags & set(DELIVERY) and row["SkillName"] not in NO_DELIVERY_TAG):
        need.append("Type.Melee")
    if shape == "Projectile":
        need.append("Type.Projectile")
    if shape == "Projectile" or "Type.Projectile" in tags:
        need.append("Type.Ranged")
    if shape == "Movement" and mode == "Charge":
        need.append("Keyword.Charge")
    if shape == "Aura":
        need.append("Type.AOE.Aura")
    if _set(parameters.get("GroundRadius")) and _set(parameters.get("GroundDuration")):
        need.append("Type.AOE.Persistent")
    if _set(parameters.get("Burn")):
        need.append("Keyword.DoT.Burn")
    if (_set(parameters.get("Knockback")) or _set(parameters.get("StunSeconds")) or "ForcedMovement" in parameters
            or any(effect.strip() in ("Stun", "Cripple") for effect in parameters.get("Effect", "").split(","))):
        need.append("Keyword.CC")
    if _set(parameters.get("Stagger")):
        need.append("Keyword.Stagger")
    if "Minions" in parameters:
        need.append("Type.Minion")
    for name, tag in (("Summon", "Type.Summon"), ("SelfBuff", "Type.Buff"), ("Debuff", "Type.Debuff"),
                      ("Deployable", "Type.Deployable")):
        if shape == name:
            need.append(tag)
    if trap:
        need.append("Type.Trap")
    return list(dict.fromkeys(need))


def missing_tags(row: dict) -> list[str]:
    have = set(_tags(row["Tags"]))
    return [tag for tag in required_tags(row) if tag not in have]


def lacks_a_delivery_tag(row: dict) -> bool:
    """A strike, projectile or movement skill with none of `DELIVERY`."""
    return row["Shape"] in ("Strike", "Projectile", "Movement") and not set(_tags(row["Tags"])) & set(DELIVERY)


def _built_rows() -> list[dict]:
    with open(SKILLS_CSV, encoding="utf-8", newline="") as handle:
        return [row for row in csv.DictReader(handle) if row["Shape"]]


def test_every_built_skill_carries_the_tags_its_shape_requires():
    short = {row["SkillName"]: missing_tags(row) for row in _built_rows() if missing_tags(row)}
    assert short == {}, f"{len(short)} skill(s) lack tags their shape requires: {short}"


def test_every_strike_projectile_and_movement_skill_carries_a_delivery_tag():
    without = {row["SkillName"] for row in _built_rows() if lacks_a_delivery_tag(row)}
    assert without - set(NO_DELIVERY_TAG) == set(), f"no delivery tag and no named reason: {without - set(NO_DELIVERY_TAG)}"


def test_every_named_exemption_is_still_needed():
    """An exemption a skill no longer needs is removed, so the list never hides a skill that has since changed."""
    without = {row["SkillName"] for row in _built_rows() if lacks_a_delivery_tag(row)}
    assert set(NO_DELIVERY_TAG) - without == set()


def test_every_built_skill_carries_its_weapon_tag():
    """Exactly one `Item.Weapon.*` tag on a built row with a weapon, and none on a row whose WeaponType is `All` or
    a Corrupted Stalker's own, `Stalker`."""
    wrong = {}
    for row in _built_rows():
        weapons = [tag for tag in _tags(row["Tags"]) if tag.startswith("Item.Weapon.")]
        if len(weapons) != (0 if row["WeaponType"] in ("All", "Stalker") else 1):
            wrong[row["SkillName"]] = (row["WeaponType"], weapons)
    assert wrong == {}


def test_the_owners_examples_hold():
    """Earthquake strikes in melee; Bolt Trap fires projectiles; Pale Vault is a leap slam."""
    tags = {row["SkillName"]: set(_tags(row["Tags"])) for row in _built_rows()}
    assert {"Type.Melee", "Keyword.Stagger"} <= tags["Earthquake"]
    assert {"Type.Projectile", "Type.Ranged", "Type.Trap"} <= tags["Bolt Trap"]
    assert "Type.Melee" in tags["Pale Vault"]
    for spell in ("Anathema", "Requiem", "Wraithwalk"):
        assert "Type.Spell" in tags[spell] and "Type.Melee" not in tags[spell], spell


def _row(shape: str, parameters: str, tags: str, name: str = "Made Up") -> dict:
    return {"SkillName": name, "Shape": shape, "ShapeParams": parameters, "Tags": tags}


@pytest.mark.parametrize(("row", "missing"), [
    (_row("Strike", "Radius=3", "Element.War"), ["Type.Melee"]),
    (_row("Strike", "Radius=3", "Element.Death, Type.Spell"), []),
    (_row("Strike", "Radius=3; PlacesTrap=1", "Element.War"), ["Type.Trap"]),
    (_row("Movement", "Mode=Charge; Radius=2", "Element.War"), ["Type.Melee", "Keyword.Charge"]),
    (_row("Movement", "Mode=Charge; Radius=2", "Element.Death, Type.Spell"), ["Keyword.Charge"]),
    (_row("Movement", "Mode=Leap; Radius=4", "Element.War"), ["Type.Melee"]),
    (_row("Movement", "Mode=Leap; Radius=4", "Element.War, Type.Ranged"), []),
    (_row("Movement", "Mode=Recall; Radius=3", "Element.Demonic", name="Echo"), []),
    (_row("Movement", "Mode=Blink", "Element.War"), []),
    (_row("Projectile", "Speed=20", "Element.War"), ["Type.Projectile", "Type.Ranged"]),
    (_row("Strike", "Radius=3; Knockback=2", "Type.Melee"), ["Keyword.CC"]),
    (_row("Strike", "Radius=3; Effect=Cripple", "Type.Melee"), ["Keyword.CC"]),
    (_row("Strike", "Radius=3; Stagger=1", "Type.Melee"), ["Keyword.Stagger"]),
    (_row("SelfBuff", "Duration=5; GroundRadius=2; GroundDuration=3", ""), ["Type.AOE.Persistent", "Type.Buff"]),
    (_row("Debuff", "Duration=5", ""), ["Type.Debuff"]),
])
def test_each_rule_fires_on_a_made_up_row(row, missing):
    assert missing_tags(row) == missing


def test_a_strike_without_a_delivery_tag_is_caught_and_an_aura_is_not():
    assert lacks_a_delivery_tag(_row("Strike", "Radius=3", "Element.War"))
    assert not lacks_a_delivery_tag(_row("Aura", "Radius=3", "Element.War"))
