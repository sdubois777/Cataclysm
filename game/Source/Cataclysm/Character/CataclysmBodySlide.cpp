// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmBodySlide.h"

#include "Character/CataclysmEnemyCharacter.h"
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
