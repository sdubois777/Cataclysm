// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmModelLookStore.h"

#include "AbilitySystem/CataclysmModelLook.h"
#include "Engine/World.h"
#include "TimerManager.h"

ACataclysmModelLook* UCataclysmModelLookStore::Take(TConstArrayView<FCataclysmModelKind> Kinds)
{
	for (int32 Index = Stored.Num() - 1; Index >= 0; --Index)
	{
		ACataclysmModelLook* One = Stored[Index];
		if (IsValid(One) && !One->IsMadeOf(Kinds))
		{
			continue;
		}
		Stored.RemoveAt(Index);
		if (IsValid(One))
		{
			return One;
		}
	}
	return nullptr;
}

void UCataclysmModelLookStore::Keep(ACataclysmModelLook& Look)
{
	if (Stored.Num() >= Most)
	{
		ACataclysmModelLook* Oldest = Stored[0];
		Stored.RemoveAt(0);
		if (IsValid(Oldest))
		{
			Oldest->Destroy();
		}
	}
	Look.PutAway();
	Stored.Add(&Look);
}

bool UCataclysmModelLookStore::MayMakeNow()
{
	// BY THE WORLD'S CLOCK, which stands still within a frame.
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now != CountedAt)
	{
		CountedAt = Now;
		Counted = 0;
	}
	if (Counted >= MostNewAtOnce)
	{
		return false;
	}
	++Counted;
	return true;
}

void UCataclysmModelLookStore::MakeLater(ACataclysmModelLook& Look)
{
	Waiting.Add(&Look);
	if (Waiting.Num() == 1)
	{
		NextFrame = GetWorld()->GetTimerManager().SetTimerForNextTick(this, &UCataclysmModelLookStore::MakeWhatWaits);
	}
}

void UCataclysmModelLookStore::MakeWhatWaits()
{
	int32 Done = 0;
	for (; Done < Waiting.Num(); ++Done)
	{
		ACataclysmModelLook* One = Waiting[Done].Get();
		// ONE THAT WAS NEEDED BEFORE ITS TURN, or has ended, costs nothing now.
		if (One && One->IsWaiting())
		{
			if (!MayMakeNow())
			{
				break;
			}
			One->Draw();
		}
	}
	Waiting.RemoveAt(0, Done);
	if (!Waiting.IsEmpty())
	{
		NextFrame = GetWorld()->GetTimerManager().SetTimerForNextTick(this, &UCataclysmModelLookStore::MakeWhatWaits);
	}
}

void UCataclysmModelLookStore::Empty()
{
	for (ACataclysmModelLook* One : Stored)
	{
		if (IsValid(One))
		{
			One->Destroy();
		}
	}
	Stored.Reset();
	Waiting.Reset();
	GetWorld()->GetTimerManager().ClearTimer(NextFrame);
}
