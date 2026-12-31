// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Items/CataclysmInventoryComponent.h"

/** A carried bag filled to its last cell, for the tests of what happens then. */
namespace CataclysmTestBag
{
	inline FCataclysmItem PieceOf(const TCHAR* Base)
	{
		FCataclysmItem Item;
		Item.Base = FName(Base);
		return Item;
	}

	/** A piece of one cell, which is what a base no table has is. */
	inline FCataclysmItem Pebble()
	{
		return PieceOf(TEXT("TestPebble"));
	}

	/** Not one cell is free. */
	inline bool IsFull(const UCataclysmInventoryComponent& Bag)
	{
		return !Bag.HasRoomFor(Pebble());
	}

	/** Greatswords of 2 by 6 while one fits, twenty in an empty bag, and then pieces of one cell. Returns how many went in. */
	inline int32 Fill(UCataclysmInventoryComponent& Bag)
	{
		int32 Added = 0;
		for (const FCataclysmItem& Piece : {PieceOf(TEXT("Weapon_Greatsword")), Pebble()})
		{
			while (Bag.AddItem(Piece) != INDEX_NONE)
			{
				++Added;
			}
		}
		return Added;
	}
}
