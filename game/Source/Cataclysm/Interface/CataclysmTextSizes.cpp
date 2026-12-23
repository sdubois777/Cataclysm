// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmTextSizes.h"
#include "Hash/CityHash.h"
#include "Templates/TypeHash.h"

uint32 FCataclysmTextSizes::FMeasured::HashOf(const FAsked& Asked)
{
	const uint32 Characters = CityHash32(reinterpret_cast<const char*>(Asked.Text.GetData()),
										 static_cast<uint32>(Asked.Text.Len() * sizeof(TCHAR)));
	return HashCombineFast(Characters, GetTypeHash(Asked.Sized));
}

FVector2D FCataclysmTextSizes::SizeOf(const FString& Text, float Sized, TFunctionRef<FVector2D()> Measure)
{
	const FAsked Asked{Text, Sized};
	const uint32 Hash = FMeasured::HashOf(Asked);
	if (const FVector2D* Known = Kept.FindByHash(Hash, Asked))
	{
		return *Known;
	}

	const FVector2D Size = Measure();
	if (Kept.Num() >= MostKept)
	{
		Kept.Reset();
	}
	Kept.AddByHash(Hash, FMeasured{Text, Sized}, Size);
	return Size;
}
