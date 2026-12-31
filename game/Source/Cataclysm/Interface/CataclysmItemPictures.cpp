// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmItemPictures.h"

#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"

FString FCataclysmItemPictures::PathFor(FName Base)
{
	return Base.IsNone() ? FString()
						 : FString::Printf(TEXT("/Game/Interface/ItemPictures/T_Item_%s.T_Item_%s"), *Base.ToString(), *Base.ToString());
}

UTexture2D* FCataclysmItemPictures::PictureFor(FName Base)
{
	if (Base.IsNone())
	{
		return nullptr;
	}
	// THE PATH IS PUT TOGETHER ONCE FOR EACH BASE: 67 cells ask in every frame the inventory is open.
	static TMap<FName, FString> Paths;
	const FString* Path = Paths.Find(Base);
	if (!Path)
	{
		Path = &Paths.Add(Base, PathFor(Base));
	}
	return FCataclysmReadyAssets::Get<UTexture2D>(**Path);
}

bool FCataclysmItemPictures::Show(UImage* Image, UTexture2D* Picture)
{
	if (!Image)
	{
		return false;
	}
	if (!Picture)
	{
		// COLLAPSED AND NOT ONLY EMPTY: an image without a picture is a white square.
		Image->SetVisibility(ESlateVisibility::Collapsed);
		return false;
	}
	if (Image->GetBrush().GetResourceObject() != Picture)
	{
		Image->SetBrushFromTexture(Picture);
	}
	Image->SetVisibility(ESlateVisibility::HitTestInvisible);
	return true;
}
