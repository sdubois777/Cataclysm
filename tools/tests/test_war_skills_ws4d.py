"""The War weapon skills' slice WS4d, on the generator's side. Issue #2972.

The WS4 plan (`.claude/windows/ws4_plan.md`), accepted by the coordinating session on 2026-11-29 under the owner's two
rulings of 2026-11-28: "Build all as written" (Worldbreaker, with the coordinating session's ruled reading) and "Accept,
minions=allies" (Shield Wall as written; Smoke Bomb and Whirlwind of Steel, their sentences confirmed verbatim). Its
pieces:

- P21, `HoldsDuringDelay=1` beside `CastDelay` on a Projectile: the caster cannot walk while the use waits out its
  delay (`UCataclysmProjectileSkill::IsHoldingACast`, asked by `PawnCannotWalk`), and a death breaks the hold and
  resolves nothing (Worldbreaker).
- P14, no new key: a self buff stating the Ground riders lays its ground at its caster's feet at the cast and its
  `Effect` through that ground, never on its caster (Smoke Bomb).
- P13, `WallSheltersPercent=<percent>` beside `Terrain=Wall` on a self buff: the buff raises its wall across its aim at
  the cast, and the caster and its allies behind it take that much less from a blow struck from in front (Shield Wall).

Whirlwind of Steel needs no piece. EACH NEW KEY IS SHOWN BOTH WAYS, accepted and refused. The Unreal tests read the four
cells from `CataclysmWarSkillsTests.cpp`, compared here with the generated table's.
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

WHERE = "Weapon Skills row (War WS4d)"
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
ABILITIES = SOURCE / "AbilitySystem"
PARSER = ABILITIES / "CataclysmSkillShape.cpp"
TEMPLATES = ABILITIES / "CataclysmSkillTemplates.cpp"
EFFECTS = ABILITIES / "CataclysmSkillEffects.cpp"
TERRAIN = ABILITIES / "CataclysmTerrain.cpp"
DAMAGE = ABILITIES / "CataclysmDamageCalculation.cpp"
VITALS = ABILITIES / "CataclysmVitalAttributeSet.cpp"
CONTROLLER = SOURCE / "Player" / "CataclysmPlayerController.cpp"
UNREAL_TESTS = SOURCE / "Tests" / "CataclysmWarSkillsTests.cpp"
WEAPON_SKILLS = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"

WORLDBREAKER = ("Range=8; Radius=8; Speed=0; CastDelay=1.5; HoldsDuringDelay=1; ForcedMovement=Knockdown; "
                "ForcedMovementDuration=3; ArmourRemoved=100; ArmourRemovedDuration=6; GroundRadius=2; GroundDuration=10; "
                "GroundPercent=10")
SMOKE_BOMB = ("Duration=3; GroundRadius=5; GroundDuration=3; GroundPercent=33.3; Effect=Cripple; EffectMagnitude=40; "
              "EffectDuration=3; Grants=evasion:flat:20")
SHIELD_WALL = "Duration=8; Terrain=Wall; TerrainSize=4; TerrainDuration=8; WallSheltersPercent=50"
WHIRLWIND = ("Radius=7; Angle=360; Duration=4; Interval=0.5; Ailment=Bleed; Effect=Cripple; EffectMagnitude=30; "
             "EffectDuration=1")

#: THE COORDINATING SESSION'S CONFIRMED SENTENCES OF 2026-11-29, verbatim.
SMOKE_BOMB_SENTENCE = ("Hurl a smoke bomb at your feet, creating a cloud that Cripples enemies in it by 40% for 3 seconds, "
                       "and you gain +20% evasion chance while the cloud lasts.")
WHIRLWIND_SENTENCE = ("Spin your whip in a frenzy, lashing every enemy within 7 meters of you 9 times in 4 seconds, and"
                      " more often with a higher attack speed, for 200% weapon damage a lash. Each lash applies bleed "
                      "and Cripples by 30% for 1 second. You can use only movement skills and auras until it ends.")
#: AND THE TWO SENTENCES "BUILD ALL AS WRITTEN" AND THE OWNER'S RULING LEAVE UNCHANGED. Worldbreaker's and
#: the Whirlwind's have stated their figures since 2026-12-22 (`tools/apply_many_hit_ultimates_2026_12_22.py`).
WORLDBREAKER_SENTENCE = ("Channel for 1.5 seconds then bring your hammer down with world-ending force at a target location"
                         " up to 8 meters away. The impact deals 675% weapon damage in an 8 meter radius, instantly "
                         "shattering the armor of all enemies hit, knocking them down for 3 seconds, and creating a "
                         "persistent fissure that deals damage per second for 10 seconds.")
SHIELD_WALL_SENTENCE = ("Plant your shield firmly in the ground, creating a physical barrier that blocks projectiles and "
                        "reduces incoming damage from the front by 50% for all allies behind it. The shield wall lasts 8 "
                        "seconds.")

#: (row name, skill name, shape, cell, the constant in the Unreal tests, (weapon, slot), the sentence, reworded?)
ROWS = (
    ("War_Warhammer_Ultimate", "Worldbreaker", "Projectile", WORLDBREAKER, "WorldbreakerCell", ("Warhammer", "Ultimate"),
     WORLDBREAKER_SENTENCE, False),
    ("War_Dagger_Support", "Smoke Bomb", "SelfBuff", SMOKE_BOMB, "SmokeBombCell", ("Dagger", "Support"),
     SMOKE_BOMB_SENTENCE, True),
    ("War_Shield_Special", "Shield Wall", "SelfBuff", SHIELD_WALL, "ShieldWallCell", ("Shield", "Special"),
     SHIELD_WALL_SENTENCE, False),
    ("War_Whip_Ultimate", "Whirlwind of Steel", "Strike", WHIRLWIND, "WhirlwindOfSteelCell", ("Whip", "Ultimate"),
     WHIRLWIND_SENTENCE, True),
)

#: The keys this slice added, and the shapes allowed to state each.
NEW_KEYS = {
    "HoldsDuringDelay": {"Projectile"},
    "WallSheltersPercent": {"SelfBuff"},
}

DELAYED = "Range=8; Radius=8; Speed=0; CastDelay=1.5"
WALL = "Duration=8; Terrain=Wall; TerrainSize=4; TerrainDuration=8"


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


def read(path: pathlib.Path) -> str:
    return path.read_text(encoding="utf-8").replace("\r\n", "\n")


def test_the_four_cells_are_accepted_and_say_what_the_sentences_say():
    breaker = parse(WORLDBREAKER, "Projectile")
    assert (breaker["Range"], breaker["Radius"], breaker["Speed"], breaker["CastDelay"], breaker["HoldsDuringDelay"]) == (
        "8", "8", "0", "1.5", "1"), "a point up to 8 m away, an 8 m blast at once, after a held 1.5 s"
    assert (breaker["ForcedMovement"], breaker["ForcedMovementDuration"]) == ("Knockdown", "3")
    assert (breaker["ArmourRemoved"], breaker["ArmourRemovedDuration"]) == ("100", "6"), "the armour shattered, all of it"
    assert (breaker["GroundRadius"], breaker["GroundDuration"]) == ("2", "10")
    # THE ISSUE #361 RULE: standing in the fissure its whole life costs one hit.
    assert float(breaker["GroundPercent"]) * float(breaker["GroundDuration"]) == 100.0
    smoke = parse(SMOKE_BOMB, "SelfBuff")
    assert (smoke["GroundRadius"], smoke["GroundDuration"], smoke["Effect"], smoke["EffectMagnitude"],
            smoke["EffectDuration"]) == ("5", "3", "Cripple", "40", "3")
    assert smoke["Duration"] == smoke["GroundDuration"], "the evasion lasts while the cloud lasts"
    assert abs(float(smoke["GroundPercent"]) * float(smoke["GroundDuration"]) - 100.0) <= 0.5
    assert gen.grant_entries(smoke["Grants"], WHERE) == [("evasion", "flat", 20.0, None)], "+20% evasion, flat points"
    wall = parse(SHIELD_WALL, "SelfBuff")
    assert (wall["Terrain"], wall["TerrainSize"], wall["TerrainDuration"], wall["WallSheltersPercent"]) == (
        "Wall", "4", "8", "50")
    assert wall["Duration"] == wall["TerrainDuration"], "the shield wall lasts 8 seconds"
    whirl = parse(WHIRLWIND, "Strike")
    assert (whirl["Radius"], whirl["Angle"], whirl["Duration"], whirl["Interval"], whirl["Ailment"], whirl["Effect"],
            whirl["EffectMagnitude"]) == ("7", "360", "4", "0.5", "Bleed", "Cripple", "30")


@pytest.mark.parametrize(("text", "shape", "says"), [
    # Every new key's bad value.
    (f"{DELAYED}; HoldsDuringDelay=0", "Projectile", "HoldsDuringDelay=0 must be 1"),
    (f"{DELAYED}; HoldsDuringDelay=2", "Projectile", "HoldsDuringDelay=2 must be 1"),
    (f"{WALL}; WallSheltersPercent=0", "SelfBuff", "WallSheltersPercent=0 must be above nought and below 100"),
    (f"{WALL}; WallSheltersPercent=100", "SelfBuff", "WallSheltersPercent=100 must be above nought and below 100"),
    (f"{WALL}; WallSheltersPercent=-5", "SelfBuff", "WallSheltersPercent=-5 must be above nought and below 100"),
    # Every new key without its partner.
    ("Range=8; Radius=8; Speed=0; HoldsDuringDelay=1", "Projectile", "HoldsDuringDelay needs a CastDelay above nought"),
    ("Duration=8; WallSheltersPercent=50", "SelfBuff", "WallSheltersPercent needs Terrain=Wall"),
    ("Duration=8; Terrain=Pit; TerrainSize=4; TerrainDuration=8; WallSheltersPercent=50", "SelfBuff",
     "WallSheltersPercent needs Terrain=Wall"),
    ("Duration=8; Terrain=Wall; TerrainDuration=8; WallSheltersPercent=50", "SelfBuff",
     "needs a TerrainSize and a TerrainDuration above nought"),
    ("Duration=8; Terrain=Wall; TerrainSize=4; WallSheltersPercent=50", "SelfBuff",
     "needs a TerrainSize and a TerrainDuration above nought"),
    ("Terrain=Wall; TerrainSize=4; TerrainDuration=8; WallSheltersPercent=50", "SelfBuff",
     "WallSheltersPercent needs a Duration above nought"),
])
def test_a_bad_value_or_a_missing_partner_of_a_new_key_is_refused_with_the_reason(text, shape, says):
    assert says in refused(text, shape)


def test_the_controls_of_the_refusals_are_accepted():
    """Each key at its own edge with what it needs, and the rows the slice widened unchanged without them."""
    assert parse("Range=8; Radius=8; Speed=0; CastDelay=0.1; HoldsDuringDelay=1", "Projectile")["HoldsDuringDelay"] == "1"
    assert parse(f"{WALL}; WallSheltersPercent=99.9", "SelfBuff")["WallSheltersPercent"] == "99.9"
    assert parse(f"{WALL}; WallSheltersPercent=0.1", "SelfBuff")["WallSheltersPercent"] == "0.1"
    # A DELAYED CAST STILL NEEDS NO HOLD (Artillery Barrage), AND A SELF BUFF'S TERRAIN NEEDS NO SHELTER (Groundbreaker).
    assert "HoldsDuringDelay" not in parse(DELAYED, "Projectile")
    assert "WallSheltersPercent" not in parse("Duration=10; Terrain=Fissure; TerrainSize=2; TerrainDuration=6",
                                              "SelfBuff")


@pytest.mark.parametrize("key", sorted(NEW_KEYS))
@pytest.mark.parametrize("shape", sorted(gen.SHAPE_PARAMS))
def test_each_new_key_is_its_own_shapes_alone(key, shape):
    """Where a key is not listed it is refused by name, before any check of what it says."""
    if shape in NEW_KEYS[key]:
        assert key in gen.SHAPE_PARAMS[shape]
    else:
        assert f"has no parameter '{key}'" in refused(f"Radius=3; {key}=1", shape)


def test_the_simulation_mirror_holds_each_key_on_the_same_shapes():
    for key, shapes in NEW_KEYS.items():
        holding = {shape for shape, params in enemy_abilities.SHAPE_PARAMS.items() if key in params}
        assert holding == shapes, key


def test_the_cpp_reader_reads_each_key_in_the_second_half_and_refuses_what_the_generator_refuses():
    source = read(PARSER)
    second_half = source.index("if (!bKeyStillUnread)")
    for key in NEW_KEYS:
        assert f'Key.Equals(TEXT("{key}")' in source, f"{PARSER.name} does not read {key}"
        assert source.index(f'Key.Equals(TEXT("{key}")') > second_half, key
    for refusal in ("HoldsDuringDelay=%s must be 1", "WallSheltersPercent=%s must be above nought and below 100",
                    "HoldsDuringDelay needs a CastDelay above nought",
                    "WallSheltersPercent needs Terrain=Wall, or there is no wall to shelter behind"):
        assert refusal in source, f"{PARSER.name} no longer refuses with '{refusal}'"


def test_the_hold_is_the_delay_of_a_row_that_says_so_and_the_walk_gate_and_a_death_ask_it():
    """P21: `HeldCastOn` finds a running projectile skill whose row holds AND whose delay runs; two callers ask it."""
    # SINCE 2026-12-14 (Worldbreaker's skill enchantment, WAR-HAM-U-3) `ChannelledCastOn` finds the cast and `HeldCastOn`
    # is that cast less one a row frees: a death asks the first, the walk gate the second.
    channelled = function_body(read(TEMPLATES), "UCataclysmProjectileSkill* UCataclysmProjectileSkill::ChannelledCastOn(")
    assert "Running->Params.bHoldsDuringDelay && Running->IsWaitingOutItsCastDelay()" in channelled
    held = function_body(read(TEMPLATES), "UCataclysmProjectileSkill* UCataclysmProjectileSkill::HeldCastOn(")
    assert "ChannelledCastOn(Who)" in held and "CastDelayHoldsItsCaster()" in held
    gate = function_body(read(CONTROLLER), "bool ACataclysmPlayerController::PawnCannotWalk() const")
    assert "UCataclysmProjectileSkill::IsHoldingACast(GetPawn())" in gate
    mark_dead = function_body(read(EFFECTS), "bool UCataclysmSkillEffects::MarkDead(AActor* Actor)")
    assert "UCataclysmProjectileSkill::ChannelledCastOn(Actor)" in mark_dead, "a death no longer loses a freed cast"
    swing = mark_dead.index('Held->BreakTheHold(TEXT("death"));')
    cast = mark_dead.index('Channelling->BreakTheHeldCast(TEXT("death"));')
    assert swing < cast < mark_dead.index("System->AddLooseGameplayTag(Dead);"), "before the dead tag, beside the swing"
    breaking = function_body(read(TEMPLATES), "void UCataclysmProjectileSkill::BreakTheHeldCast(")
    # ENDED AS A CANCELLED USE, which clears the delay's timer: nothing resolves.
    assert "GetCurrentActivationInfo(), true, true);" in breaking


def test_a_self_buff_stating_ground_lays_it_and_never_grants_its_effect_to_its_caster():
    """P14: the cloud is laid at the cast, before the effect grant, which a buff stating ground skips. Laid where
    the use is cast unless a row throws it (WAR-DAG-P-4, 2026-12-10), so `CloudAt` starts at the cast origin."""
    activate = function_body(read(TEMPLATES), "void UCataclysmSelfBuffSkill::ActivateAbility(")
    assert activate.index("FVector CloudAt = CastOrigin();") < activate.index("CloudThisCast =")
    laid = activate.index("CloudThisCast = Params.LeavesGround() ? LeaveGroundAt(CloudAt) : nullptr;")
    guard = activate.index("if (!Params.bEveryBlow && !Params.LeavesGround())")
    assert laid < guard < activate.index("UCataclysmSkillShapes::StatusTagFor(Params.Effect)")
    assert activate.index("LayGrants();") < laid
    assert activate.index("RaiseItsWall();") > activate.index("LayGrants();")


def test_the_wall_is_raised_across_the_aim_and_shelters_only_its_own_side_from_the_front():
    """P13: the wall's ends straddle the aim; the shelter is a less of its own at step 6a4, filled for blows alone."""
    raise_body = function_body(read(TEMPLATES), "void UCataclysmSelfBuffSkill::RaiseItsWall()")
    assert "const FVector Across(-Front.Y, Front.X, 0.0f);" in raise_body
    assert "LeaveTerrainAlong(Middle - Across * HalfLengthCm, Middle + Across * HalfLengthCm)" in raise_body
    assert "Wall->ShelterBehind(Front, Params.WallSheltersPercent, WallShelterDepthCm);" in raise_body
    shelters = function_body(read(TERRAIN), "bool ACataclysmTerrain::Shelters(")
    assert "Defender != Raiser && !UCataclysmTargeting::IsFriendlyTo(Defender, Raiser)" in shelters
    assert ("DefenderDepth >= 0.0f || DefenderDepth < -ShelterDepthCm || FMath::Abs(DefenderSide) > LengthCm * 0.5f"
            in shelters)
    assert "return FVector::DotProduct(ToAttacker, ShelterFront) > 0.0;" in shelters
    damage = read(DAMAGE)
    step = damage[damage.index("// 6a4. A WALL THAT SHELTERS"):]
    step = step[:step.index("// 6a2.")]
    assert "if (!Hit.bCannotBeMitigated && Sheltered > 0.0f)" in step
    assert damage.index("// 6a3.") < damage.index("// 6a4.") < damage.index("// 6a2."), "beside an ally's self buff's"
    vitals = read(VITALS)
    filled = vitals[vitals.index("Hit.ShelteredLessPercent = ACataclysmTerrain::ShelterLessPercentFor(") - 400:]
    assert "if (!Hit.bIsDamageOverTime)" in filled[:400], "a tick comes from no side and is never sheltered"


def test_the_generated_rows_and_the_unreal_tests_state_the_four_cells_and_the_sentences_verbatim():
    rows = generated_rows()
    source = read(UNREAL_TESTS)
    for row_name, skill, shape, cell, constant, _place, sentence, _reworded in ROWS:
        row = rows[row_name]
        assert (row["SkillName"], row["Shape"], row["ShapeParams"]) == (skill, shape, cell), row_name
        assert row["SkillDescription"] == sentence, row_name
        assert "Element.War" in row["Tags"], row_name
        stated = re.search(rf'{constant}\s*=\s*TEXT\(((?:\s*"[^"]*")+)\s*\)', source)
        assert stated, f"{constant} was not found in {UNREAL_TESTS.name}"
        joined = "".join(re.findall(r'"([^"]*)"', stated.group(1)))
        assert joined == cell, f"{constant} holds {joined!r}; the table holds {cell!r}"
    assert "Keyword.DoT.Bleed" in rows["War_Whip_Ultimate"]["Tags"], "Whirlwind of Steel's strikes lay bleed"


def test_every_war_row_now_has_its_shape():
    """THE LAST FOUR. With slice WS4d no War row is left for the "not designed yet" placeholder."""
    unshaped = sorted(name for name, row in generated_rows().items()
                      if row["DamageType"] == "War" and row["SkillName"].strip() and not row["Shape"].strip())
    assert unshaped == []


def test_the_reapply_script_writes_the_four_rows_and_the_two_sentences_verbatim():
    by_place = {(row.weapon, row.slot): row for row in war.ROWS}
    for piece in ("P13", "P14", "P21"):
        assert piece in war.BUILT and piece in war.KNOWN_PIECES, piece
    # THE SENTENCES AS THEY STOOD UNTIL 2026-12-22, when the script of that day gave two of them their figures.
    until = {skill.name: skill.sentence[0] for skill in many_hits.SKILLS}
    for _row_name, name, shape, cell, _constant, place, sentence, reworded in ROWS:
        row = by_place[place]
        assert (row.shape, row.params) == (shape, cell), place
        assert row.works, place
        assert row.damage is None, place
        # SHIELD WALL ALONE LOSES A TAG (the coordinating session's ruling): the wall is terrain, not a gadget minion.
        expected_tags = ("Type.Deployable", "") if place == ("Shield", "Special") else None
        assert row.tags == expected_tags, place
        if reworded:
            assert row.reword is not None and until.get(name, sentence).endswith(row.reword[1]), place
        else:
            assert row.reword is None, place
    assert by_place[("Dagger", "Support")].reword[1] == (
        "creating a cloud that Cripples enemies in it by 40% for 3 seconds, and you gain +20% evasion chance while the "
        "cloud lasts.")
    assert by_place[("Whip", "Ultimate")].reword[1] == "Enemies in the zone are Crippled by 30%."


def test_shield_walls_tags_lose_type_deployable_and_keep_everything_else():
    """The coordinating session's WS4d ruling: the wall is terrain, not a gadget minion, so its Tags lose
    Type.Deployable and the gadget rules (the Fervour reserve, the gadget health and damage rows, Phalanx Stance's buff)
    do not reach it. Every other tag is kept, in its order."""
    with WEAPON_SKILLS.open(encoding="utf-8-sig", newline="") as handle:
        tags = next(row["Tags"] for row in csv.DictReader(handle) if row["Name"] == "War_Shield_Special")
    names = [piece.strip() for piece in tags.split(",")]
    assert "Type.Deployable" not in names, tags
    assert names == ["Item.Weapon.Shield", "Element.War", "Stat.Defense.Global", "Stat.Defense.Ranged", "Type.Buff",
                     "Slot.Special"]
