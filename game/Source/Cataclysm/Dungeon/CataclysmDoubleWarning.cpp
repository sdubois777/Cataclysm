// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmDoubleWarning.h"

const TCHAR* FCataclysmDoubleWarning::Consequence = TEXT("If it kills you, the run is lost.");

FString FCataclysmDoubleWarning::HuntsThisFloor()
{
	return FString::Printf(TEXT("Your corrupted double hunts this floor. %s"), Consequence);
}

FString FCataclysmDoubleWarning::ArrivesIn(float SecondsLeft)
{
	const int32 Whole = FMath::Max(1, FMath::CeilToInt(SecondsLeft - KINDA_SMALL_NUMBER));
	return FString::Printf(TEXT("Your corrupted double arrives in %d second%s. %s"), Whole,
						   Whole == 1 ? TEXT("") : TEXT("s"), Consequence);
}

FString FCataclysmDoubleWarning::IsOnThisFloor()
{
	return FString::Printf(TEXT("Your corrupted double is on this floor. %s"), Consequence);
}

FString FCataclysmDoubleWarning::ForAStep(float LeftBefore, float LeftNow, bool bFirstStep)
{
	const bool bClose = LeftNow <= SecondsBefore + KINDA_SMALL_NUMBER;
	if (bFirstStep)
	{
		return bClose ? ArrivesIn(LeftNow) : HuntsThisFloor();
	}
	return bClose && LeftBefore > SecondsBefore + KINDA_SMALL_NUMBER ? ArrivesIn(LeftNow) : FString();
}
