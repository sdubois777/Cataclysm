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

namespace CataclysmItemPicturePaths
{
	/** THE PATH IS PUT TOGETHER ONCE FOR EACH BASE: the open inventory asks for a hundred pictures four times a second. */
	UTexture2D* Find(FName Base, bool bInItsShape)
	{
		static TMap<FName, FString> Paths[2];
		FString& Path = Paths[bInItsShape].FindOrAdd(Base);
		if (Path.IsEmpty())
		{
			Path = FCataclysmItemPictures::PathFor(Base);
			if (bInItsShape)
			{
				Path.ReplaceInline(TEXT("T_Item_"), TEXT("T_Grid_"));
				Path.ReplaceInline(TEXT("/ItemPictures/"), TEXT("/GridPictures/"));
			}
		}
		return FCataclysmReadyAssets::Get<UTexture2D>(*Path);
	}
}

UTexture2D* FCataclysmItemPictures::PictureFor(FName Base)
{
	return Base.IsNone() ? nullptr : CataclysmItemPicturePaths::Find(Base, /*bInItsShape=*/false);
}

UTexture2D* FCataclysmItemPictures::GridPictureFor(FName Base, FIntPoint Cells, FVector2D& OutShape)
{
	OutShape = FVector2D(1.0, 1.0);
	if (Base.IsNone())
	{
		return nullptr;
	}
	if (Cells.X != Cells.Y)
	{
		if (UTexture2D* const Shaped = CataclysmItemPicturePaths::Find(Base, /*bInItsShape=*/true))
		{
			OutShape = FVector2D(Cells);
			return Shaped;
		}
	}
	return PictureFor(Base);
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
