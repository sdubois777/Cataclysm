// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmUnburiedCharacter.h"

#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmVoidBodies.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"
#include "UObject/ConstructorHelpers.h"

// A BLOW ALL ROUND ITS OWN BODY.
const TCHAR* ACataclysmUnburiedCharacter::ComesUpTags = TEXT("Type.AOE.PointBlank, Type.Strike, Type.Melee");

ACataclysmUnburiedCharacter::ACataclysmUnburiedCharacter()
{
	ArchetypeRow = TEXT("Unburied");
	CreatureLabel = TEXT("Unburied");
	Wear(FCataclysmVoidBodies::Unburied(), {TEXT("Comes Up")});

	MeleeReachCm = DesignedMeleeReachCm;
	AttackIntervalSeconds = DesignedAttackIntervalSeconds;
	ResistancePercent = DesignedResistancePercent;
	CritChancePercent = DesignedCritChancePercent;
	CritMultiplierPercent = DesignedCritMultiplierPercent;
	EvasionPercent = DesignedEvasionPercent;
	NoticeRadiusCm = UnburiedNoticeRadiusCm;
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);

	HeapMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeapMesh"));
	HeapMesh->SetupAttachment(RootComponent);
	HeapMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// A BALL OF ONE METRE, pressed flat and sunk to its middle.
	HeapMesh->SetRelativeLocation(FVector(0.0, 0.0, -CapsuleHalfHeightCm));
	HeapMesh->SetRelativeScale3D(FVector(1.0, 0.8, 0.5));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Ball(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (Ball.Succeeded())
	{
		HeapMesh->SetStaticMesh(Ball.Object);
	}
}

void ACataclysmUnburiedCharacter::BeginPlay()
{
	Super::BeginPlay();
	ShowWhatItIs();
}

TArray<FCataclysmEnemyAbility> ACataclysmUnburiedCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility ComesUp;
	ComesUp.Name = TEXT("Comes Up");
	ComesUp.MaxRangeCm = DivesFromCm;
	ComesUp.CooldownSeconds = ComesUpCooldownSeconds;
	ComesUp.WindUpSeconds = ComesUpWindUpSeconds;
	ComesUp.DamagePercent = ComesUpDamagePercent;
	ComesUp.Shape = ECataclysmSkillShape::Strike;
	ComesUp.MarkerRadiusCm = CircleRadiusCm;
	// ITS CIRCLE LIES BESIDE ITS TARGET, so it marks it itself.
	ComesUp.bDrawsNoMarker = true;

	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	const AActor* Target = Brain ? Brain->CurrentTarget.Get() : nullptr;
	// THE COUNT AND THE SEARCH FOR A PLACE LAST, and only for a heap with somebody near enough.
	FVector Place;
	if (Is == EIs::Up || IsStoppedByAnother() || IsKeptFromMovingItself()
		|| (Is == EIs::Heap && Target && FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) <= DivesFromCm
			&& (OthersDeepRound(Target).Num() >= MostAtOnce || !FindsAPlaceBeside(Target, Place))))
	{
		ComesUp.Phase = PhaseNeverReached;
	}
	return {ComesUp};
}

bool ACataclysmUnburiedCharacter::IsStoppedByAnother() const
{
	FVector FleeSource;
	return UCataclysmSkillEffects::CannotAct(this) || UCataclysmSkillEffects::IsPinned(this)
		|| ACataclysmTerrain::IsHeldInAPit(this) || UCataclysmFear::FleeSourceOf(this, FleeSource);
}

bool ACataclysmUnburiedCharacter::IsChannellingItsOwnAttack() const
{
	const UWorld* World = GetWorld();
	return Is == EIs::Up && World && (World->GetTimeSeconds() < SettledAtSeconds || GoesUnderSinceSeconds >= 0.0);
}

// ---- What it is ------------------------------------------------------------------------------------------------------

void ACataclysmUnburiedCharacter::ShowWhatItIs()
{
	// EACH PIECE AND NOT THE ACTOR: a floor's rule about what the player sees hides and shows the actor.
	const bool bBody = Is != EIs::Heap;
	const bool bDressed = GetMesh()->GetSkeletalMeshAsset() != nullptr;
	GetMesh()->SetVisibility(bBody);
	if (PlaceholderBody)
	{
		PlaceholderBody->SetVisibility(bBody && !bDressed);
	}
	HeapMesh->SetVisibility(!bBody);
}

void ACataclysmUnburiedCharacter::Become(EIs What)
{
	Is = What;
	GoesUnderSinceSeconds = -1.0;
	ShowWhatItIs();
	RefreshWalkSpeed();
}

void ACataclysmUnburiedCharacter::RefreshWalkSpeed()
{
	// THE BASE WALKS WHAT WAS READ OFF THIS CLASS, whatever slows or hastes it: on its arms that is the crawl. ZERO IS NOT YET
	// READ.
	if (ACataclysmEnemyCharacter::DesignedWalkSpeedCmPerSecond > 0.0f)
	{
		ACataclysmEnemyCharacter::DesignedWalkSpeedCmPerSecond = Is == EIs::Up ? CrawlSpeedCmPerSecond : DesignedWalkSpeedCmPerSecond;
	}
	Super::RefreshWalkSpeed();
}

void ACataclysmUnburiedCharacter::NoteDisplaced()
{
	Super::NoteDisplaced();
	// AT ITS NEXT STEP, and not in the middle of whoever moves it.
	bMovedByAnother = true;
}

void ACataclysmUnburiedCharacter::ComeUpHere()
{
	DismissOwnMarkers();
	const bool bWasDeep = Is == EIs::Deep;
	Become(EIs::Up);
	SettledAtSeconds = -1.0;
	if (bWasDeep)
	{
		BeNowhere(false);
	}
}

void ACataclysmUnburiedCharacter::ClimbOut(double StandingZ, float Seconds)
{
	Become(EIs::Up);
	BeginTheClimb(StandingZ, Seconds);
}

void ACataclysmUnburiedCharacter::StandAt(const FVector& Feet)
{
	const FVector Was = GetActorLocation();
	const FVector Standing = Feet + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0);
	// WITH ITS COLLISION ON the engine looks for room for it, beside whoever stands on that place.
	if (TeleportTo(Standing, GetActorRotation(), /*bIsATest=*/false, /*bNoCheck=*/false))
	{
		UCataclysmMovement::NoteRelocatedInstantly(this, Was);
	}
}

void ACataclysmUnburiedCharacter::StepItsOwnRules()
{
	const UWorld* World = GetWorld();
	if (!World || UCataclysmSkillEffects::IsDead(this) || IsClimbing())
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	const bool bStopped = IsStoppedByAnother() || bMovedByAnother;
	bMovedByAnother = false;

	if (Is == EIs::Heap)
	{
		if (bStopped)
		{
			ComeUpHere();
		}
		return;
	}
	if (Is == EIs::Deep)
	{
		// NEVER LEFT DOWN THERE: a brain that is gone, or gave the attack up, lands no blow.
		if (bStopped || Now > DeepSinceSeconds + ComesUpWindUpSeconds + 2.0 * ACataclysmEnemyController::ThinkIntervalSeconds)
		{
			ComeUpHere();
		}
		else if (!bClimbsOut && Now >= DeepSinceSeconds + ComesUpWindUpSeconds - ClimbsOutSeconds)
		{
			// SEEN AND STILL NOT TO BE STRUCK until its blow falls.
			bClimbsOut = true;
			StandAt(ComesUpAt);
			SetActorHiddenInGame(false);
		}
		return;
	}

	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	const AActor* Target = Brain ? Brain->CurrentTarget.Get() : nullptr;
	if (bStopped || !Target || Now < SettledAtSeconds
		|| FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) <= GoesUnderBeyondCm)
	{
		GoesUnderSinceSeconds = -1.0;
	}
	else if (GoesUnderSinceSeconds < 0.0)
	{
		GoesUnderSinceSeconds = Now;
	}
	else if (Now >= GoesUnderSinceSeconds + GoesUnderSeconds)
	{
		Become(EIs::Heap);
	}
}

// ---- Coming up -------------------------------------------------------------------------------------------------------

TArray<const ACataclysmUnburiedCharacter*> ACataclysmUnburiedCharacter::OthersDeepRound(const AActor* Whom) const
{
	TArray<const ACataclysmUnburiedCharacter*> Others;
	for (TActorIterator<ACataclysmUnburiedCharacter> It(GetWorld()); It; ++It)
	{
		if (*It != this && It->Is == EIs::Deep && It->DeepRound == Whom)
		{
			Others.Add(*It);
		}
	}
	return Others;
}

bool ACataclysmUnburiedCharacter::FindsAPlaceBeside(const AActor* Whom, FVector& OutPlace) const
{
	const UWorld* World = GetWorld();
	const FVector Feet = ACataclysmEnemyController::FloorUnder(this, Whom->GetActorLocation());
	const FVector ToIt = (GetActorLocation() - Feet).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const TArray<const ACataclysmUnburiedCharacter*> Others = OthersDeepRound(Whom);
	bool bFound = false;
	// ON ITS OWN SIDE FIRST, then where nobody else comes up. IN TWELFTHS, because two that stand opposite each other leave as
	// little as 32 degrees free on either hand.
	for (const double Turn : {0.0, 120.0, -120.0, 90.0, -90.0, 60.0, -60.0, 150.0, -150.0, 180.0, 30.0, -30.0})
	{
		const FVector Way = ToIt.RotateAngleAxis(Turn, FVector::UpVector);
		const double Free = ACataclysmDungeonFloor::FloorAlong(World, Feet, Way, BesideCm);
		const FVector Place = Feet + Way * Free;
		if (Free < BesideAtLeastCm || !MayMoveItselfTo(Place))
		{
			continue;
		}
		const bool bTaken = Others.ContainsByPredicate([&Place](const ACataclysmUnburiedCharacter* Other)
		{
			return FVector::Dist2D(Other->ComesUpAt, Place) < ApartCm;
		});
		if (!bTaken || !bFound)
		{
			OutPlace = Place;
			bFound = true;
		}
		if (!bTaken)
		{
			break;
		}
	}
	return bFound;
}

void ACataclysmUnburiedCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	Super::BeginEnemyAbilityWindUp(Index, Target);
	if (Index != ComesUpAbility || Is != EIs::Heap || !Target || !FindsAPlaceBeside(Target, ComesUpAt))
	{
		return;
	}
	Become(EIs::Deep);
	DeepRound = Target;
	DeepSinceSeconds = GetWorld()->GetTimeSeconds();
	bClimbsOut = false;
	MarkUntilTheStrike(ComesUpAbility, ACataclysmTelegraphMarker::ShowCircle(
		this, ComesUpAt, CircleRadiusCm, ComesUpWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
	BeNowhere(true);
}

void ACataclysmUnburiedCharacter::UseEnemyAbility(int32 Index, AActor* /*Target*/, const FVector& AimedAt)
{
	const UWorld* World = GetWorld();
	if (Index != ComesUpAbility || !World || Is == EIs::Up)
	{
		// UP ALREADY: somebody fetched it out of the ground in its second, and there is no blow.
		return;
	}
	if (Is == EIs::Heap)
	{
		// WITH NO WARNING OF ITS OWN, as an echo of the past makes its one attack.
		ComesUpAt = ACataclysmEnemyController::FloorUnder(this, AimedAt);
	}
	DismissOwnMarkers();
	Become(EIs::Up);
	SettledAtSeconds = World->GetTimeSeconds() + SettlesSeconds;
	BeNowhere(false);
	StandAt(ComesUpAt);

	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(ComesUpTags);
	LastBurstCaught = 0;
	// WHERE ITS CIRCLE LAY, wherever the engine found room for it.
	for (AActor* One : UCataclysmTargeting::FindEnemiesInSphere(World, this, ComesUpAt + FVector(0.0, 0.0, 90.0), CircleRadiusCm))
	{
		UCataclysmSkillEffects::ApplyHit(this, One, ComesUpDamagePercent, HitTags);
		++LastBurstCaught;
	}
}

void ACataclysmUnburiedCharacter::AttackTarget(AActor* Target)
{
	// A HEAP HAS NO CLAWS: one that must wait for its turn runs up to them and does nothing.
	if (Is == EIs::Up)
	{
		PlaySwingAt(Target);
	}
	else if (IsStrikingByOrder() && Target)
	{
		// ORDERED ONTO SOMEBODY, however far off, it bursts out there: beside them as always, and under them where no place is
		// free. AS ONE THAT IS DEEP, which keeps the place chosen here, and which it may be already.
		if (!FindsAPlaceBeside(Target, ComesUpAt))
		{
			ComesUpAt = ACataclysmEnemyController::FloorUnder(this, Target->GetActorLocation());
		}
		Is = EIs::Deep;
		UseOrdinaryAttackOn(ComesUpAbility, Target);
	}
	else if (Is == EIs::Heap && bIsAnEchoOfThePast && Target)
	{
		// AN ECHO WHOSE LAST ATTACK WAS A CLAW stands there as a heap, and has one strike: it bursts out.
		UseEnemyAbility(ComesUpAbility, Target, FeetOf(Target));
	}
}

void ACataclysmUnburiedCharacter::HandleDeath()
{
	Super::HandleDeath();
	if (UCataclysmSkillEffects::IsDead(this))
	{
		// SEEN TO DIE, as a body, and where it went in when what was on it killed it below.
		Is = EIs::Up;
		ShowWhatItIs();
		SetActorHiddenInGame(false);
	}
}
