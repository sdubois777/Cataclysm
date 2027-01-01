// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class UMaterialParameterCollection;
class UStaticMesh;
class UWorld;

/** What a piece of the Void's town is. */
enum class ECataclysmTownPieceKind : uint8
{
	/** A house under its roof, on the cells it says. */
	House,
	/** Its walls without a roof: for a house the plan calls broken. */
	HouseRuin,
	/** No higher than 90 cm: where it would hide walked ground. `low_4` and `low_5` have gaps, but their cells stay closed. */
	HouseLow,
	/** What fell from a house, 35 to 39 cm high. */
	Heap,
	/** Four metres of the chapel's wall. */
	Wall,
	/** Two walls that meet: one comes along +Y into the corner, the other leaves it along +X. */
	Corner,
	/** Against the outer side of a tall wall: its back is at its origin, it reaches toward -X. */
	Buttress,
	/** `doorway` is whole, for a way of 2 m. `door_side`, `door_low` and `door_steps` make one of three cells: a side, turned half round the other, and steps between. */
	Door,
	Column,
	Drum,
	Altar,
	Tomb,
	/** On a tall wall, at the wall's own origin: what is left of a roof. It leans toward +X. */
	Rafters,
	/** Rises out of the depth a little past the edge, which is on its -X side. */
	ArmStanding,
	/** Over an edge that runs along Y through its origin, with the ground on its -X side. */
	ArmOverEdge,
	/** Stands at the origin and the turn of a house of 2 by 2 cells, with the depth behind it: `arm_house_1` with house_4, 5 and 6, `arm_house_2` with house_4 and 6. */
	ArmRoundHouse,
	/** Only over the burning city, and never turned: it was drawn for the one camera. */
	ArmToCity,
	GrowthOnGround,
	/** Its origin is at the foot of the wall's face, and it looks toward -X. */
	GrowthOnWall,
	/** Its eye looks toward -X: turned by at most 12 degrees. */
	Sac,
	Slime,
	/** Of the square: 3.9 m across. `fountain_eye` stands on the same place and turn. */
	Fountain,
	/** What looks out of the fountain's upper bowl. Its eye looks toward -X: turn it with the fountain by at most 20 degrees, or not at all. */
	FountainEye,
	Well,
	/** 2.5 by 1.6 m, its counter toward -X. */
	Stall,
	/** Its shafts lie toward +Y and reach 2.7 m from its middle. */
	Wagon,
	Bench,
	/** A barrel, crates, sacks, jars, a wheel, planks, a fallen stone, a fallen piece of wall. */
	Small,
	/** For the bare floor of a HouseRuin or within a HouseLow, where nobody walks. The hearth's back (+X) belongs against the wall. */
	OnRuinFloor,
	/** Paved ground that has broken off; its origin is the middle of its upper side. The floor hangs plates of its own beside the town already. */
	Plate,
	/** A house that has gone down with its ground: 6 to 17 m below the floor, tilted by up to 15 degrees. Its origin is the ground it stands on. */
	Sunken,
	/** The burning city, 65 m below: its origin is the middle of the hole, on the floor, and it is never turned. Whatever lies between must be open there. */
	City,
};

/** Which material a piece wears. */
enum class ECataclysmTownPieceLook : uint8
{
	House,
	Chapel,
	/** Sways by up to 12 cm at its tip. */
	Arm,
	/** Lies on stone, so it sways by 4. */
	ArmLying,
	/** In thinner haze. */
	ArmToCity,
	/** Nothing of it moves. */
	Growth,
	Things,
	/** The same in thinner haze, so that it is still seen far below. */
	Sunken,
	/** Gives its own light. */
	City,
};

/** A box that stops a body, in the piece's own axes, its foot on the ground. */
struct FCataclysmTownPieceStop
{
	FVector2D Middle = FVector2D::ZeroVector;
	FVector2D Half = FVector2D::ZeroVector;
	float YawDegrees = 0.0f;
	float HighCm = 0.0f;
};

/** One length of an arm, as a box: where it is, and how low and how high. */
struct FCataclysmTownPiecePart
{
	FVector2D Middle = FVector2D::ZeroVector;
	FVector2D Half = FVector2D::ZeroVector;
	float YawDegrees = 0.0f;
	float LowCm = 0.0f;
	float HighCm = 0.0f;
};

/** One piece: centimetres, its origin on the ground, its front toward -X, which is toward the camera. */
struct FCataclysmTownPieceRow
{
	/** Its model is SM_Void_<Name>. */
	const TCHAR* Name = TEXT("");
	ECataclysmTownPieceKind Kind = ECataclysmTownPieceKind::House;
	ECataclysmTownPieceLook Look = ECataclysmTownPieceLook::House;

	/** The cells it fits along X and Y when it is not turned. Turned by 90 degrees it fits the other way round. None for what follows no cells. */
	FIntPoint Cells = FIntPoint::ZeroValue;

	/** What is drawn reaches from here to there. */
	FVector Low = FVector::ZeroVector;
	FVector High = FVector::ZeroVector;

	/** None: it is no higher than a step, or stands where no body comes. */
	TArray<FCataclysmTownPieceStop> Stops;

	int32 Triangles = 0;

	/** An arm, from half a storey under the edge to its tip: its whole box holds much that is not arm. None for everything else. */
	TArray<FCataclysmTownPiecePart> Parts;
};

/**
 * The pieces the Void's town is put together from. The rows are made from the pieces themselves by `tools/models/void_town_export.py table`, and the models
 * and materials by `tools/generate_void_pieces.py`.
 *
 * THE CHAPEL'S WALL STANDS AT THE EDGE OF ITS CELL THAT FACES THE CHAPEL'S INSIDE, so one walks up to it: its origin is `WallAsideCm` from the cell's middle
 * toward the inside. For `corner_tall` and `corner_low` that holds along both axes. Every wall may be turned half round.
 *
 * NO HOUSE FILLS 3 x 3, 4 x 3 OR 3 x 4 CELLS. Two houses share the large ones, and 3 x 3 is a house with a low wall or a heap before or behind it.
 */
namespace CataclysmTownPieces
{
	/** Half a cell less half a wall. */
	constexpr float WallAsideCm = 163.0f;

	CATACLYSM_API TConstArrayView<FCataclysmTownPieceRow> All();

	/** The row of that name, or null. */
	CATACLYSM_API const FCataclysmTownPieceRow* Find(const TCHAR* Name);

	/** Its model, which wears its material already, or null where it was not imported. */
	CATACLYSM_API UStaticMesh* ModelOf(const FCataclysmTownPieceRow& Row);

	/**
	 * Where the player stands, for every eye of the town: the one vector of the collection MPC_Void_Town. To be called once a frame while a town stands.
	 * Without a place the eyes look straight ahead. Answers whether the collection was there.
	 */
	CATACLYSM_API bool TellThePlayersPlace(UWorld* World, const TOptional<FVector>& Place);

	/** The same with the collection in hand, for who tells it each frame. */
	CATACLYSM_API bool TellThePlayersPlace(UWorld* World, UMaterialParameterCollection* Collection, const TOptional<FVector>& Place);

	/** The collection MPC_Void_Town, loaded, or nothing where it was never made. */
	CATACLYSM_API UMaterialParameterCollection* PlaceCollection();
}
