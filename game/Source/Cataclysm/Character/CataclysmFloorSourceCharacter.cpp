// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmFloorSourceCharacter.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "NavigationSystem.h"

ACataclysmFloorSourceCharacter::ACataclysmFloorSourceCharacter()
{
	// NO BRAIN. Without a controller nothing moves it, turns it or attacks with it; see the class
	// comment.
	AutoPossessAI = EAutoPossessAI::Disabled;
	AIControllerClass = nullptr;
}

ACataclysmEnemyCharacter* ACataclysmFloorSourceCharacter::RaiseFor(ACataclysmCharacterBase* Raiser,
																	TSubclassOf<ACataclysmEnemyCharacter> SourceClass,
																	const FVector& Wanted, float HealthFraction)
{
	UWorld* World = Raiser ? Raiser->GetWorld() : nullptr;
	const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Raiser);
	const float MaxHealth = Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : 0.0f;
	if (!World || !SourceClass || MaxHealth <= 0.0f)
	{
		return nullptr;
	}

	const UCapsuleComponent* Capsule = Raiser->GetCapsuleComponent();
	const FVector Middle = Raiser->GetActorLocation();
	const float FeetZ = Middle.Z - (Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 0.0f);
	const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// HOW WIDE A SOURCE IS, so it is stopped clear of a wall rather than inside it. No wider than half the raiser's own
	// half height, so the sweep below, at the height of its middle, never grazes the floor.
	const ACharacter* SourceDefaults = SourceClass->GetDefaultObject<ACharacter>();
	const float SourceRadiusCm = FMath::Min(
		SourceDefaults && SourceDefaults->GetCapsuleComponent()
			? SourceDefaults->GetCapsuleComponent()->GetScaledCapsuleRadius() : 50.0f,
		0.5f * (Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 100.0f));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CataclysmFloorSourceRaise), /*bInTraceComplex=*/false, Raiser);

	// IN THE ROOM IT STANDS IN: a spot past the room's wall is moved back to the last point on the line out from the
	// raiser that is clear of the wall. Ruled by the coordinating session on 2026-12-04, for a room smaller than the
	// Psyker's ring. ALONG THAT LINE AND NOT THE NEAREST WALKABLE POINT IN EVERY DIRECTION, which can be in the next room
	// through the wall. By the sweep a charge uses (`ACataclysmEnemyCharacter::AdvanceCharge`): what IS a WorldStatic
	// object, so no body stops it.
	FVector Out(Wanted.X, Wanted.Y, Middle.Z);
	FHitResult Wall;
	if (World->SweepSingleByObjectType(Wall, Middle, Out, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic),
									   FCollisionShape::MakeSphere(SourceRadiusCm), Params))
	{
		Out = Wall.Location;
	}

	// AND ONTO THE NAVIGATION MESH WHERE THERE IS ONE, so a source stands on walkable ground.
	FVector Where(Out.X, Out.Y, FeetZ);
	FNavLocation OnTheMesh;
	if (Navigation && Navigation->ProjectPointToNavigation(Where, OnTheMesh, FVector(400.0f, 400.0f, 300.0f)))
	{
		Where = OnTheMesh.Location;
	}

	ACataclysmEnemyCharacter* Source = World->SpawnActor<ACataclysmEnemyCharacter>(
		SourceClass, FVector(Where.X, Where.Y, Where.Z + 30000.0f), FRotator::ZeroRotator, Spawn);
	if (!Source)
	{
		return nullptr;
	}
	const float HalfHeight =
		Source->GetCapsuleComponent() ? Source->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
	Source->SetActorLocation(FVector(Where.X, Where.Y, Where.Z + HalfHeight));
	Source->SetGenericTeamId(Raiser->GetGenericTeamId());
	Source->SetHealth(MaxHealth * HealthFraction);
	Source->SetRarityStep(0);
	// IT PAYS NOTHING: it is a part of the boss's fight, not a creature of the floor.
	Source->bDiesUnpaid = true;
	// NOT SAVED, as a floor source a rule raises is not (`CataclysmSaveGather.cpp`): a reloaded boss raises its own.
	Source->bRaisedByARule = true;
	return Source;
}
