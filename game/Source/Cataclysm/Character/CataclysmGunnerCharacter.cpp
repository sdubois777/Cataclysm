// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmGunnerCharacter.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"

// MURDOCK IN HIS MATTE BLACK SKIN, a guess at the owner's "all black" (see the header). The skin is a mesh of Murdock's
// own skeleton (`Murdock_Skeleton`, read from the asset 2026-12-10), so every Murdock clip plays on it.
const TCHAR* ACataclysmGunnerCharacter::BodyMeshPathInUse =
	TEXT("/Game/ParagonMurdock/Characters/Heroes/Murdock/Skins/CS_MatteBlack/Mesh/Murdock_SF.Murdock_SF");

const TCHAR* ACataclysmGunnerCharacter::AnimationFolderPath =
	TEXT("/Game/ParagonMurdock/Characters/Heroes/Murdock/Animations");

// A PROJECTILE, RANGED: the Archer's arrow's tags. No area tag, so each pellet is a direct hit that can be evaded.
const TCHAR* ACataclysmGunnerCharacter::SpreadShotTags = TEXT("Type.Projectile, Type.Ranged");
const TCHAR* ACataclysmGunnerCharacter::TheElevenTags = TEXT("Type.Projectile, Type.Ranged");

ACataclysmGunnerCharacter::ACataclysmGunnerCharacter()
{
	ArchetypeRow = TEXT("Gunner");

	CreatureLabel = TEXT("Gunner");
	BodyMeshPath = BodyMeshPathInUse;
	AnimationFolder = AnimationFolderPath;
	// 3.000 s; `Jog_Fwd` is 0.733 s. Lengths read from each clip's SequenceLength, 2026-12-10.
	IdleClipName = TEXT("Idle");
	JogClipName = TEXT("Jog_Fwd");
	AuthoredJogSpeedCmPerSecond = MeasuredJogCmPerSecond;
	// 2.000 s each.
	DeathClipNames = {TEXT("Death_Fwd"), TEXT("Death_Bwd")};
	// IN THE ORDER OF `EnemyAbilities`: `TheEleven` (3.433 s) and `SpreadShot` (1.233 s, inside the 1.5 s interval).
	AbilityClipNames = {TEXT("TheEleven"), TEXT("SpreadShot")};
	AbilityReleaseSeconds = {TheElevenReleaseSeconds, SpreadShotReleaseSeconds};
	AbilitiesItStandsFor = {TheElevenAbility, SpreadShotAbility};
	CapsuleHalfHeightCm = GunnerCapsuleHalfHeight;
	// FOUR SIDES, FOUR CLIPS, 0.467 to 0.667 s and additive.
	SetHitReactionClipsIn(AnimationFolderPath, TEXT("HitReact_Fwd"), TEXT("HitReact_Bwd"), TEXT("HitReact_Left"),
						  TEXT("HitReact_Right"));

	// ITS "MELEE REACH" IS ITS SPREAD SHOT'S RANGE, as the Archer's is its arrow's: the distance it stops walking at.
	MeleeReachCm = SpreadShotRangeCm;
	AttackIntervalSeconds = DesignedAttackIntervalSeconds;
	ResistancePercent = DesignedResistancePercent;
	CritChancePercent = DesignedCritChancePercent;
	CritMultiplierPercent = DesignedCritMultiplierPercent;
	EvasionPercent = DesignedEvasionPercent;
	EnergyShieldFraction = DesignedEnergyShieldFraction;
	NoticeRadiusCm = GunnerNoticeRadiusCm;

	GetCapsuleComponent()->InitCapsuleSize(GunnerCapsuleRadius, GunnerCapsuleHalfHeight);
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);
}

float ACataclysmGunnerCharacter::DesignedSecondsBetweenAttacks() const
{
	return DesignedAttackIntervalSeconds;
}

void ACataclysmGunnerCharacter::AttackTarget(AActor* /*Target*/)
{
	// NOTHING, as the Archer: its reach is its spread shot's 6 metres, and the base class's melee hit at that reach
	// would be a free blow from nowhere. Its ordinary attack is the Spread Shot, an entry in `EnemyAbilities`.
}

TArray<FCataclysmEnemyAbility> ACataclysmGunnerCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility Eleven;
	Eleven.Name = TEXT("The Eleven");
	Eleven.MinRangeCm = 0.0f;
	Eleven.MaxRangeCm = TheElevenRangeCm;
	Eleven.CooldownSeconds = TheElevenCooldownSeconds;
	Eleven.WindUpSeconds = TheElevenWindUpSeconds;
	Eleven.DamagePercent = TheElevenDamagePercent;
	Eleven.Shape = ECataclysmSkillShape::Projectile;
	// FLAT, SO ITS BRAIN MARKS THE LANE: from its feet to where it aimed, 1 m either side, for the whole wind-up. The
	// shot flies exactly that far (`ACataclysmProjectile::Fire` stops a flat shot at its aim) and, piercing, that wide.
	Eleven.bArcsOntoItsTarget = false;
	Eleven.MarkerRadiusCm = TheElevenRadiusCm;

	FCataclysmEnemyAbility Spread;
	Spread.Name = TEXT("Spread Shot");
	Spread.MinRangeCm = 0.0f;
	Spread.MaxRangeCm = SpreadShotRangeCm;
	Spread.CooldownSeconds = 0.0f;
	Spread.WindUpSeconds = SpreadShotWindUpSeconds;
	Spread.DamagePercent = SpreadShotDamagePercent;
	Spread.Shape = ECataclysmSkillShape::Projectile;
	Spread.bArcsOntoItsTarget = false;
	Spread.MarkerRadiusCm = SpreadShotRadiusCm;
	// A QUICK CAST: no lane on the ground; the pellets in flight are the warning.
	Spread.bDrawsNoMarker = true;
	Spread.bIsBasicAttack = true;
	return {Eleven, Spread};
}

void ACataclysmGunnerCharacter::UseEnemyAbility(int32 Index, AActor* /*Target*/, const FVector& AimedAt)
{
	if (!GetWorld())
	{
		return;
	}
	// FROM THE MIDDLE OF THE CREATURE, as the Archer's arrow: no muzzle bone was measured. Aimed where the target stood
	// when the wind-up began, so a player who moved after it began can step out of the line.
	const FVector From = GetActorLocation();
	if (Index == TheElevenAbility)
	{
		LastLongShotFired = ACataclysmProjectile::Fire(
			this, From, AimedAt, TheElevenRadiusCm, TheElevenSpeedCmPerSecond, TheElevenPierce, /*bInReturns=*/false,
			TheElevenDamagePercent, UCataclysmSkillShapes::TagsFromCell(TheElevenTags), /*bInBurns=*/false);
		return;
	}
	if (Index != SpreadShotAbility)
	{
		return;
	}
	// THE MIDDLE PELLET DOWN THE AIM, AND ONE EITHER SIDE OF IT, turned about the vertical so each stays as level as the
	// aim is.
	const FGameplayTagContainer PelletTags = UCataclysmSkillShapes::TagsFromCell(SpreadShotTags);
	FVector Aim = AimedAt - From;
	if (Aim.IsNearlyZero())
	{
		Aim = GetActorForwardVector() * SpreadShotRangeCm;
	}
	LastPelletsFired.Reset();
	const float Middle = 0.5f * static_cast<float>(SpreadShotPellets - 1);
	for (int32 Pellet = 0; Pellet < SpreadShotPellets; ++Pellet)
	{
		const float Degrees = (static_cast<float>(Pellet) - Middle) * SpreadShotDegreesBetweenPellets;
		const FVector To = From + Aim.RotateAngleAxis(Degrees, FVector::UpVector);
		LastPelletsFired.Add(ACataclysmProjectile::Fire(
			this, From, To, SpreadShotRadiusCm, SpreadShotSpeedCmPerSecond, /*InPierce=*/0, /*bInReturns=*/false,
			SpreadShotDamagePercent, PelletTags, /*bInBurns=*/false, /*InBodyMesh=*/nullptr, /*InFlightSeconds=*/0.0f,
			/*InCritChancePercent=*/-1.0f, /*InSkillHealthCostPercent=*/-1.0f, /*InFiringSkill=*/nullptr,
			/*bInQuickCast=*/true));
	}
}
