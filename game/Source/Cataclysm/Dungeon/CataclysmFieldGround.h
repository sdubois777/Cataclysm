// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "CataclysmFieldGround.generated.h"

/** One solid thing of a War field. */
struct FCataclysmFieldSolid : FCataclysmGroundSolid
{
	/** What it is, as the cells it stands on say. */
	ECataclysmFieldCell Kind = ECataclysmFieldCell::Palisade;

	/** The weapon in a pit, rather than the bank round it. */
	bool bWeapon = false;
};

/** What a grey piece stands for: the parts the finished field will have, `docs/DECISIONS.md` 2026-12-23. */
enum class ECataclysmFieldPiece : uint8
{
	Ground,
	/**
	 * A LIGHT BORDER, 30 cm wide, on the ground along every side where it ends. The camera looks along +X from above, so of
	 * a trench across the picture only the far wall is seen; without this the near edge is not.
	 */
	Rim,
	TrenchSide,
	TrenchFloor,
	/** One board of a way over a trench, lying across the way. */
	Board,
	/** The ground of a way that was filled up. */
	Filled,
	Palisade,
	Stakes,
	/** The earth bank round a gun pit. */
	Bank,
	Weapon,
	Tent,
	/** A woven basket filled with earth. */
	Basket,
	Clod,
	Sword,
	/** The plain below the brow, and the city on it. */
	Plain,
	City,
	Count,
};

/** War's battlefield: its mud, its trenches with what lies over them, its pits, camp, stakes and palisade. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmFieldGround : public ACataclysmOpenGround
{
	GENERATED_BODY()

public:
	/** How deep a trench is drawn. Nobody falls in: bodies stop at its edge. */
	static constexpr float TrenchDeepCm = 170.0f;

	static constexpr float RimWideCm = 30.0f;

	/** The highest a drawn thing rises above ground that is walked on. */
	static constexpr float MostOnWalkedGroundCm = 22.0f;

	/** Every solid thing of a field, in the order it is put up. No world is asked. */
	static TArray<FCataclysmFieldSolid> SolidsOf(const FCataclysmFloorPlan& Plan);

	/** How many pieces of a kind stand. */
	int32 PieceCount(ECataclysmFieldPiece Piece) const { return PiecesOfKind(static_cast<int32>(Piece)); }

protected:
	virtual TConstArrayView<FCataclysmGroundPieceKind> Kinds() const override;
	virtual FVector Shaped(int32 Kind, int32 Form, const FVector& At) const override;
	virtual void Place(const FCataclysmFloorPlan& Plan, FPlaces& Places) const override;
	virtual const TCHAR* PlaceName() const override { return TEXT("War field"); }
};
