// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "Dungeon/CataclysmTownPieces.h"
#include "Dungeon/CataclysmTownPlan.h"

struct FCataclysmFloorPlan;

/** One piece of a town where it stands: centimetres from the middle of the floor. */
struct FCataclysmTownPlaced
{
	/** Which piece, as `CataclysmTownPieces::All` counts them. */
	int32 Row = 0;

	FTransform Place;

	/** Pieces of one number are meant to touch: a house and the arm round it, a wall and what leans on it. */
	int32 Group = 0;
};

/** One solid thing of a town: a block that stops a body. */
struct FCataclysmTownSolid : FCataclysmGroundSolid
{
	/** What it is, as the cells it stands on say. */
	ECataclysmTownCell Kind = ECataclysmTownCell::House;

	/** IT STANDS ON GROUND THAT IS WALKED ON, so the navigation has to know it. Everything else stands on closed cells, and the floor's edge runs round those. */
	bool bOnWalkedGround = false;

	/** As the piece's. */
	int32 Group = 0;

	/** A shot passes what is lower than this. */
	static constexpr float ShotsPassBelowCm = 100.0f;

	/** And what stops a body there is this high, from the ground up: nobody steps onto a sack. */
	static constexpr float LowStopsAreCm = 120.0f;
};

/**
 * WHAT STANDS ON A FLOOR OF THE VOID'S TOWN, AND WHERE: houses, walls, the chapel's inside, the black arms and what grows, from the floor's plan and its
 * seed alone. No world is asked, so a test can look at hundreds of floors. `docs/Void_Town_Plan.md` has the rules.
 *
 * NOTHING HIGHER THAN A METRE HAS WALKED GROUND STRAIGHT BEHIND IT, as the camera sees it, but a few of the chapel's columns.
 * A BODY OF `BodyRoundCm` fits at the middle of every walked cell and goes from there to the next in a straight line.
 */
struct CATACLYSM_API FCataclysmTownStanding
{
	static constexpr float BodyRoundCm = 60.0f;

	/** The same house is not seen twice: as far apart as the camera sees, where the town has enough plots to choose. */
	static constexpr float TwinsApartCm = 2500.0f;

	/** One arm is in sight at a time. */
	static constexpr float ArmsApartCm = 2600.0f;
	static constexpr int32 MostArms = 7;

	/** Groups on the open ground: so much free between two, so far from the start, the stairs and the chapel's door, and so much of what is walked on they may take. */
	static constexpr float GroupsApartCm = 800.0f;
	static constexpr int32 GroupsFromTheDoorsCells = 3;
	static constexpr float GroupsShare = 0.055f;
	/** Two of a kind are not nearer than this. */
	static constexpr float GroupTwinsApartCm = 3000.0f;
	static constexpr int32 FewestNests = 3;

	TArray<FCataclysmTownPlaced> Pieces;
	TArray<FCataclysmTownSolid> Blocked;

	/** The cells of walked ground that the groups on it stand in: no way leads over them. */
	TArray<FIntPoint> Groups;

	/** Where the ground is darker, in centimetres from the corner of the floor's first cell, and how far round. */
	TArray<FVector3f> Dark;

	/** The middle of the hole the burning city is seen through, on the floor: on the last floor of a dungeon, where it has such a pit, or nothing. */
	TOptional<FVector> City;

	/** How large that hole is, along X and across it: a little more than the pit, so that its rim is the ground's own. */
	static constexpr float HoleDeepCm = 590.0f;
	static constexpr float HoleWideCm = 620.0f;

	static FCataclysmTownStanding Of(const FCataclysmFloorPlan& Plan);

	/** The lengths of an arm where it stands, in centimetres from the middle of the floor. None for everything else. */
	static TArray<FCataclysmTownPiecePart> PartsOf(const FCataclysmTownPlaced& One);

	/**
	 * Closes the cells of `Plan` that nothing may roll over by itself, a wagon or a procession: those of the groups, and those at each of the chapel's columns
	 * where what is two cells wide still gets to the stairs.
	 */
	static void CloseForWhatRolls(FCataclysmFloorPlan& Plan);

	/** The walked cells in whose middle a body of this radius would stand in something. */
	TArray<FIntPoint> CellsWithoutRoomFor(const FCataclysmFloorPlan& Plan, float RadiusCm) const;
};
