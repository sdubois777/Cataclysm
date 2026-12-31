// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmDressedCreatureCharacter.h"
#include "Cataclysm.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmVoidBodies.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/SoftObjectPath.h"

ACataclysmDressedCreatureCharacter::ACataclysmDressedCreatureCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ACataclysmDressedCreatureCharacter::Wear(const FCataclysmVoidBody& Body, TConstArrayView<const TCHAR*> Attacks)
{
	// THE TABLE'S OWN, which lasts as long as the game.
	Worn = &Body;
	BodyMeshPath = Body.MeshPath;
	AnimationFolder = Body.AnimationFolder;
	IdleClipName = Body.Idle;
	JogClipName = Body.Walk;
	DeathClipNames = {Body.Death};
	if (Body.OtherDeath)
	{
		DeathClipNames.Add(Body.OtherDeath);
	}
	for (const TCHAR* Attack : Attacks)
	{
		const FCataclysmVoidClip* Clip = Body.ClipOf(Attack);
		AbilityClipNames.Add(Clip ? Clip->Clip : nullptr);
		AbilityReleaseSeconds.Add(Clip ? Clip->StrikeSeconds : 0.0f);
	}
	for (const FCataclysmVoidClip& Swing : Body.Swings)
	{
		SwingClipNames.Add(Swing.Clip);
		SwingStrikeSeconds.Add(Swing.StrikeSeconds);
	}
	BodyScale = Body.MeshScale;
	AuthoredJogSpeedCmPerSecond = Body.WalkSpeedCmPerSecond;
	LoopBlendSeconds = Body.LoopBlendSeconds;
	CapsuleHalfHeightCm = Body.CapsuleHalfHeightCm;
	GetCapsuleComponent()->InitCapsuleSize(Body.CapsuleRadiusCm, Body.CapsuleHalfHeightCm);
	if (Body.Struck[0])
	{
		SetHitReactionClipsIn(Body.AnimationFolder, Body.Struck[0], Body.Struck[1], Body.Struck[2], Body.Struck[3]);
	}
}

void ACataclysmDressedCreatureCharacter::BeginPlay()
{
	Super::BeginPlay();
	TArray<FString> Files;
	Files.Append(BlowEffects);
	Files.Append(BlowThings);
	Files.Append(WhoComesOutOfIt);
	for (const TCHAR* Ground : BlowGrounds)
	{
		Files.Append(ACataclysmGroundLook::FilesOf(Ground));
	}
	if (!Files.IsEmpty())
	{
		FCataclysmReadyAssets::LoadAhead(Files, /*bWait=*/false);
	}
	ResolveBody(/*bIncludeAnimation=*/true);
	UpdateLoopingAnimation();
}

void ACataclysmDressedCreatureCharacter::ThrowUp(const TCHAR* Effect, const FVector& At, double YawDegrees, float Scale)
{
	ThrownUpByItsBlow.Add({Effect, At, YawDegrees, Scale});
	DrawAnEffect(GetWorld(), Effect, At, YawDegrees, Scale);
}

void ACataclysmDressedCreatureCharacter::DrawAnEffect(UWorld* World, const TCHAR* Effect, const FVector& At, double YawDegrees, float Scale)
{
	UNiagaraSystem* const System = World ? FCataclysmReadyAssets::Get<UNiagaraSystem>(Effect) : nullptr;
	UNiagaraComponent* const Made = System
		? UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, System, At, FRotator(0.0, YawDegrees, 0.0), FVector(Scale),
														 /*bAutoDestroy=*/true, /*bAutoActivate=*/false, ENCPoolMethod::AutoRelease)
		: nullptr;
	if (!Made)
	{
		return;
	}
	if (float FloorZ = 0.0f; CataclysmEffectPlacement::FloorSurfaceUnder(World, At, FloorZ))
	{
		Made->SetVariableFloat(TEXT("Floor"), static_cast<float>(At.Z) - FloorZ);
	}
	Made->SetTranslucentSortPriority(FCataclysmEnemyVisuals::DrawnBeforeWarnings);
	Made->Activate(/*bReset=*/true);
}

void ACataclysmDressedCreatureCharacter::ThrowUpStones(const TCHAR* Ground, const FVector& At, float RadiusCm, int32 Count, float Seconds)
{
	ThrownUpByItsBlow.Add({Ground, At, 0.0, RadiusCm});
	// THE STONES ARE WAR'S, plain rock that does not glow, whoever's blow it is.
	ACataclysmGroundLook::ThrowUpChips(*this, Ground, At, RadiusCm, Count, Seconds, TEXT("War"));
}

void ACataclysmDressedCreatureCharacter::CrackTheFloor(const TCHAR* Ground, const FVector& At, float RadiusCm, float Seconds)
{
	ThrownUpByItsBlow.Add({Ground, At, 0.0, RadiusCm});
	ACataclysmGroundLook::OpenForAWhile(*this, Ground, At, RadiusCm, TEXT("War"), Seconds);
}

void ACataclysmDressedCreatureCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	StepItsOwnRules();
	DropAbandonedOwnMarkers();
	StartPendingWindUpClip();
	UpdateLoopingAnimation();
}

void ACataclysmDressedCreatureCharacter::HandleDeath()
{
	Super::HandleDeath();
	// ONLY IF IT DIED: Super refuses a creature that is nobody's target.
	if (UCataclysmSkillEffects::IsDead(this))
	{
		DismissOwnMarkers();
	}
}

UAnimSequence* ACataclysmDressedCreatureCharacter::ClipFor(int32 Index, float& OutReleaseSeconds,
														   float& OutWindUpSeconds) const
{
	OutReleaseSeconds = 0.0f;
	OutWindUpSeconds = 0.0f;
	const TArray<FCataclysmEnemyAbility> Abilities = EnemyAbilities();
	if (!Abilities.IsValidIndex(Index) || !AbilityAnimations.IsValidIndex(Index))
	{
		return nullptr;
	}
	OutReleaseSeconds = AbilityReleaseSeconds.IsValidIndex(Index) ? AbilityReleaseSeconds[Index] : 0.0f;
	OutWindUpSeconds = Abilities[Index].WindUpSeconds;
	return AbilityAnimations[Index].Get();
}

void ACataclysmDressedCreatureCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* /*Target*/)
{
	// EVERY ABILITY'S CLIP IS LINED UP SO ITS RELEASE FALLS AS THE WIND-UP ENDS, the Lich's and the Succubus's way: it
	// waits, from `Tick`, when the release comes later in the clip than the wind-up is long.
	PendingWindUpAbility = INDEX_NONE;
	float Release = 0.0f;
	float WindUp = 0.0f;
	UAnimSequence* Clip = ClipFor(Index, Release, WindUp);
	if (!Clip)
	{
		return;
	}
	if (const UWorld* World = GetWorld())
	{
		WindUpBeganAtSeconds = World->GetTimeSeconds();
		if (StrikeAlignedDelaySeconds(Release, WindUp, MinimumPlayRate, MaximumPlayRate) > 0.0f)
		{
			PendingWindUpAbility = Index;
			return;
		}
	}
	PlayWindUpClip(Index, Clip, Release, WindUp);
}

void ACataclysmDressedCreatureCharacter::StartPendingWindUpClip()
{
	if (PendingWindUpAbility == INDEX_NONE)
	{
		return;
	}
	const UWorld* World = GetWorld();
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	// AN INTERRUPTED WIND-UP STARTS NO CLIP: the brain is asked whether it is still winding this one up.
	if (!World || !Brain || Brain->WindingUpAbility != PendingWindUpAbility)
	{
		PendingWindUpAbility = INDEX_NONE;
		return;
	}
	float Release = 0.0f;
	float WindUp = 0.0f;
	UAnimSequence* Clip = ClipFor(PendingWindUpAbility, Release, WindUp);
	const float Elapsed = World->GetTimeSeconds() - WindUpBeganAtSeconds;
	if (Elapsed + UE_KINDA_SMALL_NUMBER < StrikeAlignedDelaySeconds(Release, WindUp, MinimumPlayRate, MaximumPlayRate))
	{
		return;
	}
	const int32 Index = PendingWindUpAbility;
	PendingWindUpAbility = INDEX_NONE;
	PlayWindUpClip(Index, Clip, Release, WindUp);
}

void ACataclysmDressedCreatureCharacter::PlayWindUpClip(int32 Index, UAnimSequence* Clip, float ReleaseSeconds,
														float WindUpSeconds)
{
	// A CLIP THAT ENDS WITH ITS BLOW would stand half in the loop again as the blow falls.
	const bool bEndsWithItsBlow = Clip && ReleaseSeconds > 0.0f && Clip->GetPlayLength() - ReleaseSeconds < 0.01f;
	PlayOneShotAtRate(Clip, StrikeAlignedPlayRate(ReleaseSeconds, WindUpSeconds, MinimumPlayRate, MaximumPlayRate),
					  AbilityStartSeconds.IsValidIndex(Index) ? AbilityStartSeconds[Index] : 0.0f, bEndsWithItsBlow);
}

float ACataclysmDressedCreatureCharacter::StrikeSecondsOfSwing(int32 SwingIndex) const
{
	return SwingStrikeSeconds.IsValidIndex(SwingIndex) ? SwingStrikeSeconds[SwingIndex] : 0.0f;
}

void ACataclysmDressedCreatureCharacter::PlaySwingAt(AActor* Target)
{
	// THE SWINGS IN TURN, so a creature standing at the player does not repeat one movement. WITHOUT THE ART THE TURN
	// STILL ADVANCES over the names, so the blow waits for the same swing's strike with or without the pack.
	const int32 SwingCount = SwingClipNames.Num();
	int32 Chosen = INDEX_NONE;
	UAnimSequence* Swing = nullptr;
	if (SwingCount > 0)
	{
		Chosen = NextSwing % SwingCount;
		Swing = SwingAnimations.IsValidIndex(Chosen) ? SwingAnimations[Chosen].Get() : nullptr;
		NextSwing = (Chosen + 1) % SwingCount;
	}
	// FITTED INSIDE THE INTERVAL IN USE, buffs included, so a swing never runs into the next.
	PlayOneShot(Swing, SecondsBetweenAttacks());
	// THE BLOW WAITS FOR THIS SWING'S OWN STRIKE, divided by the rate it really played at.
	StrikeWhenTheSwingConnects(Target, BasicAttackStrikeDelaySeconds(StrikeSecondsOfSwing(Chosen), LastPlayedRate));
}

void ACataclysmDressedCreatureCharacter::MarkUntilTheStrike(int32 Ability, ACataclysmTelegraphMarker* Marker)
{
	if (OwnMarkersAbility != Ability)
	{
		DismissOwnMarkers();
		OwnMarkersAbility = Ability;
	}
	if (Marker)
	{
		OwnMarkers.Add(Marker);
	}
}

void ACataclysmDressedCreatureCharacter::DismissOwnMarkers()
{
	for (const TWeakObjectPtr<ACataclysmTelegraphMarker>& Marker : OwnMarkers)
	{
		if (Marker.IsValid())
		{
			Marker->Dismiss();
		}
	}
	OwnMarkers.Reset();
	OwnMarkersAbility = INDEX_NONE;
}

void ACataclysmDressedCreatureCharacter::DropAbandonedOwnMarkers()
{
	if (OwnMarkersAbility == INDEX_NONE)
	{
		return;
	}
	// STILL WINDING THAT ONE UP, OR A BLOW OF IT STILL TO COME: keep them. Otherwise its brain gave it up -- an
	// interruption, a stun -- and a marker of an attack that never comes teaches the player to distrust markers. The
	// Psyker's rule. A death takes them away itself (`HandleDeath`), having switched off the Tick that calls this.
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	const bool bWindingItUp = Brain && Brain->WindingUpAbility == OwnMarkersAbility;
	if (bWindingItUp || StillStrikesInItsOwnMarkers())
	{
		return;
	}
	DismissOwnMarkers();
}

FVector ACataclysmDressedCreatureCharacter::FeetOf(const AActor* Actor)
{
	if (!Actor)
	{
		return FVector::ZeroVector;
	}
	// ON THE FLOOR, NOT AT THE CAPSULE'S MIDDLE, which for the player is 96 cm up: a circle drawn there floats at chest
	// height, and a creature landing there lands in the air. Issue #471's rule, for a point this class marks itself.
	const ACharacter* Character = Cast<ACharacter>(Actor);
	const float HalfHeight = Character && Character->GetCapsuleComponent()
		? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()
		: 0.0f;
	return Actor->GetActorLocation() - FVector(0.0f, 0.0f, HalfHeight);
}

bool ACataclysmDressedCreatureCharacter::WalksOutOfTheClip() const
{
	// ASKED OF THE CLIP THAT PLAYS, so a hit reaction that replaced it is left alone, as the Rift Duelist's `EndTheTwinCut`
	// leaves it. AND ONLY ONCE THE BLOW HAS LANDED, or was given up: a creature still winding up may be pushed.
	const bool bStandsForIt =
		LastPlayedAnimation && AbilitiesItStandsFor.ContainsByPredicate([this](int32 Ability)
		{
			return AbilityAnimations.IsValidIndex(Ability) && AbilityAnimations[Ability] == LastPlayedAnimation;
		});
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	// NOR WHILE ITS ATTACK GOES ON after the first blow: it does not walk then, but it may be pushed.
	return bStandsForIt && !IsChannellingItsOwnAttack() && (!Brain || Brain->WindingUpAbility == INDEX_NONE);
}

float ACataclysmDressedCreatureCharacter::DesignedJogSpeedCmPerSecond() const
{
	// ITS CLASS'S OWN, before any rule changed this one's.
	const ACataclysmDressedCreatureCharacter* AsDesigned = GetClass()->GetDefaultObject<ACataclysmDressedCreatureCharacter>();
	const UCharacterMovementComponent* Movement = AsDesigned ? AsDesigned->GetCharacterMovement() : nullptr;
	return Movement ? Movement->MaxWalkSpeed : 0.0f;
}

void ACataclysmDressedCreatureCharacter::LayALane(const AActor* Target, float LengthCm, FVector& OutFrom, FVector& OutTo) const
{
	OutFrom = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
	const FVector Ahead = GetActorForwardVector().GetSafeNormal2D();
	const FVector Way = Target ? (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D(UE_SMALL_NUMBER, Ahead) : Ahead;
	// TO THE WALL AND NOT THROUGH IT.
	OutTo = OutFrom + Way * ACataclysmDungeonFloor::FloorAlong(GetWorld(), OutFrom, Way, LengthCm);
}

float ACataclysmDressedCreatureCharacter::JogPlayRateNow() const
{
	const float DesignedSpeed = DesignedJogSpeedCmPerSecond();
	// A SMALLER BODY TAKES A SHORTER STRIDE, so its feet need a higher rate for the same ground.
	const bool bFlees = AfraidAnimation && CurrentLoopingAnimation == AfraidAnimation;
	const float Stride = (bFlees ? Worn->AfraidSpeedCmPerSecond : AuthoredJogSpeedCmPerSecond) * BodyScale;
	if (Stride <= 0.0f || DesignedSpeed <= 0.0f)
	{
		return StepRateAtItsSize(1.0f, MinimumPlayRate, MaximumPlayRate);
	}
	return JogPlayRateAtItsWalkingSpeed(DesignedSpeed / Stride, DesignedSpeed, MinimumPlayRate, MaximumPlayRate);
}

bool ACataclysmDressedCreatureCharacter::ShowItHeld()
{
	if (!Held.Stunned)
	{
		return false;
	}
	const bool bWas = Held.IsShown();
	const bool bIs = Held.Show(*this, IdleAnimation, IsPlayingAOneShot(),
		[this](UAnimSequence* Once, UAnimSequence* Loop, float WithinSeconds)
		{
			UCataclysmCreatureAnimInstance::PlayLoop(GetMesh(), Loop, /*bLooping=*/true);
			if (Once)
			{
				PlayOneShot(Once, WithinSeconds);
			}
			else
			{
				// NOTHING OF ITS OWN FOR GOING DOWN: what it was doing ends, and the loop comes up.
				BreakOff(LastPlayedAnimation);
			}
			CurrentLoopingAnimation = Loop;
		});
	if (bWas && !bIs)
	{
		CurrentLoopingAnimation = nullptr;
	}
	return bIs;
}

void ACataclysmDressedCreatureCharacter::BreakOff(const UAnimSequence* Clip)
{
	if (!Clip || LastPlayedAnimation != Clip || !IsPlayingAOneShot())
	{
		return;
	}
	UCataclysmCreatureAnimInstance::StopOneShots(
		GetMesh(), FMath::Max(LoopBlendSeconds, UCataclysmCreatureAnimInstance::DefaultBlendSeconds));
	OneShotEndsAtSeconds = 0.0f;
}

void ACataclysmDressedCreatureCharacter::UpdateLoopingAnimation()
{
	const UWorld* World = GetWorld();
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!World || !MeshComponent || ShowItHeld())
	{
		return;
	}
	const bool bMoving = GetVelocity().Size2D() > MovingThresholdCmPerSecond;
	if (World->GetTimeSeconds() < OneShotEndsAtSeconds)
	{
		if (!bMoving || !WalksOutOfTheClip())
		{
			if (LoopBlendSeconds <= 0.0f || World->GetTimeSeconds() < OneShotCoversAtSeconds)
			{
				return;
			}
		}
		else
		{
			UCataclysmCreatureAnimInstance::StopOneShots(
				MeshComponent, FMath::Max(LoopBlendSeconds, UCataclysmCreatureAnimInstance::DefaultBlendSeconds));
			// NOUGHT AND NOT NOW: the world's time is a double, and its `float` can be a little later than now, so the clip
			// would count as playing for one more step.
			OneShotEndsAtSeconds = 0.0f;
		}
	}
	FVector FledFrom;
	const bool bFlees = bMoving && AfraidAnimation && UCataclysmFear::FleeSourceOf(this, FledFrom);
	UAnimSequence* Wanted = LoopInsteadOf(bFlees ? AfraidAnimation.Get() : bMoving ? JogAnimation.Get() : IdleAnimation.Get());
	if (!Wanted)
	{
		return;
	}
	if (Wanted == CurrentLoopingAnimation)
	{
		// A JOG WHOSE STRIDE IS KNOWN FOLLOWS A COMMANDER'S OR A CHARGE'S SPEED while it runs, as the Imp's (#2793, #2809).
		if (bMoving && AuthoredJogSpeedCmPerSecond > 0.0f && (bWalkSpeedFollowsACommander || IsCharging()))
		{
			UCataclysmCreatureAnimInstance::SetLoopPlayRate(MeshComponent, JogPlayRateNow());
		}
		return;
	}
	// ONLY ON A CHANGE, because a loop restarts its clip. AT ITS AUTHORED SPEED, for its size, unless its stride was measured.
	CurrentLoopingAnimation = Wanted;
	UCataclysmCreatureAnimInstance::PlayLoop(MeshComponent, Wanted, /*bLooping=*/true, bMoving ? JogPlayRateNow() : 1.0f);
}

float ACataclysmDressedCreatureCharacter::PlayOneShot(UAnimSequence* Animation, float HoldSeconds)
{
	const float Length = Animation ? Animation->GetPlayLength() : 0.0f;
	if (Length <= 0.0f)
	{
		return PlayOneShotAtRate(Animation, 1.0f);
	}
	// NEVER SLOWER THAN AUTHORED, ONLY FASTER, AND ONLY WHEN IT MUST BE: the rule every creature follows.
	const float Hold = HoldSeconds > 0.0f ? HoldSeconds : Length;
	return PlayOneShotAtRate(Animation, FMath::Clamp(FMath::Max(1.0f, Length / Hold), MinimumPlayRate, MaximumPlayRate));
}

float ACataclysmDressedCreatureCharacter::BlendInSecondsOf(float PlayedSeconds, bool bStands) const
{
	const bool bShort = PlayedSeconds < 2.0f * LoopBlendSeconds;
	return LoopBlendSeconds > 0.0f && !(bShort && bStands) ? LoopBlendSeconds
														   : UCataclysmCreatureAnimInstance::DefaultBlendSeconds;
}

float ACataclysmDressedCreatureCharacter::PlayOneShotAtRate(UAnimSequence* Animation, float Rate, float StartSeconds,
															bool bStaysToItsEnd, bool bThenItsBeginning)
{
	// WHATEVER PLAYS NEXT REPLACES A FLINCH. Issue #745.
	ForgetFlinch();
	LastPlayedAnimation = Animation;
	LastPlayedRate = 0.0f;
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!Animation || !MeshComponent || Animation->GetPlayLength() <= 0.0f || Rate <= 0.0f)
	{
		return 0.0f;
	}
	// THROUGH THE ONE HELPER, issue #2976: over the loop, so an additive hit reaction has a pose to add to.
	const float BlendIn = bClipsCutIn ? 0.0f : BlendInSecondsOf(Animation->GetPlayLength() / Rate,
																GetVelocity().Size2D() <= MovingThresholdCmPerSecond);
	const float Seconds = UCataclysmCreatureAnimInstance::PlayOneShot(
		MeshComponent, Animation, Rate, BlendIn,
		bStaysToItsEnd ? 0.0f : UCataclysmCreatureAnimInstance::DefaultBlendSeconds, StartSeconds, bThenItsBeginning)
		- (bThenItsBeginning ? 0.0f : StartSeconds / Rate);
	if (Seconds <= 0.0f)
	{
		return 0.0f;
	}
	LastPlayedRate = Rate;
	if (const UWorld* World = GetWorld())
	{
		OneShotEndsAtSeconds = World->GetTimeSeconds() + Seconds;
		OneShotCoversAtSeconds = World->GetTimeSeconds() + BlendIn;
	}
	CurrentLoopingAnimation = nullptr;
	return Seconds;
}

bool ACataclysmDressedCreatureCharacter::IsPlayingAOneShot() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < OneShotEndsAtSeconds;
}

float ACataclysmDressedCreatureCharacter::PlayFlinchClip(UAnimSequence* Clip)
{
	// AT ITS AUTHORED SPEED, and `UpdateLoopingAnimation` puts the jog or the idle back when it ends. Issue #745.
	return PlayOneShot(Clip);
}

UAnimSequence* ACataclysmDressedCreatureCharacter::LoadClip(const TCHAR* Name) const
{
	return Name ? Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(AnimationFolder, Name)).TryLoad()) : nullptr;
}

bool ACataclysmDressedCreatureCharacter::ResolveBody(bool bIncludeAnimation)
{
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!MeshComponent || !BodyMeshPath)
	{
		return false;
	}
	USkeletalMesh* Body = Cast<USkeletalMesh>(CataclysmArtLookup::TryLoad(BodyMeshPath));
	if (!Body)
	{
		UE_CLOG(CataclysmArtLookup::FirstTimeMissing(BodyMeshPath), LogCataclysm, Warning,
			   TEXT("%s art not found at %s, so it is keeping the placeholder cylinder. This is expected without its "
					"art pack, which only the main checkout has; see game/docs/enemy-source-assets.md."),
			   CreatureLabel, BodyMeshPath);
		return false;
	}
	MeshComponent->SetSkeletalMesh(Body);

	// FEET ON THE CAPSULE BOTTOM AND THE ENGINE'S -90 DEGREE YAW, every dressed creature's convention. AT THE SIZE IT WAS
	// AUTHORED unless the subclass wears it smaller (`BodyScale`): a Paragon hero is a person's height. Neither the mesh's
	// bounds nor its forward axis was measured for the Paragon heroes. BOTH WERE READ for the Rift Duelist's on
	// 2026-12-21: its feet point along +Y, which the -90 turns to the front, and it stands 187.6 cm
	// (`game/docs/enemy-source-assets.md`).
	MeshComponent->SetRelativeScale3D(FVector(BodyScale));
	MeshComponent->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -CapsuleHalfHeightCm),
												  FRotator(0.0f, -90.0f, 0.0f));

	if (bIncludeAnimation)
	{
		IdleAnimation = LoadClip(IdleClipName);
		JogAnimation = LoadClip(JogClipName);
		SwingAnimations.Reset();
		for (const TCHAR* Name : SwingClipNames)
		{
			SwingAnimations.Add(LoadClip(Name));
		}
		// A NULL ENTRY IS KEPT for a clip that did not load, so each ability keeps its own index.
		AbilityAnimations.Reset();
		for (const TCHAR* Name : AbilityClipNames)
		{
			AbilityAnimations.Add(LoadClip(Name));
		}
		// A NULL ENTRY IS KEPT rather than skipped: see ACataclysmEnemyCharacter::PlayDeathAnimation.
		DeathAnimations.Reset();
		for (const TCHAR* Name : DeathClipNames)
		{
			DeathAnimations.Add(LoadClip(Name));
		}
		LoadHitReactionClips();
		if (Worn)
		{
			AfraidAnimation = LoadClip(Worn->Afraid);
			Held.Stun = LoadClip(Worn->Stun);
			Held.Stunned = LoadClip(Worn->Stunned);
			Held.Fall = LoadClip(Worn->Falls);
			Held.Down = LoadClip(Worn->Lies);
			Held.GetUp = LoadClip(Worn->GetsUp);
		}
		LoadItsOtherClips();

		// PLAYED OVER A POSE, NOT IN SINGLE-NODE MODE: every Paragon hero's hit reactions are additive. Issue #2976. A
		// clip that is not additive plays over it just as well.
		if (UCataclysmCreatureAnimInstance* const Plays = UCataclysmCreatureAnimInstance::UseOn(MeshComponent))
		{
			Plays->LoopBlendSeconds = LoopBlendSeconds;
		}

		int32 Missing = (IdleAnimation ? 0 : 1) + (JogAnimation ? 0 : 1);
		for (int32 Index = 0; Index < SwingAnimations.Num(); ++Index)
		{
			Missing += (SwingClipNames[Index] && !SwingAnimations[Index]) ? 1 : 0;
		}
		for (int32 Index = 0; Index < AbilityAnimations.Num(); ++Index)
		{
			Missing += (AbilityClipNames[Index] && !AbilityAnimations[Index]) ? 1 : 0;
		}
		if (Missing > 0)
		{
			UE_LOG(LogCataclysm, Warning, TEXT("%s: %d of its clips did not load from %s."), CreatureLabel, Missing,
				   AnimationFolder);
		}
	}

	// OTHERWISE THE CYLINDER SITS INSIDE THE CREATURE. `test_every_dressed_enemy_hides_its_placeholder_cylinder` holds
	// it, for every creature dressed through this class.
	if (PlaceholderBody)
	{
		PlaceholderBody->SetVisibility(false);
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("%s is wearing %s."), CreatureLabel, BodyMeshPath);
	return true;
}
