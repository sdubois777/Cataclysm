// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmFloorSourceCharacter.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmPlacedThingLook.h"
#include "Dungeon/CataclysmPlacedThingRoom.h"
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

	// HOW WIDE A SOURCE IS, WITH ITS MODEL, so it is stopped clear of a wall rather than inside it. The sweep below is no
	// wider than half the raiser's own half height, so that at the height of its middle it never grazes the floor.
	const ACharacter* SourceDefaults = SourceClass->GetDefaultObject<ACharacter>();
	const FCataclysmPlacedRow Row = FCataclysmPlacedThings::OfCreature(SourceClass);
	const float SourceRadiusCm =
		FMath::Max(SourceDefaults && SourceDefaults->GetCapsuleComponent()
					   ? SourceDefaults->GetCapsuleComponent()->GetScaledCapsuleRadius() : 50.0f,
				   Row.IsValid() && Row->HasItsModels() ? FCataclysmPlacedThingRoom::RadiusOf(*Row) : 0.0f);
	const float SweptRadiusCm = FMath::Min(SourceRadiusCm, 0.5f * (Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 100.0f));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CataclysmFloorSourceRaise), /*bInTraceComplex=*/false, Raiser);

	// IN THE ROOM IT STANDS IN: a spot past the room's wall is moved back to the last point on the line out from the
	// raiser that is clear of the wall. Ruled by the coordinating session on 2026-12-04, for a room smaller than the
	// Psyker's ring. ALONG THAT LINE AND NOT THE NEAREST WALKABLE POINT IN EVERY DIRECTION, which can be in the next room
	// through the wall. By the sweep a charge uses (`ACataclysmEnemyCharacter::AdvanceCharge`): what IS a WorldStatic
	// object, so no body stops it.
	FVector Out(Wanted.X, Wanted.Y, Middle.Z);
	FHitResult Wall;
	if (World->SweepSingleByObjectType(Wall, Middle, Out, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic),
									   FCollisionShape::MakeSphere(SweptRadiusCm), Params))
	{
		// A SOURCE WIDER THAN WHAT WAS SWEPT GOES BACK BY WHAT IT IS WIDER, counted across the wall: a Psychic Conduit is
		// 200 cm wide with its model and stood 28 cm deep in the wall (2026-12-24). Never past the raiser.
		const FVector Way = (Out - Middle).GetSafeNormal();
		const double Across = FMath::Max(FMath::Abs(FVector::DotProduct(Way, Wall.ImpactNormal)), 0.1);
		const double Back = (SourceRadiusCm - SweptRadiusCm) / Across;
		Out = Middle + Way * FMath::Max(FVector::Dist(Middle, Wall.Location) - Back, 0.0);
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

void ACataclysmFloorSourceCharacter::BeginPlay()
{
	Super::BeginPlay();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	Look = UCataclysmPlacedThingLook::PutOn(*this, FCataclysmPlacedThings::OfCreature(GetClass()),
											Capsule ? Capsule->GetUnscaledCapsuleHalfHeight() : 0.0f, PlaceholderBody);
	if (!Look || !Capsule || !FCataclysmPlacedThingRoom::TakeRoom(*this, *Look))
	{
		return;
	}
	// AS WIDE AS IT LOOKS, WITH ITS FEET WHERE THEY WERE: a capsule grows from its middle.
	const float WasCm = Capsule->GetScaledCapsuleHalfHeight();
	FitTheBody();
	AddActorWorldOffset(FVector(0.0f, 0.0f, Capsule->GetScaledCapsuleHalfHeight() - WasCm), /*bSweep=*/false, nullptr,
						ETeleportType::TeleportPhysics);
	// AND A RUNG, WHICH SCALES THE WHOLE ACTOR AND COMES LATER, does not widen it past its model.
	GetCapsuleComponent()->TransformUpdated.AddUObject(this, &ACataclysmFloorSourceCharacter::BodyMoved);
}

void ACataclysmFloorSourceCharacter::FitTheBody()
{
	using FRoom = FCataclysmPlacedThingRoom;

	FittedAtScale = FMath::Max(KINDA_SMALL_NUMBER, static_cast<float>(GetActorScale3D().GetMin()));
	const FCataclysmPlacedThing& Row = *Look->Row();
	GetCapsuleComponent()->SetCapsuleSize(FRoom::RadiusOf(Row) / FittedAtScale, FRoom::HalfHeightOf(Row) / FittedAtScale);
	Look->SetRelativeLocation(FVector(0.0f, 0.0f, -FRoom::HalfHeightOf(Row) / FittedAtScale));
}

void ACataclysmFloorSourceCharacter::BodyMoved(USceneComponent* Root, EUpdateTransformFlags Flags, ETeleportType Teleport)
{
	if (!FMath::IsNearlyEqual(static_cast<float>(GetActorScale3D().GetMin()), FittedAtScale))
	{
		FitTheBody();
	}
}

void ACataclysmFloorSourceCharacter::HealthChanged()
{
	Super::HealthChanged();
	ShowItsState();
}

void ACataclysmFloorSourceCharacter::ShowAwake(bool bNow)
{
	bLooksAwake = bNow;
	ShowItsState();
}

void ACataclysmFloorSourceCharacter::ShowProgress(float Now)
{
	if (Look)
	{
		Look->SetProgress(Now);
	}
}

void ACataclysmFloorSourceCharacter::ShowUsedUp()
{
	if (bLooksUsedUp)
	{
		return;
	}
	bLooksUsedUp = true;
	ShowItsState();
	if (Look)
	{
		FCataclysmPlacedThingRoom::GiveUpRoom(*this, *Look);
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	}
}

void ACataclysmFloorSourceCharacter::ShowItsState()
{
	const UAbilitySystemComponent* Its = Look ? GetAbilitySystemComponent() : nullptr;
	if (!Its)
	{
		return;
	}
	// A BLOW WAKES IT TOO, so it answers the first one.
	const float Health = Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	const float Most = Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	Look->SetState(bLooksUsedUp ? ECataclysmPlacedState::Gone
		: Health < 0.5f * Most ? ECataclysmPlacedState::Damaged
		: bLooksAwake || Health < Most ? ECataclysmPlacedState::Awake : ECataclysmPlacedState::Unused);
}

void ACataclysmFloorSourceCharacter::HandleDeath()
{
	// REMEMBERED BEFORE, for the death takes the actor away.
	const bool bWasDead = UCataclysmSkillEffects::IsDead(this);
	const FCataclysmPlacedMemory Was = ACataclysmPlacedWreck::Remember(this);
	Super::HandleDeath();
	if (!bWasDead && UCataclysmSkillEffects::IsDead(this)
		&& ACataclysmPlacedWreck::Leave(Was, ECataclysmPlacedState::Gone, /*bAtOnce=*/false))
	{
		SetActorHiddenInGame(true);
	}
}
