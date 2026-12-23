// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmUntilOver.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace
{
	/** One piece of such work. */
	struct FGoingOn
	{
		TWeakObjectPtr<UWorld> In;
		FTimerHandle Timer;
		TFunction<bool()> Goes;

		void End()
		{
			if (UWorld* Where = In.Get())
			{
				Where->GetTimerManager().ClearTimer(Timer);
			}
		}

		bool IsOver() const
		{
			const UWorld* Where = In.Get();
			return !Where || !Where->GetTimerManager().TimerExists(Timer);
		}
	};

	TArray<TWeakPtr<FGoingOn>> AllGoingOn;
}

void FCataclysmUntilOver::Ask(UObject& HeldBy, UWorld& World, float EverySeconds, TFunction<bool()> Goes)
{
	AllGoingOn.RemoveAll([](const TWeakPtr<FGoingOn>& Each)
	{
		const TSharedPtr<FGoingOn> One = Each.Pin();
		return !One.IsValid() || One->IsOver();
	});
	const TSharedRef<FGoingOn> Work = MakeShared<FGoingOn>();
	Work->In = &World;
	Work->Goes = MoveTemp(Goes);
	World.GetTimerManager().SetTimer(Work->Timer, FTimerDelegate::CreateWeakLambda(&HeldBy, [Work]()
	{
		// A COPY OF ITS OWN: clearing the timer, here or by what it does, destroys this very lambda.
		const TSharedRef<FGoingOn> Mine = Work;
		if (!Mine->Goes())
		{
			Mine->End();
		}
	}), EverySeconds, /*bLoop=*/true);
	AllGoingOn.Add(Work);
}

int32 FCataclysmUntilOver::EndAll(const UWorld& World)
{
	int32 Ended = 0;
	const TArray<TWeakPtr<FGoingOn>> Now = MoveTemp(AllGoingOn);
	AllGoingOn.Reset();
	for (const TWeakPtr<FGoingOn>& Each : Now)
	{
		const TSharedPtr<FGoingOn> One = Each.Pin();
		if (!One.IsValid() || One->IsOver())
		{
			continue;
		}
		if (One->In.Get() != &World)
		{
			AllGoingOn.Add(Each);
			continue;
		}
		One->End();
		++Ended;
	}
	return Ended;
}
