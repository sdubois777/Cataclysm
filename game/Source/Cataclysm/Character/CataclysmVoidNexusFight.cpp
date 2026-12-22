// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmVoidNexusFight.h"

int32 FCataclysmVoidNexusFight::ErasesDueBy(float Seconds)
{
	if (Seconds < 0.0f)
	{
		return 0;
	}
	const int32 Rounds = FMath::FloorToInt(Seconds / RoundSeconds);
	const float Into = Seconds - Rounds * RoundSeconds;
	const int32 ThisRound = Into < FirstEraseSeconds
		? 0
		: FMath::Min(ErasesInARound, 1 + FMath::FloorToInt((Into - FirstEraseSeconds) / SecondsBetweenErases));
	return Rounds * ErasesInARound + ThisRound;
}

TArray<FVector> FCataclysmVoidNexusFight::EraseFacings(const FVector& Facing, bool bTwo)
{
	return bTwo ? TArray<FVector>{Facing, -Facing} : TArray<FVector>{Facing};
}

FVector FCataclysmVoidNexusFight::WayTo(const FVector& From, const FVector& To, const FVector& Fallback)
{
	const FVector Way = (To - From).GetSafeNormal2D();
	return Way.IsNearlyZero() ? Fallback.GetSafeNormal2D() : Way;
}
