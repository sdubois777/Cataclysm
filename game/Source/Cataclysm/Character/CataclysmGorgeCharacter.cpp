// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmGorgeCharacter.h"

#include "AbilitySystem/CataclysmDamageTakenMultiplier.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmVoidBodies.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"

// AS THE RIFT DUELIST'S CUTS, a blow of its own body on whoever stands there, and `Keyword.Charge` for the way it comes.
const TCHAR* ACataclysmGorgeCharacter::BiteTags = TEXT("Type.AOE.PointBlank, Type.Strike, Type.Melee, Keyword.Charge");
// DRY EARTH AND GREY DUST, whoever's floor it is.
const TCHAR* ACataclysmGorgeCharacter::DustPath = TEXT("/Game/Effects/Systems/Skills/NS_Death_Crumbs.NS_Death_Crumbs");
const TCHAR* ACataclysmGorgeCharacter::DropsPath = TEXT("/Game/Effects/Systems/Skills/NS_Void_Spit.NS_Void_Spit");

ACataclysmGorgeCharacter::ACataclysmGorgeCharacter()
{
	ArchetypeRow = TEXT("Gorge");
	CreatureLabel = TEXT("Gorge");
	Wear(FCataclysmVoidBodies::Gorge(), {TEXT("Bite")});
	// ONCE ITS MOUTH IS SHUT, half a second before the movement ends. Until then its attack still goes on.
	AbilitiesItStandsFor = {BiteAbility};
	BlowEffects = {DustPath, DropsPath};

	MeleeReachCm = DesignedMeleeReachCm;
	AttackIntervalSeconds = DesignedAttackIntervalSeconds;
	ResistancePercent = DesignedResistancePercent;
	CritChancePercent = DesignedCritChancePercent;
	CritMultiplierPercent = DesignedCritMultiplierPercent;
	EvasionPercent = DesignedEvasionPercent;
	NoticeRadiusCm = GorgeNoticeRadiusCm;
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);
}

TArray<FCataclysmEnemyAbility> ACataclysmGorgeCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility Bite;
	Bite.Name = TEXT("Bite");
	Bite.MaxRangeCm = BiteLengthCm;
	Bite.CooldownSeconds = BiteCooldownSeconds;
	Bite.WindUpSeconds = BiteWindUpSeconds;
	Bite.DamagePercent = BiteDamagePercent;
	// IT CARRIES ITSELF DOWN THE LANE, and its brain turns it to its target first.
	Bite.Shape = ECataclysmSkillShape::Movement;
	Bite.MarkerRadiusCm = BiteHalfWidthCm;
	// IT DRAWS ITS OWN: its brain marks no lane narrower than two metres, and would mark one through a wall.
	Bite.bDrawsNoMarker = true;
	if (UCataclysmSkillEffects::IsPinned(this) || ACataclysmTerrain::IsHeldInAPit(this))
	{
		// HELD WHERE IT IS it cannot throw itself, and would mark a lane for nothing.
		Bite.Phase = PhaseNeverReached;
	}
	return {Bite};
}

bool ACataclysmGorgeCharacter::IsItsMouthOpen() const
{
	const UWorld* World = GetWorld();
	return World && MouthOpenedAtSeconds >= 0.0
		&& World->GetTimeSeconds() < MouthOpenedAtSeconds + MouthStaysOpenSeconds + MouthShutsSeconds;
}

void ACataclysmGorgeCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	Super::BeginEnemyAbilityWindUp(Index, Target);
	if (Index != BiteAbility)
	{
		return;
	}
	LayALane(Target, BiteLengthCm, LaneFrom, LaneTo);
	MarkUntilTheStrike(BiteAbility, ACataclysmTelegraphMarker::ShowNarrowLine(
		this, LaneFrom, LaneTo, BiteHalfWidthCm,
		BiteWindUpSeconds + BiteFliesSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
}

void ACataclysmGorgeCharacter::UseEnemyAbility(int32 Index, AActor* /*Target*/, const FVector& /*AimedAt*/)
{
	if (Index != BiteAbility || !GetWorld())
	{
		return;
	}
	if (OwnMarkersAbility != BiteAbility)
	{
		// WITH NO WARNING OF ITS OWN, as an echo of the past makes its one attack.
		LayALane(nullptr, BiteLengthCm, LaneFrom, LaneTo);
	}
	LastBiteCaught = -1;
	// IT ONLY CARRIES THE BODY, and touches nobody on the way: the lane is struck once, as it arrives.
	BeginCharge(LaneTo, BiteLengthCm / BiteFliesSeconds, BiteHalfWidthCm, /*DamagePercent=*/0.0f);
	bFlies = IsCharging();
	FliesSinceSeconds = GetWorld()->GetTimeSeconds();
	if (!bFlies)
	{
		// REFUSED: held in a pit, or by Long Horizon, since the warning began.
		DismissOwnMarkers();
		BreakOff(ClipOfAbility(BiteAbility));
	}
}

void ACataclysmGorgeCharacter::ThrowUpWhereItLands()
{
	ThrownUpByItsBlow.Reset();
	const FVector Way = (LaneTo - LaneFrom).GetSafeNormal2D(UE_SMALL_NUMBER, GetActorForwardVector().GetSafeNormal2D());
	const FVector Beside(-Way.Y, Way.X, 0.0);
	const FVector Feet = FeetOf(this);
	const USkeletalMeshComponent* Body = GetMesh();
	const TArray<FName>& Hands = FCataclysmVoidBodies::Gorge().FeetBones;
	for (int32 Hand = 0; Hand < Hands.Num(); ++Hand)
	{
		// WITHOUT ITS BODY at the corners of the room it takes: the two in front first.
		FVector At = Feet + (Way * (Hand < 2 ? 1.0 : -1.0) + Beside * (Hand % 2 ? 1.0 : -1.0)) * GetSimpleCollisionRadius();
		if (Body && Body->DoesSocketExist(Hands[Hand]))
		{
			At = Body->GetSocketLocation(Hands[Hand]);
		}
		At.Z = Feet.Z;
		ThrowUp(DustPath, At, 0.0, DustScale);
	}
	ThrowUp(DropsPath, Feet + Way * MouthAheadCm + FVector(0.0, 0.0, MouthHighCm), Way.Rotation().Yaw);
}

void ACataclysmGorgeCharacter::BiteAsItArrives()
{
	bFlies = false;
	DismissOwnMarkers();
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	ThrowUpWhereItLands();
	const FVector Up(0.0, 0.0, 90.0);
	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(BiteTags);
	LastBiteCaught = 0;
	for (AActor* One : UCataclysmTargeting::FindEnemiesInMarkedLane(World, this, LaneFrom + Up, LaneTo + Up, BiteHalfWidthCm))
	{
		UCataclysmSkillEffects::ApplyHit(this, One, BiteDamagePercent, HitTags);
		++LastBiteCaught;
	}
	if (UCataclysmSkillEffects::IsDead(this))
	{
		// WHOM IT BIT HAD THORNS.
		return;
	}
	MouthOpenedAtSeconds = World->GetTimeSeconds();
	UCataclysmDamageTakenMultiplier::Hold(this, OpenMouthDamageTakenMultiplier, MouthStaysOpenSeconds + MouthShutsSeconds);
}

bool ACataclysmGorgeCharacter::IsAgainstSomeoneInItsLane() const
{
	const FVector Up(0.0, 0.0, 90.0);
	for (const AActor* One : UCataclysmTargeting::FindEnemiesInMarkedLane(GetWorld(), this, LaneFrom + Up, LaneTo + Up, BiteHalfWidthCm))
	{
		if (FVector::Dist2D(GetActorLocation(), One->GetActorLocation())
			<= GetSimpleCollisionRadius() + One->GetSimpleCollisionRadius() + ArrivesWithinCm)
		{
			return true;
		}
	}
	return false;
}

void ACataclysmGorgeCharacter::StepItsOwnRules()
{
	if (!bFlies)
	{
		return;
	}
	const bool bTooLong = GetWorld()->GetTimeSeconds() > FliesSinceSeconds + BiteFliesSeconds + BiteFliesTooLongSeconds;
	// FEAR, A LEASH AND A CORNER BESIDE ITS LANE end the charge themselves, wherever it is then.
	const bool bEndedShort = !IsCharging()
		&& FVector::Dist2D(GetActorLocation(), LaneTo) > GetSimpleCollisionRadius() + ArrivesWithinCm;
	if (UCataclysmSkillEffects::CannotAct(this) || UCataclysmSkillEffects::IsPinned(this) || IsKeptFromMovingItself()
		|| (IsCharging() ? bTooLong : bEndedShort))
	{
		// STOPPED ON ITS WAY, it bites nobody and opens no mouth.
		bFlies = false;
		CancelCharge();
		DismissOwnMarkers();
		// OR IT WOULD BE SEEN with its mouth open all the same.
		BreakOff(ClipOfAbility(BiteAbility));
		return;
	}
	// THE BODY OF SOMEONE IN ITS LANE STOPS IT, because the engine pushes two bodies apart each frame, and then it never came
	// to the lane's end and bit nobody who stood still (film of 2026-12-30). It has arrived where they are. Never before its
	// flight would have been over, which is the time its mark on the floor leaves to step out.
	const bool bStoppedByOneItBites = IsCharging() && GetWorld()->GetTimeSeconds() >= FliesSinceSeconds + BiteFliesSeconds
		&& IsAgainstSomeoneInItsLane();
	if (bStoppedByOneItBites)
	{
		CancelCharge();
	}
	if (!IsCharging())
	{
		BiteAsItArrives();
	}
}

void ACataclysmGorgeCharacter::HandleDeath()
{
	Super::HandleDeath();
	if (UCataclysmSkillEffects::IsDead(this))
	{
		bFlies = false;
		MouthOpenedAtSeconds = -1.0;
	}
}
