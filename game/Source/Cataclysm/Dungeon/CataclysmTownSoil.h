// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UObject;
class UStaticMesh;
struct FCataclysmFloorPlan;
struct FMeshDescription;

/** How the stones of one part of the Void's town lie. The numbers are the ones the ground's material reads. */
enum class ECataclysmTownLaying : uint8
{
	/** Rows, straight but for one slow bend, with a kerb on both sides of the street's middle where `KerbCm` says so. */
	Rows = 0,

	/** Rings round a place, up to three of them of long pale stones. */
	Ring = 1,

	/** Large slabs in line, as in the chapel. */
	Slabs = 2,
};

/** One laying. Lengths in centimetres from the corner of the floor's first cell. */
struct FCataclysmTownPart
{
	ECataclysmTownLaying Kind = ECataclysmTownLaying::Rows;

	/** A place on its first row (on a street's middle line), or the middle of its rings. */
	FVector2D At = FVector2D::ZeroVector;

	/** Which way its rows run: across a street. */
	float TurnDegrees = 0.0f;

	/** Rows: how far the kerbs lie from the middle line through `At`, or 0 for none. */
	float KerbCm = 0.0f;

	/** Rings: where the pale ones are to lie, nearly; each is moved to the nearest side of a row. 0 for none. */
	FVector3f PaleCm = FVector3f::ZeroVector;

	/** A street: how far its sides lie from its middle line. 0 for a place that is no street. */
	float HalfWideCm = 0.0f;

	/** Rows: how large the stones are, 1 as in the picture. */
	float Scale = 1.0f;

	/** How light its stones are, how warm (below 0 colder), and how much of its paving is gone (added to `Gone`). */
	float Tone = 1.0f;
	float Warm = 0.0f;
	float Bare = 0.0f;

	/** A plate that hangs beside the town. Nobody walks on it, and no limit holds for it. */
	bool bAdrift = false;
};

/** What the ground of a floor is made from: its cells and its layings. */
struct CATACLYSM_API FCataclysmTownLayout
{
	enum : uint8
	{
		Depth = 0,
		Open = 1,

		/** Ground with something upright on it. */
		Under = 2,
	};

	int32 Wide = 0;
	int32 Deep = 0;
	int32 Seed = 0;

	/** Each cell, and which part it belongs to from 1, or 0 for none; by `X + Y * Wide`. */
	TArray<uint8> Cells;
	TArray<uint8> PartOf;
	TArray<FCataclysmTownPart> Parts;

	/** Places where the Void's growth darkens the ground (`FCataclysmTownStanding::Dark`): X and Y as above, and how far round. */
	TArray<FVector3f> Dark;

	/** From a town's plan: a part for each street, in pieces where it bends, and one for each block. */
	static FCataclysmTownLayout Of(const FCataclysmFloorPlan& Plan);
};

/**
 * THE GROUND OF THE VOID'S TOWN, made from a floor's cells while the game runs. `docs/Void_Town_Plan.md` says how it is meant to look.
 *
 * FROM CELLS TO A LINE. The cells are softened over two metres, so no stair of them is seen, and the line is then broken in three sizes. Its two limits
 * hold whatever the breaking does: drawn ground always reaches `LeastPastCm` past the line where a body is stopped, except at a crack, and never more
 * than `MostPastCm`; paving never lies more than `MostPavedCm` past it, and the ground beyond has sunk and is bare.
 *
 * NO HOLE THAT LEADS NOWHERE: a gap that is not joined to the depth outside is closed, and a scrap that is not joined to the ground is taken away.
 */
class CATACLYSM_API FCataclysmTownSoil
{
public:
	/** A side of one of the plan's cells, points from a cell to the next, and how far apart they lie. */
	static constexpr float CellCm = 400.0f;
	static constexpr int32 PerCell = 24;
	static constexpr float StepCm = CellCm / PerCell;

	/** How many cells of room lie round the plan's own. Plates hang there. */
	static constexpr int32 Room = 2;

	static constexpr float MostPastCm = 150.0f;
	static constexpr float LeastPastCm = 12.0f;
	static constexpr float MostPavedCm = 60.0f;
	static constexpr float WidestCrackCm = 30.0f;

	/** How deep the torn side hangs, and the deepest a plate hangs. */
	static constexpr float TornDeepCm = 520.0f;
	static constexpr float DeepestPlateCm = 700.0f;

	/** How far a plate hangs from the ground at the least: nobody takes it for a way. */
	static constexpr float PlatesAwayCm = 300.0f;

	/** How wide a row of kerb stones is, as in the picture. */
	static constexpr float KerbWideCm = 70.0f / 3.0f;

	static FCataclysmTownSoil Of(const FCataclysmTownLayout& Layout);

	/** The level ground cut along the torn line, in pieces of 32 m, and the torn side under it in pieces of its length. */
	void MakeGround(TArray<TUniquePtr<FMeshDescription>>& Shapes) const;
	void MakeTorn(TArray<TUniquePtr<FMeshDescription>>& Shapes) const;

	/** Models of shapes, worked out on several threads; the game's own thread only begins and ends them. */
	static void Build(UObject* Owner, TConstArrayView<TUniquePtr<FMeshDescription>> Shapes, UMaterialInterface* Look, TArray<UStaticMesh*>& Models);

	/** Gives the ground's material its three pictures of this floor and where they lie, for ground whose place (0, 0, 0) is `Origin` in the world. */
	void Dress(UMaterialInstanceDynamic& Look, const FVector& Origin) const;

	int32 PointsWide() const { return Wide; }
	int32 PointsDeep() const { return Deep; }
	int32 IndexOf(int32 X, int32 Y) const { return X + Y * Wide; }
	FVector2f PlaceOf(int32 X, int32 Y) const { return FVector2f(X, Y) * StepCm - FVector2f(Room * CellCm); }

	/** Every point's: how far past the line where a body is stopped (below 0 inside, 400 for farther), and how far inside the torn line. */
	TArray<float> Past;
	TArray<float> Line;

	/** Whether paving is missing there (from about 0.35 to 0.9, by the stone), how far past the stopping line it reaches, and how high the ground lies. */
	TArray<float> Gone;
	TArray<float> Reach;
	TArray<float> Height;

	/** How far each point is from a crack's side, and no more than 200. */
	TArray<float> Crack;

	/** Worn pale and smooth by feet (up to 1) or dirty and mossed over (down to -1), past that (down to -1.5) drained dark by what grows there, and how much earth has washed over the stones. */
	TArray<float> Worn;
	TArray<float> Washed;

	/** Which part each point belongs to, from 1, the nearest other one or 0, and how far the border between them is, no more than 60. */
	TArray<uint8> Whose;
	TArray<uint8> Next;
	TArray<float> Inside;

	/** The parts as they were laid: the pale rings at the sides of rows, and a part more for each plate. */
	TArray<FCataclysmTownPart> Laid;

	/** Triangles of the last ground and torn side made; gaps that were closed and scraps taken away, in points. */
	mutable int64 GroundTriangles = 0;
	mutable int64 TornTriangles = 0;
	int32 Closed = 0;
	int32 TakenAway = 0;

	int32 Seed = 0;

private:
	int32 Wide = 0;
	int32 Deep = 0;

	/** A plate, hung while the fields are made. */
	struct FPlate
	{
		FVector2f At;
		float RoundCm;
		float HeightCm;
		FVector2f Tilt;
	};

	void Soften(const FCataclysmTownLayout& Layout);
	void CrackIn(const FCataclysmTownLayout& Layout);
	void BreakTheLine(const FCataclysmTownLayout& Layout);
	void Hang(const FCataclysmTownLayout& Layout);
	void CloseGaps();

	/** Runs `Do(CellX, CellY)` for every cell, its room's too, on several threads. */
	void ForEachCell(TFunctionRef<void(int32, int32)> Do) const;

	/** A corner of the line by its number: a point's number three times, and 0 for the point, 1 for the side toward X, 2 for the one toward Y. */
	FVector2f CornerAt(int32 Number) const;
	float Cut(int32 X, int32 Y) const;

	/** The torn line in pieces: for each corner the next, with the ground on the left. */
	mutable TArray<FIntPoint> Torn;

	float HeightAt(const FVector2f& Place) const;
	float Read(const TArray<float>& Field, FVector2f At) const;
};
