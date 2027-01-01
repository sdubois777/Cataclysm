// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UImage;
class UTexture2D;

/**
 * WHERE AN ITEM'S PICTURE LIES: what a cell of the inventory, and a line of the merchant's and the forge's lists, shows for it. 2026-12-31.
 *
 * NO LIST SAYS WHICH PICTURE BELONGS TO WHICH ITEM. The asset's name is "T_Item_" and the row name of the item's base in
 * `game/Data/ItemBases.csv`, so a base that gets a picture needs no line of code and no row. A base without one shows its
 * name, as every item did before. The rarity is the frame's business and never changes a picture.
 */
struct CATACLYSM_API FCataclysmItemPictures
{
	/** "/Game/Interface/ItemPictures/T_Item_Weapon_Sword.T_Item_Weapon_Sword", whether or not there is such a picture. */
	static FString PathFor(FName Base);

	/**
	 * The picture, or null when the base has none or it is still loading. Asked every frame by the inventory, so it is cheap;
	 * the first question starts the load, which nobody waits for (`FCataclysmReadyAssets`).
	 */
	static UTexture2D* PictureFor(FName Base);

	/**
	 * The picture a piece of `Cells` shows in the bag, and its shape (width and height in cells). A piece as wide as high shows the
	 * picture above. EVERY OTHER HAS ONE OF ITS OWN SHAPE BESIDE IT, a weapon's upright with the point up: "T_Grid_" and the row name,
	 * `tools/inventory_pictures.py`. The square one where there is none.
	 */
	static UTexture2D* GridPictureFor(FName Base, FIntPoint Cells, FVector2D& OutShape);

	/** Shows the picture in `Image`, or hides it when there is none. `true` when one is shown. */
	static bool Show(UImage* Image, UTexture2D* Picture);
};
