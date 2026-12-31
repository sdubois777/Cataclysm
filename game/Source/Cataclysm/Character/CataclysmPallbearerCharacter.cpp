// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmPallbearerCharacter.h"

#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmVoidBodies.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"

// A BLOW ON THE FLOOR BEFORE HIM and on everybody there.
const TCHAR* ACataclysmPallbearerCharacter::CoffinTags = TEXT("Type.AOE.PointBlank, Type.Strike, Type.Melee");
// THE CATAPULT STONE'S: War's plain rock, broken into plates.
const TCHAR* ACataclysmPallbearerCharacter::StruckGround = TEXT("War_Warhammer_Special");
const TCHAR* ACataclysmPallbearerCharacter::SplintersPath = TEXT("/Game/Effects/Systems/Skills/NS_Death_Nailed.NS_Death_Nailed");
const TCHAR* ACataclysmPallbearerCharacter::EarthPath = TEXT("/Game/Effects/Systems/Skills/NS_Death_Earth.NS_Death_Earth");

ACataclysmPallbearerCharacter::ACataclysmPallbearerCharacter()
{
	ArchetypeRow = TEXT("Pallbearer");
	CreatureLabel = TEXT("Pallbearer");
	Wear(FCataclysmVoidBodies::Pallbearer(), {TEXT("Coffin Blow")});
	BlowEffects = {SplintersPath, EarthPath};
	BlowGrounds = {StruckGround};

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
	const float Size = static_cast<float>(GetActorScale3D().X);
	Blow.MaxRangeCm = CoffinLaneCm * Size;
	Blow.CooldownSeconds = CoffinCooldownSeconds;
	Blow.WindUpSeconds = CoffinWindUpSeconds;
	Blow.DamagePercent = CoffinDamagePercent;
	// HIS BRAIN TURNS HIM TO HIS TARGET FIRST. He does not leave his place.
	Blow.Shape = ECataclysmSkillShape::Strike;
	Blow.bTurnsFirst = true;
	Blow.MarkerRadiusCm = CoffinHalfWidthCm * Size;
	// HE DRAWS HIS OWN: his brain marks no lane narrower than two metres.
	Blow.bDrawsNoMarker = true;
	if (OwnMarkersAbility != CoffinAbility && !HasRoomForTheCoffin())
	{
		// HELD BACK by a phase no fight reaches, and his fist goes on.
		Blow.Phase = PhaseNeverReached;
	}
	return {Blow};
}

bool ACataclysmPallbearerCharacter::HasRoomForTheCoffin() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return true;
	}
	FCollisionQueryParams Query(SCENE_QUERY_STAT(CataclysmPallbearerCoffinRoom), /*bInTraceComplex=*/false, this);
	// NOT A BODY THAT STANDS THERE, however tall.
	FCollisionResponseParams NoBodies(ECR_Block);
	NoBodies.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
	const FVector Feet = FeetOf(this);
	const double Size = GetActorScale3D().X;
	const FVector Ahead = GetActorForwardVector().GetSafeNormal2D() * 100.0 * Size;
	for (const FVector& Where : {Feet, Feet + Ahead})
	{
		// FROM HIS CHEST UP, so that no step in the floor counts.
		if (World->LineTraceTestByChannel(GetActorLocation() + (Where - Feet), Where + FVector(0.0, 0.0, CoffinRisesToCm * Size),
										  ECC_Visibility, Query, NoBodies))
		{
			return false;
		}
	}
	return true;
}

void ACataclysmPallbearerCharacter::LoadItsOtherClips()
{
	const FCataclysmVoidBody& Body = FCataclysmVoidBodies::Pallbearer();
	CoffinLiesAnimation = LoadClip(Body.ClipOf(TEXT("Coffin Lies"))->Clip);
	CoffinLiftAnimation = LoadClip(Body.ClipOf(TEXT("Coffin Lift"))->Clip);
}

void ACataclysmPallbearerCharacter::StepItsOwnRules()
{
	const UWorld* World = GetWorld();
	if (!World || UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	// TWO FRAMES EARLY, or his loop, which has the coffin on his back, would be seen between two of these movements.
	const double Soon = World->GetTimeSeconds() + 2.0 * FMath::Min(World->GetDeltaSeconds(), 0.05f);
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	const bool bStrikes = Brain && Brain->WindingUpAbility == CoffinAbility;
	if (bStrikes)
	{
		if (LastPlayedAnimation && LastPlayedAnimation == ClipOfAbility(CoffinAbility) && Soon >= WindUpBeganAtSeconds + CoffinWindUpSeconds)
		{
			PlayOneShotAtRate(CoffinLiesAnimation, 1.0f, 0.0f, /*bStaysToItsEnd=*/true);
		}
		return;
	}
	if (CarriesHisCoffin())
	{
		// A BLOW THAT NEVER CAME: he has it on his back again.
		BreakOff(CoffinLiesAnimation);
		return;
	}
	FVector FledFrom;
	if (bRanWithTheCoffin || UCataclysmFear::FleeSourceOf(this, FledFrom))
	{
		// HE RUNS, and his frightened walk has the coffin on his back. He still takes all of a blow until it would be there.
		bRanWithTheCoffin = true;
		BreakOff(CoffinLiesAnimation);
		BreakOff(CoffinLiftAnimation);
		return;
	}
	if (UCataclysmSkillEffects::CannotAct(this))
	{
		return;
	}
	const double UpAt = CoffinFellAtSeconds + CoffinLiesSeconds;
	if (Soon >= UpAt)
	{
		if (LastPlayedAnimation != CoffinLiftAnimation)
		{
			// STUNNED WHILE IT LAY, he has less time for it.
			PlayOneShot(CoffinLiftAnimation, static_cast<float>(FMath::Max(UpAt + CoffinIsLiftedSeconds - World->GetTimeSeconds(), 0.1)));
		}
	}
	else if (!IsPlayingAOneShot())
	{
		// STUNNED AND FREE AGAIN while it still lies: from the moment that has come.
		PlayOneShotAtRate(CoffinLiesAnimation, 1.0f, static_cast<float>(World->GetTimeSeconds() - CoffinFellAtSeconds), /*bStaysToItsEnd=*/true);
	}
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

void ACataclysmPallbearerCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	Super::BeginEnemyAbilityWindUp(Index, Target);
	if (Index != CoffinAbility)
	{
		return;
	}
	const float Size = static_cast<float>(GetActorScale3D().X);
	LayALane(Target, CoffinLaneCm * Size, LaneFrom, LaneTo);
	MarkUntilTheStrike(CoffinAbility, ACataclysmTelegraphMarker::ShowNarrowLine(
		this, LaneFrom, LaneTo, CoffinHalfWidthCm * Size, CoffinWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
}

void ACataclysmPallbearerCharacter::ThrowUpTheFloor()
{
	ThrownUpByItsBlow.Reset();
	const FVector Along = (LaneTo - LaneFrom).GetSafeNormal2D();
	const double LongCm = FVector::Dist2D(LaneFrom, LaneTo);
	const float Size = static_cast<float>(GetActorScale3D().X);
	for (const double Share : {0.25, 0.75})
	{
		CrackTheFloor(StruckGround, LaneFrom + Along * LongCm * Share, CrackRadiusCm * Size, FloorStaysCrackedSeconds);
	}
	for (const double Side : {-1.0, 1.0})
	{
		const FVector Out = FVector(-Along.Y, Along.X, 0.0) * Side;
		const double OutDegrees = Out.Rotation().Yaw;
		for (int32 Place = 0; Place < PlacesASide; ++Place)
		{
			const FVector At = LaneFrom + Along * LongCm * (Place + 0.5) / PlacesASide + Out * CoffinHalfWidthCm * Size;
			ThrowUpStones(StruckGround, At, StonesRadiusCm * Size, StonesAPlace, StonesLieSeconds);
		}
		// OUT OF ITS SIDES AT THE LID, near the far end, which strikes hardest.
		ThrowUp(SplintersPath, LaneFrom + Along * LongCm * 0.7 + (Out * 45.0 + FVector(0.0, 0.0, LidHighCm)) * Size, OutDegrees, Size);
		ThrowUp(EarthPath, LaneFrom + Along * LongCm * 0.55 + Out * CoffinHalfWidthCm * Size, OutDegrees, 0.8f * Size);
	}
}

void ACataclysmPallbearerCharacter::UseEnemyAbility(int32 Index, AActor* /*Target*/, const FVector& /*AimedAt*/)
{
	const UWorld* World = GetWorld();
	if (Index != CoffinAbility || !World)
	{
		return;
	}
	const float Size = static_cast<float>(GetActorScale3D().X);
	if (OwnMarkersAbility != CoffinAbility)
	{
		// WITH NO WARNING OF ITS OWN, as an echo of the past makes its one attack.
		LayALane(nullptr, CoffinLaneCm * Size, LaneFrom, LaneTo);
	}
	DismissOwnMarkers();
	// OFF HIS BACK BEFORE IT STRIKES, so what whom he strikes gives back he takes whole.
	CoffinFellAtSeconds = World->GetTimeSeconds();
	bRanWithTheCoffin = false;
	if (!IsPlayingAOneShot() || LastPlayedAnimation != CoffinLiesAnimation)
	{
		PlayOneShotAtRate(CoffinLiesAnimation, 1.0f, 0.0f, /*bStaysToItsEnd=*/true);
	}
	ThrowUpTheFloor();
	LastBlowCaught = 0;
	const FVector Up(0.0, 0.0, 90.0);
	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(CoffinTags);
	for (AActor* One : UCataclysmTargeting::FindEnemiesInMarkedLane(World, this, LaneFrom + Up, LaneTo + Up, CoffinHalfWidthCm * Size))
	{
		UCataclysmSkillEffects::ApplyHit(this, One, CoffinDamagePercent, HitTags);
		++LastBlowCaught;
	}
}
