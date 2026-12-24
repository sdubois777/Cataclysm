// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmPallbearerCharacter.h"

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmVoidBodies.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"

// A BLOW ON THE FLOOR BEFORE HIM and on everybody there.
const TCHAR* ACataclysmPallbearerCharacter::CoffinTags = TEXT("Type.Melee, Type.AOE.PointBlank");

ACataclysmPallbearerCharacter::ACataclysmPallbearerCharacter()
{
	ArchetypeRow = TEXT("Pallbearer");
	CreatureLabel = TEXT("Pallbearer");
	Wear(FCataclysmVoidBodies::Pallbearer(), {TEXT("Coffin Blow")});

	MeleeReachCm = DesignedMeleeReachCm;
	AttackIntervalSeconds = DesignedAttackIntervalSeconds;
	ResistancePercent = DesignedResistancePercent;
	CritChancePercent = DesignedCritChancePercent;
	CritMultiplierPercent = DesignedCritMultiplierPercent;
	EvasionPercent = DesignedEvasionPercent;
	NoticeRadiusCm = PallbearerNoticeRadiusCm;
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);
}

TArray<FCataclysmEnemyAbility> ACataclysmPallbearerCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility Blow;
	Blow.Name = TEXT("Coffin Blow");
	Blow.MaxRangeCm = CoffinLaneCm;
	Blow.CooldownSeconds = CoffinCooldownSeconds;
	Blow.WindUpSeconds = CoffinWindUpSeconds;
	Blow.DamagePercent = CoffinDamagePercent;
	// SO HIS BRAIN TURNS HIM TO HIS TARGET FIRST: the lane lies straight ahead of him. He does not leave his place.
	Blow.Shape = ECataclysmSkillShape::Movement;
	Blow.MarkerRadiusCm = CoffinHalfWidthCm;
	// HE DRAWS HIS OWN: his brain marks no lane narrower than two metres.
	Blow.bDrawsNoMarker = true;
	return {Blow};
}

bool ACataclysmPallbearerCharacter::CarriesHisCoffin() const
{
	const UWorld* World = GetWorld();
	return !World || CoffinFellAtSeconds < 0.0
		|| World->GetTimeSeconds() >= CoffinFellAtSeconds + CoffinLiesSeconds + CoffinIsLiftedSeconds;
}

float ACataclysmPallbearerCharacter::DamageTakenShareFromItsOwnMechanics() const
{
	return Super::DamageTakenShareFromItsOwnMechanics() * (CarriesHisCoffin() ? CarryingDamageTakenShare : 1.0f);
}

void ACataclysmPallbearerCharacter::FindTheLane()
{
	LaneFrom = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
	const FVector Way = GetActorForwardVector().GetSafeNormal2D();
	// TO THE WALL AND NOT THROUGH IT.
	LaneTo = LaneFrom + Way * ACataclysmDungeonFloor::FloorAlong(GetWorld(), LaneFrom, Way, CoffinLaneCm);
}

void ACataclysmPallbearerCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	Super::BeginEnemyAbilityWindUp(Index, Target);
	if (Index != CoffinAbility)
	{
		return;
	}
	FindTheLane();
	MarkUntilTheStrike(CoffinAbility, ACataclysmTelegraphMarker::ShowNarrowLine(
		this, LaneFrom, LaneTo, CoffinHalfWidthCm, CoffinWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
}

void ACataclysmPallbearerCharacter::UseEnemyAbility(int32 Index, AActor* /*Target*/, const FVector& /*AimedAt*/)
{
	const UWorld* World = GetWorld();
	if (Index != CoffinAbility || !World)
	{
		return;
	}
	if (OwnMarkersAbility != CoffinAbility)
	{
		// WITH NO WARNING OF ITS OWN, as an echo of the past makes its one attack.
		FindTheLane();
	}
	DismissOwnMarkers();
	// OFF HIS BACK BEFORE IT STRIKES, so what whom he strikes gives back he takes whole.
	CoffinFellAtSeconds = World->GetTimeSeconds();
	LastBlowCaught = 0;
	const FVector Up(0.0, 0.0, 90.0);
	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(CoffinTags);
	for (AActor* One : UCataclysmTargeting::FindEnemiesInLine(World, this, LaneFrom + Up, LaneTo + Up, CoffinHalfWidthCm))
	{
		UCataclysmSkillEffects::ApplyHit(this, One, CoffinDamagePercent, HitTags);
		++LastBlowCaught;
	}
}
