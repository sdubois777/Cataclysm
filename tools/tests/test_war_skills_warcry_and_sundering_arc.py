"""Slice WS2's last two War rows, Warcry and Sundering Arc, on the generator's side. Issue #2972.

The coordinating session's rulings of 2026-11-28 (`.claude/windows/war_skills_plan.md`, "Coordinator rulings,
2026-11-28: Warcry and Sundering Arc"):
- WARCRY (`War_Warhammer_Support`): `SelfBuff; Radius=10; Taunts=5; Duration=5;
  Grants=damage_taken:more:-20,damage:increased:25`. W9 moved: `Taunts` is accepted on SelfBuff (the plan had Strike and
  Aura), where it is the seconds the taunt lasts; it stays refused on every shape that does not read it.
- SUNDERING ARC (`War_Greataxe_Heavy`): `MoreAgainstHeavilyArmoured=20` on a Strike. "Heavily armored" is an archetype
  `ArmorShare` above 1.0 (today Brute, Corrupted_Sentinel, Abyssal_Warden and Gatekeeper), never the live armour.

EACH KEY IS SHOWN BOTH WAYS, accepted and refused. The Unreal tests read the two cells from `CataclysmWarSkillsTests.cpp`,
compared here with the generated table's, and the two sentences are the ruled ones, verbatim.
"""

from __future__ import annotations

import csv
import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables as gen  # noqa: E402
import reapply_war_skills_workbook as war  # noqa: E402

WHERE = "Weapon Skills row (War WS2, Warcry and Sundering Arc)"
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
PARSER = SOURCE / "AbilitySystem" / "CataclysmSkillShape.cpp"
SELF_BUFF = SOURCE / "AbilitySystem" / "CataclysmSkillTemplates.cpp"
STRIKE_LOOP = SOURCE / "AbilitySystem" / "CataclysmSkillTemplate.cpp"
STRENGTH_HEADER = SOURCE / "Dungeon" / "CataclysmEnemyStrength.h"
UNREAL_TESTS = SOURCE / "Tests" / "CataclysmWarSkillsTests.cpp"
WEAPON_SKILLS = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"
ARCHETYPES = REPO_ROOT / "game" / "Data" / "EnemyArchetypes.csv"

WARCRY = "Radius=10; Taunts=5; Duration=5; Grants=damage_taken:more:-20,damage:increased:25"
SUNDERING_ARC = "Radius=4; Angle=120; Ailment=Bleed; MoreAgainstHeavilyArmoured=20"

#: THE RULED SENTENCES, VERBATIM. Warcry's is whole; Sundering Arc's first sentence is the row's own, unchanged, and its
#: second the ruling's.
WARCRY_SENTENCE = ("Unleash a thunderous battle cry that taunts all enemies within 10 meters to attack you for 5 "
                   "seconds. For those 5 seconds you take 20% less damage and deal 25% increased damage.")
SUNDERING_ARC_SENTENCE = ("Swing your greataxe in a brutal horizontal arc that hits all enemies in a wide cone, dealing "
                          "massive damage and applying a bleed to each target hit. Heavily armored enemies take 20% "
                          "more damage from this attack.")

#: (row name, skill name, shape, cell, the constant in the Unreal tests that holds the cell, the sentence)
ROWS = (
    ("War_Warhammer_Support", "Warcry", "SelfBuff", WARCRY, "WarcryCell", WARCRY_SENTENCE),
    ("War_Greataxe_Heavy", "Sundering Arc", "Strike", SUNDERING_ARC, "SunderingArcCell", SUNDERING_ARC_SENTENCE),
)

#: The four archetype rows heavily armoured on 2026-11-28, which the code comment names.
HEAVILY_ARMOURED_TODAY = {"Brute", "Corrupted_Sentinel", "Abyssal_Warden", "Gatekeeper", "Shieldbearer",
                          "Centurion", "Gorge", "Pallbearer", "Walking_Grave"}


def parse(text: str, shape: str) -> dict[str, str]:
    return gen.parse_shape_params(text, shape, WHERE)


def refused(text: str, shape: str) -> str:
    with pytest.raises(gen.DataError) as raised:
        parse(text, shape)
    return str(raised.value)


def weapon_skills() -> dict[str, dict[str, str]]:
    with WEAPON_SKILLS.open(encoding="utf-8", newline="") as handle:
        return {row["Name"]: row for row in csv.DictReader(handle)}


# ---- the cells -----------------------------------------------------------------------------------------------------

def test_warcrys_cell_reads_what_the_ruling_says():
    params = parse(WARCRY, "SelfBuff")
    assert (params["Radius"], params["Taunts"], params["Duration"]) == ("10", "5", "5")
    assert gen.parse_grants(params["Grants"], WHERE) == [("damage_taken", "more", -20.0),
                                                           ("damage", "increased", 25.0)]


def test_sundering_arcs_cell_reads_what_the_ruling_says():
    params = parse(SUNDERING_ARC, "Strike")
    assert (params["Radius"], params["Angle"], params["Ailment"], params["MoreAgainstHeavilyArmoured"]) == (
        "4", "120", "Bleed", "20")


def test_sundering_arcs_cone_is_copied_from_its_named_sibling():
    """The wide cone is Molten Cleave's (`Demonic_Greataxe_Heavy`), the same weapon's same slot: 4 m and 120 degrees."""
    sibling = parse(weapon_skills()["Demonic_Greataxe_Heavy"]["ShapeParams"], "Strike")
    arc = parse(SUNDERING_ARC, "Strike")
    assert (arc["Radius"], arc["Angle"]) == (sibling["Radius"], sibling["Angle"])


# ---- Taunts on a self buff -----------------------------------------------------------------------------------------

@pytest.mark.parametrize(("text", "says"), [
    ("Duration=5; Taunts=5", "no Radius above nought"),
    ("Radius=0; Duration=5; Taunts=5", "no Radius above nought"),
    ("Radius=10; Duration=5; Taunts=-5", "must be above nought"),
    ("Radius=10; Duration=5; Taunts=0", "must be above nought"),
    ("Radius=10; Duration=5; Taunts=long", "not a number"),
])
def test_a_self_buffs_taunt_that_could_taunt_nobody_is_refused_with_the_reason(text, says):
    assert says in refused(text, "SelfBuff")


def test_a_self_buffs_taunt_with_a_radius_is_accepted():
    """THE CONTROL of the refusals above: a radius, and seconds above nought, in either order."""
    for text in ("Radius=10; Duration=5; Taunts=5", "Taunts=3; Duration=5; Radius=4"):
        assert float(parse(text, "SelfBuff")["Taunts"]) > 0.0


@pytest.mark.parametrize("shape", ["Strike", "Projectile", "Movement", "Aura", "Debuff"])
def test_taunts_stays_refused_on_every_shape_that_does_not_read_it(shape):
    assert "has no parameter 'Taunts'" in refused("Radius=4; Duration=5; Taunts=5", shape)


def test_a_summons_and_a_deployables_taunt_are_unchanged():
    """THE CONTROL: `Taunts=1` is still a switch on the two shapes that had it, and nought there is the key switched off."""
    assert parse("Range=10; Radius=4; Count=4; Duration=8; Minions=Husk:4; FervourReserve=3; Taunts=1",
                 "Summon")["Taunts"] == "1"
    assert parse("Range=14; Radius=8; Count=1; Duration=5; Interval=1; Minions=Effigy:1; FervourReserve=5; Taunts=1",
                 "Deployable")["Taunts"] == "1"
    assert parse("Range=10; Count=4; Duration=8; Minions=Husk:4; FervourReserve=3; Taunts=0", "Summon")["Taunts"] == "0"


# ---- MoreAgainstHeavilyArmoured --------------------------------------------------------------------------------------

@pytest.mark.parametrize(("text", "says"), [
    ("Radius=4; Angle=120; MoreAgainstHeavilyArmoured=0", "must be above nought"),
    ("Radius=4; Angle=120; MoreAgainstHeavilyArmoured=-20", "must be above nought"),
    ("Radius=4; Angle=120; MoreAgainstHeavilyArmoured=lots", "not a number"),
])
def test_a_bad_armoured_bonus_is_refused_with_the_reason(text, says):
    assert says in refused(text, "Strike")


@pytest.mark.parametrize("shape", ["Projectile", "Movement", "SelfBuff", "Aura", "Debuff", "Summon"])
def test_the_armoured_bonus_is_a_strikes_alone(shape):
    assert "has no parameter 'MoreAgainstHeavilyArmoured'" in refused(
        "Radius=4; Duration=5; MoreAgainstHeavilyArmoured=20", shape)


def test_heavily_armoured_is_an_archetype_share_above_one_and_names_todays_four():
    """The rule's line and its four rows, read from the archetype table the engine loads (`DT_EnemyArchetypes`).

    THE CONTROL: Baseline's 1.0 is at the line and not above it, and the Hellhound the Unreal test uses as its light row
    is below it.
    """
    with ARCHETYPES.open(encoding="utf-8", newline="") as handle:
        shares = {row["Name"]: float(row["ArmorShare"]) for row in csv.DictReader(handle)}
    line = gen.HEAVILY_ARMOURED_ABOVE_ARMOR_SHARE
    assert line == 1.0
    assert {name for name, share in shares.items() if share > line} == HEAVILY_ARMOURED_TODAY
    assert shares["Baseline"] == line
    assert shares["Hellhound"] <= line


def test_the_cpp_line_is_the_generators_and_its_comment_names_todays_four():
    header = STRENGTH_HEADER.read_text(encoding="utf-8")
    stated = re.search(r"HeavilyArmouredAboveArmorShare\s*=\s*([0-9.]+)f\s*;", header)
    assert stated, f"{STRENGTH_HEADER.name} declares no HeavilyArmouredAboveArmorShare"
    assert float(stated.group(1)) == gen.HEAVILY_ARMOURED_ABOVE_ARMOR_SHARE
    for name in HEAVILY_ARMOURED_TODAY:
        assert name in header, f"{STRENGTH_HEADER.name}'s comment no longer names {name}"
    assert "Armored Juggernaut" in header, "the comment must say a modifier raising armour does not change the rule"


def test_the_sentence_does_not_list_the_kinds():
    """The ruling: "Do NOT list kinds in the sentence"."""
    for name in HEAVILY_ARMOURED_TODAY | {"Sentinel", "Warden"}:
        assert name.replace("_", " ") not in SUNDERING_ARC_SENTENCE


# ---- the engine's side, read as text ---------------------------------------------------------------------------------

def test_the_cpp_reader_reads_and_refuses_the_new_keys():
    source = PARSER.read_text(encoding="utf-8")
    assert 'Key.Equals(TEXT("MoreAgainstHeavilyArmoured")' in source
    assert "MoreAgainstHeavilyArmoured=%s must be above nought" in source
    assert "Params.TauntSeconds = Number;" in source
    assert "needs a Radius above nought, or it taunts nobody" in source


def test_the_self_buff_taunts_through_the_one_taunt_and_the_strike_asks_the_archetype():
    buff = SELF_BUFF.read_text(encoding="utf-8")
    assert "UCataclysmTaunt::ApplyTaunt(Self, Enemy, Params.TauntSeconds)" in buff
    assert re.search(r"LayGrants\(\);\s*(?://[^\n]*\n\s*)*TauntsLandedAtCast = 0;\s*TauntWhatIsNear\(\);", buff), (
        "the cast no longer taunts right after laying its grants")
    loop = STRIKE_LOOP.read_text(encoding="utf-8")
    assert "UCataclysmEnemyStrength::IsHeavilyArmoured(Target)" in loop


# ---- the rows, the Unreal tests and the workbook script --------------------------------------------------------------

def test_the_generated_rows_and_the_unreal_tests_state_the_two_cells_and_the_ruled_sentences():
    rows = weapon_skills()
    source = UNREAL_TESTS.read_text(encoding="utf-8")
    for row_name, skill, shape, cell, constant, sentence in ROWS:
        row = rows[row_name]
        assert (row["SkillName"], row["Shape"], row["ShapeParams"]) == (skill, shape, cell), row_name
        assert row["SkillDescription"] == sentence, row_name
        # A CELL SPLIT OVER TWO STRING LITERALS INSIDE ONE TEXT() IS JOINED, as the compiler joins it.
        stated = re.search(rf'{constant}\s*=\s*TEXT\(((?:\s*"[^"]*")+)\s*\)', source)
        assert stated, f"{constant} was not found in {UNREAL_TESTS.name}"
        joined = "".join(re.findall(r'"([^"]*)"', stated.group(1)))
        assert joined == cell, f"{constant} holds {joined!r}; the table holds {cell!r}"


def test_the_reapply_script_writes_the_two_rows_whole_with_the_ruled_sentences():
    by_place = {(row.weapon, row.slot): row for row in war.ROWS}
    for weapon, slot, shape, cell, pieces, sentence in (
            ("Warhammer", "Support", "SelfBuff", WARCRY, ("W9", "W6"), WARCRY_SENTENCE),
            ("Greataxe", "Heavy", "Strike", SUNDERING_ARC, ("HeavyArmour",), SUNDERING_ARC_SENTENCE)):
        row = by_place[(weapon, slot)]
        assert (row.shape, row.params, row.needs) == (shape, cell, pieces)
        for piece in pieces:
            assert piece in war.KNOWN_PIECES and piece in war.BUILT
        assert row.works
        assert row.reword is not None
        assert row.reword[1] in sentence
    # SUNDERING ARC'S REWORD REPLACES ONLY ITS LAST SENTENCE, as ruled.
    assert by_place[("Greataxe", "Heavy")].reword[1] == "Heavily armored enemies take 20% more damage from this attack."
    assert by_place[("Warhammer", "Support")].reword[1] == WARCRY_SENTENCE
