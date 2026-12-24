// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmSupplyWagon.h"

#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Cataclysm.h"
#include "Character/CataclysmBodyParts.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Dungeon/CataclysmSupplyWagonLook.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace
{
	/** It looks this far ahead of its front for what stands there, and turns no faster than this. */
	constexpr float WagonLookAheadCm = 40.0f;
	constexpr float WagonTurnDegreesPerSecond = 60.0f;
	constexpr float WagonAimsAheadCm = 150.0f;

	/** What stands in its way is looked for in a ball a little narrower than the wagon, clear of the ground. */
	constexpr float WagonBallCm = 80.0f;
	constexpr float WagonBallAboveGroundCm = 95.0f;

	/** The next free place of its way is looked for every so far. */
	constexpr float WagonNextPlaceEveryCm = 50.0f;
}

// ---------------------------------------------------------------------------------------------------------------------
// The wagon that can be struck
// ---------------------------------------------------------------------------------------------------------------------

ACataclysmSupplyWagonCharacter::ACataclysmSupplyWagonCharacter()
{
	GetCapsuleComponent()->InitCapsuleSize(RadiusCm, RadiusCm);
	if (PlaceholderBody)
	{
		PlaceholderBody->SetVisibility(false);
	}
}

void ACataclysmSupplyWagonCharacter::SetSafe(bool bSafe)
{
	if (bCannotBeHurt != bSafe)
	{
		bCannotBeHurt = bSafe;
		RefreshPassThroughBody();
	}
}

void ACataclysmSupplyWagonCharacter::LimitABlow(const AActor* Struck, const AActor* By, bool bIsDamageOverTime,
												 float MaxHealth, FCataclysmDamageResult& Resolved)
{
	if (!Struck || !Struck->IsA<ACataclysmSupplyWagonCharacter>())
	{
		return;
	}
	// BY THE STRIKER'S SIDE AND NOT BY WHO IS HOSTILE NOW, so a maddened player's blows do not break their own wagon.
	const ACataclysmCharacterBase* Striker = Cast<ACataclysmCharacterBase>(By);
	// WHAT A FLOOR'S RULE PLACES, a beacon or a spire, is of the monsters' side and is the floor's danger all the same.
	const bool bCounts = !bIsDamageOverTime && Striker && !Striker->IsA<ACataclysmFloorSourceCharacter>()
		&& Striker->GetGenericTeamId() == UCataclysmTeams::IdFor(ECataclysmTeam::Monsters);
	const float Most = bCounts ? FMath::Max(0.0f, MaxHealth) * MostShareOfOneBlow : 0.0f;
	Resolved.DealtToHealth = FMath::Min(Resolved.DealtToHealth, Most);
}

// ---------------------------------------------------------------------------------------------------------------------
// The wagon
// ---------------------------------------------------------------------------------------------------------------------

ACataclysmSupplyWagon::ACataclysmSupplyWagon()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	RootComponent = Root;
	Look = CreateDefaultSubobject<UCataclysmSupplyWagonLook>(TEXT("Look"));
	Look->SetupAttachment(Root);
}

void ACataclysmSupplyWagon::Begin(const FCataclysmFloorWay& InWay, ACataclysmSupplyWagonCharacter* InBody, float AlongCm,
								  float InBossRoomBeginsCm, bool bInAside)
{
	Way = InWay;
	Body = InBody;
	BossRoomBeginsCm = InBossRoomBeginsCm;
	bAside = bInAside;
	Along = FMath::Clamp(AlongCm, 0.0f, Way.LengthCm());
	const FVector Ahead = Way.At(Along + WagonAimsAheadCm) - Way.At(Along);
	Yaw = Ahead.IsNearlyZero(1.0) ? 0.0f : static_cast<float>(Ahead.Rotation().Yaw);
	Look->Begin();
	PutAt(Along, 0.0f);
	State = bAside ? ECataclysmWagonState::StandsAside : ECataclysmWagonState::WaitsForThePlayer;
	if (Body.IsValid())
	{
		Body->SetSafe(bAside);
	}
}

void ACataclysmSupplyWagon::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UWorld* World = GetWorld();
	const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
	Step(DeltaSeconds, Controller ? Controller->GetPawn() : nullptr);
}

void ACataclysmSupplyWagon::Step(float Seconds, const AActor* Escort)
{
	if (Way.IsEmpty() || Seconds <= 0.0f || State == ECataclysmWagonState::Destroyed)
	{
		return;
	}
	if (!Body.IsValid() || UCataclysmSkillEffects::IsDead(Body.Get()))
	{
		SetState(ECataclysmWagonState::Destroyed);
		return;
	}
	Look->SetCondition(HealthShare() < UCataclysmSupplyWagonLook::DamagedBelow ? ECataclysmWagonCondition::Damaged
																			   : ECataclysmWagonCondition::Whole);
	if (State == ECataclysmWagonState::Delivered || State == ECataclysmWagonState::StandsAside)
	{
		return;
	}

	const float StopsAt = StopsAtCm();
	if (Along >= StopsAt)
	{
		HeldUpSeconds = 0.0f;
		SetState(bBossStands ? ECataclysmWagonState::WaitsForTheBoss : ECataclysmWagonState::AtTheWayOut);
		return;
	}
	if (!IsValid(Escort) || UCataclysmSkillEffects::IsDead(Escort)
		|| FVector::Dist2D(Escort->GetActorLocation(), Ground) > EscortWithinCm)
	{
		// HELD UP IS COUNTED ONLY WHILE THE PLAYER IS WITH IT, and is kept while they step away and come back.
		SetState(ECataclysmWagonState::WaitsForThePlayer);
		return;
	}
	if (Way.IsShutBetween(Along, Along + HalfLengthCm + WagonLookAheadCm))
	{
		HeldUpSeconds = 0.0f;
		SetState(ECataclysmWagonState::WaitsForABarrier);
		return;
	}

	const float Next = FMath::Min(Along + RollCmPerSecond * Seconds, StopsAt);
	if (!IsHeldUpAt(Next))
	{
		HeldUpSeconds = 0.0f;
		PutAt(Next, Seconds);
		SetState(ECataclysmWagonState::Rolling);
		return;
	}

	// NEAR ENOUGH TO THE END ALREADY, which the stairs themselves may stand before: it is there, and nothing is blocked.
	if (!bBossStands && IsAtTheWayOut())
	{
		SetState(ECataclysmWagonState::AtTheWayOut);
		return;
	}

	SetState(ECataclysmWagonState::Blocked);
	HeldUpSeconds += Seconds;
	if (HeldUpSeconds < HeldUpAtMostSeconds)
	{
		return;
	}
	HeldUpSeconds = 0.0f;

	// THE NEXT FREE PLACE OF ITS WAY, and never one behind a barrier that is shut. With none free it is looked for again
	// ten seconds later: what stands there is alive and moves, or the end of the way is nearer than the stairs ask for.
	for (float There = Along + WagonNextPlaceEveryCm; There < StopsAt + WagonNextPlaceEveryCm; There += WagonNextPlaceEveryCm)
	{
		const float At = FMath::Min(There, StopsAt);
		if (Way.IsShutBetween(Along, At + HalfLengthCm))
		{
			return;
		}
		if (IsFreeAt(At))
		{
			UE_LOG(LogCataclysm, Log, TEXT("Supply Lines: the wagon was held up and is set %.1f m further along its way"),
				   (At - Along) / 100.0f);
			PutAt(At, HeldUpAtMostSeconds);
			SetState(ECataclysmWagonState::Rolling);
			return;
		}
	}
}

void ACataclysmSupplyWagon::Deliver()
{
	if (State != ECataclysmWagonState::Destroyed)
	{
		SetState(ECataclysmWagonState::Delivered);
	}
}

void ACataclysmSupplyWagon::TakeAway()
{
	if (Body.IsValid())
	{
		Body->Destroy();
	}
	Destroy();
}

float ACataclysmSupplyWagon::HealthShare() const
{
	const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Body.Get());
	if (!Its || UCataclysmSkillEffects::IsDead(Body.Get()))
	{
		return 0.0f;
	}
	const float Most = Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	return Most > 0.0f
		? FMath::Clamp(Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) / Most, 0.0f, 1.0f)
		: 0.0f;
}

bool ACataclysmSupplyWagon::HasAWayToGo() const
{
	return !bAside && State != ECataclysmWagonState::Delivered && State != ECataclysmWagonState::Destroyed;
}

TSet<FIntPoint> ACataclysmSupplyWagon::CellsStillToRoll() const
{
	return HasAWayToGo() ? Way.CellsBetween(Along, Way.LengthCm()) : TSet<FIntPoint>();
}

float ACataclysmSupplyWagon::NearestToItsWayCm(const FVector& Where) const
{
	return HasAWayToGo() ? Way.NearestCm(Where, Along) : TNumericLimits<float>::Max();
}

float ACataclysmSupplyWagon::StopsAtCm() const
{
	if (!bBossStands)
	{
		return Way.LengthCm();
	}
	const float Before = BossRoomBeginsCm >= 0.0f
		? BossRoomBeginsCm - HalfLengthCm : Way.LengthCm() - BeforeABossWithNoRoomCm;
	return FMath::Clamp(Before, 0.0f, Way.LengthCm());
}

bool ACataclysmSupplyWagon::IsClearOf(const FVector& Middle, float RadiusCm) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return true;
	}
	FCollisionQueryParams Query(SCENE_QUERY_STAT(CataclysmSupplyWagon), /*bInTraceComplex=*/false, this);
	Query.AddIgnoredActor(Body.Get());
	const FCollisionShape Ball = FCollisionShape::MakeSphere(RadiusCm);

	// SOMETHING SOLID, WHICH A SET-DOWN OBJECT IS.
	if (World->OverlapAnyTestByObjectType(Middle, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), Ball, Query))
	{
		return false;
	}

	// OR A BODY THAT IS NOT OF THE PLAYER'S SIDE. The player and theirs stand in the wagon's way without stopping it.
	TArray<FOverlapResult> There;
	World->OverlapMultiByObjectType(There, Middle, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), Ball, Query);
	const auto IsInTheWay = [](const ACataclysmCharacterBase* Who)
	{
		return Who && !UCataclysmSkillEffects::IsDead(Who) && !Who->PassesThroughEveryBody()
			&& Who->GetGenericTeamId() != UCataclysmTeams::IdFor(ECataclysmTeam::Players);
	};
	if (There.ContainsByPredicate([&IsInTheWay](const FOverlapResult& One)
		{
			return IsInTheWay(Cast<ACataclysmCharacterBase>(One.GetActor()));
		}))
	{
		return false;
	}

	// AND ITS ARMS, LEGS AND TAIL, which are in no physics scene. Issue #3032.
	UCataclysmBodyParts* Parts = UCataclysmBodyParts::In(World);
	return !Parts || !Parts->MayReachInto(Middle, RadiusCm).ContainsByPredicate([&](const UCataclysmBodyParts::FNear& Near)
	{
		return Near.Character != Body.Get() && IsInTheWay(Near.Character) && Parts->Touches(Near, Middle, RadiusCm);
	});
}

bool ACataclysmSupplyWagon::IsHeldUpAt(float AtCm) const
{
	// BEFORE ITS FRONT ONLY: an enemy that strikes it from the side or from behind does not hold it.
	const FVector Here = Way.At(AtCm);
	const FVector Forward = FRotator(0.0f, Yaw, 0.0f).Vector();
	return !IsClearOf(Here + Forward * (HalfLengthCm - WagonBallCm + WagonLookAheadCm)
						  + FVector(0.0, 0.0, WagonBallAboveGroundCm), WagonBallCm);
}

bool ACataclysmSupplyWagon::IsFreeAt(float AtCm) const
{
	const FVector Here = Way.At(AtCm);
	const FVector Ahead = Way.At(AtCm + WagonAimsAheadCm) - Here;
	const FVector Forward = Ahead.IsNearlyZero(1.0) ? FRotator(0.0f, Yaw, 0.0f).Vector() : Ahead.GetSafeNormal2D();
	const FVector Up(0.0, 0.0, WagonBallAboveGroundCm);
	for (const float From : {WagonBallCm - HalfLengthCm, 0.0f, HalfLengthCm - WagonBallCm + WagonLookAheadCm})
	{
		if (!IsClearOf(Here + Forward * From + Up, WagonBallCm))
		{
			return false;
		}
	}
	return true;
}

void ACataclysmSupplyWagon::PutAt(float AtCm, float Seconds)
{
	Along = AtCm;
	Ground = Way.At(Along);
	const FVector Ahead = Way.At(Along + WagonAimsAheadCm) - Ground;
	if (!Ahead.IsNearlyZero(1.0))
	{
		Yaw = FMath::FixedTurn(Yaw, static_cast<float>(Ahead.Rotation().Yaw), WagonTurnDegreesPerSecond * Seconds);
	}
	SetActorLocationAndRotation(Ground, FRotator(0.0f, Yaw, 0.0f));
	Look->SetRolled(Along);
	if (Body.IsValid())
	{
		Body->SetActorLocationAndRotation(
			Ground + FVector(0.0, 0.0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), FRotator(0.0f, Yaw, 0.0f));
	}
}

void ACataclysmSupplyWagon::SetState(ECataclysmWagonState NewState)
{
	if (State == NewState)
	{
		return;
	}
	State = NewState;
	UE_LOG(LogCataclysm, Log, TEXT("Supply Lines: %s; %.0f of %.0f m rolled, %.0f%% of its health left"),
		   *UEnum::GetValueAsString(NewState), Along / 100.0f, Way.LengthCm() / 100.0f, HealthShare() * 100.0f);
	if (Body.IsValid())
	{
		Body->SetSafe(NewState == ECataclysmWagonState::WaitsForTheBoss || NewState == ECataclysmWagonState::Delivered
					  || NewState == ECataclysmWagonState::StandsAside);
	}
	Look->SetRolling(NewState == ECataclysmWagonState::Rolling);
	if (NewState == ECataclysmWagonState::Destroyed)
	{
		// THE WRECK LIES THERE UNTIL THE FLOOR IS LEFT.
		Look->SetCondition(ECataclysmWagonCondition::Broken);
	}
}
