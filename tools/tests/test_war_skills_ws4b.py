"""The War weapon skills' slice WS4b, on the generator's side. Issue #2972.

The WS4 plan (`.claude/windows/ws4_plan.md`), accepted by the coordinating session on 2026-11-29 under the owner's two
rulings of 2026-11-28, "Accept, minions=allies" (War Shout, Fortress, Unchained Fury) and "Build all as written"
(Phalanx Stance, Braced Guard, with the coordinating session's ruled reading of Phalanx's "+20% HP"). Its pieces:

- P5, `StoresBlockedDamage=1` beside `StoreCapPercent` on a self buff: blocked damage stored for the next attack.
- P6, `ReflectsBlockedPercent=<percent>` on a self buff: a blocked hit reflected at the attacker.
- P7, a self buff lays figures on the allies near it at the cast: `AllyRadius`, `AllySharePercent`,
  `AllyIncreasedDamage` (on a self buff as on an aura), `AllyDamageTakenLess`, `AllyGadgetsOnly`.
- P8, `GadgetHealthPercent=<percent>` beside `AllyGadgetsOnly=1`: each gadget's own health raised for the buff.
- P12, `HitBonusOfMaximumHealth=<percent>` on a self buff: bonus damage on every hit of a share of maximum health.

EACH KEY IS SHOWN BOTH WAYS, accepted and refused. The Unreal tests read the five cells from
`CataclysmWarSkillsTests.cpp`, compared here with the generated table's; the five sentences are unchanged and are
checked to still state each figure their cells hold.
"""

from __future__ import annotations

import csv
import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "sim"))

import generate_datatables as gen  # noqa: E402
import reapply_war_skills_workbook as war  # noqa: E402
from cataclysm_sim import enemy_abilities  # noqa: E402

WHERE = "Weapon Skills row (War WS4b)"
ABILITIES = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem"
PARSER = ABILITIES / "CataclysmSkillShape.cpp"
SHAPE_HEADER = ABILITIES / "CataclysmSkillShape.h"
TEMPLATES = ABILITIES / "CataclysmSkillTemplates.cpp"
UNREAL_TESTS = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Tests" / "CataclysmWarSkillsTests.cpp"
WEAPON_SKILLS = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"

WAR_SHOUT = "Duration=10; Grants=damage:increased:20,armor:increased:15; AllyRadius=10; AllySharePercent=50"
FORTRESS = ("Duration=5; Immune=Displacement; Grants=damage_taken:more:-60,cannot_walk:flat:1; ReflectsBlockedPercent=500; "
            "AllyRadius=6; AllyDamageTakenLess=30")
PHALANX_STANCE = ("Duration=8; Grants=damage_taken:more:-25:when=hit_is_melee_attack; AllyRadius=10; AllyGadgetsOnly=1; "
                  "AllyIncreasedDamage=15; GadgetHealthPercent=20")
BRACED_GUARD = "Duration=3; Grants=block_chance:flat:100; StoresBlockedDamage=1; StoreCapPercent=200"
UNCHAINED_FURY = ("Duration=6; Immune=Stun, Slow, Displacement; EveryBlow=1; Ailment=Bleed; AilmentChance=50; "
                  "HitBonusOfMaximumHealth=10")

#: (row name, skill name, cell, the constant in the Unreal tests, (weapon, slot), figures the sentence must still state)
ROWS = (
    ("War_Greatsword_Support", "War Shout", WAR_SHOUT, "WarShoutCell", ("Greatsword", "Support"),
     ("damage by 20%", "armor by 15%", "10 seconds", "within 10 meters", "half the bonus")),
    ("War_Shield_Ultimate", "Fortress", FORTRESS, "FortressCell", ("Shield", "Ultimate"),
     ("immovable", "5 seconds", "reduced by 60%", "500% of the blocked damage", "within 6 meters",
      "30% less damage")),
    ("War_Spear_Support", "Phalanx Stance", PHALANX_STANCE, "PhalanxStanceCell", ("Spear", "Support"),
     ("melee damage by 25%", "gadgets within 10 meters", "+20% HP", "+15% damage", "8 seconds")),
    ("War_Shield_Support", "Braced Guard", BRACED_GUARD, "BracedGuardCell", ("Shield", "Support"),
     ("block chance to 100%", "3 seconds", "Damage blocked", "next attack", "200% weapon damage")),
    ("War_Fist_Ultimate", "Unchained Fury", UNCHAINED_FURY, "UnchainedFuryCell", ("Fist", "Ultimate"),
     ("6 seconds", "stunned, slowed or knocked back", "10% of your maximum HP", "50% chance to apply bleed")),
)

#: The keys this slice added, all on a self buff. `AllyIncreasedDamage` was already a rider every shape may state.
NEW_KEYS = ("AllyRadius", "AllySharePercent", "AllyDamageTakenLess", "AllyGadgetsOnly", "GadgetHealthPercent",
            "StoresBlockedDamage", "ReflectsBlockedPercent", "HitBonusOfMaximumHealth")


def parse(text: str, shape: str = "SelfBuff") -> dict[str, str]:
    return gen.parse_shape_params(text, shape, WHERE)


def refused(text: str, shape: str = "SelfBuff") -> str:
    with pytest.raises(gen.DataError) as raised:
        parse(text, shape)
    return str(raised.value)


def generated_rows() -> dict[str, dict[str, str]]:
    with WEAPON_SKILLS.open(encoding="utf-8-sig", newline="") as handle:
        return {row["Name"]: row for row in csv.DictReader(handle)}


def function_body(source: str, signature: str) -> str:
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


def test_the_five_cells_are_accepted_and_say_what_the_sentences_say():
    shout = parse(WAR_SHOUT)
    assert (shout["AllyRadius"], shout["AllySharePercent"], shout["Duration"]) == ("10", "50", "10")
    assert gen.grant_entries(shout["Grants"], WHERE) == [("damage", "increased", 20.0, None),
                                                          ("armor", "increased", 15.0, None)]
    fortress = parse(FORTRESS)
    assert (fortress["ReflectsBlockedPercent"], fortress["AllyRadius"], fortress["AllyDamageTakenLess"],
            fortress["Immune"]) == ("500", "6", "30", "Displacement")
    assert gen.grant_entries(fortress["Grants"], WHERE) == [("damage_taken", "more", -60.0, None),
                                                             ("cannot_walk", "flat", 1.0, None)]
    phalanx = parse(PHALANX_STANCE)
    assert (phalanx["AllyRadius"], phalanx["AllyGadgetsOnly"], phalanx["AllyIncreasedDamage"],
            phalanx["GadgetHealthPercent"]) == ("10", "1", "15", "20")
    assert gen.grant_entries(phalanx["Grants"], WHERE) == [
        ("damage_taken", "more", -25.0, ("when", "hit_is_melee_attack"))]
    braced = parse(BRACED_GUARD)
    assert (braced["StoresBlockedDamage"], braced["StoreCapPercent"], braced["Grants"]) == ("1", "200",
                                                                                           "block_chance:flat:100")
    fury = parse(UNCHAINED_FURY)
    assert (fury["HitBonusOfMaximumHealth"], fury["AilmentChance"], fury["Ailment"], fury["EveryBlow"]) == (
        "10", "50", "Bleed", "1")


@pytest.mark.parametrize(("entry", "shared"), [
    (("damage", "increased", 20.0, None), True),
    (("armor", "increased", 15.0, None), True),
    (("damage", "more", 20.0, None), False),
    (("armor", "flat", 15.0, None), False),
    (("evasion", "increased", 15.0, None), False),
    (("damage", "increased", -5.0, None), False),
    (("damage", "increased", 20.0, ("scope", "Element.War")), False),
    (("damage", "increased", 1.0, ("per", "block_chance")), False),
])
def test_which_grants_a_share_reaches(entry, shared):
    assert gen.grant_is_shared_with_allies(*entry) is shared


@pytest.mark.parametrize(("text", "says"), [
    ("Duration=5; AllyRadius=0; AllyDamageTakenLess=30", "AllyRadius=0 must be above nought"),
    ("Duration=5; AllyRadius=6; AllyDamageTakenLess=0", "AllyDamageTakenLess=0 must be above nought and below 100"),
    ("Duration=5; AllyRadius=6; AllyDamageTakenLess=100", "AllyDamageTakenLess=100 must be above nought and below 100"),
    ("Duration=5; Grants=armor:increased:5; AllyRadius=6; AllySharePercent=0",
     "AllySharePercent=0 must be above nought and at most 100"),
    ("Duration=5; Grants=armor:increased:5; AllyRadius=6; AllySharePercent=150",
     "AllySharePercent=150 must be above nought and at most 100"),
    ("Duration=5; AllyRadius=6; AllyGadgetsOnly=1; GadgetHealthPercent=-5", "GadgetHealthPercent=-5 must be above nought"),
    ("Duration=5; ReflectsBlockedPercent=0", "ReflectsBlockedPercent=0 must be above nought"),
    ("Duration=5; HitBonusOfMaximumHealth=0", "HitBonusOfMaximumHealth=0 must be above nought"),
    ("Duration=5; HitBonusOfMaximumHealth=lots", "not a number"),
    ("Duration=5; AllyRadius=6", "AllyRadius gives its allies nothing"),
    ("Duration=5; AllyDamageTakenLess=30", "states AllyDamageTakenLess and no AllyRadius"),
    ("Duration=5; AllyGadgetsOnly=1", "states AllyGadgetsOnly and no AllyRadius"),
    ("Duration=5; AllyIncreasedDamage=15", "states AllyIncreasedDamage and no AllyRadius"),
    ("Duration=5; AllyRadius=6; GadgetHealthPercent=20", "GadgetHealthPercent needs AllyGadgetsOnly=1"),
    ("Duration=5; AllyRadius=6; AllySharePercent=50", "AllySharePercent shares the row's damage and armor grants"),
    ("Duration=5; Grants=armor:flat:5; AllyRadius=6; AllySharePercent=50",
     "AllySharePercent shares the row's damage and armor grants"),
    ("Duration=5; Grants=damage:increased:5:scope=Element.War; AllyRadius=6; AllySharePercent=50",
     "AllySharePercent shares the row's damage and armor grants"),
    ("Duration=5; StoresBlockedDamage=1", "StoresBlockedDamage needs a StoreCapPercent above nought"),
    ("AllyRadius=6; AllyDamageTakenLess=30", "no Duration above nought"),
    ("ReflectsBlockedPercent=500", "no Duration above nought"),
    ("HitBonusOfMaximumHealth=10", "no Duration above nought"),
    ("StoresBlockedDamage=1; StoreCapPercent=200", "no Duration above nought"),
])
def test_a_bad_value_or_a_missing_partner_of_a_new_key_is_refused_with_the_reason(text, says):
    assert says in refused(text)


def test_the_controls_of_the_refusals_are_accepted():
    """The bounds' own edges, each key with what it needs, and an aura's `AllyIncreasedDamage` with no `AllyRadius`."""
    assert parse("Duration=1; AllyRadius=0.5; AllyDamageTakenLess=99.5")["AllyDamageTakenLess"] == "99.5"
    assert parse("Duration=1; Grants=armor:increased:5; AllyRadius=1; AllySharePercent=100")["AllySharePercent"] == "100"
    assert parse("Duration=1; AllyRadius=1; AllyIncreasedDamage=1")["AllyIncreasedDamage"] == "1"
    assert parse("Duration=1; ReflectsBlockedPercent=0.5")["ReflectsBlockedPercent"] == "0.5"
    assert parse("Duration=1; HitBonusOfMaximumHealth=0.5")["HitBonusOfMaximumHealth"] == "0.5"
    assert parse("Duration=1; StoresBlockedDamage=1; StoreCapPercent=1")["StoresBlockedDamage"] == "1"
    assert parse("Radius=6; Interval=1; AllyIncreasedDamage=8", "Aura")["AllyIncreasedDamage"] == "8"


@pytest.mark.parametrize("key", NEW_KEYS)
@pytest.mark.parametrize("shape", sorted(gen.SHAPE_PARAMS))
def test_each_key_is_a_self_buffs_alone(key, shape):
    """Where a key is not listed it is refused by name, before any check of what it says."""
    if shape == "SelfBuff":
        assert key in gen.SHAPE_PARAMS[shape]
    else:
        assert f"has no parameter '{key}'" in refused(f"Radius=3; {key}=1", shape)


def test_the_simulation_mirror_holds_each_key_on_the_self_buff_alone():
    for key in NEW_KEYS:
        holding = {shape for shape, params in enemy_abilities.SHAPE_PARAMS.items() if key in params}
        assert holding == {"SelfBuff"}, key


def test_the_cpp_reader_reads_each_key_in_the_second_half_and_refuses_what_the_generator_refuses():
    source = PARSER.read_text(encoding="utf-8")
    second_half = source.index("if (!bKeyStillUnread)")
    for key in NEW_KEYS:
        assert f'Key.Equals(TEXT("{key}")' in source, f"{PARSER.name} does not read {key}"
        assert source.index(f'Key.Equals(TEXT("{key}")') > second_half, key
    for refusal in ("AllyRadius=%s must be above nought",
                    "AllySharePercent=%s must be above nought and at most 100",
                    "AllyDamageTakenLess=%s must be above nought and below 100",
                    "GadgetHealthPercent=%s must be above nought",
                    "ReflectsBlockedPercent=%s must be above nought",
                    "HitBonusOfMaximumHealth=%s must be above nought",
                    "AllyRadius gives its allies nothing",
                    "GadgetHealthPercent needs AllyGadgetsOnly=1",
                    "AllySharePercent shares the row's damage and armor grants of kind increased",
                    "StoresBlockedDamage needs a StoreCapPercent above nought"):
        assert refusal in source, f"{PARSER.name} no longer refuses with '{refusal}'"


def test_the_cpp_share_test_is_the_generators():
    """`FCataclysmSkillGrant::IsSharedWithAllies` names the same two stats, the same kind and the same three refusals."""
    header = SHAPE_HEADER.read_text(encoding="utf-8")
    body = header[header.index("bool IsSharedWithAllies() const"):]
    body = body[:body.index("}")]
    assert set(re.findall(r'FName\(TEXT\("([a-z_]+)"\)\)', body)) == {"damage", "armor"}
    for clause in ("Bucket == ECataclysmStatBucket::Increased", "Value > 0.0f", "Scale == ECataclysmStatScale::Fixed",
                   "Condition == ECataclysmStatCondition::Always", "!Scope.IsValid()"):
        assert clause in body, clause


def test_a_block_is_told_to_the_running_buffs_before_its_rows_act():
    """P5 and P6 hang on `NoteBlocked`, the one call a resolved blow's block makes, before the `block` event."""
    source = (ABILITIES / "CataclysmAbilitySystemComponent.cpp").read_text(encoding="utf-8")
    body = function_body(source, "void UCataclysmAbilitySystemComponent::NoteBlocked(const AActor* Attacker")
    told = body.index("UCataclysmSelfBuffSkill::NoteBlockedByHolder(this, Attacker, DamageBlocked);")
    assert told < body.index('ActOnEvent(FName(TEXT("block"))')
    spend = function_body(source, "float UCataclysmAbilitySystemComponent::SpendStoredAbsorbedDamage(")
    # Paid whole, or a share of it per hit still due under Braced Guard's skill enchantment (WAR-SHD-P-2, 2026-12-19):
    # with one hit due, the share is the whole store.
    assert "const float Share = BlockedDamageForNextAttack / static_cast<float>(Due);" in spend
    assert "Added += Share;" in spend
    assert "BlockedDamageForNextAttack = 0.0f;" in function_body(
        source, "FCataclysmWhatDeathEnded UCataclysmAbilitySystemComponent::ClearWhatDeathEnds()")


def test_the_reflection_is_dealt_as_the_worn_rows_reflection_is():
    """P6's delivery carries the five flags the worn row's `bReflectBlocked` share carries."""
    body = function_body(TEMPLATES.read_text(encoding="utf-8"), "void UCataclysmSelfBuffSkill::NoteBlockedByHolder(")
    for flag in ("bCannotBeRetaliatedAgainst", "bCannotCriticallyStrike", "bCarriesNoWeaponSubType", "bCannotLeech",
                 "bIsRetaliation"):
        assert f"Delivery.{flag} = true;" in body, flag
    assert "UCataclysmSkillEffects::ApplyDirectDamage(Self, Returned, Reflected, Delivery);" in body


def test_every_hit_carries_the_bonus_but_a_tick_and_a_share_on_an_ally_do_not():
    source = (ABILITIES / "CataclysmSkillEffects.cpp").read_text(encoding="utf-8")
    body = function_body(source, "float UCataclysmSkillEffects::ApplyHit(")
    bonus = body.index("UCataclysmSelfBuffSkill::HitBonusOfMaximumHealthFor(Source)")
    gate = body.rindex("if (", 0, bonus)
    assert body[gate:bonus].count("!Arrived.bIsDamageOverTime && !bAShareOnAnAlly && NamedCastBy.IsExplicitlyNull()") == 1


def test_the_allies_figures_are_laid_at_the_cast_and_taken_back_however_the_buff_ends():
    source = TEMPLATES.read_text(encoding="utf-8")
    activate = function_body(source, "void UCataclysmSelfBuffSkill::ActivateAbility(")
    assert activate.index("LayGrants();") < activate.index("HelpAlliesAtTheCast(Lasts);")
    assert "LetAlliesGo();" in function_body(source, "void UCataclysmSelfBuffSkill::EndAbility(")
    # EACH ALLY IS HELPED BY ONE HELPER SINCE WAR SHOUT'S BANNER (WAR-GS-P-2, 2026-12-19), which helps allies as they
    # walk in; the cast still helps every ally it finds through it.
    helping = function_body(source, "void UCataclysmSelfBuffSkill::HelpAlliesAtTheCast(")
    assert "HelpOneAlly(Ally, Figures, Lasts);" in helping
    one = function_body(source, "bool UCataclysmSelfBuffSkill::HelpOneAlly(")
    # THE MAXIMUM FIRST, so the raised health is not held to the old maximum (issue #1096's order).
    assert one.index("SetNumericAttributeBase(Maximum, Before + Added);") < one.index(
        "SetNumericAttributeBase(Health, Theirs->GetNumericAttribute(Health) + Added);")
    assert "RefusesBuffsFromAllies(Ally)" in one and "Gadget->IsGadget()" in one


def test_the_two_new_stack_kinds_are_read_by_the_damage_calculation():
    source = (ABILITIES / "CataclysmDamageCalculation.cpp").read_text(encoding="utf-8")
    assert "* (1.0f + IncreasedByAnAlly / 100.0f)" in source
    assert "UCataclysmAbilitySystemComponent::PlacedArmourIncreasedPercentOn(Defender)" in source
    less = source.index("UCataclysmAbilitySystemComponent::PlacedDamageTakenLessPercentOn(Defender)")
    # BESIDE STEP 6a AND OUTSIDE STEP 6, so a defender with no combat set -- an Imp -- meets it.
    assert source.index("6a. A COMMANDED DEFENDER'S SHARE") < less < source.index("6a2. A BLEED AGAINST")


def test_the_generated_rows_and_the_unreal_tests_state_the_five_cells_and_the_unchanged_sentences():
    rows = generated_rows()
    source = UNREAL_TESTS.read_text(encoding="utf-8")
    for row_name, skill, cell, constant, _place, figures in ROWS:
        row = rows[row_name]
        assert (row["SkillName"], row["Shape"], row["ShapeParams"]) == (skill, "SelfBuff", cell), row_name
        for figure in figures:
            assert figure in row["SkillDescription"], (row_name, figure)
        stated = re.search(rf'{constant}\s*=\s*TEXT\(((?:\s*"[^"]*")+)\s*\)', source)
        assert stated, f"{constant} was not found in {UNREAL_TESTS.name}"
        joined = "".join(re.findall(r'"([^"]*)"', stated.group(1)))
        assert joined == cell, f"{constant} holds {joined!r}; the table holds {cell!r}"


def test_the_reapply_script_writes_the_five_rows_with_no_reworded_sentence():
    by_place = {(row.weapon, row.slot): row for row in war.ROWS}
    for piece in ("P5", "P6", "P7", "P8", "P12"):
        assert piece in war.BUILT and piece in war.KNOWN_PIECES, piece
    for _row_name, _skill, cell, _constant, place, _figures in ROWS:
        row = by_place[place]
        assert (row.shape, row.params) == ("SelfBuff", cell), place
        assert row.works, place
        assert row.reword is None, place
        # PHALANX STANCE ALONE LOSES A TAG (the coordinating session's ruling): it places nothing.
        expected_tags = ("Type.Deployable", "") if place == ("Spear", "Support") else None
        assert row.tags == expected_tags, place


def test_phalanx_stances_tags_lose_type_deployable_and_keep_everything_else():
    """The coordinating session's WS4b ruling: Phalanx Stance places nothing, so its Tags lose Type.Deployable and
    gadget rows keyed on it do not reach it. Every other tag is kept, in its order."""
    with WEAPON_SKILLS.open(encoding="utf-8-sig", newline="") as handle:
        tags = next(row["Tags"] for row in csv.DictReader(handle) if row["Name"] == "War_Spear_Support")
    names = [piece.strip() for piece in tags.split(",")]
    assert "Type.Deployable" not in names, tags
    assert names == ["Item.Weapon.Spear", "Element.War", "Stat.Defense.Melee", "Stat.Offense.Global", "Type.Buff",
                     "Slot.Support"]
