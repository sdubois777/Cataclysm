// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmTextStretch.h"

void FCataclysmTextStretch::Begin()
{
	LettersNow = 0;
	bInside = true;
	bReserved = false;
}

void FCataclysmTextStretch::End()
{
	LettersLastFrame = LettersNow;
	bInside = false;
}

void FCataclysmTextStretch::Count(FStringView Text)
{
	if (bInside)
	{
		LettersNow += Text.Len();
	}
}

int32 FCataclysmTextStretch::CornersToReserve() const
{
	if (!bInside || bReserved)
	{
		return 0;
	}
	return (LettersLastFrame + LettersLastFrame / PartMore) * CornersForALetter;
}
