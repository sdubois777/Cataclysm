// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "CataclysmTownGround.generated.h"

/** One solid thing of a town. */
struct FCataclysmTownSolid : FCataclysmGroundSolid
{
	/** What it is, as the cells it stands on say. */
	ECataclysmTownCell Kind = ECataclysmTownCell::House;
};

/** What a grey piece stands for: the parts the finished town will have, `docs/DECISIONS.md` 2026-12-23. */
enum class ECataclysmTownPiece : uint8
{
	Ground,
	/** The torn side of the ground, where the depth begins. */
	TornEdge,
	House,
	/** Walls, ruins, tombs and columns. */
	Masonry,
	/** What the Void holds the ground with. */
	Arm,
	Eye,
	/** A cart, a crate, a lamp. */
	Thing,
	Rubble,
	/** A piece of ground drifting in the depth. */
	Drift,
	/** The fountain and the chapel's corners. */
	Large,
	CityBelow,
	Count,
};

/** The Void's town: its ground with a torn edge, its houses and walls, and what holds it over the depth. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmTownGround : public ACataclysmOpenGround
{
	GENERATED_BODY()

public:
	/** How far the drawn ground may reach past the last place one can stand. */
	static constexpr float TornReachCm = 60.0f;

	/** Every solid thing of a town, in the order it is put up. No world is asked. */
	static TArray<FCataclysmTownSolid> SolidsOf(const FCataclysmFloorPlan& Plan);

	/** How many pieces of a kind stand. */
	int32 PieceCount(ECataclysmTownPiece Piece) const { return PiecesOfKind(static_cast<int32>(Piece)); }

protected:
	virtual TConstArrayView<FCataclysmGroundPieceKind> Kinds() const override;
	virtual FVector Shaped(int32 Kind, int32 Form, const FVector& At) const override;
	virtual void Place(const FCataclysmFloorPlan& Plan, FPlaces& Places) const override;
	virtual const TCHAR* PlaceName() const override { return TEXT("Town"); }
};
