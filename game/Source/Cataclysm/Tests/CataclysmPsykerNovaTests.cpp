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
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Tests for what the Psyker's fight gained after the owner's third fight against it, 2026-12-05: the line that says the
 * player's speed and shield at the fight's start, and the markers resized so a player who sees one at once can walk
 * out of it (radius = 4 m/s x (warning - 0.3 s)). The design is `docs/Proposal_Psyker_Boss_Fight.md`.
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

#endif // WITH_AUTOMATION_TESTS
