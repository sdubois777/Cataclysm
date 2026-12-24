// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmDiverCharacter.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmEnemyController.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"
#include "UObject/SoftObjectPath.h"

// SERATH IN HER FUTURE SKIN, a guess at the owner's "mostly grey" (see the header). The skin is a mesh of Serath's own
// skeleton (`Serath_Skeleton`, read from the asset 2026-12-10), so every Serath clip plays on it.
const TCHAR* ACataclysmDiverCharacter::BodyMeshPathInUse =
	TEXT("/Game/ParagonSerath/Characters/Heroes/Serath/Skins/Tier1/Serath_Future/Meshes/Serath_Future.Serath_Future");

const TCHAR* ACataclysmDiverCharacter::AnimationFolderPath =
	TEXT("/Game/ParagonSerath/Characters/Heroes/Serath/Animations");

// AN AREA THAT LANDS ON THE PLAYER FROM ABOVE: melee, the Wide Swing's tags.
const TCHAR* ACataclysmDiverCharacter::DiveTags = TEXT("Type.AOE.PointBlank, Type.Strike, Type.Melee");
// A WING BEAT ROUND IT: area damage round its own body, as the Brute's stomp.
const TCHAR* ACataclysmDiverCharacter::WingFlapTags = TEXT("Type.AOE.PointBlank, Type.Strike, Type.Melee");

ACataclysmDiverCharacter::ACataclysmDiverCharacter()
{
	ArchetypeRow = TEXT("Diver");

	CreatureLabel = TEXT("Diver");
	BodyMeshPath = BodyMeshPathInUse;
	AnimationFolder = AnimationFolderPath;
	// 10.000 s; `Jog_Fwd` is 2.000 s. Lengths read from each clip's SequenceLength, 2026-12-10.
	IdleClipName = TEXT("Idle");
	JogClipName = TEXT("Jog_Fwd");
	// 1.400 s each, inside the 1.1 s interval only at 1.27 times their authored speed, under the 2.5 ceiling.
	SwingClipNames = {TEXT("Primary_Attack_A_Fast"), TEXT("Primary_Attack_B_Fast")};
	SwingStrikeSeconds = {BladeCutAStrikeSeconds, BladeCutBStrikeSeconds};
	// 1.567 s, its one death.
	DeathClipNames = {TEXT("Death_Fwd")};
	// IN THE ORDER OF `EnemyAbilities`: `RMB_Rise` (1.000 s) for the dive's wind-up, `E_Ability_Wing_Flap` (1.933 s).
	AbilityClipNames = {TEXT("RMB_Rise"), TEXT("E_Ability_Wing_Flap")};
	AbilityReleaseSeconds = {DiveReleaseSeconds, WingFlapReleaseSeconds};
	// NOT THE DIVE, which carries it.
	AbilitiesItStandsFor = {WingFlapAbility};
	CapsuleHalfHeightCm = DiverCapsuleHalfHeight;
	// FOUR SIDES, FOUR CLIPS, 1.067 to 1.467 s and additive.
	SetHitReactionClipsIn(AnimationFolderPath, TEXT("HitReact_Front"), TEXT("HitReact_Back"), TEXT("HitReact_Left"),
						  TEXT("HitReact_Right"));

	MeleeReachCm = DesignedMeleeReachCm;
	AttackIntervalSeconds = DesignedAttackIntervalSeconds;
	ResistancePercent = DesignedResistancePercent;
	CritChancePercent = DesignedCritChancePercent;
	CritMultiplierPercent = DesignedCritMultiplierPercent;
	EvasionPercent = DesignedEvasionPercent;
	EnergyShieldFraction = DesignedEnergyShieldFraction;
	NoticeRadiusCm = DiverNoticeRadiusCm;

	GetCapsuleComponent()->InitCapsuleSize(DiverCapsuleRadius, DiverCapsuleHalfHeight);
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);
}

float ACataclysmDiverCharacter::DesignedSecondsBetweenAttacks() const
{
	return DesignedAttackIntervalSeconds;
}

void ACataclysmDiverCharacter::AttackTarget(AActor* Target)
{
	// THE BLADE CUT: one target at a blade's reach, the base class's blow when the cut connects.
	PlaySwingAt(Target);
}

TArray<FCataclysmEnemyAbility> ACataclysmDiverCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility Dive;
	Dive.Name = TEXT("Dive");
	// FROM THE GROUND IT COULD NOT WALK DURING THE WIND-UP TO THE END OF ITS RANGE.
	Dive.MinRangeCm = DiveMinimumRangeCm;
	Dive.MaxRangeCm = DiveRangeCm;
	Dive.CooldownSeconds = DiveCooldownSeconds;
	Dive.WindUpSeconds = DiveWindUpSeconds;
	Dive.DamagePercent = DiveDamagePercent;
	Dive.Shape = ECataclysmSkillShape::Movement;
	Dive.bArcsOntoItsTarget = false;
	Dive.MarkerRadiusCm = DiveRadiusCm;
	// ITS BRAIN WOULD MARK A CHARGE'S LANE; THE DIVE MARKS ITS LANDING ITSELF, in `BeginEnemyAbilityWindUp`.
	Dive.bDrawsNoMarker = true;

	FCataclysmEnemyAbility Flap;
	Flap.Name = TEXT("Wing Flap");
	Flap.MinRangeCm = 0.0f;
	// WHEN THE PLAYER IS WITHIN THE BEAT: its answer to being reached.
	Flap.MaxRangeCm = WingFlapRadiusCm;
	Flap.CooldownSeconds = WingFlapCooldownSeconds;
	Flap.WindUpSeconds = WingFlapWindUpSeconds;
	Flap.DamagePercent = WingFlapDamagePercent;
	Flap.Shape = ECataclysmSkillShape::Strike;
	Flap.bArcsOntoItsTarget = false;
	// A CIRCLE ROUND ITS FEET, which its brain draws for a Strike with no cone.
	Flap.MarkerRadiusCm = WingFlapRadiusCm;
	return {Dive, Flap};
}

FVector ACataclysmDiverCharacter::DiveLandingFor(const FVector& From, const FVector& TargetFeet)
{
	FVector Across = TargetFeet - From;
	Across.Z = 0.0f;
	const float Distance = Across.Size();
	if (Distance <= DiveRangeCm || Distance <= UE_KINDA_SMALL_NUMBER)
	{
		return TargetFeet;
	}
	// BEYOND ITS RANGE: AS FAR AS IT REACHES, on the line to the target, at the target's floor height.
	const FVector Reached = From + Across / Distance * DiveRangeCm;
	return FVector(Reached.X, Reached.Y, TargetFeet.Z);
}

void ACataclysmDiverCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	// THE CLIP FIRST, lined up by the base class so `RMB_Rise` ends as the wind-up does.
	Super::BeginEnemyAbilityWindUp(Index, Target);
	if (Index != DiveAbility)
	{
		return;
	}
	// WHERE THE TARGET STANDS NOW, on the floor: the circle is drawn there, it lands there and it strikes round there.
	const FVector Feet = FeetOf(this);
	// ON GROUND: a point on the way to a target out of its range may lie over a town's depth, and then the circle is drawn
	// at the nearest ground to it.
	DiveLandsAt = UCataclysmMovement::NearestGround(GetWorld(), DiveLandingFor(Feet, Target ? FeetOf(Target) : Feet),
													UCataclysmTargeting::BodyRadiusOf(this));
	bDiveLandingIsFixed = true;
	// ITS LIFESPAN A BACKSTOP THAT OUTLASTS THE LANDING by a thinking interval, as its brain's own markers' do; the
	// landing takes it away (`LandTheDive`), and so does a wind-up given up (`DropAbandonedOwnMarkers`).
	MarkUntilTheStrike(DiveAbility, ACataclysmTelegraphMarker::ShowCircle(
										this, DiveLandsAt, DiveRadiusCm,
										DiveWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
	// AND IT IS IN THE AIR UNTIL IT LANDS, WHERE NOTHING CAN HIT IT. Ruled 2026-12-06: "No, only after it lands". A blow
	// against it is refused (`UCataclysmSkillEffects::ApplyHit`) for the length of the wind-up, which is the time it is
	// in the air.
	UCataclysmSkillEffects::ApplyUntargetable(this, this, DiveWindUpSeconds);
}

void ACataclysmDiverCharacter::UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt)
{
	if (!GetWorld())
	{
		return;
	}
	if (Index == DiveAbility)
	{
		// NO WIND-UP BEFORE IT MEANS NO LANDING FIXED: an echo of a dead Diver (Echoes of the Past) makes this one attack
		// with none. It lands at its target's feet, where the circle would be, as an echo of a Rift Duelist cuts there.
		// Until 2026-12-22 it landed at the middle of the map.
		if (!bDiveLandingIsFixed)
		{
			DiveLandsAt = UCataclysmMovement::NearestGround(
				GetWorld(), DiveLandingFor(FeetOf(this), Target ? FeetOf(Target) : AimedAt),
				UCataclysmTargeting::BodyRadiusOf(this));
		}
		bDiveLandingIsFixed = false;
		LandTheDive();
	}
	else if (Index == WingFlapAbility)
	{
		FlapTheWings();
	}
}

void ACataclysmDiverCharacter::LandTheDive()
{
	UWorld* World = GetWorld();
	DismissOwnMarkers();

	// IT ARRIVES AT ONCE, over whatever lay between, as a creature that flew there. Standing on the circle's centre at
	// its own height. NOT WHEN IT WOULD LAND FARTHER FROM A HOLDER OF NOWHERE TO RUN (issue #1515): a dive is the
	// creature moving itself, and a held creature may not move itself away; it still strikes the circle it marked.
	const FVector Was = GetActorLocation();
	const FVector Standing = DiveLandsAt + FVector(0.0f, 0.0f, DiverCapsuleHalfHeight);
	if (MayMoveItselfTo(Standing))
	{
		// THE ENGINE'S TELEPORT, WHICH LOOKS FOR ROOM: the circle's centre is where the player stood, so it may be
		// standing there still, and the Diver is put beside them rather than inside them.
		if (TeleportTo(Standing, GetActorRotation(), /*bIsATest=*/false, /*bNoCheck=*/false))
		{
			// AN INSTANT RELOCATION, not ground walked. Issue #2388.
			UCataclysmMovement::NoteRelocatedInstantly(this, Was);
		}
	}

	// THE CIRCLE IT MARKED IS THE CIRCLE IT STRIKES, wherever it came down: the marker is the promise.
	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(DiveTags);
	LastDiveCaught = 0;
	for (AActor* Caught : UCataclysmTargeting::FindEnemiesInSphere(World, this, DiveLandsAt, DiveRadiusCm))
	{
		UCataclysmSkillEffects::ApplyHit(this, Caught, DiveDamagePercent, HitTags);
		++LastDiveCaught;
	}

	// LANDING, AT ITS AUTHORED SPEED.
	if (!DiveLandingAnimation && AnimationFolder)
	{
		DiveLandingAnimation =
			Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(AnimationFolder, TEXT("RMB_Land"))).TryLoad());
	}
	if (DiveLandingAnimation)
	{
		PlayOneShot(DiveLandingAnimation.Get());
	}
}

void ACataclysmDiverCharacter::FlapTheWings()
{
	UWorld* World = GetWorld();
	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(WingFlapTags);
	LastWingFlapCaught = 0;
	LastWingFlapShoved = 0;
	for (AActor* Caught : UCataclysmTargeting::FindEnemiesInSphere(World, this, GetActorLocation(), WingFlapRadiusCm))
	{
		UCataclysmSkillEffects::ApplyHit(this, Caught, WingFlapDamagePercent, HitTags);
		++LastWingFlapCaught;
		// OUTWARD FROM THE DIVER, as the Brute's stomp shoves. A target immune to being knocked back is refused here,
		// by the one function every shove in the game goes through, and is hit and not moved.
		if (UCataclysmSkillEffects::ApplyKnockback(this, Caught, WingFlapKnockbackCm))
		{
			++LastWingFlapShoved;
		}
	}
}
