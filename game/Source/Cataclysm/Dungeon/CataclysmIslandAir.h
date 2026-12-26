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
	float WindCmPerSecond = 60.0f;

	/** FLAKES. They fill a box round what the camera sees; one that leaves it comes in again at the other side, too small to be seen there. */
	FVector FlakeBoxCm = FVector(1400.0, 2400.0, 600.0);
	int32 FlakesInTheBox = 3500;
	float FlakeSmallCm = 1.4f;
	float FlakeLargeCm = 4.5f;
	float FlakeFallsCmPerSecond = 45.0f;
	float FlakeBright = 0.17f;

	/** SMOKE. One soft piece for each place, so far apart over open lava and over its crust. `Most` is what one piece hides of what lies behind it. */
	float SmokeApartCm = 210.0f;
	float SmokeApartOverCrustCm = 520.0f;
	float SmokeWideCm = 380.0f;
	float SmokeRisesCm = 260.0f;
	float SmokeMost = 0.52f;
	float SmokeBright = 0.10f;

	/** SPARKS, only over open lava. */
	float SparksApartCm = 90.0f;
	float SparkCm = 2.0f;
	float SparkRisesCm = 170.0f;
	float SparkBright = 2.2f;

	/** Makes all of it over a land whose middle lies where the actor stands. What is made is handed back; the looks join `Looks`, which are told where the land lies, unless they are among them. */
	TArray<UStaticMeshComponent*> Raise(AActor& Owner, const FCataclysmIslandTerrain& Land, TArray<TObjectPtr<UMaterialInstanceDynamic>>& Looks) const;

	/** Whether the air is drawn: `Cataclysm.Air`. */
	static bool IsShown();
};
