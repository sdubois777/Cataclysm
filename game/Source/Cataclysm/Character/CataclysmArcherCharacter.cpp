// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmArcherCharacter.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"

// SPARROW IN HER ROGUE SKIN, a guess at the owner's "black cloak" (see the header). The skin is a mesh of Sparrow's own
// skeleton (`Sparrow_Skeleton`, read from the asset 2026-12-10), so every Sparrow clip plays on it.
const TCHAR* ACataclysmArcherCharacter::BodyMeshPathInUse =
	TEXT("/Game/ParagonSparrow/Characters/Heroes/Sparrow/Skins/Rogue/Meshes/Sparrow_Rogue.Sparrow_Rogue");

const TCHAR* ACataclysmArcherCharacter::AnimationFolderPath =
	TEXT("/Game/ParagonSparrow/Characters/Heroes/Sparrow/Animations");

// A PROJECTILE, RANGED: the Corrupted Sentinel's bolt's tags. No area tag, so the arrow is a direct hit that can be
// evaded.
const TCHAR* ACataclysmArcherCharacter::ArrowTags = TEXT("Type.Projectile, Type.Ranged");

ACataclysmArcherCharacter::ACataclysmArcherCharacter()
{
	ArchetypeRow = TEXT("Archer");

	CreatureLabel = TEXT("Archer");
	BodyMeshPath = BodyMeshPathInUse;
	AnimationFolder = AnimationFolderPath;
	// 10.000 s; `idle_relaxed` (33.733 s) is the alternative. `Jog_Fwd` is 2.133 s. Read 2026-12-10.
	IdleClipName = TEXT("idle");
	// AS IT DRAWS ITS LEADER'S VOLLEY (slice S4a): Sparrow's arrow-rain cast, aimed upward.
	OrderClipName = TEXT("R_Ability_Med_Fire");
	JogClipName = TEXT("Jog_Fwd");
	// 0.733 and 1.033 s.
	DeathClipNames = {TEXT("Death_Fwd"), TEXT("Death_Bwd")};
	// 0.600 s, the shortest of its three shots, so a shot every second fits.
	AbilityClipNames = {TEXT("Primary_Fire_Fast")};
	AbilityReleaseSeconds = {ArrowReleaseSeconds};
	AbilityStartSeconds = {ArrowDrawBeginsSeconds};
	CapsuleHalfHeightCm = ArcherCapsuleHalfHeight;
	// FOUR SIDES, FOUR CLIPS, 0.600 to 0.667 s and additive.
	SetHitReactionClipsIn(AnimationFolderPath, TEXT("HitReact_Fwd"), TEXT("HitReact_Bwd"), TEXT("HitReact_Left"),
						  TEXT("HitReact_Right"));

	// ITS "MELEE REACH" IS ITS ARROW'S RANGE, as the Succubus's is: the distance it stops walking at.
	MeleeReachCm = ArrowRangeCm;
	AttackIntervalSeconds = DesignedAttackIntervalSeconds;
	ResistancePercent = DesignedResistancePercent;
	CritChancePercent = DesignedCritChancePercent;
	CritMultiplierPercent = DesignedCritMultiplierPercent;
	EvasionPercent = DesignedEvasionPercent;
	EnergyShieldFraction = DesignedEnergyShieldFraction;
	NoticeRadiusCm = ArcherNoticeRadiusCm;

	GetCapsuleComponent()->InitCapsuleSize(ArcherCapsuleRadius, ArcherCapsuleHalfHeight);
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);
}

float ACataclysmArcherCharacter::DesignedSecondsBetweenAttacks() const
{
	return DesignedAttackIntervalSeconds;
}

void ACataclysmArcherCharacter::AttackTarget(AActor* /*Target*/)
{
	// NOTHING, as the Succubus and the Lich: its reach is its arrow's 10 metres, and the base class's melee hit at that
	// reach would be a free blow from nowhere. Its ordinary attack is the Arrow, an entry in `EnemyAbilities`.
}

TArray<FCataclysmEnemyAbility> ACataclysmArcherCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility Arrow;
	Arrow.Name = TEXT("Arrow");
	Arrow.MinRangeCm = 0.0f;
	Arrow.MaxRangeCm = ArrowRangeCm;
	Arrow.CooldownSeconds = 0.0f;
	Arrow.WindUpSeconds = ArrowWindUpSeconds;
	Arrow.DamagePercent = ArrowDamagePercent;
	Arrow.Shape = ECataclysmSkillShape::Projectile;
	Arrow.bArcsOntoItsTarget = false;
	Arrow.MarkerRadiusCm = ArrowRadiusCm;
	// A QUICK CAST: no lane on the ground; the arrow in flight is the warning.
	Arrow.bDrawsNoMarker = true;
	Arrow.bIsBasicAttack = true;
	return {Arrow};
}

void ACataclysmArcherCharacter::UseEnemyAbility(int32 Index, AActor* /*Target*/, const FVector& AimedAt)
{
	if (Index != ArrowAbility || !GetWorld())
	{
		return;
	}
	// FROM THE MIDDLE OF THE CREATURE, as Soulfire: no hand bone was measured. Aimed where the target stood when the
	// shot began, flat, so a player who moved after it began can step out of its line.
	LastShotFired = ACataclysmProjectile::Fire(
		this, GetActorLocation(), AimedAt, ArrowRadiusCm, ArrowSpeedCmPerSecond, /*InPierce=*/0,
		/*bInReturns=*/false, ArrowDamagePercent, UCataclysmSkillShapes::TagsFromCell(ArrowTags),
		/*bInBurns=*/false, /*InBodyMesh=*/nullptr, /*InFlightSeconds=*/0.0f, /*InCritChancePercent=*/-1.0f,
		/*InSkillHealthCostPercent=*/-1.0f, /*InFiringSkill=*/nullptr, /*bInQuickCast=*/true);
}
