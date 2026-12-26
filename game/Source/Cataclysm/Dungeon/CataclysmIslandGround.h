// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "CataclysmIslandGround.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class UTexture2D;
struct FCataclysmIslandTerrain;

/** One solid thing of the lava islands. */
struct FCataclysmIslandSolid : FCataclysmGroundSolid
{
	/** What it is, as the cells it stands on say. */
	ECataclysmIslandCell Kind = ECataclysmIslandCell::Rubble;
};

/** A horn at the corner of an iron road. IT STOPS NOTHING, as the posts and chains do not: only what stands on a cell stops a shot. */
struct FCataclysmIslandHorn
{
	/** Its foot, in centimetres from the middle of the floor. */
	FVector Foot = FVector::ZeroVector;

	/** Turned so that the road lies at its own +Y. */
	float YawDegrees = 0.0f;

	/** The chain goes to its own -X rather than +X: always away from the shore. */
	bool bChainBack = false;
};

/** What a piece is. */
enum class ECataclysmIslandPiece : uint8
{
	/** Rock and ash, laid by the place in the world, so its squares are not seen. */
	Ground,
	/** The stones of the player's own road, on `Ground`: whole cells, cells at its side, its end, and stones that lie loose beside it. */
	Cobble,
	/** The dressed blocks of a stone road. */
	RoadStone,
	/** What has broken off a stone road: on the ground beside it, and, narrower, where the lava is near. */
	RoadShard,
	/** The riveted plates on one cell of an iron road. */
	Plate,
	/** The beam, the posts and the chain along the side of one cell of an iron road. */
	Rail,
	/** What holds an iron road up in the lava. */
	Pile,
	Lava,
	/** Broken basalt that lies in the lava. */
	Block,
	Furnace,
	/** Its door open, closed, leaning, and torn down to its foot. */
	Cage,
	Anvil,
	Spikes,
	/** At the corner of an iron road: it holds the chain that goes down to the lava. */
	Horn,
	/** Burnt out: 8 by 8 metres, 8 by 12, and a low one. */
	House,
	Well,
	Cart,
	Tree,
	/** Two on one cell, and one on two. */
	Crag,
	/** Broken rock no higher than the knee, on one cell and on two. */
	Heap,
	Clod,
	/** A sheet of thin dark smoke with a few sparks in it, over the lava and never near ground one walks on. */
	Smoke,
	/** The demon of stone that has fallen into the lava beside the last island of a dungeon. One, or none. */
	Statue,
	Count,
};

/** Demonic's lava islands: their rock, their roads, the lava, the yard and what is left of the player's own land. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmIslandGround : public ACataclysmOpenGround
{
	GENERATED_BODY()

public:
	/** How far below the walked ground the lava lies when a floor is made. Nobody falls in: bodies stop at the ground's edge. */
	static constexpr float LavaBelowCm = 65.0f;

	/**
	 * THE LAVA'S LEVEL, one number that may change while the floor is played: its surface, its shores, the burnt ground and the glow beside it follow.
	 * The rules do not: where one walks and what the lava stops stays as the plan says.
	 */
	void SetLavaLevel(float BelowCm);

	/** Shows or hides falling ash, smoke, sparks and haze: `Cataclysm.Air`. */
	void ShowAir(bool bShown);

	/** The forms of a rail: two whole ones, one whose second post is gone, and the last one of a road's side. */
	static constexpr int32 WholeRails = 2;
	static constexpr int32 TornRail = 2;
	static constexpr int32 LastRail = 3;

	/** The forms of the old road's cells: whole, thinning out to one side, at its end, and loose stones on the next cell. */
	static constexpr int32 WholeCobbles = 3;
	static constexpr int32 SideCobbles = 3;
	static constexpr int32 EndCobbles = 2;
	static constexpr int32 StrayCobbles = 3;

	/** The forms of what broke off a stone road: on the ground, then the narrow ones. */
	static constexpr int32 WideShards = 3;
	static constexpr int32 NarrowShards = 3;

	/** The cages that stand, and the torn one; the whole houses, and the low one. */
	static constexpr int32 WholeCages = 3;
	static constexpr int32 TornCage = 3;
	static constexpr int32 LowHouse = 2;

	/** The crag on two cells, after the two on one. */
	static constexpr int32 LongCrag = 2;

	/** No sheet of smoke stands where walked ground is within so many cells: its ends, and what it hides beyond them, reach 5.5 m at most from its middle, and
	 *  that ground begins 6 m from it. And how far a sheet leans back: the camera looks 60 degrees down. */
	static constexpr int32 SmokeClear = 1;
	static constexpr double SmokeLeansDegrees = 30.0;

	/** Whether no ground one can walk on is within `Cells` of a cell, to every side. A cell past the grid is clear. */
	static bool IsClearOfWalkedGround(const FCataclysmFloorPlan& Plan, FIntPoint Cell, int32 Cells);

	/** The highest a drawn thing rises above ground that is walked on. */
	static constexpr float MostOnWalkedGroundCm = 22.0f;

	/** Every solid thing of the islands, in the order of `FCataclysmIslandPlan::Things`. No world is asked. */
	static TArray<FCataclysmIslandSolid> SolidsOf(const FCataclysmFloorPlan& Plan);

	/**
	 * The horns of the iron roads: at a corner where the lava goes on behind them, as the camera looks, so that none of them
	 * stands before ground that is walked on. No world is asked.
	 */
	static TArray<FCataclysmIslandHorn> HornsOf(const FCataclysmFloorPlan& Plan);

	/**
	 * How far the middle of the fallen statue lies past the middle of its shore cell, as the camera looks: its hand and its chain
	 * then lie just off the rock. IT IS DRAWN AND STOPS NOTHING. Its highest point is 124 cm over the ground, so on the ground the
	 * camera sees nothing hidden more than `StatueHidesCm` behind that middle, not even at the picture's upper edge.
	 */
	static constexpr double StatuePastItsShoreCm = 480.0;

	/** So deep it lies in the lava, more than its model does by itself: the lava lies nearer to the ground than when it was made. */
	static constexpr double StatueSinksCm = 45.0;
	static constexpr double StatueHidesCm = 340.0;

	/** Half of the lava's rectangle under the statue, along X and along Y: no other broken rock is thrown there. */
	static constexpr double StatueHalfDeepCm = 320.0;
	static constexpr double StatueHalfWideCm = 460.0;

	/** How many pieces of a kind stand. */
	int32 PieceCount(ECataclysmIslandPiece Piece) const { return PiecesOfKind(static_cast<int32>(Piece)); }

	/** Where the finished models and materials lie (`tools/generate_lava_islands.py`). */
	static FString AssetPath(const FString& Name);

	/** The land that is not walked on, with its banks and dips, in parts: `FCataclysmIslandTerrain`. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TArray<TObjectPtr<UStaticMeshComponent>> Shores;

	/** Falling ash, smoke and sparks: `FCataclysmIslandAir`. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TArray<TObjectPtr<UStaticMeshComponent>> Air;

protected:
	virtual TConstArrayView<FCataclysmGroundPieceKind> Kinds() const override;
	virtual FVector Shaped(int32 Kind, int32 Form, const FVector& At) const override;
	virtual UStaticMesh* OwnModel(int32 Kind, int32 Form) override;
	virtual UMaterialInterface* OwnLook(int32 Kind, int32 Form) override;
	virtual void Place(const FCataclysmFloorPlan& Plan, FPlaces& Places) const override;
	virtual void RaiseMore(const FCataclysmFloorPlan& Plan) override;
	virtual int64 MoreTriangles() const override;
	virtual const TCHAR* PlaceName() const override { return TEXT("Lava islands"); }

private:
	/** The broken rock's material, told how high the lava lies: near it the rock is black and glows. */
	UMaterialInterface* BrokenRock(float Bright, float Tiles, float Glow);

	/** A material of that name of its own, which is told where the lava's surface lies. */
	UMaterialInterface* AtTheLava(const TCHAR* Name);

	/** What is told the lava's level. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Levelled;

	/** Which way the lava runs, for its material. */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> Runs;

	/** How far each place lies from the lava and from walked ground, for the ground's material. */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> Lands;

	/** The land of the floor that is being made, and what lies in its lava. Kept from `Place` to `RaiseMore` only. */
	mutable TSharedPtr<FCataclysmIslandTerrain> Land;
	mutable TArray<FVector3f> InTheLava;
	mutable TArray<FVector2D> OldRoad;
};
