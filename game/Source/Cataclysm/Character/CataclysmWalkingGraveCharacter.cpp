// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmWalkingGraveCharacter.h"

#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmUnburiedCharacter.h"
#include "Character/CataclysmVoidBodies.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

// ITS OWN WEIGHT ON THE FLOOR BEFORE IT; and hands out of the earth, which strike a lane at once from afar.
const TCHAR* ACataclysmWalkingGraveCharacter::FallTags = TEXT("Type.AOE.PointBlank, Type.Strike, Type.Melee");
const TCHAR* ACataclysmWalkingGraveCharacter::GraveTags = TEXT("Type.AOE.PointBlank, Type.Ranged");

ACataclysmWalkingGraveCharacter::ACataclysmWalkingGraveCharacter()
{
	ArchetypeRow = TEXT("Walking_Grave");
	CreatureLabel = TEXT("WalkingGrave");
	Wear(FCataclysmVoidBodies::WalkingGrave(), {TEXT("Falls Forward"), TEXT("Open Grave")});

	MeleeReachCm = DesignedMeleeReachCm;
	AttackIntervalSeconds = DesignedAttackIntervalSeconds;
	ResistancePercent = DesignedResistancePercent;
	CritChancePercent = DesignedCritChancePercent;
	CritMultiplierPercent = DesignedCritMultiplierPercent;
	EvasionPercent = DesignedEvasionPercent;
	NoticeRadiusCm = WalkingGraveNoticeRadiusCm;
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);
}

TArray<FCataclysmEnemyAbility> ACataclysmWalkingGraveCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility Falls;
	Falls.Name = TEXT("Falls Forward");
	Falls.MaxRangeCm = FallsWithinCm;
	Falls.CooldownSeconds = FallCooldownSeconds;
	Falls.WindUpSeconds = FallWindUpSeconds;
	Falls.DamagePercent = FallDamagePercent;
	// ITS BRAIN TURNS IT TO ITS TARGET FIRST, for both. It does not leave its place.
	Falls.Shape = ECataclysmSkillShape::Strike;
	Falls.bTurnsFirst = true;
	Falls.MarkerRadiusCm = FallRadiusCm;
	// IT MARKS THEM ITSELF: the circle lies ahead of it, and a brain marks no lane narrower than two metres.
	Falls.bDrawsNoMarker = true;
	Falls.bIsBasicAttack = true;

	FCataclysmEnemyAbility Grave;
	Grave.Name = TEXT("Open Grave");
	Grave.MaxRangeCm = GraveLaneCm;
	Grave.CooldownSeconds = GraveCooldownSeconds;
	Grave.WindUpSeconds = GraveWindUpSeconds;
	Grave.DamagePercent = GraveDamagePercent;
	Grave.Shape = ECataclysmSkillShape::Strike;
	Grave.bTurnsFirst = true;
	Grave.MarkerRadiusCm = GraveHalfWidthCm;
	Grave.bDrawsNoMarker = true;
	return {Falls, Grave};
}

bool ACataclysmWalkingGraveCharacter::IsChannellingItsOwnAttack() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < BusyUntilSeconds;
}

// ---- Its two attacks -------------------------------------------------------------------------------------------------

void ACataclysmWalkingGraveCharacter::FindTheCircle()
{
	const FVector Feet = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
	const FVector Way = GetActorForwardVector().GetSafeNormal2D();
	FallAt = Feet + Way * ACataclysmDungeonFloor::FloorAlong(GetWorld(), Feet, Way, FallAheadCm);
}

void ACataclysmWalkingGraveCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	Super::BeginEnemyAbilityWindUp(Index, Target);
	if (Index == FallAbility)
	{
		FindTheCircle();
		MarkUntilTheStrike(FallAbility, ACataclysmTelegraphMarker::ShowCircle(
			this, FallAt, FallRadiusCm, FallWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
	}
	else if (Index == GraveAbility)
	{
		LayALane(Target, GraveLaneCm, LaneFrom, LaneTo);
		MarkUntilTheStrike(GraveAbility, ACataclysmTelegraphMarker::ShowNarrowLine(
			this, LaneFrom, LaneTo, GraveHalfWidthCm, GraveWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
	}
}

void ACataclysmWalkingGraveCharacter::UseEnemyAbility(int32 Index, AActor* /*Target*/, const FVector& /*AimedAt*/)
{
	const UWorld* World = GetWorld();
	if (!World || (Index != FallAbility && Index != GraveAbility))
	{
		return;
	}
	const bool bFalls = Index == FallAbility;
	if (OwnMarkersAbility != Index)
	{
		// WITH NO WARNING OF ITS OWN, as an echo of the past makes its one attack.
		bFalls ? FindTheCircle() : LayALane(nullptr, GraveLaneCm, LaneFrom, LaneTo);
	}
	DismissOwnMarkers();
	BusyUntilSeconds = World->GetTimeSeconds() + (bFalls ? GetsUpSeconds : GraveClosesSeconds);

	const FVector Up(0.0, 0.0, 90.0);
	const TArray<AActor*> Struck = bFalls
		? UCataclysmTargeting::FindEnemiesInSphere(World, this, FallAt + Up, FallRadiusCm)
		: UCataclysmTargeting::FindEnemiesInMarkedLane(World, this, LaneFrom + Up, LaneTo + Up, GraveHalfWidthCm);
	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(bFalls ? FallTags : GraveTags);
	LastBlowCaught = Struck.Num();
	for (AActor* One : Struck)
	{
		UCataclysmSkillEffects::ApplyHit(this, One, bFalls ? FallDamagePercent : GraveDamagePercent, HitTags);
	}
}

void ACataclysmWalkingGraveCharacter::AttackTarget(AActor* Target)
{
	// ONE THAT DIED BEFORE IT HAD ATTACKED leaves an echo with no attack to repeat: it falls.
	if (bIsAnEchoOfThePast && Target)
	{
		UseEnemyAbility(FallAbility, Target, FeetOf(Target));
	}
}

// ---- What it carries -------------------------------------------------------------------------------------------------

void ACataclysmWalkingGraveCharacter::StepItsOwnRules()
{
	const UAbilitySystemComponent* System = GetAbilitySystemComponent();
	// ONE THAT FIGHTS FOR SOMEBODY ELSE KEEPS THEM: who climbs out would fight against that one. So does an echo of the past.
	if (!System || UCataclysmSkillEffects::IsDead(this) || bIsAnEchoOfThePast || UCataclysmCommand::CommanderOf(this))
	{
		return;
	}
	const float Most = System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	const float Health = System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	if (Most <= 0.0f)
	{
		return;
	}
	// ONE THAT BEGINS BELOW A MARK IS OUT OF A SAVED GAME, and lost that coffin before it was saved.
	const bool bBegins = MarksPassed == INDEX_NONE;
	MarksPassed = FMath::Max(MarksPassed, 0);
	// EACH ONCE, however often it is healed. A blow that passes two marks throws off two.
	for (; MarksPassed < Coffins && Health <= Most * CoffinFallsAtShare[MarksPassed]; ++MarksPassed)
	{
		if (!bBegins)
		{
			DropACoffin();
		}
	}
}

void ACataclysmWalkingGraveCharacter::DropACoffin()
{
	UWorld* World = GetWorld();
	const FVector Feet = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
	// ITS LEFT, ITS RIGHT, AND BEHIND IT, or the next side with floor for a coffin; where none has, as far as there is.
	const double Side[] = {-90.0, 90.0, 180.0, -135.0, 135.0, 0.0};
	constexpr int32 Sides = UE_ARRAY_COUNT(Side);
	FVector Best = Feet;
	FVector BestWay = GetActorForwardVector();
	float BestFree = -1.0f;
	for (int32 Tried = 0; Tried < Sides && BestFree < CoffinBesideCm; ++Tried)
	{
		const FVector Way = GetActorForwardVector().GetSafeNormal2D().RotateAngleAxis(
			Side[(FallenCoffins.Num() + Tried) % Sides], FVector::UpVector);
		const float Free = ACataclysmDungeonFloor::FloorAlong(World, Feet, Way, CoffinBesideCm);
		if (Free > BestFree)
		{
			BestFree = Free;
			BestWay = Way;
			Best = Feet + Way * Free;
		}
	}
	FallenCoffins.Add(ACataclysmGravesCoffin::Fall(World, Best, BestWay));
}

ACataclysmGravesCoffin::ACataclysmGravesCoffin()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Floor")));
	Box = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Box"));
	Box->SetupAttachment(RootComponent);
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		Box->SetStaticMesh(Cube.Object);
	}
	// A CUBE OF ONE METRE round its middle, made two metres long.
	Box->SetRelativeScale3D(FVector(0.75, 2.0, 0.5));
	Box->SetRelativeLocation(FVector(0.0, 0.0, FallsFromCm + 25.0));
}

ACataclysmGravesCoffin* ACataclysmGravesCoffin::Fall(UWorld* World, const FVector& Feet, const FVector& Way)
{
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmGravesCoffin* Coffin = World ? World->SpawnActor<ACataclysmGravesCoffin>(Feet, Way.ToOrientationRotator(), Spawn) : nullptr;
	if (Coffin)
	{
		FTimerHandle Opens;
		World->GetTimerManager().SetTimer(Opens, Coffin, &ACataclysmGravesCoffin::Open, FallsSeconds, /*bLoop=*/false);
	}
	return Coffin;
}

void ACataclysmGravesCoffin::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (FellForSeconds < FallsSeconds)
	{
		// AS A THING FALLS, faster and faster.
		FellForSeconds = FMath::Min(FellForSeconds + DeltaSeconds, FallsSeconds);
		const double Gone = FMath::Square(static_cast<double>(FellForSeconds / FallsSeconds));
		Box->SetRelativeLocation(FVector(0.0, 0.0, FallsFromCm * (1.0 - Gone) + 25.0));
	}
}

void ACataclysmGravesCoffin::Open()
{
	bOpen = true;
	SetLifeSpan(LiesSeconds);
	ACataclysmDungeonGameMode* Mode = ACataclysmDungeonGameMode::InWorld(GetWorld());
	for (int32 Which = 0; Mode && Which < Holds; ++Which)
	{
		ACataclysmUnburiedCharacter* One = Cast<ACataclysmUnburiedCharacter>(
			Mode->RaiseACommon(ECataclysmDungeonCreature::Unburied, GetActorLocation()));
		if (!One)
		{
			continue;
		}
		const FVector Way = GetActorRightVector() * (Which == 0 ? 1.0 : -1.0);
		const FVector Place = GetActorLocation() + Way * ACataclysmDungeonFloor::FloorAlong(GetWorld(), GetActorLocation(), Way, ApartCm);
		// BESIDE ITS COFFIN: a floor places a creature in the middle of a cell, which is up to 2.8 m from it.
		const double Stands = One->GetActorLocation().Z;
		One->SetActorLocation(FVector(Place.X, Place.Y, Stands), /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
		One->ClimbOut(Stands, ClimbSeconds);
		Released.Add(One);
	}
}
