// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmAbominationBody.h"

#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Animation/AnimSequence.h"
#include "Cataclysm.h"
#include "Character/CataclysmAbominationLight.h"
#include "Character/CataclysmAbominationLooks.h"
#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NiagaraComponent.h"
#include "TimerManager.h"
#include "UObject/SoftObjectPath.h"

const TCHAR* ACataclysmAbominationBodyCharacter::AbominationName = TEXT("The Cursed Abomination");

static_assert(FCataclysmAbominationMoves::CoreRadiusCm == ACataclysmGatekeeperCharacter::GatekeeperCapsuleRadius,
	"The Abomination's core is the Gatekeeper's capsule, which its actor scale of 1 keeps.");

namespace
{
	/** The Gatekeeper's body is 311 cm high (`game/docs/enemy-source-assets.md`): standing in, it is as high as the Abomination. */
	constexpr float AbominationStandInTimes = FCataclysmAbominationMoves::HeightCm / 311.06f;
	/** The chest's clips turn what hangs from here. */
	const FName AbominationChestFrom(TEXT("spine_01"));
}

ACataclysmAbominationBodyCharacter::ACataclysmAbominationBodyCharacter()
{
	GetCharacterMovement()->MaxWalkSpeed = Moves::WalksCmPerSecond;
}

float ACataclysmAbominationBodyCharacter::NowSeconds() const
{
	const UWorld* World = GetWorld();
	return World ? static_cast<float>(World->GetTimeSeconds()) : 0.0f;
}

bool ACataclysmAbominationBodyCharacter::IsBusyWithItsBody() const
{
	return NowSeconds() < HeldUntil || bLies || bHeap || IsAPhaseChangeWaiting() || (HasRisen() && !bStands);
}

bool ACataclysmAbominationBodyCharacter::NoAttackOfItsRuns() const
{
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	return PendingWindUpAbility == INDEX_NONE && (!Brain || Brain->WindingUpAbility == INDEX_NONE);
}

void ACataclysmAbominationBodyCharacter::Tick(float DeltaSeconds)
{
	if (!UCataclysmSkillEffects::IsDead(this))
	{
		// THE HEAP IT IS until the player does something, in a fight that waits for that.
		if (bWaitsForThePlayersFirstAction)
		{
			// ONE A LOAD PUT BACK after it had risen waits on its feet.
			bHeap = !HasRisen();
		}
		else if (bHeap)
		{
			GetUpFromTheHeap();
		}
		const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
		if (WindUpBlowAt > NowSeconds() && (!Brain || Brain->WindingUpAbility == INDEX_NONE))
		{
			// BROKEN OFF, by a stun for one: it does not fall, or strike, for nobody.
			WindUpBlowAt = 0.0;
			StopItsClip();
		}
		StepItsPosture();
		StepTheChest();
		StepTheThrow();
		Glow = FMath::FInterpTo(Glow, GlowWanted(), DeltaSeconds, 4.0f);
		ShowItsGlow();
	}
	Super::Tick(DeltaSeconds);
	if (!UCataclysmSkillEffects::IsDead(this))
	{
		StepTheFightsCamera();
	}
}

void ACataclysmAbominationBodyCharacter::StopItsClip()
{
	UCataclysmCreatureAnimInstance::StopOneShots(GetMesh());
	OneShotEndsAtSeconds = 0.0f;
	bWindUpsClipPlays = false;
}

void ACataclysmAbominationBodyCharacter::StepItsPosture()
{
	if (bWaitsForThePlayersFirstAction || NowSeconds() < HeldUntil || !NoAttackOfItsRuns())
	{
		return;
	}
	if (bLies)
	{
		if (NowSeconds() + UE_KINDA_SMALL_NUMBER >= LiesUntil)
		{
			Hold(Moves::LieGetsUp);
		}
	}
	else if (HasRisen() && !bStands)
	{
		// UP ON ITS FEET FIRST, where it roars.
		Hold(Moves::CreepGoesUp);
	}
	else if (IsAPhaseChangeWaiting())
	{
		// ONE MOVEMENT AND ONE PHASE CHANGE, however many thresholds fell before it could begin.
		const int32 Before = PhaseShown;
		PhaseShown = CurrentPhase();
		StartThePhaseChangesClock(Before, PhaseShown);
		Hold(Before == 1 ? Moves::Rises : Moves::UpRoars, PhaseChangeLengthSeconds());
	}
}

void ACataclysmAbominationBodyCharacter::PlayPhaseChangeClip(float)
{
	// NOT OVER AN ATTACK: what is due then is done after it, by the same step.
	StepItsPosture();
}

void ACataclysmAbominationBodyCharacter::GoOnFromASave()
{
	PhaseShown = CurrentPhase();
	bStands = HasRisen();
	bHeap = false;
	HeldUntil = -1.0f;
	PhaseChangeEndsAtSeconds = -1.0f;
	StopItsClip();
}

void ACataclysmAbominationBodyCharacter::GetUpFromTheHeap()
{
	bHeap = false;
	Hold(Moves::HeapGetsUp);
}

void ACataclysmAbominationBodyCharacter::HoldFor(float Seconds)
{
	HeldUntil = FMath::Max(HeldUntil, NowSeconds() + Seconds);
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
	}
}

void ACataclysmAbominationBodyCharacter::Hold(const FMove& Move, float Seconds)
{
	HoldFor(FMath::Max(Move.Seconds, Seconds));
	if (&Move == &Moves::Rises || &Move == &Moves::CreepGoesUp)
	{
		bStands = true;
	}
	else if (&Move == &Moves::UpGoesDown)
	{
		bStands = false;
	}
	else if (&Move == &Moves::LieGetsUp)
	{
		bLies = false;
	}
	if (&Move == &Moves::Rises || &Move == &Moves::HeapGetsUp)
	{
		FCataclysmAbominationLooks::ShedEarth(*this);
	}
	else if (&Move == &Moves::UpRoars)
	{
		FCataclysmAbominationLooks::Roar(*this);
	}
	Play(Move);
}

void ACataclysmAbominationBodyCharacter::LieFor(float Seconds)
{
	bLies = true;
	bStands = false;
	RunsCmPerSecondNow = 0.0f;
	LiesUntil = NowSeconds() + Seconds;
}

void ACataclysmAbominationBodyCharacter::Play(const FMove& Move)
{
	Last = &Move;
	PlayOneShotAtRate(ClipOf(Move), 1.0f);
}

UAnimSequence* ACataclysmAbominationBodyCharacter::ClipOf(const FMove& Move) const
{
	if (bWearsItsOwnBody)
	{
		const TObjectPtr<UAnimSequence>* Found = Clips.Find(FName(Move.Name));
		return Found ? Found->Get() : nullptr;
	}
	switch (Move.StandIn)
	{
	case FMove::EStandIn::Stands:
		return IdleAnimation;
	case FMove::EStandIn::Walks:
		return JogAnimation;
	case FMove::EStandIn::Sweeps:
		return CleaveAnimation;
	case FMove::EStandIn::Slams:
		return UltimateAnimation;
	case FMove::EStandIn::Casts:
		return SoulfallAnimation;
	case FMove::EStandIn::Calls:
		return CallAnimation;
	default:
		return nullptr;
	}
}

float ACataclysmAbominationBodyCharacter::BlowOf(const FMove& Move) const
{
	if (bWearsItsOwnBody)
	{
		return Move.BlowSeconds;
	}
	switch (Move.StandIn)
	{
	case FMove::EStandIn::Sweeps:
		return CleaveStrikeSeconds;
	case FMove::EStandIn::Slams:
		return SoulHarvestStrikeSeconds;
	case FMove::EStandIn::Casts:
		return SoulfallStrikeSeconds;
	default:
		return Move.BlowSeconds;
	}
}

void ACataclysmAbominationBodyCharacter::WindUpWith(int32 Index, const FMove& Move)
{
	WindUpBeganAtSeconds = NowSeconds();
	PendingWindUpAbility = Index;
	WindUp = &Move;
	StartPendingWindUpClip();
}

void ACataclysmAbominationBodyCharacter::StartPendingWindUpClip()
{
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (PendingWindUpAbility == INDEX_NONE || !WindUp || !Brain || Brain->WindingUpAbility != PendingWindUpAbility)
	{
		PendingWindUpAbility = INDEX_NONE;
		return;
	}
	// AT ONCE WITH ITS OWN CLIP, whose blow is the warning's end. One that stands in strikes sooner, so it waits.
	if (NowSeconds() + UE_KINDA_SMALL_NUMBER < Brain->WindUpLandsAt - BlowOf(*WindUp))
	{
		return;
	}
	PendingWindUpAbility = INDEX_NONE;
	Play(*WindUp);
	bWindUpsClipPlays = true;
	WindUpBlowAt = Brain->WindUpLandsAt;
}

void ACataclysmAbominationBodyCharacter::BeginTheSweep(int32 Index)
{
	SweepFrom = GetActorLocation();
	WindUpWith(Index, bStands ? (bSweepsFromTheLeft ? Moves::UpSweepLeft : Moves::UpSweepRight)
							  : (bSweepsFromTheLeft ? Moves::CreepSweepLeft : Moves::CreepSweepRight));
	bSweepsFromTheLeft = !bSweepsFromTheLeft;
}

void ACataclysmAbominationBodyCharacter::StrikeWithTheSweep(const FVector& AimedAt, float RadiusCm, float Percent)
{
	// FROM WHERE ITS WIND-UP BEGAN, which is where the half circle was drawn.
	const FVector From = SweepFrom.IsZero() ? GetActorLocation() : SweepFrom;
	SweepFrom = FVector::ZeroVector;
	const FVector Facing = FVector(AimedAt.X - From.X, AimedAt.Y - From.Y, 0.0).GetSafeNormal(1.0, GetActorForwardVector());
	// THE ARM THAT SWEEPS NOW: the next one's side was fixed as this one began.
	const bool bFromTheLeft = !bSweepsFromTheLeft;
	// ITS LOOK IS THIS BLOW'S PICTURE: drawn under the boss's own rows, it stands in the place of the burst every blow draws.
	const FCataclysmEnemyVisuals::FScopedAttack Its(this, bFromTheLeft ? FCataclysmAbominationLooks::SweepLeft : FCataclysmAbominationLooks::Sweep, FCataclysmAbominationLooks::Owner);
	FCataclysmAbominationLooks::DragAcross(*this, From, Facing.Rotation().Yaw, RadiusCm, bFromTheLeft);
	StrikeThese(UCataclysmTargeting::FindEnemiesInCone(GetWorld(), this, From, Facing, RadiusCm, 180.0f), Percent, CleaveTags,
				TEXT("Sweep"));
}

float ACataclysmAbominationBodyCharacter::RunSecondsFor(double Cm, bool bFromItsFeet)
{
	return FMath::Max(LeastRunSeconds,
					  (bFromItsFeet ? Moves::UpGoesDown.Seconds : 0.0f) + static_cast<float>(Cm) / Moves::RunsCmPerSecond);
}

void ACataclysmAbominationBodyCharacter::BeginToRun(const FVector& To)
{
	RunsFrom = GetActorLocation();
	RunsTo = FVector(To.X, To.Y, RunsFrom.Z);
	RunBeganAt = NowSeconds();
	RunSeconds = RunSecondsFor(FVector::Dist2D(RunsFrom, RunsTo), bStands);
	GoesDownSeconds = bStands ? Moves::UpGoesDown.Seconds : 0.0f;
	// WHAT CARRIES IT IS `StepTheRun`, over whatever is in its way, and never its own feet.
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
	StopItsClip();
	if (bStands)
	{
		Hold(Moves::UpGoesDown);
	}
}

bool ACataclysmAbominationBodyCharacter::StepTheRun(float Now)
{
	const float Elapsed = Now - RunBeganAt;
	const bool bThere = Elapsed + UE_KINDA_SMALL_NUMBER >= RunSeconds;
	const float Runs = FMath::Max(RunSeconds - GoesDownSeconds, UE_KINDA_SMALL_NUMBER);
	const float Share = bThere ? 1.0f : FMath::Clamp((Elapsed - GoesDownSeconds) / Runs, 0.0f, 1.0f);
	const FVector Way = RunsTo - RunsFrom;
	RunsCmPerSecondNow = bThere || Elapsed < GoesDownSeconds ? 0.0f : static_cast<float>(Way.Size2D()) / Runs;
	if (const FVector Where = FMath::Lerp(RunsFrom, RunsTo, Share); !GetActorLocation().Equals(Where, 0.1))
	{
		SetActorLocation(Where);
	}
	if (!bThere && !Way.IsNearlyZero(1.0))
	{
		// IT TURNS INTO ITS WAY within its first steps.
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Way.Rotation(), GetWorld()->GetDeltaSeconds(), 8.0f));
	}
	return bThere;
}

bool ACataclysmAbominationBodyCharacter::ChooseItsLoop(bool bWalking, UAnimSequence*& Loop, float& Rate) const
{
	const bool bRuns = RunsCmPerSecondNow > UE_KINDA_SMALL_NUMBER;
	if (!bWearsItsOwnBody)
	{
		Loop = bRuns || bWalking ? JogAnimation.Get() : IdleAnimation.Get();
		return false;
	}
	Rate = 1.0f;
	if (bHeap)
	{
		// ITS FIRST PICTURE, held.
		Loop = ClipOf(Moves::HeapGetsUp);
		Rate = 0.0f;
		return true;
	}
	if (bRuns || bWalking)
	{
		const float Speed = bRuns ? RunsCmPerSecondNow : static_cast<float>(GetVelocity().Size2D());
		const FMove& Gait = bStands ? Moves::UpWalk
			: Speed > (Moves::WalksCmPerSecond + Moves::RunsCmPerSecond) * 0.5f ? Moves::CreepRun : Moves::CreepWalk;
		Loop = ClipOf(Gait);
		// AS FAST AS IT GOES, and a larger body takes larger steps.
		Rate = FMath::Clamp(Speed * Gait.Seconds / (Gait.GoesCm * ItsSize), MinimumPlayRate, MaximumPlayRate);
		return true;
	}
	Loop = ClipOf(bLies ? Moves::Lie : bStands ? Moves::UpStand : Moves::CreepStand);
	return false;
}

void ACataclysmAbominationBodyCharacter::OpenTheChest()
{
	bChestOpen = true;
	ChestHeldFrom = NowSeconds() + Moves::ChestOpens.Seconds;
	UCataclysmCreatureAnimInstance::JoltOver(GetMesh(), ClipOf(Moves::ChestOpens), AbominationChestFrom);
}

void ACataclysmAbominationBodyCharacter::StepTheChest()
{
	if (bChestOpen && ChestHeldFrom >= 0.0f && NowSeconds() + UE_KINDA_SMALL_NUMBER >= ChestHeldFrom)
	{
		ChestHeldFrom = -1.0f;
		UCataclysmCreatureAnimInstance::JoltOver(GetMesh(), ClipOf(Moves::ChestHeld), AbominationChestFrom,
												 ClipOf(Moves::ChestOpens), /*bLoops=*/true);
	}
}

void ACataclysmAbominationBodyCharacter::CloseTheChest()
{
	if (!bChestOpen)
	{
		return;
	}
	bChestOpen = false;
	ChestHeldFrom = -1.0f;
	UCataclysmCreatureAnimInstance::JoltOver(GetMesh(), ClipOf(Moves::ChestCloses), AbominationChestFrom,
											 ClipOf(Moves::ChestOpens));
}

void ACataclysmAbominationBodyCharacter::ShowItsGlow()
{
	if (bWearsItsOwnBody && GetMesh())
	{
		GetMesh()->SetScalarParameterValueOnMaterials(TEXT("Glow"), Glow);
		// WHAT IT LIGHTS ROUND IT goes with the glow of its eyes and of its chest.
		FCataclysmAbominationLight::Set(*GetMesh(), Glow);
	}
}

FVector ACataclysmAbominationBodyCharacter::SocketOr(const TCHAR* Socket, const FVector& Else) const
{
	const USkeletalMeshComponent* const Body = GetMesh();
	return bWearsItsOwnBody && Body && Body->DoesSocketExist(FName(Socket)) ? Body->GetSocketLocation(FName(Socket))
																			 : GetActorTransform().TransformPosition(Else * ItsSize);
}

FVector ACataclysmAbominationBodyCharacter::HoleInItsChest() const
{
	return SocketOr(TEXT("chest_light"), FVector(70.0, 0.0, bStands ? 170.0 : 60.0));
}

FVector ACataclysmAbominationBodyCharacter::ItsShoulder() const
{
	return SocketOr(TEXT("torn_out"), FVector(20.0, 110.0, bStands ? 260.0 : 120.0));
}

TArray<AActor*> ACataclysmAbominationBodyCharacter::ThreadsRunTo() const
{
	TArray<AActor*> To;
	for (const TPair<TWeakObjectPtr<AActor>, TWeakObjectPtr<UNiagaraComponent>>& One : Threads)
	{
		if (One.Key.IsValid())
		{
			To.Add(One.Key.Get());
		}
	}
	return To;
}

void ACataclysmAbominationBodyCharacter::SpinThreadsTo(const TArray<AActor*>& These)
{
	for (auto It = Threads.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || !These.Contains(It.Key().Get()))
		{
			FCataclysmAbominationLooks::LetGo(It.Value());
			It.RemoveCurrent();
		}
	}
	const FVector Hole = These.IsEmpty() ? FVector::ZeroVector : HoleInItsChest();
	for (AActor* One : These)
	{
		if (!Threads.Contains(One))
		{
			Threads.Add(One, FCataclysmAbominationLooks::Begin(*this, FCataclysmAbominationLooks::Thread, Hole));
		}
		FCataclysmAbominationLooks::Span(Threads[One], Hole, One->GetActorLocation());
	}
}

TArray<ACataclysmAbominationCorpse*> ACataclysmAbominationBodyCharacter::CorpsesInTheAir() const
{
	TArray<ACataclysmAbominationCorpse*> Flying;
	for (const TWeakObjectPtr<ACataclysmAbominationCorpse>& One : InTheAir)
	{
		if (One.IsValid() && !One->HasLanded())
		{
			Flying.Add(One.Get());
		}
	}
	return Flying;
}

void ACataclysmAbominationBodyCharacter::StepTheThrow()
{
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (!Brain || Brain->WindingUpAbility == INDEX_NONE)
	{
		if (!ThrowsTo.IsEmpty() || NowSeconds() < ThrownLandsAt)
		{
			BreakOffTheThrow();
		}
		return;
	}
	if (ThrowsTo.IsEmpty() || NowSeconds() + UE_KINDA_SMALL_NUMBER < Brain->WindUpLandsAt - ThrownFliesSeconds)
	{
		return;
	}
	ThrownLandsAt = Brain->WindUpLandsAt;
	const FVector Shoulder = ItsShoulder();
	FCataclysmAbominationLooks::TearOut(*this, Shoulder);
	InTheAir.Reset();
	for (const FVector& Place : ThrowsTo)
	{
		InTheAir.Add(ACataclysmAbominationCorpse::Throw(*this, Shoulder, Place, ThrownLandsAt - NowSeconds()));
	}
	ThrowsTo.Reset();
}

void ACataclysmAbominationBodyCharacter::BreakOffTheThrow()
{
	ThrowsTo.Reset();
	ThrownLandsAt = 0.0f;
	for (ACataclysmAbominationCorpse* One : CorpsesInTheAir())
	{
		One->LieWhereItFalls();
	}
	InTheAir.Reset();
}

void ACataclysmAbominationBodyCharacter::StepItsDeath(float Seconds)
{
	constexpr float FirstFallsAt = 0.3f;
	constexpr float EachLaterSeconds = 0.35f;
	DeadForSeconds += Seconds;
	Glow = GlowAtItsDeath * (1.0f - FMath::Clamp(DeadForSeconds / GlowGoesOutSeconds, 0.0f, 1.0f));
	ShowItsGlow();
	while (FellOff < FallOffAsItDies && DeadForSeconds >= FirstFallsAt + EachLaterSeconds * static_cast<float>(FellOff))
	{
		// FROM ALL ROUND IT, and from lower down each time, as it breaks down.
		const FVector Out = FRotator(0.0, GetActorRotation().Yaw + 70.0 + 137.5 * FellOff, 0.0).Vector();
		const double Up = Moves::HeightCm * ItsSize * (0.72 - 0.11 * FellOff) - GatekeeperCapsuleHalfHeight;
		ACataclysmAbominationCorpse::Drop(*this, GetActorLocation() + Out * 90.0 * ItsSize + FVector(0.0, 0.0, Up), Out * 110.0);
		++FellOff;
	}
	if (DeadForSeconds >= GlowGoesOutSeconds)
	{
		GetWorldTimerManager().ClearTimer(DeathSteps);
	}
}

void ACataclysmAbominationBodyCharacter::SetItsSize(float Size)
{
	ItsSize = FMath::Clamp(Size, 1.0f, Moves::FullSize);
	ShowItsSize();
}

void ACataclysmAbominationBodyCharacter::ShowItsSize()
{
	if (GetMesh())
	{
		GetMesh()->SetRelativeScale3D(FVector(ItsSize * (bWearsItsOwnBody ? 1.0f : AbominationStandInTimes)));
	}
}

void ACataclysmAbominationBodyCharacter::HangItsBells(int32 Count)
{
	Bells = FMath::Clamp(Count, 0, Moves::MostBells);
	ShowItsBells();
}

void ACataclysmAbominationBodyCharacter::ShowItsBells()
{
	for (UStaticMeshComponent* Bell : BellBodies)
	{
		if (Bell)
		{
			Bell->DestroyComponent();
		}
	}
	BellBodies.Reset();
	UStaticMesh* Model = bWearsItsOwnBody ? Cast<UStaticMesh>(CataclysmArtLookup::TryLoad(Moves::BellPath)) : nullptr;
	for (int32 Index = 0; Model && Index < Bells; ++Index)
	{
		UStaticMeshComponent* Bell = NewObject<UStaticMeshComponent>(this);
		Bell->SetStaticMesh(Model);
		Bell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Bell->SetupAttachment(GetMesh(), FName(*FString::Printf(TEXT("bell_%d"), Index)));
		Bell->RegisterComponent();
		BellBodies.Add(Bell);
	}
}

void ACataclysmAbominationBodyCharacter::LightItsFaces(int32 Count)
{
	Faces = FMath::Max(0, Count);
	ShowItsFaces();
}

void ACataclysmAbominationBodyCharacter::ShowItsFaces()
{
	if (bWearsItsOwnBody && GetMesh())
	{
		GetMesh()->SetScalarParameterValueOnMaterials(TEXT("FacesLit"), static_cast<float>(Faces));
	}
}

bool ACataclysmAbominationBodyCharacter::ResolveBody(bool bIncludeAnimation)
{
	USkeletalMeshComponent* MeshComponent = GetMesh();
	USkeletalMesh* Body = MeshComponent ? Cast<USkeletalMesh>(CataclysmArtLookup::TryLoad(Moves::BodyPath)) : nullptr;
	bWearsItsOwnBody = Body != nullptr;
	if (!Body)
	{
		UE_CLOG(CataclysmArtLookup::FirstTimeMissing(Moves::BodyPath), LogCataclysm, Warning,
				TEXT("The Cursed Abomination's body was not found at %s, so it wears the Gatekeeper's."), Moves::BodyPath);
		const bool bDressed = Super::ResolveBody(bIncludeAnimation);
		ShowItsSize();
		return bDressed;
	}
	MeshComponent->SetSkeletalMesh(Body);
	MeshComponent->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -GatekeeperCapsuleHalfHeight), FRotator(0.0f, -90.0f, 0.0f));
	if (bIncludeAnimation)
	{
		Clips.Reset();
		TArray<FString> Missing;
		for (const FMove* Move : Moves::All())
		{
			UAnimSequence* Clip = Cast<UAnimSequence>(FSoftObjectPath(Moves::ClipPath(*Move)).TryLoad());
			Clips.Add(FName(Move->Name), Clip);
			if (!Clip)
			{
				Missing.Add(Move->Name);
			}
		}
		UE_CLOG(!Missing.IsEmpty(), LogCataclysm, Warning, TEXT("The Cursed Abomination's movements missing: %s."),
				*FString::Join(Missing, TEXT(", ")));
		DeathAnimations = {ClipOf(Moves::Dies)};
		UCataclysmCreatureAnimInstance::UseOn(MeshComponent);
	}
	if (PlaceholderBody)
	{
		PlaceholderBody->SetVisibility(false);
	}
	ShowItsSize();
	ShowItsBells();
	ShowItsFaces();
	// ITS TWO WEAK LIGHTS, on the sockets of its chest and of its eyes: once, however often its body is resolved.
	FCataclysmAbominationLight::Put(*MeshComponent);
	ShowItsGlow();
	return true;
}

void ACataclysmAbominationBodyCharacter::HandleDeath()
{
	// IT DIES ONCE. A rule that kills outright after health is written to nought calls this a second time, and the enemy's own half
	// then does nothing; this half asked only whether it is dead, and broke down again: two of the look, the light's start set anew.
	// The engine's first run found it (2027-01-01, "what held it together runs out of it, once": 2).
	const bool bWasDead = UCataclysmSkillEffects::IsDead(this);
	Super::HandleDeath();
	// A SAVE FROM DEATH CAN LEAVE IT ALIVE.
	if (!bWasDead && UCataclysmSkillEffects::IsDead(this))
	{
		RunsCmPerSecondNow = 0.0f;
		CloseTheChest();
		KeepTheFightsCamera(false);
		SpinThreadsTo({});
		BreakOffTheThrow();
		FCataclysmAbominationLooks::BreakDown(*this);
		GlowAtItsDeath = Glow;
		constexpr float EachSeconds = 0.05f;
		GetWorldTimerManager().SetTimer(DeathSteps, FTimerDelegate::CreateUObject(this, &ACataclysmAbominationBodyCharacter::StepItsDeath, EachSeconds),
										EachSeconds, /*bLoop=*/true);
	}
}

void ACataclysmAbominationBodyCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	KeepTheFightsCamera(false);
	SpinThreadsTo({});
	GetWorldTimerManager().ClearTimer(DeathSteps);
	Super::EndPlay(EndPlayReason);
}
