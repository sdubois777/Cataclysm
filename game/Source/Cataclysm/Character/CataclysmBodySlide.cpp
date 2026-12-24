// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmBodySlide.h"

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Character/CataclysmEnemyCharacter.h"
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

	void MoveTheBody(const ACataclysmEnemyCharacter& Enemy, FSlides& Its, const FVector& InTheWorld)
	{
		USkeletalMeshComponent* const Mesh = Enemy.GetMesh();
		// A HEAP OF LOOSE BONES is moved by nobody but itself.
		if (!Mesh || Mesh->IsSimulatingPhysics())
		{
			return;
		}
		// THE ACTOR MAY HAVE TURNED since the last step, so what is taken back is what was put on.
		const FVector Now = Enemy.GetActorTransform().InverseTransformVector(InTheWorld);
		Mesh->SetRelativeLocation(Mesh->GetRelativeLocation() - Its.Moved + Now);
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
		// ONE THAT DIED stays where it is seen. It is kept here, so that whoever leans the body still knows how far it stands off.
		if (UCataclysmSkillEffects::IsDead(&Enemy))
		{
			return;
		}
		const double Left = 1.0 - (World->GetTimeSeconds() - Its->BeganAt) / Its->Seconds;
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
