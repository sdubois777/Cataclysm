// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmPlanChecks.h"

TArray<bool> FCataclysmPlanChecks::ReachedTwoWide(const TArray<bool>& Open, int32 Width, int32 Height, FIntPoint Arrival)
{
	const int32 Total = Width * Height;
	TArray<bool> Fits;
	Fits.Init(false, Total);
	for (int32 Index = 0; Index < Width * (Height - 1) - 1; ++Index)
	{
		Fits[Index] = Open[Index] && Open[Index + 1] && Open[Index + Width] && Open[Index + Width + 1];
	}

	// THE ARRIVAL MAY BELONG TO TWO PIECES that touch only in it: the larger is the answer.
	const int32 At = Arrival.Y * Width + Arrival.X;
	const int32 Steps[4] = {1, -1, Width, -Width};
	TArray<int32> Best;
	for (const int32 Start : {At, At - 1, At - Width, At - Width - 1})
	{
		if (!Fits[Start])
		{
			continue;
		}
		TArray<int32> Found;
		Found.Reserve(Total);
		Fits[Start] = false;
		Found.Add(Start);
		for (int32 Read = 0; Read < Found.Num(); ++Read)
		{
			for (const int32 Step : Steps)
			{
				const int32 Next = Found[Read] + Step;
				if (Fits[Next])
				{
					Fits[Next] = false;
					Found.Add(Next);
				}
			}
		}
		if (Found.Num() > Best.Num())
		{
			Best = MoveTemp(Found);
		}
	}
	TArray<bool> Reached;
	Reached.Init(false, Total);
	for (const int32 Index : Best)
	{
		Reached[Index] = Reached[Index + 1] = Reached[Index + Width] = Reached[Index + Width + 1] = true;
	}
	return Reached;
}
