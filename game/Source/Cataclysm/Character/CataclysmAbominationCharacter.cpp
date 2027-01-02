// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmAbominationCharacter.h"

#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Cataclysm.h"
#include "Character/CataclysmAbominationLooks.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmFloorSourceCharacter.h"
#include "Character/CataclysmUnburiedCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Engine/World.h"
#include "EngineUtils.h"

/** As the Gatekeeper's fire from afar. */
const TCHAR* ACataclysmAbominationCharacter::ThrowTags = TEXT("Type.AOE.PointBlank, Type.Ranged");

static_assert(ACataclysmAbominationCharacter::FeedSeconds < ACataclysmAbominationCharacter::FeedEverySeconds,
	"One Feed must be over before the next begins.");

namespace
{
	/** A circle strikes at the height of a body's middle: along the floor itself it would fall short of what is marked. */
	const FVector AbominationStrikesFrom(0.0, 0.0, 90.0);
}

ACataclysmAbominationCharacter::ACataclysmAbominationCharacter()
{
	PhaseHealthFractions = {RisesAtHealthFraction};
	MeleeReachCm = SweepRadiusCm;
}

float ACataclysmAbominationCharacter::SizeFor(int32 CitiesFallen, int32 Killed)
{
	return FMath::Clamp(1.0f + GrowsForEach * static_cast<float>(FMath::Max(0, CitiesFallen) + FMath::Max(0, Killed)), 1.0f,
						Moves::FullSize);
}

TArray<FCataclysmEnemyAbility> ACataclysmAbominationCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility Fall;
	Fall.Name = TEXT("Fall");
	Fall.MaxRangeCm = FallRadiusCm;
	Fall.CooldownSeconds = FallCooldownSeconds;
	Fall.WindUpSeconds = Moves::CreepFall.BlowSeconds;
	Fall.DamagePercent = FallDamagePercent;
	Fall.Shape = ECataclysmSkillShape::Strike;
	Fall.MarkerRadiusCm = FallRadiusCm;

	FCataclysmEnemyAbility Throw;
	Throw.Name = TEXT("Throw");
	Throw.Phase = 2;
	Throw.MaxRangeCm = ThrowReachCm;
	Throw.CooldownSeconds = ThrowCooldownSeconds;
	Throw.WindUpSeconds = Moves::UpThrow.BlowSeconds;
	Throw.DamagePercent = ThrowDamagePercent;
	Throw.Shape = ECataclysmSkillShape::Strike;
	Throw.MarkerRadiusCm = ThrowRadiusCm;
	// ITS OWN MARK, where the corpse comes down and not round itself.
	Throw.bDrawsNoMarker = true;

	FCataclysmEnemyAbility Sweep;
	Sweep.Name = TEXT("Sweep");
	Sweep.MaxRangeCm = SweepRadiusCm;
	Sweep.WindUpSeconds = Moves::CreepSweepRight.BlowSeconds;
	Sweep.DamagePercent = SweepDamagePercent;
	Sweep.Shape = ECataclysmSkillShape::Strike;
	Sweep.MarkerRadiusCm = SweepRadiusCm;
	Sweep.ConeAngleDegrees = 180.0f;
	Sweep.bIsBasicAttack = true;

	return {Fall, Throw, Sweep};
}

void ACataclysmAbominationCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	DismissTheMark();
	if (Index == FallAbility)
	{
		WindUpWith(Index, StandsUpright() ? Moves::UpFall : Moves::CreepFall);
	}
	else if (Index == ThrowAbility)
	{
		const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
		const FVector Aim = Brain && Brain->WindingUpAbility == Index
			? Brain->WindUpAimedAt
			: ACataclysmEnemyController::FloorUnder(this, (Target ? Target : this)->GetActorLocation());
		// A THOUGHT LONGER THAN ITS WARNING, as the brain's own marks are: the blow lands when the brain next thinks.
		Mark = ACataclysmTelegraphMarker::ShowCircle(
			this, Aim, ThrowRadiusCm, Moves::UpThrow.BlowSeconds + ACataclysmEnemyController::ThinkIntervalSeconds);
		WillThrowTo({Aim});
		WindUpWith(Index, Moves::UpThrow);
	}
	else if (Index == SweepAbility)
	{
		BeginTheSweep(Index);
	}
}

void ACataclysmAbominationCharacter::UseEnemyAbility(int32 Index, AActor*, const FVector& AimedAt)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	PendingWindUpAbility = INDEX_NONE;
	NoteItsBlowHasLanded();
	if (Index == FallAbility)
	{
		const FVector Feet = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
		// ITS LOOK IS THIS BLOW'S PICTURE: drawn under the boss's own rows, it stands in the place of the burst every blow draws.
		const FCataclysmEnemyVisuals::FScopedAttack Its(this, FCataclysmAbominationLooks::Fall, FCataclysmAbominationLooks::Owner);
		FCataclysmAbominationLooks::FallOn(*this, Feet, GetActorRotation().Yaw, FallRadiusCm, /*bCrushes=*/false);
		StrikeThese(UCataclysmTargeting::FindEnemiesInSphere(World, this, Feet + AbominationStrikesFrom, FallRadiusCm),
					FallDamagePercent, SoulHarvestTags, TEXT("Fall"));
		LieFor(Moves::CreepFall.AfterTheBlowSeconds());
	}
	else if (Index == ThrowAbility)
	{
		DismissTheMark();
		// ITS LOOK IS THIS BLOW'S PICTURE: drawn under the boss's own rows, it stands in the place of the burst every blow draws.
		const FCataclysmEnemyVisuals::FScopedAttack Its(this, FCataclysmAbominationLooks::Burst, FCataclysmAbominationLooks::Owner);
		FCataclysmAbominationLooks::BurstAt(*this, AimedAt, ThrowRadiusCm);
		StrikeThese(UCataclysmTargeting::FindEnemiesInSphere(World, this, AimedAt + AbominationStrikesFrom, ThrowRadiusCm),
					ThrowDamagePercent, ThrowTags, TEXT("Throw"));
		RaiseTheThrown(AimedAt);
	}
	else if (Index == SweepAbility)
	{
		StrikeWithTheSweep(AimedAt, SweepRadiusCm, SweepDamagePercent);
	}
}

void ACataclysmAbominationCharacter::RaiseTheThrown(const FVector& At)
{
	ACataclysmDungeonGameMode* Floor = ACataclysmDungeonGameMode::InWorld(GetWorld());
	if (!Floor || ThrownAlive().Num() >= MostThrownAlive)
	{
		return;
	}
	ACataclysmUnburiedCharacter* One =
		Cast<ACataclysmUnburiedCharacter>(Floor->RaiseACommon(ECataclysmDungeonCreature::Unburied, At));
	if (!One)
	{
		return;
	}
	// WHERE IT LANDED: a floor places a creature in the middle of a cell.
	const double Stands = One->GetActorLocation().Z;
	One->SetActorLocation(FVector(At.X, At.Y, Stands));
	One->ClimbOut(Stands, ThrownClimbsSeconds, At);
	Thrown.RemoveAll([](const TWeakObjectPtr<ACataclysmUnburiedCharacter>& Gone) { return !Gone.IsValid(); });
	Thrown.Add(One);
}

TArray<ACataclysmUnburiedCharacter*> ACataclysmAbominationCharacter::ThrownAlive() const
{
	TArray<ACataclysmUnburiedCharacter*> Alive;
	for (const TWeakObjectPtr<ACataclysmUnburiedCharacter>& One : Thrown)
	{
		if (One.IsValid() && !UCataclysmSkillEffects::IsDead(One.Get()))
		{
			Alive.Add(One.Get());
		}
	}
	return Alive;
}

// ----------------------------------------------------------------------
// The Feed. Between two attacks: it begins while none of its runs, and it begins none until it is over.
// ----------------------------------------------------------------------

TArray<ACataclysmEnemyCharacter*> ACataclysmAbominationCharacter::TheDeadNearIt() const
{
	TArray<ACataclysmEnemyCharacter*> Near;
	for (TActorIterator<ACataclysmEnemyCharacter> It(GetWorld()); It; ++It)
	{
		ACataclysmEnemyCharacter* One = *It;
		if (One != this && IsValid(One) && !UCataclysmSkillEffects::IsDead(One) && !One->IsBoss() && !One->bCannotBeHurt
			&& !One->IsA<ACataclysmFloorSourceCharacter>() && !One->IsAnIllusion() && !One->TakesNoHostileAction()
			&& One->GetGenericTeamId() == GetGenericTeamId() && !One->RunsToItsEater.IsValid()
			&& FVector::Dist2D(One->GetActorLocation(), GetActorLocation()) <= FeedReachCm)
		{
			Near.Add(One);
		}
	}
	const FVector Here = GetActorLocation();
	Near.Sort([&Here](const ACataclysmEnemyCharacter& A, const ACataclysmEnemyCharacter& B)
	{
		return FVector::DistSquared2D(A.GetActorLocation(), Here) < FVector::DistSquared2D(B.GetActorLocation(), Here);
	});
	return Near;
}

TArray<ACataclysmEnemyCharacter*> ACataclysmAbominationCharacter::OnTheirWay() const
{
	TArray<ACataclysmEnemyCharacter*> Coming;
	for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& One : Chosen)
	{
		// ONE THAT HAS DIED OR GONE OVER TO THE PLAYER comes no more.
		if (One.IsValid() && !UCataclysmSkillEffects::IsDead(One.Get()) && One->GetGenericTeamId() == GetGenericTeamId())
		{
			Coming.Add(One.Get());
		}
	}
	return Coming;
}

bool ACataclysmAbominationCharacter::BeginToFeed()
{
	TArray<ACataclysmEnemyCharacter*> Near = TheDeadNearIt();
	if (IsFeeding() || Near.IsEmpty())
	{
		return false;
	}
	Near.SetNum(FMath::Min(Near.Num(), CurrentPhase() > 1 ? FeedsOnFromHalfHealth : FeedsOn));
	Chosen.Reset();
	for (ACataclysmEnemyCharacter* One : Near)
	{
		One->RunsToItsEater = this;
		Chosen.Add(One);
	}
	NextFeedInSeconds = FeedEverySeconds;
	FeedSecondsLeft = FeedSeconds;
	OpenTheChest();
	UE_LOG(LogCataclysm, Log, TEXT("%s begins to feed: %d of the dead run to it"), *GetNameSafe(this), Chosen.Num());
	return true;
}

void ACataclysmAbominationCharacter::StepTheFeed(float DeltaSeconds)
{
	// FROM THE START OF ONE TO THE START OF THE NEXT, so it runs on while it feeds.
	if (IsFeeding() || FightsSomebody())
	{
		NextFeedInSeconds -= DeltaSeconds;
	}
	if (IsFeeding())
	{
		FeedSecondsLeft -= DeltaSeconds;
		SpinThreadsTo(TArray<AActor*>(OnTheirWay()));
		for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& One : Chosen)
		{
			if (One.IsValid() && One->GetGenericTeamId() != GetGenericTeamId())
			{
				// GONE OVER TO THE PLAYER on its way: its feet are its own again at once.
				One->RunsToItsEater.Reset();
			}
		}
		for (ACataclysmEnemyCharacter* One : OnTheirWay())
		{
			const double Between = FVector::Dist2D(One->GetActorLocation(), GetActorLocation())
				- GetCapsuleComponent()->GetScaledCapsuleRadius() - One->GetCapsuleComponent()->GetScaledCapsuleRadius();
			if (Between <= FeedArrivesWithinCm)
			{
				Eat(*One);
			}
		}
		if (FeedSecondsLeft <= 0.0f || OnTheirWay().IsEmpty() || IsChangingPhase() || UCataclysmSkillEffects::CannotAct(this))
		{
			EndTheFeed();
		}
		return;
	}
	if (!FightsSomebody() || UCataclysmSkillEffects::CannotAct(this))
	{
		return;
	}
	if (NextFeedInSeconds <= 0.0f && NoAttackOfItsRuns() && !IsBusyWithItsBody() && !IsChangingPhase())
	{
		// WITH NOBODY NEAR IT WAITS, and begins as soon as somebody is.
		BeginToFeed();
	}
}

void ACataclysmAbominationCharacter::Eat(ACataclysmEnemyCharacter& One)
{
	using Vital = UCataclysmVitalAttributeSet;
	One.RunsToItsEater.Reset();
	// IT PAYS NOBODY: the player did not kill it.
	One.bDiesUnpaid = true;
	if (UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(&One))
	{
		Theirs->SetNumericAttributeBase(Vital::GetHealthAttribute(), 0.0f);
	}
	One.HandleDeath();
	// NOTHING OF IT IS LEFT: what it falls into goes into the hole.
	FCataclysmAbominationLooks::DrawIn(*this, One);
	One.SetActorHiddenInGame(true);
	FlareUp();
	if (UAbilitySystemComponent* Mine = UCataclysmTargeting::AbilitySystemOf(this))
	{
		UCataclysmRegeneration::TopUp(*Mine, Vital::GetHealthAttribute(), Vital::GetMaxHealthAttribute(),
									  Mine->GetNumericAttribute(Vital::GetMaxHealthAttribute()) * FeedHealthShare);
	}
	UE_LOG(LogCataclysm, Log, TEXT("%s eats %s"), *GetNameSafe(this), *GetNameSafe(&One));
}

void ACataclysmAbominationCharacter::EndTheFeed()
{
	for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& One : Chosen)
	{
		if (One.IsValid())
		{
			One->RunsToItsEater.Reset();
		}
	}
	Chosen.Reset();
	SpinThreadsTo({});
	FeedSecondsLeft = 0.0f;
	CloseTheChest();
}

void ACataclysmAbominationCharacter::DismissTheMark()
{
	if (Mark.IsValid())
	{
		Mark->Dismiss();
	}
	Mark.Reset();
}

void ACataclysmAbominationCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (Mark.IsValid() && (!Brain || Brain->WindingUpAbility != ThrowAbility))
	{
		// BROKEN OFF: nothing comes down there.
		DismissTheMark();
	}
	StepTheFeed(DeltaSeconds);
}

void ACataclysmAbominationCharacter::HandleDeath()
{
	Super::HandleDeath();
	if (UCataclysmSkillEffects::IsDead(this))
	{
		DismissTheMark();
		EndTheFeed();
	}
}

void ACataclysmAbominationCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	DismissTheMark();
	EndTheFeed();
	Super::EndPlay(EndPlayReason);
}
