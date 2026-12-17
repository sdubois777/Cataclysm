// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmHudScale.h"
#include "Engine/UserInterfaceSettings.h"

float UCataclysmHudScale::For(const FIntPoint ViewportPx)
{
	if (ViewportPx.X <= 0 || ViewportPx.Y <= 0)
	{
		return PlayerScale();
	}
	return GetDefault<UUserInterfaceSettings>()->GetDPIScaleBasedOnSize(ViewportPx);
}

float UCataclysmHudScale::For(const float ViewportWidthPx, const float ViewportHeightPx)
{
	return For(FIntPoint(FMath::RoundToInt(ViewportWidthPx), FMath::RoundToInt(ViewportHeightPx)));
}

float UCataclysmHudScale::PlayerScale()
{
	return GetDefault<UUserInterfaceSettings>()->ApplicationScale;
}

void UCataclysmHudScale::SetPlayerScale(const float Scale)
{
	// THE CLASS DEFAULT, WHICH IS WHAT THE ENGINE READS. Nothing writes it back to a config file: the player's choice is
	// saved by `UCataclysmGameUserSettings`, and this is set from there when the game starts and when it changes.
	GetMutableDefault<UUserInterfaceSettings>()->ApplicationScale = Scale;
}
