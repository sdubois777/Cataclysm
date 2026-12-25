// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "CataclysmIslandGround.generated.h"

/** One solid thing of the lava islands. */
struct FCataclysmIslandSolid : FCataclysmGroundSolid
{
	/** What it is, as the cells it stands on say. */
	ECataclysmIslandCell Kind = ECataclysmIslandCell::Rubble;
};

/** What a grey piece stands for: the parts the finished islands will have, `docs/DECISIONS.md` 2026-12-25. */
enum class ECataclysmIslandPiece : uint8
{
	Ground,
	Cobble,
	/** A LIGHT BORDER, 30 cm wide, on the ground along every side where it ends, as a War field has. */
	Rim,
	/** The rock from the ground down to the lava. */
	Shore,
	/** The ground of a stone road. */
	RoadStone,
	/** One plate of an iron road, with a gap round it that the lava is seen through. */
	Plate,
	/** The beam under an iron road's plates. */
	Beam,
	Lava,
	/** A dark crust that lies on the lava. */
	Crust,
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

	static constexpr float RimWideCm = 30.0f;

	/** Plates on one cell of an iron road. */
	static constexpr int32 PlatesOnACell = 4;

	/** The highest a drawn thing rises above ground that is walked on. */
	static constexpr float MostOnWalkedGroundCm = 22.0f;

	/** Every solid thing of the islands, in the order of `FCataclysmIslandPlan::Things`. No world is asked. */
	static TArray<FCataclysmIslandSolid> SolidsOf(const FCataclysmFloorPlan& Plan);

	/** How many pieces of a kind stand. */
	int32 PieceCount(ECataclysmIslandPiece Piece) const { return PiecesOfKind(static_cast<int32>(Piece)); }

protected:
	virtual TConstArrayView<FCataclysmGroundPieceKind> Kinds() const override;
	virtual FVector Shaped(int32 Kind, int32 Form, const FVector& At) const override;
	virtual void Place(const FCataclysmFloorPlan& Plan, FPlaces& Places) const override;
	virtual const TCHAR* PlaceName() const override { return TEXT("Lava islands"); }
};
