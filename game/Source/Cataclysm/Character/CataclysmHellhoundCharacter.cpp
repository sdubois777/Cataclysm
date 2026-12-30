// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmHellhoundCharacter.h"
#include "Cataclysm.h"
#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyController.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "UObject/SoftObjectPath.h"

/**
 * Seconds between bites, for tuning one while playing.
 *
 * THE SAME SHAPE THE ABYSSAL WARDEN'S OVERRIDES HAVE, and for the same reason:
 * a figure the design left to play cannot be tuned by rebuilding.
 */
static TAutoConsoleVariable<float> CVarHellhoundAttackInterval(
	TEXT("Cataclysm.Hellhound.AttackInterval"),
	0.0f,
	TEXT("Seconds between the Hellhound's bites. 0 uses its designed 1.1. Do "
		 "NOT go below 0.9: a bite is 0.9 s long, so a shorter interval starts "
		 "one before the last has finished."),
	ECVF_Default);

/**
 * Seconds before Hellrush may be used again, for tuning one while playing.
 */
static TAutoConsoleVariable<float> CVarHellhoundHellrushCooldown(
	TEXT("Cataclysm.Hellhound.HellrushCooldown"),
	0.0f,
	TEXT("Seconds between the Hellhound's charges. 0 uses its designed 5.0. "
		 "Below about 1.0 the lane it left last time is still burning when the "
		 "next one starts, which is legal and looks like a corridor of fire."),
	ECVF_Default);

/**
 * How fast the charge travels, for tuning the one number on this creature that
 * was chosen rather than derived. See the header.
 */
static TAutoConsoleVariable<float> CVarHellhoundHellrushSpeed(
	TEXT("Cataclysm.Hellhound.HellrushSpeed"),
	0.0f,
	TEXT("Centimetres per second the Hellhound charges at. 0 uses its designed "
		 "1428.57, which crosses its 10 metre range in 0.7 seconds. Below 750 it "
		 "charges slower than it runs, which is worse than not charging."),
	ECVF_Default);

ACataclysmHellhoundCharacter::ACataclysmHellhoundCharacter()
{
	// UpdateLoopingAnimation RUNS FROM Tick and is what returns the mesh to a
	// resting pose after a bite and what puts the walk on while it moves.
	// `ACataclysmEnemyCharacter` already turns ticking on for every enemy, so
	// this is a second assignment of the same value, kept for the same reason
	// the Abyssal Warden keeps it: this creature needs ticking for a reason of
	// its own, and deleting the line would break silently if the base ever
	// stopped ticking.
	PrimaryActorTick.bCanEverTick = true;

	// WHICH ROW OF game/Data/EnemyArchetypes.csv THIS CREATURE IS. It is what
	// lets the panel that describes the creature under the cursor call it a
	// Hellhound. Nothing reads its stats out of that row yet.
	ArchetypeRow = TEXT("Hellhound");

	// ITS FOUR HIT REACTIONS, front, back, left and right, are named here for the first body and again for the one it wears, so
	// that which of them a blow chooses can be asked without the files. Issue #745.
	NameItsHitReactions(0);

	MeleeReachCm = DesignedMeleeReachCm;
	AttackIntervalSeconds = DesignedAttackIntervalSeconds;
	ResistancePercent = DesignedResistancePercent;
	CritChancePercent = DesignedCritChancePercent;
	CritMultiplierPercent = DesignedCritMultiplierPercent;
	EvasionPercent = DesignedEvasionPercent;
	EnergyShieldFraction = DesignedEnergyShieldFraction;
	NoticeRadiusCm = HellhoundNoticeRadiusCm;

	GetCapsuleComponent()->InitCapsuleSize(HellhoundCapsuleRadius,
										   HellhoundCapsuleHalfHeight);

	// NEITHER OF THESE IS SET BY ACataclysmEnemyCharacter. An enemy that does
	// not set MaxWalkSpeed here moves at Unreal's default 600 cm/s. THE PROWL,
	// for it begins having noticed nobody; `DesignedSpeedNowCmPerSecond` says the rest.
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate =
		FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);
}

void ACataclysmHellhoundCharacter::BeginPlay()
{
	Super::BeginPlay();
	ResolveBody(/*bIncludeAnimation=*/true);
	// THE OTHER THREE TOO, for the next hound wears the next body.
	FCataclysmReadyAssets::LoadAhead(FCataclysmHellhoundBodies::Files(), /*bWait=*/false);

	// STANDING RATHER THAN THE REFERENCE POSE, from the first frame. Without
	// this the creature holds its bind pose until it first moves or bites.
	UpdateLoopingAnimation();
}

void ACataclysmHellhoundCharacter::Tick(float DeltaSeconds)
{
	// Super FIRST, because that is what advances a running Hellrush. The base
	// class owns the charge and this creature only starts one, so a Tick that
	// did its own work before calling up would read a position the charge had
	// not moved yet.
	//
	// BUT WHETHER IT HAS NOTICED SOMEBODY BEFORE IT, because `Super` writes how fast it goes in this frame.
	SeeWhetherItHasNoticedSomebody();
	Super::Tick(DeltaSeconds);
	LetTheFireGrow(DeltaSeconds);
	UpdateLoopingAnimation();
}

float ACataclysmHellhoundCharacter::SecondsIntoItsStart() const
{
	const UWorld* const World = GetWorld();
	const ACataclysmEnemyController* const Brain = Cast<ACataclysmEnemyController>(GetController());
	const float Since = World ? static_cast<float>(World->GetTimeSeconds()) - NoticedAtSeconds : -1.0f;
	// ONLY WHILE IT STILL RUNS AT SOMEBODY. One that is stunned or begins its charge in that moment has nothing left to start into.
	return Brain && Brain->LastAction == ECataclysmBrainAction::Chasing && Since >= 0.0f
			&& Since < FCataclysmHellhoundBodies::NoticesSeconds ? Since : -1.0f;
}

float ACataclysmHellhoundCharacter::DesignedSpeedNowCmPerSecond() const
{
	const ACataclysmEnemyController* const Brain = Cast<ACataclysmEnemyController>(GetController());
	if (!Brain || Brain->LastAction == ECataclysmBrainAction::Idle || Brain->LastAction == ECataclysmBrainAction::Roaming)
	{
		return DesignedWalkSpeedCmPerSecond;
	}
	const float Into = SecondsIntoItsStart();
	if (Into < 0.0f)
	{
		return DesignedChaseSpeedCmPerSecond;
	}
	// AS ITS MOVEMENT SHOWS IT: it freezes, and then throws itself forward. NEVER QUITE NOUGHT, for a creature designed at nought is
	// one that never walks.
	const float Thrown = (Into - FCataclysmHellhoundBodies::NoticesStandsSeconds)
		/ (FCataclysmHellhoundBodies::NoticesSeconds - FCataclysmHellhoundBodies::NoticesStandsSeconds);
	return FMath::Max(1.0f, DesignedChaseSpeedCmPerSecond * FMath::SmoothStep(0.0f, 1.0f, Thrown));
}

void ACataclysmHellhoundCharacter::SeeWhetherItHasNoticedSomebody()
{
	const ACataclysmEnemyController* const Brain = Cast<ACataclysmEnemyController>(GetController());
	const UWorld* const World = GetWorld();
	if (!Brain || !World)
	{
		return;
	}
	const ECataclysmBrainAction Does = Brain->LastAction;
	if (Does == ECataclysmBrainAction::Idle || Does == ECataclysmBrainAction::Roaming)
	{
		bHasNoticedNobody = true;
	}
	else if (bHasNoticedNobody && Does != ECataclysmBrainAction::Turning)
	{
		// TURNING TO SOMEBODY COMES BEFORE and is not yet the start. Anything else but the chase, such as its charge's warning, has a
		// beginning of its own.
		bHasNoticedNobody = false;
		if (Does == ECataclysmBrainAction::Chasing && !bWalkSpeedFollowsACommander)
		{
			NoticedAtSeconds = static_cast<float>(World->GetTimeSeconds());
			if (JogAnimation)
			{
				// THE GALLOP RUNS UNDER IT and comes to its beginning as this ends, where the two have one pose.
				const float Round = JogAnimation->GetPlayLength();
				PlayOneShot(NoticesAnimation, 0.0f, JogAnimation,
							Round - FMath::Fmod(FCataclysmHellhoundBodies::NoticesSeconds, Round), /*BlendOutSeconds=*/0.0f);
			}
		}
	}

	// AN ORDINARY WALKER GAINS SPEED TOO SLOWLY to be in its gallop when the movement is.
	if (UCharacterMovementComponent* const Movement = GetCharacterMovement())
	{
		constexpr float ThrowsItselfCmPerSecondSquared = 8000.0f;
		const UCharacterMovementComponent* const AsBuilt = GetDefault<ACataclysmHellhoundCharacter>()->GetCharacterMovement();
		Movement->MaxAcceleration = SecondsIntoItsStart() >= 0.0f ? ThrowsItselfCmPerSecondSquared : AsBuilt->MaxAcceleration;
	}
}

void ACataclysmHellhoundCharacter::LetTheFireGrow(float Seconds)
{
	const ACataclysmEnemyController* const Brain = Cast<ACataclysmEnemyController>(GetController());
	const float Before = FireGrownShare;
	if (Brain && Brain->WindingUpAbility == HellrushAbility)
	{
		FireGrownShare += Seconds / HellrushWindUpSeconds;
	}
	else
	{
		FireGrownShare += IsCharging() ? Seconds / FireLeapsUpSeconds : -Seconds / FireGoesBackSeconds;
	}
	FireGrownShare = FMath::Clamp(FireGrownShare, 0.0f, 1.0f);
	if (FireGrownShare != Before && bDressed && GetMesh())
	{
		FCataclysmMinionBodies::TellTheMaterials(*GetMesh(), FName(FCataclysmHellhoundBodies::GlowNumber), GlowAtRest * (1.0f + FireGrownShare));
	}
}

float ACataclysmHellhoundCharacter::AttackIntervalSecondsInUse()
{
	const float Override = CVarHellhoundAttackInterval.GetValueOnAnyThread();
	return Override > 0.0f ? Override : DesignedAttackIntervalSeconds;
}

float ACataclysmHellhoundCharacter::HellrushCooldownSecondsInUse()
{
	const float Override = CVarHellhoundHellrushCooldown.GetValueOnAnyThread();
	return Override > 0.0f ? Override : HellrushCooldownSeconds;
}

float ACataclysmHellhoundCharacter::HellrushSpeedCmPerSecondInUse()
{
	const float Override = CVarHellhoundHellrushSpeed.GetValueOnAnyThread();
	return Override > 0.0f ? Override : HellrushSpeedCmPerSecond;
}

TArray<FCataclysmEnemyAbility>
ACataclysmHellhoundCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility Hellrush;
	Hellrush.Name = TEXT("Hellrush");

	// NOT AT SOMETHING IT COULD SIMPLY WALK TO. A charge covering less ground
	// than the creature could walk during its own wind-up is strictly worse than
	// not winding up at all. The header holds the derivation in a static_assert
	// beside the constant, so the walk speed and the wind-up cannot move without
	// moving this.
	Hellrush.MinRangeCm = HellrushMinimumRangeCm;
	Hellrush.MaxRangeCm = HellrushRangeCm;

	// READ THROUGH THE OVERRIDE RATHER THAN OFF THE CONSTANT. This array is
	// rebuilt every time the brain asks, so a console variable set mid-fight
	// takes effect on the next thinking pass rather than needing a restart.
	Hellrush.CooldownSeconds = HellrushCooldownSecondsInUse();
	Hellrush.WindUpSeconds = HellrushWindUpSeconds;

	// A LANE, DRAWN FROM THE SAME HALF-WIDTH THE CHARGE HITS WITH, and the same
	// half-width the fire is left along. UseEnemyAbility below passes this one
	// constant to all three, so the corridor the player sees is the corridor
	// that hurts and the corridor that goes on burning.
	Hellrush.DamagePercent = HellrushDamagePercent;
	Hellrush.Shape = ECataclysmSkillShape::Movement;
	Hellrush.MarkerRadiusCm = HellrushRadiusCm;

	return {Hellrush};
}

void ACataclysmHellhoundCharacter::UseEnemyAbility(int32 Index,
												   AActor* /*Target*/,
												   const FVector& AimedAt)
{
	if (Index != HellrushAbility || !GetWorld())
	{
		return;
	}

	// WHERE IT STARTS FROM IS READ BEFORE IT MOVES, because the lane of fire is
	// left from here to there and BeginCharge starts the creature travelling.
	const FVector From = GetActorLocation();

	// TO THE POINT THE MARKER WAS DRAWN TO, WHICH IS THE END OF THE LANE AND NOT
	// THE TARGET. `ACataclysmEnemyController::AimPointFor` returns the far end of
	// the charge for a Movement ability, so this is handed the same point the
	// lane was drawn to.
	//
	// THE TARGET IS DELIBERATELY UNUSED. The creature is committed and runs the
	// full distance whether or not anything is still there; reading the target
	// here would be the charge following the player, which is exactly what makes
	// a telegraph unwalkable.
	//
	// AND IT SHOVES WHAT IT RUNS THROUGH. The third of the three enemy abilities
	// the design names as displacing the player, and the one issue #625 could not
	// build because this creature did not exist.
	BeginCharge(AimedAt, HellrushSpeedCmPerSecondInUse(), HellrushRadiusCm,
				HellrushDamagePercent, HellrushKnockbackCm);

	// AND THE LANE BURNS BEHIND IT.
	//
	// LAID ALONG THE WHOLE RUN RATHER THAN LEFT WHERE IT STOPS. The design says
	// the creature leaves "that lane on fire", and a patch at the far end would
	// be a different ability -- the one the player's Infernal Plunge has.
	//
	// FROM WHERE IT STARTED TO WHERE IT IS AIMED, which is not necessarily where
	// it ends up: a charge into a wall stops at the wall. The fire is laid now
	// rather than on arrival because the creature is still at the near end, and
	// because a lane that appeared only after the charge finished would burn
	// nobody who was standing in it during the run.
	//
	// AND IT BURNS THE PLAYER AND NOBODY ON THIS CREATURE'S OWN SIDE. It burned
	// other demons and the Hellhound itself until 2026-08-20, through
	// `GroundHitsAllies=1` in the model, and was the one source of friendly
	// fire in the game. The project owner then set a general rule: **a creature
	// does not burn itself or its own side.** `docs/DECISIONS.md` records what
	// that cost -- the player no longer gains anything from moving along the
	// trail rather than across it -- and why it was accepted anyway.
	//
	// THE ARGUMENT IS PASSED EXPLICITLY RATHER THAN LEFT TO THE DEFAULT, which
	// is also false. Written out because this is the call site the rule was
	// written against, so a reader arriving from the design should find the
	// answer here rather than have to go and look up a default.
	//
	// PRICED ONCE, WHEN THE FIRE IS LAID, and priced off this creature's own
	// attack damage. A patch outlives the ability that left it, so reading the
	// creature's damage on every tick would make a lane keep paying for a buff
	// that has since expired. The same rule the player's ground effects follow,
	// in UCataclysmSkillTemplate::LeaveGroundAlong.
	//
	// A QUARTER OF A HIT PER SECOND FOR FOUR SECONDS is one whole hit for
	// standing in the entire lane, which is the same as being run over once.
	const float PerSecond =
		UCataclysmSkillEffects::WeaponDamageOf(
			UCataclysmTargeting::AbilitySystemOf(this))
		* HellrushGroundPercent / 100.0f;

	LastLaneLeftBurning = ACataclysmGroundZone::SpawnAlong(
		this, From, AimedAt, HellrushGroundRadiusCm, HellrushGroundSeconds,
		PerSecond, /*bBurnsEveryone=*/false);
}

void ACataclysmHellhoundCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor*)
{
	if (Index != HellrushAbility)
	{
		return;
	}

	// IT GATHERS ITSELF WHILE THE LANE IS ON THE FLOOR and leaves at the end of it, and the movement was made as long as that. Under it
	// the charge's own runs already, begun so that it comes to its beginning then: nothing else is seen between the two.
	const float Round = RushAnimation ? RushAnimation->GetPlayLength() : 0.0f;
	PlayOneShot(HellrushAnimation.Get(), HellrushWindUpSeconds, RushAnimation,
				Round > 0.0f ? Round - FMath::Fmod(HellrushWindUpSeconds, Round) : 0.0f, /*BlendOutSeconds=*/0.0f);
}

float ACataclysmHellhoundCharacter::DesignedSecondsBetweenAttacks() const
{
	return AttackIntervalSecondsInUse();
}

void ACataclysmHellhoundCharacter::AttackTarget(AActor* Target)
{
	// THE BITE STARTS NOW AND ITS DAMAGE WAITS FOR THE TEETH TO MEET. Issue #783. Without the files it waits as long.
	LastPlayedRate = 0.0f;
	PlayMaulAnimation();
	StrikeWhenTheSwingConnects(
		Target, BasicAttackStrikeDelaySeconds(MaulStrikeSeconds, LastPlayedRate));
}

void ACataclysmHellhoundCharacter::PlayMaulAnimation()
{
	// LEFT AND RIGHT IN TURN. Each is a whole bite that ends where it began, and it stands as it does it.
	const int32 Side = bBitesLeft ? 0 : 1;
	bBitesLeft = !bBitesLeft;
	PlayOneShot(MaulAnimations.IsValidIndex(Side) ? MaulAnimations[Side].Get() : nullptr, AttackIntervalSecondsInUse(), IdleAnimation);
}

float ACataclysmHellhoundCharacter::JogPlayRate()
{
	// THE RATIO OF WHAT IT MOVES AT TO WHAT THE CLIP WAS MADE FOR, which is 1: its gallop was made for its speed.
	return FMath::Clamp(DesignedChaseSpeedCmPerSecond / AuthoredJogSpeedCmPerSecond, MinimumPlayRate, MaximumPlayRate);
}

UAnimSequence* ACataclysmHellhoundCharacter::LoopNow(float& PlayRate) const
{
	PlayRate = 1.0f;
	const float Goes = GetVelocity().Size2D();
	const auto At = [this, &PlayRate](float Speed, float MadeFor)
	{
		PlayRate = StepRateAtItsSize(Speed / MadeFor, MinimumPlayRate, MaximumPlayRate);
	};
	if (IsCharging())
	{
		At(Goes, FCataclysmHellhoundBodies::RushCmPerSecond);
		return RushAnimation;
	}
	if (Goes <= WalkingThresholdCmPerSecond)
	{
		return IdleAnimation;
	}
	// BY THE SPEED IT MAY GO and not by how fast it goes in this frame, or it would change its gait at every start and stop.
	const float May = GetCharacterMovement() ? GetCharacterMovement()->MaxWalkSpeed : DesignedChaseSpeedCmPerSecond;
	FVector FledFrom;
	if (AfraidAnimation && UCataclysmFear::FleeSourceOf(this, FledFrom))
	{
		At(May, FCataclysmHellhoundBodies::RunCmPerSecond);
		return AfraidAnimation;
	}
	if (May <= ProwlsUpToCmPerSecond)
	{
		At(May, FCataclysmHellhoundBodies::ProwlCmPerSecond);
		return ProwlAnimation;
	}
	At(May, FCataclysmHellhoundBodies::RunCmPerSecond);
	return JogAnimation;
}

bool ACataclysmHellhoundCharacter::ShowItHeld()
{
	if (!bDressed)
	{
		return false;
	}
	const bool bWas = Held.IsShown();
	const bool bIs = Held.Show(*this, IdleAnimation, IsPlayingAOneShot(),
		[this](UAnimSequence* Once, UAnimSequence* Loop, float WithinSeconds) { PlayOneShot(Once, WithinSeconds, Loop); });
	if (bWas && !bIs)
	{
		CurrentLoopingAnimation = nullptr;
	}
	return bIs;
}

void ACataclysmHellhoundCharacter::UpdateLoopingAnimation()
{
	// THE GRAPH OWNS THE MESH WHEN THERE IS ONE. Two things setting the same
	// component's animation would fight, and the graph is the better of the two
	// because it can blend. This whole function is the fallback for not having
	// one.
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

	UCataclysmCreatureAnimInstance* const Plays = UCataclysmCreatureAnimInstance::On(MeshComponent);
	const bool bCharges = IsCharging();
	const bool bChargeEnded = bWasCharging && !bCharges;
	bWasCharging = bCharges;

	if (ShowItHeld())
	{
		if (Plays)
		{
			Plays->bBendsIntoCurves = false;
		}
		return;
	}

	float PlayRate = 1.0f;
	UAnimSequence* const Wanted = LoopNow(PlayRate);

	// AT THE END OF ITS LANE IT BRAKES, and shakes itself, unless it has something else to do at once.
	if (bChargeEnded && RushEndAnimation)
	{
		PlayOneShot(RushEndAnimation, 0.0f, IdleAnimation);
	}
	else if (IsPlayingAOneShot() && RushEndAnimation && LastPlayedAnimation == RushEndAnimation && Wanted != IdleAnimation)
	{
		UCataclysmCreatureAnimInstance::StopOneShots(MeshComponent);
		OneShotEndsAtSeconds = 0.0f;
	}

	// A ONE-SHOT KEEPS THE MESH UNTIL IT ENDS. Its end is recorded rather than
	// asked of the component, because a single-node instance reports its own
	// position and not whether the caller considers it finished. A CHARGE THAT HAS BEGUN is not kept waiting by its warning.
	if (World->GetTimeSeconds() < OneShotEndsAtSeconds && !bCharges)
	{
		if (Plays)
		{
			Plays->bBendsIntoCurves = false;
		}
		return;
	}

	if (!Wanted)
	{
		return;
	}
	if (Plays)
	{
		Plays->bBendsIntoCurves = Wanted != IdleAnimation;
	}

	// ONLY ON A CHANGE. PlayLoop starts the clip from its beginning, so
	// calling it every frame would freeze the creature on the first pose of
	// whichever loop it is in. The rate follows whatever hastens or slows it.
	if (Wanted == CurrentLoopingAnimation)
	{
		if (!FMath::IsNearlyEqual(UCataclysmCreatureAnimInstance::LoopPlayRate(MeshComponent), PlayRate, 0.001f))
		{
			UCataclysmCreatureAnimInstance::SetLoopPlayRate(MeshComponent, PlayRate);
		}
		return;
	}
	CurrentLoopingAnimation = Wanted;
	UCataclysmCreatureAnimInstance::PlayLoop(MeshComponent, Wanted, /*bLooping=*/true, PlayRate);
}

float ACataclysmHellhoundCharacter::PlayOneShot(UAnimSequence* Animation,
											   float HoldSeconds, UAnimSequence* Under,
											   float UnderStartsAt, float BlendOutSeconds)
{
	// WHATEVER PLAYS NEXT REPLACES A FLINCH, so the flinch is over. Issue #745, ruled 2026-11-02 (a).
	ForgetFlinch();

	LastPlayedAnimation = Animation;
	LastPlayedRate = 0.0f;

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

	// NEVER SLOWER THAN AUTHORED, ONLY FASTER, AND ONLY WHEN IT MUST BE. The
	// same rule the Brute and the Abyssal Warden use, for the reason recorded
	// there: stretching a short clip across a long window was tried and read as
	// slow motion. A clip shorter than its window holds its last pose instead.
	//
	// NOTHING HERE NEEDS IT TODAY but falling and getting up again within a short knockdown (`FCataclysmHeldMovements`).
	// No window asked for means play it at its authored speed for as long as it
	// is.
	const float Hold = HoldSeconds > 0.0f ? HoldSeconds : Length;
	const float Rate = FMath::Clamp(FMath::Max(1.0f, Length / Hold),
									MinimumPlayRate, MaximumPlayRate);

	// WHAT IS SEEN AS IT ENDS runs under it from now on: the loop of before would be a gallop under the bite of a hound that has stopped.
	if (Under)
	{
		UCataclysmCreatureAnimInstance::PlayLoop(MeshComponent, Under, /*bLooping=*/true, 1.0f, UnderStartsAt);
	}

	// INTO THE SLOT OVER THE LOOP, through `UCataclysmCreatureAnimInstance`, issue #2976. Without the files nothing plays. A head that is
	// still thrown aside by a blow as it ran is let go.
	UCataclysmCreatureAnimInstance::StopJolt(MeshComponent);
	constexpr float BlendInSeconds = 0.1f;
	const float Seconds = UCataclysmCreatureAnimInstance::PlayOneShot(MeshComponent, Animation, Rate, BlendInSeconds, BlendOutSeconds);
	if (Seconds <= 0.0f)
	{
		return 0.0f;
	}

	// RECORDED, because the bite's damage is timed off it once its strike is
	// measured. Issue #783.
	LastPlayedRate = Rate;

	// AND ITS END RECORDED, which `UpdateLoopingAnimation` and `IsPlayingAOneShot` read.
	if (const UWorld* World = GetWorld())
	{
		OneShotEndsAtSeconds = World->GetTimeSeconds() + Seconds;
	}

	// THE LOOP UNDER IT IS THE ONE THAT PLAYS NOW, or it is chosen again afterwards. UpdateLoopingAnimation only acts on a change.
	CurrentLoopingAnimation = Under;

	return Seconds;
}

bool ACataclysmHellhoundCharacter::IsPlayingAOneShot() const
{
	// THE RECORD `UpdateLoopingAnimation` ALREADY READS. Issue #745.
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < OneShotEndsAtSeconds;
}

float ACataclysmHellhoundCharacter::PlayFlinchClip(UAnimSequence* Clip)
{
	// ONE THAT RUNS RUNS ON: only its neck and head are thrown aside, or its legs would stand still over the floor for as long.
	if (GetVelocity().Size2D() > WalkingThresholdCmPerSecond)
	{
		LastPlayedAnimation = Clip;
		return UCataclysmCreatureAnimInstance::JoltOver(GetMesh(), Clip, FName(TEXT("neck_1")));
	}
	return PlayOneShot(Clip);
}

void ACataclysmHellhoundCharacter::NameItsHitReactions(int32 ForBody)
{
	const auto Named = [ForBody](const TCHAR* Movement) { return FCataclysmHellhoundBodies::ClipName(Movement, ForBody); };
	SetHitReactionClipsIn(FCataclysmHellhoundBodies::ClipFolder, *Named(TEXT("Struck_Front")), *Named(TEXT("Struck_Back")),
						  *Named(TEXT("Struck_Left")), *Named(TEXT("Struck_Right")));
}

void ACataclysmHellhoundCharacter::ChooseItsBody(int32 Which)
{
	WhichBody = FCataclysmHellhoundBodies::BodyFor(Which);
	NameItsHitReactions(WhichBody);
}

void ACataclysmHellhoundCharacter::LoadItsClips()
{
	const auto Load = [this](const TCHAR* Movement)
	{
		return Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(FCataclysmHellhoundBodies::ClipFolder,
															 *FCataclysmHellhoundBodies::ClipName(Movement, WhichBody))).TryLoad());
	};
	IdleAnimation = Load(TEXT("Wait"));
	JogAnimation = Load(TEXT("Run"));
	ProwlAnimation = Load(TEXT("Prowl"));
	NoticesAnimation = Load(TEXT("Notices"));
	AfraidAnimation = Load(TEXT("Afraid"));
	MaulAnimations = {Load(TEXT("Bite_Left")), Load(TEXT("Bite_Right"))};
	HellrushAnimation = Load(TEXT("Rush_WindUp"));
	RushAnimation = Load(TEXT("Rush"));
	RushEndAnimation = Load(TEXT("Rush_End"));
	Held.Stun = Load(TEXT("Stun"));
	Held.Stunned = Load(TEXT("Stunned"));
	Held.Fall = Load(TEXT("Fall"));
	Held.Down = Load(TEXT("Down"));
	Held.GetUp = Load(TEXT("GetUp"));
	DeathGoesOn = Load(TEXT("Death_GoesOn"));
	DeathThrown = Load(TEXT("Death_Thrown"));
	DeathBurnsOut = Load(TEXT("Death_BurnsOut"));
	DeathAnimations = {DeathGoesOn, DeathThrown, DeathBurnsOut};
	LoadHitReactionClips();
}

float ACataclysmHellhoundCharacter::SeenHeightCm() const
{
	return bDressed ? FCataclysmHellhoundBodies::TallCm : 0.0f;
}

void ACataclysmHellhoundCharacter::HandleDeath()
{
	// ONE KILLED AS IT RUNS falls in the run, over its forelegs; one that stood is thrown or burns out. Asked before the death stops it.
	if (GetVelocity().Size2D() > ProwlsUpToCmPerSecond)
	{
		DeathAnimations = {DeathGoesOn};
	}
	else
	{
		DeathAnimations = {DeathThrown, DeathBurnsOut};
	}
	Super::HandleDeath();
	if (!bDressed || !GetMesh() || !UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	if (UCataclysmCreatureAnimInstance* const Plays = UCataclysmCreatureAnimInstance::On(GetMesh()))
	{
		Plays->bBendsIntoCurves = false;
	}
	// ITS FIRE GOES OUT over the movement it dies with. The material counts from this moment, for nothing of a dead creature runs.
	if (DiedWith)
	{
		FCataclysmMinionBodies::ItsGlowGoesOut(*GetMesh(), DiedWith == DeathBurnsOut ? FCataclysmHellhoundBodies::BurnsOutInSeconds
																					 : FCataclysmHellhoundBodies::GoesDarkInSeconds);
	}
}

bool ACataclysmHellhoundCharacter::ResolveBody(bool bIncludeAnimation)
{
	// EACH HOUND THE NEXT OF THE FOUR, so that a pack is of different ones. One that has its body, after a load too, keeps it.
	static int32 Number = 0;
	ChooseItsBody(WhichBody == INDEX_NONE ? Number++ : WhichBody);

	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!MeshComponent)
	{
		return false;
	}

	const FString Path = FCataclysmHellhoundBodies::MeshPath(WhichBody);
	USkeletalMesh* const Worn = Cast<USkeletalMesh>(CataclysmArtLookup::TryLoad(*Path));
	if (!Worn)
	{
		UE_CLOG(CataclysmArtLookup::FirstTimeMissing(FCataclysmHellhoundBodies::Folder), LogCataclysm, Warning,
			TEXT("Hellhound body not found at %s, so it is keeping the placeholder cylinder. Its files are made by "
				 "tools/models/hound_models.py and brought in by tools/models/hound_import.py."),
			*Path);
		return false;
	}
	bDressed = true;

	MeshComponent->SetSkeletalMesh(Worn);

	// PAWS ON THE CAPSULE'S BOTTOM, AND SET BACK. The mesh's origin is on the floor between the paws and the capsule's is its centre, so
	// the mesh drops by the half-height; the body faces +Y in its file while the actor faces +X.
	MeshComponent->SetRelativeLocationAndRotation(
		FVector(-FCataclysmHellhoundBodies::SetBackCm, 0.0f, -HellhoundCapsuleHalfHeight),
		FRotator(0.0f, -90.0f, 0.0f));

	if (UMaterialInterface* const Paint = MeshComponent->GetMaterial(0))
	{
		Paint->GetScalarParameterValue(FName(FCataclysmHellhoundBodies::GlowNumber), GlowAtRest);
	}

	if (bIncludeAnimation)
	{
		LoadItsClips();
		if (UCataclysmCreatureAnimInstance* const Plays = UCataclysmCreatureAnimInstance::UseOn(MeshComponent))
		{
			Plays->LoopBlendSeconds = FCataclysmHellhoundBodies::BlendSeconds;
		}
		if (!IdleAnimation || !JogAnimation || !ProwlAnimation || !RushAnimation || !MaulAnimations[0] || !MaulAnimations[1])
		{
			UE_LOG(LogCataclysm, Warning,
				TEXT("Hellhound movements missing for the %s body: it will fight with nothing to show for it."),
				FCataclysmHellhoundBodies::Kinds[WhichBody]);
		}
	}

	// OTHERWISE THE CYLINDER SITS INSIDE THE CREATURE.
	// `test_every_dressed_enemy_hides_its_placeholder_cylinder` refuses a
	// dressed enemy that does not do this.
	if (PlaceholderBody)
	{
		PlaceholderBody->SetVisibility(false);
	}

	UE_LOG(LogCataclysm, Verbose, TEXT("Hellhound is wearing %s."), *Path);
	return true;
}
