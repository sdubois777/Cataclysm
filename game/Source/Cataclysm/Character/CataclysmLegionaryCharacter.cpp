// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmLegionaryCharacter.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

// FENG MAO IN HIS ROYALGUARD SKIN, a guess at the owner's "golden armor" (see the header). The skin is a mesh of Feng
// Mao's own skeleton (`FengMao_Skeleton`, read from the asset 2026-12-10), so every Feng Mao clip plays on it.
const TCHAR* ACataclysmLegionaryCharacter::BodyMeshPathInUse =
	TEXT("/Game/ParagonFengMao/Characters/Heroes/FengMao/Skins/Tier_2/RoyalGuard/Meshes/RoyalGuard.RoyalGuard");

const TCHAR* ACataclysmLegionaryCharacter::AnimationFolderPath =
	TEXT("/Game/ParagonFengMao/Characters/Heroes/FengMao/Animations");

ACataclysmLegionaryCharacter::ACataclysmLegionaryCharacter()
{
	ArchetypeRow = TEXT("Legionary");

	CreatureLabel = TEXT("Legionary");
	BodyMeshPath = BodyMeshPathInUse;
	AnimationFolder = AnimationFolderPath;
	// 10.000 s; `Jog_Fwd` is 0.867 s. Read from each clip's SequenceLength, 2026-12-10.
	IdleClipName = TEXT("Idle");
	JogClipName = TEXT("Jog_Fwd");
	AuthoredJogSpeedCmPerSecond = MeasuredJogCmPerSecond;
	// 0.600, 0.600 and 0.767 s, each inside the 1.0 s interval, so each plays at its authored speed.
	SwingClipNames = {TEXT("Melee_A_Fast"), TEXT("Melee_B_Fast"), TEXT("Melee_C_Fast")};
	SwingStrikeSeconds = {SwordCutAStrikeSeconds, SwordCutBStrikeSeconds, SwordCutCStrikeSeconds};
	// 0.933 and 0.767 s.
	DeathClipNames = {TEXT("Death_Fwd"), TEXT("Death_Bwd")};
	// 1.067 s.
	AbilityClipNames = {TEXT("Dash_Attack")};
	AbilityReleaseSeconds = {LungeReleaseSeconds};
	CapsuleHalfHeightCm = LegionaryCapsuleHalfHeight;
	// FOUR SIDES, FOUR CLIPS, 0.467 to 0.667 s and additive.
	SetHitReactionClipsIn(AnimationFolderPath, TEXT("HitReact_Fwd"), TEXT("HitReact_Bwd"), TEXT("HitReact_Left"),
						  TEXT("HitReact_Right"));

	MeleeReachCm = DesignedMeleeReachCm;
	AttackIntervalSeconds = DesignedAttackIntervalSeconds;
	ResistancePercent = DesignedResistancePercent;
	CritChancePercent = DesignedCritChancePercent;
	CritMultiplierPercent = DesignedCritMultiplierPercent;
	EvasionPercent = DesignedEvasionPercent;
	EnergyShieldFraction = DesignedEnergyShieldFraction;
	NoticeRadiusCm = LegionaryNoticeRadiusCm;

	GetCapsuleComponent()->InitCapsuleSize(LegionaryCapsuleRadius, LegionaryCapsuleHalfHeight);
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);
}

float ACataclysmLegionaryCharacter::DesignedSecondsBetweenAttacks() const
{
	return DesignedAttackIntervalSeconds;
}

void ACataclysmLegionaryCharacter::AttackTarget(AActor* Target)
{
	// THE SWORD CUT: one target at a sword's reach, the base class's blow when the cut connects.
	PlaySwingAt(Target);
}

TArray<FCataclysmEnemyAbility> ACataclysmLegionaryCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility Lunge;
	Lunge.Name = TEXT("Lunge");
	// FROM THE GROUND IT COULD NOT WALK DURING THE WIND-UP TO THE END OF ITS RUN.
	Lunge.MinRangeCm = LungeMinimumRangeCm;
	Lunge.MaxRangeCm = LungeRangeCm;
	Lunge.CooldownSeconds = LungeCooldownSeconds;
	Lunge.WindUpSeconds = LungeWindUpSeconds;
	Lunge.DamagePercent = LungeDamagePercent;
	Lunge.Shape = ECataclysmSkillShape::Movement;
	Lunge.bArcsOntoItsTarget = false;
	Lunge.MarkerRadiusCm = LungeRadiusCm;
	return {Lunge};
}

void ACataclysmLegionaryCharacter::UseEnemyAbility(int32 Index, AActor* /*Target*/, const FVector& AimedAt)
{
	if (Index != LungeAbility || !GetWorld())
	{
		return;
	}
	// TO THE END OF THE MARKED LANE (`ACataclysmEnemyController::AimPointFor` gives a Movement ability the far end of
	// its run), and not after the player: a committed charge runs its full distance, which is what makes its marker
	// walkable. It goes through what it hits and shoves nothing.
	BeginCharge(AimedAt, LungeSpeedCmPerSecond, LungeRadiusCm, LungeDamagePercent, /*KnockbackCm=*/0.0f);
}
