"""The skill-use slow: 30% less movement speed while a skill is in use.

WHY THIS EXISTS. The owner's ruling of 2026-12-06, through the coordinating session: "50% (Recommended)" less movement
speed while a skill is in use, as one named constant, made 30% later the same day ("Also, let's adjust the movespeed
penalty while attacking to a 30% penalty instead of 50"); pressing a movement skill ends a lasting use's slow while the use
goes on; the Ravager keystone Unstoppable removes it while an enemy is within 4 m. The slow is a final multiplier,
applied after movement speed increases, and attack speed only shortens the slowed time. Auras, supports, movement skills
and minions do not slow, and nor do a self buff, a summon or a deployable, not even for their swing (the owner's answer on
issue #3197, "Yes, none of them slow (Recommended)"). What keeps pace with the player reads its speed without the slow.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the `Cataclysm.SkillUseSlow.` automation tests
never run on a pull request. These checks hold the wiring those tests measure.

WHAT IS CHECKED:

  1. the share is one constant of 0.7, the design document's slowed speed is that share of its speed, and the
     player's speed is written through one writer that applies it last;
  2. that writer is given the Unstoppable stat's answer, and never the immunity to Slow;
  3. a press, not a free start, begins the slow or, for a movement skill, ends it, after the swing's clip is chosen;
  4. the slots that slow are the basic attack, Heavy, Special and Ultimate, and an aura, a movement skill, a self buff,
     a summon or a deployable never does;
  5. the swing's time is the time between swings, and a projectile's act ends when its shots leave; a player's own
     throw's whole use ends there too, unless its own text makes it wait (the owner, 2026-12-30);
  6. the slow is held a named grace of 0.05 s past the swing, so a held basic attack never reads the whole speed;
  7. what keeps pace with the player reads its speed without the slow.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DESIGN = REPO_ROOT / "docs" / "Cataclysm_GDD_v2.md"
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
PLAYER_H = SOURCE / "Character" / "CataclysmPlayerCharacter.h"
PLAYER_CPP = SOURCE / "Character" / "CataclysmPlayerCharacter.cpp"
TEMPLATE_H = SOURCE / "AbilitySystem" / "CataclysmSkillTemplate.h"
TEMPLATE_CPP = SOURCE / "AbilitySystem" / "CataclysmSkillTemplate.cpp"
SHAPES_CPP = SOURCE / "AbilitySystem" / "CataclysmSkillTemplates.cpp"


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def squeeze(text: str) -> str:
    """Whitespace runs as one space, so a wrapped call reads as one line."""
    return re.sub(r"\s+", " ", text)


def body(text: str, signature: str, where: str) -> str:
    """The braces-matched body of the function whose signature opens at `signature`."""
    start = text.find(signature)
    assert start != -1, f"{where} no longer defines {signature!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[opening:index + 1]
    raise AssertionError(f"{signature!r} in {where} is not closed")


def test_the_share_is_one_constant_of_seven_tenths() -> None:
    found = re.findall(r"\bSkillUseMovementSpeedShare\s*=\s*([0-9.]+)f\s*;", code(PLAYER_H))
    assert found == ["0.7"], f"SkillUseMovementSpeedShare should be stated once, as 0.7f: found {found}"


def test_the_design_documents_slowed_speed_is_the_constants_share_of_its_speed() -> None:
    """The design document's paragraph on the slow states a percentage and a slowed speed. Both must be what the
    constant gives: the percentage is 100 times one less the share, and the slowed speed is the stated speed times the
    share, ROUNDED TO TWO DECIMAL PLACES, the places the document states it to (5.92 x 0.7 = 4.144, stated 4.14)."""
    design = DESIGN.read_text(encoding="utf-8")
    start = design.find("**Using a skill slows your movement speed by ")
    assert start != -1, "the design document no longer has its paragraph on the skill-use slow"
    paragraph = design[start:design.index("\n", start)]
    share = float(re.findall(r"\bSkillUseMovementSpeedShare\s*=\s*([0-9.]+)f\s*;", code(PLAYER_H))[0])

    percent = re.match(r"\*\*Using a skill slows your movement speed by (\d+)% ", paragraph)
    assert percent and int(percent.group(1)) == round((1.0 - share) * 100), (
        f"the document says {percent and percent.group(1)}% less; the constant {share} is {round((1.0 - share) * 100)}%")
    speeds = re.search(r"At (\d+\.\d\d) m/s that is (\d+\.\d\d) m/s\.", paragraph)
    assert speeds, "the paragraph no longer states the slowed speed as 'At <speed> m/s that is <slowed> m/s.'"
    speed, slowed = float(speeds.group(1)), speeds.group(2)
    assert f"{speed * share:.2f}" == slowed, (
        f"the document states {slowed} m/s at {speed} m/s; the constant {share} gives {speed * share:.2f}")


def test_every_write_of_the_walking_speed_goes_through_the_writer_that_applies_the_slow_last() -> None:
    refresh = body(code(PLAYER_CPP), "void ACataclysmPlayerCharacter::RefreshMovementSpeed()", "the player")
    assert "ApplyMovementSpeed(" not in refresh, (
        "RefreshMovementSpeed writes a speed with ApplyMovementSpeed, which skips the skill-use slow")
    writes = refresh.count("ApplyWalkSpeedWithTheSkillUseSlow(")
    returns = refresh.count("return;")
    # One write before each return that ends a path, and the last write at the function's end. The first return is the
    # one for no ability system at all, which writes nothing.
    assert writes == returns, f"{writes} writes for {returns} returns: a path through RefreshMovementSpeed writes no speed"

    writer = squeeze(body(code(PLAYER_CPP), "void ACataclysmPlayerCharacter::ApplyWalkSpeedWithTheSkillUseSlow(",
                          "the player"))
    assert "IsSlowedBySkillUse()" in writer, "the writer no longer asks whether a use is slowing the player"
    # THE CONSTANT'S SHARE, OR SINCE 2026-12-21 THE ONE A HELD SWING STATES IN ITS PLACE (Backswing's skill enchantment,
    # DEM-GS-H-2: "You can walk at 30% speed while holding Backswing").
    assert "Share = SkillUseMovementSpeedShare;" in writer, "a use that slows the player no longer leaves the constant's share"
    assert "ApplyMovementSpeed(MetresPerSecond * Share);" in writer, (
        "the writer no longer multiplies the speed it was given, which already holds every increase, by the share")


def test_unstoppable_removes_the_slow_and_an_immunity_to_slow_does_not() -> None:
    refresh = squeeze(body(code(PLAYER_CPP), "void ACataclysmPlayerCharacter::RefreshMovementSpeed()", "the player"))
    removed = re.search(r"const bool bSkillUseSlowRemoved = ([^;]*);", refresh)
    assert removed, "RefreshMovementSpeed no longer says when the skill-use slow is removed"
    assert removed.group(1).strip() == "Suppressed > 0.0f", (
        f"the skill-use slow is removed when {removed.group(1)!r}; ruled: only while "
        "movement_speed_reduction_suppressed is above nought (Unstoppable), never for an immunity to Slow")
    # Every write after the stat is read passes the stat's answer, not a literal and not the immunity.
    tail = refresh[refresh.index("const bool bSkillUseSlowRemoved"):]
    for call in re.findall(r"ApplyWalkSpeedWithTheSkillUseSlow\(([^;]*)\);", tail):
        assert call.rstrip(")").split(",")[-1].strip() == "bSkillUseSlowRemoved", (
            f"a write passes {call!r} rather than bSkillUseSlowRemoved")


def test_a_press_begins_the_slow_or_for_a_movement_skill_ends_it_after_the_clip_is_chosen() -> None:
    commit = squeeze(body(code(TEMPLATE_CPP), "bool UCataclysmSkillTemplate::CommitAndBegin(", "the skill template"))
    clip = commit.find("Character->PlayAttackAnimation();")
    gate = commit.find("if (!bFreeRepeat) { if (IsAMovementSkill())")
    assert clip != -1 and gate != -1, "CommitAndBegin no longer plays the clip, or no longer gates the slow on a press"
    assert clip < gate, "the slow begins before the swing's clip is chosen, so its time is the last swing's"
    branch = commit[gate:]
    ends = branch.find("->EndTheSkillUseSlow();")
    begins = branch.find("else if (SlowsWhileInUse()) { BeginTheUseSlow(); }")
    assert -1 not in (ends, begins) and ends < begins, (
        "a movement skill's press must end the slow, and only another press that slows begins it")


def test_the_four_slots_slow_and_an_aura_or_a_movement_skill_never_does() -> None:
    slows = squeeze(body(code(TEMPLATE_CPP), "bool UCataclysmSkillTemplate::SlowsWhileInUse()", "the skill template"))
    exempt = re.search(r"if \(IsAMovementSkill\(\)((?: \|\| Kind == ECataclysmSkillShape::\w+)+)\) \{ return false; \}", slows)
    assert exempt, "SlowsWhileInUse no longer answers no first for a movement skill and the exempt shapes"
    shapes = set(re.findall(r"ECataclysmSkillShape::(\w+)", exempt.group(1)))
    # The owner's answer on issue #3197, 2026-12-06: "Yes, none of them slow (Recommended)", for a gadget, a summon and a
    # self buff. An aura was exempt before.
    assert shapes == {"Aura", "SelfBuff", "Summon", "Deployable"}, f"the shapes that never slow are {sorted(shapes)}"
    # AND NO SKILL THAT PLACES OR LEAVES A TRAP, whatever its shape, asked before the slot is: the owner's approval of
    # 2026-12-21 of the Saboteur's changes, question 2, "No, none of them".
    trap = slows.find("if (Params.bPlacesTrap || Params.LeavesATrap()) { return false; }")
    assert exempt.end() <= trap < slows.index("ECataclysmAbilitySlot::"), (
        "a skill that places or leaves a trap must be let off before the slot is asked")
    named = set(re.findall(r"ECataclysmAbilitySlot::(\w+)", slows))
    assert named == {"BasicAttack", "Heavy", "Special", "Ultimate"}, f"the slots that slow are {sorted(named)}"
    movement = squeeze(body(code(TEMPLATE_CPP), "bool UCataclysmSkillTemplate::IsAMovementSkill()", "the template"))
    assert ("Shape() == ECataclysmSkillShape::Movement || GetDesignedSlot() == ECataclysmAbilitySlot::Movement"
            in movement), "a movement skill is one by its shape or by its slot"


def test_a_projectile_skills_act_ends_when_its_shots_leave() -> None:
    swing = squeeze(body(code(TEMPLATE_CPP), "float UCataclysmSkillTemplate::SecondsOfTheWholeSwing()", "the template"))
    # ASKED WITH THE SKILL'S OWN TAGS since 2026-12-14 (attack speed's intervals, docs/DECISIONS.md).
    assert "UCataclysmBasicAttack::SecondsBetweenSwingsForTags(Mine, SkillTagsForStats())" in swing, (
        "the swing's time is no longer the time between swings that attack speed sets for this skill's tags")

    activate = code(SHAPES_CPP)
    release = activate[activate.index("void UCataclysmProjectileSkill::ActivateAbility("):]
    # THE DELAY IS CHOSEN AFTER THE RELEASE IS NAMED, since 2026-12-14: a row may fire the shot straight up to fall where
    # its caster stood (WAR-2HXB-U-5), and its seconds replace the row's `CastDelay`.
    release = release[:release.index("const bool bFallsWhereCast = LandsWhereCastAfterSeconds > 0.0f;")]
    # ONE THING MAY FOLLOW, since 2026-12-21: a ranged basic attack's whole use ends there too, so the next swing waits for
    # the weapon's interval and for no flight. SINCE 2026-12-23 THE USE OF A SKILL WHOSE SHOT HANGS BEFORE IT BURSTS (Dark
    # Star's skill enchantment), so that the player may act while it hangs. AND SINCE 2026-12-30 THE USE OF EVERY THROW OF A
    # PLAYER'S OWN, by the owner's rule that a skill can be used again when its own swing is over: each shot is told that
    # its use is over, and nothing else is done between.
    ends = ("NoteTheActIsOver(); const bool bItsShotHangs = !bFreeRepeat && InFlight && InFlight->HangsForSeconds > 0.0f; "
            "if (UseEndsAsItsShotsLeave() || bItsShotHangs) { "
            "for (const TWeakObjectPtr<ACataclysmProjectile>& Each : FiredThisUse) { "
            "if (ACataclysmProjectile* Shot = Each.Get()) { Shot->bItsUseIsOver = true; } } "
            "InFlight = nullptr; AlsoInFlight.Reset(); "
            "EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false); } };")
    assert squeeze(release).rstrip().endswith(ends), (
        "a projectile skill no longer ends its act when the last shot of a use leaves, or something other than the end of "
        "a use that is over as its shots leave, or of one whose shot hangs, follows it")


def a_players_throw_ends_as_its_shots_leave(shapes: str) -> str:
    """Empty when `shapes`, the templates' source without comments, ends a player's own throw as its shots leave; else why not."""
    ends = squeeze(body(shapes, "bool UCataclysmProjectileSkill::UseEndsAsItsShotsLeave()", "the templates"))
    if "if (bFreeRepeat) { return false; }" not in ends:
        return "a use started in the user's name must keep the old end: its ability is removed as its use ends"
    if "if (GetDesignedSlot() == ECataclysmAbilitySlot::BasicAttack) { return true; }" not in ends:
        return "the basic attack's use no longer ends as its shots leave (2026-12-21)"
    if not ends.rstrip(" }").endswith("return IsAPlayersOwnUse() && !WaitsForWhatItThrew();"):
        return "a player's own throw of another slot waits for what it threw, or a creature's no longer does"
    if "WaitsForWhatItThrew" not in shapes.replace("bool UCataclysmProjectileSkill::WaitsForWhatItThrew()", ""):
        return "nothing asks which throws wait"
    waits = squeeze(body(shapes, "bool UCataclysmProjectileSkill::WaitsForWhatItThrew()", "the templates"))
    asked = set(re.findall(r"\b(\w+)\(\)", waits)) | set(re.findall(r"\.(b\w+)", waits))
    if asked != {"RecastGoesToIt", "StaysSeconds", "CarriesYouWithRows", "ParamsNow", "bDisarmsUntilRecalled"}:
        return f"the throws that wait for what they threw are no longer the four whose own text says so: {sorted(asked)}"
    return ""


def test_a_players_own_throw_ends_as_its_shots_leave_unless_its_own_text_waits() -> None:
    """The owner, 2026-12-30: a skill can be used again when its own swing is over, whatever it threw still does. The four
    that wait are the rows whose text gives the second press a meaning or takes the weapon away (docs/DECISIONS.md)."""
    wrong = a_players_throw_ends_as_its_shots_leave(code(SHAPES_CPP))
    assert not wrong, wrong


def test_the_slow_is_held_a_named_grace_past_the_swing() -> None:
    """The coordinating session's ruling of 2026-12-06: a named grace of 0.05 s on the slow's swing timer, so a held
    basic attack, asked for again on the frame after its last swing's time, never reads the whole speed between swings."""
    found = re.findall(r"\bSkillUseSlowGraceSeconds\s*=\s*([0-9.]+)f\s*;", code(TEMPLATE_H))
    assert found == ["0.05"], f"SkillUseSlowGraceSeconds should be stated once, as 0.05f: found {found}"
    begin = squeeze(body(code(TEMPLATE_CPP), "void UCataclysmSkillTemplate::BeginTheUseSlow()", "the template"))
    assert "const float Seconds = Swing + SkillUseSlowGraceSeconds;" in begin, (
        "the slow's swing timer is no longer set for the swing's time and the grace")
    # The comment naming bLoop is stripped with the others, so the timer's call reads "}), Seconds, false);".
    assert "SetTimer(SlowSwingTimer," in begin and "}), Seconds, false);" in begin, (
        "the slow's swing timer is no longer set for Seconds, the swing and the grace")


def test_what_keeps_pace_with_the_player_reads_its_speed_without_the_slow() -> None:
    sites = {
        SOURCE / "AbilitySystem" / "CataclysmCommand.cpp": "float UCataclysmCommand::CommandedWalkSpeedCmPerSecond(",
        SOURCE / "AbilitySystem" / "CataclysmGroundZone.cpp": "float ACataclysmGroundZone::WalkSpeedOf(",
        SOURCE / "AbilitySystem" / "CataclysmMinion.cpp": "bool ACataclysmMinion::WalkAfterSummoner(",
        SOURCE / "Character" / "CataclysmEnemyController.cpp": "bool ACataclysmEnemyController::IsCommanderTravelling(",
        SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp": "void ACataclysmDungeonGameMode::StepTheReapersWalk(",
    }
    for path, signature in sites.items():
        found = squeeze(body(code(path), signature, path.name))
        assert "WalkSpeedToKeepPaceWith" in found, f"{signature} no longer reads the speed without the skill-use slow"
        assert "MaxWalkSpeed" not in found, f"{signature} reads a MaxWalkSpeed, which holds the skill-use slow"

    images = code(SOURCE / "AbilitySystem" / "CataclysmShadowImages.cpp")
    assert "ACataclysmCharacterBase::WalkSpeedToKeepPaceWithCmOf(Player)" in images
    assert "Moves->MaxWalkSpeed" not in images, "a Shadow image walks at its maker's slowed speed"

    guide = squeeze(body(code(SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp"),
                         "void ACataclysmDungeonGameMode::StepDemonicGuide(", "CataclysmDungeonGameMode.cpp"))
    assert ("Guide->SetGuideWalkSpeed(Player->WalkSpeedToKeepPaceWithCm() * Effects::DemonicGuideWalkShareOfPlayer)"
            in guide), "the Demonic Guide no longer walks at its share of the player's speed without the slow"


def test_what_predicts_where_the_player_will_be_still_reads_the_real_speed() -> None:
    """THE CONTROL for the check above. Whether a player is moving, for leading its minions, is a reading of where it
    is going, and a slowed player walking at its whole slowed speed is moving."""
    lead = squeeze(body(code(SOURCE / "Character" / "CataclysmEnemyController.cpp"),
                        "bool ACataclysmEnemyController::IsCommanderMovingForTheLead(", "the enemy controller"))
    assert "Movement->Velocity.Size2D() > LeadMovingShare() * Movement->MaxWalkSpeed" in lead
