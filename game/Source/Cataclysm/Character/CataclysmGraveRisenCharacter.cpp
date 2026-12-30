// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmGraveRisenCharacter.h"
#include "Cataclysm.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmLichCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmGraveyardHeadstones.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/SoftObjectPath.h"

// THE LICH'S `Attack4`, 1.000 s: the only one of its five attack clips shorter than the 1.5 s between strikes. Which of
// the five is a swing is UNCONFIRMED; see the class comment.
const TCHAR* ACataclysmGraveRisenCharacter::SwingAnimationName = TEXT("Anim_Attack4_Lich");

ACataclysmGraveRisenCharacter::ACataclysmGraveRisenCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	// THE LICH'S TWO HIT CLIPS FOR FOUR SIDES, as the Lich names them.
	SetHitReactionClipsIn(ACataclysmLichCharacter::AnimationFolder,
		TEXT("Anim_Hit1_Lich"), TEXT("Anim_Hit1_Lich"), TEXT("Anim_Hit2_Lich"), TEXT("Anim_Hit2_Lich"));

	AttackIntervalSeconds = FCataclysmGraveRisen::SecondsBetweenStrikes;
	GetCapsuleComponent()->InitCapsuleSize(ACataclysmLichCharacter::LichCapsuleRadius,
										   ACataclysmLichCharacter::LichCapsuleHalfHeight);
	// CAPTURED AS ITS DESIGNED SPEED IN `BeginPlay`, as every creature's is.
	GetCharacterMovement()->MaxWalkSpeed = FCataclysmGraveRisen::WalkCmPerSecond;
}

void ACataclysmGraveRisenCharacter::BeginPlay()
{
	Super::BeginPlay();
	ResolveBody(/*bIncludeAnimation=*/true);
	UpdateLoopingAnimation();
}

void ACataclysmGraveRisenCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateLoopingAnimation();
}

float ACataclysmGraveRisenCharacter::DesignedSecondsBetweenAttacks() const
{
	return FCataclysmGraveRisen::SecondsBetweenStrikes;
}

void ACataclysmGraveRisenCharacter::AttackTarget(AActor* Target)
{
	// THE SWING STARTS NOW AND ITS BLOW WAITS FOR IT TO CONNECT, as the Imp's swipe does (issue #783). The blow is the
	// base class's ordinary hit, at 100% of its own attack damage, which the game mode set to 40% of the boss's.
	PlayOneShot(SwingAnimation.Get());
	StrikeWhenTheSwingConnects(Target, BasicAttackStrikeDelaySeconds(SwingStrikeSeconds, LastPlayedRate));
}

bool ACataclysmGraveRisenCharacter::IsPlayingAOneShot() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < OneShotEndsAtSeconds;
}

float ACataclysmGraveRisenCharacter::PlayFlinchClip(UAnimSequence* Clip)
{
	return PlayOneShot(Clip);
}

void ACataclysmGraveRisenCharacter::UpdateLoopingAnimation()
{
	const UWorld* World = GetWorld();
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!World || !MeshComponent || World->GetTimeSeconds() < OneShotEndsAtSeconds)
	{
		return;
	}
	const bool bWalking = GetVelocity().Size2D() > 10.0f;
	UAnimSequence* Wanted = bWalking ? JogAnimation.Get() : IdleAnimation.Get();
	if (!Wanted || Wanted == CurrentLoopingAnimation)
	{
		return;
	}
	CurrentLoopingAnimation = Wanted;
	// ITS STEPS AT ITS SIZE, held to what every other creature's are.
	UCataclysmCreatureAnimInstance::PlayLoop(MeshComponent, Wanted, /*bLooping=*/true,
		bWalking ? StepRateAtItsSize(FCataclysmGraveRisen::WalkCmPerSecond / ACataclysmLichCharacter::AuthoredJogSpeedCmPerSecond, 0.2f, 2.5f) : 1.0f);
}

float ACataclysmGraveRisenCharacter::PlayOneShot(UAnimSequence* Animation)
{
	// NOTHING PLAYED YET, so a swing with no art reads as the authored speed.
	LastPlayedRate = 0.0f;
	ForgetFlinch();
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!Animation || !MeshComponent || Animation->GetPlayLength() <= 0.0f)
	{
		return 0.0f;
	}
	UCataclysmCreatureAnimInstance::PlayOneShot(MeshComponent, Animation, 1.0f);
	LastPlayedRate = 1.0f;
	const float Seconds = Animation->GetPlayLength();
	if (const UWorld* World = GetWorld())
	{
		OneShotEndsAtSeconds = World->GetTimeSeconds() + Seconds;
	}
	CurrentLoopingAnimation = nullptr;
	return Seconds;
}

bool ACataclysmGraveRisenCharacter::ResolveBody(bool bIncludeAnimation)
{
	using Lich = ACataclysmLichCharacter;
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!MeshComponent)
	{
		return false;
	}
	USkeletalMesh* Body = Cast<USkeletalMesh>(CataclysmArtLookup::TryLoad(Lich::BodyMeshPath));
	if (!Body)
	{
		UE_LOG(LogCataclysm, Log,
			   TEXT("A Risen wears the Lich's body, which is not at %s, so it keeps the placeholder cylinder. This is "
					"expected without the Lich pack; see game/docs/enemy-source-assets.md."),
			   Lich::BodyMeshPath);
		return false;
	}
	MeshComponent->SetSkeletalMesh(Body);
	MeshComponent->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -Lich::LichCapsuleHalfHeight),
												  FRotator(0.0f, -90.0f, 0.0f));
	if (bIncludeAnimation)
	{
		const auto Load = [](const TCHAR* Name)
		{
			return Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(Lich::AnimationFolder, Name)).TryLoad());
		};
		IdleAnimation = Load(Lich::IdleAnimationName);
		JogAnimation = Load(Lich::JogAnimationName);
		SwingAnimation = Load(SwingAnimationName);
		DeathAnimations.Reset();
		for (const TCHAR* Name : Lich::DeathAnimationNames)
		{
			DeathAnimations.Add(Load(Name));
		}
		LoadHitReactionClips();
		if (!IdleAnimation || !JogAnimation || !SwingAnimation)
		{
			UE_LOG(LogCataclysm, Warning, TEXT("Risen animations missing: idle %s, walk %s, swing %s."),
				   IdleAnimation ? TEXT("found") : TEXT("MISSING"), JogAnimation ? TEXT("found") : TEXT("MISSING"),
				   SwingAnimation ? TEXT("found") : TEXT("MISSING"));
		}
	}
	if (PlaceholderBody)
	{
		PlaceholderBody->SetVisibility(false);
	}
	return true;
}
