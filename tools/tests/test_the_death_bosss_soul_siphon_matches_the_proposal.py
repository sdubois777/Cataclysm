"""The Death boss's Soul Siphon is the proposal's row 6. Its slice of the Death boss.

WHY THIS EXISTS. `docs/Proposal_Death_Cataclysm_Boss.md`, row 6 of the attack table: "Every 18 s. A channel of 4 s: a
cone 20 degrees wide and 14 m long that turns after the player at 45 degrees a second, 25% each half second. If it has
held the player for 2 s in all when it ends, the Gatekeeper gains a Soul", drawn "for 1.1 s before it begins to hurt"
(0.4 s until 2026-12-12), on "Soul_Siphon_Targeting 0.367, Soul_Siphon_Loop 1.533 repeated, Soul_Siphon 1.833 to end". The coordinating session
accepted the plan on 2026-12-10 and ruled: its blows knock out no shard, as row 5's list of the blows that do does not
name it; its blows are an area, so not evaded; the hold is by where the player stands; and it is last in the boss's
ability list, so that no index War's Gatekeeper shares moves, and is tried before the others (`AbilityChosenFirst`):
ruled after a walking boss cast it 0 times in 60 s while it was the lowest priority. The Reaping (row 9) was appended
after it later the same day, so it now comes after Grave Grasp and before the Reaping.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests never run on a pull
request. Reading the source as text does.

WHAT IS NOT: that the cone turns, strikes and earns a Soul in a world, or how often the brain casts it. The automation
tests `Cataclysm.BossFloor.TheDeathBosssSoulSiphon...`, `...ASoulSiphon...` and `...TheDeathBosssBrainCastsSoulSiphon...`
check that.
"""

from __future__ import annotations

import math
import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
RULE_H = SOURCE / "Dungeon" / "CataclysmGraveyardHeadstones.h"
GRAVE_H = SOURCE / "Character" / "CataclysmGraveGatekeeperCharacter.h"
GRAVE_CPP = SOURCE / "Character" / "CataclysmGraveGatekeeperCharacter.cpp"
PROPOSAL = REPO_ROOT / "docs" / "Proposal_Death_Cataclysm_Boss.md"


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def braced(text: str, opener: str) -> str:
    """The braces-matched block that follows the first `opener` in `text`."""
    start = text.find(opener)
    assert start != -1, f"no longer has {opener!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[opening:index + 1]
    raise AssertionError(f"{opener!r} is not closed")


def constant(text: str, name: str) -> float:
    match = re.search(rf"static constexpr (?:float|int32) {name} = (-?[0-9.]+)f?;", text)
    assert match, f"no longer states {name}"
    return float(match.group(1))


def attack(name: str) -> float:
    """A constant of `FCataclysmDeathBossAttacks`' own body."""
    return constant(braced(code(RULE_H), "struct CATACLYSM_API FCataclysmDeathBossAttacks"), name)


def test_the_proposal_still_says_what_the_code_was_built_from():
    text = PROPOSAL.read_text(encoding="utf-8")
    for said in ("Every 18 s. A channel of 4 s: a cone 20 degrees wide and 14 m long that turns after the player at 45 "
                 "degrees a second, 25% each half second. If it has held the player for 2 s in all when it ends, the "
                 "Gatekeeper gains a Soul. **It was 80% until 2026-12-12**",
                 "The cone drawn on the ground for 1.1 s before it begins to hurt, its fill sweeping out to the tip over "
                 "the warning, and taken away as the channel begins",
                 "a tether from the player to it while the cone is on the player; and, for the whole channel, an effect from it "
                 "along the cone, turning with the cone",
                 "A blow strikes only a body that has stood in the cone for 0.3 s without leaving it",
                 "Soul_Siphon_Targeting 0.367, Soul_Siphon_Loop 1.533 repeated, Soul_Siphon 1.833 to end",
                 "Dread Cleave, Soulfall, the Grasp, a Harvest blow or a Reaping blow"):
        assert said in text, f"the proposal no longer says {said!r}; the code was built from it"


def test_the_figures_are_row_sixs():
    assert attack("SiphonCooldownSeconds") == 18.0
    assert attack("SiphonChannelSeconds") == 4.0
    assert attack("SiphonAngleDegrees") == 20.0
    assert attack("SiphonLengthCm") == 1400.0
    assert attack("SiphonTurnDegreesPerSecond") == 45.0
    # 25, NOT 80: the owner's ruling of 2026-12-12, "I think we need to lower the damage on that attack"; a prototype.
    assert attack("SiphonDamagePercent") == 25.0
    # 0.3 s IN THE CONE BEFORE A BLOW STRIKES (2026-12-12): the owner was struck about 0.05 s after the tip reached them.
    assert attack("SiphonGraceSeconds") == 0.3
    assert attack("SiphonTickSeconds") == 0.5
    assert attack("SiphonHoldSecondsForASoul") == 2.0
    assert attack("SiphonWarningSeconds") == 1.1
    assert attack("SiphonTargetingClipSeconds") == 0.367
    assert attack("SiphonLoopClipSeconds") == 1.533
    assert attack("SiphonEndClipSeconds") == 1.833
    # A clip is never slowed down, so the warning's clip must end inside the 1.1 s warning.
    assert attack("SiphonTargetingClipSeconds") <= attack("SiphonWarningSeconds")


def test_the_warning_gives_the_owners_second_and_the_first_blow_lands_1_6_s_after_the_cone():
    # The owner's rule for every boss, 2026-12-11: "you have a second or two to get out of it". Until 2026-12-12 the
    # Siphon warned 0.4 s and its first blow, half a second into the channel, killed the owner from full health 0.9 s
    # after the cone appeared. Its warning is now its other three attacks' 1.1 s.
    assert attack("SiphonWarningSeconds") == attack("WarningSeconds") == 1.1
    assert round(attack("SiphonWarningSeconds") + attack("SiphonTickSeconds"), 2) == 1.6
    # From the 8.9 m the owner stood at, getting past the cone's 14 m is 5.1 m: 0.86 s at 5.92 m a second, plus the
    # walk-out rule's 0.3 s to react: 1.16 s, inside 1.6 s and not inside the old 0.9 s.
    header = code(RULE_H)
    assert "static_assert(SiphonWarningSeconds >= WarningSeconds," in header


def test_circling_inside_seven_and_a_half_metres_outturns_the_cone():
    # The proposal's bullet led by "Soul Siphon's turn rate.": a player at 5.92 m a second turns about the boss at 5.92 / d
    # radians a second, which equals 45 degrees a second at 7.5 m.
    radians = math.radians(attack("SiphonTurnDegreesPerSecond"))
    assert round(5.92 / radians, 2) == 7.54
    # And at the 6 m the automation test circles at, 56.5 degrees a second against 45.
    assert round(math.degrees(5.92 / 6.0), 1) == 56.5


def test_it_comes_after_the_grasp_and_its_clips_are_the_proposals():
    header = code(GRAVE_H)
    assert "static constexpr int32 GraveSoulSiphonAbility = GraveGraspAbility + 1;" in header
    source = code(GRAVE_CPP)
    abilities = braced(source, "TArray<FCataclysmEnemyAbility> ACataclysmGraveGatekeeperCharacter::EnemyAbilities() const")
    assert abilities.index("Abilities.Add(Grasp);") < abilities.index("Abilities.Add(Siphon);")
    assert "Siphon.MaxRangeCm = Attacks::SiphonLengthCm;" in abilities
    assert "Siphon.CooldownSeconds = Attacks::SiphonCooldownSeconds;" in abilities
    assert "Siphon.WindUpSeconds = Attacks::SiphonWarningSeconds;" in abilities
    # Not first in the list, but tried first: only the Death boss names an ability, and the brain asks it before the order.
    assert "virtual int32 AbilityChosenFirst() const override { return GraveSoulSiphonAbility; }" in header
    assert "virtual int32 AbilityChosenFirst() const { return INDEX_NONE; }" in code(SOURCE / "Character" / "CataclysmCharacterBase.h")
    choose = braced(code(SOURCE / "Character" / "CataclysmEnemyController.cpp"),
                    "int32 ACataclysmEnemyController::ChooseAbility(float DistanceCm) const")
    assert choose.index("Driven->AbilityChosenFirst()") < choose.index("for (int32 Index = 0; Index < Abilities.Num(); ++Index)")
    # The proposal's "Soul_Siphon_Loop" is not a name in the pack; its 1.533 s loop is `Soul_Siphon_Targeting_Loop`
    # (the clip listing of 2026-12-11, `sevarog_clip_names.txt`; ruled the same day).
    for name, clip in (("SiphonTargetingAnimationName", "Soul_Siphon_Targeting"),
                       ("SiphonLoopAnimationName", "Soul_Siphon_Targeting_Loop"),
                       ("SiphonEndAnimationName", "Soul_Siphon")):
        assert f'ACataclysmGraveGatekeeperCharacter::{name} = TEXT("{clip}");' in source


def test_a_blow_strikes_only_a_body_that_has_stood_in_the_cone_long_enough():
    step = braced(code(GRAVE_CPP), "void ACataclysmGraveGatekeeperCharacter::StepTheSiphon(")
    compact = re.sub(r"\s+", " ", step)
    # Measured at the blow's own second, from the frame the body came in; forgotten the frame it leaves.
    assert ("if (Entered && NextSiphonBlowAt - *Entered + UE_KINDA_SMALL_NUMBER >= Attacks::SiphonGraceSeconds)"
            in compact)
    assert "SiphonEnteredAt.Add(One, Now);" in step
    assert "!Caught.Contains(It.Key().Get())" in step and "It.RemoveCurrent();" in step
    # Only the bodies struck count as blows on the player.
    assert step.index("LongEnough.Add(One);") < step.index("++SiphonPlayerBlows;")


def test_the_cone_sweeps_over_the_warning_and_is_taken_away_when_the_channel_begins():
    """The owner, 2026-12-13: "I want to remove the ground marker once he's actually firing the beam though. It looks
    goofy right now and the beam is pretty obvious on its own, we don't need the warning indicator". The cone warns for
    the 1.1 s before a blow can land, its fill sweeping out to the tip, and is taken away as the channel begins, where the
    beam is drawn. Until then it was painted whole for the channel with `ShowItLanded`."""
    source = code(GRAVE_CPP)
    aim = re.sub(r"\s+", " ", braced(source, "void ACataclysmGraveGatekeeperCharacter::AimTheSiphon("))
    assert ("Attacks::SiphonAngleDegrees, Attacks::SiphonWarningSeconds + ACataclysmEnemyController::ThinkIntervalSeconds);"
            in aim), "the warning's cone must be given the warning alone, so its fill reaches the tip as it begins to hurt"
    assert "SiphonChannelSecondsAt" not in aim
    begin = re.sub(r"\s+", " ", braced(source, "void ACataclysmGraveGatekeeperCharacter::BeginTheSiphon()"))
    assert "if (SiphonMarker.IsValid()) { SiphonMarker->Destroy(); } SiphonMarker.Reset();" in begin
    assert "ShowItLanded" not in begin, "the channel draws no ground cone; the beam shows where it strikes"
    assert begin.index("SiphonMarker.Reset();") < begin.index("Stream = ACataclysmSplineEffect::Draw(")
    landed = braced(code(SOURCE / "AbilitySystem" / "CataclysmTelegraphMarker.cpp"),
                    "bool ACataclysmTelegraphMarker::ShowItLanded(")
    assert "(!IsReachArea() && !IsCone())" in landed, "a cone must be accepted, or the Siphon's fill is never drawn whole"


def test_its_blows_are_an_area_and_knock_out_no_shard():
    source = code(GRAVE_CPP)
    assert 'ACataclysmGraveGatekeeperCharacter::SoulSiphonTags = TEXT("Type.AOE.PointBlank, Type.Ranged");' in source
    noted = braced(source, "void ACataclysmGraveGatekeeperCharacter::NoteABlowOnThePlayer(")
    assert "bSiphonBlowLanding" in noted
    step = braced(source, "void ACataclysmGraveGatekeeperCharacter::StepTheSiphon(")
    assert step.index("bSiphonBlowLanding = true;") < step.index("StrikeThese(LongEnough, Attacks::SiphonDamagePercent, "
                                                                 "SoulSiphonTags);") < step.index(
        "bSiphonBlowLanding = false;")


def test_the_channel_stops_the_brain_and_does_not_make_the_boss_passive():
    # Ruled 2026-12-10: the boss is attacking while it channels, so its modifier rows must keep working. The channel is
    # `IsChannellingItsOwnAttack`, read by the brain, and not `TakesNoHostileAction`, which pauses a wearer's rows.
    source = code(GRAVE_CPP)
    passive = braced(source, "bool ACataclysmGraveGatekeeperCharacter::TakesNoHostileAction() const")
    assert "bSiphoning" not in passive
    # The Reaping (row 9) holds the brain the same way, for the same reason (R5, ruled 2026-12-10).
    # The Reaping (R5), the Harvest and the stand after a missed Harvest hold the brain the same way (ruled 2026-12-10).
    assert "return bSiphoning || bReaping || bHarvesting || IsStandingAfterAMiss();" in braced(
        code(GRAVE_H), "virtual bool IsChannellingItsOwnAttack() const override")
    brain = code(SOURCE / "Character" / "CataclysmEnemyController.cpp")
    assert brain.count("Driven->IsChannellingItsOwnAttack()") == 1
