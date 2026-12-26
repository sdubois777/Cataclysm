// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class UTexture2D;
struct FCataclysmIslandTerrain;

/**
 * WHAT IS IN THE AIR OF THE LAVA ISLANDS: falling ash, smoke off the lava, and sparks over what is open of it. The project owner, 2026-12-25: "can't we use
 * some environmental effect or something in unreal for things like ash/fog/smoke/etc?"
 *
 * THREE MODELS OF LOOSE SQUARES that never move by themselves: their materials move every corner, so nothing is spent on the game's own thread and each is drawn
 * in one go. All of them follow one wind, and all of them stay where they are in the world while the player runs. NOTHING OF IT IS A RULE of the game.
 *
 * Every number a place with another air would want to change is here and nowhere else.
 */
struct FCataclysmIslandAir
{
	/** The wind blows across the picture and swings by twenty degrees to each side within a minute. */
	float WindCmPerSecond = 30.0f;

	/** FLAKES. They fill a box round what the camera sees; one that leaves it comes in again at the other side, too small to be seen there. */
	FVector FlakeBoxCm = FVector(1400.0, 2400.0, 600.0);
	int32 FlakesInTheBox = 1750;
	float FlakeSmallCm = 2.0f;
	float FlakeLargeCm = 5.0f;
	float FlakeFallsCmPerSecond = 40.0f;
	float FlakeBright = 0.13f;

	/** SMOKE comes off single places at the edge of open lava, and off some on the crust of lakes. Each has so many sheets in the air, one after another at even times, so that
	 *  they lie over each other in one strip along the wind. No edge is farther than `Apart` from such a place, and no two are nearer to each other. `Long` is a sheet's length when it goes, and `Most` what one hides of what lies behind it. */
	float SmokeApartCm = 450.0f;
	float SmokeApartOverCrustCm = 850.0f;
	int32 SheetsEach = 5;
	float SmokeLongCm = 500.0f;
	float SmokeRisesCm = 220.0f;
	float SmokeMost = 0.34f;
	float SmokeBright = 0.135f;

	/** SPARKS come off the edge of open lava and fly outward over the dark ground, where they are seen. */
	float SparksApartCm = 75.0f;
	float SparkCm = 2.5f;
	float SparkRisesCm = 250.0f;
	float SparkFliesCm = 280.0f;
	float SparkBright = 2.2f;

	/** Makes all of it over a land whose middle lies where the actor stands. What is made is handed back; the looks join `Looks`, which are told where the land lies, unless they are among them. */
	TArray<UStaticMeshComponent*> Raise(AActor& Owner, const FCataclysmIslandTerrain& Land, TArray<TObjectPtr<UMaterialInstanceDynamic>>& Looks) const;

	/** Whether the air is drawn: `Cataclysm.Air`. */
	static bool IsShown();
};
