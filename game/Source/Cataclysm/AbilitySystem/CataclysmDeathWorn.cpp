// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathWorn.h"

#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"

namespace CataclysmDeathWornFile
{
	constexpr float AskEverySeconds = 0.2f;
}

ACataclysmDeathWorn::ACataclysmDeathWorn()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	PrimaryActorTick.bCanEverTick = false;
	SetCanBeDamaged(false);
}

ACataclysmDeathWorn* ACataclysmDeathWorn::Find(const UWorld* World)
{
	if (World)
	{
		for (TActorIterator<ACataclysmDeathWorn> It(World); It; ++It)
		{
			if (IsValid(*It))
			{
				return *It;
			}
		}
	}
	return nullptr;
}

ACataclysmDeathWorn* ACataclysmDeathWorn::In(UWorld* World)
{
	if (!World || World->bIsTearingDown)
	{
		return nullptr;
	}
	if (ACataclysmDeathWorn* There = Find(World))
	{
		return There;
	}
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Parameters.ObjectFlags |= RF_Transient;
	return World->SpawnActor<ACataclysmDeathWorn>(StaticClass(), FTransform::Identity, Parameters);
}

void ACataclysmDeathWorn::KeepWhile(const AActor& Enemy, FName Sign, const FGameplayTag& Tag, TFunction<void()> AtTheEnd, int32 Most)
{
	const int32 AtOnce = Most > 0 ? Most : ACataclysmModelLook::MostEnemies;
	const auto IsThisSign = [Sign](const FKept& One) { return One.Sign == Sign; };
	if (!IsKept(Enemy, Sign) && Kept.FilterByPredicate(IsThisSign).Num() >= AtOnce)
	{
		// THE LIST IS IN THE ORDER THEY CAME.
		const int32 Oldest = Kept.IndexOfByPredicate(IsThisSign);
		const FKept Goes = MoveTemp(Kept[Oldest]);
		Kept.RemoveAt(Oldest);
		if (Goes.Body.IsValid())
		{
			Goes.AtTheEnd();
		}
	}
	FKept* There = Kept.FindByPredicate([&](const FKept& One) { return One.Sign == Sign && One.Body.Get() == &Enemy; });
	FKept& One = There ? *There : Kept.AddDefaulted_GetRef();
	One.Body = &Enemy;
	One.Sign = Sign;
	One.Tag = Tag;
	One.AtTheEnd = MoveTemp(AtTheEnd);
	if (!GetWorldTimerManager().IsTimerActive(Asking))
	{
		// THE FIRST TIME AFTER AS LONG, because a condition may be laid just after its blow is drawn.
		GetWorldTimerManager().SetTimer(Asking, this, &ACataclysmDeathWorn::AskWhatIsKept, CataclysmDeathWornFile::AskEverySeconds, /*bLoop=*/true);
	}
}

bool ACataclysmDeathWorn::IsKept(const AActor& Enemy, FName Sign) const
{
	return Kept.ContainsByPredicate([&](const FKept& One) { return One.Sign == Sign && One.Body.Get() == &Enemy; });
}

void ACataclysmDeathWorn::AskWhatIsKept()
{
	// TAKEN OFF THE LIST FIRST AND TOLD AFTER, because what one does at its end may ask for another.
	TArray<TFunction<void()>> Over;
	for (int32 Index = Kept.Num() - 1; Index >= 0; --Index)
	{
		const AActor* Body = Kept[Index].Body.Get();
		if (Body && !UCataclysmSkillEffects::IsDead(Body) && UCataclysmSkillEffects::HasTag(Body, Kept[Index].Tag))
		{
			continue;
		}
		if (Body)
		{
			Over.Add(MoveTemp(Kept[Index].AtTheEnd));
		}
		Kept.RemoveAt(Index);
	}
	for (const TFunction<void()>& Do : Over)
	{
		Do();
	}
	if (Kept.IsEmpty())
	{
		GetWorldTimerManager().ClearTimer(Asking);
	}
}
