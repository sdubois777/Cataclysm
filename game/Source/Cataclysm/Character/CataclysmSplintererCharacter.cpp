// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmSplintererCharacter.h"

#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmVoidBodies.h"
#include "Components/CapsuleComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"

// THE ARCHER'S ARROW'S: a thing that flies and is no spell.
const TCHAR* ACataclysmSplintererCharacter::ShardTags = TEXT("Type.Ranged, Type.Projectile");

ACataclysmSplintererCharacter::ACataclysmSplintererCharacter()
{
	ArchetypeRow = TEXT("Splinterer");
	CreatureLabel = TEXT("Splinterer");
	Wear(FCataclysmVoidBodies::Splinterer(), {TEXT("Step Through"), TEXT("Shard")});
	AbilitiesItStandsFor = {ShardAbility};

	MeleeReachCm = ShardReachCm;
	AttackIntervalSeconds = DesignedAttackIntervalSeconds;
	ResistancePercent = DesignedResistancePercent;
	CritChancePercent = DesignedCritChancePercent;
	CritMultiplierPercent = DesignedCritMultiplierPercent;
	EvasionPercent = DesignedEvasionPercent;
	EnergyShieldFraction = DesignedEnergyShieldFraction;
	NoticeRadiusCm = ShardReachCm;
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);
}

TArray<FCataclysmEnemyAbility> ACataclysmSplintererCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility Step;
	Step.Name = TEXT("Step Through");
	Step.MaxRangeCm = StepsWithinCm;
	Step.CooldownSeconds = StepCooldownSeconds;
	// NOT A MOVEMENT TO ITS BRAIN, which would turn it to its target first and mark a lane. It goes at once, whichever way it
	// faces; what keeps a creature from moving itself is asked below.
	Step.Shape = ECataclysmSkillShape::Strike;
	Step.bDrawsNoMarker = true;

	FCataclysmEnemyAbility Shard;
	Shard.Name = TEXT("Shard");
	Shard.MaxRangeCm = ShardReachCm;
	Shard.WindUpSeconds = ShardWindUpSeconds;
	Shard.DamagePercent = ShardDamagePercent;
	Shard.Shape = ECataclysmSkillShape::Strike;
	Shard.MarkerRadiusCm = ShardRadiusCm;
	// ITS LANE BEGINS BESIDE ITS TARGET and not at itself, so it marks it itself.
	Shard.bDrawsNoMarker = true;
	Shard.bIsBasicAttack = true;

	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (const AActor* Target = Brain ? Brain->CurrentTarget.Get() : nullptr)
	{
		// THE SEARCH FOR A PLACE LAST, and only with somebody near enough.
		FVector Place;
		const bool bNear = FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) <= StepsWithinCm;
		if (UCataclysmSkillEffects::IsPinned(this) || IsKeptFromMovingItself() || ACataclysmTerrain::IsHeldInAPit(this)
			|| (bNear && !FindsAWayOut(FeetOf(Target), Place)))
		{
			Step.Phase = PhaseNeverReached;
		}
	}
	return {Step, Shard};
}

bool ACataclysmSplintererCharacter::HasAClearShotAt(const AActor* Target) const
{
	const UWorld* World = GetWorld();
	if (!World || !IsValid(Target))
	{
		return false;
	}
	// AS THE CORRUPTED SENTINEL LOOKS: middle to middle, both bodies left out.
	FCollisionQueryParams Query(SCENE_QUERY_STAT(CataclysmSplintererClearShot), /*bInTraceComplex=*/false, this);
	Query.AddIgnoredActor(Target);
	FHitResult Blocked;
	return !World->LineTraceSingleByChannel(Blocked, GetActorLocation(), Target->GetActorLocation(), ECC_Visibility, Query);
}

// ---- The shard -------------------------------------------------------------------------------------------------------

bool ACataclysmSplintererCharacter::FindsATear(const FVector& Feet, FVector& OutTear, FVector& OutEnd) const
{
	const UWorld* World = GetWorld();
	const FVector ToIt = (GetActorLocation() - Feet).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	constexpr int32 Ways = 16;
	constexpr float WayDegrees = 360.0f / Ways;
	const int32 First = FMath::RandRange(0, Ways - 1);
	double Longest = 0.0;
	for (int32 Step = 0; Step < Ways; ++Step)
	{
		const float Turn = FRotator::NormalizeAxis(((First + Step) % Ways) * WayDegrees);
		if (FMath::Abs(Turn) < TearOffTheWayToItDegrees)
		{
			continue;
		}
		const FVector Way = ToIt.RotateAngleAxis(Turn, FVector::UpVector);
		const double Free = ACataclysmDungeonFloor::FloorAlong(World, Feet, Way, TearFromTheTargetCm);
		// THE FIRST SIDE WITH ALL OF IT, drawn by lot; else the one with the most.
		if (Free > Longest)
		{
			Longest = Free;
			OutTear = Feet + Way * Free;
			OutEnd = OutTear - Way * ACataclysmDungeonFloor::FloorAlong(World, OutTear, -Way, ShardLaneCm);
			if (Free >= TearFromTheTargetCm)
			{
				return true;
			}
		}
	}
	return Longest >= TearAtLeastCm;
}

void ACataclysmSplintererCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	Super::BeginEnemyAbilityWindUp(Index, Target);
	if (Index != ShardAbility || !Target)
	{
		return;
	}
	const FVector Feet = ACataclysmEnemyController::FloorUnder(this, Target->GetActorLocation());
	if (!FindsATear(Feet, TearAt, LaneTo))
	{
		// WALLED IN ON EVERY SIDE BUT ITS OWN: out of the air before itself, as any shooter's.
		const FVector Way = (GetActorLocation() - Feet).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
		TearAt = Feet + Way * FMath::Min(static_cast<double>(TearFromTheTargetCm), FVector::Dist2D(GetActorLocation(), Feet));
		LaneTo = TearAt - Way * ACataclysmDungeonFloor::FloorAlong(GetWorld(), TearAt, -Way, ShardLaneCm);
	}
	MarkUntilTheStrike(ShardAbility, ACataclysmTelegraphMarker::ShowNarrowLine(
		this, TearAt, LaneTo, ShardRadiusCm, ShardWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
}

void ACataclysmSplintererCharacter::UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt)
{
	if (!GetWorld())
	{
		return;
	}
	if (Index == StepAbility)
	{
		if (FindsAWayOut(Target ? FeetOf(Target) : AimedAt, ComesOutAt))
		{
			GoIn();
		}
		return;
	}
	if (Index != ShardAbility)
	{
		return;
	}
	if (OwnMarkersAbility != ShardAbility && !FindsATear(AimedAt, TearAt, LaneTo))
	{
		// WITH NO WARNING OF ITS OWN, as an echo of the past makes its one attack, and nowhere for a tear.
		return;
	}
	DismissOwnMarkers();
	const FVector Up(0.0, 0.0, ShardHighCm);
	// THROUGH EVERYBODY IN ITS LANE, not into the first.
	LastShotFired = ACataclysmProjectile::Fire(
		this, TearAt + Up, LaneTo + Up, ShardRadiusCm, ShardSpeedCmPerSecond, /*InPierce=*/100, /*bInReturns=*/false,
		ShardDamagePercent, UCataclysmSkillShapes::TagsFromCell(ShardTags), /*bInBurns=*/false);
}

// ---- Stepping through ------------------------------------------------------------------------------------------------

bool ACataclysmSplintererCharacter::FindsAWayOut(const FVector& Near, FVector& OutPlace) const
{
	const UWorld* World = GetWorld();
	const FVector Feet = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
	const FVector Away = (Feet - Near).GetSafeNormal2D(UE_SMALL_NUMBER, GetActorForwardVector().GetSafeNormal2D());
	constexpr int32 Ways = 16;
	double Longest = 0.0;
	for (int32 Step = 0; Step < Ways; ++Step)
	{
		// STRAIGHT AWAY FROM THEM FIRST, and then to either hand of that.
		const double Turn = 360.0 / Ways * ((Step + 1) / 2) * (Step % 2 ? 1.0 : -1.0);
		const FVector Way = Away.RotateAngleAxis(Turn, FVector::UpVector);
		const double Free = ACataclysmDungeonFloor::FloorAlong(World, Feet, Way, StepsAwayCm);
		const FVector Place = Feet + Way * Free;
		// NEVER OUT AGAIN WHERE THEY STAND: past them it must be as far off as it was near.
		if (Free > Longest && Free >= StepsAtLeastCm && FVector::Dist2D(Place, Near) > StepsWithinCm && MayMoveItselfTo(Place))
		{
			Longest = Free;
			OutPlace = Place;
			if (Free >= StepsAwayCm)
			{
				break;
			}
		}
	}
	if (Longest <= 0.0)
	{
		return false;
	}
	OutPlace = ACataclysmEnemyController::FloorUnder(this, OutPlace);
	return true;
}

void ACataclysmSplintererCharacter::BeThere(bool bThere)
{
	// WITH ITS COLLISION OFF NO SEARCH FINDS IT, no blow and no shot. What already burns in it goes on.
	SetActorHiddenInGame(!bThere);
	SetActorEnableCollision(bThere);
	if (bThere)
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}
	else
	{
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->DisableMovement();
	}
}

void ACataclysmSplintererCharacter::GoIn()
{
	GoneSinceSeconds = GetWorld()->GetTimeSeconds();
	BeThere(false);
}

void ACataclysmSplintererCharacter::ComeOut()
{
	GoneSinceSeconds = -1.0;
	const FVector Was = GetActorLocation();
	const FVector Standing = ComesOutAt + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0);
	// THERE FIRST, so the engine looks for room for it: beside whoever stands on that place and not inside them.
	BeThere(true);
	if (TeleportTo(Standing, GetActorRotation(), /*bIsATest=*/false, /*bNoCheck=*/false))
	{
		UCataclysmMovement::NoteRelocatedInstantly(this, Was);
	}
}

void ACataclysmSplintererCharacter::StepItsOwnRules()
{
	const UWorld* World = GetWorld();
	if (World && IsGone() && World->GetTimeSeconds() >= GoneSinceSeconds + GoneSeconds)
	{
		ComeOut();
	}
}

void ACataclysmSplintererCharacter::HandleDeath()
{
	Super::HandleDeath();
	if (UCataclysmSkillEffects::IsDead(this) && IsGone())
	{
		// WHAT BURNED IN IT KILLED IT ON THE WAY: seen to die where it went in, and nobody's target any more.
		GoneSinceSeconds = -1.0;
		SetActorHiddenInGame(false);
	}
}
