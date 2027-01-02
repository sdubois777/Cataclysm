// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmFieldPlan.h"
#include "Dungeon/CataclysmGroundSolid.h"
#include "Dungeon/CataclysmSiege.h"

struct FCataclysmFieldPieceRow;
struct FCataclysmFloorPlan;

/** What is set down on War's field beside what its plan has. The first five stand and stop a body at their own blocks; the others lie flat, or are a crater full of water, and one walks over them. */
enum class ECataclysmFieldGroup : uint8
{
	/** A tent with what belongs to it, a smithy, a kitchen or a train of carts, on two by two cells. */
	Camp,
	/** One cell of stores, trunks, a cart, a fire or what was ridden down. */
	Stores,
	/** Stone balls beside an engine. */
	Stones,
	/** A standard that is planted in the mud, or spears that lean on one another. */
	Standard,
	/** An engine that is broken and still stands. */
	Wreck,

	/** A crater full of water to its brim. */
	FullCrater,
	FallenEngine,
	FallenCart,
	FallenStandard,
	Shields,
	Count
};

/** One of them, on the cells it takes. */
struct FCataclysmFieldPlaced
{
	ECataclysmFieldGroup Kind = ECataclysmFieldGroup::Shields;
	FIntRect Cells = FIntRect(0, 0, 0, 0);

	/** How far it is turned. At 0 its front looks toward the camera. */
	float YawDegrees = 0.0f;

	/** Which piece it is, as `CataclysmFieldPieces::All` counts them. None for a crater, which is the ground's. */
	int32 Row = INDEX_NONE;
};

/** One piece where it stands: centimetres from the middle of the floor. */
struct FCataclysmFieldStood
{
	int32 Row = 0;
	FTransform Place;

	/** It stands on a bank: its height counts from the ground's there, which only the ground knows. */
	bool bOnABank = false;
};

/** One of the siege's weapons, which is a creature's body and no piece of the field: the game mode puts it there. */
struct FCataclysmFieldWeapon
{
	ECataclysmSiegeWeapon Kind = ECataclysmSiegeWeapon::Bombard;

	/** From the middle of the floor, in centimetres. */
	FVector Where = FVector::ZeroVector;
};

/** One solid thing of a War field: a block that stops a body. */
struct FCataclysmFieldSolid : FCataclysmGroundSolid
{
	/** What it is, as the cells it stands on say; `Mud` for a group and for the great sword. */
	ECataclysmFieldCell Kind = ECataclysmFieldCell::Mud;
};

/**
 * WHAT STANDS AND LIES ON WAR'S FIELD, from the finished plan and its seed alone: the groups beside the plan's own things, so that no screen is empty while one walks, and
 * every piece with the blocks that stop a body. `docs/War_Field_Plan.md` has the rules.
 *
 * THE PLAN STAYS AS IT IS. A group is a layer of its own on walked ground: `IsBlocked` says which cells it takes.
 * WORKED OUT ONCE for a floor: `FCataclysmFloorGenerator` puts it into the plan, and everybody else asks `For`. Worked out again on a plan some of whose cells were filled
 * in between it would be another one.
 */
struct CATACLYSM_API FCataclysmFieldStanding
{
	static constexpr int32 Kinds = static_cast<int32>(ECataclysmFieldGroup::Count);

	/** Cells free between two groups, and round both ends of the floor and every way over a trench. */
	static constexpr int32 FreeBetween = 2;
	static constexpr int32 FreeRoundAWay = 3;

	/** Of a hundred walked cells so many at most are stood on, of a hundred places for creatures so many are lost, and no higher is anything that lies. */
	static constexpr int32 MostInAHundred = 5;
	static constexpr int32 MostPlacesLostInAHundred = 10;
	static constexpr float HighestLyingCm = 22.0f;

	/** So much walked ground at most may be hidden from the camera behind what stands, past its own cells. */
	static constexpr float MostHiddenCm = 60.0f;

	/** How far before a trench's brim the middle of the great sword lies: its guard and its hilt then stop a body before the way, a cell from it, and its blade goes over the way. */
	static constexpr float SwordBeforeTheBrimCm = 110.0f;

	/** How thick the bank of a pit is that one walks into: a narrower one beside the long trebuchet. */
	static constexpr double OpenBankThickCm(bool bTrebuchet) { return bTrebuchet ? 130.0 : 190.0; }

	/** How far from the middle of such a pit its bank begins to stop a body: a hand behind where one sees it begin. */
	static constexpr double BankStopsFromCm(bool bTrebuchet) { return 620.0 - OpenBankThickCm(bTrebuchet); }

	/** The trebuchet is eight metres high: nobody comes nearer to it on the way. */
	static constexpr float TrebuchetFromTheWayCm = 600.0f;

	/** The shortest way from the arrival to the stairs. Nothing stands or lies on it. */
	TArray<FIntPoint> Way;

	TArray<FCataclysmFieldPlaced> Groups;

	TArray<FCataclysmFieldStood> Pieces;
	TArray<FCataclysmFieldSolid> Blocked;

	/** The engine of each of the plan's pits, as `CataclysmFieldPieces::All` counts them. */
	TArray<int32> Engines;

	/** On a weapons' floor of War's siege, one in each of the plan's pits, in their order. Empty on every other field. */
	TArray<FCataclysmFieldWeapon> Weapons;

	/** The cells of walked ground that something stands in: no way leads over them. Those of the groups that stand, the sword's guard and hilt, the table. */
	TArray<FIntPoint> Taken;

	/** Where the player looks down on the plain and the burning city, on the brow. */
	FVector FarEnd = FVector::ZeroVector;

	/** `bKeepsSquads`: the ground the plan keeps for squads stays free, as War's siege needs it. */
	static FCataclysmFieldStanding Of(const FCataclysmFloorPlan& Plan, bool bKeepsSquads = false);

	/** The one the plan brings with it, or a new one for a plan that came straight from its maker. */
	static TSharedRef<const FCataclysmFieldStanding> For(const FCataclysmFloorPlan& Plan);

	/** Closes the cells of `Plan` that nothing may roll over by itself, a wagon or a procession: `Taken`. */
	static void CloseForWhatRolls(FCataclysmFloorPlan& Plan);

	static bool IsUpright(ECataclysmFieldGroup Kind) { return Kind < ECataclysmFieldGroup::FullCrater; }

	/** Whether one sees at once that something is there: every kind but small heaps. */
	static bool IsLarge(ECataclysmFieldGroup Kind) { return Kind != ECataclysmFieldGroup::Shields && Kind != ECataclysmFieldGroup::Stones && Kind != ECataclysmFieldGroup::Stores; }

	/** How much ground past its own cells a piece hides from the camera, which looks down at 60 degrees. */
	static float HidesPastItsCells(const FCataclysmFieldPieceRow& Row, int32 CellsDeep);

	/**
	 * Whether at least 60 cm of a box is on the screen of somebody who stands at the middle of a cell. In centimetres from the grid's corner. WHAT THE GAME'S CAMERA
	 * SHOWS of the ground, 8 m away and 60 degrees down, in a picture of 16 to 9: 9.2 m ahead and 3.9 m behind. To each side a little less than it shows: 6 m at the lower
	 * edge, 8 beside the player and 11 at the upper edge, where it shows 6.8 and 13.4.
	 */
	static bool IsOnTheScreen(const FVector2f& Low, const FVector2f& High, const FIntPoint& From);

	/** Whether something stands on a cell of walked ground, so that no body can. */
	bool IsBlocked(const FIntPoint& Cell) const { return Taken.Contains(Cell); }

	/** And whether something stands or lies there. */
	bool IsTaken(const FIntPoint& Cell) const;

	/** The walked cells in whose middle a body of this radius would stand in something. */
	TArray<FIntPoint> CellsWithoutRoomFor(const FCataclysmFloorPlan& Plan, float RadiusCm) const;
};
