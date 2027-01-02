// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmShieldbearerCharacter.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"

// TERRA'S DEFAULT MESH, which is silver: the owner's "Terra - silver skin" (see the header). It is a mesh of Terra's
// own skeleton (`Terra_Skeleton`, read from the asset 2026-12-10), so every Terra clip plays on it.
const TCHAR* ACataclysmShieldbearerCharacter::BodyMeshPathInUse =
	TEXT("/Game/ParagonTerra/Characters/Heroes/Terra/Meshes/Terra.Terra");

const TCHAR* ACataclysmShieldbearerCharacter::AnimationFolderPath =
	TEXT("/Game/ParagonTerra/Characters/Heroes/Terra/Animations");

// A HALF CIRCLE OF AXE: area damage in front of it, melee, the Gatekeeper's Dread Cleave's tags.
const TCHAR* ACataclysmShieldbearerCharacter::WideSwingTags = TEXT("Type.AOE.PointBlank, Type.Strike, Type.Melee");

ACataclysmShieldbearerCharacter::ACataclysmShieldbearerCharacter()
{
	ArchetypeRow = TEXT("Shieldbearer");

	CreatureLabel = TEXT("Shieldbearer");
	BodyMeshPath = BodyMeshPathInUse;
	AnimationFolder = AnimationFolderPath;
	// 11.333 s, its one idle; `Jog_Fwd` is 1.667 s. Lengths read from each clip's SequenceLength, 2026-12-10.
	IdleClipName = TEXT("Idle");
	// ITS PART IN ITS LEADER'S ORDERS (slice S4b): Terra's `E_ability` as the line advances, a guess until the owner
	// sees it, and Terra's helmet closing as it holds the line, the proposal's "close their helmets and plant".
	OrderClipName = TEXT("E_ability");
	HoldClipName = TEXT("RMB_helmet_closing");
	JogClipName = TEXT("Jog_Fwd");
	// 1.267, 1.333 and 1.133 s, each inside the 1.4 s interval, so each plays at its authored speed. NOT `_D_slow`,
	// whose strike could not be measured (see the header).
	SwingClipNames = {TEXT("Primary_Melee_A_slow"), TEXT("Primary_Melee_B_slow"), TEXT("Primary_Melee_C_slow")};
	SwingStrikeSeconds = {AxeSwingAStrikeSeconds, AxeSwingBStrikeSeconds, AxeSwingCStrikeSeconds};
	// 1.200 s, its one death.
	DeathClipNames = {TEXT("Death")};
	AbilityClipNames = {TEXT("Q_swing_B")};
	AbilityReleaseSeconds = {WideSwingReleaseSeconds};
	// WHAT IS LEFT OF THE CLIP AFTER THE BLOW, up to 2.75 s, ends as soon as it walks.
	AbilitiesItStandsFor = {WideSwingAbility};
	CapsuleHalfHeightCm = ShieldbearerCapsuleHalfHeight;
	// FOUR SIDES, FOUR CLIPS, each 1.167 s and additive.
	SetHitReactionClipsIn(AnimationFolderPath, TEXT("HitReact_Front"), TEXT("HitReact_Back"), TEXT("HitReact_Left"),
						  TEXT("HitReact_Right"));

	MeleeReachCm = DesignedMeleeReachCm;
	AttackIntervalSeconds = DesignedAttackIntervalSeconds;
	ResistancePercent = DesignedResistancePercent;
	CritChancePercent = DesignedCritChancePercent;
	CritMultiplierPercent = DesignedCritMultiplierPercent;
	EvasionPercent = DesignedEvasionPercent;
	EnergyShieldFraction = DesignedEnergyShieldFraction;
	NoticeRadiusCm = ShieldbearerNoticeRadiusCm;

	GetCapsuleComponent()->InitCapsuleSize(ShieldbearerCapsuleRadius, ShieldbearerCapsuleHalfHeight);
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);
}

float ACataclysmShieldbearerCharacter::DesignedSecondsBetweenAttacks() const
{
	return DesignedAttackIntervalSeconds;
}

void ACataclysmShieldbearerCharacter::AttackTarget(AActor* Target)
{
	// THE AXE SWING: one target at contact, the base class's blow when the swing connects.
	PlaySwingAt(Target);
}

TArray<FCataclysmEnemyAbility> ACataclysmShieldbearerCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility Wide;
	Wide.Name = TEXT("Wide Swing");
	Wide.MinRangeCm = 0.0f;
	// WHEN THE PLAYER IS WITHIN ITS REACH: its answer to being reached.
	Wide.MaxRangeCm = WideSwingRadiusCm;
	Wide.CooldownSeconds = WideSwingCooldownSeconds;
	Wide.WindUpSeconds = WideSwingWindUpSeconds;
	Wide.DamagePercent = WideSwingDamagePercent;
	Wide.Shape = ECataclysmSkillShape::Strike;
	Wide.bArcsOntoItsTarget = false;
	// THE MARKER IS THE AREA THAT HURTS: a half circle from its feet toward where the wind-up was aimed.
	Wide.MarkerRadiusCm = WideSwingRadiusCm;
	Wide.ConeAngleDegrees = WideSwingAngleDegrees;
	return {Wide};
}

void ACataclysmShieldbearerCharacter::UseEnemyAbility(int32 Index, AActor* /*Target*/, const FVector& AimedAt)
{
	UWorld* World = GetWorld();
	if (Index != WideSwingAbility || !World)
	{
		return;
	}
	// TOWARD WHERE THE WIND-UP WAS AIMED, which is where the marker was drawn, and not toward where the player is now:
	// the marker is the promise, and a player who walked out of it is not hit.
	FVector Forward = AimedAt - GetActorLocation();
	Forward.Z = 0.0f;
	if (!Forward.Normalize())
	{
		Forward = GetActorForwardVector();
	}
	const FGameplayTagContainer SwingTags = UCataclysmSkillShapes::TagsFromCell(WideSwingTags);
	LastWideSwingCaught = 0;
	for (AActor* Caught : UCataclysmTargeting::FindEnemiesInCone(World, this, GetActorLocation(), Forward,
																  WideSwingRadiusCm, WideSwingAngleDegrees))
	{
		UCataclysmSkillEffects::ApplyHit(this, Caught, WideSwingDamagePercent, SwingTags);
		++LastWideSwingCaught;
	}
}

void ACataclysmShieldbearerCharacter::StandAsideForIt(bool bStandAside)
{
	if (bStandAside)
	{
		for (TActorIterator<ACataclysmEnemyCharacter> It(GetWorld()); It; ++It)
		{
			if (*It != this && !UCataclysmTargeting::IsHostileTo(*It, this))
			{
				StoodAside.Add(*It);
			}
		}
	}
	for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Each : StoodAside)
	{
		if (ACataclysmEnemyCharacter* const Other = Each.Get())
		{
			Other->GetCapsuleComponent()->IgnoreActorWhenMoving(this, bStandAside);
			GetCapsuleComponent()->IgnoreActorWhenMoving(Other, bStandAside);
		}
	}
	if (!bStandAside)
	{
		StoodAside.Reset();
	}
}

void ACataclysmShieldbearerCharacter::JoinALine()
{
	if (!bInALine)
	{
		bInALine = true;
		LineVelocity = FVector::ZeroVector;
		StandAsideForIt(true);
	}
}

void ACataclysmShieldbearerCharacter::WalkInTheLine(const FVector& OnTheFloor, float SpeedCmPerSecond)
{
	GetCharacterMovement()->StopMovementImmediately();
	LineVelocity = FVector(-SpeedCmPerSecond, 0.0, 0.0);
	SetActorLocationAndRotation(OnTheFloor + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), FRotator(0.0, 180.0, 0.0));
}

void ACataclysmShieldbearerCharacter::LeaveTheLine()
{
	if (bInALine)
	{
		bInALine = false;
		LineVelocity = FVector::ZeroVector;
		StandAsideForIt(false);
	}
}

FVector ACataclysmShieldbearerCharacter::GetVelocity() const
{
	// AS A CHARGE SAYS ITS OWN: the line moves it with `SetActorLocation`, and its walk is chosen from this.
	return bInALine ? LineVelocity : Super::GetVelocity();
}
