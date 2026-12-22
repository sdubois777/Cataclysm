"""The War weapon skills' slice WS4c, on the generator's side. Issue #2972.

The WS4 plan (`.claude/windows/ws4_plan.md`), accepted by the coordinating session on 2026-11-29 under the owner's two
rulings of 2026-11-28: "Build all as written" (Skull Splitter, Vanishing Trap, Death by a Thousand Cuts, with the
coordinating session's ruled readings) and "Accept, minions=allies" (Bladestorm, its sentence confirmed verbatim). Its
pieces:

- P9, `OnDeath=Gore` beside `OnDeathAilment`, `OnDeathAilmentMagnitude` and `OnDeathRange` on a Strike: a creature the
  skill's own blow kills explodes, laying the ailment on the enemies near it (Skull Splitter).
- P15, `DepartureTrapNeedsEnemyWithin=<metres>` beside `LeavesTrapAtDeparture=1`: the departure trap is left only when
  an enemy stood within that reach of the move's path (Vanishing Trap).
- P16, `TrapLifeSeconds` and `TrapStrikesEach=1` on a trap a row leaves: it stands its own life and strikes each enemy
  once, not used up (Vanishing Trap).
- P17, `TrapAilment` and `TrapAilmentMagnitude` on a trap a row leaves: its blast's ailment (both Dagger rows).
- P18, `LeavesTrapsInARing=<count>` beside `RingRadius` on a self buff: traps in a ring at the cast.
- P19, `TrapMagnitudeWhileBuffRuns=1`: the ring's magnitude holds only while the buff runs.
- P20, `TrapsGoOffAtEnd=1`: the ring's standing traps go off when the buff ends (Death by a Thousand Cuts).

EACH KEY IS SHOWN BOTH WAYS, accepted and refused. The Unreal tests read the four cells from
`CataclysmWarSkillsTests.cpp`, compared here with the generated table's.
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

import apply_many_hit_ultimates_2026_12_22 as many_hits  # noqa: E402
import generate_datatables as gen  # noqa: E402
import reapply_war_skills_workbook as war  # noqa: E402
from cataclysm_sim import enemy_abilities  # noqa: E402

WHERE = "Weapon Skills row (War WS4c)"
ABILITIES = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem"
PARSER = ABILITIES / "CataclysmSkillShape.cpp"
TEMPLATE = ABILITIES / "CataclysmSkillTemplate.cpp"
TEMPLATES = ABILITIES / "CataclysmSkillTemplates.cpp"
MINION = ABILITIES / "CataclysmMinion.cpp"
EFFECTS = ABILITIES / "CataclysmSkillEffects.cpp"
WOUND_BURST = ABILITIES / "CataclysmWoundBurst.cpp"
UNREAL_TESTS = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Tests" / "CataclysmWarSkillsTests.cpp"
WEAPON_SKILLS = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"
SKILL_SLOTS = REPO_ROOT / "game" / "Data" / "SkillSlots.csv"

SKULL_SPLITTER = ("ChargeTime=0.5; Radius=2.5; Angle=60; MaxTargets=1; OnDeath=Gore; OnDeathAilment=Bleed; "
                  "OnDeathAilmentMagnitude=15; OnDeathRange=5")
VANISHING_TRAP = ("Mode=Blink; Range=12; LeavesTrapAtDeparture=1; DepartureTrapNeedsEnemyWithin=1.5; TrapBlastRadius=1; "
                  "TriggerRadius=1.5; ArmingSeconds=0; TrapLifeSeconds=4; TrapStrikesEach=1; TrapAilment=Bleed")
THOUSAND_CUTS = ("Duration=5; Grants=evasion:increased:30; LeavesTrapsInARing=5; RingRadius=3; TrapBlastRadius=3; "
                 "ArmingSeconds=0.5; TrapAilment=Bleed; TrapAilmentMagnitude=2; TrapMagnitudeWhileBuffRuns=1; "
                 "TrapsGoOffAtEnd=1")
BLADESTORM = ("Radius=3; Angle=360; Duration=3; Interval=0.5; Ailment=Bleed; ArmourRemoved=20; ArmourRemovedDuration=6; "
              "ArmourRemovedCap=5")

#: THE COORDINATING SESSION'S CONFIRMED SENTENCE OF 2026-11-29, verbatim.
BLADESTORM_SENTENCE = ("Spin in a ferocious whirlwind of steel, striking every enemy within 3 meters 7 times in 3 "
                       "seconds, and more often with a higher attack speed, for 195% weapon damage a strike. Each strike"
                       " applies bleed and removes 20% of the target's armor for 6 seconds, up to 100%. You can use only"
                       " movement skills and auras until it ends.")

#: (row name, skill name, shape, cell, the constant in the Unreal tests, (weapon, slot), figures the sentence states)
ROWS = (
    ("War_Axe_Ultimate", "Skull Splitter", "Strike", SKULL_SPLITTER, "SkullSplitterCell", ("Axe", "Ultimate"),
     ("0.5 seconds", "500% weapon damage", "single target", "If the blow kills the target",
      "bleed at 15 times its normal damage", "within 5 meters")),
    ("War_Dagger_Movement", "Vanishing Trap", "Movement", VANISHING_TRAP, "VanishingTrapCell", ("Dagger", "Movement"),
     ("Instantly teleport", "12 meters", "through or past an enemy", "departure point", "any enemy that walks over it",
      "4 seconds", "applies bleed")),
    ("War_Dagger_Ultimate", "Death by a Thousand Cuts", "SelfBuff", THOUSAND_CUTS, "DeathByAThousandCutsCell",
     ("Dagger", "Ultimate"),
     ("5 proximity mines in a ring", "5 seconds", "30% increased evasion chance", "during the frenzy",
      "bleed at double its normal damage", "When the frenzy ends, any remaining mines detonate simultaneously")),
    ("War_Sword_Ultimate", "Bladestorm", "Strike", BLADESTORM, "BladestormCell", ("Sword", "Ultimate"),
     (BLADESTORM_SENTENCE,)),
)

#: The keys this slice added, and the shapes allowed to state each.
NEW_KEYS = {
    "OnDeathAilment": {"Strike"},
    "OnDeathAilmentMagnitude": {"Strike"},
    "DepartureTrapNeedsEnemyWithin": {"Movement"},
    "TrapLifeSeconds": {"Movement"},
    "TrapStrikesEach": {"Movement"},
    "TrapAilment": {"Movement", "SelfBuff"},
    "TrapAilmentMagnitude": {"Movement", "SelfBuff"},
    "LeavesTrapsInARing": {"SelfBuff"},
    "RingRadius": {"SelfBuff"},
    "TrapMagnitudeWhileBuffRuns": {"SelfBuff"},
    "TrapsGoOffAtEnd": {"SelfBuff"},
}

#: Existing keys this slice let another shape state: W8's two figures on a left trap, and the blast on a ring.
WIDENED_KEYS = {
    "TriggerRadius": {"Strike", "Projectile", "Movement", "SelfBuff"},
    "ArmingSeconds": {"Strike", "Projectile", "Movement", "SelfBuff"},
    "TrapBlastRadius": {"Movement", "Projectile", "SelfBuff"},
}

DEPART = "Mode=Blink; Range=12; LeavesTrapAtDeparture=1; TrapBlastRadius=1"
RING = "Duration=5; LeavesTrapsInARing=5; RingRadius=3; TrapBlastRadius=3"
GORE = "Radius=1; Angle=60"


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


def test_the_four_cells_are_accepted_and_say_what_the_sentences_say():
    split = parse(SKULL_SPLITTER, "Strike")
    assert (split["ChargeTime"], split["MaxTargets"], split["OnDeath"], split["OnDeathAilment"],
            split["OnDeathAilmentMagnitude"], split["OnDeathRange"]) == ("0.5", "1", "Gore", "Bleed", "15", "5")
    assert "Ailment" not in split, "the blow lays no bleed of its own: it could never land on what it killed"
    assert "MinDamagePercent" not in split, "a forced wind-up: no floor, so it cannot be let go early"
    vanish = parse(VANISHING_TRAP, "Movement")
    assert (vanish["Mode"], vanish["Range"], vanish["DepartureTrapNeedsEnemyWithin"], vanish["TrapBlastRadius"],
            vanish["TriggerRadius"], vanish["ArmingSeconds"], vanish["TrapLifeSeconds"], vanish["TrapStrikesEach"],
            vanish["TrapAilment"]) == ("Blink", "12", "1.5", "1", "1.5", "0", "4", "1", "Bleed")
    assert "Radius" not in vanish, "Instantly teleport: the blink itself strikes nobody"
    cuts = parse(THOUSAND_CUTS, "SelfBuff")
    assert (cuts["Duration"], cuts["LeavesTrapsInARing"], cuts["RingRadius"], cuts["TrapBlastRadius"],
            cuts["ArmingSeconds"], cuts["TrapAilment"], cuts["TrapAilmentMagnitude"],
            cuts["TrapMagnitudeWhileBuffRuns"], cuts["TrapsGoOffAtEnd"]) == ("5", "5", "3", "3", "0.5", "Bleed", "2",
                                                                              "1", "1")
    assert gen.grant_entries(cuts["Grants"], WHERE) == [("evasion", "increased", 30.0, None)]
    storm = parse(BLADESTORM, "Strike")
    assert (storm["ArmourRemoved"], storm["ArmourRemovedDuration"], storm["ArmourRemovedCap"]) == ("20", "6", "5")
    # "UP TO 100%": five stacks of 20.
    assert float(storm["ArmourRemoved"]) * int(storm["ArmourRemovedCap"]) == 100.0


@pytest.mark.parametrize(("text", "shape", "says"), [
    # Every new key's bad value.
    (f"{GORE}; OnDeath=Gore; OnDeathAilment=Fire; OnDeathRange=5", "Strike", "OnDeathAilment='Fire' is not one of"),
    (f"{GORE}; OnDeath=Gore; OnDeathAilment=Bleed, Poison; OnDeathRange=5", "Strike", "names more than one"),
    (f"{GORE}; OnDeath=Gore; OnDeathAilment=Bleed; OnDeathAilmentMagnitude=0; OnDeathRange=5", "Strike",
     "OnDeathAilmentMagnitude=0 must be above nought"),
    (f"{GORE}; OnDeath=Gored; OnDeathAilment=Bleed; OnDeathRange=5", "Strike", "OnDeath='Gored' is not one of"),
    (f"{DEPART}; DepartureTrapNeedsEnemyWithin=0", "Movement", "DepartureTrapNeedsEnemyWithin=0 must be above nought"),
    (f"{DEPART}; TrapLifeSeconds=0", "Movement", "TrapLifeSeconds=0 must be above nought"),
    (f"{DEPART}; TrapLifeSeconds=4; TrapStrikesEach=2", "Movement", "TrapStrikesEach=2 must be 1"),
    (f"{DEPART}; TrapAilment=Burn", "Movement", "TrapAilment='Burn' is not one of"),
    (f"{DEPART}; TrapAilment=Bleed; TrapAilmentMagnitude=-1", "Movement", "TrapAilmentMagnitude=-1 must be above nought"),
    (f"{DEPART}; TriggerRadius=0", "Movement", "TriggerRadius=0 must be above nought"),
    (f"{DEPART}; ArmingSeconds=-1", "Movement", "ArmingSeconds=-1 must not be below nought"),
    ("Duration=5; LeavesTrapsInARing=1; RingRadius=3; TrapBlastRadius=3", "SelfBuff",
     "LeavesTrapsInARing=1 must be a whole number of 2 or more"),
    ("Duration=5; LeavesTrapsInARing=2.5; RingRadius=3; TrapBlastRadius=3", "SelfBuff",
     "LeavesTrapsInARing=2.5 must be a whole number of 2 or more"),
    ("Duration=5; LeavesTrapsInARing=5; RingRadius=0; TrapBlastRadius=3", "SelfBuff", "RingRadius=0 must be above nought"),
    (f"{RING}; TrapMagnitudeWhileBuffRuns=0", "SelfBuff", "TrapMagnitudeWhileBuffRuns=0 must be 1"),
    (f"{RING}; TrapsGoOffAtEnd=2", "SelfBuff", "TrapsGoOffAtEnd=2 must be 1"),
    # Every new key without its partner.
    (f"{GORE}; OnDeath=Gore; OnDeathRange=5", "Strike", "OnDeath=Gore needs an OnDeathAilment"),
    (f"{GORE}; OnDeath=Gore; OnDeathAilment=Bleed", "Strike", "OnDeath=Gore needs an OnDeathAilment"),
    (f"{GORE}; OnDeathAilment=Bleed", "Strike", "OnDeathAilment needs OnDeath=Gore"),
    (f"{GORE}; OnDeath=Burst; BurstPercentOfMaximumHealth=10; OnDeathRange=4; Ailment=Bleed; OnDeathAilment=Bleed",
     "Strike", "OnDeathAilment needs OnDeath=Gore"),
    (f"{GORE}; OnDeathAilmentMagnitude=15", "Strike", "OnDeathAilmentMagnitude needs an OnDeathAilment"),
    ("Mode=Blink; Range=12; Radius=1; DepartureTrapNeedsEnemyWithin=1.5", "Movement",
     "DepartureTrapNeedsEnemyWithin needs LeavesTrapAtDeparture=1"),
    ("Mode=Leap; Range=10; Radius=1; TrapLifeSeconds=4", "Movement", "states TrapLifeSeconds and leaves no trap"),
    ("Mode=Leap; Range=10; Radius=1; TrapAilment=Bleed", "Movement", "states TrapAilment and leaves no trap"),
    ("Mode=Leap; Range=10; Radius=1; TrapLifeSeconds=4; TrapStrikesEach=1", "Movement",
     "states TrapLifeSeconds, TrapStrikesEach and leaves no trap"),
    (f"{DEPART}; TrapStrikesEach=1", "Movement", "TrapStrikesEach needs a TrapLifeSeconds"),
    (f"{DEPART}; TrapAilmentMagnitude=2", "Movement", "TrapAilmentMagnitude needs a TrapAilment"),
    ("Duration=5; LeavesTrapsInARing=5; TrapBlastRadius=3", "SelfBuff", "LeavesTrapsInARing needs a RingRadius"),
    ("LeavesTrapsInARing=5; RingRadius=3; TrapBlastRadius=3", "SelfBuff", "LeavesTrapsInARing needs a Duration"),
    ("Duration=5; RingRadius=3", "SelfBuff", "RingRadius needs LeavesTrapsInARing"),
    ("Duration=5; LeavesTrapsInARing=5; RingRadius=3", "SelfBuff", "no TrapBlastRadius"),
    ("Duration=5; TrapBlastRadius=3", "SelfBuff", "leaves no trap"),
    ("Duration=5; TrapsGoOffAtEnd=1", "SelfBuff", "states TrapsGoOffAtEnd and no LeavesTrapsInARing"),
    ("Duration=5; TrapMagnitudeWhileBuffRuns=1", "SelfBuff", "states TrapMagnitudeWhileBuffRuns and no LeavesTrapsInARing"),
    (f"{RING}; TrapMagnitudeWhileBuffRuns=1", "SelfBuff", "TrapMagnitudeWhileBuffRuns needs a TrapAilmentMagnitude"),
    ("Duration=5; TriggerRadius=2", "SelfBuff", "not PlacesTrap=1 or a trap the row leaves"),
])
def test_a_bad_value_or_a_missing_partner_of_a_new_key_is_refused_with_the_reason(text, shape, says):
    assert says in refused(text, shape)


def test_the_controls_of_the_refusals_are_accepted():
    """Each key at its own edge with what it needs, and the old rows' shapes unchanged by the widened ones."""
    assert parse(f"{GORE}; OnDeath=Gore; OnDeathAilment=Poison; OnDeathRange=0.5", "Strike")["OnDeathAilment"] == "Poison"
    assert parse(f"{GORE}; OnDeath=Gore; OnDeathAilment=Bleed; OnDeathAilmentMagnitude=0.5; OnDeathRange=1",
                 "Strike")["OnDeathAilmentMagnitude"] == "0.5"
    assert parse(f"{DEPART}; DepartureTrapNeedsEnemyWithin=0.1", "Movement")["DepartureTrapNeedsEnemyWithin"] == "0.1"
    assert parse(f"{DEPART}; TrapLifeSeconds=0.5", "Movement")["TrapLifeSeconds"] == "0.5"
    assert parse(f"{DEPART}; TrapAilment=Bleed; TrapAilmentMagnitude=0.5", "Movement")["TrapAilmentMagnitude"] == "0.5"
    assert parse(f"{DEPART}; TriggerRadius=1.5; ArmingSeconds=0", "Movement")["ArmingSeconds"] == "0"
    assert parse("Duration=1; LeavesTrapsInARing=2; RingRadius=0.5; TrapBlastRadius=1",
                 "SelfBuff")["LeavesTrapsInARing"] == "2"
    assert parse(f"{RING}; TrapsGoOffAtEnd=1", "SelfBuff")["TrapsGoOffAtEnd"] == "1"
    assert parse(f"{RING}; TrapAilment=Bleed; TrapAilmentMagnitude=2; TrapMagnitudeWhileBuffRuns=1",
                 "SelfBuff")["TrapMagnitudeWhileBuffRuns"] == "1"
    # A RING'S TRAP MAY STATE W8'S TWO FIGURES, as a W8 trap may.
    assert parse(f"{RING}; TriggerRadius=2; ArmingSeconds=0.5", "SelfBuff")["TriggerRadius"] == "2"
    # OnDeath=Burst KEEPS ITS OWN RULES: no OnDeathAilment, the wound's own Ailment.
    assert parse(f"{GORE}; OnDeath=Burst; BurstPercentOfMaximumHealth=10; OnDeathRange=4; Ailment=Bleed",
                 "Strike")["OnDeath"] == "Burst"


@pytest.mark.parametrize("key", sorted(NEW_KEYS))
@pytest.mark.parametrize("shape", sorted(gen.SHAPE_PARAMS))
def test_each_new_key_is_its_own_shapes_alone(key, shape):
    """Where a key is not listed it is refused by name, before any check of what it says."""
    if shape in NEW_KEYS[key]:
        assert key in gen.SHAPE_PARAMS[shape]
    else:
        assert f"has no parameter '{key}'" in refused(f"Radius=3; {key}=1", shape)


@pytest.mark.parametrize("key", sorted(WIDENED_KEYS))
def test_the_widened_keys_are_on_exactly_their_shapes(key):
    assert {shape for shape, params in gen.SHAPE_PARAMS.items() if key in params} == WIDENED_KEYS[key]


def test_the_simulation_mirror_holds_each_key_on_the_same_shapes():
    for key, shapes in {**NEW_KEYS, **WIDENED_KEYS}.items():
        holding = {shape for shape, params in enemy_abilities.SHAPE_PARAMS.items() if key in params}
        assert holding == shapes, key


def test_the_closed_sets_name_gore_and_the_two_ailment_keys():
    assert "Gore" in gen.ON_DEATHS
    for key in ("OnDeathAilment", "TrapAilment"):
        assert gen.TEXT_PARAM_VALUES[key] == gen.SKILL_ROW_AILMENTS, key
        assert key in gen.SINGLE_VALUED_TEXT_PARAMS, key
    assert gen.LEFT_TRAP_KEYS == gen.LEFT_TRAP_SWITCHES | {"LeavesTrapsInARing"}


def test_a_blink_that_needs_an_enemy_on_its_path_needs_no_radius_and_a_plain_blink_still_does():
    vanish = parse(VANISHING_TRAP, "Movement")
    assert gen.shape_searches_with_the_radius("Movement", vanish) is False
    assert gen.shape_searches_with_the_radius("Movement", parse("Mode=Blink; Range=12", "Movement")) is True
    assert gen.shape_searches_with_the_radius("Movement", parse(
        "Mode=Leap; Range=12; LeavesTrapAtDeparture=1; TrapBlastRadius=1; DepartureTrapNeedsEnemyWithin=1.5",
        "Movement")) is True, "only a blink is exempted: a leap strikes where it lands"


def test_the_cpp_reader_reads_each_key_in_the_second_half_and_refuses_what_the_generator_refuses():
    source = PARSER.read_text(encoding="utf-8")
    second_half = source.index("if (!bKeyStillUnread)")
    for key in NEW_KEYS:
        assert f'Key.Equals(TEXT("{key}")' in source, f"{PARSER.name} does not read {key}"
        assert source.index(f'Key.Equals(TEXT("{key}")') > second_half, key
    text_keys = source[source.index("static const TCHAR* const TextKeys[]"):]
    text_keys = text_keys[:text_keys.index("};")]
    for key in ("OnDeathAilment", "TrapAilment"):
        assert f'TEXT("{key}")' in text_keys, f"{key} must be read as a name, not a number"
    for refusal in ("OnDeathAilment=%s names no ailment", "OnDeathAilmentMagnitude=%s must be above nought",
                    "DepartureTrapNeedsEnemyWithin=%s must be above nought", "TrapLifeSeconds=%s must be above nought",
                    "TrapStrikesEach=%s must be 1", "TrapAilment=%s names no ailment",
                    "TrapAilmentMagnitude=%s must be above nought",
                    "LeavesTrapsInARing=%s must be a whole number of 2 or more", "RingRadius=%s must be above nought",
                    "TrapMagnitudeWhileBuffRuns=%s must be 1", "TrapsGoOffAtEnd=%s must be 1",
                    "OnDeath=Gore needs an OnDeathAilment and an OnDeathRange above nought",
                    "OnDeathAilment needs OnDeath=Gore", "OnDeathAilmentMagnitude needs an OnDeathAilment",
                    "DepartureTrapNeedsEnemyWithin needs LeavesTrapAtDeparture=1",
                    "TrapLifeSeconds, TrapStrikesEach and TrapAilment need a trap the row leaves",
                    "TrapStrikesEach needs a TrapLifeSeconds above nought",
                    "TrapAilmentMagnitude needs a TrapAilment", "LeavesTrapsInARing needs a RingRadius above nought",
                    "RingRadius needs LeavesTrapsInARing", "LeavesTrapsInARing is a self buff's",
                    "TrapMagnitudeWhileBuffRuns and TrapsGoOffAtEnd need LeavesTrapsInARing",
                    "TrapMagnitudeWhileBuffRuns needs a TrapAilmentMagnitude"):
        assert refusal in source, f"{PARSER.name} no longer refuses with '{refusal}'"


def test_the_gore_hangs_on_the_killing_blow_inside_mark_dead_and_passes_over_a_tick():
    """P9: called in `MarkDead` beside the kill's Fervour, before any later hook; a tick is no killing blow for it."""
    mark_dead = function_body(EFFECTS.read_text(encoding="utf-8"), "bool UCataclysmSkillEffects::MarkDead(AActor* Actor)")
    fervour = mark_dead.index("UCataclysmKillFervour::PayForTheKillingBlow(Actor);")
    gore = mark_dead.index("UCataclysmWoundBurst::GoreFromDying(Actor);")
    assert fervour < gore < mark_dead.index("UCataclysmCurseSpread::SpreadFromDying(Actor);")
    body = function_body(WOUND_BURST.read_text(encoding="utf-8"), "int32 UCataclysmWoundBurst::GoreFromDying(")
    gate = body[body.index("const FCataclysmLastBlow& Blow = Theirs->GetLastBlow();"):]
    gate = gate[:gate.index("return 0;")]
    for clause in ("!Blow.IsOnRecord()", "Blow.KillingBlowDamage <= 0.0f", "Blow.bDamageOverTime",
                   "Blow.bAreaSkillShareOnAnAlly"):
        assert clause in gate, clause
    assert "Caught.Remove(Dying);" in body, "the dying creature is excluded by name"
    assert body.index("Caught.Remove(Dying);") < body.index("UCataclysmAilments::Apply(Caster, Near, *Kind, Magnitude, Skill)")


def test_a_left_trap_carries_its_own_life_striking_and_ailment():
    """P16 and P17 copied by `RowForALeftTrap`, which copies nothing else; a trap striking each enemy takes one target.

    The copying is in `LeftTrapRowFrom` since 2026-12-04, which `RowForALeftTrap` calls on its own row and a save's load
    calls on the row it reads from the table, so the two cannot differ.
    """
    source = TEMPLATE.read_text(encoding="utf-8")
    caller = function_body(source, "FCataclysmWeaponSkill UCataclysmSkillTemplate::RowForALeftTrap() const")
    assert "return LeftTrapRowFrom(RowForItsTrap());" in caller, "the skill's left trap is made by the shared function"
    body = function_body(source, "FCataclysmWeaponSkill UCataclysmSkillTemplate::LeftTrapRowFrom(FCataclysmWeaponSkill Row)")
    for line in ("Blast.TrapLifeSeconds = Source.TrapLifeSeconds;", "Blast.bTrapStrikesEach = Source.bTrapStrikesEach;",
                 "Blast.MaxTargets = 1;", "Blast.Ailment = Source.TrapAilment;"):
        assert line in body, line
    assert "LeavesTrapsInARing" not in body, "a left trap's blast must not leave a ring of its own"


def test_the_departure_trap_asks_the_path_it_covered_before_the_arrivals_blow():
    """P15: the line from where the move set out to where it ARRIVED, asked before `EnemiesHit` and the blow."""
    source = TEMPLATES.read_text(encoding="utf-8")
    asked = source.index("UCataclysmTargeting::FindEnemiesInLine(GetWorld(), Self, Start, ArrivedAt,")
    left = source.index("DepartureTrapLeft = LeaveTrapAt(Start);")
    assert asked < left < source.index("EnemiesHit = Targets.Num();", left)
    assert "if (Params.bLeavesTrapAtDeparture && bPassedAnEnemy)" in source


def test_a_trap_that_strikes_each_enemy_is_not_used_up_by_an_enemy_and_its_step_tries_every_one():
    source = MINION.read_text(encoding="utf-8")
    trigger = function_body(source, "bool ACataclysmMinion::TriggerSkillTrap(AActor* TriggeringEnemy, bool")
    kept = trigger.index("if (Enemy && SkillTrapStrikesEachEnemyOnce() && !IsActorBeingDestroyed())")
    assert kept < trigger.index("Destroy();"), "it must return before the trap is used up"
    step = function_body(source, "bool ACataclysmMinion::StepSkillTrap()")
    assert "!SkillTrapHasStruck(One) && TriggerSkillTrap(One)" in step
    place = function_body(source, "ACataclysmMinion* ACataclysmMinion::PlaceRowTrap(")
    assert "Row.Params.TrapLifeSeconds" in place
    assert "if (SkillTrapsDoNotExpireFor(Player) && !bRowStatesItsLife)" in place


def test_the_ring_is_laid_at_the_cast_and_ended_after_the_grants_are_lifted():
    source = TEMPLATES.read_text(encoding="utf-8")
    activate = function_body(source, "void UCataclysmSelfBuffSkill::ActivateAbility(")
    assert activate.index("LayGrants();") < activate.index("LeaveTrapsInARing();")
    end = function_body(source, "void UCataclysmSelfBuffSkill::EndAbility(")
    assert end.index("LiftGrants();") < end.index("EndTheRing();")
    ring_end = function_body(source, "void UCataclysmSelfBuffSkill::EndTheRing()")
    # THE MAGNITUDE IS SET BACK BEFORE ANY TRAP GOES OFF (P19 before P20), now or on the next tick under a locked list.
    reset = ring_end.index("Trap->SkillTrapOwnRow.Params.AilmentMagnitude = 1.0f;")
    assert reset < ring_end.index("SetOffTheRing(Ring, Named, Together);") < ring_end.index("SetOffTheRing(Ring, SkillName, Together);")
    assert ring_end.index("if (Own && Own->AbilityListIsLocked())") < ring_end.index("SetOffTheRing(Ring, SkillName, Together);")
    set_off = function_body(source, "int32 UCataclysmSelfBuffSkill::SetOffTheRing(")
    assert "Trap->GoOffWhereItStands()" in set_off


def test_the_generated_rows_and_the_unreal_tests_state_the_four_cells():
    rows = generated_rows()
    source = UNREAL_TESTS.read_text(encoding="utf-8")
    for row_name, skill, shape, cell, constant, _place, figures in ROWS:
        row = rows[row_name]
        assert (row["SkillName"], row["Shape"], row["ShapeParams"]) == (skill, shape, cell), row_name
        for figure in figures:
            assert figure in row["SkillDescription"], (row_name, figure)
        assert "Element.War" in row["Tags"], row_name
        stated = re.search(rf'{constant}\s*=\s*TEXT\(((?:\s*"[^"]*")+)\s*\)', source)
        assert stated, f"{constant} was not found in {UNREAL_TESTS.name}"
        joined = "".join(re.findall(r'"([^"]*)"', stated.group(1)))
        assert joined == cell, f"{constant} holds {joined!r}; the table holds {cell!r}"
    assert rows["War_Sword_Ultimate"]["SkillDescription"] == BLADESTORM_SENTENCE
    for row_name in ("War_Dagger_Movement", "War_Dagger_Ultimate"):
        assert "Type.Trap" in rows[row_name]["Tags"], row_name


def test_skull_splitter_keeps_its_500_and_the_five_mines_come_to_the_ultimate_slots_figure():
    rows = generated_rows()
    assert float(rows["War_Axe_Ultimate"]["DamagePercent"]) == 500.0
    with SKILL_SLOTS.open(encoding="utf-8-sig", newline="") as handle:
        slots = {row["Slot"]: row for row in csv.DictReader(handle)}
    ultimate = float(slots["Ultimate"]["DamagePercent"])
    mine = float(rows["War_Dagger_Ultimate"]["DamagePercent"])
    assert mine == 80.0
    assert mine * int(parse(THOUSAND_CUTS, "SelfBuff")["LeavesTrapsInARing"]) == ultimate


def test_the_reapply_script_writes_the_four_rows_and_bladestorms_sentence_verbatim():
    by_place = {(row.weapon, row.slot): row for row in war.ROWS}
    for piece in ("P9", "P15", "P16", "P17", "P18", "P19", "P20"):
        assert piece in war.BUILT and piece in war.KNOWN_PIECES, piece
    # P21, WORLDBREAKER'S HOLD, WAS ASSERTED UNBUILT HERE UNTIL SLICE WS4d BUILT IT (`test_war_skills_ws4d.py`).
    assert "P21" in war.KNOWN_PIECES and "P21" in war.BUILT
    for _row_name, _skill, shape, cell, _constant, place, _figures in ROWS:
        row = by_place[place]
        assert (row.shape, row.params) == (shape, cell), place
        assert row.works, place
    storm = by_place[("Sword", "Ultimate")]
    # THE SENTENCE AS IT STOOD UNTIL 2026-12-22, when the script of that day gave it its figures.
    [until] = [skill.sentence[0] for skill in many_hits.SKILLS if skill.name == "Bladestorm"]
    assert storm.reword is not None and until.endswith(storm.reword[1])
    assert until.startswith("Channel to spin in a ferocious whirlwind of steel")
    assert by_place[("Dagger", "Ultimate")].damage == (None, 80.0)
    for place in (("Axe", "Ultimate"), ("Dagger", "Movement"), ("Dagger", "Ultimate")):
        assert by_place[place].reword is None and by_place[place].tags is None, place
