// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmBodySlide.h"

#include "Character/CataclysmEnemyCharacter.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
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
		/** And how it is turned so far, in the space of the actor, before the slide moves it. */
		FTransform Turned;
		bool bStepping = false;
	};
	TMap<TWeakObjectPtr<ACataclysmEnemyCharacter>, FTipped>& Tipped()
	{
		static TMap<TWeakObjectPtr<ACataclysmEnemyCharacter>, FTipped> Now;
		return Now;
	}

	const FName HookName(TEXT("HangsOnTheSeenBody"));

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
		if (Left <= 0.0)
		{
			FCataclysmBodySlide::End(&Enemy);
			return;
		}
		MoveTheBody(Enemy, *Its, Its->Start * (Left * Left));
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
		const float Share = FMath::Lerp(Its->From, 1.0f, Falls * Falls) * (1.0f - FMath::SmoothStep(0.0f, 1.0f, Up));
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
	if (Way.Size() < ShortestCm)
	{
		End(Enemy);
		return;
	}
	FSlides& Its = Sliding().FindOrAdd(Enemy);
	Its.Start = Way;
	Its.Seconds = SecondsFor(Way.Size());
	Its.BeganAt = World->GetTimeSeconds();
	// THIS FRAME TOO, or the body is seen for one picture where it ends.
	MoveTheBody(*Enemy, Its, Way);
	if (!Its.bStepping)
	{
		Step(*Enemy);
	}
}

void FCataclysmBodySlide::End(AActor* Moved)
{
	using namespace CataclysmBodySlideFile;
	ACataclysmEnemyCharacter* const Enemy = Sliding().IsEmpty() ? nullptr : Cast<ACataclysmEnemyCharacter>(Moved);
	FSlides* const Its = Enemy ? Sliding().Find(Enemy) : nullptr;
	if (Its)
	{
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
	if (!Its || !Enemy->GetWorld())
	{
		return 0.0f;
	}
	// AS `Step` MOVES IT: what is left of the way is the square of what is left of the time.
	const double LeftThere = FMath::Clamp(FVector::Dist2D(Where, Enemy->GetActorLocation()) / FMath::Max(Its->Start.Size2D(), 1.0), 0.0, 1.0);
	const double At = Its->BeganAt + Its->Seconds * (1.0 - FMath::Sqrt(LeftThere));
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
	Now.FallsAt = Its->BeganAt;
	Now.GetsUpAt = Its->BeganAt + Its->Seconds + LiesOnSeconds;
	if (!Now.bStepping)
	{
		StepTipped(*Enemy);
	}
	return static_cast<float>(Its->BeganAt + Its->Seconds + LiesOnSeconds + GetsUpSeconds - Enemy->GetWorld()->GetTimeSeconds());
}

FTransform FCataclysmBodySlide::TransformNow(const AActor* Moved)
{
	using namespace CataclysmBodySlideFile;
	const ACataclysmEnemyCharacter* const Enemy = Tipped().IsEmpty() ? nullptr : Cast<ACataclysmEnemyCharacter>(Moved);
	const FTipped* const Its = Enemy ? Tipped().Find(const_cast<ACataclysmEnemyCharacter*>(Enemy)) : nullptr;
	const FTransform Slid(OffsetNow(Moved));
	return Its ? Its->Turned * Slid : Slid;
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
