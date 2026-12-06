// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Tests for what the Psyker's fight gained after the owner's third fight against it, 2026-12-05: the line that says the
 * player's speed and shield at the fight's start. The design is `docs/Proposal_Psyker_Boss_Fight.md`.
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

#endif // WITH_AUTOMATION_TESTS
