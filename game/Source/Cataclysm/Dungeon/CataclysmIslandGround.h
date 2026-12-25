// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "CataclysmIslandGround.generated.h"

class UStaticMeshComponent;

/** One solid thing of the lava islands. */
struct FCataclysmIslandSolid : FCataclysmGroundSolid
{
	/** What it is, as the cells it stands on say. */
	ECataclysmIslandCell Kind = ECataclysmIslandCell::Rubble;
};

/** What a piece is. From the furnace on, all but the clods are still grey boxes: `docs/DECISIONS.md` 2026-12-25. */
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
	/** One bar of a cage, and its floor and roof. */
	CageBar,
	CagePlate,
	Anvil,
	Spike,
	/** A wall of a burnt house. */
	Wall,
	Well,
	Cart,
	Crag,
	Rubble,
	Clod,
	Count,
};

/** Demonic's lava islands: their rock, their roads, the lava, the yard and what is left of the player's own land. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmIslandGround : public ACataclysmOpenGround
{
	GENERATED_BODY()

public:
	/** How far below the ground the lava lies. Nobody falls in: bodies stop at its edge. */
	static constexpr float LavaBelowCm = 150.0f;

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

	/** The highest a drawn thing rises above ground that is walked on. */
	static constexpr float MostOnWalkedGroundCm = 22.0f;

	/** Every solid thing of the islands, in the order of `FCataclysmIslandPlan::Things`. No world is asked. */
	static TArray<FCataclysmIslandSolid> SolidsOf(const FCataclysmFloorPlan& Plan);

	/** How many pieces of a kind stand. */
	int32 PieceCount(ECataclysmIslandPiece Piece) const { return PiecesOfKind(static_cast<int32>(Piece)); }

	/** Where the finished models and materials lie (`tools/generate_lava_islands.py`). */
	static FString AssetPath(const FString& Name);

	/** The rock along the shores of the floor that stands, one component for each: `FCataclysmIslandShore`. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TArray<TObjectPtr<UStaticMeshComponent>> Shores;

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
};
