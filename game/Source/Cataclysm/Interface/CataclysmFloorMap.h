// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Containers/BitArray.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Math/Box2D.h"
#include "Items/CataclysmItem.h"

#include "CataclysmFloorMap.generated.h"

struct FCataclysmFloorPlan;
class ACataclysmDungeonFloor;
class ACataclysmDungeonGameMode;
class UWorld;

/**
 * One run of seen walkable cells: cells `(X, FirstY)` to `(X, LastY)` inclusive.
 *
 * ALONG CELL Y AT ONE CELL X, BECAUSE THAT IS A ROW ON THE SCREEN. The camera looks along world +X, so +X is up on the
 * map and +Y is right (`UCataclysmFloorMap::ScreenOf`), and one cell X is one horizontal band of the map. A run is
 * drawn as one rectangle, which is what keeps the map's cost per frame at the number of runs rather than the number
 * of cells.
 */
struct CATACLYSM_API FCataclysmFloorMapRun
{
	int32 X = 0;
	int32 FirstY = 0;
	int32 LastY = 0;

	bool operator==(const FCataclysmFloorMapRun& Other) const
	{
		return X == Other.X && FirstY == Other.FirstY && LastY == Other.LastY;
	}
};

/**
 * Where the map is on the screen, and how large a cell is on it, in pixels.
 *
 * A SQUARE CENTRED ON THE SCREEN, WITH THE PLAYER AT ITS CENTRE. `Centre` is both: the map is drawn at a fixed scale
 * that moves with the player, the owner's choice of 2026-11-21 ("Centred on you").
 */
struct CATACLYSM_API FCataclysmFloorMapLayout
{
	/** The middle of the screen, which is where the player's own position is drawn. */
	FVector2D Centre = FVector2D::ZeroVector;

	/** Half the square's side. Nothing is drawn beyond it. */
	float HalfSide = 0.0f;

	/** How many pixels one 4 metre cell is across. */
	float PxPerCell = 0.0f;

	/**
	 * The heads-up display's scale on this screen, `UCataclysmHudScale::For`: every mark, line and word on the map is
	 * its size at 1080 times this.
	 */
	float Scale = 1.0f;

	/** The square itself. */
	FBox2D Area() const
	{
		return FBox2D(Centre - FVector2D(HalfSide, HalfSide), Centre + FVector2D(HalfSide, HalfSide));
	}
};

/** One drop the floor map marks. See `UCataclysmFloorMap::DropsToMark`. */
struct CATACLYSM_API FCataclysmFloorMapDrop
{
	/** Where it lies, in cell coordinates: a cell's centre is a whole number. */
	FVector2D CellPosition = FVector2D::ZeroVector;

	ECataclysmRarity Rarity = ECataclysmRarity::Everyday;

	/** Its rarity's colour from the gear rarity table. */
	FLinearColor Colour = FLinearColor::White;
};

/** The stairs as the floor map draws them. See `UCataclysmFloorMap::StairsToMark`. */
struct CATACLYSM_API FCataclysmFloorMapStairs
{
	/** Whether they are drawn at all. */
	bool bShown = false;

	/** Whether something still seals them (`ACataclysmDungeonGameMode::StairsSealedBy`): drawn as an outline. */
	bool bSealed = false;

	/** Where they stand, in cell coordinates. */
	FVector2D CellPosition = FVector2D::ZeroVector;
};

/** What the floor map marks of what still holds the stairs. See `UCataclysmFloorMap::ObjectivesToMark`. */
struct CATACLYSM_API FCataclysmFloorMapObjectives
{
	/** Each thing that must be slain or destroyed before the stairs open, where it stands, in cell coordinates. */
	TArray<FVector2D> Marks;

	/** The weapons of War's siege, from the moment one is on the floor: where each stands or stood, and whether it is destroyed. */
	struct FWeapon
	{
		FVector2D Where = FVector2D::ZeroVector;
		bool bDestroyed = false;
	};
	TArray<FWeapon> Weapons;

	/** The most creatures still to be slain under a rule that holds the stairs by a count; nought when none does. */
	int32 StillNeeded = 0;

	/** Whether the direction arrow is drawn. */
	bool bArrow = false;

	/** The creature the arrow points towards, the nearest one counted, in cell coordinates. */
	FVector2D ArrowToward = FVector2D::ZeroVector;
};

/**
 * Tab shows a map of the current floor over the game, so the player can see where they have been. Issue #2805, from
 * the owner's playtest of 2026-11-21: "Tab brings up a map overlay so you can make sure you aren't running in circles".
 *
 * WHAT IS DRAWN. The walkable cells the player has seen, at 40% opacity; the player, at the centre, pointing the way
 * they face; the stairs down once their cell has been seen or the player has been five minutes on the floor -- at the
 * map's edge, in their direction, when they lie beyond it, an outline while sealed and filled once open; and each drop
 * of Legendary rarity or above, gear or gems, lying in a seen cell, as a diamond in its rarity's colour, held at the
 * edge the same way. The loot filter is not asked (issue #3031, the owner: "Mark all legendary and higher on the
 * overlay map. Not just anything your filter doesn't hide."). No creatures in general: the owner chose "No enemies",
 * 2026-11-21. THE EXCEPTION THE OWNER ASKED FOR ON 2026-12-16: "for other mandatory things like killing altars in rift
 * dungeons or seal bearers etc we should show where they are or the general direction on the map". Each thing that
 * must be slain or destroyed before the stairs open is marked with an X where it stands, seen or not; and when the
 * stairs wait on a count of creatures, an arrow at the map's edge points towards the nearest once five or fewer are
 * left (`ObjectivesToMark`). A mark held at the edge carries a chevron pointing out, so it is not read as being there.
 *
 * WHAT COUNTS AS SEEN. Every cell within `RevealRadiusCells` of the player's cell that a straight line on the grid
 * reaches without crossing a Solid cell. Recorded on `ACataclysmDungeonFloor` and gone with the floor; not saved.
 *
 * THE GAME KEEPS RUNNING UNDERNEATH, as Diablo II's Automap does: "Note that gameplay doesn't stop when you bring up
 * the Automap" (classic.battle.net, Diablo II controls). `docs/DECISIONS.md` records the sources.
 *
 * EVERY JUDGEMENT IS A STATIC OVER PLAIN VALUES, for the reason `UCataclysmCombatOverlay` gives: `DrawHUD` never runs
 * under -nullrhi, so no test can see the map drawn. `ACataclysmHUD::DrawFloorMap` asks these and only draws.
 */
UCLASS()
class CATACLYSM_API UCataclysmFloorMap : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// ------------------------------------------------------------------
	// What has been seen
	// ------------------------------------------------------------------

	/**
	 * How far around the player a cell is seen, in cells. Three cells is 12 metres, about what the camera shows
	 * around the player at its default distance. A judgement, accepted 2026-11-21.
	 */
	static constexpr int32 RevealRadiusCells = 3;

	/**
	 * Marks every cell within `RadiusCells` of `From` that `LineOfSight` reaches as seen, sizing `Seen` to the plan
	 * first if it is not. A cell is within the radius when its centre is, measured straight.
	 *
	 * @return how many cells were newly seen; nothing, from a cell off the grid or one that is not walkable
	 */
	static int32 RevealAround(const FCataclysmFloorPlan& Plan, TBitArray<>& Seen, FIntPoint From, int32 RadiusCells);

	/**
	 * Whether a straight line on the grid from `From` to `To` crosses no Solid cell. The two ends are not asked, so a
	 * wall itself can be seen; what is behind it cannot.
	 */
	static bool LineOfSight(const FCataclysmFloorPlan& Plan, FIntPoint From, FIntPoint To);

	/** Whether a cell has been seen. Off the grid, or a record of the wrong size, answers false. */
	static bool IsSeen(const FCataclysmFloorPlan& Plan, const TBitArray<>& Seen, FIntPoint Cell);

	/** The seen walkable cells as runs along cell Y, in order of X then Y. Nothing unseen and nothing Solid. */
	static TArray<FCataclysmFloorMapRun> RunsOf(const FCataclysmFloorPlan& Plan, const TBitArray<>& Seen);

	/**
	 * The seen cells of a town on which something solid stands, as runs in the same order: its houses, its walls and the fountain.
	 * They are drawn dark, so a street is told from the depth, which is not drawn at all. ON WAR'S FIELD its trenches, engines, tents,
	 * stakes and palisade, and nothing past the brow. Nothing on any other floor. 2027-01-01.
	 */
	static TArray<FCataclysmFloorMapRun> HouseRunsOf(const FCataclysmFloorPlan& Plan, const TBitArray<>& Seen);

	// ------------------------------------------------------------------
	// Where it is drawn
	// ------------------------------------------------------------------

	/** The map's square is this share of the screen's shorter side. A judgement, accepted 2026-11-21. */
	static constexpr float AreaShareOfShorterSide = 0.7f;

	/**
	 * How many pixels a cell is across at a heads-up display scale of 1, which is a screen 1080 pixels high at an
	 * Interface size of 100%; it scales with the heads-up display (`UCataclysmHudScale::For`).
	 *
	 * A JUDGEMENT, set 2026-11-21. The owner chose a fixed scale that moves with the player for "Larger detail", so it
	 * has to be larger than fitting the whole floor, which for a 48 cell floor in a 756 pixel square is about 16 a
	 * cell. At 24 the square shows about 31 cells across, 126 metres: most of a floor, with the far parts off its edge.
	 */
	static constexpr float PxPerCellAt1080 = 24.0f;

	/** The screen height `PxPerCellAt1080` is stated at. */
	static constexpr float ReferenceHeightPx = 1080.0f;

	/**
	 * Where the map is on a screen of this size, at the heads-up display's scale there (`UCataclysmHudScale::For`).
	 *
	 * THE SQUARE IS `AreaShareOfShorterSide` OF THE SHORTER SIDE, AND NEVER SO LARGE THAT A MARK HELD ON ITS EDGE REACHES
	 * THE SKILL BAR: its half side is cut to end `EdgeMarkReachPx` and `ClearOfTheBarPx` above the bar's dark edge. At an
	 * Interface size of 100% and 115% the share is the smaller on every screen; at 130% and above the bar is. Without
	 * the cut a chevron drew over the boxes at 130% and 150% on every screen height (the heads-up display scaling's
	 * second slice, 2026-12-17).
	 */
	static FCataclysmFloorMapLayout LayoutFor(const FVector2D& ScreenPx);

	/**
	 * How far outside the square a mark held on its edge draws, at a scale of 1: the largest such mark's half (the
	 * Funereal Procession's coffin, 26) plus its chevron (12) plus the 2 pixel gap between them, which is `ACataclysmHUD::DrawFloorMap`'s
	 * `MarkSize * 0.5 + EdgeChevronPxAt1080 + 2`.
	 */
	static float EdgeMarkReachPx();

	/** The room kept between the furthest a map mark reaches and the skill bar's dark edge, at a scale of 1. A judgement. */
	static constexpr float ClearOfTheBarPx = 4.0f;

	/** How far the skill bar's dark edge is drawn outside its boxes: `ACataclysmHUD::BarBackingInsetPx`. */
	static constexpr float SkillBarEdgePx = 2.0f;

	/**
	 * Where a point in cell coordinates is drawn, in pixels. The player's position is at the centre; world +X is up and
	 * world +Y is right, as the camera shows them. Cell coordinates are fractional: a cell's centre is a whole number.
	 */
	static FVector2D ScreenOf(const FVector2D& CellPosition, const FVector2D& PlayerCell,
							  const FCataclysmFloorMapLayout& Layout);

	/** The rectangle a run covers on the screen, before clipping. */
	static FBox2D BoxOf(const FCataclysmFloorMapRun& Run, const FVector2D& PlayerCell,
						const FCataclysmFloorMapLayout& Layout);

	/**
	 * Clips a rectangle to the map's square.
	 *
	 * @return false, leaving nothing to draw, when the rectangle lies wholly outside it
	 */
	static bool ClipToArea(FBox2D& Box, const FCataclysmFloorMapLayout& Layout);

	/**
	 * Where a marker for a point is drawn: the point itself when it is inside the square, and otherwise the place on the
	 * square's edge in its direction from the player. A judgement, accepted 2026-11-21, so the stairs can be found when
	 * they lie off the map.
	 *
	 * @param bOutOnTheEdge set to whether it was pulled in to the edge
	 */
	static FVector2D MarkerAt(const FVector2D& CellPosition, const FVector2D& PlayerCell,
							  const FCataclysmFloorMapLayout& Layout, bool& bOutOnTheEdge);

	/**
	 * The three corners of the player's marker: a triangle pointing the way the player faces, at the centre.
	 *
	 * @param YawDegrees the player's facing in the world; 0 is world +X, which is up on the map
	 */
	static void FacingTriangle(const FVector2D& Centre, float YawDegrees, float SizePx, FVector2D OutCorners[3]);

	/** How large the player's marker is, in pixels on a screen 1080 high. */
	static constexpr float PlayerMarkerPxAt1080 = 12.0f;

	/**
	 * How large the stairs' marker is, in pixels on a screen 1080 high. 18 since the visual pass of 2026-12-16, a
	 * judgement within the owner's "make sure it looks good": at 10 the stairs were hard to find on a light floor, and
	 * at 15 they were still the smallest mark on the map, though they are the mark the owner asked for first.
	 */
	static constexpr float ExitMarkerPxAt1080 = 18.0f;

	// ------------------------------------------------------------------
	// When it is drawn, and in what colours
	// ------------------------------------------------------------------

	/**
	 * Whether the map is drawn this frame: the player has it shown, there is a floor, and no full screen -- the
	 * inventory, the character sheet, the passive tree, the empire's screens -- is open over the game. A judgement,
	 * accepted 2026-11-21: a map under a screen is a map nobody can read.
	 */
	static bool ShouldDraw(bool bShown, bool bHasFloor, bool bAFullScreenIsOpen);

	/** The opacity of the seen floor. 40%, inside the 30 to 50% players report setting in Path of Exile. */
	static constexpr float FloorOpacity = 0.4f;

	/** The opacity of a town's houses. A judgement. */
	static constexpr float HouseOpacity = 0.55f;

	/** The seen floor, the player and the stairs, as hex colours. Judgements. */
	static const TCHAR* FloorHex;
	static const TCHAR* HouseHex;
	static const TCHAR* PlayerHex;
	static const TCHAR* ExitHex;

	// ------------------------------------------------------------------
	// Valuable drops. Issue #3031
	// ------------------------------------------------------------------

	/** The least rarity a drop is marked at. The owner: "Mark all legendary and higher on the overlay map." */
	static constexpr ECataclysmRarity LowestMarkedRarity = ECataclysmRarity::Legendary;

	/**
	 * Whether one drop is marked: gear or gems of `LowestMarkedRarity` or above, in a cell the map has seen. THE LOOT
	 * FILTER IS NOT ASKED, the owner's ruling of 2026-12-03: "Not just anything your filter doesn't hide." A CRAFTING
	 * MATERIAL AND GOLD ARE NEVER MARKED, because neither has a rarity: a material has a tier from 1 to 5
	 * (`ACataclysmDroppedItem::MaterialTier`) and gold has an amount. AN UNSEEN CELL IS NEVER MARKED, A JUDGEMENT: the
	 * stairs follow the same rule, so the map shows nothing of what the player has not seen.
	 */
	static bool MarksDrop(bool bIsGear, bool bIsGem, ECataclysmRarity Rarity, bool bCellSeen);

	/**
	 * The drops `MarksDrop` marks on this floor, each with where it lies in cell coordinates and its rarity's colour
	 * from the gear rarity table (never a loot filter's restyle), COMMONEST FIRST so a rarer marker is drawn over a
	 * commoner one. Every drop in the world is asked, each frame, the way the name tags are: no list is kept.
	 */
	static TArray<FCataclysmFloorMapDrop> DropsToMark(UWorld* World, const ACataclysmDungeonFloor& Floor);

	/**
	 * The four corners of a drop's marker, a diamond: above, right of, below and left of `Centre`, each `SizePx / 2`
	 * from it. A DIAMOND, A JUDGEMENT, so it is not taken for the stairs' square.
	 */
	static void DiamondCorners(const FVector2D& Centre, float SizePx, FVector2D OutCorners[4]);

	/** How large a drop's marker is, in pixels on a screen 1080 high. A judgement: the stairs' size, since 2026-12-16. */
	static constexpr float DropMarkerPxAt1080 = 18.0f;

	// ------------------------------------------------------------------
	// The stairs and what holds them. The owner's request of 2026-12-16
	// ------------------------------------------------------------------

	/**
	 * How long a player is on a floor before the map shows its stairs whether or not their cell has been seen: five
	 * minutes, the owner's figure ("I think after 5 minutes on a floor we should show where the stairs are"). Counted
	 * by the floor's own clock, `ACataclysmDungeonGameMode::SecondsOnThisFloor`, which stops while the game is paused
	 * and is kept by a load.
	 */
	static constexpr float StairsRevealSeconds = 300.0f;

	/** Whether the stairs are drawn: they stand, and their cell has been seen, the floor's clock has reached the figure, or
	 *  the empire tree's Surveyor's Map shows them from the floor's first second. */
	static bool ShowsTheStairs(bool bStairsStand, bool bCellSeen, float SecondsOnTheFloor, bool bFromTheStart = false);

	/**
	 * The stairs as the map draws them, read from the game mode: from the stairs actor where it stands, which on an
	 * ordinary floor is the plan's exit and in a cleared Horde arena is the stairwell in its middle; not drawn while no
	 * stairs stand, as in a Horde arena before its last wave is cleared.
	 */
	static FCataclysmFloorMapStairs StairsToMark(const ACataclysmDungeonGameMode& Mode);

	/**
	 * At or below how many creatures still to be slain the direction arrow is drawn. A JUDGEMENT, the plan's: few
	 * enough that the last ones are hard to find, and not so many that the arrow points at one of a crowd.
	 */
	static constexpr int32 ArrowAtOrBelow = 5;

	/** Whether the direction arrow is drawn for this many creatures still to be slain: one to `ArrowAtOrBelow`. */
	static bool ShowsTheArrow(int32 StillNeeded);

	/**
	 * What the map marks of what still holds the stairs, read from the game mode each frame. AN X FOR EACH THING NAMED
	 * that must be slain or destroyed, only while its rule is among `StairsSealedBy`: Infernal Seals' bearers, the
	 * Divine Gate, the Heavenly Core, the Cataclysm Boss, a Rift's altars, a Rift's boss and a boss floor's placed Boss.
	 * EACH THING ONCE, though two rules name it: Infernal Seals choose the highest rungs first, so an Elite floor's boss
	 * is a bearer as well as the boss that seals the stairs. AND THE ARROW for the rules that wait on a count (`ACataclysmDungeonGameMode::KillsStillNeededForTheStairs`),
	 * pointing towards the counted creature nearest the player, when `ShowsTheArrow`. Seen or not: the owner asked for
	 * where they are or their direction.
	 */
	static FCataclysmFloorMapObjectives ObjectivesToMark(const ACataclysmDungeonGameMode& Mode, const FVector2D& PlayerCell);

	/**
	 * Where Funereal Procession's coffin is, from the moment the floor begins, seen or not, and while it lies there
	 * unbroken: false on a floor without one, once it is broken, and once its bearers have left. Issue #3025.
	 */
	static bool ProcessionToMark(const ACataclysmDungeonGameMode& Mode, FVector2D& OutCellPosition);

	/** The six corners of a coffin's outline, its head up: `SizePx` tall and half as wide. */
	static void CoffinCorners(const FVector2D& Centre, float SizePx, FVector2D OutCorners[6]);

	/** The mark's colour, Death's grey-green, and its size on a screen 1080 high. Judgements. */
	static const TCHAR* ProcessionHex;
	static constexpr float ProcessionMarkerPxAt1080 = 26.0f;

	/**
	 * THE EMPIRE TREE'S MARKED PREY, 2027-01-01: where this floor's marked enemy stands now, seen or not, while it lives;
	 * false on a floor without one. A gunsight, so that it is read as somebody to hunt: no other mark of the map has that
	 * shape or its pale blue. Eight line ends: four strokes towards the middle, which a small filled square marks.
	 */
	static bool MarkedPreyToMark(const ACataclysmDungeonGameMode& Mode, FVector2D& OutCellPosition);
	static void GunsightEnds(const FVector2D& Centre, float SizePx, FVector2D OutEnds[8]);
	static const TCHAR* MarkedPreyHex;
	static constexpr float MarkedPreyMarkerPxAt1080 = 30.0f;
	static constexpr float MarkedPreyMiddlePxAt1080 = 6.0f;

	/** THE EMPIRE TREE'S CLEAN SWEEP: where every enemy of the floor still standing is, once its share of them is dead; empty
	 *  until then. Small filled squares in a green no other mark has, since there can be a score of them. Marked Prey is
	 *  left out, which has its own. */
	static TArray<FVector2D> TheRestToMark(const ACataclysmDungeonGameMode& Mode);
	static const TCHAR* TheRestHex;
	static constexpr float TheRestMarkerPxAt1080 = 10.0f;

	/** Where Supply Lines' wagon is, seen or not, from the moment the floor begins and until it is destroyed. */
	static bool SupplyWagonToMark(const ACataclysmDungeonGameMode& Mode, FVector2D& OutCellPosition);

	/** The way the wagon has yet to roll, in cell coordinates, over floor nobody has seen too. Empty when it goes nowhere. */
	static TArray<FVector2D> SupplyWagonWayToMark(const ACataclysmDungeonGameMode& Mode);
	static constexpr float SupplyWagonWayPxAt1080 = 2.0f;

	/** Cuts a line to the part of it inside the map's square; false when none of it is. */
	static bool ClipLineToArea(FVector2D& From, FVector2D& To, const FCataclysmFloorMapLayout& Layout);

	/** A wagon's outline as pairs of ends: its box, `SizePx` long and half as high, and a square wheel under each end. */
	static void WagonEnds(const FVector2D& Centre, float SizePx, FVector2D OutEnds[24]);

	/** The mark's colour, War's old canvas, and its size on a screen 1080 high. Judgements. */
	static const TCHAR* SupplyWagonHex;
	static constexpr float SupplyWagonMarkerPxAt1080 = 28.0f;

	/**
	 * Where the direction arrow is drawn: always on the square's edge, in the direction of `CellPosition` from the
	 * player, even when it lies inside the square, because the map draws no creatures and the arrow gives a direction,
	 * not a place. The centre itself when the point is the player's own.
	 */
	static FVector2D EdgePointToward(const FVector2D& CellPosition, const FVector2D& PlayerCell,
									 const FCataclysmFloorMapLayout& Layout);

	/**
	 * The three corners of a chevron pointing away from `Centre` with its tip at `Tip`: the tip, then the two ends of
	 * its arms, `SizePx` back towards `Centre` and `SizePx * 0.6` to either side. Drawn as two lines, from one arm's
	 * end to the tip to the other's. Nothing when `Tip` is `Centre`: the corners are all the tip.
	 */
	static void ChevronCorners(const FVector2D& Tip, const FVector2D& Centre, float SizePx, FVector2D OutCorners[3]);

	/** The colour of an objective's X and of the direction arrow. A judgement: a red apart from every rarity's. */
	static const TCHAR* ObjectiveHex;

	/**
	 * How large an objective's X is across, in pixels on a screen 1080 high. 22 since the visual pass of 2026-12-16:
	 * an X is two lines and reads lighter than the stairs' filled square, so it is drawn larger.
	 */
	static constexpr float ObjectiveMarkerPxAt1080 = 22.0f;

	/** How large the direction arrow is, in pixels on a screen 1080 high. A judgement: larger than a mark. */
	static constexpr float ArrowPxAt1080 = 28.0f;

	/** How large a chevron beside a mark held at the edge is, in pixels on a screen 1080 high. A judgement. */
	static constexpr float EdgeChevronPxAt1080 = 12.0f;

	/**
	 * The size of the arrow's count ("4 left"), as a share of the HUD's text scale: the floor panel's body size,
	 * measured on the screenshots of 2026-12-16 (the panel's body text about 13 pixels tall at 1080; 0.6 gave about 11).
	 * NO LEGEND: the owner, 2026-12-16, "That's too much on an overlay map. remove the dark tint background and the
	 * legend."
	 */
	static constexpr float CountTextScale = 0.7f;

	// ------------------------------------------------------------------
	// So the map can be read on any floor: the visual pass of 2026-12-16
	// ------------------------------------------------------------------
	//
	// A JUDGEMENT WITHIN THE OWNER'S "make sure it looks good", asked for by the coordinating session after the first
	// screenshots: the marks were small and low-contrast on a light floor. The pass also gave the square a dark backdrop,
	// a white edge and the map a legend; the owner removed the backdrop and the legend on 2026-12-16 ("That's too much on
	// an overlay map.") and the edge on 2026-12-17 ("remove that square border for the overlay map"). A mark held at the
	// edge is told apart by its chevron. Every pixel figure here is at a screen 1080 high and is scaled with the screen's
	// height, as the map's shapes always were.

	/** The width of every line a mark is drawn with: the X, a sealed stairs' outline, a diamond, a chevron. */
	static constexpr float MarkLinePxAt1080 = 3.0f;

	/** The dark rim around every mark, added on each side of its lines and around a filled square. */
	static constexpr float MarkOutlinePxAt1080 = 1.5f;

	/** How dark that rim is: black at this opacity. */
	static constexpr float MarkOutlineOpacity = 0.85f;

	/** The arrow's count carries a black shadow this far down and right, under its outline. */
	static constexpr float TextShadowPxAt1080 = 2.0f;
	static constexpr float TextShadowOpacity = 0.8f;
};
