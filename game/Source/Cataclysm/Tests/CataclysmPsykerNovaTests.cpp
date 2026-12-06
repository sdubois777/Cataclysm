// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Character/CataclysmSoulAnchorCharacter.h"
#include "Dungeon/CataclysmBreakablePillar.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Tests for what the Psyker's fight gained after the owner's third fight against it, 2026-12-05: the line that says the
 * player's speed and shield at the fight's start, and the markers resized so a player who sees one at once can walk
 * out of it (radius = 4 m/s x (warning - 0.3 s)), and Psychic Nova, which strikes the whole room from its middle and
 * spares only what a stone pillar, a Soul Anchor or a Psychic Conduit shelters. The design is
 * `docs/Proposal_Psyker_Boss_Fight.md`, "The owner's third play, 2026-12-05".
 */
namespace CataclysmPsykerNovaTest
{
	using NovaPsyker_t = ACataclysmPsykerCharacter;

	/** A creature on `Side`, spawned far off and moved, so two capsules never start inside each other. */
	template <typename T = ACataclysmEnemyCharacter>
	static T* NovaSpawnOn(UWorld* World, ECataclysmTeam Side, const FVector& Where, float Health)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		T* Actor = World->SpawnActor<T>(T::StaticClass(), FVector(30000.0f, 30000.0f, 0.0f), FRotator::ZeroRotator,
										Params);
		if (!Actor)
		{
			return nullptr;
		}
		Actor->SetGenericTeamId(UCataclysmTeams::IdFor(Side));
		Actor->SetHealth(Health);
		Actor->SetActorLocation(Where);
		return Actor;
	}

	/** A player character with its ability system on its player state, as `CataclysmHitLogTests.cpp` builds one. */
	static ACataclysmPlayerCharacter* NovaPlayerAt(UWorld* World, const FVector& Where)
	{
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>(
			ACataclysmPlayerCharacter::StaticClass(), Where, FRotator::ZeroRotator, Params);
		if (State == nullptr || Player == nullptr)
		{
			return nullptr;
		}
		Player->SetPlayerState(State);
		Player->OnRep_PlayerState();
		return Player;
	}

	/** A round boss room, built at the origin as `CataclysmBreakablePillarTests.cpp` builds one, or null. */
	static ACataclysmDungeonFloor* NovaBossRoom(UWorld* World)
	{
		ACataclysmDungeonFloor* Floor =
			World ? World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator) : nullptr;
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = 1;
		Request.FloorNumber = 1;
		Request.Layout = ECataclysmFloorLayout::CataclysmBossRoom;
		return (Floor && Floor->Build(FCataclysmFloorGenerator::Generate(Request))) ? Floor : nullptr;
	}

	/** A point `DistanceCm` from the room's middle along `Direction`, 1 m up, as the pillar tests stand things. */
	static FVector NovaOutAlong(const FVector& Middle, const FVector& Direction, float DistanceCm)
	{
		const FVector Flat = FVector(Direction.X, Direction.Y, 0.0f).GetSafeNormal();
		return FVector(Middle.X, Middle.Y, Middle.Z + 100.0f) + Flat * DistanceCm;
	}

	/** The markers `Caster` drew that are still up. */
	static TArray<ACataclysmTelegraphMarker*> NovaMarkersOf(UWorld* World, const AActor* Caster)
	{
		TArray<ACataclysmTelegraphMarker*> Out;
		for (TActorIterator<ACataclysmTelegraphMarker> It(World); It; ++It)
		{
			if (IsValid(*It) && !It->IsActorBeingDestroyed() && It->GetOwner() == Caster)
			{
				Out.Add(*It);
			}
		}
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerSaysThePlayersSpeedAndShield,
	"Cataclysm.Psyker.ItSaysThePlayersSpeedAndShieldOnceWhenItFirstTakesThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerSaysThePlayersSpeedAndShield::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;
	using Vital = UCataclysmVitalAttributeSet;

	// THE COORDINATING SESSION'S RULING, 2026-12-05: the owner's third fight logged neither the player's speed nor their
	// energy shield, so it could not tell an attack outrun from one absorbed. THE LINE: the walk speed the player's
	// movement component holds, and the shield and its maximum as set. THE ONCE: said the first time it takes a player
	// as its target, and not for a target that is not a player (THE CONTROL).
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = NovaPlayerAt(World, FVector(1000.0f, 0.0f, 0.0f));
	UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Player);
	NovaPsyker_t* Boss = NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	ACataclysmEnemyCharacter* NotAPlayer =
		NovaSpawnOn(World, ECataclysmTeam::Players, FVector(-1000.0f, 0.0f, 0.0f), 1000.0f);
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: its ability system"), Its)
		|| !TestNotNull(TEXT("set-up: the Psyker"), Boss) || !TestNotNull(TEXT("set-up: a creature on the players' side"),
																		  NotAPlayer))
	{
		return false;
	}
	Its->SetNumericAttributeBase(Vital::GetMaxEnergyShieldAttribute(), 300.0f);
	Its->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(), 120.0f);
	const float Speed = Player->GetCharacterMovement() ? Player->GetCharacterMovement()->MaxWalkSpeed : -1.0f;

	const FString Line = NovaPsyker_t::FightStartLine(Player);
	AddInfo(FString::Printf(TEXT("PSYKER FIGHT START LINE: [%s]"), *Line));
	TestTrue(TEXT("set-up: the player moves"), Speed > 0.0f);
	TestTrue(TEXT("**it names the player and the speed its movement component holds**"),
			 Line.StartsWith(FString::Printf(TEXT("PSYKER FIGHT START: %s moves at %.0f cm/s; "), *Player->GetName(),
											 Speed)));
	TestTrue(TEXT("**and the energy shield and its maximum**"), Line.Contains(TEXT("; energy shield 120 of 300; ")));
	TestTrue(TEXT("and the health"), Line.Contains(TEXT("; health ")));

	ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Boss->GetController());
	if (!TestNotNull(TEXT("set-up: the Psyker has its brain"), Brain))
	{
		return false;
	}
	Brain->CurrentTarget = NotAPlayer;
	Boss->Tick(0.1f);
	TestFalse(TEXT("CONTROL: a target that is not a player is not the fight's start"), Boss->bSaidTheFightStart);
	Brain->CurrentTarget = Player;
	Boss->Tick(0.1f);
	TestTrue(TEXT("**it says the line the first time it takes a player**"), Boss->bSaidTheFightStart);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerHurledRuinDrawsItsBurst,
	"Cataclysm.Psyker.HurledRuinDrawsItsBurstWhereItsTargetStands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerHurledRuinDrawsItsBurst::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;

	// THE COORDINATING SESSION'S RULING, 2026-12-05: Hurled Ruin had no ground marker, and its burst is now 4.4 m, drawn
	// where its target stands for the lift and the flight together (0.7 s + 0.7 s), so a player who sees it at once
	// walks out of it at 4 m/s. THE STRIKE releases the circle, which stays up through the flight; A WIND-UP GIVEN UP
	// takes it away (THE CONTROL), because a marker of an attack that never comes teaches the player to distrust
	// markers.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	NovaPsyker_t* Boss = NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	ACataclysmEnemyCharacter* Target =
		NovaSpawnOn(World, ECataclysmTeam::Players, FVector(1000.0f, 300.0f, 0.0f), 100000.0f);
	ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the Psyker"), Boss) || !TestNotNull(TEXT("set-up: its target"), Target)
		|| !TestNotNull(TEXT("set-up: its brain"), Brain))
	{
		return false;
	}
	TestEqual(TEXT("set-up: nothing drawn yet"), NovaMarkersOf(World, Boss).Num(), 0);

	Brain->WindingUpAbility = NovaPsyker_t::HurledRuinAbility;
	Boss->BeginEnemyAbilityWindUp(NovaPsyker_t::HurledRuinAbility, Target);
	TArray<ACataclysmTelegraphMarker*> Drawn = NovaMarkersOf(World, Boss);
	if (!TestEqual(TEXT("**its wind-up draws one circle**"), Drawn.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("**4.4 m across its radius**"), Drawn[0]->RadiusCm, 440.0f);
	TestEqual(TEXT("**for the lift and the flight: 1.4 s**"), Drawn[0]->WindUpSeconds, 1.4f, 0.001f);
	TestEqual(TEXT("**where its target stands (X)**"), Drawn[0]->GetActorLocation().X, 1000.0, 1.0);
	TestEqual(TEXT("**where its target stands (Y)**"), Drawn[0]->GetActorLocation().Y, 300.0, 1.0);
	TestEqual(TEXT("the rule: 4 m/s x (1.4 s - 0.3 s) = 4.4 m"), 400.0f * (1.4f - 0.3f),
			  NovaPsyker_t::HurledRuinRadiusCm, 0.01f);

	// THE STRIKE: its brain stops winding up as it lands one, then the Psyker ticks.
	Brain->WindingUpAbility = INDEX_NONE;
	Boss->UseEnemyAbility(NovaPsyker_t::HurledRuinAbility, Target, Target->GetActorLocation());
	Boss->Tick(0.1f);
	TestEqual(TEXT("**the throw leaves the circle up through the flight**"), NovaMarkersOf(World, Boss).Num(), 1);

	// THE CONTROL: a second wind-up its brain gives up.
	for (ACataclysmTelegraphMarker* Marker : NovaMarkersOf(World, Boss))
	{
		Marker->Dismiss();
	}
	Brain->WindingUpAbility = NovaPsyker_t::HurledRuinAbility;
	Boss->BeginEnemyAbilityWindUp(NovaPsyker_t::HurledRuinAbility, Target);
	Boss->Tick(0.1f);
	TestEqual(TEXT("CONTROL: while it winds up, its circle stays"), NovaMarkersOf(World, Boss).Num(), 1);
	Brain->WindingUpAbility = INDEX_NONE;
	Boss->Tick(0.1f);
	TestEqual(TEXT("**a wind-up given up takes its circle away**"), NovaMarkersOf(World, Boss).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerDiveRunsToTheWall,
	"Cataclysm.Psyker.DiveDrawsItsLineToTheRoomsWall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerDiveRunsToTheWall::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;

	// THE COORDINATING SESSION'S RULING, 2026-12-05: Dive's line is 9.6 m wide (4 m/s x (1.5 s - 0.3 s) either side), and
	// runs from its feet to the round room's wall less its body, because a 9.6 m line that stopped 14 m out would
	// leave the far half of the room unmarked ground it crosses. With no round room, as in a test world, it is the
	// old 14 m.
	const FVector Centre(0.0f, 0.0f, 0.0f);
	const float Wall = 2200.0f;
	const float Reach = Wall - NovaPsyker_t::PsykerCapsuleRadius;
	TestEqual(TEXT("**from the centre, to the wall less its body**"),
			  NovaPsyker_t::DiveLaneEndFor(Centre, FVector::ForwardVector, true, Centre, Wall).X, static_cast<double>(Reach), 0.5);
	TestEqual(TEXT("**from behind the centre, the same far wall**"),
			  NovaPsyker_t::DiveLaneEndFor(FVector(-1000.0f, 0.0f, 0.0f), FVector::ForwardVector, true, Centre, Wall).X,
			  static_cast<double>(Reach), 0.5);
	TestEqual(TEXT("**facing the other way, the near wall**"),
			  NovaPsyker_t::DiveLaneEndFor(FVector(-1000.0f, 0.0f, 0.0f), -FVector::ForwardVector, true, Centre, Wall).X,
			  static_cast<double>(-Reach), 0.5);
	const FVector Aside = NovaPsyker_t::DiveLaneEndFor(FVector(0.0f, 1000.0f, 0.0f), FVector::ForwardVector, true, Centre,
													   Wall);
	TestEqual(TEXT("**off the middle, where its line meets the wall**"), Aside.X,
			  static_cast<double>(FMath::Sqrt(Reach * Reach - 1000.0f * 1000.0f)), 0.5);
	TestEqual(TEXT("and on its own line"), Aside.Y, 1000.0, 0.01);
	TestEqual(TEXT("CONTROL: with no room, 14 m on"),
			  NovaPsyker_t::DiveLaneEndFor(Centre, FVector::ForwardVector, false, Centre, Wall).X,
			  static_cast<double>(NovaPsyker_t::DiveLengthCm), 0.01);
	TestEqual(TEXT("CONTROL: standing outside the room, 14 m on"),
			  NovaPsyker_t::DiveLaneEndFor(FVector(3000.0f, 0.0f, 0.0f), FVector::ForwardVector, true, Centre, Wall).X,
			  static_cast<double>(3000.0f + NovaPsyker_t::DiveLengthCm), 0.01);
	TestTrue(TEXT("**a longer line waits longer for its clip's lowest point**"),
			 NovaPsyker_t::DiveDelaySecondsFor(2.0f * Reach) > NovaPsyker_t::DiveDelaySecondsFor(NovaPsyker_t::DiveLengthCm));

	// AND THE LINE IT DRAWS, in a test world with no round room.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	NovaPsyker_t* Boss = NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the Psyker"), Boss) || !TestNotNull(TEXT("set-up: its brain"), Brain))
	{
		return false;
	}
	Boss->SetActorRotation(FRotator::ZeroRotator);
	Brain->WindingUpAbility = NovaPsyker_t::DiveAbility;
	Boss->BeginEnemyAbilityWindUp(NovaPsyker_t::DiveAbility, nullptr);
	const TArray<ACataclysmTelegraphMarker*> Drawn = NovaMarkersOf(World, Boss);
	if (!TestEqual(TEXT("**its wind-up draws one line**"), Drawn.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("**9.6 m wide**"), Drawn[0]->RadiusCm, 480.0f);
	TestEqual(TEXT("the rule: 4 m/s x (1.5 s - 0.3 s) = 4.8 m either side"), 400.0f * (1.5f - 0.3f),
			  NovaPsyker_t::DiveHalfWidthCm, 0.01f);
	TestEqual(TEXT("**14 m long, with no room**"), Drawn[0]->LengthCm, NovaPsyker_t::DiveLengthCm, 1.0f);
	TestEqual(TEXT("**for its wind-up**"), Drawn[0]->WindUpSeconds, NovaPsyker_t::DiveWindUpSeconds, 0.001f);
	TestTrue(TEXT("**and it runs to the line's end**"), Boss->bDiveLaneDrawn);
	TestEqual(TEXT("**which is 14 m along its facing**"), Boss->DiveLaneEnd.X, 1400.0, 1.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerNovaShelterGeometry,
	"Cataclysm.Psyker.PsychicNovaShelterIsASegmentPassingWithinABlocker",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerNovaShelterGeometry::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;

	// THE COORDINATING SESSION'S RULING, 2026-12-05: "the shelter test is 2D segment-against-circle, not a physics
	// trace". From the room's middle to a player 14 m east, past a blocker of 2 m radius 8 m east.
	const FVector2D Middle(0.0, 0.0);
	const FVector2D Player(1400.0, 0.0);
	TestTrue(TEXT("**straight behind a blocker: sheltered**"),
			 NovaPsyker_t::SegmentPassesWithin(Middle, Player, FVector2D(800.0, 0.0), 200.0f));
	TestTrue(TEXT("**the line grazing its edge: sheltered**"),
			 NovaPsyker_t::SegmentPassesWithin(Middle, Player, FVector2D(800.0, 199.0), 200.0f));
	TestFalse(TEXT("**the line passing just clear of it: in the open**"),
			  NovaPsyker_t::SegmentPassesWithin(Middle, Player, FVector2D(800.0, 201.0), 200.0f));
	TestFalse(TEXT("**a blocker behind the player shelters nothing**"),
			  NovaPsyker_t::SegmentPassesWithin(Middle, FVector2D(500.0, 0.0), FVector2D(800.0, 0.0), 200.0f));
	TestFalse(TEXT("**nor one on the other side of the middle**"),
			  NovaPsyker_t::SegmentPassesWithin(Middle, Player, FVector2D(-800.0, 0.0), 200.0f));
	TestTrue(TEXT("standing against its far side: sheltered"),
			 NovaPsyker_t::SegmentPassesWithin(Middle, FVector2D(1050.0, 0.0), FVector2D(800.0, 0.0), 200.0f));
	TestFalse(TEXT("CONTROL: a blocker of no width shelters only what is on the exact line"),
			  NovaPsyker_t::SegmentPassesWithin(Middle, Player, FVector2D(800.0, 1.0), 0.0f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerNovaIsDue,
	"Cataclysm.Psyker.PsychicNovaIsDueEveryTwentyFiveSecondsAndThenNothingElseIs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerNovaIsDue::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;

	// "Every 25 s, in all phases": the first 25 s into the fight, counted from when it first has a middle; while it
	// is due nothing else is chosen, as Psychic Collapse's rule; Psychic Collapse goes first when both are due; and
	// with no round room it is never due (THE CONTROL), since only the room's pillars make it escapable.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	NovaPsyker_t* Roomless = NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, FVector(0.0f, 0.0f, 30000.0f),
														100000.0f);
	if (!TestNotNull(TEXT("set-up: a Psyker in a world with no room"), Roomless))
	{
		return false;
	}
	Roomless->SoulAnchorsRaised = NovaPsyker_t::SoulAnchorCount;
	Roomless->Tick(0.1f);
	TestTrue(TEXT("set-up: it has the middle of its fight"), Roomless->bHasFightCentre);
	TestFalse(TEXT("CONTROL: with no round room it finds none"), Roomless->bHasNovaRoom);
	Roomless->NextPsychicNovaAtSeconds = 0.0f;
	TestFalse(TEXT("**CONTROL: with no round room a Nova is never due**"), Roomless->IsPsychicNovaDue(1000.0f));
	TestEqual(TEXT("**and never chosen**"), Roomless->EnemyAbilities()[NovaPsyker_t::PsychicNovaAbility].Phase,
			  NovaPsyker_t::PhaseNeverReached);
	Roomless->Destroy();

	ACataclysmDungeonFloor* Room = NovaBossRoom(World);
	if (!TestNotNull(TEXT("set-up: a round boss room"), Room))
	{
		return false;
	}
	NovaPsyker_t* Boss =
		NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, FVector(300.0f, 300.0f, 100.0f), 100000.0f);
	if (!TestNotNull(TEXT("set-up: the Psyker in it"), Boss))
	{
		return false;
	}
	Boss->SoulAnchorsRaised = NovaPsyker_t::SoulAnchorCount;
	const float Start = static_cast<float>(World->GetTimeSeconds());
	TestFalse(TEXT("**before its fight has a middle, none is due**"), Boss->IsPsychicNovaDue(Start + 1000.0f));
	Boss->Tick(0.1f);
	TestTrue(TEXT("**it finds its round room**"), Boss->bHasNovaRoom);
	TestEqual(TEXT("**whose middle is the floor's**"), FVector::Dist2D(Boss->NovaRoomCentre, Room->GetActorLocation()),
			  0.0, 0.5);
	TestEqual(TEXT("**the first is due 25 s into the fight**"), Boss->NextPsychicNovaAtSeconds,
			  Start + NovaPsyker_t::PsychicNovaIntervalSeconds, 0.01f);
	TestFalse(TEXT("**not a moment before**"), Boss->IsPsychicNovaDue(Start + 24.9f));
	TestTrue(TEXT("**and due at 25 s**"), Boss->IsPsychicNovaDue(Start + 25.0f));

	TArray<FCataclysmEnemyAbility> Abilities = Boss->EnemyAbilities();
	if (!TestEqual(TEXT("eight abilities, the Nova last"), Abilities.Num(), 8))
	{
		return false;
	}
	TestEqual(TEXT("it is the Nova"), Abilities[NovaPsyker_t::PsychicNovaAbility].Name, FName(TEXT("Psychic Nova")));
	TestEqual(TEXT("**not due: never chosen**"), Abilities[NovaPsyker_t::PsychicNovaAbility].Phase,
			  NovaPsyker_t::PhaseNeverReached);
	TestEqual(TEXT("and Mind Lash may be"), Abilities[NovaPsyker_t::MindLashAbility].Phase, 1);

	// DUE NOW.
	Boss->NextPsychicNovaAtSeconds = Start;
	Abilities = Boss->EnemyAbilities();
	const FCataclysmEnemyAbility& Nova = Abilities[NovaPsyker_t::PsychicNovaAbility];
	TestEqual(TEXT("**due: chosen in phase 1, so in every phase**"), Nova.Phase, 1);
	TestEqual(TEXT("**its warning: the jump and the channel**"), Nova.WindUpSeconds,
			  NovaPsyker_t::MirrorSplitJumpSeconds + 2.0f, 0.0001f);
	TestTrue(TEXT("**about 4 s, as ruled**"), Nova.WindUpSeconds > 4.0f && Nova.WindUpSeconds < 4.1f);
	TestTrue(TEXT("**from anywhere in the room**"), Nova.MaxRangeCm >= 2.0f * ACataclysmDungeonFloor::RoundRoomWallRadiusCm);
	TestTrue(TEXT("it draws its own markers"), Nova.bDrawsNoMarker);
	for (int32 Index = 0; Index < Abilities.Num(); ++Index)
	{
		if (Index != NovaPsyker_t::PsychicNovaAbility)
		{
			TestEqual(*FString::Printf(TEXT("**while it is due, %s is never chosen**"), *Abilities[Index].Name.ToString()),
					  Abilities[Index].Phase, NovaPsyker_t::PhaseNeverReached);
		}
	}

	// AND PSYCHIC COLLAPSE, DUE AS WELL, GOES FIRST.
	Boss->MirrorSplit = NovaPsyker_t::EMirrorSplit::Joined;
	Boss->NextPsychicCollapseAtSeconds = Start;
	Abilities = Boss->EnemyAbilities();
	TestEqual(TEXT("**both due: the Nova waits**"), Abilities[NovaPsyker_t::PsychicNovaAbility].Phase,
			  NovaPsyker_t::PhaseNeverReached);
	TestEqual(TEXT("**for Psychic Collapse**"), Abilities[NovaPsyker_t::PsychicCollapseAbility].Phase, 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerNovaStrikesTheOpen,
	"Cataclysm.Psyker.PsychicNovaStrikesTheOpenAndSparesWhatAPillarOrAnAnchorShelters",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerNovaStrikesTheOpen::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;

	// THE RULING: "stone pillars plus each standing Soul Anchor or Psychic Conduit block it", and "a pillar that breaks
	// during the channel is tested again at the strike". In a round boss room: one creature in the open, between two
	// pillars; one straight behind a stone pillar; one straight behind a Soul Anchor. THEN the anchor is broken and the
	// Nova strikes again, and then the pillar, and again.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmDungeonFloor* Room = NovaBossRoom(World);
	const TArray<ACataclysmBreakablePillar*> Pillars = Room ? Room->StandingPillars() : TArray<ACataclysmBreakablePillar*>();
	if (!TestNotNull(TEXT("set-up: a round boss room"), Room) || !TestEqual(TEXT("set-up: four pillars"), Pillars.Num(), 4))
	{
		return false;
	}
	NovaPsyker_t* Boss =
		NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, FVector(300.0f, 300.0f, 100.0f), 100000.0f);
	if (!TestNotNull(TEXT("set-up: the Psyker"), Boss))
	{
		return false;
	}
	Boss->SetAttackDamage(100.0f);
	Boss->bHasNovaRoom = Boss->FindItsRoom(Boss->NovaRoomCentre, Boss->NovaWallRadiusCm);
	if (!TestTrue(TEXT("set-up: it finds its room"), Boss->bHasNovaRoom))
	{
		return false;
	}
	const FVector Middle = Boss->NovaRoomCentre;
	ACataclysmBreakablePillar* Pillar = Pillars[0];
	const FVector ToPillar = Pillar->GetActorLocation() - Middle;
	const FVector Aside = FVector(-ToPillar.Y, ToPillar.X, 0.0f);

	ACataclysmSoulAnchorCharacter* Anchor = NovaSpawnOn<ACataclysmSoulAnchorCharacter>(
		World, ECataclysmTeam::Monsters, NovaOutAlong(Middle, ToPillar - Aside, 600.0f), 1000.0f);
	ACataclysmEnemyCharacter* InTheOpen =
		NovaSpawnOn(World, ECataclysmTeam::Players, NovaOutAlong(Middle, ToPillar + Aside, 1400.0f), 100000.0f);
	ACataclysmEnemyCharacter* BehindThePillar =
		NovaSpawnOn(World, ECataclysmTeam::Players, NovaOutAlong(Middle, ToPillar, 1400.0f), 100000.0f);
	ACataclysmEnemyCharacter* BehindTheAnchor =
		NovaSpawnOn(World, ECataclysmTeam::Players, NovaOutAlong(Middle, ToPillar - Aside, 1400.0f), 100000.0f);
	if (!TestNotNull(TEXT("set-up: an anchor"), Anchor) || !TestNotNull(TEXT("set-up: one in the open"), InTheOpen)
		|| !TestNotNull(TEXT("set-up: one behind the pillar"), BehindThePillar)
		|| !TestNotNull(TEXT("set-up: one behind the anchor"), BehindTheAnchor))
	{
		return false;
	}
	Boss->SoulAnchors.Emplace(Anchor);
	auto HealthOf = [](const AActor* Actor)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Actor);
		return Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	};
	TestEqual(TEXT("set-up: the pillar and the anchor are its blockers"), Boss->PsychicNovaBlockers().Num(), 5);
	TestTrue(TEXT("set-up: the open one is in the open"), Boss->PsychicNovaShelterFor(InTheOpen->GetActorLocation()) == nullptr);

	TestEqual(TEXT("**the Nova strikes one**"), Boss->StrikeWithPsychicNova(), 1);
	TestTrue(TEXT("**the one in the open**"), HealthOf(InTheOpen) < 100000.0f);
	TestEqual(TEXT("**the pillar shelters the one behind it**"), HealthOf(BehindThePillar), 100000.0f);
	TestEqual(TEXT("**and the anchor the one behind it**"), HealthOf(BehindTheAnchor), 100000.0f);
	TestEqual(TEXT("two were sheltered"), Boss->LastNovaSheltered, 2);
	TestEqual(TEXT("it does not strike its own anchor"), HealthOf(Anchor), 1000.0f);
	TestEqual(TEXT("it counts its Novas"), Boss->PsychicNovasCast, 1);

	// THE ANCHOR BROKEN BEFORE THE NEXT STRIKE.
	Anchor->Destroy();
	const float PillarSheltered = HealthOf(BehindThePillar);
	TestEqual(TEXT("**a broken anchor shelters nothing: two struck**"), Boss->StrikeWithPsychicNova(), 2);
	TestTrue(TEXT("**the one behind where it stood is struck**"), HealthOf(BehindTheAnchor) < 100000.0f);
	TestEqual(TEXT("**the pillar still shelters**"), HealthOf(BehindThePillar), PillarSheltered);

	// AND THE PILLAR BROKEN, as three blocks break it, before the next.
	for (int32 Block = 0; Block < ACataclysmBreakablePillar::BlocksToBreak; ++Block)
	{
		Pillar->TakeABlock();
	}
	TestTrue(TEXT("set-up: the pillar is broken"), Pillar->IsBroken());
	TestEqual(TEXT("**a pillar broken before the strike shelters nothing: three struck**"),
			  Boss->StrikeWithPsychicNova(), 3);
	TestTrue(TEXT("**the one behind where it stood is struck**"), HealthOf(BehindThePillar) < 100000.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerNovaWearsAPillar,
	"Cataclysm.Psyker.EachNovaAPillarSheltersThePlayerFromTakesOneOfItsBlocks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerNovaWearsAPillar::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;

	// FOR THE OWNER: "does each Nova a stone pillar shelters a player from use up one of that pillar's 3 blocks?"
	// Built so. The player and a minion behind one pillar: one block a Nova, not two. A minion alone behind another:
	// none. The third Nova breaks the first pillar, and the fourth strikes the player.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmDungeonFloor* Room = NovaBossRoom(World);
	const TArray<ACataclysmBreakablePillar*> Pillars = Room ? Room->StandingPillars() : TArray<ACataclysmBreakablePillar*>();
	if (!TestNotNull(TEXT("set-up: a round boss room"), Room) || !TestEqual(TEXT("set-up: four pillars"), Pillars.Num(), 4))
	{
		return false;
	}
	NovaPsyker_t* Boss =
		NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, FVector(300.0f, 300.0f, 100.0f), 100000.0f);
	if (!TestNotNull(TEXT("set-up: the Psyker"), Boss))
	{
		return false;
	}
	Boss->SetAttackDamage(100.0f);
	Boss->bHasNovaRoom = Boss->FindItsRoom(Boss->NovaRoomCentre, Boss->NovaWallRadiusCm);
	if (!TestTrue(TEXT("set-up: it finds its room"), Boss->bHasNovaRoom))
	{
		return false;
	}
	const FVector Middle = Boss->NovaRoomCentre;
	ACataclysmBreakablePillar* Hiding = Pillars[0];
	ACataclysmBreakablePillar* MinionsOnly = Pillars[1];
	ACataclysmPlayerCharacter* Player =
		NovaPlayerAt(World, NovaOutAlong(Middle, Hiding->GetActorLocation() - Middle, 1400.0f));
	ACataclysmEnemyCharacter* MinionWithIt = NovaSpawnOn(
		World, ECataclysmTeam::Players, NovaOutAlong(Middle, Hiding->GetActorLocation() - Middle, 1800.0f), 100000.0f);
	ACataclysmEnemyCharacter* MinionAlone = NovaSpawnOn(
		World, ECataclysmTeam::Players, NovaOutAlong(Middle, MinionsOnly->GetActorLocation() - Middle, 1400.0f), 100000.0f);
	if (!TestNotNull(TEXT("set-up: the player"), Player) || !TestNotNull(TEXT("set-up: a minion with it"), MinionWithIt)
		|| !TestNotNull(TEXT("set-up: a minion alone"), MinionAlone))
	{
		return false;
	}
	// ALIVE, so the Nova's search finds it: a player built this way has no health until it is given some.
	UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Player);
	if (!TestNotNull(TEXT("set-up: the player's ability system"), Its))
	{
		return false;
	}
	Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
	Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
	if (!TestTrue(TEXT("set-up: the player hides behind the first pillar"),
				  Boss->PsychicNovaShelterFor(Player->GetActorLocation()) == Hiding)
		|| !TestTrue(TEXT("set-up: and so does a minion"), Boss->PsychicNovaShelterFor(MinionWithIt->GetActorLocation()) == Hiding)
		|| !TestTrue(TEXT("set-up: a minion alone behind the second"),
					 Boss->PsychicNovaShelterFor(MinionAlone->GetActorLocation()) == MinionsOnly))
	{
		return false;
	}

	for (int32 Nova = 1; Nova < ACataclysmBreakablePillar::BlocksToBreak; ++Nova)
	{
		TestEqual(FString::Printf(TEXT("**Nova %d strikes nobody**"), Nova), Boss->StrikeWithPsychicNova(), 0);
		TestEqual(FString::Printf(TEXT("**Nova %d: the pillar hiding the player has taken %d block(s), one a Nova, "
										"not one a creature it shelters**"), Nova, Nova),
				  Hiding->BlocksTaken(), Nova);
		TestEqual(TEXT("one pillar took a block"), Boss->LastNovaPillarsWorn, 1);
		TestEqual(TEXT("**CONTROL: a pillar sheltering only a minion takes none**"), MinionsOnly->BlocksTaken(), 0);
	}
	TestFalse(TEXT("set-up: it stands before the last Nova it can take"), Hiding->IsBroken());
	Boss->StrikeWithPsychicNova();
	TestTrue(TEXT("**the third Nova it shelters the player from breaks it**"), Hiding->IsBroken());
	TestEqual(TEXT("**and the next strikes the player and the minion with it**"), Boss->StrikeWithPsychicNova(), 2);
	TestEqual(TEXT("CONTROL: the other pillar still stands"), MinionsOnly->BlocksTaken(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerNovaJumpsToTheMiddle,
	"Cataclysm.Psyker.PsychicNovaJumpsToTheMiddleTintsTheRoomAndDrawsEachShelter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerNovaJumpsToTheMiddle::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;

	// "Jump to the centre, 2.0 s channel", the room tinted for the whole of it, each shelter drawn, and the next in 25 s.
	// A SHELTER WHOSE PILLAR BREAKS is taken away. THE CONTROL: a
	// wind-up its brain gives up takes the tint away. AND A JUMP STOPPED (as it dies or splits) puts it on the floor.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmDungeonFloor* Room = NovaBossRoom(World);
	const FVector From(1000.0f, 500.0f, 100.0f);
	NovaPsyker_t* Boss = Room ? NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, From, 100000.0f) : nullptr;
	ACataclysmEnemyCharacter* Target =
		NovaSpawnOn(World, ECataclysmTeam::Players, FVector(-1000.0f, 0.0f, 100.0f), 100000.0f);
	ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the Psyker in a round room"), Boss) || !TestNotNull(TEXT("set-up: a target"), Target)
		|| !TestNotNull(TEXT("set-up: its brain"), Brain))
	{
		return false;
	}
	Boss->SoulAnchorsRaised = NovaPsyker_t::SoulAnchorCount;
	Boss->Tick(0.1f);
	if (!TestTrue(TEXT("set-up: it found its room"), Boss->bHasNovaRoom))
	{
		return false;
	}
	const FVector Middle = Boss->NovaRoomCentre;
	const float Now = static_cast<float>(World->GetTimeSeconds());

	Brain->WindingUpAbility = NovaPsyker_t::PsychicNovaAbility;
	Boss->BeginEnemyAbilityWindUp(NovaPsyker_t::PsychicNovaAbility, Target);
	TestTrue(TEXT("**it jumps**"), Boss->bJumping);
	TestEqual(TEXT("**the next is due 25 s from this one's start**"), Boss->NextPsychicNovaAtSeconds,
			  Now + NovaPsyker_t::PsychicNovaIntervalSeconds, 0.01f);
	TArray<ACataclysmTelegraphMarker*> Drawn = NovaMarkersOf(World, Boss);
	ACataclysmTelegraphMarker* Tint = nullptr;
	for (ACataclysmTelegraphMarker* Marker : Drawn)
	{
		if (FMath::IsNearlyEqual(Marker->RadiusCm, ACataclysmDungeonFloor::RoundRoomWallRadiusCm))
		{
			Tint = Marker;
		}
	}
	if (!TestNotNull(TEXT("**the whole room is tinted**"), Tint))
	{
		return false;
	}
	TestEqual(TEXT("**from the room's middle**"), FVector::Dist2D(Tint->GetActorLocation(), Middle), 0.0, 1.0);
	TestEqual(TEXT("**for the whole warning**"), Tint->WindUpSeconds, NovaPsyker_t::PsychicNovaWindUpSeconds, 0.001f);
	TestFalse(TEXT("the tint is not a sector"), Tint->IsSector());

	// A SHELTER FOR EACH OF THE ROOM'S FOUR PILLARS: a sector from the pillar to the wall, in its own colour, whose edges
	// graze the pillar, so it is the ground the strike's test spares.
	if (!TestEqual(TEXT("**a shelter for each pillar**"), Boss->NovaShelterMarkers.Num(), 4))
	{
		return false;
	}
	TestEqual(TEXT("**and nothing else drawn but the tint**"), Drawn.Num(), 5);
	for (const TPair<TWeakObjectPtr<AActor>, TWeakObjectPtr<ACataclysmTelegraphMarker>>& Pair : Boss->NovaShelterMarkers)
	{
		const ACataclysmTelegraphMarker* Shelter = Pair.Value.Get();
		const AActor* Pillar = Pair.Key.Get();
		if (!TestNotNull(TEXT("each shelter is drawn"), Shelter) || !TestNotNull(TEXT("behind its pillar"), Pillar))
		{
			return false;
		}
		const double Out = FVector::Dist2D(Pillar->GetActorLocation(), Middle);
		TestTrue(TEXT("**a sector**"), Shelter->IsSector());
		TestEqual(TEXT("**from the pillar**"), static_cast<double>(Shelter->InnerRadiusCm), Out, 1.0);
		TestEqual(TEXT("**to the wall**"), Shelter->RadiusCm, ACataclysmDungeonFloor::RoundRoomWallRadiusCm);
		TestEqual(TEXT("**its edges graze the pillar**"), static_cast<double>(Shelter->AngleDegrees),
				  2.0 * FMath::RadiansToDegrees(FMath::Asin(ACataclysmDungeonFloor::RoundRoomPillarRadiusCm / Out)), 0.01);
		TestEqual(TEXT("**in the shelter's colour**"), Shelter->SectorColourHex,
				  FString(NovaPsyker_t::PsychicNovaShelterColourHex));
		TestEqual(TEXT("for the whole warning"), Shelter->WindUpSeconds, NovaPsyker_t::PsychicNovaWindUpSeconds, 0.001f);
		TestTrue(TEXT("**drawn above the tint**"), Shelter->GetActorLocation().Z > Tint->GetActorLocation().Z);
		// THE DRAWN EDGE AGREES WITH THE TEST: just inside it, half way to the wall, is sheltered; just outside, not.
		const FVector Facing = (Pillar->GetActorLocation() - Middle).GetSafeNormal2D();
		const float HalfAngle = FMath::DegreesToRadians(Shelter->AngleDegrees * 0.5f);
		const float Reach = 0.5f * (Shelter->InnerRadiusCm + Shelter->RadiusCm);
		const FVector Inside = Middle + Facing.RotateAngleAxisRad(HalfAngle - 0.01f, FVector::UpVector) * Reach;
		const FVector Outside = Middle + Facing.RotateAngleAxisRad(HalfAngle + 0.01f, FVector::UpVector) * Reach;
		TestTrue(TEXT("**just inside its drawn edge: sheltered**"), Boss->PsychicNovaShelterFor(Inside) == Pillar);
		TestTrue(TEXT("**just outside it: not by this pillar**"), Boss->PsychicNovaShelterFor(Outside) != Pillar);
	}

	// A PILLAR BROKEN DURING THE CHANNEL: its shelter is withdrawn, the rest stay.
	ACataclysmBreakablePillar* Breaking = Cast<ACataclysmBreakablePillar>(Boss->NovaShelterMarkers[0].Key.Get());
	const TWeakObjectPtr<ACataclysmTelegraphMarker> ItsShelter = Boss->NovaShelterMarkers[0].Value;
	if (!TestNotNull(TEXT("set-up: a pillar to break"), Breaking))
	{
		return false;
	}
	for (int32 Block = 0; Block < ACataclysmBreakablePillar::BlocksToBreak; ++Block)
	{
		Breaking->TakeABlock();
	}
	Boss->Tick(0.1f);
	TestEqual(TEXT("**a pillar broken in the channel: its shelter is withdrawn**"), Boss->NovaShelterMarkers.Num(), 3);
	TestTrue(TEXT("**and taken off the floor**"), !ItsShelter.IsValid() || ItsShelter->IsActorBeingDestroyed());
	Drawn = NovaMarkersOf(World, Boss);

	Boss->StepTheJump(Now + 0.5f * NovaPsyker_t::PsychicNovaJumpSeconds);
	TestTrue(TEXT("half way, still in the air"), Boss->bJumping);
	TestTrue(TEXT("**and on its way**"), FVector::Dist2D(Boss->GetActorLocation(), Middle) < FVector::Dist2D(From, Middle));
	Boss->StepTheJump(Now + NovaPsyker_t::PsychicNovaJumpSeconds);
	TestFalse(TEXT("**landed**"), Boss->bJumping);
	TestEqual(TEXT("**in the room's middle**"), FVector::Dist2D(Boss->GetActorLocation(), Middle), 0.0, 1.0);
	TestEqual(TEXT("**at the height it left from**"), Boss->GetActorLocation().Z, static_cast<double>(From.Z), 1.0);

	// THE CONTROL: given up, its tint goes.
	Boss->Tick(0.1f);
	TestEqual(TEXT("CONTROL: while it winds up, the tint stays"), NovaMarkersOf(World, Boss).Num(), Drawn.Num());
	Brain->WindingUpAbility = INDEX_NONE;
	Boss->Tick(0.1f);
	TestEqual(TEXT("**a Nova given up takes its tint away**"), NovaMarkersOf(World, Boss).Num(), 0);

	// A JUMP STOPPED PART WAY: down on the floor under it.
	const float Later = static_cast<float>(World->GetTimeSeconds());
	Boss->BeginJump(From, 0.0f, NovaPsyker_t::PsychicNovaJumpSeconds, Later);
	Boss->StepTheJump(Later + 0.5f * NovaPsyker_t::PsychicNovaJumpSeconds);
	TestTrue(TEXT("set-up: in the air, above the floor"), Boss->GetActorLocation().Z > From.Z + 100.0f);
	Boss->StopTheJump();
	TestFalse(TEXT("**a stopped jump has ended**"), Boss->bJumping);
	TestEqual(TEXT("**on the floor**"), Boss->GetActorLocation().Z, static_cast<double>(From.Z), 1.0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
