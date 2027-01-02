// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmPlacedThingLook.h"

class AActor;
class ACataclysmDungeonFloor;
class UWorld;
struct FCataclysmFloorPlan;

/**
 * THE ROOM A PLACED THING TAKES ONCE IT HAS A MODEL: it is as wide as it looks, so nobody walks through an altar. Accepted by
 * the coordinating session on 2026-12-23, with two conditions. IT NEVER CLOSES A WAY: the widest creature still gets from
 * every cell to every other and to the stairs, and where it would not, the thing goes to the next free place. AND IT STAYS IN
 * REACH OF THE PLAYER'S HAND, because the reach is measured to its edge.
 *
 * NOTHING HERE CONCERNS A THING WITHOUT A MODEL, which stands and is walked through as before.
 */
struct CATACLYSM_API FCataclysmPlacedThingRoom
{
	/** Half the width of the widest creature: the Psyker's or the Void Nexus's 70 cm at the highest rung's 2.49. */
	static constexpr float WidestCreatureRadiusCm = 175.0f;

	/** Half a row's width, and half the height of the body it gets, a capsule, which is never lower than it is wide. */
	static float RadiusOf(const FCataclysmPlacedThing& Row) { return 0.5f * Row.WidthCm; }
	static float HalfHeightOf(const FCataclysmPlacedThing& Row)
	{
		return FMath::Max(0.5f * Row.HeightCm, RadiusOf(Row));
	}

	/** How far the edge of a solid placed thing is from its middle; 0 for everything else. */
	static float SolidRadiusOf(const AActor* Thing);

	/** The same as whoever stands at `From` and wants to strike it measures it, a weapon of War's siege included: 0 for everybody who is no thing. */
	static float SolidRadiusToward(const AActor* Thing, const FVector& From);

	/**
	 * Whether everything that could be walked to on `Plan` still can be, by a walker `WalkerRadius` wide to each side, round
	 * these `Things`: X and Y of each are its place and Z its radius, all in cells. A cell is lost when the walker cannot
	 * stand in its middle, and a step between two when it cannot walk it straight. No when the entrance or the exit is lost.
	 */
	static bool EveryWayStaysOpen(const FCataclysmFloorPlan& Plan, const TArray<FVector>& Things, float WalkerRadius);

	/**
	 * On a floor with an open edge, the Void's town or War's field, whether each way beside `Things` stays open ITSELF, though
	 * another leads on: a way over a trench, a bridge or a street, none of which has a detour within two cells. The
	 * coordinating session, 2026-12-23. Yes on every other floor, where one of two ways may be closed.
	 */
	static bool NoWayBesideIsClosed(const FCataclysmFloorPlan& Plan, const TArray<FVector>& Things, float WalkerRadius);

	/**
	 * `EveryWayStaysOpen` and `NoWayBesideIsClosed`, asked twice where section barriers are closed: on `Plan`, in which their
	 * cells are rock, and with those cells open, as they will be. The row before a closed barrier is a dead end only until it
	 * opens.
	 */
	static bool EveryWayStaysOpenBesideBarriers(const FCataclysmFloorPlan& Plan, const TArray<FIntPoint>& ClosedBarriers,
												const TArray<FVector>& Things, float WalkerRadius);

	/** The cells in whose middle a walker `WalkerRadius` wide to each side cannot stand for `Things`, all in cells. */
	static TSet<FIntPoint> CellsTakenBy(const TArray<FVector>& Things, float WalkerRadius);

	/** The widest creature's radius in this floor's cells. */
	static float WidestWalkerOn(const ACataclysmDungeonFloor& Floor);

	/** The solid things standing on this floor, as `EveryWayStaysOpen` asks for them, except `But` and what those rules placed. */
	static TArray<FVector> SolidOn(const ACataclysmDungeonFloor& Floor, const AActor* But = nullptr,
								   TConstArrayView<FName> ButOfRules = {});

	/** Where a thing of `Row` at `Where` is on this floor, as `EveryWayStaysOpen` asks for it. */
	static FVector InCells(const ACataclysmDungeonFloor& Floor, const FCataclysmPlacedThing& Row, const FVector& Where);

	/** The cells in whose middle the widest creature cannot stand for a solid thing, so that none is placed there. */
	static TSet<FIntPoint> CellsTakenOn(const ACataclysmDungeonFloor& Floor);

	/**
	 * `Where`, or, when a solid thing stands there, the nearest place beside it that has ground, room for `Body` and no chasm.
	 * For a player whose save is older than the thing's width. `Where` when there is no such place.
	 */
	static FVector PlaceFor(const APawn& Body, const FVector& Where);

	/**
	 * Whether a thing of `Row` may stand at `Where` beside `Others`. Yes for a row without its models, which is not solid.
	 * NO WAY MAY LEAD OVER A CHASM of Those in the Dark OR THROUGH THE THREE BY THREE CELLS ROUND IT, where its pull is not
	 * walked out of (2026-12-30), nor end at a section barrier that will open. AND NONE STANDS ON A
	 * SQUAD'S PLACE of a War field, which that floor keeps free (`OnASquadsPlace`).
	 *
	 * NOR IN THE WAY OF SUPPLY LINES' WAGON OR OF FUNEREAL PROCESSION. The coordinating session, 2026-12-23. Their ways are
	 * planned after a floor's things are placed and lead round them (`ACataclysmDungeonGameMode::PlanForTheProcession`), so a
	 * thing placed before leaves every way two cells across as it is, and one placed after keeps off the way that is left.
	 */
	static bool MayStandAt(const ACataclysmDungeonFloor& Floor, const FCataclysmPlacedRow& Row, const FVector& Where,
						   const TArray<FVector>& Others);

	/** Whether `Thing`, as `InCells` gives it, reaches into one of `FCataclysmFieldPlan::Squads`. Never on another layout. */
	static bool OnASquadsPlace(const FCataclysmFloorPlan& Plan, const FVector& Thing);

	/** Whether these cells may be closed too, with the solid things that stand. Yes where none stands. */
	static bool MayCloseCells(const ACataclysmDungeonFloor& Floor, const TArray<FIntPoint>& Cells);

	/**
	 * Makes `Thing` as wide as its look and leads walkers round it, unless that would close a way: then no, and it is walked
	 * through. The owner gives it the body; this decides, remembers and tells the navigation.
	 */
	static bool TakeRoom(AActor& Thing, UCataclysmPlacedThingLook& Look);

	/**
	 * The body of a thing that took its room: it stops whoever walks into it and nothing else. A shot, a line of sight and the
	 * cursor pass it, as they passed the thing without a model.
	 */
	static class UCapsuleComponent* GiveBody(AActor& Thing, const FCataclysmPlacedThing& Row);

	/** Takes that back, for a thing that is used up and still stands. */
	static void GiveUpRoom(AActor& Thing, UCataclysmPlacedThingLook& Look);
};
