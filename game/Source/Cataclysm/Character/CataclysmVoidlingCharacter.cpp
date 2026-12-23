// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmVoidlingCharacter.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmImpCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarCataclysmOwnBodies(
	TEXT("Cataclysm.OwnBodies"), 0,
	TEXT("1: a Voidling made from now on wears a body of our own instead of the art pack's, where its files are installed. "
		 "0, today's: the art pack's. The project owner has not judged the new body yet."),
	ECVF_Default);

const TCHAR* ACataclysmVoidlingCharacter::BodyMeshPathInUse =
	TEXT("/Game/ParagonMinions/Characters/Minions/Dusk_Minions/Meshes/Minion_Lane_Melee_Dusk.Minion_Lane_Melee_Dusk");

// THE IMP'S CLIPS. The Dusk mesh names the skeleton these are made for, `Minion_Lane_Core_Skeleton` (read from both
// files, 2026-12-21), and the pack ships no clips under `Dusk_Minions`.
const TCHAR* ACataclysmVoidlingCharacter::AnimationFolderPath =
	TEXT("/Game/ParagonMinions/Characters/Minions/Down_Minions/Animations/Melee");

const TCHAR* ACataclysmVoidlingCharacter::OwnAnimationFolderPath = TEXT("/Game/ParagonMade/Voidling/Clips");

const TArray<const TCHAR*>& ACataclysmVoidlingCharacter::OwnBodyMeshPaths()
{
	static const TArray<const TCHAR*> Paths = {
		TEXT("/Game/ParagonMade/Voidling/SK_Voidling_1.SK_Voidling_1"),
		TEXT("/Game/ParagonMade/Voidling/SK_Voidling_2.SK_Voidling_2"),
		TEXT("/Game/ParagonMade/Voidling/SK_Voidling_3.SK_Voidling_3"),
		TEXT("/Game/ParagonMade/Voidling/SK_Voidling_4.SK_Voidling_4"),
		TEXT("/Game/ParagonMade/Voidling/SK_Voidling_5.SK_Voidling_5"),
		TEXT("/Game/ParagonMade/Voidling/SK_Voidling_6.SK_Voidling_6"),
		TEXT("/Game/ParagonMade/Voidling/SK_Voidling_7.SK_Voidling_7"),
		TEXT("/Game/ParagonMade/Voidling/SK_Voidling_8.SK_Voidling_8"),
	};
	return Paths;
}

int32 ACataclysmVoidlingCharacter::OwnBodyFor(int32 Number)
{
	return FMath::Abs(Number % OwnBodyMeshPaths().Num());
}

bool ACataclysmVoidlingCharacter::WearsItsOwnBody()
{
	return CVarCataclysmOwnBodies.GetValueOnGameThread() == 1;
}

bool ACataclysmVoidlingCharacter::ChooseItsOwnBody(int32 Which)
{
	const TCHAR* Path = OwnBodyMeshPaths()[OwnBodyFor(Which)];
	if (!CataclysmArtLookup::TryLoad(Path))
	{
		return false;
	}
	BodyMeshPath = Path;
	AnimationFolder = OwnAnimationFolderPath;
	return true;
}

void ACataclysmVoidlingCharacter::BeginPlay()
{
	// BEFORE `Super`, which dresses it. A body already chosen, by the film of the bodies, is left alone.
	if (WearsItsOwnBody() && BodyMeshPath == BodyMeshPathInUse)
	{
		static int32 Number = 0;
		ChooseItsOwnBody(Number++);
	}
	Super::BeginPlay();
}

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

#if !UE_BUILD_SHIPPING
bool ACataclysmVoidlingCharacter::bNoneClings = false;
#endif

bool ACataclysmVoidlingCharacter::MayClingTo(const AActor* Player) const
{
#if !UE_BUILD_SHIPPING
	if (bNoneClings)
	{
		return false;
	}
#endif
	// THE PLAYER FIRST: with nobody to compare sides with, `IsHostileTo` calls everything an enemy. It answers no for a
	// dead voidling and for one that fights for the player.
	FVector FledFrom;
	return IsValid(Player) && !IsClimbing() && UCataclysmTargeting::IsHostileTo(this, Player)
		&& !UCataclysmSkillEffects::CannotAct(this)
		&& !UCataclysmFear::FleeSourceOf(this, FledFrom)
		&& FVector::Dist2D(GetActorLocation(), Player->GetActorLocation())
			<= UCataclysmDungeonModifierEffects::VoidParasiteAttachCm;
}
