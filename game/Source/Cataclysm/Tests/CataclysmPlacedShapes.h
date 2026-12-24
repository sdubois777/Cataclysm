// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Dungeon/CataclysmPlacedThingLook.h"

/**
 * THE GAME'S OWN ROWS OF PLACED THINGS, EVERY PART A PLAIN CUBE OF THE ENGINE. What is seen when, and how it moves, is the
 * row's own; the models are in no worktree and need not be.
 */
namespace CataclysmPlacedShapes
{
	inline TArray<FCataclysmPlacedThing> OfRules(const TArray<FName>& Rules)
	{
		TArray<FCataclysmPlacedThing> Out;
		for (const FCataclysmPlacedRow& Row : FCataclysmPlacedThings::All())
		{
			if (Rules.Contains(Row->Rule))
			{
				FCataclysmPlacedThing& Copy = Out.Add_GetRef(*Row);
				for (FCataclysmPlacedPart& Part : Copy.Parts)
				{
					Part.Path = TEXT("/Engine/BasicShapes/Cube.Cube");
				}
			}
		}
		return Out;
	}
}
