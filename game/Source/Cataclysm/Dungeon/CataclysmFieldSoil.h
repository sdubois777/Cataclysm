// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UMaterialInstanceDynamic;
struct FMeshDescription;

/**
 * WHAT LIES ON A STRETCH OF WAR'S BATTLEFIELD, in centimetres from its corner: X up the screen, Y to the right. Who walks, drives and digs there is said
 * here; what that leaves in the mud is worked out by `FCataclysmFieldSoil`.
 */
struct CATACLYSM_API FCataclysmFieldMarks
{
	/** A trench that runs along Y. `At` is its near brim, a whole number of half metres; it takes four metres, the last 1.3 of them its bank. */
	struct FTrench
	{
		float At = 0.0f;
		float From = 0.0f;
		float To = 0.0f;

		/** The ways over it, each from and to: where it is filled up with earth, and where boards lie over it, so that it stays open and has no bank. */
		TArray<FVector2f> Filled;
		TArray<FVector2f> Boarded;
	};

	/** The bank of earth round an engine: a square of `HalfCm` to each side, closed all round, so that a body stops at what one sees. `ThickCm` from its outer foot to its inner one. */
	struct FRing
	{
		FVector2f At = FVector2f::ZeroVector;
		float HalfCm = 600.0f;
		float HighCm = 75.0f;
		float ThickCm = 235.0f;

		/** How wide it is open in the middle of the side toward the camera, or nothing. */
		float GapCm = 0.0f;
	};

	/** Earth thrown up under a row of stakes, from corner to corner. Its foot wanders, nowhere more than 50 cm inside its side, where a body stops. */
	struct FBank
	{
		FVector2f Low = FVector2f::ZeroVector;
		FVector2f High = FVector2f::ZeroVector;
		float HighCm = 50.0f;

		/** Over how much ground it comes up to that height. */
		float SlopeCm = 130.0f;
	};

	struct FCrater
	{
		FVector2f At = FVector2f::ZeroVector;
		float RadiusCm = 150.0f;
		float DeepCm = 62.0f;

		/** How far under the ground its water stands. At 3 it is full, and one walks over it as over a puddle. */
		float WaterCm = 25.0f;
	};

	/** A cart's way: two wheels. Ways of one lay may lie beside each other and never cross. */
	struct FTrack
	{
		TArray<FVector2f> Points;
		float Strong = 1.0f;
		int32 Lay = 0;

		/** The share of its length in which water may stand. */
		float Wet = 0.3f;
	};

	/** People who walked along one line. */
	struct FWalk
	{
		TArray<FVector2f> Points;
		int32 People = 1;

		/** How far beside the line they went, and how many of them went the other way. */
		float SpreadCm = 40.0f;
		float Back = 0.3f;
	};

	/** People who stood in one place, all turned one way: 0 is up the screen, 90 to the right. */
	struct FStood
	{
		FVector2f At = FVector2f::ZeroVector;
		FVector2f Half = FVector2f(150.0f, 150.0f);
		float Degrees = 0.0f;
		int32 Steps = 100;
	};

	/** A low place where water gathers, and how much higher it stands there than anywhere else. */
	struct FPool
	{
		FVector2f At = FVector2f::ZeroVector;
		float RadiusCm = 120.0f;
		float RiseCm = 6.0f;
	};

	/** A place everybody passed or stood about: before a way over a trench, round an engine or a tent. */
	struct FWorn
	{
		FVector2f At = FVector2f::ZeroVector;
		float RadiusCm = 400.0f;
	};

	struct FBurnt
	{
		FVector2f At = FVector2f::ZeroVector;
		float RadiusCm = 200.0f;
	};

	/** How far the ground reaches, in whole metres. */
	FVector2f Size = FVector2f::ZeroVector;
	int32 Seed = 0;

	/** Where the ground falls away to the land below: that far up the screen. */
	float FallsAt = 1.0e7f;
	TArray<FTrench> Trenches;
	TArray<FRing> Rings;
	TArray<FBank> Banks;
	TArray<FCrater> Craters;
	TArray<FTrack> Tracks;
	TArray<FWalk> Walks;
	TArray<FStood> Stood;
	TArray<FPool> Pools;
	TArray<FWorn> Worn;
	TArray<FBurnt> Burnt;
};

/**
 * THE GROUND OF WAR'S BATTLEFIELD, made from what lies on it while the game runs.
 *
 * ONE SURFACE, ONE MATERIAL. What is lower or higher than about ten centimetres is in the model: trench, bank, crater, and a slow rolling of the ground.
 * Everything else is drawn by the material (`tools/generate_war_field.py`) from a few repeating pictures of our own and from what the floor says here:
 * `Fields` and `More` for every 16.7 cm, `Ruts` for the next wheel's groove, `Steps` with one boot print for every 40 cm and each of four lays.
 * So every print lies where somebody walked.
 */
class CATACLYSM_API FCataclysmFieldSoil
{
public:
	/** Points of the fields, squares of the prints, squares of the level ground. */
	static constexpr float StepCm = 50.0f / 3.0f;
	static constexpr float PrintCm = 40.0f;
	static constexpr float SquareCm = 100.0f;

	/** How many steps of a fine part's lines lie on one of a large square's. */
	static constexpr int32 FineInASquare = 6;
	static constexpr int32 PrintLays = 4;
	static constexpr int32 RutLays = 3;

	/** How far past the walked ground the brow is laid in small squares: its edge and the beginning of the fall. */
	static constexpr float BrowCm = 300.0f;

	/** How deep a trench is, and where its water stands. */
	static constexpr float TrenchDeepCm = 235.0f;
	static constexpr float TrenchWaterCm = 209.0f;

	/** How high walked ground may rise over the floor a body stands on, and the earth a crater has thrown up. */
	static constexpr float HighestWalkedCm = 0.8f;
	static constexpr float HighestRimCm = 21.0f;

	/** What a trench's rows of the model take: from a metre before its brim to a metre behind its four metres. */
	static constexpr float BandBeforeCm = 100.0f;
	static constexpr float BandBehindCm = 500.0f;

	/** What the eight bits of `Fields` hold for water over the ground; the material reads it back with the same numbers. */
	static constexpr float DriestCm = -13.0f;
	static constexpr float DeepestCm = 7.0f;
	static constexpr float HighestRaisedCm = 64.0f;

	/** A part of the model. Three of `Corners` are a triangle. */
	struct FSheet
	{
		TArray<FVector3f> Points;
		TArray<FVector3f> Normals;
		TArray<int32> Corners;

		/** Level ground throws no shadow that anybody sees. What is dug or heaped up does, and the level squares at a trench's ends, whose shadow falls into it. */
		bool bCastsShadow = true;
	};

	/** The next groove of one lay: how far to its side (to `Side`), the way across it in radians from the right of the screen toward its top, and how strong it is, turned by how far along it a point lies. */
	struct FRut
	{
		float Aside = 60.0f;
		float Side = 0.0f;
		float AlongCos = 0.0f;
		float AlongSin = 0.0f;
	};

	/** One boot print: where in its square it lies (parts of it), which of the picture's 128 it is (sixteen ways, left and right, four ages), and how deep. No print where `Deep` is 0. */
	struct FPrint
	{
		float Right = 0.0f;
		float Up = 0.0f;
		uint8 Which = 0;
		float Deep = 0.0f;
	};

	static FCataclysmFieldSoil Of(const FCataclysmFieldMarks& Marks);

	/** The model in parts of sixteen metres. */
	void MakeSheets(TArray<FSheet>& Sheets) const;

	/** The same as shapes for `ACataclysmOpenGround::BuildModels`, and for each of them whether it casts a shadow. */
	void MakeGround(TArray<TUniquePtr<FMeshDescription>>& Shapes, TArray<bool>& CastsShadow) const;

	/** Gives the ground's material the pictures of this floor and where they lie, for ground whose corner is `Origin` in the world. */
	void Dress(UMaterialInstanceDynamic& Look, const FVector& Origin) const;

	/** How high the ground lies at a place, trenches and craters with it, before its water is filled in. */
	float HeightAt(const FVector2f& Place) const;

	FVector2f PlaceOf(int32 X, int32 Y) const { return FVector2f(static_cast<float>(X), static_cast<float>(Y)) * StepCm; }
	int32 IndexOf(int32 X, int32 Y) const { return X + Y * Wide; }
	int32 PrintAt(int32 X, int32 Y, int32 Lay) const { return X + (Y + Lay * PrintsDeep) * PrintsWide; }

	/** Points of the fields and squares of the prints, along X and along Y. */
	int32 Wide = 0;
	int32 Deep = 0;
	int32 PrintsWide = 0;
	int32 PrintsDeep = 0;

	/** Each point's: how high water stands over the ground, how wet, how freshly dug and how burnt it is. */
	TArray<float> Water;
	TArray<float> Wet;
	TArray<float> Fresh;
	TArray<float> Burnt;

	/** How far a foot or a wheel can press it; which kind of mud it is, from 0 that is trodden over a half that has stayed smooth to 1 that has dried to a crust; how much water may stand in a groove. */
	TArray<float> Firm;
	TArray<float> Smooth;
	TArray<float> Filled;

	/** How far the ground's picture is moved up the screen, in cm, so that it climbs a bank with it. At most `HighestRaisedCm`. */
	TArray<float> Raised;

	TArray<FRut> Ruts[RutLays];
	TArray<FPrint> Steps;

private:
	/** A place of the model: X along the cut of a trench where there is one. */
	FVector3f PointOf(float Run, float Y, const FCataclysmFieldMarks::FTrench* Trench, bool bWithWater) const;
	float Crater(const FVector2f& Place, float& Inside, float& Thrown, float& Surface) const;
	/** How high the earth is heaped up round an engine or under stakes. */
	float HeapedUp(const FVector2f& Place) const;
	float Falls(const FVector2f& Place) const;

	/** How far each point of the fields is from the nearest way, in cm, and no more than the farthest anything asks for. */
	TArray<float> NearWays() const;
	float Rolling(const FVector2f& Place) const;
	float Wanders(float Y, bool bFar) const;
	void LayTracks();
	void FillFields();
	void LaySteps();
	/** One patch of a sheet. */
	struct FPatch
	{
		TArray<float> Rows;
		TArray<float> Columns;
		const FCataclysmFieldMarks::FTrench* Trench = nullptr;
		TArray<FBox2f> Without;
		bool bFine = false;
		bool bFineRows = false;
		/** A trench's patch whose first or last column meets level squares. */
		bool bMeetsLeft = false;
		bool bMeetsRight = false;
	};
	void Lay(FSheet& Sheet, const FPatch& Patch) const;

	FCataclysmFieldMarks Marks;
};
