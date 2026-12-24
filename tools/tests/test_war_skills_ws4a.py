"""The War weapon skills' slice WS4a, on the generator's side. Issue #2972.

The WS4 plan (`.claude/windows/ws4_plan.md`), accepted by the coordinating session on 2026-11-29 under the owner's two
rulings of 2026-11-28, "Build all as written" (Fortify, Iron Skin, Combat Stance) and "Accept, minions=allies"
(Executioner's Arc, Armor Piercing Bolt, Flaying Lash). Its pieces, keyed as follows:

- P1, `cannot_walk` joins a self buff's `Grants` (Fortify's "You cannot move while braced").
- P2, a `Grants` entry may carry a fourth part: `per=<scale>`, `when=<condition>[/<value>]` or `scope=<tag>`.
- P3, Iron Skin's shorter staggers: `debuff_duration_taken` joins `Grants`, scoped to `State.Staggered` (in place of the
  plan's new stat, which the existing one with a scope makes unnecessary).
- P4, `StaggerBecomesDamage=<percent>` and `StaggerBecomesDamageSeconds=<seconds>` on a self buff (Iron Skin).
- P10, `KillsBelowPercent=<percent>` and `StaggerAbovePercent=<percent>` on a Strike (Executioner's Arc).
- P11, `ArmourIgnored=<percent>` on a Strike or a Projectile (Armor Piercing Bolt).

EACH KEY IS SHOWN BOTH WAYS, accepted and refused. The Unreal tests read the six cells from `CataclysmWarSkillsTests.cpp`,
compared here with the generated table's, and the three reworded sentences are compared with the reapply script's and
the table's, verbatim.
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

WHERE = "Weapon Skills row (War WS4a)"
ABILITIES = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem"
PARSER = ABILITIES / "CataclysmSkillShape.cpp"
UNREAL_TESTS = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Tests" / "CataclysmWarSkillsTests.cpp"
WEAPON_SKILLS = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"

FORTIFY = ("Duration=10; Grants=armor:increased:25,damage:increased:20:scope=Element.War,attack_speed:increased:50,"
           "cannot_walk:flat:1")
COMBAT_STANCE = "Duration=8; Grants=block_chance:flat:20,damage_taken:more:-10,damage:increased:1:per=block_chance"
IRON_SKIN = ("Duration=10; Grants=armor:increased:30,debuff_duration_taken:increased:-60:scope=State.Staggered; "
             "StaggerBecomesDamage=10; StaggerBecomesDamageSeconds=3")
EXECUTIONERS_ARC = "Radius=4; Angle=180; KillsBelowPercent=5; Stagger=1.5; StaggerAbovePercent=90"
ARMOR_PIERCING_BOLT = "Range=14; Radius=0.5; Speed=3000; ArmourIgnored=40"
FLAYING_LASH = "Radius=6; Angle=30; MaxTargets=1; Ailment=Bleed; AilmentMagnitude=2; Effect=Weaken; EffectDuration=2"

#: THE COORDINATING SESSION'S CONFIRMED SENTENCES, 2026-11-29, verbatim.
FORTIFY_SENTENCE = ("Brace your crossbow and dig in, increasing your armor by 25% and your damage from War skills by 20% "
                    "for 10 seconds. You cannot move while braced but your attack speed is increased by 50%.")
ARMOR_PIERCING_BOLT_SENTENCE = ("Fire a specially crafted bolt that ignores 40% of the target's armor, dealing heavy "
                                "damage.")
FLAYING_LASH_SENTENCE = ("Crack your whip with full force against a target up to 6 meters away, dealing heavy damage and "
                         "applying bleed at double its normal damage. The force of the blow also Weakens the target for "
                         "2 seconds.")

#: (row name, skill name, shape, cell, the constant in the Unreal tests, (weapon, slot), the sentence when reworded)
ROWS = (
    ("War_2H_Crossbow_Support", "Fortify", "SelfBuff", FORTIFY, "FortifyCell", ("2H Crossbow", "Support"),
     FORTIFY_SENTENCE),
    ("War_Sword_Support", "Combat Stance", "SelfBuff", COMBAT_STANCE, "CombatStanceCell", ("Sword", "Support"), None),
    ("War_Fist_Support", "Iron Skin", "SelfBuff", IRON_SKIN, "IronSkinCell", ("Fist", "Support"), None),
    ("War_Greatsword_Heavy", "Executioner's Arc", "Strike", EXECUTIONERS_ARC, "ExecutionersArcCell",
     ("Greatsword", "Heavy"), None),
    ("War_Crossbow_Heavy", "Armor Piercing Bolt", "Projectile", ARMOR_PIERCING_BOLT, "ArmorPiercingBoltCell",
     ("Crossbow", "Heavy"), ARMOR_PIERCING_BOLT_SENTENCE),
    ("War_Whip_Heavy", "Flaying Lash", "Strike", FLAYING_LASH, "FlayingLashCell", ("Whip", "Heavy"),
     FLAYING_LASH_SENTENCE),
)

#: The keys this slice added, and the shapes allowed to state each.
NEW_KEYS = {
    "ArmourIgnored": {"Strike", "Projectile"},
    # AND A BUFF WHOSE RIDERS GO WITH EVERY BLOW since 2026-12-21: the Void Fist's Appetite.
    "KillsBelowPercent": {"Strike", "SelfBuff"},
    "StaggerAbovePercent": {"Strike"},
    "StaggerBecomesDamage": {"SelfBuff"},
    "StaggerBecomesDamageSeconds": {"SelfBuff"},
}


def parse(text: str, shape: str) -> dict[str, str]:
    return gen.parse_shape_params(text, shape, WHERE)


def refused(text: str, shape: str) -> str:
    with pytest.raises(gen.DataError) as raised:
        parse(text, shape)
    return str(raised.value)


def generated_rows() -> dict[str, dict[str, str]]:
    with WEAPON_SKILLS.open(encoding="utf-8-sig", newline="") as handle:
        return {row["Name"]: row for row in csv.DictReader(handle)}


def function_body(source: str, signature: str) -> str:
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


def test_the_six_cells_are_accepted_and_say_what_the_sentences_say():
    fortify = gen.grant_entries(parse(FORTIFY, "SelfBuff")["Grants"], WHERE)
    assert fortify == [("armor", "increased", 25.0, None), ("damage", "increased", 20.0, ("scope", "Element.War")),
                       ("attack_speed", "increased", 50.0, None), ("cannot_walk", "flat", 1.0, None)]
    stance = gen.grant_entries(parse(COMBAT_STANCE, "SelfBuff")["Grants"], WHERE)
    assert stance == [("block_chance", "flat", 20.0, None), ("damage_taken", "more", -10.0, None),
                      ("damage", "increased", 1.0, ("per", "block_chance"))]
    iron = parse(IRON_SKIN, "SelfBuff")
    assert gen.grant_entries(iron["Grants"], WHERE) == [
        ("armor", "increased", 30.0, None), ("debuff_duration_taken", "increased", -60.0, ("scope", "State.Staggered"))]
    assert (iron["StaggerBecomesDamage"], iron["StaggerBecomesDamageSeconds"], iron["Duration"]) == ("10", "3", "10")
    arc = parse(EXECUTIONERS_ARC, "Strike")
    assert (arc["Angle"], arc["KillsBelowPercent"], arc["Stagger"], arc["StaggerAbovePercent"]) == ("180", "5", "1.5",
                                                                                                    "90")
    assert parse(ARMOR_PIERCING_BOLT, "Projectile")["ArmourIgnored"] == "40"
    lash = parse(FLAYING_LASH, "Strike")
    assert (lash["Radius"], lash["MaxTargets"], lash["AilmentMagnitude"], lash["Effect"], lash["EffectDuration"]) == (
        "6", "1", "2", "Weaken", "2")


def test_the_three_part_grants_still_read_as_three_parts():
    """THE CONTROL OF THE FOURTH PART: `parse_grants` answers what it answered before WS4a for every entry."""
    assert gen.parse_grants("attack_speed:increased:20, damage:increased:15:scope=Element.War", WHERE) == [
        ("attack_speed", "increased", 20.0), ("damage", "increased", 15.0)]
    assert gen.grant_parts("attack_speed:increased:20, damage:increased:15:scope=Element.War", WHERE) == [
        None, ("scope", "Element.War")]


@pytest.mark.parametrize("grants", [
    "damage:increased:5:when=health_below/50",
    "damage_taken:more:-25:when=hit_is_melee_attack",
    "armor:flat:40:when=in_combat",
    "damage:increased:2:per=armor",
    "debuff_duration_taken:increased:50",
])
def test_a_good_fourth_part_or_a_new_stat_is_accepted(grants):
    assert parse(f"Duration=6; Grants={grants}", "SelfBuff")["Grants"] == grants


@pytest.mark.parametrize(("grants", "says"), [
    ("damage:increased:1:per=no_such_scale", "per=no_such_scale names no scale"),
    ("armor:increased:1:per=block_chance", "per= scales damage alone"),
    ("damage:increased:1:per=own_stacks", "needs more than a grant's step of 1"),
    ("damage:increased:1:per=enemies_in_reach", "needs more than a grant's step of 1"),
    ("damage:increased:1:when=no_such_condition", "when=no_such_condition names no condition"),
    ("damage:increased:1:when=health_below", "written when=health_below/<value>"),
    ("damage:increased:1:when=health_below/lots", "written when=health_below/<value>"),
    ("damage:increased:1:when=health_below/150", "between 0 and 100"),
    ("damage:increased:1:when=in_combat/3", "compares nothing, so it takes no value"),
    ("attack_speed:increased:1:when=hit_is_melee_attack", "asks about a blow taken"),
    ("armor:increased:1:when=target_is_boss", "asks about a hit dealt"),
    ("debuff_duration_taken:increased:1:when=in_combat", "nothing asks debuff_duration_taken under a condition"),
    ("armor:increased:1:scope=Element.War", "scope= narrows damage and debuff_duration_taken alone"),
    ("damage:increased:1:scope=not a tag", "scope=not a tag is not a tag"),
    ("damage:increased:1:sideways=1", "its fourth part is not per=, when= or scope="),
    ("damage:increased:1:6", "its fourth part is not per=, when= or scope="),
    ("damage:increased:1:per=block_chance:x", "is not stat:kind:value"),
    ("cannot_walk:flat:0", "grants nothing"),
])
def test_a_bad_fourth_part_is_refused_with_the_reason(grants, says):
    assert says in refused(f"Duration=6; Grants={grants}", "SelfBuff")


@pytest.mark.parametrize(("text", "shape", "says"), [
    ("Radius=3; ArmourIgnored=0", "Strike", "ArmourIgnored=0 must be above nought and at most 100"),
    ("Radius=3; ArmourIgnored=-5", "Strike", "must be above nought and at most 100"),
    ("Range=14; Radius=0.5; Speed=3000; ArmourIgnored=101", "Projectile", "ArmourIgnored=101 must be above nought"),
    ("Radius=3; ArmourIgnored=lots", "Strike", "not a number"),
    ("Radius=3; KillsBelowPercent=0", "Strike", "KillsBelowPercent=0 must be above nought and below 100"),
    ("Radius=3; KillsBelowPercent=100", "Strike", "KillsBelowPercent=100 must be above nought and below 100"),
    ("Radius=3; Stagger=1; StaggerAbovePercent=0", "Strike", "StaggerAbovePercent=0 must be above nought"),
    ("Radius=3; Stagger=1; StaggerAbovePercent=100", "Strike", "StaggerAbovePercent=100 must be above nought"),
    ("Radius=3; StaggerAbovePercent=90", "Strike", "no Stagger above nought"),
    ("Duration=8; StaggerBecomesDamage=0; StaggerBecomesDamageSeconds=3", "SelfBuff",
     "StaggerBecomesDamage=0 must be above nought"),
    ("Duration=8; StaggerBecomesDamage=10; StaggerBecomesDamageSeconds=-1", "SelfBuff",
     "StaggerBecomesDamageSeconds=-1 must be above nought"),
    ("Duration=8; StaggerBecomesDamage=10", "SelfBuff", "are stated together"),
    ("Duration=8; StaggerBecomesDamageSeconds=3", "SelfBuff", "are stated together"),
    ("StaggerBecomesDamage=10; StaggerBecomesDamageSeconds=3", "SelfBuff", "no Duration above nought"),
])
def test_a_bad_value_of_a_new_key_is_refused_with_the_reason(text, shape, says):
    assert says in refused(text, shape)


def test_the_controls_of_the_refusals_are_accepted():
    """The bounds' own edges, and the keys each where it is allowed."""
    assert parse("Radius=3; ArmourIgnored=100", "Strike")["ArmourIgnored"] == "100"
    assert parse("Radius=3; KillsBelowPercent=99.5", "Strike")["KillsBelowPercent"] == "99.5"
    assert parse("Radius=3; Stagger=1; StaggerAbovePercent=0.5", "Strike")["StaggerAbovePercent"] == "0.5"
    assert parse("Duration=1; StaggerBecomesDamage=1; StaggerBecomesDamageSeconds=1", "SelfBuff")[
        "StaggerBecomesDamage"] == "1"


@pytest.mark.parametrize("key", sorted(NEW_KEYS))
@pytest.mark.parametrize("shape", sorted(gen.SHAPE_PARAMS))
def test_each_key_is_its_own_shapes_alone(key, shape):
    """Where a key is not listed it is refused by name, before any check of what it says."""
    if shape in NEW_KEYS[key]:
        assert key in gen.SHAPE_PARAMS[shape]
    else:
        assert f"has no parameter '{key}'" in refused(f"Radius=3; {key}=1", shape)


def test_the_simulation_mirror_holds_each_key_on_the_same_shapes():
    for key, shapes in NEW_KEYS.items():
        holding = {shape for shape, params in enemy_abilities.SHAPE_PARAMS.items() if key in params}
        assert holding == shapes, key


def test_the_cpp_reader_reads_and_refuses_each_key():
    source = PARSER.read_text(encoding="utf-8")
    for key in sorted(NEW_KEYS):
        assert f'Key.Equals(TEXT("{key}")' in source, f"{PARSER.name} does not read {key}"
    for refusal in ("ArmourIgnored=%s must be above nought and at most 100",
                    "KillsBelowPercent=%s must be above nought and below 100",
                    "StaggerAbovePercent=%s must be above nought and below 100",
                    "StaggerBecomesDamage=%s must be above nought",
                    "StaggerBecomesDamageSeconds=%s must be above nought",
                    "StaggerAbovePercent needs a Stagger above nought",
                    "StaggerBecomesDamage and StaggerBecomesDamageSeconds are stated together"):
        assert refusal in source, f"{PARSER.name} no longer refuses with '{refusal}'"


def test_each_new_key_is_read_in_the_second_half_of_the_chain():
    """MSVC's C1061 split the chain in two; every key added since goes in the second half (the parser says so)."""
    source = PARSER.read_text(encoding="utf-8")
    second_half = source.index("if (!bKeyStillUnread)")
    for key in sorted(NEW_KEYS):
        assert source.index(f'Key.Equals(TEXT("{key}")') > second_half, key


def test_the_cpp_reader_holds_the_same_fourth_parts_and_the_same_two_narrowed_lists():
    """`ReadGrantPart` reads the three kinds of part, and its two stat lists are the generator's."""
    source = PARSER.read_text(encoding="utf-8")
    body = function_body(source, "static bool ReadGrantPart(")
    for kind in sorted(gen.GRANT_PARTS):
        assert f'Kind.Equals(TEXT("{kind}")' in body, kind
    scaled = re.search(r'ScaledGrantStat\s*=\s*TEXT\("([a-z_]+)"\)', source)
    scoped = re.search(r"ScopedGrantStats\[\]\s*=\s*\{(.*?)\};", source, re.DOTALL)
    assert scaled and scoped, f"the two narrowed lists were not found in {PARSER.name}"
    assert {scaled.group(1)} == set(gen.GRANT_SCALED_STATS)
    assert set(re.findall(r'TEXT\("([a-z_]+)"\)', scoped.group(1))) == set(gen.GRANT_SCOPED_STATS)
    # AND WHAT IT BUILDS IS ASKED OF THE PIPELINE BEFORE IT IS ACCEPTED, so a row the pipeline would refuse at the cast
    # is refused at the read.
    assert "UCataclysmStatPipeline::ValidateModifier(Probe)" in body


def test_lay_grants_copies_the_fourth_part_onto_the_modifier():
    source = (ABILITIES / "CataclysmSkillTemplates.cpp").read_text(encoding="utf-8")
    body = function_body(source, "void UCataclysmSelfBuffSkill::LayGrants()")
    for line in ("Modifier.Scale = Grant.Scale;", "Modifier.ScaleStep = Grant.ScaleStep;",
                 "Modifier.Condition = Grant.Condition;", "Modifier.ConditionValue = Grant.ConditionValue;",
                 "Modifier.RequiredTags.AddTag(Grant.Scope);"):
        assert line in body, line


def test_a_stagger_is_turned_into_damage_after_its_refusals_and_before_its_tag():
    """P4's hook in `ApplyStagger`: after the immunity and the health ceiling, before the tag is laid."""
    source = (ABILITIES / "CataclysmSkillEffects.cpp").read_text(encoding="utf-8")
    body = function_body(source, "bool UCataclysmSkillEffects::ApplyStagger(")
    turned = body.index("UCataclysmSelfBuffSkill::TurnAStaggerIntoDamage(Target)")
    assert body.index('IsImmuneTo(Target, TEXT("Stagger"))') < turned
    # The health that counts, what a target owes under Deficit taken off, since the owner's Masochist tree edit of
    # 2026-12-21.
    assert body.index("UCataclysmHealthDebt::HealthCountedPercent(Struck) > 100.0f - Reduction") < turned
    assert turned < body.index("ApplyTagForDuration(Instigator, Target, StaggeredTag(), Scaled)")


def test_the_arcs_gate_reads_health_before_the_blow_and_the_execute_comes_last():
    source = (ABILITIES / "CataclysmSkillTemplate.cpp").read_text(encoding="utf-8")
    hit = function_body(source, "int32 UCataclysmSkillTemplate::StrikeNext(")
    assert hit.index("CataclysmSkillTemplateHealth::ShareOf(Target)") < hit.index("UCataclysmSkillEffects::ApplyHit(")
    assert "ApplyStatedHitMarksTo(Self, Target, HealthShareBeforeBlow);" in hit
    marks = function_body(source, "void UCataclysmSkillTemplate::ApplyStatedHitMarksTo(")
    assert marks.index("UCataclysmSkillEffects::ApplyStagger(") < marks.index(
        "Theirs->KillIfLeftBelow(Self, Params.KillsBelowPercent)")


def test_the_armour_ignored_rides_every_blow_of_the_skill():
    """P11: the row's figure on the delivery `HitTargets` builds (in `BeginTheBlows`, the first step of the body it filters into) and on a flying shot's, copied when it is fired."""
    template = (ABILITIES / "CataclysmSkillTemplate.cpp").read_text(encoding="utf-8")
    assert "Delivery.NamedArmorPenetrationPercent = Params.ArmourIgnoredPercent;" in function_body(
        template, "bool UCataclysmSkillTemplate::BeginTheBlows(")
    projectile = (ABILITIES / "CataclysmProjectile.cpp").read_text(encoding="utf-8")
    assert "Delivery.NamedArmorPenetrationPercent = ArmourIgnoredPercent;" in function_body(
        projectile, "void ACataclysmProjectile::HitOne(")
    assert "Projectile->ArmourIgnoredPercent = Firing->Params.ArmourIgnoredPercent;" in projectile


def test_a_scope_naming_no_tag_the_game_has_is_refused_and_a_known_one_is_not():
    known = {"Element", "Element.War", "State", "State.Staggered"}
    good = {"WeaponSkills": [{"Name": "A", "ShapeParams": IRON_SKIN}, {"Name": "B", "ShapeParams": FORTIFY}]}
    assert gen.validate_grant_scopes(good, known) == []
    bad = {"WeaponSkills": [{"Name": "C", "ShapeParams": "Duration=8; Grants=damage:increased:5:scope=Element.Nope"}]}
    assert gen.validate_grant_scopes(bad, known) == ["WeaponSkills/C: Grants is scoped to Element.Nope, an undefined tag"]
    # THE CONTROL: a row stating no Grants, and one whose entries have no scope, are not looked at.
    plain = {"WeaponSkills": [{"Name": "D", "ShapeParams": "Radius=3"},
                              {"Name": "E", "ShapeParams": "Duration=8; Grants=armor:flat:5"}]}
    assert gen.validate_grant_scopes(plain, known) == []


def test_the_generated_rows_and_the_unreal_tests_state_the_six_cells_and_the_ruled_sentences():
    rows = generated_rows()
    source = UNREAL_TESTS.read_text(encoding="utf-8")
    for row_name, skill, shape, cell, constant, _place, sentence in ROWS:
        row = rows[row_name]
        assert (row["SkillName"], row["Shape"], row["ShapeParams"]) == (skill, shape, cell), row_name
        if sentence is not None:
            assert row["SkillDescription"] == sentence, row_name
        stated = re.search(rf'{constant}\s*=\s*TEXT\(((?:\s*"[^"]*")+)\s*\)', source)
        assert stated, f"{constant} was not found in {UNREAL_TESTS.name}"
        joined = "".join(re.findall(r'"([^"]*)"', stated.group(1)))
        assert joined == cell, f"{constant} holds {joined!r}; the table holds {cell!r}"


def test_the_unchanged_sentences_still_say_what_the_cells_do():
    """Built as written: the three sentences no ruling rewords still state each figure their cells hold."""
    rows = generated_rows()
    for row_name, figures in (
            ("War_Sword_Support", ("block chance by 20%", "incoming damage by 10%", "8 seconds",
                                   "equal to your current block chance percentage")),
            ("War_Fist_Support", ("armor by 30%", "stagger duration by 60%", "10 seconds", "10% bonus damage",
                                  "3 seconds")),
            ("War_Greatsword_Heavy", ("180 degree cone", "below 5% HP", "above 90% HP", "1.5 seconds"))):
        for figure in figures:
            assert figure in rows[row_name]["SkillDescription"], (row_name, figure)


def test_the_reapply_script_writes_the_six_rows_and_their_sentences_verbatim():
    by_place = {(row.weapon, row.slot): row for row in war.ROWS}
    for piece in ("P1", "P2", "P3", "P4", "P10", "P11"):
        assert piece in war.BUILT and piece in war.KNOWN_PIECES, piece
    # P5 WAS IN THIS LIST UNTIL SLICE WS4b BUILT IT (Braced Guard's store), P9 UNTIL SLICE WS4c BUILT IT (Skull
    # Splitter's gore), AND P21 UNTIL SLICE WS4d BUILT IT (Worldbreaker's hold): every one of the 21 is built now.
    assert {f"P{n}" for n in range(1, 22)} <= war.BUILT
    for _row_name, _skill, shape, cell, _constant, place, sentence in ROWS:
        row = by_place[place]
        assert (row.shape, row.params) == (shape, cell), place
        assert row.works, place
        if sentence is None:
            assert row.reword is None, place
        else:
            assert row.reword is not None and row.reword[1] == sentence, place
