// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class UStaticMesh;
class UTexture2D;
struct FCataclysmFloorPlan;

/**
 * THE LAND OF THE LAVA ISLANDS OUTSIDE THE GROUND THAT IS WALKED ON, as one grid of heights: soft banks, low hills, and dips. The lava is one level
 * surface, so a shore is wherever the land goes below it and nowhere else. The project owner, 2026-12-25: "pools of lava in dips on landscape", and
 * "make it act like water does". The rules know nothing of it: every cell that is not walked on stays lava to them.
 *
 * No world is asked: the same plan always has the same land. Heights are in centimetres over the walked ground, places in centimetres from the
 * middle of the floor.
 */
struct CATACLYSM_API FCataclysmIslandTerrain
{
	/** Between two places of the grid. A cell's sides fall on it. */
	static constexpr int32 StepCm = 50;

	/** How far past the plan the grid reaches, and how far its last row is drawn beyond that. */
	static constexpr int32 MarginCm = 2000;
	static constexpr double SkirtCm = 2500.0;

	/** No land is higher than this within so many metres of walked ground, for it would hide a creature. */
	static constexpr float MostNearWalkedGroundCm = 78.0f;
	static constexpr float NearWalkedGroundM = 12.0f;

	/** The land of a plan whose lava lies so far below the walked ground. */
	static FCataclysmIslandTerrain Of(const FCataclysmFloorPlan& Plan, float LavaBelowCm);

	int32 IndexOf(int32 X, int32 Y) const { return Y * Wide + X; }
	FVector2D PlaceOf(int32 X, int32 Y) const { return Corner + FVector2D(X, Y) * StepCm; }

	/** The place of the grid nearest to a place. */
	FIntPoint NearestTo(const FVector2D& At) const;
	float HeightAt(const FVector2D& At) const;

	/** What `Field`, one of the grid's, is at a place between four of its points. */
	float OutsideAt(const TArray<float>& Field, const FVector2D& At) const;

	/** Whether the lava lies there. */
	bool IsLava(int32 Index) const { return Height[Index] < -BelowCm; }

	/** What the lava flows round: X and Y its middle, Z its radius. */
	void RunRound(const TArray<FVector3f>& Stones);

	/** One picture of the whole grid: which way the lava runs and how fast (red, green: 0.5 is still, 0 and 1 are `MostSpeedCm` a second) and the
	 *  land's height (blue: 0 is `LowestCm`, one centimetre for each of its 255 steps). */
	static constexpr float MostSpeedCm = 80.0f;
	static constexpr float LowestCm = -200.0f;
	UTexture2D* Picture() const;

	/** Another: how far each place lies from the lava (red) and from walked ground (green: from `InsideM` inside its edge), 255 is `FarthestM`; and how much ash lies there more
	 *  than elsewhere (blue), which is round the places it is given. The fourth (alpha) is as the green, but counts roads of iron as walked ground too: the smoke reads it. */
	static constexpr float FarthestM = 10.0f;
	static constexpr float AshyWithinCm = 500.0f;
	static constexpr float InsideM = 0.5f;
	UTexture2D* Lands(TConstArrayView<FVector2D> Ashy) const;

	/** The land in parts of 64 m, without the cells that have ground of their own. */
	void MakeModels(UObject* Owner, const FCataclysmFloorPlan& Plan, UMaterialInterface* Look, TArray<UStaticMesh*>& Models) const;

	int32 Wide = 0;
	int32 Deep = 0;
	float BelowCm = 0.0f;
	FVector2D Corner = FVector2D::ZeroVector;
	TArray<float> Height;

	/** How many metres each place lies from walked ground and from the nearest lava. */
	TArray<float> FromGround;
	/** From roads of iron, which `FromGround` does not count: they have no banks. */
	TArray<float> FromIron;
	TArray<float> FromLava;

	/** Centimetres a second. */
	TArray<FVector2f> Run;

	/** How near a river's middle each place is, 0 to 1: the lava is open there. Nothing at its banks, on pools and on lakes: those carry crust. */
	TArray<float> Stream;

private:
	/** Whether the square of two metres that begins there is drawn as one: only the farthest land is. */
	bool IsCoarse(const TArray<float>& Off, int32 X, int32 Y) const;

	/** Which way the lava runs: in every river toward one end of it, quickest in its middle. A lake turns slowly. */
	void LetItRun(int32 Seed);
	/** Closes every open stretch shorter than 12 m: it would be a red spot on a crust and no river. */
	void CloseShortOnes();
};
