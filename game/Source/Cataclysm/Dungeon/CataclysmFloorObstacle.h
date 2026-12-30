// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NavModifierComponent.h"
#include "CataclysmFloorObstacle.generated.h"

class ACataclysmDungeonFloor;
class UDecalComponent;
class UProceduralMeshComponent;
class UStaticMeshComponent;

/** What an obstacle placed during play is. */
UENUM(BlueprintType)
enum class ECataclysmObstacleKind : uint8
{
	/** Solid to the wall height: stops the player, creatures and shots. Heaven's Quake. */
	Pillar,

	/** A hole: stops the player and creatures, and a shot flies over it. Cryptquake. */
	Pit,
};

/** Takes a pit's own outline off the navigation mesh, eight corners rather than the square round them. */
UCLASS()
class CATACLYSM_API UCataclysmPitNavigationBlock : public UNavModifierComponent
{
	GENERATED_BODY()

public:
	virtual void GetNavigationData(FNavigationRelevantData& Data) const override;

	/** The corners it closes, in the world, at the height of its owner. */
	TArray<FVector2D> Corners;
};

/**
 * An obstacle a rule puts on a dungeon floor DURING PLAY, over one cell or a block of them. Issues #1820 and #41.
 *
 * THE FLOOR IS BUILT ONCE AND DOES NOT CHANGE, so a cell a rule closes mid-floor is closed by this actor standing on
 * it, not by rebuilding the floor's geometry. Three things close it, and each answers a different reader:
 *
 * - ITS COLLISION stops the player's keyboard movement and every creature's capsule. A pillar's mesh blocks with the
 *   "BlockAll" profile, so a shot stops on it too. A pit's blocker is one body of the full wall height with the engine's
 *   "InvisibleWall" profile -- WorldStatic, Visibility ignored, everything else blocked -- so a shot, which finds walls
 *   on the Visibility channel (`ACataclysmProjectile::TraceStep`), flies over it. Full height, because the Abyssal
 *   Warden's charge looks for WorldStatic objects with a sphere at body height and passes under anything shorter.
 * - A NAVIGATION MODIFIER OF NavArea_Null over its cells takes them off the navigation mesh, so click-to-move and every
 *   creature's path go round. Measured 2026-10-02 against two other ways (docs/DECISIONS.md): the cheapest main-thread
 *   update, and the only one of the three that left nothing walkable on the obstacle. A pillar's box is `FailsafeExtent`,
 *   because `UNavModifierComponent::CalculateBounds` sizes itself only from components that affect navigation, and
 *   nothing this actor draws does.
 * - THE FLOOR PLAN: `ACataclysmDungeonFloor::BlockCell` turns its cells Solid, so every rule that chooses a cell from
 *   the plan passes it by. The game mode does that, not this actor, because the plan is the floor's.
 *
 * A WARNING FIRST. `Place` puts down only the marker -- a pillar's thin plate, or the cracks a pit will open along, no
 * collision, no navigation change -- and `Raise` turns it into the obstacle when the warning is over.
 *
 * A PIT IS A PICTURE WITH DEPTH ON THE FLOOR, `M_Death_BonePit`: eight sided, torn, 1.5 m deep and full of old bones. WHAT
 * STOPS A STEP IS WHAT IS SEEN TO BE OPEN: its body and its part of the navigation mesh have the same eight sides. Until
 * 2026-12-30 it was the engine's grey cube pressed flat, with a square blocker; the owner: "still doesn't do anything and
 * is just grey squares that block your movement instead of pits of bone". A game without the picture shows nothing there.
 */
UCLASS()
class CATACLYSM_API ACataclysmFloorObstacle : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmFloorObstacle();

	/**
	 * A warning marker over these cells, coloured by the row's type, or null. The cells must be a square block: one
	 * cell, or two by two. The obstacle stands in their middle.
	 */
	static ACataclysmFloorObstacle* Place(UWorld* World, const ACataclysmDungeonFloor& Floor,
										  const TArray<FIntPoint>& InCells, ECataclysmObstacleKind InKind, FName InRowKey,
										  FName InCataclysmType);

	/** The warning is over: the obstacle stands, with its collision and its navigation modifier. */
	void Raise();

	/** Still only the warning marker. */
	bool IsWarning() const { return !bRaised; }

	/** What it is. */
	ECataclysmObstacleKind ObstacleKind() const { return Kind; }

	/** The cells it covers. */
	const TArray<FIntPoint>& CoveredCells() const { return Cells; }

	/** The row that placed it. */
	FName RowKey() const { return Row; }

	/** The row's type, which colours it. */
	FName CataclysmType() const { return ObstacleType; }

	/** Half its width, in centimetres: half a cell for one cell, a whole cell for two by two. */
	float HalfWidthCm() const { return HalfWidth; }

	/** Its navigation modifier, or null while it is a warning. */
	UNavModifierComponent* NavigationBlock() const { return NavBlock; }

	/** A raised pit's collision, one convex body with its eight sides. Null for a pillar, whose mesh collides. */
	UProceduralMeshComponent* PitBlocker() const { return Blocker; }

	/** How many of the creatures that come out of it have not come yet, because no place round it had room. The game mode's. */
	int32 StillToCome = 0;

	/** What a pillar draws. Hidden for a pit. */
	UStaticMeshComponent* Shape() const { return Drawn; }

	/**
	 * The broken wall tops that lie on a raised pillar, as on every block of the floor's walls. None on a warning, on a
	 * pit, or on a floor whose walls have none.
	 */
	const TArray<TObjectPtr<UStaticMeshComponent>>& WallTopPieces() const { return Caps; }

	/**
	 * The material a pillar's warning plate is painted in: the engine's basic shape material, which has the vector
	 * parameter "Color". THE CUBE'S OWN MATERIAL IS NOT THIS ONE. The engine's cube wears its grey checker,
	 * `WorldGridMaterial`, which has no such parameter, so until 2026-12-30 nothing here was ever painted: the plates
	 * and the pillars stood in the checker. The owner, 2026-12-26: "Some sections of wall aren't being painted with
	 * the texture".
	 */
	static const TCHAR* PaintedMaterialPath;

	/** What a pit draws, cracks first and then the hole. Null for a pillar. */
	UDecalComponent* Pit() const { return PitPicture; }

	/** Puts the pit's picture on it, once it has been loaded. Asked again on every beat until then. */
	void DrawThePit();

	/** Where dust rose as the floor fell in: its middle and four places toward its rim. Empty before that, and for a pillar. */
	const TArray<FVector>& DustPlaces() const { return DustRose; }

	/** Whether a place on the floor lies in the pit's eight sides, or within `BeyondCm` of them. */
	bool IsInThePit(const FVector& Where, float BeyondCm = 0.0f) const;

	/** The pit's picture, made by `tools/generate_death_modifier_grounds.py`. */
	static const TCHAR* const PitMaterialPath;

	/**
	 * THE DUST OF ITS FALL IS OPEN GRAVE'S (`NS_Death_Collapse`), where a floor falls in as well: grey-brown dust pressed up out
	 * of the hole, and stones and earth that slide in after it, gone after 1.2 seconds. It is made for a hole of 5 m and rises
	 * above the head at that size, so a pit has five small ones, 2.25 m each, which stay below the hip.
	 */
	static const TCHAR* const PitDustPath;
	static constexpr float PitDustMadeForCm = 500.0f;
	static constexpr float PitDustRadiusCm = 225.0f;
	/** How far from the middle four of the five lie, so that they reach just over the rim. */
	static constexpr float PitDustAsideCm = 230.0f;

	/** Everything a pit needs to be seen, to be loaded before the first one opens. */
	static TArray<FString> PitFiles();

	/** How thick a pillar's warning plate is. */
	static constexpr float PlateThicknessCm = 6.0f;

	/**
	 * A pit's shape, which its picture is made with: `DEEP` and `CORNER` in `tools/bone_pit_pictures.py`. How deep it looks,
	 * and how much of half its width each side runs from the middle to its corner. Judgements: deeper than a grave, and its
	 * bones still in the light; eight sides, because a hole torn in a floor has no right angles.
	 */
	static constexpr float PitDepthCm = 150.0f;
	static constexpr float PitCornerShare = 0.6f;

	/** The floor's height under it. Read by tests. */
	float FloorHeight() const { return FloorZ; }

	/** The collision profile a pillar uses. */
	static const FName PillarProfile;

	/** The collision profile a pit's blocker uses. */
	static const FName PitProfile;

private:
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UStaticMeshComponent> Drawn;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UProceduralMeshComponent> Blocker;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UDecalComponent> PitPicture;

	UPROPERTY()
	TObjectPtr<UNavModifierComponent> NavBlock;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Caps;

	/** The floor it stands on, whose wall stone and wall tops a raised pillar wears. */
	TWeakObjectPtr<ACataclysmDungeonFloor> OnFloor;

	TArray<FIntPoint> Cells;
	ECataclysmObstacleKind Kind = ECataclysmObstacleKind::Pillar;
	FName Row;
	FName ObstacleType;
	float HalfWidth = 0.0f;
	/** The floor's height under it, which the drawn shape and the pit's box stand on. */
	float FloorZ = 0.0f;
	bool bRaised = false;
	/** When the floor began to crack and when it fell, in the world's seconds. */
	float WarnedAt = 0.0f;
	float FellAt = 0.0f;
	/** A quarter turn or several, so that no two pits look the same. Its eight sides fit all of them. */
	int32 QuarterTurns = 0;
	TArray<FVector> DustRose;

	/**
	 * A RAISED PILLAR IS A PIECE OF WALL (2026-12-30): it wears the stone of the floor's walls and their broken tops,
	 * so a passage a rule closes is closed by wall and not by a block of another look. On a floor without that stone
	 * it keeps its type's colour.
	 */
	void WearTheWalls();

	/** The floor falls in: the pit's picture, what stops a step at its rim, and its part of the navigation mesh. */
	void OpenThePit();

	/** Dust rises out of it as it falls in, and with it the last stones slide down. */
	void RaiseTheDust();

	/** Sets what a pillar draws: the thin plate of its warning, or its full height. */
	void DrawAs(bool bFullHeight);
};
