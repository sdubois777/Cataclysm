"""The shape parameters of the Void weapon skills, on the generator's side. 2026-12-21.

The Void plan's step 1a, accepted by the coordinating session on 2026-12-21 under the owner's words that day on the ten
drafted skills: "those skills look like they're gonna be a lot of fun". The rows came with step 1b the same day. The cells
below are typed by hand here and in the Unreal test file, and one test holds both copies equal to the rows.

The first ten skills, of the Staff and the Warhammer, brought five:

- `PullsToLandingPoint=1` on a Projectile: the row's Pull draws toward where the area lands (No Way Out).
- `PullsAtDelayStart=1` beside it: the Pull is made as the `CastDelay` begins and not again at the landing (Fallen Moon).
- `PullsNeighboursWithin=<metres>` on a self buff: each blow draws the enemies near the one struck toward it (Weight).
- `StrikesAgainAfter=<seconds>` on a Strike: the same blow lands again, where the first one was struck (Fault).
- `GroundPullSpeed=<metres a second>` on any shape that leaves ground: the ground draws in whoever stands in it (Gravity
  Well).

The ten of the Fist and the Spear, the same evening, brought two and gave three older ones to another kind of skill:

- `PullsToStart=1` on a blink: the row's Pull draws toward where the move began (Vanishing Point).
- `LifeLeech=<percent>` on a Strike: that share of what its blow took comes back to its user (Rip Away).
- `PullsNeighboursWithin` on a flying Projectile: the enemy it lands on draws its neighbours (Anchor).
- `KillsBelowPercent` on a self buff whose riders go with every blow (Appetite).
- `ScalingSource=Pierced` beside `MoreDamagePer`: each contact counts the enemies its shot has landed on (Lance of
  Nothing). No row stated it until then, and nothing in the game counted it.

The ten of the Wand and the Whip, the same evening, brought four:

- `SilenceSeconds=<seconds>` on a Strike or a move: what the blow lands on is left its basic attack alone (Silence, Step
  Between).
- `FearSeconds=<seconds>` on a curse: what it lands on runs from its user (Dread Whisper).
- `PullsToFarthest=1` on a Strike: the row's Pull draws toward the farthest enemy the swing hit (Crack Together).
- `TakesEnemiesAlong=1` on a blink: the enemies beside the point it left come along (Dragged Under).
- `GroundAtStartOnly=1` on a blink: its ground where it began and none where it arrives (Foul Wake, 2026-12-23).

The five of the Dagger, 2026-12-22, brought three and a movement mode:

- `HitsAgainPercent=<percent>` and `HitsAgainAfter=<seconds>` on a self buff, together: each hit its holder lands comes
  again on the same enemy (Hollow Edge).
- `SwapsWithEnemy=1` on a swap: its other half is the enemy nearest the aim (Trade Places).
- `Mode=Inside`: into an enemy's body for as long as the key is held, then out through its back (Under Its Skin).

The aura, the same day, brought three, stated together (Feeding Dark):

- `DeathHealthPercent=<percent>` and `DeathCooldownSeconds=<seconds>` on an Aura: what each death inside it pays its holder.
- `BossHealthStepPercent=<percent>` beside them: the share of its maximum health a Boss loses inside it for the same.

EACH KEY IS SHOWN BOTH WAYS, accepted and refused. What each does in play is the Unreal groups `Cataclysm.VoidSkillCode`,
`Cataclysm.VoidFistAndSpear`, `Cataclysm.VoidWandWhipDagger`, `Cataclysm.VoidDagger` and `Cataclysm.FeedingDark`.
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
import skill_costs as sc  # noqa: E402
import skill_damage as sd  # noqa: E402
from cataclysm_sim import enemy_abilities  # noqa: E402

WHERE = "Weapon Skills row (Void)"
PARSER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmSkillShape.cpp"
UNREAL_TESTS = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Tests" / "CataclysmVoidSkillCodeTests.cpp"

NO_WAY_OUT = ("Range=14; Radius=10; Speed=0; Pierce=0; ForcedMovement=Pull, Knockdown; ForcedMovementDuration=2; "
              "PullsToLandingPoint=1")
FALLEN_MOON = ("Range=8; Radius=6; Speed=0; CastDelay=1.5; ForcedMovement=Pull, Knockdown; ForcedMovementDuration=2; "
               "PullsToLandingPoint=1; PullsAtDelayStart=1")
WEIGHT = "Duration=8; EveryBlow=1; ForcedMovement=Pull; ForcedMovementDistance=2; PullsNeighboursWithin=4"
FAULT = "Radius=4; Angle=360; StrikesAgainAfter=1"
GRAVITY_WELL = ("Range=14; Radius=5; Speed=0; GroundRadius=5; GroundDuration=6; GroundPercent=16.7; Effect=Cripple; "
                "EffectMagnitude=40; GroundPullSpeed=1.2")

#: Each cell by its skill's name.
CELLS = {"No Way Out": NO_WAY_OUT, "Fallen Moon": FALLEN_MOON, "Weight": WEIGHT, "Fault": FAULT,
         "Gravity Well": GRAVITY_WELL}

VANISHING_POINT = "Mode=Blink; Range=10; Radius=5; ForcedMovement=Pull; PullsToStart=1"
RIP_AWAY = "Radius=2.5; Angle=60; MaxTargets=1; LifeLeech=20"
ANCHOR = ("Range=14; Radius=0.5; Speed=2400; ForcedMovement=Pull, Pin; ForcedMovementDuration=2; "
          "PullsNeighboursWithin=4")
APPETITE = "Duration=8; EveryBlow=1; KillsBelowPercent=10; Grants=damage:more:10:when=target_is_boss"
LANCE_OF_NOTHING = "Range=14; Radius=1; Pierce=99; Speed=2600; MoreDamagePer=20; ScalingSource=Pierced"

#: The five cells of the Fist and the Spear that needed code. The Unreal tests of these play the rows themselves.
FIST_AND_SPEAR_CELLS = {"Vanishing Point": VANISHING_POINT, "Rip Away": RIP_AWAY, "Anchor": ANCHOR,
                        "Appetite": APPETITE, "Lance of Nothing": LANCE_OF_NOTHING}

SILENCE = "Radius=12; Angle=360; SilenceSeconds=4"
STEP_BETWEEN = "Mode=Blink; Range=10; Radius=3; SilenceSeconds=1.5"
DREAD_WHISPER = "Range=14; Radius=4; MaxTargets=4; FearSeconds=3"
CRACK_TOGETHER = "Radius=5; Angle=45; Ailment=VoidSplinter; ForcedMovement=Pull; PullsToFarthest=1"
DRAGGED_UNDER = "Mode=Blink; Range=12; Radius=3; TakesEnemiesAlong=1"

#: The five cells of the Wand and the Whip that needed code.
WAND_AND_WHIP_CELLS = {"Silence": SILENCE, "Step Between": STEP_BETWEEN, "Dread Whisper": DREAD_WHISPER,
                       "Crack Together": CRACK_TOGETHER, "Dragged Under": DRAGGED_UNDER}

HOLLOW_EDGE = "Duration=8; HitsAgainPercent=30; HitsAgainAfter=1.5"
TRADE_PLACES = "Mode=Swap; Range=12; SwapsWithEnemy=1; Ailment=VoidSplinter"
UNDER_ITS_SKIN = "Mode=Inside; Range=10; Radius=6; Duration=2; MinDamagePercent=400; MaxDamagePercent=900"

#: The three cells of the Dagger that needed code.
DAGGER_CELLS = {"Hollow Edge": HOLLOW_EDGE, "Trade Places": TRADE_PLACES, "Under Its Skin": UNDER_ITS_SKIN}

FEEDING_DARK = "Radius=10; Interval=1; DeathHealthPercent=2; DeathCooldownSeconds=0.5; BossHealthStepPercent=2"

#: The keys these changes added, and the shapes allowed to state each. None for a rider, which every shape may state.
NEW_KEYS = {
    "PullsToLandingPoint": {"Projectile"},
    "PullsAtDelayStart": {"Projectile"},
    "PullsNeighboursWithin": {"SelfBuff", "Projectile"},
    "StrikesAgainAfter": {"Strike"},
    "GroundPullSpeed": None,
    "PullsToStart": {"Movement"},
    "LifeLeech": {"Strike"},
    "SilenceSeconds": {"Strike", "Movement"},
    "FearSeconds": {"Debuff"},
    "PullsToFarthest": {"Strike"},
    "TakesEnemiesAlong": {"Movement"},
    "GroundAtStartOnly": {"Movement"},
    "HitsAgainPercent": {"SelfBuff"},
    "HitsAgainAfter": {"SelfBuff"},
    "SwapsWithEnemy": {"Movement"},
    "DeathHealthPercent": {"Aura"},
    "DeathCooldownSeconds": {"Aura"},
    "BossHealthStepPercent": {"Aura"},
}

PULLED = "Range=14; Radius=10; Speed=0; ForcedMovement=Pull"
GROUND = "Radius=5; GroundRadius=5; GroundDuration=6; GroundPercent=16.7"
BLINK = "Mode=Blink; Range=10; Radius=5"
CURSE = "Range=14; Radius=4; MaxTargets=4"
SHOT = "Range=14; Radius=1; Speed=2600"

NEIGHBOURS_NEED = "PullsNeighboursWithin needs a ForcedMovement naming Pull, and EveryBlow=1 or a Speed above nought"
FARTHEST_NEEDS = "PullsToFarthest needs a ForcedMovement naming Pull and more than one target"
ALONG_NEEDS = "TakesEnemiesAlong needs Mode=Blink and a Radius above nought"
START_NEEDS = "GroundAtStartOnly needs Mode=Blink, a GroundRadius and a GroundDuration above nought"
AGAIN_NEEDS = "HitsAgainPercent and HitsAgainAfter are stated together"
FED_NEEDS = "DeathHealthPercent, DeathCooldownSeconds and BossHealthStepPercent are stated together"
TRADE_NEEDS = "SwapsWithEnemy needs Mode=Swap and a Range above nought"
INSIDE_NEEDS = "Mode=Inside needs a Range, a Radius, a Duration and a MinDamagePercent above nought"


def parse(text: str, shape: str) -> dict[str, str]:
    return gen.parse_shape_params(text, shape, WHERE)


def cells_of_the_table(names) -> dict[str, str]:
    """The Shape Params of each named skill, from the generated table."""
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8", newline="") as handle:
        return {row["SkillName"]: row["ShapeParams"] for row in csv.DictReader(handle) if row["SkillName"] in names}


def refused(text: str, shape: str) -> str:
    with pytest.raises(gen.DataError) as raised:
        parse(text, shape)
    return str(raised.value)


@pytest.mark.parametrize(("text", "shape", "key", "value"), [
    (NO_WAY_OUT, "Projectile", "PullsToLandingPoint", "1"),
    (FALLEN_MOON, "Projectile", "PullsAtDelayStart", "1"),
    (WEIGHT, "SelfBuff", "PullsNeighboursWithin", "4"),
    (FAULT, "Strike", "StrikesAgainAfter", "1"),
    (GRAVITY_WELL, "Projectile", "GroundPullSpeed", "1.2"),
    (VANISHING_POINT, "Movement", "PullsToStart", "1"),
    (RIP_AWAY, "Strike", "LifeLeech", "20"),
    (ANCHOR, "Projectile", "PullsNeighboursWithin", "4"),
    (APPETITE, "SelfBuff", "KillsBelowPercent", "10"),
    (LANCE_OF_NOTHING, "Projectile", "ScalingSource", "Pierced"),
    (SILENCE, "Strike", "SilenceSeconds", "4"),
    (STEP_BETWEEN, "Movement", "SilenceSeconds", "1.5"),
    (DREAD_WHISPER, "Debuff", "FearSeconds", "3"),
    (CRACK_TOGETHER, "Strike", "PullsToFarthest", "1"),
    (DRAGGED_UNDER, "Movement", "TakesEnemiesAlong", "1"),
    (f"{BLINK}; GroundRadius=3; GroundDuration=6; GroundAtStartOnly=1", "Movement", "GroundAtStartOnly", "1"),
    (HOLLOW_EDGE, "SelfBuff", "HitsAgainPercent", "30"),
    (HOLLOW_EDGE, "SelfBuff", "HitsAgainAfter", "1.5"),
    (TRADE_PLACES, "Movement", "SwapsWithEnemy", "1"),
    (UNDER_ITS_SKIN, "Movement", "Mode", "Inside"),
    (FEEDING_DARK, "Aura", "DeathHealthPercent", "2"),
    (FEEDING_DARK, "Aura", "DeathCooldownSeconds", "0.5"),
    (FEEDING_DARK, "Aura", "BossHealthStepPercent", "2"),
])
def test_the_cells_the_rows_state_are_accepted(text, shape, key, value):
    assert parse(text, shape)[key] == value


def test_the_cells_here_and_in_the_unreal_tests_are_the_rows_own():
    """Three copies: the generated table, this file, and the Unreal tests, which build each skill from their own."""
    assert cells_of_the_table(CELLS) == CELLS
    source = UNREAL_TESTS.read_text(encoding="utf-8")
    for name, cell in CELLS.items():
        [typed] = re.findall(rf"const TCHAR\* const {name.replace(' ', '')}Cell =(.*?)\);", source, re.DOTALL)
        assert "".join(re.findall(r'"([^"]*)"', typed)) == cell, name


@pytest.mark.parametrize("cells", [FIST_AND_SPEAR_CELLS, WAND_AND_WHIP_CELLS, DAGGER_CELLS,
                                   {"Feeding Dark": FEEDING_DARK}],
                         ids=["Fist and Spear", "Wand and Whip", "Dagger", "the aura"])
def test_the_cells_of_each_later_weapon_here_are_the_rows_own(cells):
    assert cells_of_the_table(cells) == cells


@pytest.mark.parametrize(("text", "shape", "says"), [
    # Every new key's bad value.
    (f"{PULLED}; PullsToLandingPoint=0", "Projectile", "PullsToLandingPoint=0 must be 1"),
    (f"{PULLED}; PullsToLandingPoint=2", "Projectile", "PullsToLandingPoint=2 must be 1"),
    (f"{PULLED}; CastDelay=1; PullsToLandingPoint=1; PullsAtDelayStart=0", "Projectile",
     "PullsAtDelayStart=0 must be 1"),
    ("Duration=8; EveryBlow=1; ForcedMovement=Pull; PullsNeighboursWithin=0", "SelfBuff",
     "PullsNeighboursWithin=0 must be above nought"),
    ("Radius=4; StrikesAgainAfter=0", "Strike", "StrikesAgainAfter=0 must be above nought"),
    ("Radius=4; StrikesAgainAfter=-1", "Strike", "StrikesAgainAfter=-1 must be above nought"),
    (f"{GROUND}; GroundPullSpeed=0", "Projectile", "GroundPullSpeed=0 must be above nought"),
    (f"{GROUND}; GroundPullSpeed=-1.2", "Projectile", "GroundPullSpeed=-1.2 must be above nought"),
    # Every new key without its partner, or beside what it cannot work with.
    ("Range=14; Radius=10; Speed=0; PullsToLandingPoint=1", "Projectile", "needs a ForcedMovement naming Pull"),
    ("Range=14; Radius=10; Speed=0; ForcedMovement=Knockdown; PullsToLandingPoint=1", "Projectile",
     "needs a ForcedMovement naming Pull"),
    ("Range=14; Radius=1; Speed=1800; ForcedMovement=Pull; PullsToLandingPoint=1", "Projectile",
     "PullsToLandingPoint needs an area placed at the aim"),
    ("Range=14; Radius=1; Speed=0; Pierce=3; ForcedMovement=Pull; PullsToLandingPoint=1", "Projectile",
     "PullsToLandingPoint needs an area placed at the aim"),
    (f"{PULLED}; PullsToLandingPoint=1; PullsAtDelayStart=1", "Projectile", "PullsAtDelayStart needs"),
    (f"{PULLED}; CastDelay=1; PullsAtDelayStart=1", "Projectile", "PullsAtDelayStart needs"),
    ("Duration=8; ForcedMovement=Pull; PullsNeighboursWithin=4", "SelfBuff", NEIGHBOURS_NEED),
    ("Duration=8; EveryBlow=1; ForcedMovement=Knockdown; PullsNeighboursWithin=4", "SelfBuff", NEIGHBOURS_NEED),
    ("Range=14; Radius=1; Speed=0; ForcedMovement=Pull; PullsNeighboursWithin=4", "Projectile", NEIGHBOURS_NEED),
    ("Range=14; Radius=1; Speed=2400; ForcedMovement=Pin; ForcedMovementDuration=2; PullsNeighboursWithin=4",
     "Projectile", NEIGHBOURS_NEED),
    ("Radius=4; Duration=3; Interval=0.5; StrikesAgainAfter=1", "Strike", "StrikesAgainAfter repeats one blow"),
    ("Radius=4; Angle=360; PlacesTrap=1; StrikesAgainAfter=1", "Strike", "StrikesAgainAfter repeats one blow"),
    ("Radius=5; GroundPullSpeed=1.2", "Projectile", "GroundPullSpeed needs a GroundRadius"),
    ("Radius=5; GroundRadius=5; GroundDuration=6; GroundPullSpeed=1.2", "Projectile",
     "GroundPullSpeed needs a GroundRadius"),
    # The Fist's and the Spear's.
    (f"{BLINK}; ForcedMovement=Pull; PullsToStart=2", "Movement", "PullsToStart=2 must be 1"),
    (f"{BLINK}; PullsToStart=1", "Movement", "PullsToStart needs Mode=Blink and a ForcedMovement naming Pull"),
    ("Mode=Leap; Range=10; Radius=5; ForcedMovement=Pull; PullsToStart=1", "Movement",
     "PullsToStart needs Mode=Blink and a ForcedMovement naming Pull"),
    ("Radius=2.5; LifeLeech=0", "Strike", "LifeLeech=0 must be above nought and at most 100"),
    ("Radius=2.5; LifeLeech=101", "Strike", "LifeLeech=101 must be above nought and at most 100"),
    ("Duration=8; KillsBelowPercent=10", "SelfBuff", "KillsBelowPercent needs EveryBlow=1"),
    (f"{SHOT}; MoreDamagePer=20; ScalingSource=Pierced", "Projectile", "ScalingSource=Pierced needs a MoreDamagePer"),
    (f"{SHOT}; Pierce=99; ScalingSource=Pierced", "Projectile", "ScalingSource=Pierced needs a MoreDamagePer"),
    ("Range=14; Radius=1; Speed=0; Pierce=99; MoreDamagePer=20; ScalingSource=Pierced", "Projectile",
     "ScalingSource=Pierced needs a MoreDamagePer"),
    # The Wand's and the Whip's.
    ("Radius=12; SilenceSeconds=0", "Strike", "SilenceSeconds=0 must be above nought"),
    (f"{BLINK}; SilenceSeconds=-1", "Movement", "SilenceSeconds=-1 must be above nought"),
    (f"{CURSE}; FearSeconds=0", "Debuff", "FearSeconds=0 must be above nought"),
    ("Radius=5; ForcedMovement=Pull; PullsToFarthest=2", "Strike", "PullsToFarthest=2 must be 1"),
    ("Radius=5; PullsToFarthest=1", "Strike", FARTHEST_NEEDS),
    ("Radius=5; ForcedMovement=Knockdown; ForcedMovementDuration=2; PullsToFarthest=1", "Strike", FARTHEST_NEEDS),
    ("Radius=5; MaxTargets=1; ForcedMovement=Pull; PullsToFarthest=1", "Strike", FARTHEST_NEEDS),
    (f"{BLINK}; TakesEnemiesAlong=0", "Movement", "TakesEnemiesAlong=0 must be 1"),
    ("Mode=Leap; Range=10; Radius=5; TakesEnemiesAlong=1", "Movement", ALONG_NEEDS),
    ("Mode=Blink; Range=10; TakesEnemiesAlong=1", "Movement", ALONG_NEEDS),
    (f"{BLINK}; GroundRadius=3; GroundDuration=6; GroundAtStartOnly=0", "Movement", "GroundAtStartOnly=0 must be 1"),
    (f"{BLINK}; GroundAtStartOnly=1", "Movement", START_NEEDS),
    ("Mode=Leap; Range=10; Radius=5; GroundRadius=3; GroundDuration=6; GroundAtStartOnly=1", "Movement", START_NEEDS),
    # The Dagger's.
    ("Duration=8; HitsAgainPercent=0; HitsAgainAfter=1.5", "SelfBuff", "HitsAgainPercent=0 must be above nought"),
    ("Duration=8; HitsAgainPercent=30; HitsAgainAfter=0", "SelfBuff", "HitsAgainAfter=0 must be above nought"),
    ("Duration=8; HitsAgainPercent=30", "SelfBuff", AGAIN_NEEDS),
    ("Duration=8; HitsAgainAfter=1.5", "SelfBuff", AGAIN_NEEDS),
    # The aura's.
    ("Radius=10; DeathHealthPercent=0; DeathCooldownSeconds=0.5; BossHealthStepPercent=2", "Aura",
     "DeathHealthPercent=0 must be above nought"),
    ("Radius=10; DeathHealthPercent=2; DeathCooldownSeconds=-1; BossHealthStepPercent=2", "Aura",
     "DeathCooldownSeconds=-1 must be above nought"),
    ("Radius=10; DeathHealthPercent=2; DeathCooldownSeconds=0.5; BossHealthStepPercent=0", "Aura",
     "BossHealthStepPercent=0 must be above nought"),
    ("Radius=10; DeathHealthPercent=2", "Aura", FED_NEEDS),
    ("Radius=10; DeathHealthPercent=2; DeathCooldownSeconds=0.5", "Aura", FED_NEEDS),
    ("Radius=10; DeathCooldownSeconds=0.5; BossHealthStepPercent=2", "Aura", FED_NEEDS),
    ("Mode=Swap; Range=12; SwapsWithEnemy=0", "Movement", "SwapsWithEnemy=0 must be 1"),
    ("Mode=Blink; Range=12; SwapsWithEnemy=1", "Movement", TRADE_NEEDS),
    ("Mode=Swap; SwapsWithEnemy=1", "Movement", TRADE_NEEDS),
    ("Mode=Inside; Radius=6; Duration=2; MinDamagePercent=400; MaxDamagePercent=900", "Movement", INSIDE_NEEDS),
    ("Mode=Inside; Range=10; Duration=2; MinDamagePercent=400; MaxDamagePercent=900", "Movement", INSIDE_NEEDS),
    ("Mode=Inside; Range=10; Radius=6; MinDamagePercent=400; MaxDamagePercent=900", "Movement", INSIDE_NEEDS),
    ("Mode=Inside; Range=10; Radius=6; Duration=2; MaxDamagePercent=900", "Movement", INSIDE_NEEDS),
    ("Mode=Inside; Range=10; Radius=6; Duration=2; MinDamagePercent=400; MaxDamagePercent=300", "Movement",
     INSIDE_NEEDS),
])
def test_a_bad_value_or_a_missing_partner_is_refused_with_the_reason(text, shape, says):
    assert says in refused(text, shape)


def test_the_controls_of_the_refusals_are_accepted_without_the_new_keys():
    """The cells the refusals are built from are good ones, so it is the new key each refusal is about."""
    for text, shape in ((PULLED, "Projectile"), (f"{PULLED}; CastDelay=1", "Projectile"),
                        ("Range=14; Radius=1; Speed=1800; ForcedMovement=Pull", "Projectile"),
                        ("Duration=8; EveryBlow=1; ForcedMovement=Pull", "SelfBuff"),
                        (f"{BLINK}; ForcedMovement=Pull", "Movement"), ("Radius=2.5", "Strike"),
                        ("Duration=8", "SelfBuff"), (f"{SHOT}; Pierce=99", "Projectile"),
                        ("Radius=4; Duration=3; Interval=0.5", "Strike"), (GROUND, "Projectile"),
                        (CURSE, "Debuff"), ("Radius=5; MaxTargets=1; ForcedMovement=Pull", "Strike"),
                        ("Mode=Leap; Range=10; Radius=5", "Movement"), ("Mode=Blink; Range=10", "Movement"),
                        ("Mode=Swap; Range=12", "Movement"), ("Radius=10", "Aura")):
        assert not NEW_KEYS.keys() & parse(text, shape).keys()


@pytest.mark.parametrize("key", sorted(NEW_KEYS))
@pytest.mark.parametrize("shape", sorted(gen.SHAPE_PARAMS))
def test_each_new_key_is_its_own_shapes_alone(key, shape):
    """Where a key is not listed it is refused by name, before any check of what it says."""
    shapes = NEW_KEYS[key]
    if shapes is None:
        assert key in gen.SHAPE_RIDERS and key not in gen.SHAPE_PARAMS[shape]
    elif shape in shapes:
        assert key in gen.SHAPE_PARAMS[shape]
    else:
        assert f"has no parameter '{key}'" in refused(f"Radius=3; {key}=1", shape)


def test_the_simulation_copy_holds_each_key_on_the_same_shapes():
    for key, shapes in NEW_KEYS.items():
        holding = {shape for shape, params in enemy_abilities.SHAPE_PARAMS.items() if key in params}
        assert holding == (shapes or set()), key
        assert (key in enemy_abilities.RIDERS) == (shapes is None), key


def test_the_cpp_reader_reads_each_key_in_the_second_half_and_refuses_what_the_generator_refuses():
    source = PARSER.read_text(encoding="utf-8").replace("\r\n", "\n")
    second_half = source.index("if (!bKeyStillUnread)")
    for key in NEW_KEYS:
        # THE SECOND HALF IS FULL SINCE 2026-12-23, so the key of that day stands in the first, as the parser says.
        in_second_half = source.index(f'Key.Equals(TEXT("{key}")') > second_half
        assert in_second_half == (key != "GroundAtStartOnly"), key
    for refusal in ("PullsToLandingPoint=%s must be 1", "PullsAtDelayStart=%s must be 1",
                    "PullsNeighboursWithin=%s must be above nought", "StrikesAgainAfter=%s must be above nought",
                    "GroundPullSpeed=%s must be above nought",
                    "PullsToLandingPoint needs a ForcedMovement naming Pull, or there is no pull for it to aim",
                    "PullsToLandingPoint needs an area placed at the aim",
                    "PullsAtDelayStart needs PullsToLandingPoint=1 and a CastDelay above nought",
                    NEIGHBOURS_NEED, "PullsToStart=%s must be 1", "LifeLeech=%s must be above nought and at most 100",
                    "PullsToStart needs Mode=Blink and a ForcedMovement naming Pull, or nothing is pulled to where the move",
                    "ScalingSource=Pierced needs a MoreDamagePer, a Speed and a Pierce above nought",
                    "SilenceSeconds=%s must be above nought", "FearSeconds=%s must be above nought",
                    "PullsToFarthest=%s must be 1", "TakesEnemiesAlong=%s must be 1", FARTHEST_NEEDS, ALONG_NEEDS,
                    "GroundAtStartOnly=%s must be 1", START_NEEDS,
                    "HitsAgainPercent=%s must be above nought", "HitsAgainAfter=%s must be above nought",
                    "DeathHealthPercent=%s must be above nought", "DeathCooldownSeconds=%s must be above nought",
                    "BossHealthStepPercent=%s must be above nought", FED_NEEDS,
                    "SwapsWithEnemy=%s must be 1", AGAIN_NEEDS, TRADE_NEEDS, INSIDE_NEEDS,
                    "StrikesAgainAfter repeats one blow",
                    "GroundPullSpeed needs a GroundRadius, a GroundDuration and a GroundPercent above nought"):
        assert refusal in source, f"{PARSER.name} no longer refuses with '{refusal}'"


def test_a_curse_that_frightens_is_priced_by_how_long_its_fear_lasts():
    """Dread Whisper states no `EffectDuration`, so its cooldown and its mana are those of its 3 seconds of fear, over an
    area: 3 seconds and 3 x 3 x 1.5 = 13.5 mana, which rounds up."""
    price = sc.price("Dread Whisper", "Special", "Debuff", 150.0, DREAD_WHISPER, {"Special": 150.0})
    assert (price.rule, price.mana, price.cooldown) == ("debuff", 14, 3.0)


def test_under_its_skin_costs_what_the_owners_sentence_says():
    """150 mana and 20 seconds, from the rule for an Ultimate priced as one hit over its reach, and not from its 300%."""
    price = sc.price("Under Its Skin", "Ultimate", "Movement", 300.0, UNDER_ITS_SKIN, {"Ultimate": 400.0})
    assert (price.rule, price.mana, price.cooldown) == ("ultimate", 150, 20.0)


def test_a_strike_that_lands_again_is_priced_as_two_blows():
    """Both pricing tools count Fault twice, so its mana, its use time and its damage percent are those of two blows."""
    once = parse("Radius=4; Angle=360", "Strike")
    twice = parse(FAULT, "Strike")
    slots = {"Heavy": 200.0}
    assert sc.value_of("Heavy", "Strike", 135.0, twice, slots) == 2.0 * sc.value_of("Heavy", "Strike", 135.0, once, slots)
    assert sd.spread("Strike", twice) == (2.0, sd.spread("Strike", once)[1])
    assert sd.spread("Strike", once)[0] == 1.0
