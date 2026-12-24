// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmCorruptedSentinelCharacter.h"
#include "Cataclysm.h"
#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyController.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"
#include "TimerManager.h"
#include "UObject/SoftObjectPath.h"

// WHAT THE TWO SHOTS ARE, as gameplay tags. Issue #666. See the header.
const TCHAR* ACataclysmCorruptedSentinelCharacter::SiegeBoltTags =
	TEXT("Type.Projectile, Type.Ranged");
const TCHAR* ACataclysmCorruptedSentinelCharacter::BrimstoneMortarTags =
	TEXT("Type.Projectile, Type.Ranged");

const TCHAR* ACataclysmCorruptedSentinelCharacter::BodyMeshPath = TEXT("/Game/Models/Sentinel/SK_Sentinel.SK_Sentinel");
const TCHAR* ACataclysmCorruptedSentinelCharacter::AnimationFolder = TEXT("/Game/Models/Sentinel/Clips");

const TCHAR* ACataclysmCorruptedSentinelCharacter::WaitName = TEXT("Sentinel_Wait");
const TCHAR* ACataclysmCorruptedSentinelCharacter::WalkName = TEXT("Sentinel_Walk");
const TCHAR* ACataclysmCorruptedSentinelCharacter::AfraidName = TEXT("Sentinel_Afraid");
const TCHAR* ACataclysmCorruptedSentinelCharacter::BoltName = TEXT("Sentinel_Bolt");
const TCHAR* ACataclysmCorruptedSentinelCharacter::MortarName = TEXT("Sentinel_Mortar");

const TCHAR* ACataclysmCorruptedSentinelCharacter::DeathAnimationNames[DeathAnimationCount] = {
	TEXT("Sentinel_Death_Slumps"),
	TEXT("Sentinel_Death_Backfires"),
	TEXT("Sentinel_Death_Topples"),
};

namespace
{
	/** What it shows struck and held; the first four in the order `SetHitReactionClipsIn` takes them. */
	const TCHAR* const SentinelHeldAndStruckNames[] = {
		TEXT("Sentinel_Struck_Front"), TEXT("Sentinel_Struck_Back"), TEXT("Sentinel_Struck_Left"),
		TEXT("Sentinel_Struck_Right"), TEXT("Sentinel_Stun"),		TEXT("Sentinel_Stunned"),
		TEXT("Sentinel_Fall"),		   TEXT("Sentinel_Down"),		TEXT("Sentinel_GetUp"),
	};
}

const FName ACataclysmCorruptedSentinelCharacter::MuzzleBone(TEXT("Muzzle"));
const FName ACataclysmCorruptedSentinelCharacter::WarningNumber(TEXT("Warning"));
const FName ACataclysmCorruptedSentinelCharacter::WarningLeftNumber(TEXT("WarningLeft"));

TArray<FString> ACataclysmCorruptedSentinelCharacter::Files()
{
	TArray<FString> All = {BodyMeshPath};
	const auto Add = [&All](const TCHAR* Name) { All.Add(ClipPathIn(AnimationFolder, Name)); };
	for (const TCHAR* const Name : {WaitName, WalkName, AfraidName, BoltName, MortarName})
	{
		Add(Name);
	}
	for (const TCHAR* const Name : SentinelHeldAndStruckNames)
	{
		Add(Name);
	}
	for (const TCHAR* const Name : DeathAnimationNames)
	{
		Add(Name);
	}
	return All;
}

/**
 * Seconds between shots, for tuning one while playing.
 */
static TAutoConsoleVariable<float> CVarSentinelAttackInterval(
	TEXT("Cataclysm.Sentinel.AttackInterval"),
	0.0f,
	TEXT("Seconds between the Corrupted Sentinel's shots. 0 uses its designed "
		 "1.0. Below that the movement of one bolt is still playing when the next "
		 "begins, and is cut short by it."),
	ECVF_Default);

/**
 * Seconds before the mortar may be used again.
 */
static TAutoConsoleVariable<float> CVarSentinelMortarCooldown(
	TEXT("Cataclysm.Sentinel.MortarCooldown"),
	0.0f,
	TEXT("Seconds between the Corrupted Sentinel's mortar shells. 0 uses its "
		 "designed 8.0. Below about 2.6 the shell's own 1.26 second telegraph "
		 "stops fitting inside half its cycle, which is the rule that keeps a "
		 "marker walkable."),
	ECVF_Default);

ACataclysmCorruptedSentinelCharacter::ACataclysmCorruptedSentinelCharacter()
{
	// UpdateLoopingAnimation RUNS FROM Tick and is what returns the mesh to its
	// stand or its walk after a shot, and ShowTheWarning lights its mortar's warning.
	PrimaryActorTick.bCanEverTick = true;

	// UNDERSCORED, BECAUSE THAT IS WHAT THE TABLE'S ROW IS CALLED.
	// `game/Data/EnemyArchetypes.csv` names this row `Corrupted_Sentinel`, and
	// the four creatures built before this one are all single words so none of
	// them met it. A row name that does not match makes the panel that describes
	// the creature under the cursor fall back to
	// `UCataclysmCreaturePanel::UnnamedCreature`.
	ArchetypeRow = TEXT("Corrupted_Sentinel");

	// ITS FOUR HIT REACTIONS, front, back, left and right. Issue #745.
	SetHitReactionClipsIn(AnimationFolder,
		TEXT("Sentinel_Struck_Front"), TEXT("Sentinel_Struck_Back"), TEXT("Sentinel_Struck_Left"),
		TEXT("Sentinel_Struck_Right"));

	// ITS "MELEE REACH" IS ITS SHOT'S RANGE, AND THAT IS NOT A MISUSE.
	// `ACataclysmEnemyController::Think` treats the reach as the distance at
	// which the creature stops walking and starts attacking, and for a creature
	// that shoots 14 metres that distance is 14 metres.
	// `ATTACK_REACH['Corrupted Sentinel']` in the model is 14.0 for the same
	// reason: it is the basic attack's own range.
	MeleeReachCm = SiegeBoltRangeCm;
	AttackIntervalSeconds = DesignedAttackIntervalSeconds;
	ResistancePercent = DesignedResistancePercent;
	CritChancePercent = DesignedCritChancePercent;
	CritMultiplierPercent = DesignedCritMultiplierPercent;
	EvasionPercent = DesignedEvasionPercent;
	EnergyShieldFraction = DesignedEnergyShieldFraction;
	NoticeRadiusCm = SentinelNoticeRadiusCm;
	NeedsRoomBehindCm = SentinelNeedsRoomBehindCm;

	GetCapsuleComponent()->InitCapsuleSize(SentinelCapsuleRadius,
										   SentinelCapsuleHalfHeight);

	// STATED, BECAUSE AN ENEMY THAT STATES NONE MOVES AT UNREAL'S DEFAULT 600 CM/S. It walks toward a player it has noticed and
	// stands to fire. A SENTINEL THE PLAYER HAS TAKEN IS GIVEN ITS COMMANDER'S PACE, by `RefreshWalkSpeed`, and this figure is what
	// it goes back to. Issue #2793.
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate =
		FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);
}

void ACataclysmCorruptedSentinelCharacter::BeginPlay()
{
	Super::BeginPlay();
	ResolveBody(/*bIncludeAnimation=*/true);
	// KEPT, so that the next Sentinel finds them.
	FCataclysmReadyAssets::LoadAhead(Files(), /*bWait=*/false);
	UpdateLoopingAnimation();
}

void ACataclysmCorruptedSentinelCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateLoopingAnimation();
	ShowTheWarning();
}

float ACataclysmCorruptedSentinelCharacter::AttackIntervalSecondsInUse()
{
	const float Override = CVarSentinelAttackInterval.GetValueOnAnyThread();
	return Override > 0.0f ? Override : DesignedAttackIntervalSeconds;
}

float ACataclysmCorruptedSentinelCharacter::BrimstoneMortarCooldownSecondsInUse()
{
	const float Override = CVarSentinelMortarCooldown.GetValueOnAnyThread();
	return Override > 0.0f ? Override : BrimstoneMortarCooldownSeconds;
}

float ACataclysmCorruptedSentinelCharacter::DesignedSecondsBetweenAttacks() const
{
	return AttackIntervalSecondsInUse();
}

bool ACataclysmCorruptedSentinelCharacter::HasAClearShotAt(const AActor* Target) const
{
	const UWorld* World = GetWorld();
	if (!World || !IsValid(Target))
	{
		return false;
	}
	// MIDDLE TO MIDDLE, ON THE VISIBILITY CHANNEL, BOTH BODIES LEFT OUT: what blocks a bolt blocks the shot. The owner's
	// "Walk everywhere", 2026-11-27.
	FCollisionQueryParams Query(SCENE_QUERY_STAT(CataclysmSentinelClearShot), /*bInTraceComplex=*/false, this);
	Query.AddIgnoredActor(Target);
	FHitResult Blocked;
	return !World->LineTraceSingleByChannel(Blocked, GetActorLocation(), Target->GetActorLocation(), ECC_Visibility,
											Query);
}

void ACataclysmCorruptedSentinelCharacter::AttackTarget(AActor* /*Target*/)
{
	// NOTHING, AND THAT IS THE WHOLE POINT OF THIS OVERRIDE.
	//
	// The base class's AttackTarget applies direct damage at `MeleeReachCm`, and
	// this creature's reach is its SHOT's range of 14 metres. Left to the base
	// it would deal a free melee hit at fourteen metres every second on top
	// of the bolt it is already firing.
	//
	// ITS BASIC ATTACK IS Siege Bolt, which is an entry in EnemyAbilities
	// because it is telegraphed. See the class comment for why that works
	// without new machinery, and why nothing here ever reaches this function
	// while a target is inside 14 metres: an ability off cooldown is chosen
	// before the reach test runs.
}

TArray<FCataclysmEnemyAbility>
ACataclysmCorruptedSentinelCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility Mortar;
	Mortar.Name = TEXT("Brimstone Mortar");
	// THE MARKED CIRCLE PLUS THE BODY AS IT STANDS, so the circle never covers
	// the creature's own feet at any rung. Issue #475 is the rule and #2716,
	// ruled 2026-11-03, the body: a rarer Sentinel is scaled bigger by
	// `SetRarityStep`, and `BodyGrowthCm` is how much, nought for a Common one,
	// whose minimum is exactly `BrimstoneMortarMinimumRangeCm`; the header's
	// static_assert holds that constant to the same designed sum.
	Mortar.MinRangeCm = BrimstoneMortarRadiusCm + SentinelCapsuleRadius + BodyGrowthCm();
	Mortar.MaxRangeCm = BrimstoneMortarRangeCm;
	Mortar.CooldownSeconds = BrimstoneMortarCooldownSecondsInUse();
	Mortar.WindUpSeconds = BrimstoneMortarWindUpSeconds;

	// A CIRCLE WHERE IT LANDS, NOT A LANE ALONG THE WAY, because it is lobbed.
	// The shell rises over everything between the creature and its target and
	// endangers only the ground it comes down on. Issue #459 is where the Brute
	// learned that; this is the same shape.
	Mortar.DamagePercent = BrimstoneMortarDamagePercent;
	Mortar.Shape = ECataclysmSkillShape::Projectile;
	Mortar.bArcsOntoItsTarget = true;
	Mortar.MarkerRadiusCm = BrimstoneMortarRadiusCm;

	FCataclysmEnemyAbility Bolt;
	Bolt.Name = TEXT("Siege Bolt");

	// NO MINIMUM RANGE, AND THE DESIGN STATES NONE. The mortar has one because
	// it marks a circle where it lands and below `radius + own body` that circle
	// covers the creature's own feet. A flat shot marks a LANE, and a lane
	// starts at the creature whatever the distance, so the same argument does
	// not apply and there is nothing to derive.
	Bolt.MinRangeCm = 0.0f;
	Bolt.MaxRangeCm = SiegeBoltRangeCm;

	// ZERO, WHICH IS WHAT MAKES IT THE BASIC ATTACK. The creature's own attack
	// interval is the only thing spacing it out, and
	// `ACataclysmEnemyController::UseAbilitiesOn` applies that to every ability.
	Bolt.CooldownSeconds = SiegeBoltCooldownSeconds;
	Bolt.WindUpSeconds = SiegeBoltWindUpSeconds;

	// A FLAT PROJECTILE, so the creature still turns to face before it casts.
	Bolt.DamagePercent = SiegeBoltDamagePercent;
	Bolt.Shape = ECataclysmSkillShape::Projectile;
	Bolt.bArcsOntoItsTarget = false;
	Bolt.MarkerRadiusCm = SiegeBoltRadiusCm;

	// A QUICK CAST: NO LANE ON THE GROUND. The bolt in flight is the warning.
	// Issue #2808; see SiegeBoltWindUpSeconds in the header.
	Bolt.bDrawsNoMarker = true;

	// AND IT IS THE BASIC ATTACK, which a silence leaves usable. Ruled 2026-10-17 (O1).
	Bolt.bIsBasicAttack = true;

	// ORDER IS PRIORITY, AND THE MORTAR HAS TO COME FIRST. See the enumeration
	// in the header: a zero-cooldown ability at the front of this array is the
	// only thing the creature would ever do.
	return {Mortar, Bolt};
}

void ACataclysmCorruptedSentinelCharacter::BeginEnemyAbilityWindUp(
	int32 Index, AActor*)
{
	if (Index != BrimstoneMortarAbility && Index != SiegeBoltAbility)
	{
		return;
	}

	// EACH AS IT WAS MADE: the shot leaves the barrel in it when the wind-up ends (`BoltLeavesAtSeconds`,
	// `MortarLeavesAtSeconds`).
	const bool bTheMortar = Index == BrimstoneMortarAbility;
	PlayOneShot(bTheMortar ? MortarAnimation.Get() : BoltAnimation.Get());
	bOwesAShot = true;
	if (bTheMortar && bDressed && GetWorld())
	{
		WarningBeganAt = GetWorld()->GetTimeSeconds();
		ShellLeftAt = WarningStoppedAt = -1.0;
		WarningIs = 0.0f;
	}
}

void ACataclysmCorruptedSentinelCharacter::UseEnemyAbility(
	int32 Index, AActor* /*Target*/, const FVector& AimedAt)
{
	if (!GetWorld())
	{
		return;
	}
	bOwesAShot = false;

	// FROM THE MIDDLE OF THE CREATURE, WHICH IS THE RULE: there it begins to fly and to strike. IT IS SEEN TO COME OUT OF THE
	// BARREL and draws in to its own line within the first metres (`ACataclysmProjectile::IsDrawnFrom`).
	const FVector From = GetActorLocation();
	const auto SeenFromTheBarrel = [this](float WithinCm)
	{
		const USkeletalMeshComponent* const Figure = GetMesh();
		if (LastShotFired && bDressed && Figure && Figure->DoesSocketExist(MuzzleBone))
		{
			LastShotFired->IsDrawnFrom(Figure->GetSocketLocation(MuzzleBone), WithinCm);
		}
	};

	// WHAT EACH SHOT IS, from the header's two tag lists. Issue #666. Until then
	// every enemy projectile but the Brute's rock was fired with no tags, so a hit
	// from this creature could not say it came from range. Neither list carries an
	// area tag, so both shots are still direct hits that can be evaded.
	const FGameplayTagContainer BoltTags =
		UCataclysmSkillShapes::TagsFromCell(SiegeBoltTags);
	const FGameplayTagContainer MortarTags =
		UCataclysmSkillShapes::TagsFromCell(BrimstoneMortarTags);

	if (Index == SiegeBoltAbility)
	{
		// AIMED WHERE THE TARGET STOOD WHEN THE CAST BEGAN, not where it is now,
		// so a player who moved during the half second is not followed.
		//
		// A SPEED AND NO FLIGHT TIME, so it travels flat. At 1400 cm/s it
		// crosses its whole 14 metre range in exactly one second, and that
		// flight is what the player steps around: a quick cast draws no lane.
		// Issue #2808.
		LastShotFired = ACataclysmProjectile::Fire(
			this, From, AimedAt, SiegeBoltRadiusCm,
			SiegeBoltSpeedCmPerSecond, SiegeBoltPierce, /*bInReturns=*/false,
			SiegeBoltDamagePercent, BoltTags, /*bInBurns=*/false,
			/*InBodyMesh=*/nullptr, /*InFlightSeconds=*/0.0f, /*InCritChancePercent=*/-1.0f,
			/*InSkillHealthCostPercent=*/-1.0f, /*InFiringSkill=*/nullptr, /*bInQuickCast=*/true);
		SeenFromTheBarrel(/*WithinCm=*/250.0f);
		return;
	}

	if (Index == BrimstoneMortarAbility)
	{
		// A FLIGHT TIME AND NO SPEED AT ALL, so it lobs. A ballistic shot has no
		// single speed -- it is slowest at the top of its arc and fastest as it
		// lands -- so the projectile is told how long it has and works the rest
		// out. Issue #465. The zero here is not a beam: a projectile is a beam
		// when it is given NEITHER a speed nor a flight time.
		LastShotFired = ACataclysmProjectile::Fire(
			this, From, AimedAt, BrimstoneMortarRadiusCm, /*InSpeed=*/0.0f,
			BrimstoneMortarPierce, /*bInReturns=*/false,
			BrimstoneMortarDamagePercent, MortarTags, /*bInBurns=*/false,
			/*InBodyMesh=*/nullptr, BrimstoneMortarFlightSecondsFor(AimedAt));
		// THE SHELL OVER A LONGER WAY, for the barrel's mouth is 3.4 m up as it fires.
		SeenFromTheBarrel(/*WithinCm=*/500.0f);
		if (WarningBeganAt >= 0.0)
		{
			ShellLeftAt = GetWorld()->GetTimeSeconds();
		}
		return;
	}
}

float ACataclysmCorruptedSentinelCharacter::BrimstoneMortarFlightSecondsFor(
	const FVector& LandsAt) const
{
	// THE ARITHMETIC LIVES ON THE PROJECTILE SINCE ISSUE #1140, because three
	// callers wanted it: this, the Gatekeeper's Soulfall, and any player skill
	// stating `Arc=` in its Shape Params. `LobFlightSecondsFor` carries the
	// reasoning, including why a fraction is stated and a time computed rather
	// than the other way round.
	//
	// MEASURED ACROSS THE GROUND, because that is what the fraction is a
	// fraction of.
	return ACataclysmProjectile::LobFlightSecondsFor(
		BrimstoneMortarApexFraction,
		static_cast<float>(FVector::Dist2D(GetActorLocation(), LandsAt)));
}

bool ACataclysmCorruptedSentinelCharacter::IsLoading(bool bTheMortar) const
{
	const ACataclysmEnemyController* const Brain = Cast<ACataclysmEnemyController>(GetController());
	return Brain && (bTheMortar ? Brain->WindingUpAbility == BrimstoneMortarAbility : Brain->WindingUpAbility != INDEX_NONE);
}

void ACataclysmCorruptedSentinelCharacter::ShowTheWarning()
{
	const UWorld* const World = GetWorld();
	USkeletalMeshComponent* const Figure = GetMesh();
	if (!World || !Figure)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	if (BarrelBurstsAt >= 0.0 && Now >= BarrelBurstsAt)
	{
		// ITS BARREL HAS BURST: the light runs from there back down the tail, whatever it did before.
		const float Is = FMath::Clamp(1.0f - static_cast<float>(Now - BarrelBurstsAt) / BurstRunsBackSeconds, 0.0f, 1.0f);
		FCataclysmMinionBodies::TellTheMaterials(*Figure, WarningNumber, Is);
		FCataclysmMinionBodies::TellTheMaterials(*Figure, WarningLeftNumber, 1.0f);
		if (Is <= 0.0f)
		{
			BarrelBurstsAt = WarningBeganAt = -1.0;
			GetWorldTimerManager().ClearTimer(WarningAfterDeath);
		}
		return;
	}
	if (WarningBeganAt < 0.0)
	{
		return;
	}
	float Left = 1.0f;
	bool bOver = false;
	if (ShellLeftAt >= 0.0)
	{
		// THE SHOT IS OUT: all of it dies down together.
		WarningIs = 1.0f;
		Left = FMath::Clamp(1.0f - static_cast<float>(Now - ShellLeftAt - WarningStaysSeconds) / WarningDiesSeconds, 0.0f, 1.0f);
		bOver = Left <= 0.0f;
	}
	else if (WarningStoppedAt < 0.0 && !UCataclysmSkillEffects::IsDead(this) && IsLoading(/*bTheMortar=*/true))
	{
		WarningIs = FMath::Clamp(static_cast<float>(Now - WarningBeganAt) / BrimstoneMortarWindUpSeconds, 0.0f, 1.0f);
	}
	else
	{
		// STUNNED, KNOCKED DOWN OR KILLED BEFORE THE SHOT: the light goes back the way it came, from wherever it was.
		if (WarningStoppedAt < 0.0)
		{
			WarningStoppedAt = Now;
		}
		const float Since = static_cast<float>(Now - WarningStoppedAt) / WarningGoesBackSeconds;
		bOver = Since >= 1.0f;
		FCataclysmMinionBodies::TellTheMaterials(*Figure, WarningNumber, bOver ? 0.0f : WarningIs * (1.0f - Since));
	}
	if (WarningStoppedAt < 0.0)
	{
		FCataclysmMinionBodies::TellTheMaterials(*Figure, WarningNumber, bOver ? 0.0f : WarningIs);
		FCataclysmMinionBodies::TellTheMaterials(*Figure, WarningLeftNumber, bOver ? 1.0f : Left);
	}
	if (bOver)
	{
		WarningBeganAt = ShellLeftAt = WarningStoppedAt = -1.0;
		WarningIs = 0.0f;
		if (BarrelBurstsAt < 0.0)
		{
			GetWorldTimerManager().ClearTimer(WarningAfterDeath);
		}
	}
}

void ACataclysmCorruptedSentinelCharacter::HandleDeath()
{
	Super::HandleDeath();
	if (!bDressed || !GetWorld() || !GetMesh() || !UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	if (DiedWith)
	{
		FCataclysmMinionBodies::ItsGlowGoesOut(*GetMesh(), DiedWith->GetPlayLength());
	}
	if (DiedWith && DeathAnimations.IsValidIndex(BackfiresDeath) && DiedWith == DeathAnimations[BackfiresDeath])
	{
		BarrelBurstsAt = GetWorld()->GetTimeSeconds() + BurstsAfterSeconds;
	}
	if (WarningBeganAt >= 0.0 || BarrelBurstsAt >= 0.0)
	{
		// NOTHING OF A DEAD CREATURE RUNS EVERY FRAME, and the light is not to stay where it was.
		GetWorldTimerManager().SetTimer(WarningAfterDeath, this, &ACataclysmCorruptedSentinelCharacter::ShowTheWarning, 0.02f,
										/*bLoop=*/true);
	}
}

float ACataclysmCorruptedSentinelCharacter::SeenHeightCm() const
{
	return bDressed ? BarHangsOverCm : 0.0f;
}

bool ACataclysmCorruptedSentinelCharacter::ShowItHeld()
{
	if (!bDressed)
	{
		return false;
	}
	const bool bWas = Held.IsShown();
	const bool bIs = Held.Show(*this, IdleAnimation, IsPlayingAOneShot(),
		[this](UAnimSequence* Once, UAnimSequence* Loop, float WithinSeconds)
		{
			UCataclysmCreatureAnimInstance::PlayLoop(GetMesh(), Loop, /*bLooping=*/true);
			PlayOneShot(Once, WithinSeconds);
			CurrentLoopingAnimation = Loop;
		});
	if (bWas && !bIs)
	{
		CurrentLoopingAnimation = nullptr;
	}
	return bIs;
}

void ACataclysmCorruptedSentinelCharacter::UpdateLoopingAnimation()
{
	if (bAnimationBlueprintBound)
	{
		return;
	}

	const UWorld* World = GetWorld();
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!World || !MeshComponent || ShowItHeld())
	{
		return;
	}

	// FASTER ACROSS THE GROUND THAN THE THRESHOLD, from its own velocity as every other creature here chooses.
	const bool bWalking = GetVelocity().Size2D() > WalkingThresholdCmPerSecond;

	// A ONE-SHOT KEEPS THE MESH UNTIL IT ENDS. Its end is recorded rather than
	// asked of the component, because a single-node instance reports its own
	// position and not whether the caller considers it finished.
	if (IsPlayingAOneShot())
	{
		// BUT NOT WHAT IS LEFT OF A SHOT ONCE IT WALKS: the shell's movement goes on for a second after the shell, and its paws
		// would slide. AND NOT A SHOT THAT WAS STOPPED: it would be seen to fire, and nothing would leave the barrel.
		const bool bAShot = LastPlayedAnimation && (LastPlayedAnimation == BoltAnimation || LastPlayedAnimation == MortarAnimation);
		if (!bAShot || IsLoading(/*bTheMortar=*/false) || (!bWalking && !bOwesAShot))
		{
			return;
		}
		UCataclysmCreatureAnimInstance::StopOneShots(MeshComponent, BlendSeconds);
		OneShotEndsAtSeconds = 0.0f;
		bOwesAShot = false;
	}

	UAnimSequence* Wanted = (bWalking && JogAnimation) ? JogAnimation.Get() : IdleAnimation.Get();
	FVector FledFrom;
	if (bWalking && AfraidClip && UCataclysmFear::FleeSourceOf(this, FledFrom))
	{
		Wanted = AfraidClip;
	}
	if (!Wanted)
	{
		return;
	}

	// AT THE RATE FOR THE SPEED IT WALKS AT, which is its designed speed unless a commander or a charge gives it another. Issue
	// #2793 and #2809.
	const float Rate = bWalking ? JogPlayRateAtItsWalkingSpeed(WalkPlayRate, DesignedWalkSpeedCmPerSecond, MinimumPlayRate,
															   MaximumPlayRate)
								: 1.0f;
	if (Wanted != CurrentLoopingAnimation)
	{
		CurrentLoopingAnimation = Wanted;
		UCataclysmCreatureAnimInstance::PlayLoop(MeshComponent, Wanted, /*bLooping=*/true, Rate);
	}
	else if (bWalking && (bWalkSpeedFollowsACommander || IsCharging()))
	{
		UCataclysmCreatureAnimInstance::SetLoopPlayRate(MeshComponent, Rate);
	}
}

float ACataclysmCorruptedSentinelCharacter::PlayOneShot(UAnimSequence* Animation, float WithinSeconds)
{
	// WHATEVER PLAYS NEXT REPLACES A FLINCH, so the flinch is over. Issue #745, ruled 2026-11-02 (a).
	ForgetFlinch();

	LastPlayedAnimation = Animation;

	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!Animation || !MeshComponent)
	{
		return 0.0f;
	}

	// INTO THE SLOT OVER THE LOOP, issue #2976.
	const float Rate = WithinSeconds > 0.0f ? FMath::Max(1.0f, Animation->GetPlayLength() / WithinSeconds) : 1.0f;
	const float Seconds = UCataclysmCreatureAnimInstance::PlayOneShot(MeshComponent, Animation, Rate);
	if (Seconds <= 0.0f)
	{
		return 0.0f;
	}

	if (const UWorld* World = GetWorld())
	{
		OneShotEndsAtSeconds = World->GetTimeSeconds() + Seconds;
	}

	// CLEARED SO THE LOOP IS CHOSEN AGAIN AFTERWARDS. UpdateLoopingAnimation
	// only acts on a change.
	CurrentLoopingAnimation = nullptr;

	return Seconds;
}

bool ACataclysmCorruptedSentinelCharacter::IsPlayingAOneShot() const
{
	// THE RECORD `UpdateLoopingAnimation` ALREADY READS. Issue #745.
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < OneShotEndsAtSeconds;
}

float ACataclysmCorruptedSentinelCharacter::PlayFlinchClip(UAnimSequence* Clip)
{
	// AT ITS AUTHORED SPEED, and `UpdateLoopingAnimation` puts its stand or its walk back when it ends. Issue #745.
	return PlayOneShot(Clip);
}

bool ACataclysmCorruptedSentinelCharacter::ResolveBody(bool bIncludeAnimation)
{
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!MeshComponent)
	{
		return false;
	}

	USkeletalMesh* Body =
		Cast<USkeletalMesh>(CataclysmArtLookup::TryLoad(BodyMeshPath));
	if (!Body)
	{
		UE_CLOG(CataclysmArtLookup::FirstTimeMissing(BodyMeshPath), LogCataclysm, Warning,
			TEXT("Corrupted Sentinel body not found at %s, so it is keeping the placeholder cylinder. Its files are made by "
				 "tools/models/sentinel_models.py and brought in by tools/models/sentinel_import.py."),
			BodyMeshPath);
		return false;
	}
	bDressed = true;

	MeshComponent->SetSkeletalMesh(Body);

	// FEET ON THE CAPSULE BOTTOM, ITS CHEST OVER THE MIDDLE, AND THE ENGINE'S YAW: the body faces +Y in its file while the actor
	// faces +X.
	MeshComponent->SetRelativeLocationAndRotation(
		FVector(-BodyLiesBackCm, 0.0f, -SentinelCapsuleHalfHeight),
		FRotator(0.0f, -90.0f, 0.0f));

	if (bIncludeAnimation)
	{
		const auto Load = [](const TCHAR* Name)
		{
			return Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(AnimationFolder, Name)).TryLoad());
		};
		IdleAnimation = Load(WaitName);
		JogAnimation = Load(WalkName);
		AfraidClip = Load(AfraidName);
		BoltAnimation = Load(BoltName);
		MortarAnimation = Load(MortarName);
		Held.Stun = Load(TEXT("Sentinel_Stun"));
		Held.Stunned = Load(TEXT("Sentinel_Stunned"));
		Held.Fall = Load(TEXT("Sentinel_Fall"));
		Held.Down = Load(TEXT("Sentinel_Down"));
		Held.GetUp = Load(TEXT("Sentinel_GetUp"));

		// A NULL ENTRY IS KEPT rather than skipped, for the reason
		// ACataclysmEnemyCharacter::PlayDeathAnimation gives: dropping one would
		// change how many clips there are and therefore which one is drawn.
		DeathAnimations.Reset();
		for (const TCHAR* Name : DeathAnimationNames)
		{
			DeathAnimations.Add(Load(Name));
		}

		// AND THE FOUR HIT REACTIONS, the same way. Issue #745.
		LoadHitReactionClips();

		// THROUGH `UCataclysmCreatureAnimInstance`, which blends a shot over the loop and one loop into the next. Issue #2976.
		if (UCataclysmCreatureAnimInstance* const Plays = UCataclysmCreatureAnimInstance::UseOn(MeshComponent))
		{
			Plays->LoopBlendSeconds = BlendSeconds;
		}

		if (!IdleAnimation || !JogAnimation || !BoltAnimation || !MortarAnimation)
		{
			UE_LOG(LogCataclysm, Warning,
				TEXT("Corrupted Sentinel movements missing: standing %s, walking %s, its bolt %s, its mortar %s. It will fight "
					 "with nothing to show for it."),
				IdleAnimation ? TEXT("found") : TEXT("MISSING"), JogAnimation ? TEXT("found") : TEXT("MISSING"),
				BoltAnimation ? TEXT("found") : TEXT("MISSING"), MortarAnimation ? TEXT("found") : TEXT("MISSING"));
		}
	}

	// OTHERWISE THE CYLINDER SITS INSIDE THE CREATURE.
	if (PlaceholderBody)
	{
		PlaceholderBody->SetVisibility(false);
	}

	UE_LOG(LogCataclysm, Verbose,
		   TEXT("Corrupted Sentinel is wearing %s."), BodyMeshPath);
	return true;
}
