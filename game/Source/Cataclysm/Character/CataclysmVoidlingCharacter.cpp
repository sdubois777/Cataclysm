// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmVoidlingCharacter.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmClingingVoidlings.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmImpCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmGraveyardHeadstones.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/SoftObjectPath.h"

static TAutoConsoleVariable<int32> CVarCataclysmOwnBodies(
	TEXT("Cataclysm.OwnBodies"), 1,
	TEXT("1, today's: a Voidling made from now on wears a body of our own, where its files are installed. "
		 "0: the art pack's, which it wore before."),
	ECVF_Default);

const TCHAR* ACataclysmVoidlingCharacter::BodyMeshPathInUse =
	TEXT("/Game/ParagonMinions/Characters/Minions/Dusk_Minions/Meshes/Minion_Lane_Melee_Dusk.Minion_Lane_Melee_Dusk");

// THE IMP'S CLIPS. The Dusk mesh names the skeleton these are made for, `Minion_Lane_Core_Skeleton` (read from both
// files, 2026-12-21), and the pack ships no clips under `Dusk_Minions`.
const TCHAR* ACataclysmVoidlingCharacter::AnimationFolderPath =
	TEXT("/Game/ParagonMinions/Characters/Minions/Down_Minions/Animations/Melee");

const TCHAR* ACataclysmVoidlingCharacter::OwnAnimationFolderPath = TEXT("/Game/Creatures/Voidling/Clips");

const TArray<const TCHAR*>& ACataclysmVoidlingCharacter::OwnBodyMeshPaths()
{
	static const TArray<const TCHAR*> Paths = {
		TEXT("/Game/Creatures/Voidling/SK_Voidling_1.SK_Voidling_1"),
		TEXT("/Game/Creatures/Voidling/SK_Voidling_2.SK_Voidling_2"),
		TEXT("/Game/Creatures/Voidling/SK_Voidling_3.SK_Voidling_3"),
		TEXT("/Game/Creatures/Voidling/SK_Voidling_4.SK_Voidling_4"),
		TEXT("/Game/Creatures/Voidling/SK_Voidling_5.SK_Voidling_5"),
		TEXT("/Game/Creatures/Voidling/SK_Voidling_6.SK_Voidling_6"),
		TEXT("/Game/Creatures/Voidling/SK_Voidling_7.SK_Voidling_7"),
		TEXT("/Game/Creatures/Voidling/SK_Voidling_8.SK_Voidling_8"),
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
	WhichBody = OwnBodyFor(Which);
	const TCHAR* Path = OwnBodyMeshPaths()[WhichBody];
	if (!CataclysmArtLookup::TryLoad(Path))
	{
		return false;
	}
	BodyMeshPath = Path;
	AnimationFolder = OwnAnimationFolderPath;
	bInItsOwnBody = true;
	// ITS OWN MOVEMENTS. FIVE RAKES OF THREE KINDS, and each strikes at the moment today's swing in its place does
	// (`SwingStrikeSeconds`), so no blow falls sooner or later than before.
	IdleClipName = TEXT("Idle");
	JogClipName = TEXT("Run");
	SwingClipNames = {TEXT("Rake_1"), TEXT("Rake_2"), TEXT("Rake_3"), TEXT("Rake_4"), TEXT("Rake_5")};
	DeathClipNames = {TEXT("Death_Arms"), TEXT("Death_Side"), TEXT("Death_Back")};
	AuthoredJogSpeedCmPerSecond = OwnRunSpeedCmPerSecond;
	SetHitReactionClipsIn(OwnAnimationFolderPath, TEXT("Struck_Front"), TEXT("Struck_Back"), TEXT("Struck_Left"),
						  TEXT("Struck_Right"));
	return true;
}

UAnimSequence* ACataclysmVoidlingCharacter::LoadOwnClip(const TCHAR* Name)
{
	return Cast<UAnimSequence>(FSoftObjectPath(OwnClipPath(Name)).TryLoad());
}

FString ACataclysmVoidlingCharacter::OwnClipPath(const TCHAR* Name)
{
	return ClipPathIn(OwnAnimationFolderPath, Name);
}

void ACataclysmVoidlingCharacter::LoadItsOtherClips()
{
	if (!bInItsOwnBody)
	{
		return;
	}
	ClimbClip = LoadClip(TEXT("Climb"));
	StunnedClip = LoadClip(TEXT("Stunned"));
	DownClip = LoadClip(TEXT("Down"));
	DraggedClip = LoadClip(TEXT("Dragged"));
	AfraidClip = LoadClip(TEXT("Run_Afraid"));
	if (UCataclysmCreatureAnimInstance* Moves = UCataclysmCreatureAnimInstance::UseOn(GetMesh()))
	{
		Moves->LoopBlendSeconds = OwnBlendSeconds;
		Moves->bTentaclesTrail = true;
	}
	WasAt = GetActorLocation();
	// AND WHAT IT CLINGS WITH, for once it reaches the player nothing may wait for the disk.
	FCataclysmReadyAssets::LoadAhead(UCataclysmClingingVoidlings::WhatClings(), /*bWait=*/false);
}

UAnimSequence* ACataclysmVoidlingCharacter::LoopInsteadOf(UAnimSequence* Usual) const
{
	if (!bInItsOwnBody)
	{
		return Usual;
	}
	FVector FledFrom;
	UAnimSequence* Instead = UCataclysmSkillEffects::IsKnockedDown(this)					   ? DownClip.Get()
							 : UCataclysmSkillEffects::IsStunned(this)						   ? StunnedClip.Get()
							 : bDragged														   ? DraggedClip.Get()
							 : Usual == JogAnimation && UCataclysmFear::FleeSourceOf(this, FledFrom) ? AfraidClip.Get()
																							   : nullptr;
	return Instead ? Instead : Usual;
}

void ACataclysmVoidlingCharacter::StepItsOwnRules()
{
	const UWorld* World = GetWorld();
	USkeletalMeshComponent* Body = GetMesh();
	if (!bInItsOwnBody || !World || !Body)
	{
		return;
	}

	// DRAGGED: it moves over the floor and does not walk. A pull and a drag leave no state to ask for
	// (`UCataclysmSkillEffects::IsCrowdControlled`), so the movement itself is read.
	const float Seconds = World->GetDeltaSeconds();
	const FVector Now = GetActorLocation();
	if (Seconds > UE_SMALL_NUMBER)
	{
		const double Moved = FVector::Dist2D(Now, WasAt) / Seconds;
		bDragged = !IsClimbing() && Moved > DraggedAtCmPerSecond && Moved < 5000.0 && GetVelocity().Size2D() < 0.5 * Moved;
		WasAt = Now;
	}

	// CLIMBING OUT OF THE GROUND: the rule lifts the creature from 1.8 m down; the clip has the hands on the floor from the
	// beginning, so the body is drawn as if the creature stood there already.
	if (IsClimbing())
	{
		Body->SetRelativeLocation(
			FVector(0.0f, 0.0f, FCataclysmOpenGrave::ClimbDepthAt(ClimbedSeconds()) - CapsuleHalfHeightCm));
		if (!bClimbShown && ClimbClip)
		{
			UCataclysmCreatureAnimInstance::PlayOneShot(Body, ClimbClip,
														ClimbClip->GetPlayLength() / FCataclysmOpenGrave::ClimbSeconds,
														/*BlendInSeconds=*/0.0f);
			OneShotEndsAtSeconds = World->GetTimeSeconds() + FCataclysmOpenGrave::ClimbSeconds;
			CurrentLoopingAnimation = nullptr;
		}
		bClimbShown = true;
	}
	else if (bClimbShown)
	{
		bClimbShown = false;
		Body->SetRelativeLocation(FVector(0.0f, 0.0f, -CapsuleHalfHeightCm));
	}
}

void ACataclysmVoidlingCharacter::HandleDeath()
{
	Super::HandleDeath();
	const UWorld* World = GetWorld();
	if (!bInItsOwnBody || !World || !UCataclysmSkillEffects::IsDead(this) || !GetMesh())
	{
		return;
	}
	// THE VIOLET LIGHT GOES OUT and the skin stops swaying: the material counts from this moment, for the creature's own Tick
	// has ended.
	if (UMaterialInstanceDynamic* Skin = GetMesh()->CreateDynamicMaterialInstance(0))
	{
		Skin->SetScalarParameterValue(TEXT("DiedAt"), World->GetTimeSeconds());
	}
}

void ACataclysmVoidlingCharacter::BeginPlay()
{
	// BEFORE `Super`, which dresses it. A body already chosen, by the film of the bodies, is left alone.
	if (WearsItsOwnBody() && BodyMeshPath == BodyMeshPathInUse)
	{
		// AND ONE THAT A LOAD PUTS BACK WEARS THE BODY IT WORE.
		static int32 Number = 0;
		ChooseItsOwnBody(WhichBody == INDEX_NONE ? Number++ : WhichBody);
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
		// A BLOW IT HAS BEGUN LANDS FIRST, for its body is seen striking.
		&& !HasPendingBasicAttack()
		&& FVector::Dist2D(GetActorLocation(), Player->GetActorLocation())
			<= UCataclysmDungeonModifierEffects::VoidParasiteAttachCm;
}
