// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmDroppedEyeCharacter.h"

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmVoidBodies.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"

const TCHAR* ACataclysmDroppedEyeCharacter::EyeName = TEXT("Dropped Eye");
const TCHAR* ACataclysmDroppedEyeCharacter::LaneTags = TEXT("Type.AOE.PointBlank, Type.Ranged");

ACataclysmDroppedEyeCharacter::ACataclysmDroppedEyeCharacter()
{
	// THE BRAIN A FLOOR SOURCE GOES WITHOUT.
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = ACataclysmEnemyController::StaticClass();

	const FCataclysmVoidBody& Body = FCataclysmVoidBodies::DroppedEye();
	CreatureLabel = TEXT("Dropped Eye");
	BodyMeshPath = Body.MeshPath;
	AnimationFolder = Body.AnimationFolder;
	IdleClipName = Body.Idle;
	// IT NEVER WALKS, and a shared class with no walk to load says so in the log, once for each eye.
	JogClipName = Body.Idle;
	DeathClipNames = {Body.Death};
	BodyScale = Body.MeshScale;
	CapsuleHalfHeightCm = Body.CapsuleHalfHeightCm;
	GetCapsuleComponent()->InitCapsuleSize(Body.CapsuleRadiusCm, Body.CapsuleHalfHeightCm);
	AttackIntervalSeconds = RestsBetweenLanesSeconds;
	GetCharacterMovement()->MaxWalkSpeed = 0.0f;
}

void ACataclysmDroppedEyeCharacter::BeginPlay()
{
	Super::BeginPlay();
	SetLifeSpan(LiesSeconds);
}

void ACataclysmDroppedEyeCharacter::ShowItFlyFrom(const FVector& From)
{
	const UWorld* World = GetWorld();
	if (World && GetMesh())
	{
		FlewFrom = From;
		FlewAtSeconds = World->GetTimeSeconds();
		StepItsOwnRules();
	}
}

void ACataclysmDroppedEyeCharacter::StepItsOwnRules()
{
	const UWorld* World = GetWorld();
	if (FlewAtSeconds < 0.0 || !World || !GetMesh())
	{
		return;
	}
	const double Flown = FMath::Clamp((World->GetTimeSeconds() - FlewAtSeconds) / FliesSeconds, 0.0, 1.0);
	const FVector Lies(0.0, 0.0, -CapsuleHalfHeightCm);
	const FVector Left = GetActorTransform().InverseTransformPosition(FlewFrom);
	GetMesh()->SetRelativeLocation(FMath::Lerp(Left, Lies, Flown) + FVector(0.0, 0.0, FliesHighCm * 4.0 * Flown * (1.0 - Flown)));
	if (Flown >= 1.0)
	{
		FlewAtSeconds = -1.0;
	}
}

TArray<FCataclysmEnemyAbility> ACataclysmDroppedEyeCharacter::EnemyAbilities() const
{
	// NOT AS IT FALLS, and none that it would not live to burn: three lanes in its 15 seconds.
	const float Lain = GetGameTimeSinceCreation();
	const bool bMay = Lain >= RestsBetweenLanesSeconds && Lain <= LiesSeconds - LaneWarningSeconds;
	FCataclysmEnemyAbility Lane;
	Lane.Name = TEXT("Eye's Lane");
	Lane.Phase = bMay ? 1 : 1000;
	Lane.MaxRangeCm = LaneLengthCm;
	Lane.WindUpSeconds = LaneWarningSeconds;
	Lane.DamagePercent = LaneDamagePercent;
	Lane.Shape = ECataclysmSkillShape::Strike;
	Lane.MarkerRadiusCm = LaneHalfWidthCm;
	Lane.bDrawsNoMarker = true;
	return {Lane};
}

void ACataclysmDroppedEyeCharacter::FindTheLane(const FVector& AimedAt)
{
	LaneFrom = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
	const FVector Way = FVector(AimedAt.X - LaneFrom.X, AimedAt.Y - LaneFrom.Y, 0.0)
							.GetSafeNormal(1.0, GetActorForwardVector().GetSafeNormal2D());
	// TO THE WALL AND NOT THROUGH IT.
	LaneTo = LaneFrom + Way * ACataclysmDungeonFloor::FloorAlong(GetWorld(), LaneFrom, Way, LaneLengthCm);
}

void ACataclysmDroppedEyeCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	Super::BeginEnemyAbilityWindUp(Index, Target);
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	FindTheLane(Brain && Brain->WindingUpAbility == Index ? Brain->WindUpAimedAt : FeetOf(Target ? Target : this));
	MarkUntilTheStrike(Index, ACataclysmTelegraphMarker::ShowNarrowLine(
		this, LaneFrom, LaneTo, LaneHalfWidthCm, LaneWarningSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
}

void ACataclysmDroppedEyeCharacter::UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt)
{
	if (OwnMarkersAbility != Index)
	{
		FindTheLane(AimedAt);
	}
	DismissOwnMarkers();
	// AT THE HEIGHT OF A BODY'S MIDDLE, where a search along the floor itself can miss one.
	const FVector Up(0.0, 0.0, 90.0);
	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(LaneTags);
	for (AActor* One : UCataclysmTargeting::FindEnemiesInMarkedLane(GetWorld(), this, LaneFrom + Up, LaneTo + Up, LaneHalfWidthCm))
	{
		UCataclysmSkillEffects::ApplyHit(this, One, LaneDamagePercent, HitTags);
	}
}
