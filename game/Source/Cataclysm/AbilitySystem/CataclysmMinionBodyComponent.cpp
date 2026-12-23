// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmMinionBodyComponent.h"

#include "AbilitySystem/CataclysmBodyRemains.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSwingTiming.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "TimerManager.h"

namespace CataclysmMinionBodyComponentFile
{
	/** Slower than this, a minion stands. */
	constexpr float WalksAboveCmPerSecond = 10.0f;

	/** How far from the moment a clip strikes a blow may land and still be the one it was begun for. */
	constexpr double MeetsTheBlowWithinSeconds = 0.25;

	/** How much further than its reach an enemy may stand when the clip of the next blow begins: both may still move. */
	constexpr float ReachesForCm = 50.0f;

	/** The rocking back itself, before the return. */
	constexpr double RocksBackInSeconds = 0.05;
}

UCataclysmMinionBodyComponent::UCataclysmMinionBodyComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UCataclysmMinionBodyComponent::Give(ACataclysmMinion& Minion, float FacingYaw)
{
	UWorld* const World = Minion.GetWorld();
	if (!World || Of(&Minion))
	{
		return;
	}
	UCataclysmMinionBodyComponent* const Made = NewObject<UCataclysmMinionBodyComponent>(&Minion, NAME_None, RF_Transient);
	Made->RegisterComponent();
	Made->StandYaw = FacingYaw;
	Made->HeadYaw = FacingYaw;
	Made->PlacedAt = World->GetTimeSeconds();
	Made->ShowTheCone(false);
	World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Made, [Made]() { Made->Dress(); }));
}

UCataclysmMinionBodyComponent* UCataclysmMinionBodyComponent::Of(const AActor* Minion)
{
	return Minion ? Minion->FindComponentByClass<UCataclysmMinionBodyComponent>() : nullptr;
}

void UCataclysmMinionBodyComponent::Armed(const ACataclysmMinion& Minion, bool bArmed)
{
	UCataclysmMinionBodyComponent* const Shown = Of(&Minion);
	// A TRAP MAY BE ARMED AGAIN IN THE MOMENT IT WENT OFF, without having been said to be unarmed between the two.
	if (!Shown || (Shown->bArmed == bArmed && (!bArmed || Shown->WentOffAt == Never)))
	{
		return;
	}
	Shown->bArmed = bArmed;
	Shown->ArmedChangedAt = Shown->Now();
	if (bArmed)
	{
		// WHAT WENT OFF WITH IT IS BACK for a trap that is kept and armed again.
		Shown->WentOffAt = Never;
	}
	Shown->MovesFor(0.0f);
}

void UCataclysmMinionBodyComponent::Strikes(const ACataclysmMinion& Minion, const AActor* Target)
{
	UCataclysmMinionBodyComponent* const Shown = Of(&Minion);
	if (!Shown || !Shown->Body || Shown->bEnded)
	{
		return;
	}
	if (Shown->Skeletal)
	{
		Shown->StrikeWithAClip(Target);
	}
	else
	{
		Shown->StrikeWithParts(Target);
	}
}

void UCataclysmMinionBodyComponent::GoesOff(const ACataclysmMinion& Minion)
{
	if (UCataclysmMinionBodyComponent* const Shown = Of(&Minion))
	{
		Shown->WentOffAt = Shown->Now();
		Shown->MovesFor(ShutsInSeconds);
	}
}

void UCataclysmMinionBodyComponent::Ends(const ACataclysmMinion& Minion, ECataclysmBodyEnd How)
{
	if (UCataclysmMinionBodyComponent* const Shown = Of(&Minion))
	{
		Shown->End(How);
	}
}

void UCataclysmMinionBodyComponent::StandsAlready(const ACataclysmMinion& Minion)
{
	UCataclysmMinionBodyComponent* const Shown = Of(&Minion);
	if (!Shown)
	{
		return;
	}
	Shown->PlacedAt = Never;
	Shown->ArmedChangedAt = Never;
	Shown->StandYaw = static_cast<float>(Minion.GetActorRotation().Yaw);
	Shown->HeadYaw = Shown->StandYaw;
}

void UCataclysmMinionBodyComponent::Dress()
{
	ACataclysmMinion* const Owner = Minion();
	if (!Owner || Body || bEnded)
	{
		return;
	}
	const FCataclysmMinionBody* const Row = FCataclysmMinionBodies::For(*Owner);
	bool bAllHere = Row != nullptr;
	if (Row)
	{
		// EVERY FILE IS ASKED FOR, also after one is missing, so that they load together.
		for (const FString& File : FCataclysmMinionBodies::FilesOf(*Row))
		{
			bAllHere &= FCataclysmReadyAssets::Find(*File) != nullptr;
		}
	}
	if (!bAllHere)
	{
		ShowTheCone(true);
		if (!Row || ++Asks >= AsksAtMost)
		{
			DestroyComponent();
			return;
		}
		GetWorld()->GetTimerManager().SetTimer(AskAgain, this, &UCataclysmMinionBodyComponent::Dress, AskAgainSeconds,
											   /*bLoop=*/false);
		return;
	}

	Body = Row;
	ShowTheCone(false);
	if (Body->Skeletal)
	{
		MakeSkeletal();
	}
	else
	{
		MakeParts();
	}
	// ONLY A BODY THAT TURNS OR WALKS LISTENS.
	if (Skeletal || Head())
	{
		if (USceneComponent* const Root = Owner->GetRootComponent())
		{
			Moving = Root->TransformUpdated.AddUObject(this, &UCataclysmMinionBodyComponent::OnMoved);
		}
	}
}

void UCataclysmMinionBodyComponent::MakeParts()
{
	ACataclysmMinion* const Owner = Minion();
	Stand = NewObject<USceneComponent>(Owner, NAME_None, RF_Transient);
	Stand->SetupAttachment(Owner->GetRootComponent());
	// THE MINION TURNS TO ITS ENEMY WITH ALL OF ITSELF; a machine's stand stays as it was put, and its head turns.
	Stand->SetUsingAbsoluteRotation(true);
	Stand->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -Owner->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()),
										  FRotator(0.0f, StandYaw, 0.0f));
	Stand->RegisterComponent();

	const FName DamageType = FCataclysmMinionBodies::DamageTypeInside(*Owner);
	for (const FCataclysmBodyPart& Part : Body->Parts)
	{
		Parts.Add(FCataclysmMinionBodies::MakePart(*Owner, *Stand, Part, DamageType));
	}
	MovesFor(0.0f);
}

void UCataclysmMinionBodyComponent::MakeSkeletal()
{
	ACataclysmMinion* const Owner = Minion();
	// THE CHARACTER'S OWN MESH COMPONENT, empty until now, so that what is laid on a body finds this one.
	Skeletal = Owner->GetMesh();
	Skeletal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Skeletal->SetGenerateOverlapEvents(false);
	Skeletal->SetRelativeLocationAndRotation(
		FVector(0.0f, 0.0f, -Owner->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()), Body->SkeletalTurned);
	Skeletal->SetSkeletalMeshAsset(FCataclysmReadyAssets::Get<USkeletalMesh>(Body->Skeletal));
	// NO POSE IS WORKED OUT THAT NOBODY SEES, and one far away less often.
	Skeletal->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Skeletal->bEnableUpdateRateOptimizations = true;
	if (UCataclysmCreatureAnimInstance* const Plays = UCataclysmCreatureAnimInstance::UseOn(Skeletal))
	{
		// A CLIP NEVER MOVES THE MINION: where it goes is its brain's.
		Plays->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
	}
	UCataclysmCreatureAnimInstance::PlayLoop(Skeletal, Clip(Body->Clips.Waits), /*bLooping=*/true);
	if (PlacedAt != Never)
	{
		UCataclysmCreatureAnimInstance::PlayOneShot(Skeletal, Clip(Body->Clips.Rises), /*PlayRate=*/1.0f,
													/*BlendInSeconds=*/0.0f);
	}
}

void UCataclysmMinionBodyComponent::End(ECataclysmBodyEnd How)
{
	if (!Body || bEnded)
	{
		return;
	}
	bEnded = true;
	// EVERY BLAST SETS `bGoingOff`, whatever brought it about.
	if (Minion()->bGoingOff)
	{
		How = ECataclysmBodyEnd::Explodes;
	}
	if (UWorld* const World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(Stepping);
		World->GetTimerManager().ClearTimer(NextStrike);
	}
	SetComponentTickEnabled(false);
	ShowNow();
	ACataclysmBodyRemains::TakeOver(*this, How);
	if (Stand)
	{
		Stand->SetVisibility(false, /*bPropagateToChildren=*/true);
	}
	if (Skeletal)
	{
		Skeletal->SetVisibility(false, /*bPropagateToChildren=*/true);
	}
}

void UCataclysmMinionBodyComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	const ACataclysmMinion* const Owner = Minion();
	if (Owner && Owner->GetRootComponent())
	{
		Owner->GetRootComponent()->TransformUpdated.Remove(Moving);
	}
	// A TRAP THAT GOES OFF FOR THE LAST TIME IS DESTROYED IN THE SAME MOMENT. Any other destruction is a clearing away.
	if (Owner && EndPlayReason == EEndPlayReason::Destroyed && GetWorld() && !GetWorld()->bIsTearingDown
		&& (Owner->bGoingOff || WentOffAt == Now()))
	{
		End(ECataclysmBodyEnd::SetOff);
	}
	if (UWorld* const World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
	}
	Super::EndPlay(EndPlayReason);
}

// ==========================================================================
// Parts
// ==========================================================================

const FCataclysmBodyPart* UCataclysmMinionBodyComponent::Head() const
{
	return Body ? Body->Parts.FindByPredicate([](const FCataclysmBodyPart& Each) { return Each.Job == ECataclysmBodyPartJob::Head; })
				: nullptr;
}

FTransform UCataclysmMinionBodyComponent::PartPlaceNow(int32 Index) const
{
	const FCataclysmBodyPart& Part = Body->Parts[Index];
	const double Time = Now();
	const float OpenAfter = Part.Starts + Part.Lasts;
	double Along = Time - PlacedAt;
	if (Part.IsAShot() && ShotIsBackAt != Never)
	{
		Along = Part.Starts + Part.Lasts * (Time - ShotIsBackAt) / LoadsInSeconds;
	}
	else if (Part.Opens == ECataclysmBodyPartOpens::AsArmed)
	{
		// THE WAY BACK is the way there, run backwards; and never armed is closed.
		Along = bArmed ? Time - ArmedChangedAt : (ArmedChangedAt == Never ? 0.0 : OpenAfter - (Time - ArmedChangedAt));
	}
	if (Part.SetOff == ECataclysmBodyPartSetOff::Closes && WentOffAt != Never)
	{
		Along = Part.Starts + Part.Lasts * (1.0 - (Time - WentOffAt) / ShutsInSeconds);
	}
	FTransform Place = Part.PlaceAfter(static_cast<float>(FMath::Clamp(Along, 0.0, static_cast<double>(OpenAfter))));

	const FCataclysmBodyPart* const Turning = Part.GoesWithTheHead() ? Head() : nullptr;
	if (Turning)
	{
		const double Since = Time - StruckAt;
		double Back = 0.0;
		if (Since >= 0.0 && Since < Body->RocksForSeconds)
		{
			using namespace CataclysmMinionBodyComponentFile;
			Back = Since < RocksBackInSeconds ? Since / RocksBackInSeconds
											  : 1.0 - FMath::SmoothStep(RocksBackInSeconds, static_cast<double>(Body->RocksForSeconds), Since);
		}
		// ROUND THE HEAD'S OWN TURNING POINT, whatever stands under it. What hangs below that point goes forward as it tips.
		const FQuat Turn = FRotator(Body->TipsForwardDegrees * Back, HeadYaw - StandYaw, 0.0).Quaternion();
		const FVector Rocked = Turn.RotateVector(Place.GetLocation() - Turning->OpenAt)
			- FRotator(0.0f, HeadYaw - StandYaw, 0.0f).RotateVector(FVector(Body->RocksBackCm * Back, 0.0, 0.0));
		Place.SetLocation(Turning->OpenAt + Rocked);
		Place.SetRotation(Turn * Place.GetRotation());
	}
	return Place;
}

bool UCataclysmMinionBodyComponent::PartIsSeenNow(int32 Index) const
{
	const FCataclysmBodyPart& Part = Body->Parts[Index];
	return !(Part.IsAShot() && Now() < ShotIsBackAt)
		&& !(Part.SetOff == ECataclysmBodyPartSetOff::Hidden && WentOffAt != Never);
}

void UCataclysmMinionBodyComponent::ShowNow()
{
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		if (UStaticMeshComponent* const Part = Parts[Index])
		{
			Part->SetRelativeTransform(PartPlaceNow(Index));
			Part->SetVisibility(PartIsSeenNow(Index));
		}
	}
}

void UCataclysmMinionBodyComponent::MovesFor(float Seconds)
{
	if (!Stand || bEnded)
	{
		return;
	}
	// AND AS LONG AS ANY PART OPENS OR SHUTS, whichever moment began it.
	for (const FCataclysmBodyPart& Part : Body->Parts)
	{
		const double Began = Part.Opens == ECataclysmBodyPartOpens::AsArmed ? ArmedChangedAt : PlacedAt;
		MovesUntil = FMath::Max(MovesUntil, Began + Part.Starts + Part.Lasts);
	}
	MovesUntil = FMath::Max(MovesUntil, Now() + Seconds);
	ShowNow();
	SetComponentTickEnabled(MovesUntil > Now());
}

void UCataclysmMinionBodyComponent::TickComponent(float DeltaTime, ELevelTick TickType,
												  FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	ShowNow();
	// AFTER THE LAST PLACING, which this frame made at or past the end.
	if (Now() >= MovesUntil)
	{
		SetComponentTickEnabled(false);
	}
}

void UCataclysmMinionBodyComponent::StrikeWithParts(const AActor* Target)
{
	StruckAt = Now();
	if (Target && Head())
	{
		// A SHOT LEAVES TOWARD ITS ENEMY, however far the head had come.
		HeadYaw = static_cast<float>((Target->GetActorLocation() - Minion()->GetActorLocation()).Rotation().Yaw);
	}
	if (Body->Parts.ContainsByPredicate([](const FCataclysmBodyPart& Each) { return Each.IsAShot(); }))
	{
		const float Until = FMath::Max(0.0f, SecondsBetweenStrikes(Target) - LoadsInSeconds);
		ShotIsBackAt = StruckAt + Until;
		GetWorld()->GetTimerManager().SetTimer(
			NextStrike, FTimerDelegate::CreateWeakLambda(this, [this]() { MovesFor(LoadsInSeconds); }),
			FMath::Max(Until, UE_KINDA_SMALL_NUMBER), /*bLoop=*/false);
	}
	MovesFor(Head() ? Body->RocksForSeconds : 0.0f);
}

// ==========================================================================
// Turning and walking
// ==========================================================================

void UCataclysmMinionBodyComponent::OnMoved(USceneComponent*, EUpdateTransformFlags, ETeleportType)
{
	UWorld* const World = GetWorld();
	if (!World || bEnded || World->GetTimerManager().IsTimerActive(Stepping) || !HasMoreToStep())
	{
		return;
	}
	Step();
	World->GetTimerManager().SetTimer(Stepping, this, &UCataclysmMinionBodyComponent::Step, StepSeconds, /*bLoop=*/true);
}

TOptional<float> UCataclysmMinionBodyComponent::WantedHeadYaw() const
{
	// ONLY ONCE ITS BRAIN HAS FACED SOMETHING (`ACataclysmEnemyController::FaceTarget`): until then its controller looks
	// north because nobody told it anything.
	const ACataclysmMinion* const Owner = Minion();
	const UCharacterMovementComponent* const Movement = Owner ? Owner->GetCharacterMovement() : nullptr;
	const AController* const Brain = Owner ? Owner->GetController() : nullptr;
	return Movement && Brain && Movement->bUseControllerDesiredRotation
		? TOptional<float>(static_cast<float>(Brain->GetControlRotation().Yaw))
		: TOptional<float>();
}

bool UCataclysmMinionBodyComponent::HasMoreToStep() const
{
	if (Skeletal)
	{
		return bWalks || Minion()->GetVelocity().Size2D() > CataclysmMinionBodyComponentFile::WalksAboveCmPerSecond;
	}
	const TOptional<float> Wanted = WantedHeadYaw();
	return Wanted && FMath::Abs(FMath::FindDeltaAngleDegrees(HeadYaw, *Wanted)) > 1.0f;
}

void UCataclysmMinionBodyComponent::Step()
{
	if (Skeletal)
	{
		const float Pace = static_cast<float>(Minion()->GetVelocity().Size2D());
		const bool bNow = Pace > CataclysmMinionBodyComponentFile::WalksAboveCmPerSecond;
		if (bNow != bWalks)
		{
			bWalks = bNow;
			UCataclysmCreatureAnimInstance::PlayLoop(Skeletal, Clip(bWalks ? Body->Clips.Walks : Body->Clips.Waits),
													 /*bLooping=*/true);
		}
		if (bWalks && Body->Clips.WalkMadeCmPerSecond > 0.0f)
		{
			UCataclysmCreatureAnimInstance::SetLoopPlayRate(Skeletal, Pace / Body->Clips.WalkMadeCmPerSecond);
		}
	}
	else if (const TOptional<float> Wanted = WantedHeadYaw())
	{
		HeadYaw += FMath::Clamp(FMath::FindDeltaAngleDegrees(HeadYaw, *Wanted), -HeadStepDegrees, HeadStepDegrees);
		ShowNow();
	}
	if (!HasMoreToStep())
	{
		GetWorld()->GetTimerManager().ClearTimer(Stepping);
	}
}

// ==========================================================================
// Striking with a clip
// ==========================================================================

UAnimSequence* UCataclysmMinionBodyComponent::Clip(const TCHAR* Path) const
{
	return FCataclysmReadyAssets::Get<UAnimSequence>(Path);
}

float UCataclysmMinionBodyComponent::SecondsBetweenStrikes(const AActor* Target) const
{
	const ACataclysmMinion* const Owner = Minion();
	return Owner->SecondsBetweenAttacks() * UCataclysmCommand::AttackIntervalScaleFor(Owner, Target);
}

void UCataclysmMinionBodyComponent::HowItSwings(const UAnimSequence& Swing, const AActor* Target, float& OutRate,
												float& OutStrikeSeconds) const
{
	const float Between = SecondsBetweenStrikes(Target);
	OutRate = Between > 0.0f ? FMath::Max(1.0f, Swing.GetPlayLength() / Between) : 1.0f;
	const float Marked = UCataclysmSwingTiming::MarkedStrikeSeconds(&Swing);
	OutStrikeSeconds = Marked >= 0.0f ? Marked : Swing.GetPlayLength() * UCataclysmSwingTiming::UnmarkedStrikeFraction;
}

void UCataclysmMinionBodyComponent::StrikeWithAClip(const AActor* Target)
{
	UAnimSequence* const Swing = Clip(Body->Clips.Strikes);
	if (!Swing)
	{
		return;
	}
	const double Time = Now();
	float Rate = 1.0f;
	float Strike = 0.0f;
	HowItSwings(*Swing, Target, Rate, Strike);
	if (FMath::Abs(Time - ClipStrikesAt) > CataclysmMinionBodyComponentFile::MeetsTheBlowWithinSeconds)
	{
		// NOBODY KNEW OF THIS BLOW BEFORE IT LANDED: the first one, or one its commander's skill called for.
		UCataclysmCreatureAnimInstance::PlayOneShot(Skeletal, Swing, Rate, FirstStrikeBlendSeconds,
													UCataclysmCreatureAnimInstance::DefaultBlendSeconds, Strike,
													/*bThenItsBeginning=*/false);
		ClipStrikesAt = Time;
	}
	const float Ahead = SecondsBetweenStrikes(Target) - Strike / Rate;
	if (Ahead > 0.0f)
	{
		GetWorld()->GetTimerManager().SetTimer(
			NextStrike,
			FTimerDelegate::CreateWeakLambda(this, [this, At = TWeakObjectPtr<const AActor>(Target)]() { BeginTheNextStrike(At); }),
			Ahead, /*bLoop=*/false);
	}
}

void UCataclysmMinionBodyComponent::BeginTheNextStrike(TWeakObjectPtr<const AActor> Target)
{
	const ACataclysmMinion* const Owner = Minion();
	const AActor* const Enemy = Target.Get();
	UAnimSequence* const Swing = Clip(Body->Clips.Strikes);
	if (bEnded || !Swing || !Enemy || UCataclysmSkillEffects::IsDead(Enemy) || UCataclysmSkillEffects::IsDead(Owner)
		|| UCataclysmSkillEffects::CannotAct(Owner)
		|| FVector::Dist2D(Enemy->GetActorLocation(), Owner->GetActorLocation()) - Enemy->GetSimpleCollisionRadius()
			> Owner->AttackReachCm() + CataclysmMinionBodyComponentFile::ReachesForCm)
	{
		return;
	}
	float Rate = 1.0f;
	float Strike = 0.0f;
	HowItSwings(*Swing, Enemy, Rate, Strike);
	if (UCataclysmCreatureAnimInstance::PlayOneShot(Skeletal, Swing, Rate) > 0.0f)
	{
		ClipStrikesAt = Now() + Strike / Rate;
	}
}

// ==========================================================================

ACataclysmMinion* UCataclysmMinionBodyComponent::Minion() const
{
	return Cast<ACataclysmMinion>(GetOwner());
}

double UCataclysmMinionBodyComponent::Now() const
{
	const UWorld* const World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.0;
}

void UCataclysmMinionBodyComponent::ShowTheCone(bool bShown) const
{
	if (const ACataclysmMinion* const Owner = Minion(); Owner && Owner->PlaceholderBody)
	{
		Owner->PlaceholderBody->SetVisibility(bShown);
	}
}
