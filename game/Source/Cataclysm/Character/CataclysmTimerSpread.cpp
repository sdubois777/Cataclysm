// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmTimerSpread.h"

#include "Engine/World.h"

float FCataclysmTimerSpread::NextFirstDelaySeconds(const UWorld* World, float IntervalSeconds)
{
	FStarted& Started = StartedIn(World);
	return Started.bTogether ? IntervalSeconds : FirstDelaySeconds(IntervalSeconds, Started.Count++);
}

float FCataclysmTimerSpread::FirstDelaySeconds(float IntervalSeconds, uint32 StartedBefore)
{
	// FIBONACCI HASHING. 2654435769 is 2 to the 32nd divided by the golden
	// ratio. The multiplication wraps at 2 to the 32nd, so the product divided
	// by 2 to the 32nd is the fractional part of StartedBefore times
	// 0.6180339887..., worked out exactly in whole numbers.
	const uint32 Spread = StartedBefore * 2654435769u;
	const double Fraction = static_cast<double>(Spread) / 4294967296.0;

	// ONE MINUS IT, so the delay is never zero and a count of zero gets the
	// whole interval, which is the delay every character had before issue #1543.
	return IntervalSeconds * static_cast<float>(1.0 - Fraction);
}

void FCataclysmTimerSpread::KeepTogetherForTests(const UWorld* World, bool bTogether)
{
	StartedIn(World).bTogether = bTogether;
}

FCataclysmTimerSpread::FStarted& FCataclysmTimerSpread::StartedIn(const UWorld* World)
{
	for (auto Entry = StartedByWorld.CreateIterator(); Entry; ++Entry)
	{
		if (Entry.Key().ResolveObjectPtr() == nullptr)
		{
			Entry.RemoveCurrent();
		}
	}
	return StartedByWorld.FindOrAdd(TObjectKey<UWorld>(World));
}
