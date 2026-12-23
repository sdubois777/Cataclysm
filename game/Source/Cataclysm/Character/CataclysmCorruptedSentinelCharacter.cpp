// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmCorruptedSentinelCharacter.h"
#include "Cataclysm.h"
#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"
#include "UObject/SoftObjectPath.h"

// WHAT THE TWO SHOTS ARE, as gameplay tags. Issue #666. See the header.
const TCHAR* ACataclysmCorruptedSentinelCharacter::SiegeBoltTags =
	TEXT("Type.Projectile, Type.Ranged");
const TCHAR* ACataclysmCorruptedSentinelCharacter::BrimstoneMortarTags =
	TEXT("Type.Projectile, Type.Ranged");

// THE SIEGE LANE MINION. The Imp is played by the MELEE lane minion out of the
// same pack; they are separate meshes on separate skeletons, so the two
// creatures share a folder and nothing else.
const TCHAR* ACataclysmCorruptedSentinelCharacter::BodyMeshPath =
	TEXT("/Game/ParagonMinions/Characters/Minions/Down_Minions/"
		 "Meshes/Minion_Lane_Siege_Dawn.Minion_Lane_Siege_Dawn");

const TCHAR* ACataclysmCorruptedSentinelCharacter::AnimationFolder =
	TEXT("/Game/ParagonMinions/Characters/Minions/Down_Minions/"
		 "Animations/Siege");

// `Idle_Planted`, THE ROOTED IDLE, AND IT IS ONE POSE. 0.0333 seconds, which is
// a single frame at 30 frames a second. The pack also ships `Idle` at 7.40
// seconds, which is the creature standing still upright. Nothing plays it: nobody's
// Sentinel never stands up, and one the player has taken stands up only to jog.
const TCHAR* ACataclysmCorruptedSentinelCharacter::IdleAnimationName =
	TEXT("Idle_Planted");

// `Jog_Fwd_NonCombat`, THE STANDING JOG, FOR A SENTINEL THE PLAYER HAS TAKEN. Issue #2793: a thrall walks at its
// commander's pace, and this is the one walking clip of the siege folder that is not a combat stance. Nobody's
// Sentinel never walks, so it never plays it.
const TCHAR* ACataclysmCorruptedSentinelCharacter::JogAnimationName =
	TEXT("Jog_Fwd_NonCombat");

// THE TWO ROOTED FIRING CLIPS, ALTERNATED. `game/docs/enemy-source-assets.md`
// said before this creature was built that alternating them is what stops
// continuous fire reading as one clip looping, and at 2.40 seconds played into a
// 2.00 second interval there is no gap between one shot and the next at all.
const TCHAR* ACataclysmCorruptedSentinelCharacter::FireAnimationNames
	[FireAnimationCount] = {
	TEXT("Fire_Planted"),
	TEXT("Fire_Planted_B"),
};

// EIGHT DEATHS, THE MOST IN THE PROJECT. Measured 2026-08-20 at 0.6333, 0.4667,
// 0.4667, 0.4333, 0.5000, 0.4667, 0.6667 and 0.7667 seconds, every one of them
// well inside UCataclysmEnemyDeath::LongestCorpseSeconds.
const TCHAR* ACataclysmCorruptedSentinelCharacter::DeathAnimationNames
	[DeathAnimationCount] = {
	TEXT("Death_A"), TEXT("Death_B"), TEXT("Death_C"), TEXT("Death_D"),
	TEXT("Death_E"), TEXT("Death_F"), TEXT("Death_G"), TEXT("Death_H"),
};

// WHERE THE CLIP PATH HELPER WENT. See the note in CataclysmImpCharacter.cpp:
// an identical copy in an anonymous namespace in each of the two files broke the
// build as soon as both landed in the same unity blob. It is now
// ACataclysmEnemyCharacter::ClipPathIn.

/**
 * Seconds between shots, for tuning one while playing.
 */
static TAutoConsoleVariable<float> CVarSentinelAttackInterval(
	TEXT("Cataclysm.Sentinel.AttackInterval"),
	0.0f,
	TEXT("Seconds between the Corrupted Sentinel's shots. 0 uses its designed "
		 "2.0. Below about 1.0 the firing clip has to be played faster than the "
		 "2.5 ceiling allows and is clamped, so one shot is still playing when "
		 "the next begins. Remember that its telegraph is half its interval, so "
		 "shortening this shortens the warning too."),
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
	// rooted pose after a shot.
	PrimaryActorTick.bCanEverTick = true;

	// UNDERSCORED, BECAUSE THAT IS WHAT THE TABLE'S ROW IS CALLED.
	// `game/Data/EnemyArchetypes.csv` names this row `Corrupted_Sentinel`, and
	// the four creatures built before this one are all single words so none of
	// them met it. A row name that does not match makes the panel that describes
	// the creature under the cursor fall back to
	// `UCataclysmCreaturePanel::UnnamedCreature`.
	ArchetypeRow = TEXT("Corrupted_Sentinel");

	// ITS FOUR HIT REACTIONS, front, back, left and right: the ROOTED ones, `_Planted`, because this creature only
	// ever stands planted -- its idle is `Idle_Planted` and its shots `Fire_Planted`. The siege folder's unsuffixed
	// four are the minion standing up, which this creature never does. A judgement. Issue #745.
	SetHitReactionClipsIn(AnimationFolder,
		TEXT("HitReact_Front_Planted"), TEXT("HitReact_Back_Planted"), TEXT("HitReact_Left_Planted"),
		TEXT("HitReact_Right_Planted"));

	// ITS "MELEE REACH" IS ITS SHOT'S RANGE, AND THAT IS NOT A MISUSE.
	// `ACataclysmEnemyController::Think` treats the reach as the distance at
	// which the creature stops walking and starts attacking, and for a creature
	// that shoots 14 metres and cannot walk at all, that distance is 14 metres.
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

	GetCapsuleComponent()->InitCapsuleSize(SentinelCapsuleRadius,
										   SentinelCapsuleHalfHeight);

	// ZERO, AND IT IS THE ONLY ZERO IN THE ROSTER. An enemy that does not set
	// this moves at Unreal's default 600 cm/s, which would turn a turret into a
	// slow melee creature and remove the one thing it is for. It still TURNS,
	// which is what lets a rooted creature track a player who circles it.
	// A SENTINEL THE PLAYER HAS TAKEN IS GIVEN ITS COMMANDER'S PACE, by
	// `RefreshWalkSpeed`, and this figure is what it goes back to. Issue #2793.
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate =
		FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);
}

void ACataclysmCorruptedSentinelCharacter::BeginPlay()
{
	Super::BeginPlay();
	ResolveBody(/*bIncludeAnimation=*/true);
	UpdateLoopingAnimation();
}

void ACataclysmCorruptedSentinelCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateLoopingAnimation();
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

	// THE CLIP RUNS ACROSS THE WHOLE INTERVAL, NOT ACROSS THE WIND-UP, AND THIS
	// CREATURE IS THE ONLY ONE LIKE THAT.
	//
	// Every other creature here compresses its wind-up clip into the telegraph,
	// because the clip IS the wind-up and the attack lands as it ends. A firing
	// animation is not shaped that way: it aims, fires, and recovers, so the
	// shot leaves part way through and the rest is the creature settling.
	//
	// Issue #369 already decided what rate to play it at -- "an enemy's attack
	// animation is played to fit its designed attack interval" -- which for 2.40
	// seconds into 1.00 is 2.40 (1.20 into 2.00 until issue #2808). Passing the interval as the window is that
	// decision, and it means the clip finishes exactly as the next shot begins.
	//
	// SO THE BOLT LEAVES HALF WAY THROUGH THE CLIP. The quick cast is 0.5
	// seconds of a 1.0 second window (issue #2808: it was a 1.0 second wind-up
	// in a 2.0 second window until then). **THE SHELL LEAVES AFTER THE CLIP HAS
	// ENDED**: the mortar's wind-up is 1.26 seconds and the window is now 1.0.
	// It left at 1.26 of a 2.0 second window before. **Whether the visible
	// muzzle flash agrees with either is unknown**: issue #478 is that the
	// release moment inside `Fire_Planted` has never been measured, and
	// `tools/measure_sentinel_release.py` records two ways of measuring it that
	// both failed their control. The bolt's timing was changed without it, by
	// the ruling of 2026-11-21.
	PlayFireAnimation();
}

void ACataclysmCorruptedSentinelCharacter::UseEnemyAbility(
	int32 Index, AActor* /*Target*/, const FVector& AimedAt)
{
	if (!GetWorld())
	{
		return;
	}

	// FROM THE MIDDLE OF THE CREATURE, WHICH IS A KNOWN APPROXIMATION. The Brute
	// fires from the bone its rock hangs off, because issue #454 found a rock
	// appearing at its waist while the animation threw it overhead. The same
	// question is open here and cannot be answered yet: issue #478 could not
	// even establish which bone carries this creature's muzzle, because three of
	// the four weapon bones are not animated by its firing clips at all.
	const FVector From = GetActorLocation();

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

float ACataclysmCorruptedSentinelCharacter::FirePlayRate()
{
	const float Interval = AttackIntervalSecondsInUse();
	if (Interval <= 0.0f)
	{
		return 1.0f;
	}

	// NEVER SLOWER THAN AUTHORED, ONLY FASTER. The same rule every creature
	// here uses. 2.40 seconds into a 1.00 second interval is 2.40, under the 2.5
	// ceiling; it was 1.20 into 2.00 until issue #2808.
	return FMath::Clamp(FMath::Max(1.0f, FireAnimationSeconds / Interval),
						MinimumPlayRate, MaximumPlayRate);
}

void ACataclysmCorruptedSentinelCharacter::PlayFireAnimation()
{
	if (FireAnimations.IsEmpty())
	{
		return;
	}

	// ALTERNATED RATHER THAN DRAWN. Two clips drawn at random repeat about half
	// the time, which is exactly the "one clip looping" the pack's two firing
	// clips exist to avoid.
	const int32 Index = NextFireAnimation % FireAnimations.Num();
	NextFireAnimation = (NextFireAnimation + 1) % FireAnimations.Num();

	PlayOneShot(FireAnimations[Index].Get(), AttackIntervalSecondsInUse());
}

void ACataclysmCorruptedSentinelCharacter::UpdateLoopingAnimation()
{
	if (bAnimationBlueprintBound)
	{
		return;
	}

	const UWorld* World = GetWorld();
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!World || !MeshComponent)
	{
		return;
	}

	// A ONE-SHOT KEEPS THE MESH UNTIL IT ENDS. Its end is recorded rather than
	// asked of the component, because a single-node instance reports its own
	// position and not whether the caller considers it finished.
	if (World->GetTimeSeconds() < OneShotEndsAtSeconds)
	{
		return;
	}

	// STANDING ROOTED, OR JOGGING WHILE IT WALKS, chosen from its own velocity as every other creature here chooses.
	// Until issue #2793 there was only the rooted pose; a Sentinel the player has taken walks at its commander's pace,
	// and since the owner's "Walk everywhere" of 2026-11-27 nobody's walks too, toward a player it has noticed. NO UNROOTING CLIP BETWEEN THE TWO, a
	// judgement of 2026-11-20: `PlantedExit` and `PlantedIntro` are in the pack and are not played.
	const bool bWalking = GetVelocity().Size2D() > WalkingThresholdCmPerSecond;
	UAnimSequence* Wanted = (bWalking && JogAnimation) ? JogAnimation.Get() : IdleAnimation.Get();
	if (!Wanted || Wanted == CurrentLoopingAnimation)
	{
		return;
	}

	CurrentLoopingAnimation = Wanted;

	// LOOPED, EVEN THOUGH THE ROOTED POSE IS ONE FRAME. A single pose played once holds that
	// pose anyway, and looping it costs nothing and means the branch does not
	// have to know how long the clip is.
	//
	// THE JOG AT AN UNMEASURED 1.0, as `UnmeasuredJogPlayRate` records. Issue #2793.
	UCataclysmCreatureAnimInstance::PlayLoop(MeshComponent, Wanted, /*bLooping=*/true,
											 Wanted == JogAnimation ? UnmeasuredJogPlayRate : 1.0f);
}

float ACataclysmCorruptedSentinelCharacter::PlayOneShot(UAnimSequence* Animation,
													    float HoldSeconds)
{
	// WHATEVER PLAYS NEXT REPLACES A FLINCH, so the flinch is over. Issue #745, ruled 2026-11-02 (a).
	ForgetFlinch();

	LastPlayedAnimation = Animation;

	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!Animation || !MeshComponent)
	{
		return 0.0f;
	}

	const float Length = Animation->GetPlayLength();
	if (Length <= 0.0f)
	{
		return 0.0f;
	}

	const float Hold = HoldSeconds > 0.0f ? HoldSeconds : Length;
	const float Rate = FMath::Clamp(FMath::Max(1.0f, Length / Hold),
									MinimumPlayRate, MaximumPlayRate);

	// INTO THE SLOT OVER THE ROOTED POSE, issue #2976: its planted shots (`Fire_Planted`, `Fire_Planted_B`) and its hit
	// reactions are additive clips, which single-node play showed on the reference pose.
	const float Seconds = UCataclysmCreatureAnimInstance::PlayOneShot(MeshComponent, Animation, Rate);
	if (Seconds <= 0.0f)
	{
		return 0.0f;
	}

	if (const UWorld* World = GetWorld())
	{
		OneShotEndsAtSeconds = World->GetTimeSeconds() + Seconds;
	}

	// CLEARED SO THE ROOTED POSE IS CHOSEN AGAIN AFTERWARDS. UpdateLoopingAnimation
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
	// AT ITS AUTHORED SPEED, and `UpdateLoopingAnimation` puts the rooted pose back when it ends. Issue #745.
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
			TEXT("Corrupted Sentinel art not found at %s, so it is keeping the "
				 "placeholder cylinder. This is expected without the Paragon "
				 "Minions pack; see game/docs/enemy-source-assets.md."),
			BodyMeshPath);
		return false;
	}

	MeshComponent->SetSkeletalMesh(Body);

	// FEET ON THE CAPSULE BOTTOM, AND THE ENGINE'S YAW for a character mesh,
	// which face -Y while the actor faces +X.
	MeshComponent->SetRelativeLocationAndRotation(
		FVector(0.0f, 0.0f, -SentinelCapsuleHalfHeight),
		FRotator(0.0f, -90.0f, 0.0f));

	if (bIncludeAnimation)
	{
		IdleAnimation = Cast<UAnimSequence>(
			FSoftObjectPath(ClipPathIn(AnimationFolder, IdleAnimationName))
				.TryLoad());

		// AND THE STANDING JOG, FOR A SENTINEL THE PLAYER HAS TAKEN. Issue #2793. Its absence is not reported below:
		// nobody's Sentinel never plays it, and a taken one without it stands in its rooted pose as it walks.
		JogAnimation = Cast<UAnimSequence>(
			FSoftObjectPath(ClipPathIn(AnimationFolder, JogAnimationName)).TryLoad());

		FireAnimations.Reset();
		for (const TCHAR* Name : FireAnimationNames)
		{
			FireAnimations.Add(Cast<UAnimSequence>(
				FSoftObjectPath(ClipPathIn(AnimationFolder, Name)).TryLoad()));
		}

		// A NULL ENTRY IS KEPT rather than skipped, for the reason
		// ACataclysmEnemyCharacter::PlayDeathAnimation gives: dropping one would
		// change how many clips there are and therefore which one is drawn.
		DeathAnimations.Reset();
		for (const TCHAR* Name : DeathAnimationNames)
		{
			DeathAnimations.Add(Cast<UAnimSequence>(
				FSoftObjectPath(ClipPathIn(AnimationFolder, Name)).TryLoad()));
		}

		// AND THE FOUR HIT REACTIONS, the same way. Issue #745.
		LoadHitReactionClips();

		// PLAYED OVER A POSE, NOT IN SINGLE-NODE MODE: its shots and hit reactions are additive. Issue #2976.
		UCataclysmCreatureAnimInstance::UseOn(MeshComponent);

		int32 ShotsFound = 0;
		for (const TObjectPtr<UAnimSequence>& Clip : FireAnimations)
		{
			ShotsFound += Clip ? 1 : 0;
		}

		if (!IdleAnimation || ShotsFound == 0)
		{
			UE_LOG(LogCataclysm, Warning,
				TEXT("Corrupted Sentinel animations missing: rooted idle %s, %d "
					 "of %d firing clips. It will shoot with nothing to show "
					 "for it. This is expected without the Paragon Minions "
					 "pack."),
				IdleAnimation ? TEXT("found") : TEXT("MISSING"),
				ShotsFound, FireAnimationCount);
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
