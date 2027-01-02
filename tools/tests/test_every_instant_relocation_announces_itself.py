"""Every instant relocation in the game announces itself to the movement sampler (#2388).

Nothing in the game called `NoteRelocatedInstantly` until issue #2388, so every
teleport was counted as ground walked. Twenty-four calls in twenty-one functions now make
it, through `UCataclysmMovement::NoteRelocatedInstantly`, and three moves of the
library make it themselves. Eight of the first nineteen had no
Unreal test of their own, by the coordinating session's ruling of 2026-10-24:
the shared helper is the tested part. This file is what notices one of them
stopping, and it is text and not a run, so it says only that the call is in the
function, not that it is reached.

COMMENTS ARE REMOVED BY TRACKING `/* */`, `//` AND STRING LITERALS, not by line
prefix: a line of code that begins with `*` is not a comment, and the call can
follow code on the same line. An apostrophe after a letter or digit is a C++
digit separator and not a character literal.

A STEP OF A MOVEMENT IS NOT A TELEPORT (2026-12-24), and the second half of this file says which function is which. A
move made with `ETeleportType::TeleportPhysics`, or by `TeleportTo`, tells the renderer that nothing moved in that frame
(`UPrimitiveComponent::OnUpdateTransform`, `USkinnedMeshComponent::OnUpdateTransform`). That is right for a jump from
place to place. Made in every frame of a movement, the body is drawn grainy and without motion blur the whole way: seen
on creatures climbing out of the ground. A function with a new teleport is named by a test until somebody has said here
that it is a jump.
"""

from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
CALL = "UCataclysmMovement::NoteRelocatedInstantly("

#: (file under game/Source/Cataclysm, the function's signature as it opens, how many calls it makes)
SITES = (
    # AND A THIRD SINCE GRAVE SWAP (the Death line's finishing slice B, 2026-11-26): the minion it trades with.
    # AND A FOURTH SINCE PALE STRIDE'S SWAP (DTH-SW-M-5, 2026-12-14): the enemy it trades places with. Its Unreal test
    # checks where both end (Cataclysm.DeathDelivery.).
    ("AbilitySystem/CataclysmSkillTemplates.cpp", "void UCataclysmMovementSkill::ActivateAbility(", 4),
    # AND GRAVE RETURN CARRYING ENEMIES TO ITS MARK (DTH-WND-M-6, 2026-12-14). Its Unreal test checks where they end
    # (Cataclysm.DeathDelivery.).
    ("AbilitySystem/CataclysmSkillTemplates.cpp", "void UCataclysmMovementSkill::CarryEnemiesTo(", 1),
    # AND THE SAME ENEMIES PUT BACK WHEN A WALL STOPPED THE MOVE SHORT, before they are carried to where it ended
    # (2026-12-21). Its Unreal test checks where they end (Cataclysm.MoveStoppedByAWall.).
    ("AbilitySystem/CataclysmSkillTemplates.cpp", "void UCataclysmMovementSkill::PutTheCarriedBack(", 1),
    ("AbilitySystem/CataclysmSkillTemplates.cpp", "void UCataclysmMovementSkill::FlickerOnce(", 1),
    # AND UNDER ITS SKIN (2026-12-22): the character put where the enemy it is inside stands, and out behind it. Its
    # Unreal tests check where it stands while inside and where it comes out (Cataclysm.VoidDagger.).
    ("AbilitySystem/CataclysmSkillTemplates.cpp", "void UCataclysmMovementSkill::FollowTheHost(", 1),
    ("AbilitySystem/CataclysmSkillTemplates.cpp", "void UCataclysmMovementSkill::LeaveTheHost(", 1),
    # AND TRADE PLACES BACK AGAIN, both who trade (2026-12-23), AND FOLD SPACE'S TWO PLACES, each enemy put in the other
    # (2026-12-23). Their Unreal tests check where everyone ends (Cataclysm.VoidHeldEnchantment.).
    ("AbilitySystem/CataclysmSkillTemplates.cpp", "void UCataclysmMovementSkill::TradeBack(", 2),
    ("AbilitySystem/CataclysmSkillTemplates.cpp", "void UCataclysmMovementSkill::ChangeTheTwoPlaces(", 1),
    # AND VEILSTEP'S CHAIN, each step behind the next enemy (DTH-DAG-M-6, 2026-12-13). Its Unreal test checks where the
    # chain ends (Cataclysm.VeilstepChain.).
    ("AbilitySystem/CataclysmSkillTemplates.cpp", "void UCataclysmMovementSkill::ChainOnce(", 1),
    # AND WRAITH KNIFE'S PRESS THAT GOES TO THE KNIFE (DTH-DAG-S-2, 2026-12-14). Its Unreal test checks where the
    # thrower ends (Cataclysm.DeathDelivery.).
    ("AbilitySystem/CataclysmSkillTemplates.cpp", "bool UCataclysmProjectileSkill::GoToTheShot(", 1),
    # AND SMOKE BOMB'S BLINK INTO ITS THROWN CLOUD (WAR-DAG-P-4, 2026-12-10), AND UNBROKEN'S LEAP (DEM-GS-P-6,
    # 2026-12-16): both go through the one helper `ActivateAbility` calls, which moved the call out of `ActivateAbility`.
    # Its Unreal test checks where Unbroken ends (Cataclysm.DemonicDelivery.).
    ("AbilitySystem/CataclysmSkillTemplates.cpp", "void UCataclysmSelfBuffSkill::BlinkTheCasterTo(", 1),
    # AND QUARRY BRINGING THE CASTER'S CREATURES TO ITS MARK (DEM-STF-P-1, 2026-12-18). Its Unreal test checks where
    # they end (Cataclysm.DemonicDeliveryB3.).
    ("AbilitySystem/CataclysmSkillTemplates.cpp", "int32 UCataclysmDebuffSkill::BringCommandedTo(", 1),
    ("Character/CataclysmEnemyModifiers.cpp", "bool UCataclysmEnemyModifiers::PhaseStep(", 1),
    # MOVED FROM BringFollowersTo, WHICH NOW CALLS IT, by issue #3024 (2026-12-03): the placement is its own function so
    # a test on a floor with a navigation mesh can call it.
    ("Dungeon/CataclysmDungeonGameMode.cpp", "int32 ACataclysmDungeonGameMode::PlaceFollowersAround(", 1),
    ("Dungeon/CataclysmDungeonGameMode.cpp", "bool ACataclysmDungeonGameMode::PlaceAtEntrance(", 1),
    ("Dungeon/CataclysmDungeonGameMode.cpp", "void ACataclysmDungeonGameMode::StepRealityRifts(", 1),
    ("Dungeon/CataclysmDungeonGameMode.cpp", "void ACataclysmDungeonGameMode::StepTheRealityChamber(", 1),
    ("Character/CataclysmPlayerCharacter.cpp", "void ACataclysmPlayerCharacter::Revive(", 1),
    ("Save/CataclysmSaveApply.cpp", "bool FCataclysmSaveApply::PlacementInto(", 1),
    # Renamed from MoveSkillGadgetTo by V5g (2026-11-25), which moves any gadget with it.
    ("AbilitySystem/CataclysmMinion.cpp", "void ACataclysmMinion::MoveGadgetTo(", 1),
    # War creatures slice 1b (2026-12-10): the Diver lands its dive and the Centurion appears at its sword. Each has
    # an Unreal test that checks where it arrives (Cataclysm.Diver., Cataclysm.Centurion.).
    ("Character/CataclysmDiverCharacter.cpp", "void ACataclysmDiverCharacter::LandTheDive(", 1),
    ("Character/CataclysmCenturionCharacter.cpp", "void ACataclysmCenturionCharacter::ReturnToTheSword(", 1),
    # AND THE SPLINTERER, out of its second tear (2026-12-24). Its Unreal test checks where it comes out (Cataclysm.Splinterer.).
    ("Character/CataclysmSplintererCharacter.cpp", "void ACataclysmSplintererCharacter::ComeOut(", 1),
    # AND THE UNBURIED, who comes up beside whom it wants (2026-12-24). Its Unreal test checks where (Cataclysm.Unburied.).
    ("Character/CataclysmUnburiedCharacter.cpp", "void ACataclysmUnburiedCharacter::StandAt(", 1),
    # AND THE CHAMPION, who appears at his first sword and runs to his second (2026-12-23). Its Unreal test checks where he
    # starts and ends (Cataclysm.FloorBosses.).
    ("Character/CataclysmChampionCharacter.cpp", "void ACataclysmChampionCharacter::RunBetweenTheSwords(", 1),
    # THE FRAME BENCHMARK STANDING ITS CHARACTER WHERE THE MOST CREATURES ARE (#3032, 2026-12-21). Development builds
    # only, and only with its command-line switch. No Unreal test: the run itself needs a game that draws.
    ("Dungeon/CataclysmFrameBenchmark.cpp", "bool Begin(", 1),
    # THE FILM OF FIVE SKILLS PUTTING ITS CHARACTER IN PLACE for each take (2026-12-22). The same: a switch, no Unreal test.
    ("AbilitySystem/CataclysmSkillFilm.cpp", "bool Stage(", 1),
    # The film of a creature's movements puts the player on its mark before each take. A tool, never in play.
    ("Character/CataclysmBodyFilm.cpp", "void PutPlayer(", 1),
    # AND THE MAW'S FIRST BITE, which puts the character where what it ate stood (2026-12-22). Its Unreal test checks where
    # the character ends (Cataclysm.MawBelly.).
    ("AbilitySystem/CataclysmEating.cpp", "void UCataclysmEating::MoveToWhatWasEaten(", 1),
)

#: The library's own moves that announce themselves, so that no caller does. Cut and Run, Thousand Cuts and the Lunge
#: enchantment go by the second, and Emberpierce's step behind the next enemy (DEM-DAG-H-2) by the third, 2026-12-21.
LIBRARY_SITES = ("void UCataclysmMovement::PlaceBeside(", "bool UCataclysmMovement::PlaceBesideInSight(",
                 "bool UCataclysmMovement::PlaceBehindInSight(")

#: The random teleport when hit calls the component's own function, not the library's.
COMPONENT_SITE = ("AbilitySystem/CataclysmAbilitySystemComponent.cpp",
                  "bool UCataclysmAbilitySystemComponent::TeleportTheWearerRandomly(",
                  "NoteRelocatedInstantly(Self->GetActorLocation() - From);")


def without_comments(text: str) -> str:
    """The text with every comment removed and every string literal emptied."""
    out = []
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        two = text[i:i + 2]
        if two == "//":
            while i < n and text[i] != "\n":
                i += 1
        elif two == "/*":
            end = text.find("*/", i + 2)
            i = n if end < 0 else end + 2
            out.append(" ")
        elif c == "'" and i > 0 and text[i - 1].isalnum():
            # A DIGIT SEPARATOR, `1'200.0f`, and not the start of a character literal.
            out.append(c)
            i += 1
        elif c in "\"'":
            quote = c
            out.append(quote)
            i += 1
            while i < n and text[i] != quote:
                i += 2 if text[i] == "\\" else 1
            out.append(quote)
            i += 1
        else:
            out.append(c)
            i += 1
    return "".join(out)


def body_of(code: str, signature: str) -> str:
    """The braces-matched body of the one function `signature` opens."""
    assert code.count(signature) == 1, f"{signature} is not defined exactly once"
    start = code.index("{", code.index(signature))
    depth = 0
    for i in range(start, len(code)):
        depth += {"{": 1, "}": -1}.get(code[i], 0)
        if depth == 0:
            return code[start:i + 1]
    raise AssertionError(f"{signature} has no closing brace")


def calls_in(path: pathlib.Path, signature: str, call: str = CALL) -> int:
    return body_of(without_comments(path.read_text(encoding="utf-8")), signature).count(call)


@pytest.mark.parametrize("relative, signature, expected", SITES, ids=[s[1] for s in SITES])
def test_each_instant_relocation_announces_itself(relative, signature, expected):
    found = calls_in(SOURCE / relative, signature)
    assert found == expected, (
        f"{signature} in {relative} calls {CALL} {found} times, not {expected}. Each instant relocation tells "
        "the movement sampler so, or the sampler counts it as ground walked. Issue #2388")


@pytest.mark.parametrize("signature", LIBRARY_SITES)
def test_each_move_of_the_library_that_no_caller_announces_does_so_itself(signature):
    path = SOURCE / "AbilitySystem" / "CataclysmMovement.cpp"
    assert calls_in(path, signature, "NoteRelocatedInstantly(Mover, From);") == 1, (
        f"{signature} no longer tells the movement sampler, and its callers rely on it to. Issue #2388")


def test_the_random_teleport_announces_itself_through_the_component():
    relative, signature, call = COMPONENT_SITE
    assert calls_in(SOURCE / relative, signature, call) == 1, (
        f"{signature} no longer calls {call}. Issue #2388")


def test_every_call_is_listed_and_none_elsewhere():
    """THE CONTROL ON THE LIST: every library call in the game is one of the thirty-three, so a new relocation that
    announces itself is added here, and the count above is not satisfied by calls this file does not name."""
    listed = sum(expected for _, _, expected in SITES)
    assert listed == 33
    found = 0
    for path in SOURCE.rglob("*.cpp"):
        if "Tests" in path.parts or path.name == "CataclysmMovement.cpp":
            continue
        found += without_comments(path.read_text(encoding="utf-8")).count(CALL)
    assert found == listed, (
        f"the game calls {CALL} {found} times outside the tests and the library, and this file lists {listed}")


def test_the_comment_stripper_keeps_code_and_drops_comments():
    """THE CONTROL ON THE STRIPPER: a call in a comment is not counted, a call after code on a line is, and a line
    of code opening with `*` is kept."""
    text = ("void F()\n{\n\t// " + CALL + "A, B);\n\t/* " + CALL + "A, B); */\n\tint X = 1; " + CALL
            + "A, B);\n\t*Ptr = 2; " + CALL + "C, D);\n\tconst TCHAR* S = TEXT(\"" + CALL + "\");\n}\n")
    assert body_of(without_comments(text), "void F(").count(CALL) == 2


# A STEP OF A MOVEMENT IS NOT A TELEPORT.

#: What teleports a body: the engine's flag, or its own function, which uses the flag.
TELEPORT = re.compile(r"ETeleportType::TeleportPhysics|(?<!\w)TeleportTo\(")

#: What films, photographs and measures the game. It sets its scene in one frame, and nobody plays it.
NOT_PLAYED = re.compile(r"(Shots|Film|Benchmark)\.cpp$")

#: Each moves somebody ONCE for one cause: from place to place, or out of a body, a wall or a depth it ended in.
JUMPS = frozenset({
    "ACataclysmCenturionCharacter::ReturnToTheSword",
    "ACataclysmSplintererCharacter::ComeOut",
    "ACataclysmUnburiedCharacter::StandAt",
    "ACataclysmChampionCharacter::RunBetweenTheSwords",
    "ACataclysmDiverCharacter::LandTheDive",
    "ACataclysmDungeonGameMode::MovePhylacteryRevived",
    "ACataclysmDungeonGameMode::PlaceAtEntrance",
    "ACataclysmDungeonGameMode::PlaceFollowersAround",
    "ACataclysmDungeonGameMode::StepRealityRifts",
    "ACataclysmDungeonGameMode::StepTheRealityChamber",
    "ACataclysmEnemyCharacter::BeginPlay",
    # Who climbs out of a coffin is put beside it in the frame they are made in.
    "ACataclysmGravesCoffin::Open",
    "ACataclysmEnemyCharacter::BeginTheClimb",
    "ACataclysmEnemyCharacter::EndTheClimb",
    "ACataclysmFloorSourceCharacter::BeginPlay",
    "ACataclysmMinion::MoveGadgetTo",
    "ACataclysmMinion::StepOutOfBodiesAfterACharge",
    "ACataclysmPlayerCharacter::Revive",
    "ACataclysmTerrain::SetBesideTheWall",
    # A siege weapon is put on the floor in the frame it is made.
    "ACataclysmSiegeWeaponCharacter::Raise",
    "ACataclysmVillageGround::Open",
    "ACataclysmVoidNexusCharacter::RaiseTheVoidlings",
    # A Kingsfall nobody wound up: he is on the stone at once. His leap itself is in STEPS.
    "ACataclysmWarlordCharacter::UseEnemyAbility",
    "FCataclysmSaveApply::PlacementInto",
    "StandBeside",
    "StandFacing",
    "UCataclysmAbilitySystemComponent::TeleportTheWearerRandomly",
    "UCataclysmDebuffSkill::BringCommandedTo",
    "UCataclysmDeployableSkill::DeployOne",
    "UCataclysmEating::MoveToWhatWasEaten",
    "UCataclysmMovement::BlinkThroughEnemiesAutomatically",
    "UCataclysmMovement::BringBackFromWhereItMayNotEnd",
    "UCataclysmMovement::LeapWithoutSticking",
    "UCataclysmMovement::NoteRelocatedInstantly",
    "UCataclysmMovement::PlaceBesideInSight",
    "UCataclysmMovement::StepOutOfEnemies",
    "UCataclysmMovementSkill::ActivateAbility",
    "UCataclysmMovementSkill::CarryEnemiesTo",
    "UCataclysmMovementSkill::ChangeTheTwoPlaces",
    "UCataclysmMovementSkill::LeapBack",
    "UCataclysmMovementSkill::PutTheCarriedBack",
    "UCataclysmMovementSkill::TradeBack",
    "UCataclysmProjectileSkill::GoToTheShot",
    # Only the step beside a body the carried enemy ended inside of. The pull itself goes by `MoveWithoutSticking`.
    "UCataclysmSkillTemplate::ApplyForcedMovementTo",
})

#: Each runs again and again and teleports all the same, WITH THE REASON WHY NOBODY SEES IT.
TELEPORT_AGAIN_AND_AGAIN = {
    "ACataclysmDeviceWire::Span":
        "its material is translucent and writes no movement, so the renderer is told nothing either way",
    "ACataclysmMinion::KeepOnItsWearer":
        "the model of a worn trap hangs on the player's own hips and moves with them",
    "ACataclysmMinion::StandGadgetOnTheFloor":
        "once when a gadget is placed; with bWalking, which is every frame of a following gadget's walk, it does not",
    "UCataclysmMovementSkill::FollowTheHost":
        "the character is hidden for the whole stay inside an enemy",
}

#: The steps of movements that go on over several frames. NONE OF THEM TELEPORTS.
STEPS = (
    ("AbilitySystem/CataclysmMinion.cpp", "void ACataclysmMinion::StepMinionCharge("),
    ("AbilitySystem/CataclysmMinion.cpp", "bool ACataclysmMinion::WalkAfterSummoner("),
    ("AbilitySystem/CataclysmMinion.cpp", "bool ACataclysmMinion::CreepTowardNearestEnemy("),
    ("AbilitySystem/CataclysmMovement.cpp", "bool UCataclysmMovement::MoveWithoutSticking("),
    ("AbilitySystem/CataclysmProjectile.cpp", "void ACataclysmProjectile::CarryBy("),
    ("AbilitySystem/CataclysmSkillEffects.cpp", "bool UCataclysmSkillEffects::MoveSteadily("),
    ("Character/CataclysmAbominationBody.cpp", "bool ACataclysmAbominationBodyCharacter::StepTheRun("),
    ("Character/CataclysmEnemyCharacter.cpp", "void ACataclysmEnemyCharacter::StepTheClimb("),
    ("Character/CataclysmEventHorizon.cpp", "bool ACataclysmEventHorizon::Step("),
    ("Character/CataclysmGraveGatekeeperCharacter.cpp", "void ACataclysmGraveGatekeeperCharacter::StepTheHarvest("),
    ("Character/CataclysmPsykerCharacter.cpp", "void ACataclysmPsykerCharacter::StepTheJump("),
    ("Character/CataclysmWarlordCharacter.cpp", "void ACataclysmWarlordCharacter::PlaceOnTheLeap("),
    ("Character/CataclysmWarlordCharacter.cpp", "void ACataclysmWarlordCharacter::StepTheKingsfall("),
    ("Character/CataclysmWarlordCharacter.cpp", "void ACataclysmWarlordCharacter::StepTheMakeWay("),
    ("Character/CataclysmWarlordCharacter.cpp", "void ACataclysmWarlordCharacter::StepTheReforging("),
    ("Dungeon/CataclysmFunerealProcession.cpp", "void ACataclysmFunerealProcession::DrawTheCoffin("),
    ("Dungeon/CataclysmGraveSoulShard.cpp", "void ACataclysmGraveSoulShard::Step("),
    ("Dungeon/CataclysmSoulEmber.cpp", "void ACataclysmSoulEmber::PlaceAt("),
)

#: What moves a body: a location set, an offset, the movement component, or the one function of the Warlord's leaps.
MOVES = re.compile(r"\b(SetActorLocation|MoveWithoutSticking|SafeMoveUpdatedComponent|PlaceOnTheLeap)\(")


def functions_that_teleport(code: str) -> set[str]:
    """The function round each teleport in `code`, comments removed: the last line before it that begins in the first
    column and opens a bracket. A teleport inside an indented function is reported with its line."""
    found = set()
    for teleport in TELEPORT.finditer(code):
        opened = [m.group(1) for m in re.finditer(r"^(?![ \t#}{]).*?([\w:~]+)\(", code[:teleport.start()], re.M)]
        found.add(opened[-1] if opened else f"line {code.count(chr(10), 0, teleport.start()) + 1}, no function found")
    return found


def test_every_teleport_is_a_jump_or_says_why_it_is_not_seen():
    found = set()
    for path in SOURCE.rglob("*"):
        if path.suffix in (".cpp", ".h") and "Tests" not in path.parts and not NOT_PLAYED.search(path.name):
            found |= functions_that_teleport(without_comments(path.read_text(encoding="utf-8")))
    known = JUMPS | set(TELEPORT_AGAIN_AND_AGAIN)
    new = found - known
    assert not new, (
        f"{sorted(new)} teleport and are not listed here. IS IT ONE STEP OF A MOVEMENT that goes on over several frames? "
        "Then move it without ETeleportType::TeleportPhysics and add it to STEPS, because a teleport in every frame is "
        "drawn grainy and without motion blur. Is it a jump, once for one cause? Then add it to JUMPS")
    gone = known - found
    assert not gone, f"{sorted(gone)} no longer teleport: take them out of this list"


@pytest.mark.parametrize("relative, signature", STEPS, ids=[s[1] for s in STEPS])
def test_a_step_of_a_movement_is_not_a_teleport(relative, signature):
    body = body_of(without_comments((SOURCE / relative).read_text(encoding="utf-8")), signature)
    assert MOVES.search(body), f"{signature} no longer moves anybody, so it proves nothing here: name what does"
    assert not TELEPORT.search(body), (
        f"{signature} runs in every frame of a movement and teleports: the renderer is told in each frame that nothing "
        "moved, and the body is drawn grainy and without motion blur")


def test_a_following_gadget_is_stood_on_the_floor_without_a_teleport():
    code = without_comments((SOURCE / "AbilitySystem" / "CataclysmMinion.cpp").read_text(encoding="utf-8"))
    assert re.search(r"StandGadgetOnTheFloor\(this, Player->GetActorLocation\(\)\.Z,\s*true\);",
                     body_of(code, "bool ACataclysmMinion::WalkAfterSummoner("))
    assert "bWalking ? ETeleportType::None : ETeleportType::TeleportPhysics" in body_of(
        code, "bool ACataclysmMinion::StandGadgetOnTheFloor(")


def test_no_function_is_both_a_step_and_a_jump():
    steps = {re.search(r"([\w:~]+)\($", signature).group(1) for _, signature in STEPS}
    assert len(steps) == len(STEPS)
    assert not steps & (JUMPS | set(TELEPORT_AGAIN_AND_AGAIN))
    assert not JUMPS & set(TELEPORT_AGAIN_AND_AGAIN)


def test_the_finder_names_the_function_round_a_teleport():
    """THE CONTROL ON THE FINDER: both spellings are found, a comment's is not, and nor is a longer function name."""
    text = ("void A::Tick(float Seconds)\n{\n\tSetActorLocation(To, false, nullptr, ETeleportType::TeleportPhysics);\n}\n"
            "\nbool B::Jump()\n{\n\treturn TeleportTo(To, Facing);\n}\n"
            "\nvoid C::Walk()\n{\n\t// ETeleportType::TeleportPhysics\n\tMayTeleportTo(To);\n}\n")
    assert functions_that_teleport(without_comments(text)) == {"A::Tick", "B::Jump"}
