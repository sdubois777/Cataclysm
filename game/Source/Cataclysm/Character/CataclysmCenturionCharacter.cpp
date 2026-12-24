// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmCenturionCharacter.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmShotModels.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Character/CataclysmEnemyController.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"

// KWANG IN THE MANBUN ZOMBIE SKIN, whose mesh is `KwangFrostwalker`, a guess at the owner's "all grey" (see the header).
// The skin is a mesh of Kwang's own skeleton (`Kwang_Skeleton`, read from the asset 2026-12-10), so every Kwang clip
// plays on it.
const TCHAR* ACataclysmCenturionCharacter::BodyMeshPathInUse =
	TEXT("/Game/ParagonKwang/Characters/Heroes/Kwang/Skins/Tier2/Kwang_Manbun_Zombie/Meshes/KwangFrostwalker."
		 "KwangFrostwalker");

// THE PROPOSAL'S NAME FOR THE BOSS FLOOR'S LEADER, `docs/Proposal_War_Creatures.md`; ruling Q7 of slice S2, 2026-12-12.
const TCHAR* ACataclysmCenturionCharacter::ChampionName = TEXT("Champion");

const TCHAR* ACataclysmCenturionCharacter::AnimationFolderPath =
	TEXT("/Game/ParagonKwang/Characters/Heroes/Kwang/Animations");

// A THROWN WEAPON THAT LANDS ON AN AREA: the Corrupted Sentinel's mortar's shape, a projectile hitting round where it
// comes down.
const TCHAR* ACataclysmCenturionCharacter::ThrowTags = TEXT("Type.Projectile, Type.AOE, Type.Ranged");
// A STRIKE ROUND THE POINT IT ARRIVES AT: the Wide Swing's tags.
const TCHAR* ACataclysmCenturionCharacter::ReturnTags = TEXT("Type.AOE.PointBlank, Type.Strike, Type.Melee");

ACataclysmCenturionCharacter::ACataclysmCenturionCharacter()
{
	ArchetypeRow = TEXT("Centurion");

	CreatureLabel = TEXT("Centurion");
	BodyMeshPath = BodyMeshPathInUse;
	AnimationFolder = AnimationFolderPath;
	// 8.667 s; `Jog_Fwd` is 1.767 s. Lengths read from each clip's SequenceLength, 2026-12-10.
	IdleClipName = TEXT("Idle");
	// AS IT CALLS ITS SQUAD'S ORDER (slice S4a): Kwang's `Cast`, the clip `docs/Proposal_War_Creatures.md` names for
	// the Champion's orders, so the order is seen as well as logged.
	OrderClipName = TEXT("Cast");
	JogClipName = TEXT("Jog_Fwd");
	// 1.200, 1.267, 1.267 and 1.467 s, each inside the 1.6 s interval, so each plays at its authored speed.
	SwingClipNames = {TEXT("PrimaryAttack_A_Slow"), TEXT("PrimaryAttack_B_Slow"), TEXT("PrimaryAttack_C_Slow"),
					  TEXT("PrimaryAttack_D_Slow")};
	SwingStrikeSeconds = {GreatswordAStrikeSeconds, GreatswordBStrikeSeconds, GreatswordCStrikeSeconds,
						  GreatswordDStrikeSeconds};
	// 2.167 s, its one death.
	DeathClipNames = {TEXT("Death_Bwd")};
	// IN THE ORDER OF `EnemyAbilities`: `Ability_Q_Catch` (1.167 s) and `Ability_Q_Throw` (2.500 s).
	AbilityClipNames = {TEXT("Ability_Q_Catch"), TEXT("Ability_Q_Throw")};
	AbilityReleaseSeconds = {ReturnReleaseSeconds, ThrowReleaseSeconds};
	AbilitiesItStandsFor = {ReturnAbility, ThrowAbility};
	CapsuleHalfHeightCm = CenturionCapsuleHalfHeight;
	// FOUR SIDES, FOUR CLIPS, 0.800 s each and additive. Kwang's are spelled `Hitreact`, with a small r.
	SetHitReactionClipsIn(AnimationFolderPath, TEXT("Hitreact_Fwd"), TEXT("Hitreact_Bwd"), TEXT("Hitreact_Left"),
						  TEXT("Hitreact_Right"));

	MeleeReachCm = DesignedMeleeReachCm;
	AttackIntervalSeconds = DesignedAttackIntervalSeconds;
	ResistancePercent = DesignedResistancePercent;
	CritChancePercent = DesignedCritChancePercent;
	CritMultiplierPercent = DesignedCritMultiplierPercent;
	EvasionPercent = DesignedEvasionPercent;
	EnergyShieldFraction = DesignedEnergyShieldFraction;
	NoticeRadiusCm = CenturionNoticeRadiusCm;

	GetCapsuleComponent()->InitCapsuleSize(CenturionCapsuleRadius, CenturionCapsuleHalfHeight);
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);
}

float ACataclysmCenturionCharacter::DesignedSecondsBetweenAttacks() const
{
	return DesignedAttackIntervalSeconds;
}

void ACataclysmCenturionCharacter::AttackTarget(AActor* Target)
{
	// THE GREATSWORD: one target at contact, the base class's blow when the swing connects.
	PlaySwingAt(Target);
}

float ACataclysmCenturionCharacter::Now() const
{
	const UWorld* World = GetWorld();
	return World ? static_cast<float>(World->GetTimeSeconds()) : 0.0f;
}

bool ACataclysmCenturionCharacter::IsSwordOut() const
{
	return SwordGoneAtSeconds > 0.0f && Now() < SwordGoneAtSeconds;
}

bool ACataclysmCenturionCharacter::IsSwordInTheGround() const
{
	return IsSwordOut() && Now() >= SwordLandsAtSeconds;
}

TArray<FCataclysmEnemyAbility> ACataclysmCenturionCharacter::EnemyAbilities() const
{
	// AN ABILITY IT CANNOT USE NOW IS GIVEN A REACH NOTHING IS INSIDE, so its brain passes it over
	// (`ACataclysmEnemyController::ChooseAbility` skips an ability whose range the target is not within) and both keep
	// their places in the list, which their clips and cooldowns are indexed by.
	constexpr float NobodyIsThisClose = -1.0f;

	FCataclysmEnemyAbility Return;
	Return.Name = TEXT("Return to the Sword");
	Return.MinRangeCm = 0.0f;
	Return.MaxRangeCm = IsSwordInTheGround() ? ReturnRangeCm : NobodyIsThisClose;
	Return.CooldownSeconds = ReturnCooldownSeconds;
	Return.WindUpSeconds = ReturnWindUpSeconds;
	Return.DamagePercent = ReturnDamagePercent;
	Return.Shape = ECataclysmSkillShape::Movement;
	Return.bArcsOntoItsTarget = false;
	Return.MarkerRadiusCm = ReturnRadiusCm;
	// ITS BRAIN WOULD MARK A CHARGE'S LANE; THE RETURN MARKS THE SWORD ITSELF, in `BeginEnemyAbilityWindUp`.
	Return.bDrawsNoMarker = true;

	FCataclysmEnemyAbility Throw;
	Throw.Name = TEXT("Sword Throw");
	Throw.MinRangeCm = ThrowMinimumRangeCm;
	Throw.MaxRangeCm = IsSwordOut() ? NobodyIsThisClose : ThrowRangeCm;
	Throw.CooldownSeconds = ThrowCooldownSeconds;
	Throw.WindUpSeconds = ThrowWindUpSeconds;
	Throw.DamagePercent = ThrowDamagePercent;
	Throw.Shape = ECataclysmSkillShape::Projectile;
	// LOBBED, SO ITS BRAIN MARKS WHERE IT COMES DOWN and keeps the circle until it lands (issue #3217).
	Throw.bArcsOntoItsTarget = true;
	Throw.MarkerRadiusCm = ThrowRadiusCm;
	return {Return, Throw};
}

void ACataclysmCenturionCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	Super::BeginEnemyAbilityWindUp(Index, Target);
	if (Index != ReturnAbility)
	{
		return;
	}
	// A RETURN THAT HAS BEGUN HOLDS THE SWORD IN THE GROUND UNTIL IT LANDS, so the circle drawn below keeps its meaning.
	// Its brain chooses the return only while the sword is in the ground (`EnemyAbilities`), and does not ask again when
	// the wind-up lands: committed means committed (`ACataclysmEnemyController::ContinueWindUp`). Without this, a return
	// chosen in the sword's last 0.97 s appeared at a sword already gone. Held as long as the circle's own backstop, the
	// wind-up and a thinking interval, because a wind-up lands on the first frame it is due and not before. Ruled by the
	// coordinating session, 2026-12-11.
	SwordGoneAtSeconds = FMath::Max(SwordGoneAtSeconds,
									Now() + ReturnWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds);
	// THE CIRCLE ROUND THE SWORD, where it will arrive and what it will strike. Its lifespan a backstop that outlasts
	// the arrival by a thinking interval; the arrival takes it away, and so does a wind-up given up.
	MarkUntilTheStrike(ReturnAbility, ACataclysmTelegraphMarker::ShowCircle(
										  this, SwordAt, ReturnRadiusCm,
										  ReturnWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
}

void ACataclysmCenturionCharacter::UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt)
{
	if (!GetWorld())
	{
		return;
	}
	if (Index == ThrowAbility)
	{
		ThrowTheSword(AimedAt);
	}
	else if (Index == ReturnAbility)
	{
		// NO SWORD THROWN MEANS NO PLACE TO RETURN TO: an echo of a dead Centurion (Echoes of the Past) whose last attack
		// was the return makes it without ever having thrown. It arrives at its target's feet, as an echo of a Rift
		// Duelist cuts there. Until 2026-12-22 it arrived at the middle of the map.
		if (SwordGoneAtSeconds <= 0.0f)
		{
			SwordAt = Target ? FeetOf(Target) : AimedAt;
		}
		ReturnToTheSword();
	}
}

float ACataclysmCenturionCharacter::LobASwordOnto(const FVector& AimedAt)
{
	// ONTO THE CIRCLE ITS BRAIN MARKED, which is `AimedAt`, on the floor where the player stood: the Corrupted Sentinel's
	// mortar, a projectile with a flight time rather than a speed.
	const FVector From = GetActorLocation();
	const float FlightSeconds =
		ACataclysmProjectile::LobFlightSecondsFor(ThrowApexFraction, static_cast<float>(FVector::Dist2D(From, AimedAt)));
	LastSwordThrown = ACataclysmProjectile::Fire(
		this, From, AimedAt, ThrowRadiusCm, /*InSpeed=*/0.0f, /*InPierce=*/0, /*bInReturns=*/false, ThrowDamagePercent,
		UCataclysmSkillShapes::TagsFromCell(ThrowTags), /*bInBurns=*/false, /*InBodyMesh=*/nullptr, FlightSeconds);
	// DRAWN AS A SWORD, point first along its flight (falling projectiles, part 3 of 3).
	FCataclysmShotModels::Draw(LastSwordThrown.Get(), FCataclysmShotModels::CenturionSword());
	return FlightSeconds;
}

void ACataclysmCenturionCharacter::ThrowTheSword(const FVector& AimedAt)
{
	const float FlightSeconds = LobASwordOnto(AimedAt);

	// AND THE SWORD STAYS WHERE IT COMES DOWN, from the moment it lands until it is returned to or its time runs out.
	SwordAt = AimedAt;
	SwordLandsAtSeconds = Now() + FlightSeconds;
	SwordGoneAtSeconds = SwordLandsAtSeconds + SwordStaysSeconds;
}

void ACataclysmCenturionCharacter::ReturnToTheSword()
{
	UWorld* World = GetWorld();
	DismissOwnMarkers();

	// IT APPEARS AT THE SWORD, at its own height above the floor there. NOT WHEN IT WOULD LAND FARTHER FROM A HOLDER OF
	// NOWHERE TO RUN (issue #1515): appearing is the creature moving itself. It still strikes the circle it marked.
	const FVector Was = GetActorLocation();
	const FVector Standing = SwordAt + FVector(0.0f, 0.0f, CenturionCapsuleHalfHeight);
	if (MayMoveItselfTo(Standing))
	{
		// THE ENGINE'S TELEPORT, WHICH LOOKS FOR ROOM, so it is put beside a player standing on the sword rather than
		// inside them.
		if (TeleportTo(Standing, GetActorRotation(), /*bIsATest=*/false, /*bNoCheck=*/false))
		{
			// AN INSTANT RELOCATION, not ground walked. Issue #2388.
			UCataclysmMovement::NoteRelocatedInstantly(this, Was);
		}
	}

	// THE CIRCLE IT MARKED IS THE CIRCLE IT STRIKES, wherever it arrived: the marker is the promise. Struck even when the
	// sword's time ran out during the wind-up, because the circle was already drawn.
	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(ReturnTags);
	LastReturnCaught = 0;
	for (AActor* Caught : UCataclysmTargeting::FindEnemiesInSphere(World, this, SwordAt, ReturnRadiusCm))
	{
		UCataclysmSkillEffects::ApplyHit(this, Caught, ReturnDamagePercent, HitTags);
		++LastReturnCaught;
	}

	// AND IT HAS ITS SWORD BACK.
	SwordLandsAtSeconds = 0.0f;
	SwordGoneAtSeconds = 0.0f;
}
