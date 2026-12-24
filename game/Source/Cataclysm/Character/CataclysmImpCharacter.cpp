// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmImpCharacter.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystemComponent.h"
#include "Cataclysm.h"
#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmImpBodies.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/SoftObjectPath.h"
#include "Empire/CataclysmSeedMix.h"

const TCHAR* ACataclysmImpCharacter::RendAnimationNames[RendAnimationCount] = {
	TEXT("Swipe_1"),
	TEXT("Swipe_2"),
	TEXT("Swipe_2"),
	TEXT("Swipe_2"),
	TEXT("Swipe_3"),
};

const TCHAR* ACataclysmImpCharacter::DeathAnimationNames[DeathAnimationCount] = {
	TEXT("Death_BurntOut"),
	TEXT("Death_Thrown"),
	TEXT("Death_Crawls"),
};

/**
 * Seconds between claw swipes, for tuning one while playing.
 *
 * THE SAME SHAPE THE OTHER CREATURES' OVERRIDES HAVE, and for the same reason:
 * a figure the design left to play cannot be tuned by rebuilding.
 */
static TAutoConsoleVariable<float> CVarImpAttackInterval(
	TEXT("Cataclysm.Imp.AttackInterval"),
	0.0f,
	TEXT("Seconds between the Imp's claw swipes. 0 uses its designed 0.9. Do "
		 "NOT go below 0.8: each swipe is 0.8 s long and is not rate-scaled, "
		 "so a shorter interval starts a swipe that has not finished. Remember "
		 "that a pack is ten, so this figure is multiplied by ten."),
	ECVF_Default);

ACataclysmImpCharacter::ACataclysmImpCharacter()
{
	// UpdateLoopingAnimation RUNS FROM Tick and is what returns the mesh to a
	// resting pose after a swipe and what puts the walk on while it moves.
	PrimaryActorTick.bCanEverTick = true;

	// WHICH ROW OF game/Data/EnemyArchetypes.csv THIS CREATURE IS. It is what
	// lets the panel that describes the creature under the cursor call it an
	// Imp. Nothing reads its stats out of that row yet.
	ArchetypeRow = TEXT("Imp");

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
	NoticeRadiusCm = ImpNoticeRadiusCm;

	GetCapsuleComponent()->InitCapsuleSize(ImpCapsuleRadius,
										   ImpCapsuleHalfHeight);

	// NEITHER OF THESE IS SET BY ACataclysmEnemyCharacter. An enemy that does
	// not set MaxWalkSpeed here moves at Unreal's default 600 cm/s, which for
	// this creature would be a silent SLOWING, since it is designed at 650, and
	// would put it back inside the speed a player can walk away from.
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate =
		FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);
}

void ACataclysmImpCharacter::BeginPlay()
{
	Super::BeginPlay();
	ResolveBody(/*bIncludeAnimation=*/true);
	// THE OTHER NINE TOO, for the next Imp wears the next body.
	FCataclysmReadyAssets::LoadAhead(FCataclysmImpBodies::Files(), /*bWait=*/false);

	// STANDING RATHER THAN THE REFERENCE POSE, from the first frame. Without
	// this the creature holds its bind pose until it first moves or swings.
	UpdateLoopingAnimation();
}

void ACataclysmImpCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateLoopingAnimation();
}

float ACataclysmImpCharacter::AttackIntervalSecondsInUse()
{
	const float Override = CVarImpAttackInterval.GetValueOnAnyThread();
	return Override > 0.0f ? Override : DesignedAttackIntervalSeconds;
}

float ACataclysmImpCharacter::DesignedSecondsBetweenAttacks() const
{
	return AttackIntervalSecondsInUse();
}

float ACataclysmImpCharacter::RendStrikeSecondsFor(int32 Index)
{
	// IN THE ORDER OF RendAnimationNames. The second and third were measured on
	// nothing and take the mean of the other three; see the header.
	static constexpr float StrikeSeconds[RendAnimationCount] = {
		RendAStrikeSeconds,
		RendUnmeasuredStrikeSeconds,
		RendUnmeasuredStrikeSeconds,
		RendDStrikeSeconds,
		RendEStrikeSeconds,
	};
	return Index >= 0 && Index < RendAnimationCount ? StrikeSeconds[Index] : 0.0f;
}

void ACataclysmImpCharacter::AttackTarget(AActor* Target)
{
	// THE SWIPE STARTS NOW AND ITS DAMAGE WAITS FOR IT TO CONNECT. Issue #783.
	// This used to deal the damage first and start the clip second, so the
	// player was hurt a quarter of a second before the claw arrived -- closer
	// to the previous swipe's landing than to this one's.
	const int32 Drawn = PlayRendAnimation();
	StrikeWhenTheSwingConnects(
		Target, BasicAttackStrikeDelaySeconds(RendStrikeSecondsFor(Drawn),
											  LastPlayedRate));
}

int32 ACataclysmImpCharacter::PlayRendAnimation()
{
	// NOTHING PLAYED YET, so a swipe with no art reads as the authored speed.
	LastPlayedRate = 0.0f;

	// DRAWN FROM THE FIVE NAMES, NOT FROM THE CLIPS LOADED. The two are the same
	// five whenever the art is here -- `ResolveBody` keeps a null entry rather
	// than skipping it -- so the draw is unchanged in play; and without the art
	// a swipe is still drawn, because which swipe it is decides when its damage
	// lands. Issue #783.
	//
	// ITS OWN STREAM, seeded from this creature and the moment it swung, so ten
	// Imps swinging in the same frame do not all draw the same clip. Salted with
	// RendDrawSalt so it is not the stream the death draw or the drop roll uses:
	// two draws seeded identically agree with each other, which would tie a
	// creature's last swipe to the way it falls over.
	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;
	// Its identity, the draw's salt and the clock, through the mix: issue #2749's placement seeding slice; until it this was their XOR, so creatures made or killed together, with neighbouring identities and one clock, drew related rolls.
	FRandomStream Stream(CataclysmSeedMix::Mix(static_cast<int32>(GetUniqueID()), RendDrawSalt,
		static_cast<int32>(Now * 1000.0f)));

	const int32 Index = Stream.RandRange(0, RendAnimationCount - 1);
	LastRendDrawn = Index;
	if (!RendAnimations.IsValidIndex(Index))
	{
		return Index;
	}

	// ONE CLIP DRAWN FROM FIVE, NOT A SEQUENCE. The Abyssal Warden's basic
	// attack is a left swing, a right swing and a recovery played in order,
	// because its swing clips end 151 cm away from its idle. These five are
	// each a whole swipe that returns where it started, so any of them can
	// follow any other.
	PlayOneShot(RendAnimations[Index].Get(), AttackIntervalSecondsInUse());
	return Index;
}

float ACataclysmImpCharacter::JogPlayRate()
{
	// THE CLIP'S AUTHORED SPEED AT THE SIZE THE MESH IS WORN. A mesh scaled to
	// half its authored size takes half the stride, so its planted foot travels
	// backwards at half the speed and the clip needs twice the rate to keep up
	// with the same body. That factor is one today and the arithmetic is written
	// out anyway, so that a change of either number is not forgotten here.
	const float AuthoredAtThisSize =
		AuthoredJogSpeedCmPerSecond * ImpMeshScale;
	if (AuthoredAtThisSize <= 0.0f)
	{
		return 1.0f;
	}

	// THE RATIO OF WHAT IT MOVES AT TO WHAT THE CLIP CARRIES IT AT. A planted
	// foot travels backwards at the clip's authored speed; the body travels
	// forwards at the designed speed; playing at the ratio makes the two cancel
	// and the foot stay put.
	//
	// FOR THIS CREATURE THAT IS 1: its run was made for its speed.
	return FMath::Clamp(DesignedWalkSpeedCmPerSecond / AuthoredAtThisSize,
						MinimumPlayRate, MaximumPlayRate);
}

bool ACataclysmImpCharacter::ShowItHeld()
{
	if (!bDressed)
	{
		return false;
	}
	const bool bDown = UCataclysmSkillEffects::IsKnockedDown(this);
	const EHeld Now = bDown ? EHeld::Down : UCataclysmSkillEffects::IsStunned(this) ? EHeld::Stunned : EHeld::Not;
	USkeletalMeshComponent* const Figure = GetMesh();
	const auto Begin = [this, Figure](EHeld What, UAnimSequence* First, UAnimSequence* Loop)
	{
		Held = What;
		// THE LOOP LIES READY UNDER THE MOVEMENT THAT LEADS TO IT, so nothing else is seen as that one ends.
		UCataclysmCreatureAnimInstance::PlayLoop(Figure, Loop, /*bLooping=*/true);
		PlayOneShot(First);
		CurrentLoopingAnimation = Loop;
	};
	if (Now == EHeld::Not)
	{
		if (Held != EHeld::Not)
		{
			Held = EHeld::Not;
			CurrentLoopingAnimation = nullptr;
		}
		return false;
	}
	if (Now == EHeld::Stunned)
	{
		if (Held != EHeld::Stunned)
		{
			Begin(EHeld::Stunned, StunClip, StunnedClip);
		}
		return true;
	}

	// IT GETS UP BEFORE THE RULE LETS IT GO, so that it stands when it may act again. Kept down longer, it falls once more.
	float Left = 0.0f;
	if (const UAbilitySystemComponent* const Its = GetAbilitySystemComponent())
	{
		for (const float Each : Its->GetActiveEffectsTimeRemaining(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(
				 FGameplayTagContainer(UCataclysmSkillEffects::KnockedDownTag()))))
		{
			Left = FMath::Max(Left, Each);
		}
	}
	const float GettingUp = GetUpClip ? GetUpClip->GetPlayLength() : 0.0f;
	const bool bFalls = Held == EHeld::Down && GetWorld() && GetWorld()->GetTimeSeconds() < OneShotEndsAtSeconds;
	if (Held != EHeld::Down && Held != EHeld::GetsUp)
	{
		Begin(EHeld::Down, FallClip, DownClip);
	}
	else if (Held == EHeld::GetsUp && Left > GettingUp + 0.1f)
	{
		Begin(EHeld::Down, FallClip, DownClip);
	}
	else if (Held == EHeld::Down && !bFalls && Left > 0.0f && Left <= GettingUp)
	{
		Begin(EHeld::GetsUp, GetUpClip, IdleAnimation);
	}
	return true;
}

void ACataclysmImpCharacter::UpdateLoopingAnimation()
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

	if (ShowItHeld())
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

	const bool bWalking = GetVelocity().Size2D() > WalkingThresholdCmPerSecond;
	UAnimSequence* Wanted = bWalking ? JogAnimation.Get() : IdleAnimation.Get();
	FVector FledFrom;
	if (bWalking && AfraidClip && UCataclysmFear::FleeSourceOf(this, FledFrom))
	{
		Wanted = AfraidClip;
	}

	if (!Wanted)
	{
		return;
	}

	// ONLY ON A CHANGE. PlayAnimation restarts the clip from the beginning, so
	// calling it every frame would freeze the creature on the first pose of
	// whichever loop it is in.
	if (Wanted == CurrentLoopingAnimation)
	{
		// A COMMANDED CREATURE'S SPEED FOLLOWS ITS COMMANDER'S WHILE IT JOGS, so the rate is put right on the clip
		// already playing; `SetPlayRate` does not restart it. A creature nobody commands is left alone, as before.
		// Issue #2793. AND A CHARGE'S SPEED WHILE ONE RUNS, issue #2809.
		if (bWalking && (bWalkSpeedFollowsACommander || IsCharging()))
		{
			UCataclysmCreatureAnimInstance::SetLoopPlayRate(
				MeshComponent, JogPlayRateAtItsWalkingSpeed(JogPlayRate(), DesignedWalkSpeedCmPerSecond, MinimumPlayRate,
															MaximumPlayRate));
		}
		return;
	}

	CurrentLoopingAnimation = Wanted;
	// AT THE RATE FOR THE SPEED IT WALKS AT, which is its designed speed unless something commands it. Issue #2793.
	UCataclysmCreatureAnimInstance::PlayLoop(
		MeshComponent, Wanted, /*bLooping=*/true,
		bWalking ? JogPlayRateAtItsWalkingSpeed(JogPlayRate(), DesignedWalkSpeedCmPerSecond, MinimumPlayRate,
												MaximumPlayRate)
				 : 1.0f);
}

float ACataclysmImpCharacter::PlayOneShot(UAnimSequence* Animation,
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

	// NEVER SLOWER THAN AUTHORED, ONLY FASTER, AND ONLY WHEN IT MUST BE. The
	// same rule every other creature here uses, for the reason recorded there:
	// stretching a short clip across a long window was tried and read as slow
	// motion. A clip shorter than its window holds its last pose instead.
	//
	// NOTHING HERE NEEDS IT TODAY. A swipe is 0.8 seconds inside an 0.9 second
	// interval, so the rate is 1. This exists so that replacing a clip cannot
	// silently start a movement the creature does not finish.
	const float Hold = HoldSeconds > 0.0f ? HoldSeconds : Length;
	const float Rate = FMath::Clamp(FMath::Max(1.0f, Length / Hold),
									MinimumPlayRate, MaximumPlayRate);

	// INTO THE SLOT OVER THE LOOP, through `UCataclysmCreatureAnimInstance`: a swipe blends over the idle or the jog,
	// and a hit reaction, which is an additive clip, is added to it. Issue #2976. Without the art there is no instance
	// and no clip, and nothing plays.
	const float Seconds = UCataclysmCreatureAnimInstance::PlayOneShot(MeshComponent, Animation, Rate);
	if (Seconds <= 0.0f)
	{
		return 0.0f;
	}
	LastPlayedRate = Rate;

	// AND ITS END RECORDED, which `UpdateLoopingAnimation` and `IsPlayingAOneShot` read. The loop plays on under the
	// slot, so nothing is owed back to the mesh; the record still says when the one-shot is over.
	if (const UWorld* World = GetWorld())
	{
		OneShotEndsAtSeconds = World->GetTimeSeconds() + Seconds;
	}

	// CLEARED SO THE LOOP IS CHOSEN AGAIN AFTERWARDS, which restarts it. With the loop playing on under the slot this
	// is no longer needed to put the mesh back, and it is kept so the loop chosen after a one-shot is still the one
	// the creature's speed asks for at that moment.
	CurrentLoopingAnimation = nullptr;

	return Seconds;
}

bool ACataclysmImpCharacter::IsPlayingAOneShot() const
{
	// THE RECORD `UpdateLoopingAnimation` ALREADY READS. Issue #745.
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < OneShotEndsAtSeconds;
}

float ACataclysmImpCharacter::PlayFlinchClip(UAnimSequence* Clip)
{
	// AT ITS AUTHORED SPEED, and `UpdateLoopingAnimation` puts the walk or the idle back when it ends. Issue #745.
	return PlayOneShot(Clip);
}

void ACataclysmImpCharacter::NameItsHitReactions(int32 ForBody)
{
	const auto Named = [ForBody](const TCHAR* Movement) { return FCataclysmImpBodies::ClipName(Movement, ForBody); };
	SetHitReactionClipsIn(FCataclysmImpBodies::ClipFolder, *Named(TEXT("Struck_Front")), *Named(TEXT("Struck_Back")),
						  *Named(TEXT("Struck_Left")), *Named(TEXT("Struck_Right")));
}

void ACataclysmImpCharacter::ChooseItsBody(int32 Which)
{
	Body = FCataclysmImpBodies::BodyFor(Which);
	NameItsHitReactions(Body);
}

void ACataclysmImpCharacter::LoadItsClips()
{
	const auto Load = [this](const TCHAR* Movement)
	{
		return Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(FCataclysmImpBodies::ClipFolder,
															 *FCataclysmImpBodies::ClipName(Movement, Body))).TryLoad());
	};
	IdleAnimation = Load(TEXT("Wait"));
	JogAnimation = Load(TEXT("Run"));
	// A NULL ENTRY IS KEPT, for the reason ACataclysmEnemyCharacter::PlayDeathAnimation gives: dropping one would change how many
	// there are and therefore which one is drawn.
	RendAnimations.Reset();
	for (const TCHAR* const Movement : RendAnimationNames)
	{
		RendAnimations.Add(Load(Movement));
	}
	DeathAnimations.Reset();
	for (const TCHAR* const Movement : DeathAnimationNames)
	{
		DeathAnimations.Add(Load(Movement));
	}
	AfraidClip = Load(TEXT("Afraid"));
	StunClip = Load(TEXT("Stun"));
	StunnedClip = Load(TEXT("Stunned"));
	FallClip = Load(TEXT("Fall"));
	DownClip = Load(TEXT("Down"));
	GetUpClip = Load(TEXT("GetUp"));
	// AND THE FOUR HIT REACTIONS, the same way. Issue #745.
	LoadHitReactionClips();
}

float ACataclysmImpCharacter::SeenHeightCm() const
{
	return bDressed ? FCataclysmImpBodies::TallCm * ImpMeshScale : 0.0f;
}

void ACataclysmImpCharacter::HandleDeath()
{
	Super::HandleDeath();
	const UWorld* const World = GetWorld();
	if (!bDressed || !World || !GetMesh() || !UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	// ITS COALS GO DARK over the movement it dies with. The material counts from this moment, for nothing of a dead creature runs.
	if (DiedWith)
	{
		FCataclysmMinionBodies::TellTheMaterials(*GetMesh(), FCataclysmImpBodies::BurnsOutInNumber, DiedWith->GetPlayLength());
	}
	FCataclysmMinionBodies::TellTheMaterials(*GetMesh(), FCataclysmMinionBodies::FallsAtNumber, World->GetTimeSeconds());
}

bool ACataclysmImpCharacter::ResolveBody(bool bIncludeAnimation)
{
	// EACH IMP THE NEXT OF THE TEN, so that a pack is ten different ones.
	if (Body == INDEX_NONE)
	{
		static int32 Number = 0;
		ChooseItsBody(Number++);
	}

	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!MeshComponent)
	{
		return false;
	}

	const FString Path = FCataclysmImpBodies::MeshPath(Body);
	USkeletalMesh* const Worn = Cast<USkeletalMesh>(CataclysmArtLookup::TryLoad(*Path));
	if (!Worn)
	{
		UE_CLOG(CataclysmArtLookup::FirstTimeMissing(FCataclysmImpBodies::Folder), LogCataclysm, Warning,
			TEXT("Imp body not found at %s, so it is keeping the placeholder cylinder. Its files are made by "
				 "tools/models/imp_models.py and brought in by tools/models/imp_import.py."),
			*Path);
		return false;
	}
	bDressed = true;

	MeshComponent->SetSkeletalMesh(Worn);
	MeshComponent->SetRelativeScale3D(FVector(ImpMeshScale));

	// FEET ON THE CAPSULE BOTTOM, AND THE ENGINE'S YAW. The mesh's origin is at the feet and the capsule's origin is its centre, so
	// the mesh drops by the half-height; the body faces +Y in its file while the actor faces +X.
	MeshComponent->SetRelativeLocationAndRotation(
		FVector(0.0f, 0.0f, -ImpCapsuleHalfHeight * ImpMeshScale),
		FRotator(0.0f, -90.0f, 0.0f));

	if (bIncludeAnimation)
	{
		LoadItsClips();

		// THROUGH `UCataclysmCreatureAnimInstance`, which blends a swipe over the loop and one loop into the next. Issue #2976.
		if (UCataclysmCreatureAnimInstance* const Plays = UCataclysmCreatureAnimInstance::UseOn(MeshComponent))
		{
			Plays->LoopBlendSeconds = FCataclysmImpBodies::BlendSeconds;
		}

		// COUNTED RATHER THAN CHECKED ONE BY ONE, because there are ten of them
		// and naming each in a warning would be a wall of text nobody reads.
		int32 SwipesFound = 0;
		for (const TObjectPtr<UAnimSequence>& Clip : RendAnimations)
		{
			SwipesFound += Clip ? 1 : 0;
		}

		if (!IdleAnimation || !JogAnimation || SwipesFound == 0)
		{
			UE_LOG(LogCataclysm, Warning,
				TEXT("Imp animations missing: idle %s, walk %s, %d of %d claw "
					 "swipes. It will fight with nothing to show for it."),
				IdleAnimation ? TEXT("found") : TEXT("MISSING"),
				JogAnimation ? TEXT("found") : TEXT("MISSING"),
				SwipesFound, RendAnimationCount);
		}
	}

	// OTHERWISE THE CYLINDER SITS INSIDE THE CREATURE.
	// `ACataclysmEnemyCharacter` creates PlaceholderBody in its constructor and
	// nothing about assigning a skeletal mesh removes it.
	// `test_every_dressed_enemy_hides_its_placeholder_cylinder` refuses a
	// dressed enemy that does not do this.
	if (PlaceholderBody)
	{
		PlaceholderBody->SetVisibility(false);
	}

	UE_LOG(LogCataclysm, Verbose, TEXT("Imp is wearing %s."), *Path);
	return true;
}
