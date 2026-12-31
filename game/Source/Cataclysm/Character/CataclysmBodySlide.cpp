// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmBodySlide.h"

#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmSeenBody.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "TimerManager.h"

namespace CataclysmBodySlideFile
{
	struct FSlides
	{
		/** From where the actor stands to where the body is seen as it begins, in the world. */
		FVector Start = FVector::ZeroVector;
		/** And what the body has been moved by so far, in the space of the actor. */
		FVector Moved = FVector::ZeroVector;
		double BeganAt = 0.0;
		float Seconds = 0.0f;
		/** So high in the middle of its way: a heave. */
		float HighCm = 0.0f;
		/** On a spear: so high it will be heaved as the rules put it down, and nought for one that is nailed where it hangs. */
		float HeavesCm = 0.0f;
		/** On a spear: `Start` is how far it is taken from where it stands, and it stays there. */
		bool bHangs = false;
		bool bStepping = false;
	};
	TMap<TWeakObjectPtr<ACataclysmEnemyCharacter>, FSlides>& Sliding()
	{
		static TMap<TWeakObjectPtr<ACataclysmEnemyCharacter>, FSlides> Now;
		return Now;
	}

	/** One that lies on its back. */
	struct FTipped
	{
		/** The way it falls, in the world. */
		FVector Way = FVector::ForwardVector;
		double FallsAt = 0.0;
		double GetsUpAt = 0.0;
		/** How far over it is, from nought to one, and how far it was as it was last kicked. */
		float Share = 0.0f;
		float From = 0.0f;
		/** How far over it goes: all the way, or only leaning back on a spear. */
		float Most = 1.0f;
		/** And how it is turned so far, in the space of the actor, before the slide moves it. */
		FTransform Turned;
		bool bStepping = false;
	};
	TMap<TWeakObjectPtr<ACataclysmEnemyCharacter>, FTipped>& Tipped()
	{
		static TMap<TWeakObjectPtr<ACataclysmEnemyCharacter>, FTipped> Now;
		return Now;
	}

	/** One of the player's side that is dragged by its chest. */
	struct FLeans
	{
		/** The way it leans, in the world. */
		FVector Way = FVector::ForwardVector;
		double BeganAt = 0.0;
		double UpAt = 0.0;
		/** How far over it is, from nought to one, and how far it was as this drag began. */
		float Share = 0.0f;
		float From = 0.0f;
		/** And how it is turned so far, in the space of the actor. */
		FTransform Turned;
		bool bStepping = false;
	};
	TMap<TWeakObjectPtr<ACharacter>, FLeans>& Leaning()
	{
		static TMap<TWeakObjectPtr<ACharacter>, FLeans> Now;
		return Now;
	}
	const FLeans* LeanOf(const AActor* One)
	{
		const ACharacter* const Body = Leaning().IsEmpty() ? nullptr : Cast<ACharacter>(One);
		return Body ? Leaning().Find(const_cast<ACharacter*>(Body)) : nullptr;
	}

	void StepLeaning(ACharacter& Body)
	{
		FLeans* const Its = Leaning().Find(&Body);
		UWorld* const World = Body.GetWorld();
		USkeletalMeshComponent* const Mesh = Body.GetMesh();
		if (!Its || !World || !Mesh || Mesh->IsSimulatingPhysics())
		{
			Leaning().Remove(&Body);
			return;
		}
		Its->bStepping = false;
		const double Now = World->GetTimeSeconds();
		const float Over = FMath::Clamp(static_cast<float>(Now - Its->BeganAt) / FCataclysmBodySlide::LeansWithinSeconds, 0.0f, 1.0f);
		const float Up = FMath::Clamp(static_cast<float>(Now - Its->UpAt) / FCataclysmBodySlide::StandsUpSeconds, 0.0f, 1.0f);
		Its->Share = FMath::Lerp(Its->From, 1.0f, Over) * (1.0f - FMath::SmoothStep(0.0f, 1.0f, Up));
		const FVector Feet(0.0, 0.0, -Body.GetSimpleCollisionHalfHeight() / FMath::Max(Body.GetActorScale3D().Z, 0.01));
		const FVector Local = Body.GetActorTransform().InverseTransformVectorNoScale(Its->Way).GetSafeNormal2D();
		const FQuat Tips(FVector::CrossProduct(FVector::UpVector, Local).GetSafeNormal(), FMath::DegreesToRadians(FCataclysmBodySlide::LeansDegrees * Its->Share));
		const FTransform Turned = Up >= 1.0f ? FTransform::Identity : FTransform(-Feet) * FTransform(Tips) * FTransform(Feet);
		Mesh->SetRelativeTransform(Mesh->GetRelativeTransform() * Its->Turned.Inverse() * Turned);
		Its->Turned = Turned;
		if (Up >= 1.0f)
		{
			Leaning().Remove(&Body);
			return;
		}
		Its->bStepping = true;
		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(&Body, [&Body]() { StepLeaning(Body); }));
	}

	const FName HookName(TEXT("HangsOnTheSeenBody"));

	/** One that hangs on a spear so long after the run has ended is let go: whoever ran with it is gone. */
	constexpr float ForgottenAfterSeconds = 0.5f;

	/** The part its looks hang on, or null while nothing has hung on it. */
	USceneComponent* HookOf(const ACataclysmEnemyCharacter& Enemy)
	{
		return FindObjectFast<USceneComponent>(const_cast<ACataclysmEnemyCharacter*>(&Enemy), HookName);
	}

	void MoveTheBody(const ACataclysmEnemyCharacter& Enemy, FSlides& Its, const FVector& InTheWorld)
	{
		USkeletalMeshComponent* const Mesh = Enemy.GetMesh();
		// THE ACTOR MAY HAVE TURNED since the last step, so what is taken back is what was put on.
		const FVector Now = Enemy.GetActorTransform().InverseTransformVector(InTheWorld);
		// A HEAP OF LOOSE BONES is moved by nobody but itself.
		if (Mesh && !Mesh->IsSimulatingPhysics())
		{
			Mesh->SetRelativeLocation(Mesh->GetRelativeLocation() - Its.Moved + Now);
		}
		if (USceneComponent* const Hook = HookOf(Enemy))
		{
			Hook->SetRelativeLocation(Now);
		}
		Its.Moved = Now;
	}

	void Step(ACataclysmEnemyCharacter& Enemy)
	{
		FSlides* const Its = Sliding().Find(&Enemy);
		UWorld* const World = Enemy.GetWorld();
		if (!Its || !World)
		{
			return;
		}
		Its->bStepping = false;
		const double Left = FMath::Min(1.0 - (World->GetTimeSeconds() - Its->BeganAt) / Its->Seconds, 1.0);
		if (Its->bHangs && World->GetTimeSeconds() > Its->BeganAt + Its->Seconds + ForgottenAfterSeconds)
		{
			FCataclysmBodySlide::LetGo(&Enemy);
			return;
		}
		if (Its->bHangs)
		{
			MoveTheBody(Enemy, *Its, Its->Start * (1.0 - FMath::Max(Left, 0.0)));
		}
		else if (Left <= 0.0)
		{
			FCataclysmBodySlide::End(&Enemy);
			return;
		}
		else
		{
			// HEAVED OVER it goes as evenly as it is thrown, and in a bow.
			MoveTheBody(Enemy, *Its, Its->HighCm > 0.0f ? Its->Start * Left + FVector(0.0, 0.0, Its->HighCm * 4.0 * Left * (1.0 - Left)) : Its->Start * (Left * Left));
		}
		Its->bStepping = true;
		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(&Enemy, [&Enemy]() { Step(Enemy); }));
	}

	/** Turned round its feet, and lifted by half of what it is thick, so that it lies on the floor and not in it. */
	FTransform LiesAt(const ACataclysmEnemyCharacter& Enemy, const FVector& Way, float Share)
	{
		constexpr double HalfAsThickCm = 15.0;
		const double Size = FMath::Max(Enemy.GetActorScale3D().Z, 0.01);
		const FVector Feet(0.0, 0.0, -Enemy.GetSimpleCollisionHalfHeight() / Size);
		const FVector Local = Enemy.GetActorTransform().InverseTransformVectorNoScale(Way).GetSafeNormal2D();
		const FQuat Over(FVector::CrossProduct(FVector::UpVector, Local).GetSafeNormal(), FMath::DegreesToRadians(FCataclysmBodySlide::FallsOverDegrees * Share));
		return FTransform(-Feet) * FTransform(Over) * FTransform(Feet + FVector(0.0, 0.0, HalfAsThickCm / Size * Share));
	}

	void StepTipped(ACataclysmEnemyCharacter& Enemy)
	{
		FTipped* const Its = Tipped().Find(&Enemy);
		UWorld* const World = Enemy.GetWorld();
		USkeletalMeshComponent* const Mesh = Enemy.GetMesh();
		if (!Its || !World || !Mesh || Mesh->IsSimulatingPhysics())
		{
			// A HEAP OF LOOSE BONES lies as it lies.
			Tipped().Remove(&Enemy);
			return;
		}
		Its->bStepping = false;
		const double Now = World->GetTimeSeconds();
		if (UCataclysmSkillEffects::IsDead(&Enemy))
		{
			// ITS DEATH LAYS IT DOWN from here on, and not twice.
			Its->GetsUpAt = FMath::Min(Its->GetsUpAt, Now);
		}
		const float Falls = FMath::Clamp(static_cast<float>(Now - Its->FallsAt) / FCataclysmBodySlide::FallsOverSeconds, 0.0f, 1.0f);
		const float Up = FMath::Clamp(static_cast<float>(Now - Its->GetsUpAt) / FCataclysmBodySlide::GetsUpSeconds, 0.0f, 1.0f);
		const float Share = FMath::Lerp(Its->From, Its->Most, Falls * Falls) * (1.0f - FMath::SmoothStep(0.0f, 1.0f, Up));
		const FTransform Turned = Up >= 1.0f ? FTransform::Identity : LiesAt(Enemy, Its->Way, Share);
		const FTransform Slid(FCataclysmBodySlide::OffsetNow(&Enemy));
		Mesh->SetRelativeTransform(Mesh->GetRelativeTransform() * Slid.Inverse() * Its->Turned.Inverse() * Turned * Slid);
		Its->Turned = Turned;
		Its->Share = Share;
		if (Up >= 1.0f)
		{
			Tipped().Remove(&Enemy);
			return;
		}
		Its->bStepping = true;
		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(&Enemy, [&Enemy]() { StepTipped(Enemy); }));
	}
}

float FCataclysmBodySlide::SecondsFor(double WayCm)
{
	return FMath::Min(LeastSeconds + SecondsPerMetre * static_cast<float>(WayCm) / 100.0f, MostSeconds);
}

void FCataclysmBodySlide::From(AActor* Moved, const FVector& Before)
{
	using namespace CataclysmBodySlideFile;
	ACataclysmEnemyCharacter* const Enemy = Cast<ACataclysmEnemyCharacter>(Moved);
	UWorld* const World = Enemy ? Enemy->GetWorld() : nullptr;
	if (!World || !Enemy->GetMesh())
	{
		return;
	}
	for (auto It = Sliding().CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	const FVector Way = Before + Enemy->GetActorTransform().TransformVector(OffsetNow(Enemy)) - Enemy->GetActorLocation();
	// OFF THE SPEAR IT HUNG ON, up and down again. NOT ONE THAT THE RULES MOVED ONLY PART OF THE WAY: that one slides there from the spear.
	const FSlides* const Hung = Sliding().Find(Enemy);
	const float HeavesCm = Hung && Hung->bHangs && Way.Size() <= HeavedNoFartherCm ? Hung->HeavesCm : 0.0f;
	const bool bHeaved = HeavesCm > 0.0f;
	if (Way.Size() < ShortestCm && !bHeaved)
	{
		End(Enemy);
		return;
	}
	FSlides& Its = Sliding().FindOrAdd(Enemy);
	FTipped* const Leans = Its.bHangs ? Tipped().Find(Enemy) : nullptr;
	Its.bHangs = false;
	Its.HighCm = HeavesCm;
	Its.Start = Way;
	Its.Seconds = bHeaved ? HeaveSeconds : SecondsFor(Way.Size());
	Its.BeganAt = World->GetTimeSeconds();
	if (Leans && bHeaved)
	{
		// SLAMMED DOWN, IT LIES ON ITS BACK: it goes all the way over while it is in the air, lies as it landed, and only then gets up.
		Leans->From = Leans->Share;
		Leans->Most = 1.0f;
		Leans->FallsAt = Its.BeganAt;
		Leans->GetsUpAt = Its.BeganAt + HeaveSeconds + LiesSlammedSeconds;
	}
	else if (Leans)
	{
		Leans->GetsUpAt = Its.BeganAt;
	}
	// THIS FRAME TOO, or the body is seen for one picture where it ends.
	MoveTheBody(*Enemy, Its, Way);
	if (!Its.bStepping)
	{
		Step(*Enemy);
	}
}

void FCataclysmBodySlide::HangOnASpear(AActor* Carried, const FVector& By, float After, float Seconds, float HeavesCm)
{
	using namespace CataclysmBodySlideFile;
	ACataclysmEnemyCharacter* const Enemy = Cast<ACataclysmEnemyCharacter>(Carried);
	UWorld* const World = Enemy ? Enemy->GetWorld() : nullptr;
	if (!World || !Enemy->GetMesh() || Seconds <= 0.0f || By.Size() < ShortestCm)
	{
		return;
	}
	// A SLIDE IT IS STILL IN ENDS: the spear takes it from where it stands.
	End(Enemy);
	FSlides& Its = Sliding().FindOrAdd(Enemy);
	Its.Start = By;
	Its.Seconds = Seconds;
	Its.BeganAt = World->GetTimeSeconds() + FMath::Max(After, 0.0f);
	Its.bHangs = true;
	Its.HeavesCm = HeavesCm;
	// LEANING BACK, the way it is pushed.
	FTipped& Leans = Tipped().FindOrAdd(Enemy);
	Leans.Way = By.GetSafeNormal2D();
	Leans.From = Leans.Share;
	Leans.Most = HangsLeaningShare;
	Leans.FallsAt = Its.BeganAt;
	Leans.GetsUpAt = Its.BeganAt + Seconds + ForgottenAfterSeconds;
	if (!Leans.bStepping)
	{
		StepTipped(*Enemy);
	}
	Step(*Enemy);
}

void FCataclysmBodySlide::LetGo(AActor* Carried)
{
	using namespace CataclysmBodySlideFile;
	ACataclysmEnemyCharacter* const Enemy = HangsOnASpear(Carried) ? Cast<ACataclysmEnemyCharacter>(Carried) : nullptr;
	if (!Enemy || !Enemy->GetWorld())
	{
		return;
	}
	Sliding().FindChecked(Enemy).bHangs = false;
	if (FTipped* const Leans = Tipped().Find(Enemy))
	{
		Leans->GetsUpAt = Enemy->GetWorld()->GetTimeSeconds();
	}
	From(Enemy, Enemy->GetActorLocation());
}

bool FCataclysmBodySlide::HangsOnASpear(const AActor* One)
{
	using namespace CataclysmBodySlideFile;
	const ACataclysmEnemyCharacter* const Enemy = Sliding().IsEmpty() ? nullptr : Cast<ACataclysmEnemyCharacter>(One);
	const FSlides* const Its = Enemy ? Sliding().Find(const_cast<ACataclysmEnemyCharacter*>(Enemy)) : nullptr;
	return Its && Its->bHangs;
}

void FCataclysmBodySlide::End(AActor* Moved)
{
	using namespace CataclysmBodySlideFile;
	ACataclysmEnemyCharacter* const Enemy = Sliding().IsEmpty() ? nullptr : Cast<ACataclysmEnemyCharacter>(Moved);
	FSlides* const Its = Enemy ? Sliding().Find(Enemy) : nullptr;
	if (Its)
	{
		// TAKEN OFF A SPEAR it stands up again, whatever took it off.
		if (FTipped* const Leans = Its->bHangs && Enemy->GetWorld() ? Tipped().Find(Enemy) : nullptr)
		{
			Leans->GetsUpAt = FMath::Min(Leans->GetsUpAt, Enemy->GetWorld()->GetTimeSeconds());
		}
		MoveTheBody(*Enemy, *Its, FVector::ZeroVector);
		Sliding().Remove(Enemy);
	}
}

FVector FCataclysmBodySlide::OffsetNow(const AActor* Moved)
{
	using namespace CataclysmBodySlideFile;
	const ACataclysmEnemyCharacter* const Enemy = Sliding().IsEmpty() ? nullptr : Cast<ACataclysmEnemyCharacter>(Moved);
	const FSlides* const Its = Enemy ? Sliding().Find(const_cast<ACataclysmEnemyCharacter*>(Enemy)) : nullptr;
	return Its ? Its->Moved : FVector::ZeroVector;
}

FVector FCataclysmBodySlide::SeenAt(const AActor& One)
{
	return One.GetActorLocation() + One.GetActorTransform().TransformVector(OffsetNow(&One));
}

float FCataclysmBodySlide::SecondsUntilSeenAt(const AActor* Moved, const FVector& Where)
{
	using namespace CataclysmBodySlideFile;
	const ACataclysmEnemyCharacter* const Enemy = Sliding().IsEmpty() ? nullptr : Cast<ACataclysmEnemyCharacter>(Moved);
	const FSlides* const Its = Enemy ? Sliding().Find(const_cast<ACataclysmEnemyCharacter*>(Enemy)) : nullptr;
	if (!Its || Its->bHangs || !Enemy->GetWorld())
	{
		return 0.0f;
	}
	// AS `Step` MOVES IT: what is left of the way is the square of what is left of the time.
	const double LeftThere = FMath::Clamp(FVector::Dist2D(Where, Enemy->GetActorLocation()) / FMath::Max(Its->Start.Size2D(), 1.0), 0.0, 1.0);
	const double At = Its->BeganAt + Its->Seconds * (1.0 - (Its->HighCm > 0.0f ? LeftThere : FMath::Sqrt(LeftThere)));
	return static_cast<float>(FMath::Max(At - Enemy->GetWorld()->GetTimeSeconds(), 0.0));
}

void FCataclysmBodySlide::Wait(const AActor* Moved, float Seconds)
{
	using namespace CataclysmBodySlideFile;
	const ACataclysmEnemyCharacter* const Enemy = Sliding().IsEmpty() ? nullptr : Cast<ACataclysmEnemyCharacter>(Moved);
	if (FSlides* const Its = Enemy ? Sliding().Find(const_cast<ACataclysmEnemyCharacter*>(Enemy)) : nullptr)
	{
		Its->BeganAt += FMath::Max(Seconds, 0.0f);
	}
}

float FCataclysmBodySlide::Tip(AActor* Moved, const FVector& Stood)
{
	using namespace CataclysmBodySlideFile;
	ACataclysmEnemyCharacter* const Enemy = Sliding().IsEmpty() ? nullptr : Cast<ACataclysmEnemyCharacter>(Moved);
	const FSlides* const Its = Enemy ? Sliding().Find(Enemy) : nullptr;
	const FVector Way = Enemy ? (Enemy->GetActorLocation() - Stood).GetSafeNormal2D() : FVector::ZeroVector;
	if (!Its || !Enemy->GetWorld() || Way.IsNearlyZero())
	{
		return 0.0f;
	}
	for (auto It = Tipped().CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	// KICKED AGAIN it goes on from how far over it is, and the way it fell.
	const bool bLiesAlready = Tipped().Contains(Enemy);
	FTipped& Now = Tipped().FindOrAdd(Enemy);
	if (!bLiesAlready)
	{
		Now.Way = Way;
	}
	Now.From = Now.Share;
	Now.Most = 1.0f;
	Now.FallsAt = Its->BeganAt;
	Now.GetsUpAt = Its->BeganAt + Its->Seconds + LiesOnSeconds;
	if (!Now.bStepping)
	{
		StepTipped(*Enemy);
	}
	return static_cast<float>(Its->BeganAt + Its->Seconds + LiesOnSeconds + GetsUpSeconds - Enemy->GetWorld()->GetTimeSeconds());
}

void FCataclysmBodySlide::Lean(AActor* Dragged, const FVector& Toward, float Seconds)
{
	using namespace CataclysmBodySlideFile;
	ACharacter* const Body = Cast<ACharacter>(Dragged);
	UWorld* const World = Body ? Body->GetWorld() : nullptr;
	const FVector Way = Body ? (Toward - Body->GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
	if (!World || !Body->GetMesh() || Body->IsA<ACataclysmEnemyCharacter>() || Way.IsNearlyZero())
	{
		return;
	}
	for (auto It = Leaning().CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	FLeans& Its = Leaning().FindOrAdd(Body);
	Its.Way = Way;
	Its.From = Its.Share;
	Its.BeganAt = World->GetTimeSeconds();
	Its.UpAt = Its.BeganAt + Seconds;
	if (!Its.bStepping)
	{
		StepLeaning(*Body);
	}
}

void FCataclysmBodySlide::EndLean(const AActor* Dragged)
{
	using namespace CataclysmBodySlideFile;
	FLeans* const Its = const_cast<FLeans*>(LeanOf(Dragged));
	if (Its && Dragged->GetWorld())
	{
		Its->UpAt = FMath::Min(Its->UpAt, Dragged->GetWorld()->GetTimeSeconds());
	}
}

FVector FCataclysmBodySlide::ChestSeenAt(const AActor& One)
{
	// A THIRD OF THE WAY FROM THE MIDDLE TO THE TOP OF ITS HEAD, OF THE BODY THAT IS SEEN (2026-12-30): a hound's chest was 143 cm over the floor, above
	// its back. The same as ever for one that states no height.
	const double Size = FMath::Max(One.GetActorScale3D().Z, 0.01);
	const FVector Chest(0.0, 0.0, (FCataclysmSeenBody::MiddleOverTheCapsulesCm(One) + FCataclysmSeenBody::HeightCm(One) * 0.5 * 0.35) / Size);
	return One.GetActorTransform().TransformPosition(TransformNow(&One).TransformPosition(Chest));
}

FTransform FCataclysmBodySlide::TransformNow(const AActor* Moved)
{
	using namespace CataclysmBodySlideFile;
	if (const FLeans* const Leans = LeanOf(Moved))
	{
		return Leans->Turned;
	}
	const ACataclysmEnemyCharacter* const Enemy = Tipped().IsEmpty() ? nullptr : Cast<ACataclysmEnemyCharacter>(Moved);
	const FTipped* const Its = Enemy ? Tipped().Find(const_cast<ACataclysmEnemyCharacter*>(Enemy)) : nullptr;
	const FTransform Slid(OffsetNow(Moved));
	return Its ? Its->Turned * Slid : Slid;
}

FTransform FCataclysmBodySlide::StandsByTheRules(const USceneComponent& Body)
{
	using namespace CataclysmBodySlideFile;
	const FTransform& Drawn = Body.GetComponentTransform();
	const AActor* const Whose = Body.GetOwner();
	// ASKED FOR EVERY CREATURE IN EVERY SEARCH, and nearly always nothing slides.
	if (!Whose || (Sliding().IsEmpty() && Tipped().IsEmpty() && Leaning().IsEmpty()))
	{
		return Drawn;
	}
	const FTransform Moved = TransformNow(Whose);
	return Moved.Equals(FTransform::Identity) ? Drawn : Drawn.GetRelativeTransform(Whose->GetActorTransform()) * Moved.Inverse() * Whose->GetActorTransform();
}

USceneComponent* FCataclysmBodySlide::HangsOn(const AActor& One)
{
	using namespace CataclysmBodySlideFile;
	const ACataclysmEnemyCharacter* const Enemy = Cast<ACataclysmEnemyCharacter>(&One);
	USceneComponent* const Root = One.GetRootComponent();
	if (!Enemy || !Root || !One.GetWorld())
	{
		return Root;
	}
	if (USceneComponent* const Known = HookOf(*Enemy))
	{
		return Known;
	}
	USceneComponent* const Made = NewObject<USceneComponent>(const_cast<ACataclysmEnemyCharacter*>(Enemy), HookName, RF_Transient);
	Made->SetupAttachment(Root);
	Made->SetRelativeLocation(OffsetNow(Enemy));
	Made->RegisterComponent();
	return Made;
}
