// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmVoidlingCharacter.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Character/CataclysmImpCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "GameFramework/CharacterMovementComponent.h"

const TCHAR* ACataclysmVoidlingCharacter::BodyMeshPathInUse =
	TEXT("/Game/ParagonMinions/Characters/Minions/Dusk_Minions/Meshes/Minion_Lane_Melee_Dusk.Minion_Lane_Melee_Dusk");

// THE IMP'S CLIPS. The Dusk mesh names the skeleton these are made for, `Minion_Lane_Core_Skeleton` (read from both
// files, 2026-12-21), and the pack ships no clips under `Dusk_Minions`.
const TCHAR* ACataclysmVoidlingCharacter::AnimationFolderPath =
	TEXT("/Game/ParagonMinions/Characters/Minions/Down_Minions/Animations/Melee");

ACataclysmVoidlingCharacter::ACataclysmVoidlingCharacter()
{
	ArchetypeRow = TEXT("Voidling");

	CreatureLabel = TEXT("Voidling");
	BodyMeshPath = BodyMeshPathInUse;
	AnimationFolder = AnimationFolderPath;
	IdleClipName = TEXT("NonCombat_Idle");
	JogClipName = TEXT("NonCombat_JogFwd_B");
	// 0.8 s each, inside the 0.9 s interval at their authored speed. B's and C's strikes were not measured, and land at
	// the mean of the other three, as the Imp's do.
	SwingClipNames = {TEXT("Attack_A_SetA"), TEXT("Attack_B_SetA"), TEXT("Attack_C_SetA"), TEXT("Attack_D_SetA"),
					  TEXT("Attack_E_SetA")};
	SwingStrikeSeconds = {ACataclysmImpCharacter::RendAStrikeSeconds, ACataclysmImpCharacter::RendUnmeasuredStrikeSeconds,
						  ACataclysmImpCharacter::RendUnmeasuredStrikeSeconds, ACataclysmImpCharacter::RendDStrikeSeconds,
						  ACataclysmImpCharacter::RendEStrikeSeconds};
	DeathClipNames = {TEXT("Death_A"), TEXT("Death_B"), TEXT("Death_C"), TEXT("Death_D"), TEXT("Death_E")};
	CapsuleHalfHeightCm = VoidlingCapsuleHalfHeight;
	BodyScale = VoidlingMeshScale;
	AuthoredJogSpeedCmPerSecond = VoidlingAuthoredJogSpeedCmPerSecond;
	SetHitReactionClipsIn(AnimationFolderPath, TEXT("HitReact_Front"), TEXT("HitReact_Back"), TEXT("HitReact_Left"),
						  TEXT("HitReact_Right"));

	MeleeReachCm = DesignedMeleeReachCm;
	AttackIntervalSeconds = DesignedAttackIntervalSeconds;
	ResistancePercent = DesignedResistancePercent;
	CritChancePercent = DesignedCritChancePercent;
	CritMultiplierPercent = DesignedCritMultiplierPercent;
	EvasionPercent = DesignedEvasionPercent;
	EnergyShieldFraction = DesignedEnergyShieldFraction;
	NoticeRadiusCm = VoidlingNoticeRadiusCm;

	GetCapsuleComponent()->InitCapsuleSize(VoidlingCapsuleRadius, VoidlingCapsuleHalfHeight);
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);
}

float ACataclysmVoidlingCharacter::DesignedSecondsBetweenAttacks() const
{
	return DesignedAttackIntervalSeconds;
}

void ACataclysmVoidlingCharacter::AttackTarget(AActor* Target)
{
	// GNAW: one target at the Imp's reach, its five swipes in turn, the base class's blow when each connects.
	PlaySwingAt(Target);
}

bool ACataclysmVoidlingCharacter::MayClingTo(const AActor* Player) const
{
	// THE PLAYER FIRST: with nobody to compare sides with, `IsHostileTo` calls everything an enemy. It answers no for a
	// dead voidling and for one that fights for the player.
	FVector FledFrom;
	return IsValid(Player) && !IsClimbing() && UCataclysmTargeting::IsHostileTo(this, Player)
		&& !UCataclysmSkillEffects::CannotAct(this)
		&& !UCataclysmFear::FleeSourceOf(this, FledFrom)
		&& FVector::Dist2D(GetActorLocation(), Player->GetActorLocation())
			<= UCataclysmDungeonModifierEffects::VoidParasiteAttachCm;
}
