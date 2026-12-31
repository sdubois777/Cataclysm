// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmAbyssalWardenBossCharacter.h"

#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmSilence.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Character/CataclysmEnemyController.h"
#include "Components/CapsuleComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

namespace
{
	/** A crack stays until it is closed. The sign is given a life all the same, longer than any fight. */
	constexpr float WardenCrackSignSeconds = 3600.0f;

	/** An ability it may not use now: nobody is this close, so its brain passes it over. */
	constexpr float WardenBossNobodyIsThisClose = -1.0f;

	/** A crack's circle is struck from about the middle of a standing body, as the marked circle is drawn on the floor. */
	const FVector WardenCrackStruckFrom(0.0, 0.0, 90.0);
}

// A LINE BROKEN OPEN FROM WHERE IT STANDS: ground that everything on it is struck by.
const TCHAR* ACataclysmAbyssalWardenBossCharacter::SplitTags = TEXT("Type.AOE, Type.Strike, Type.Melee");

ACataclysmAbyssalWardenBossCharacter::ACataclysmAbyssalWardenBossCharacter()
{
	PhaseHealthFractions = {RowsHealthFraction};
	ResistancePercent = BossResistancePercent;
}

FName ACataclysmAbyssalWardenBossCharacter::FiguresRow() const
{
	return TEXT("Gatekeeper");
}

float ACataclysmAbyssalWardenBossCharacter::DesignedSecondsBetweenAttacks() const
{
	// ITS BRAIN HOLDS EVERY ABILITY BACK BY THIS, so a row of charges needs a shorter one than its swings. The fist asks the
	// same figure, so while the row's next move is refused it is the ordinary one, or it would strike every 0.9 seconds.
	return IsInARow() && MayMakeTheRowsNextMove() ? SecondsBetweenMovesOfARow : Super::DesignedSecondsBetweenAttacks();
}

bool ACataclysmAbyssalWardenBossCharacter::MayMakeTheRowsNextMove() const
{
	return !UCataclysmSilence::IsSilenced(this) && (ChargesLeft > 0 || bARoarLeavesAWayOut);
}

TArray<FCataclysmEnemyAbility> ACataclysmAbyssalWardenBossCharacter::EnemyAbilities() const
{
	TArray<FCataclysmEnemyAbility> Abilities = Super::EnemyAbilities();
	FCataclysmEnemyAbility& Roar = Abilities[MoltenRoarAbility];
	FCataclysmEnemyAbility& Stampede = Abilities[StampedeAbility];
	Stampede.MaxRangeCm = BossStampedeRangeCm;

	FCataclysmEnemyAbility Split;
	Split.Name = TEXT("Split the Floor");
	Split.MaxRangeCm = SplitLengthCm;
	Split.CooldownSeconds = SplitCooldownSeconds;
	Split.WindUpSeconds = SplitWindUpSeconds;
	Split.DamagePercent = SplitDamagePercent;
	// A PROJECTILE, SO ITS BRAIN TURNS IT TO ITS TARGET FIRST. It marks its own lane, which is 12 m long however near the
	// player stands; its brain would end the lane at the player.
	Split.Shape = ECataclysmSkillShape::Projectile;
	Split.MarkerRadiusCm = SplitHalfWidthCm;
	Split.bDrawsNoMarker = true;

	if (IsInARow())
	{
		Split.MaxRangeCm = WardenBossNobodyIsThisClose;
		Stampede.CooldownSeconds = 0.0f;
		Stampede.MinRangeCm = 0.0f;
		Stampede.MaxRangeCm = ChargesLeft > 0 ? BossStampedeRangeCm : WardenBossNobodyIsThisClose;
		// THE ROAR ENDS THE ROW WHEREVER THE LAST CHARGE LEFT IT: the cracks reach where the ring does not.
		Roar.CooldownSeconds = 0.0f;
		Roar.MaxRangeCm = ChargesLeft > 0 ? WardenBossNobodyIsThisClose : 2.0f * BossStampedeRangeCm;
	}
	else if (CurrentPhase() > 1)
	{
		// THE ROAR COMES WITH A ROW, AND A ROW WITH A CHARGE, so a player who stays at its feet is charged past as well.
		Roar.MaxRangeCm = WardenBossNobodyIsThisClose;
		Stampede.MinRangeCm = 0.0f;
		const UWorld* World = GetWorld();
		if (World && World->GetTimeSeconds() < NextRowAtSeconds)
		{
			Stampede.MaxRangeCm = WardenBossNobodyIsThisClose;
		}
	}
	if (!bARoarLeavesAWayOut)
	{
		Roar.MaxRangeCm = WardenBossNobodyIsThisClose;
	}
	Abilities.Add(Split);
	return Abilities;
}

int32 ACataclysmAbyssalWardenBossCharacter::AbilityChosenFirst() const
{
	return ChargesLeft > 0 ? StampedeAbility : bRoarEndsTheRow ? MoltenRoarAbility : INDEX_NONE;
}

void ACataclysmAbyssalWardenBossCharacter::BeginARow()
{
	ChargesLeft = ChargesInARow;
	bRoarEndsTheRow = true;
	const UWorld* World = GetWorld();
	RowGivenUpAtSeconds = (World ? World->GetTimeSeconds() : 0.0) + RowGivenUpAfterSeconds;
}

void ACataclysmAbyssalWardenBossCharacter::EndTheRow()
{
	ChargesLeft = 0;
	bRoarEndsTheRow = false;
	const UWorld* World = GetWorld();
	NextRowAtSeconds = (World ? World->GetTimeSeconds() : 0.0) + SecondsBetweenRows;
}

void ACataclysmAbyssalWardenBossCharacter::PlayPhaseChangeClip(float Seconds)
{
	PlayOneShot(MoltenRoarAnimation, Seconds);
	BeginARow();
	RowGivenUpAtSeconds += Seconds;
}

void ACataclysmAbyssalWardenBossCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	DismissItsMarkers();
	if (Index == SplitTheFloorAbility)
	{
		PlayOneShot(MoltenRoarAnimation, SplitWindUpSeconds);
		MarkTheSplit(Target);
		return;
	}
	if (Index == MoltenRoarAbility && !MarkTheRoar(Target))
	{
		return;
	}
	Super::BeginEnemyAbilityWindUp(Index, Target);
}

void ACataclysmAbyssalWardenBossCharacter::UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	RowGivenUpAtSeconds = World->GetTimeSeconds() + RowGivenUpAfterSeconds;
	switch (Index)
	{
	case MoltenRoarAbility:
		LandTheRoar();
		// NOT A ROAR IT HAD BEGUN BEFORE HALF HEALTH: the first row begins there and its charges are still to come.
		if (ChargesLeft == 0)
		{
			EndTheRow();
		}
		break;
	case StampedeAbility:
		// FROM HALF HEALTH ON EVERY CHARGE IS THE FIRST OF A ROW.
		if (CurrentPhase() > 1 && !IsInARow())
		{
			BeginARow();
		}
		ChargesLeft = FMath::Max(0, ChargesLeft - 1);
		BeginCharge(AimedAt, BossStampedeSpeedCmPerSecond, StampedeRadiusCm, StampedeDamagePercent, StampedeKnockbackCm);
		if (IsCharging())
		{
			PlayOneShot(StampedeAnimation);
			bWasCharging = true;
		}
		break;
	case SplitTheFloorAbility:
		// AN ECHO OF ITS LAST ATTACK STRIKES WITHOUT A WIND-UP, so no line has been laid.
		if (SplitFrom == SplitTo)
		{
			MarkTheSplit(Target);
		}
		LandTheSplit();
		break;
	default:
		break;
	}
	DismissItsMarkers();
}

void ACataclysmAbyssalWardenBossCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}

	// A CRACK WHERE THE CHARGE STOPPED, whatever stopped it: its end, a wall or a stun.
	if (bWasCharging && !IsCharging())
	{
		OpenACrack(GetActorLocation());
	}
	bWasCharging = IsCharging();

	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	const bool bWindsUp = Brain && Brain->WindingUpAbility != INDEX_NONE;
	if (!bWindsUp && !Markers.IsEmpty())
	{
		// A WIND-UP GIVEN UP, by a stun or by fear. One that landed took its markers away itself.
		DismissItsMarkers();
	}
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (!bWindsUp && Now >= LooksForAWayOutAtSeconds)
	{
		// AS OFTEN AS ITS BRAIN THINKS. A roar that begins looks again (`MarkTheRoar`).
		LooksForAWayOutAtSeconds = Now + ACataclysmEnemyController::ThinkIntervalSeconds;
		bARoarLeavesAWayOut = CracksARoarWouldOpen(Brain ? Brain->CurrentTarget.Get() : nullptr).IsSet();
	}
	if (IsInARow() && !bWindsUp && !IsCharging() && Now > RowGivenUpAtSeconds)
	{
		EndTheRow();
	}
}

void ACataclysmAbyssalWardenBossCharacter::FindTheFloor() const
{
	if (!Floor.IsValid())
	{
		const TActorIterator<ACataclysmDungeonFloor> Found(GetWorld());
		Floor = Found ? *Found : nullptr;
	}
}

bool ACataclysmAbyssalWardenBossCharacter::IsFloorAt(const FVector2D& Point) const
{
	// A WORLD WITH NO DUNGEON FLOOR HAS NO WALLS TO ASK ABOUT, the sandbox for one.
	return !Floor.IsValid() || !Floor->IsBuilt()
		|| Floor->GetPlan().IsFloor(Floor->CellOfWorld(FVector(Point, GetActorLocation().Z)));
}

TOptional<TArray<int32>> ACataclysmAbyssalWardenBossCharacter::CracksARoarWouldOpen(const AActor* Target) const
{
	// FOR THE PLAYER, WHOEVER IT IS ANGRY AT: a minion that draws it is not the one who has to get away.
	const UWorld* World = GetWorld();
	const APlayerController* Watching = World ? World->GetFirstPlayerController() : nullptr;
	const AActor* Who = Watching && Watching->GetPawn() ? Watching->GetPawn() : Target;

	TArray<FVector2D> Places;
	for (const FCrack& Crack : Cracks)
	{
		Places.Add(FVector2D(Crack.At));
	}
	if (!Who)
	{
		TArray<int32> All;
		for (int32 Index = 0; Index < Places.Num(); ++Index)
		{
			All.Add(Index);
		}
		return All;
	}
	FCataclysmWardenCracks::FRoar Roar;
	Roar.Ring = FVector2D(GetActorLocation());
	Roar.RingRadiusCm = MoltenRoarRadiusCm;
	Roar.WarningSeconds = MoltenRoarWindUpSeconds;
	Roar.Player = FVector2D(Who->GetActorLocation());
	Roar.PlayerRadiusCm = Who->GetSimpleCollisionRadius();
	Roar.RoarersRadiusCm = GetCapsuleComponent()->GetScaledCapsuleRadius();
	FindTheFloor();
	return FCataclysmWardenCracks::ThatBreakOpen(Roar, Places, [this](const FVector2D& Point) { return IsFloorAt(Point); });
}

bool ACataclysmAbyssalWardenBossCharacter::MarkTheRoar(AActor* Target)
{
	const TOptional<TArray<int32>> Opening = CracksARoarWouldOpen(Target);
	if (!Opening.IsSet())
	{
		// THE PLAYER STEPPED INTO A CORNER SINCE IT CHOSE: no way out of the ring alone, so it does not roar.
		if (ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController()))
		{
			Brain->CancelWindUp();
		}
		bARoarLeavesAWayOut = false;
		return false;
	}
	for (int32 Index = 0; Index < Cracks.Num(); ++Index)
	{
		Cracks[Index].bBreaksOpen = Opening->Contains(Index);
		if (Cracks[Index].bBreaksOpen)
		{
			// THE RING ITSELF IS ITS BRAIN'S TO DRAW. Gone when the roar lands; its life outlasts that by one thought.
			Markers.Add(ACataclysmTelegraphMarker::ShowCircle(
				this, Cracks[Index].At, FCataclysmWardenCracks::RadiusCm,
				MoltenRoarWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
		}
	}
	return true;
}

void ACataclysmAbyssalWardenBossCharacter::LandTheRoar()
{
	// EVERYBODY IN ANY OF THE CIRCLES, ONCE.
	TArray<AActor*> Caught =
		UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), this, GetActorLocation(), MoltenRoarRadiusCm);
	for (const FCrack& Crack : Cracks)
	{
		if (Crack.bBreaksOpen)
		{
			for (AActor* One : UCataclysmTargeting::FindEnemiesInSphere(
					 GetWorld(), this, Crack.At + WardenCrackStruckFrom, FCataclysmWardenCracks::RadiusCm))
			{
				Caught.AddUnique(One);
			}
		}
	}
	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(MoltenRoarTags);
	for (AActor* One : Caught)
	{
		UCataclysmSkillEffects::ApplyHit(this, One, MoltenRoarDamagePercent, HitTags);
	}
	for (const FCrack& Crack : Cracks)
	{
		if (Crack.bBreaksOpen && Crack.Sign.IsValid())
		{
			Crack.Sign->Destroy();
		}
	}
	Cracks.RemoveAll([](const FCrack& Crack) { return Crack.bBreaksOpen; });
}

void ACataclysmAbyssalWardenBossCharacter::MarkTheSplit(const AActor* Target)
{
	FVector Along = Target ? Target->GetActorLocation() - GetActorLocation() : GetActorForwardVector();
	Along.Z = 0.0;
	Along = Along.GetSafeNormal(UE_SMALL_NUMBER, GetActorForwardVector());

	// TO THE WALL AND NO FARTHER: the crack at its end has to lie on floor.
	FindTheFloor();
	float Length = 0.0f;
	while (Length < SplitLengthCm
		   && IsFloorAt(FVector2D(GetActorLocation() + Along * (Length + FCataclysmWardenCracks::StepCm))))
	{
		Length += FCataclysmWardenCracks::StepCm;
	}
	SplitFrom = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
	SplitTo = ACataclysmEnemyController::FloorUnder(this, GetActorLocation() + Along * Length);
	Markers.Add(ACataclysmTelegraphMarker::ShowLine(this, SplitFrom, SplitTo, SplitHalfWidthCm,
		SplitWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
}

void ACataclysmAbyssalWardenBossCharacter::LandTheSplit()
{
	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(SplitTags);
	for (AActor* One : UCataclysmTargeting::FindEnemiesInMarkedLane(GetWorld(), this, SplitFrom + WardenCrackStruckFrom,
															  SplitTo + WardenCrackStruckFrom, SplitHalfWidthCm))
	{
		UCataclysmSkillEffects::ApplyHit(this, One, SplitDamagePercent, HitTags);
	}
	OpenACrack(SplitTo);
	SplitTo = SplitFrom;
}

void ACataclysmAbyssalWardenBossCharacter::OpenACrack(const FVector& Where)
{
	while (Cracks.Num() >= FCataclysmWardenCracks::MostOpen)
	{
		if (Cracks[0].Sign.IsValid())
		{
			Cracks[0].Sign->Destroy();
		}
		Cracks.RemoveAt(0);
	}
	FCrack Crack;
	Crack.At = ACataclysmEnemyController::FloorUnder(this, Where);
	Crack.Sign = ACataclysmGroundZone::SpawnSeen(this, Crack.At, CrackSignRadiusCm, WardenCrackSignSeconds, NAME_None);
	Cracks.Add(Crack);
}

TArray<FVector> ACataclysmAbyssalWardenBossCharacter::OpenCracks() const
{
	TArray<FVector> Places;
	for (const FCrack& Crack : Cracks)
	{
		Places.Add(Crack.At);
	}
	return Places;
}

int32 ACataclysmAbyssalWardenBossCharacter::CracksBreakingOpen() const
{
	return Cracks.FilterByPredicate([](const FCrack& Crack) { return Crack.bBreaksOpen; }).Num();
}

void ACataclysmAbyssalWardenBossCharacter::DismissItsMarkers()
{
	for (const TWeakObjectPtr<ACataclysmTelegraphMarker>& Marker : Markers)
	{
		if (Marker.IsValid())
		{
			Marker->Dismiss();
		}
	}
	Markers.Reset();
	for (FCrack& Crack : Cracks)
	{
		Crack.bBreaksOpen = false;
	}
}

void ACataclysmAbyssalWardenBossCharacter::ClearTheFloor()
{
	DismissItsMarkers();
	for (const FCrack& Crack : Cracks)
	{
		if (Crack.Sign.IsValid())
		{
			Crack.Sign->Destroy();
		}
	}
	Cracks.Reset();
	EndTheRow();
}

void ACataclysmAbyssalWardenBossCharacter::HandleDeath()
{
	Super::HandleDeath();
	if (UCataclysmSkillEffects::IsDead(this))
	{
		ClearTheFloor();
	}
}

void ACataclysmAbyssalWardenBossCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearTheFloor();
	Super::EndPlay(EndPlayReason);
}
