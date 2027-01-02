// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Empire/CataclysmDungeonKind.h"

/** What to build. Width and height of zero mean the generator's own defaults. */
struct CATACLYSM_API FCataclysmFloorRequest
{
	/** The dungeon's seed. Every floor of one dungeon shares it. */
	int32 DungeonSeed = 0;

	/** Which floor, counted from 1, the way `FCataclysmSavedFloor` counts. */
	int32 FloorNumber = 1;

	/** Which family carves it. */
	ECataclysmFloorLayout Layout = ECataclysmFloorLayout::Halls;

	/** Cells across, or 0 to let the floor's seed decide. */
	int32 Width = 0;

	/** Cells down, or 0 to let the floor's seed decide. */
	int32 Height = 0;
	/**
	 * Whether the floor gets a boss room around its stairs. Issue #3047. The game mode asks for one on a floor whose
	 * brief puts a boss at the exit, except an arena: a Horde dungeon has no stairs. Ignored by the arena layout.
	 */
	bool bBossRoom = false;

	/**
	 * Whether the entrance goes in a random room and the stairs on a random cell `ExitLeastShareOfLongestWalk` to
	 * `ExitMostShareOfLongestWalk` along the longest walk from it, issue #3036. False keeps the two ends of the
	 * floor's longest walk, which every floor had before and a floor divided into sections still needs: the section
	 * search is built on the stairs being at the far end. The game mode asks for it on every other floor. Ignored by
	 * the arena layout.
	 */
	bool bExitAlongTheWalk = false;

	/**
	 * Whether this is the dungeon's last floor. IT CHANGES NO CELL: a floor of lava islands keeps it, because the fallen
	 * statue lies beside the stairs only there. Every other layout ignores it.
	 */
	bool bLastFloor = false;

	/**
	 * What War's siege asks on this floor, or nothing. THE GROUND IS THE SAME with it: the field stands clear where squads
	 * gather, and on a weapons' floor its four gun pits are open on one side and hold what is to be destroyed.
	 * THE COMMANDER'S FLOOR is a field of his own (`FCataclysmCommandersField`).
	 */
	ECataclysmSiegePart Siege = ECataclysmSiegePart::None;
};

/**
 * Builds one floor from a seed.
 *
 * DETERMINISTIC, AND THAT IS THE POINT. Issue #40 requires it twice over: a
 * dungeon must look the same if the player leaves and returns, and a bug in a
 * generated floor must be reproducible from its seed alone. Everything random
 * here comes from one `FRandomStream` seeded by `SeedForFloor`, and nothing
 * reads the clock, the frame number or any global.
 *
 * ONE FLOOR AT A TIME, WITH NO STATE BETWEEN THEM. `SeedForFloor` mixes the
 * dungeon's seed with the floor number, so floor 7 can be built without floors 1
 * to 6 ever existing. That is what makes issue #40's third acceptance criterion
 * -- that a 150-floor dungeon is affordable -- a matter of never building a floor
 * the player is not standing on, rather than of making generation faster.
 *
 * WHAT IT DOES NOT DO. It produces no geometry, no actors and no map. It decides
 * which cells can be walked on, and where the player arrives and leaves. Placing
 * room art onto the result is the next piece of work and is not started.
 */
/**
 * A corridor the generator can carve between two walkable cells that are far apart to walk and close in space, and the
 * gate that closes it. Issues #1820 and #41.
 *
 * WHY IT EXISTS. Three dungeon modifier rows open a path during play: Warzone Control Points' "opening shortcuts", Soul
 * Chains' "open up new paths" and The Labrynth's paths "blocked or redirected". Measured 2026-10-02 over sixty plans
 * (docs/DECISIONS.md), the floors this generator makes are mostly tree-like: a gate on an EXISTING detour is possible
 * on 9 of 20 Halls plans, 2 of 20 Caverns and no Arena. So a path that can be opened is carved for the row and closed
 * at once, on the floors that carry the row, and opening its gate is the row's effect.
 */
struct CATACLYSM_API FCataclysmFloorShortcut
{
	/** The two walkable cells the corridor joins. */
	FIntPoint A = FIntPoint(-1, -1);
	FIntPoint B = FIntPoint(-1, -1);

	/** The cells the corridor turns from rock to floor. */
	TArray<FIntPoint> NewCells;

	/** Two of `NewCells`, side by side across the corridor. Closing both closes it. */
	TArray<FIntPoint> Gate;

	/** How many cells shorter the walk it was found for is when it is open. */
	int32 Saving = 0;

	bool IsValid() const { return Gate.Num() == 2 && NewCells.Num() >= 2; }
};

/**
 * A Halls floor divided into two or three sections, and the cells whose closing divides it. Issues #1820 and #41.
 *
 * WHAT IT IS FOR. Two dungeon modifier rows need a floor in parts: Lightforged Walls' "barriers seal sections until all
 * enemies in the area are slain" and Fragmented Reality's "certain sections of the dungeon". This is only the answer
 * to "where could the floor be divided"; nothing here closes a cell or builds a barrier.
 *
 * NO SECTIONS IS AN ANSWER. `Boundaries` and `Section` are then both empty and `SectionCount` is 0. See
 * `FCataclysmFloorGenerator::FindSections` for when that happens.
 */
struct CATACLYSM_API FCataclysmFloorSections
{
	/**
	 * The cells to close, one list for each boundary. Boundary 0 lies between sections 0 and 1, and boundary 1, when
	 * there is one, between sections 1 and 2.
	 */
	TArray<TArray<FIntPoint>> Boundaries;

	/**
	 * The same cells grouped by the line they came from: `BoundaryLines[B][L]` is line `L` of boundary `B`. Kept so
	 * a caller, and a test, can see which lines a boundary is made of without working it out again from the cells,
	 * which cannot always be done: two lines may share a cell, and two lines side by side read as lines the other way.
	 */
	TArray<TArray<TArray<FIntPoint>>> BoundaryLines;

	/**
	 * How many walks the search made from the near part of the floor toward the far part, and whether it stopped at
	 * `FCataclysmFloorGenerator::SectionMostWalks` before it had tried everything. Kept so a test can log them. A
	 * search that stopped at the limit may have missed a division a longer search would find.
	 */
	int32 Walks = 0;
	bool bReachedTheWalkLimit = false;

	/**
	 * The section of every cell of the plan, indexed the way `FCataclysmFloorPlan::Cells` is. Section 0 holds the
	 * entrance and the last section holds the exit. `INDEX_NONE` for a cell that is not walkable and for a boundary
	 * cell. Empty when there are no sections.
	 */
	TArray<int32> Section;

	/** How many sections there are: one more than the boundaries, or 0 when there is no boundary. */
	int32 SectionCount() const { return Boundaries.IsEmpty() ? 0 : Boundaries.Num() + 1; }

	/** The section a cell of `Plan` is in, or `INDEX_NONE` for rock, a boundary cell, off the grid or no sections. */
	int32 SectionOf(const FCataclysmFloorPlan& Plan, FIntPoint Cell) const
	{
		const int32 Index = Plan.IndexOf(Cell);
		return Section.IsValidIndex(Index) ? Section[Index] : INDEX_NONE;
	}
};

class CATACLYSM_API FCataclysmFloorGenerator
{
public:
	// ----------------------------------------------------------------------
	// Size
	// ----------------------------------------------------------------------

	/**
	 * How wide one cell is in centimetres.
	 *
	 * A JUDGEMENT, NOT A MEASUREMENT, AND IT HAS NOT BEEN PLAYED. Four metres is
	 * about three player capsules wide, so a passage two cells across reads as a
	 * corridor two people can walk down rather than a gap. It is the number the
	 * floor's size in metres is derived from, and
	 * `tools/tests/test_a_dungeon_floor_is_a_walk_not_a_room.py` holds the
	 * result against the player's designed walking speed so that changing it has
	 * to confront what it does to how long a floor takes.
	 */
	static constexpr float CellSizeCm = 400.0f;

	/**
	 * The smallest and largest a floor may be on one axis, in cells.
	 *
	 * 32 x 4 m is 128 metres and 48 x 4 m is 192 metres.
	 *
	 * `MostFloorSide` IS WHAT THE DUNGEON LEVEL HAS TO BE BIG ENOUGH FOR. A
	 * navigation mesh is only built inside a bounds volume,
	 * `L_Dungeon` holds one sized once, and a floor that outgrew it would lose its
	 * outer ring with nothing reporting it.
	 * `tools/tests/test_the_dungeon_map_covers_a_whole_floor.py` holds them
	 * together.
	 *
	 * THE RANGE IS NOT WIDER THAN THIS FOR A REASON. 48 cells is 192 metres, and
	 * the walk to the stairs on the largest floors already reaches the top of what
	 * a two to five minute floor can carry.
	 */
	static constexpr int32 LeastFloorSide = 32;
	static constexpr int32 MostFloorSide = 48;

	/**
	 * The smallest and largest area the room splitter will divide.
	 *
	 * This decides whether a floor is a handful of great halls or two dozen
	 * ordinary rooms, and it is the knob that was most obviously fixed before:
	 * every floor had between ten and sixteen rooms.
	 */
	static constexpr int32 LeastLeafSide = 7;
	static constexpr int32 MostLeafSide = 18;

	/**
	 * The narrowest and widest a connection between two rooms may be, in cells.
	 *
	 * TWO IS THE FLOOR AND IT IS NOT NEGOTIABLE. A passage one cell wide can only
	 * be left the way it was entered, which is what
	 * `FCataclysmFloorQuality::LongestNarrowRun` counts and what the project owner
	 * asked to avoid.
	 */
	static constexpr int32 LeastConnectionWidth = 2;
	static constexpr int32 MostConnectionWidth = 4;

	/**
	 * The fewest and most connections beyond the ones that make a floor whole.
	 *
	 * ONE AT LEAST, NEVER ZERO. With none the floor is a tree, and a tree has
	 * exactly one route between any two rooms, so every side room is a trip out
	 * and back. That is the fault Diablo 4 patched out of its dungeons.
	 */
	static constexpr int32 LeastExtraConnections = 1;
	static constexpr int32 MostExtraConnections = 8;

	/** The most a room may be smaller than the space it was given, in cells. */
	static constexpr int32 MostRoomShrink = 4;

	/**
	 * How open a cavern may start, before smoothing.
	 *
	 * WIDER THAN IT WAS, because it is now where a cavern's tightness comes from.
	 * The smoothing threshold was going to carry some of that and cannot; see it
	 * below.
	 */
	static constexpr float LeastCavernFloorChance = 0.44f;
	static constexpr float MostCavernFloorChance = 0.58f;

	/**
	 * How open a cavern that needs `MostCavernFillThreshold` solid neighbours starts: far less than the other kind.
	 *
	 * THE TWO KINDS DO NOT START ALIKE, SINCE 2026-12-22. With six, open ground grows each time the rule is applied, so a
	 * start of 0.44 to 0.58 opened the whole floor: of 1,000 floors 504 were that kind, every one at least 95% walkable and
	 * 218 of them one empty rectangle. From here, in a Python copy of this generator that gives the game's own floors, that
	 * kind comes out 28% to 90% walkable, half of them above 71%.
	 */
	static constexpr float LeastWideCavernFloorChance = 0.24f;
	static constexpr float MostWideCavernFloorChance = 0.28f;

	/**
	 * The most of a cavern's inside, all but the outer ring of rock, that may be walkable. An attempt above it is thrown
	 * away and rolled again, as one under `MinOpenFraction` is. Ruled by the coordinating session, 2026-12-22: "every
	 * Caverns floor is a cave". In the Python copy 131 of 1,000 floors needed a second attempt and none more than five.
	 */
	static constexpr float MostCavernOpenShare = 0.90f;

	/** How many times a cavern's smoothing rule may be applied. */
	static constexpr int32 LeastCavernPasses = 3;
	static constexpr int32 MostCavernPasses = 6;

	/**
	 * How many solid neighbours may turn a cell solid when a cavern is smoothed.
	 *
	 * Five fills more in and six less, so this is part of what decides whether a
	 * cavern is chambers joined by necks or one wide cave. SIX STARTS WITH LESS
	 * GROUND: see `LeastWideCavernFloorChance`.
	 *
	 * FOUR WAS TRIED AND IS OUT. It filled in so much that the largest surviving
	 * chamber was 8% of the grid on some seeds, and all eight attempts were used
	 * before one was shipped anyway, against a promise of at least 25%. It was
	 * found by the thousand-seed measurement and not by the assertions, which
	 * sweep 120 -- see the note on `SweepSeeds` in the test file.
	 */
	static constexpr int32 LeastCavernFillThreshold = 5;
	static constexpr int32 MostCavernFillThreshold = 6;

	/**
	 * How far an arena may reach across the floor, as a fraction of it.
	 *
	 * The two axes are rolled separately, so 0.6 on one and 1.0 on the other is a
	 * long arena rather than a small round one. Below 0.6 an arena stops filling
	 * enough of its floor to pass the open-space check and is simply re-rolled.
	 */
	static constexpr float LeastArenaScale = 0.60f;
	static constexpr float MostArenaScale = 1.00f;

	/**
	 * How long an arena floor's sides are, as a share of the sides an ordinary
	 * floor rolls. Issue #3020.
	 *
	 * THE OWNER, 2026-12-02, from a play test: "Horde dungeons are better, but
	 * now that the spawn rate is slower, we should shrink the arena by like...
	 * 25-50%." The coordinating session set 30% shorter per side, about half the
	 * area, as one constant to tune. Only a Horde dungeon's floor is carved as an
	 * arena (`FCataclysmDungeonFloorRules::LayoutFor`), so this is the Horde
	 * arena's size: 32 to 48 cells a side becomes 22 to 34.
	 *
	 * THE GRID SHRINKS, NOT THE ELLIPSE INSIDE IT. An arena at 0.42 to 0.70 of
	 * its grid would cover 14% to 38% of it, under `MinOpenFraction`, and the
	 * generator would throw the attempt away. `RollShape` applies it after every
	 * draw, so the random stream is drawn exactly as before and a Halls or
	 * Caverns floor is the same floor for the same seed.
	 *
	 * A floor request that names its size keeps that size.
	 */
	static constexpr float ArenaSideShare = 0.70f;

	/**
	 * How much more crowded a Horde wave is in the smaller arena: one over the
	 * share squared, about 2.04. Issue #3020.
	 *
	 * THE WAVE KEEPS ITS SIZE AND ONLY THE SPACE SHRINKS. A floor holds
	 * `FCataclysmFloorPopulator::EnemiesPerWalkableCell` for each walkable cell,
	 * so an arena of about half the area would otherwise send waves of half the
	 * creatures. The coordinating session ruled on 2026-12-02 that the owner
	 * asked for a smaller space because waves now trickle in, not for fewer
	 * enemies; the halving of packs on 2026-11-28 already set the count.
	 * `FCataclysmFloorPopulator::Populate` applies it to every population of
	 * an arena floor, which in play is a Horde wave walking in, and to nothing
	 * else.
	 *
	 * DEFINED HERE, BESIDE THE SHARE, so the two cannot be changed apart.
	 */
	static constexpr float ArenaWaveDensityMultiplier = 1.0f / (ArenaSideShare * ArenaSideShare);

	// ----------------------------------------------------------------------
	// Halls
	// ----------------------------------------------------------------------

	/** No room is narrower than this in either direction. */
	static constexpr int32 MinRoomSide = 5;

	// ----------------------------------------------------------------------
	// Caverns
	// ----------------------------------------------------------------------

	// ----------------------------------------------------------------------
	// Giving up
	// ----------------------------------------------------------------------

	/**
	 * The least of the grid a finished floor may be walkable.
	 *
	 * A cavern is random enough to occasionally collapse into a few small
	 * chambers, and the largest of those is not a floor worth playing.
	 */
	static constexpr float MinOpenFraction = 0.25f;

	/** How many times generation may re-roll before returning what it has. */
	static constexpr int32 MaxAttempts = 8;

	// ----------------------------------------------------------------------
	// Where the entrance and the stairs go, and the boss room. Issues #3036 and #3047.
	// ----------------------------------------------------------------------

	/**
	 * How far along the floor the stairs may be, as shares of the longest walk from the entrance. Issue #3036.
	 *
	 * THE OWNER, 2026-12-02: "Right now they seem mostly the same and I can basically tell where the exit is going
	 * to be when I load in", and "100+ floors of walking from one corner to the opposite one isn't fun." Until then
	 * the entrance and the stairs were the two ends of the floor's longest walk, found from the grid's top-left, so
	 * the stairs were in the same corner of the grid on most floors. The coordinating session ruled the entrance in
	 * a random room and the stairs on a random cell this far along: 50% to 80%. An arena keeps the far ends.
	 *
	 * 70% TO 100% SINCE 2026-12-03, THE OWNER'S CHOICE. The owner: "the change to the placement of the stairs was too
	 * extreme. Now they're appearing the next room over sometimes", and chose "Further only": "Move the band to
	 * 70%-90% of the walk. Nothing else changes. On a small floor this can still land close." Then: "for that
	 * stairwell distance fix, make the top end 100% of the walk". At 1.0 the far end of the longest walk is in the
	 * band: `GenCellsAlongTheWalk` keeps every cell at most `Most` away, and `FloorToInt(Longest * 1.0f)` is `Longest`.
	 */
	static constexpr float ExitLeastShareOfLongestWalk = 0.7f;
	static constexpr float ExitMostShareOfLongestWalk = 1.0f;

	/**
	 * The boss room's side, in cells, rolled per floor, and its doorway's width. Issue #3047.
	 *
	 * RULED BY THE COORDINATING SESSION, 2026-12-02, as its judgement: 10 to 12 cells, 40 to 48 metres, and a
	 * doorway 3 cells wide, the widest a corridor is, facing the side the player comes from. A square big enough to
	 * fight a boss in on a floor of 32 to 48 cells, and one way in, so the fight is in a room and not in a corridor.
	 * The genre check asked for before building settled nothing: `docs/DECISIONS.md`, 2026-12-02, #3036 and #3047.
	 */
	static constexpr int32 BossRoomLeastSide = 10;
	static constexpr int32 BossRoomMostSide = 12;
	static constexpr int32 BossRoomDoorwayCells = 3;

	/** How many places a floor tries for its boss room before the attempt is re-rolled. */
	static constexpr int32 BossRoomTries = 16;

	// ----------------------------------------------------------------------
	// The Cataclysm boss room. Issue #3037. Approved by the coordinating session, 2026-12-04.
	// ----------------------------------------------------------------------

	/**
	 * How far from the centre cell, in cells, a Cataclysm boss room's walkable cells reach: every cell whose centre
	 * is within 5 cells, 20 m, of the centre cell's. Issue #3037.
	 *
	 * SIZED TO THE PSYKER'S FIGHT (`docs/Proposal_Psyker_Boss_Fight.md`), the first Cataclysm boss built on it. Its
	 * soul anchors stand 12 m from it and its conduits 12 m, its Mirror Split bodies on a circle of 13 m (15 m with
	 * four bodies) and its Dive covers 14 m; that proposal assumed "the smallest boss room, 40 m across". The round
	 * wall stands 2 m beyond the furthest cell centre, at `ACataclysmDungeonFloor::RoundRoomWallRadiusCm`.
	 */
	static constexpr int32 CataclysmBossRoomRadiusCells = 5;

	/**
	 * The room's grid side, in cells: the walkable disc and one ring of solid cells around it, so the plan's edge is
	 * rock as every other layout's is. The centre cell is `(CataclysmBossRoomSide / 2, CataclysmBossRoomSide / 2)`.
	 */
	static constexpr int32 CataclysmBossRoomSide = 2 * CataclysmBossRoomRadiusCells + 3;

	/**
	 * How far the four pillars stand from the centre cell, in cells, on the two axes: 8 m. The coordinating
	 * session's judgement, 2026-12-04, recorded as this session's: a pillar one cell wide at 8 m has its inner face at
	 * 6 m, inside Psychic Collapse's 6.5 m cap, so the pillars are cover within the fight and not only at its edge.
	 * SINCE 2026-12-06 THE STONE IS NARROWER THAN ITS CELL: the owner had the pillars halved
	 * (`ACataclysmDungeonFloor::RoundRoomPillarRadiusCm`), so the cell is still solid to its 6 m edge while the stone's
	 * near face is its centre distance less its radius, further out.
	 */
	static constexpr int32 CataclysmBossRoomPillarCells = 2;

	/**
	 * The Cataclysm boss room. Draws nothing at random: the room is the same on every seed, and the seed is kept on
	 * the plan only so the plan says which floor it is. Public so a test can ask for it without a request.
	 */
	static FCataclysmFloorPlan CataclysmBossRoomPlan(int32 Seed);

	// ----------------------------------------------------------------------
	// The Death Cataclysm's graveyard. `docs/Proposal_Death_Cataclysm_Boss.md`, "What the room generator needs".
	// ----------------------------------------------------------------------

	/**
	 * How far from the centre cell, in cells, the graveyard's walkable cells reach along X (the yard's length, up the
	 * screen) and along Y (its width): every cell whose centre is at least 2 m inside the wall, the round room's rule.
	 * The wall's inner faces are 20 m and 15 m from the centre (`ACataclysmDungeonFloor::GraveyardInnerHalfLengthCm`
	 * and `GraveyardInnerHalfWidthCm`), so 4 cells (16 m) along X and 3 (12 m) along Y: 9 by 7, 63 cells.
	 * `CataclysmDungeonFloor.cpp` asserts that each reach is the last cell that rule allows.
	 */
	static constexpr int32 CataclysmGraveyardReachCellsX = 4;
	static constexpr int32 CataclysmGraveyardReachCellsY = 3;

	/**
	 * The graveyard's grid, in cells: the walkable cells and one ring of solid cells, 11 by 9, which covers the wall's
	 * outer faces. The centre cell is `(CataclysmGraveyardWidth / 2, CataclysmGraveyardHeight / 2)`, (5, 4).
	 */
	static constexpr int32 CataclysmGraveyardWidth = 2 * CataclysmGraveyardReachCellsX + 3;
	static constexpr int32 CataclysmGraveyardHeight = 2 * CataclysmGraveyardReachCellsY + 3;

	/**
	 * The Death Cataclysm's graveyard. Draws nothing at random: the yard is the same on every seed, and the seed is
	 * kept on the plan only so the plan says which floor it is. The stairs and the boss on the centre cell, the bier;
	 * the player on the centre row, `CataclysmGraveyardReachCellsX` cells towards minus X, 16 m from the bier and 4 m
	 * inside the gate. No cell inside the wall is Solid: the mausoleum stands between the last cells and the wall.
	 */
	static FCataclysmFloorPlan CataclysmGraveyardPlan(int32 Seed);

	// ----------------------------------------------------------------------
	// The War Cataclysm's colosseum. `docs/Proposal_War_Cataclysm_Boss.md`, "What the room generator needs".
	// ----------------------------------------------------------------------

	/**
	 * The ellipse the colosseum's walkable cell centres must be inside, in centimetres: 22 m along X (the arena's
	 * length, up the screen) and 16 m along Y. It is the wall's inner face less 2 m on each axis
	 * (`ACataclysmDungeonFloor::ColosseumInnerHalfLengthCm` and `ColosseumInnerHalfWidthCm`, asserted in
	 * `CataclysmDungeonFloor.cpp`), the built rooms' rule. That gives 67 cells, by row 1, 7, 9, 11, 11, 11, 9, 7, 1, as
	 * the proposal computed. Computed for this branch as well: the nearest of those centres to the true wall ellipse is
	 * exactly 2 m from it, at four cells from the centre on Y, and every cell centre outside this ellipse but inside the
	 * wall is 1.73 m from it or less, so the rule picks the same cells as "at least 2 m from the wall".
	 */
	static constexpr int32 CataclysmColosseumWalkHalfLengthCm = 2200;
	static constexpr int32 CataclysmColosseumWalkHalfWidthCm = 1600;

	/**
	 * How far from the centre cell, in cells, the colosseum's walkable cells reach along X and along Y: the last cell
	 * whose centre is inside that ellipse on each axis, 5 (20 m) and 4 (16 m). `CataclysmDungeonFloor.cpp` asserts both.
	 */
	static constexpr int32 CataclysmColosseumReachCellsX = 5;
	static constexpr int32 CataclysmColosseumReachCellsY = 4;

	/**
	 * The colosseum's grid, in cells: the walkable cells and one ring of solid cells, 13 by 11 (52 m by 44 m), which
	 * covers the wall's outer face, 52 m by 40 m. The centre cell is `(CataclysmColosseumWidth / 2,
	 * CataclysmColosseumHeight / 2)`, (6, 5).
	 */
	static constexpr int32 CataclysmColosseumWidth = 2 * CataclysmColosseumReachCellsX + 3;
	static constexpr int32 CataclysmColosseumHeight = 2 * CataclysmColosseumReachCellsY + 3;

	/** Whether the cell `Offset` cells from the colosseum's centre cell has its centre inside the walkable ellipse. */
	static bool IsInsideTheColosseumsWalkableEllipse(const FIntPoint& Offset);

	/**
	 * The War Cataclysm's colosseum. Draws nothing at random: the arena is the same on every seed, and the seed is kept
	 * on the plan only so the plan says which floor it is. THE STAIRS AND THE BOSS STAND ON THE CENTRE CELL, (6, 5),
	 * which is `Plan.Exit`, where the centre stone is drawn; the player on the centre row,
	 * `CataclysmColosseumReachCellsX` cells towards minus X, 20 m from the centre and 4 m inside the west great gate.
	 * No cell inside the wall is Solid.
	 */
	static FCataclysmFloorPlan CataclysmColosseumPlan(int32 Seed);

	// ----------------------------------------------------------------------
	// The Void Cataclysm's Nexus room. Step 6 of the Void plan, 2026-12-21.
	// ----------------------------------------------------------------------

	/**
	 * How far from the centre cell, in cells, the Nexus room's walkable cells reach: every cell whose centre is at least
	 * 2 m inside the wall, the built rooms' rule. The wall's inner face is 18 m from the middle
	 * (`ACataclysmDungeonFloor::NexusRoomWallRadiusCm`), so 4 cells, 16 m: 49 cells, by row 1, 5, 7, 7, 9, 7, 7, 5, 1.
	 * `CataclysmDungeonFloor.cpp` asserts that it is the last cell that rule allows.
	 */
	static constexpr int32 CataclysmNexusRoomRadiusCells = 4;

	/**
	 * The Nexus room's grid, in cells on a side: the walkable cells and one ring of solid cells, 11 (44 m), which covers
	 * the wall's outer face, 40 m across. The centre cell is `(CataclysmNexusRoomSide / 2, CataclysmNexusRoomSide / 2)`,
	 * (5, 5).
	 */
	static constexpr int32 CataclysmNexusRoomSide = 2 * CataclysmNexusRoomRadiusCells + 3;

	/**
	 * The Void Cataclysm's Nexus room. Draws nothing at random: the room is the same on every seed, and the seed is kept
	 * on the plan only so the plan says which floor it is. THE STAIRS AND THE BOSS STAND ON THE CENTRE CELL, which is
	 * `Plan.Exit`; the player on the centre row, `CataclysmNexusRoomRadiusCells` cells towards minus X, 16 m from the
	 * middle and midway between two seals. No cell inside the wall is Solid.
	 */
	static FCataclysmFloorPlan CataclysmNexusRoomPlan(int32 Seed);

	// ----------------------------------------------------------------------

	/**
	 * The seed for one floor of one dungeon.
	 *
	 * A 32-BIT INTEGER HASH RATHER THAN ADDITION. `DungeonSeed + FloorNumber`
	 * would make floor 2 of dungeon 100 the same floor as floor 1 of dungeon 101,
	 * so consecutive dungeons would share most of their floors. The mixing
	 * function is the widely used `lowbias32` finaliser; the only property needed
	 * is that neighbouring inputs give unrelated outputs.
	 *
	 * The result is always positive, so it can be handed to `FRandomStream`
	 * without a sign to reason about.
	 */
	static int32 SeedForFloor(int32 DungeonSeed, int32 FloorNumber);

	/**
	 * Rolls what one floor is like, from a stream already seeded for that floor.
	 *
	 * PUBLIC SO A TEST CAN SWEEP IT without building a floor for every roll, and
	 * so a test can show the knobs really do vary rather than that one floor
	 * happened to differ from another.
	 *
	 * The request's width and height win when set, because a test that asks for a
	 * particular size is asking about something else.
	 */
	static FCataclysmFloorShape RollShape(FRandomStream& Stream,
										 const FCataclysmFloorRequest& Request);

	/** Builds the floor the request asks for. */
	static FCataclysmFloorPlan Generate(const FCataclysmFloorRequest& Request);

	// ----------------------------------------------------------------------
	// Gated shortcuts. Issues #1820 and #41. Figures ruled 2026-10-04, each a judgement.
	// ----------------------------------------------------------------------

	/** The least a shortcut must shorten a walk, in cells, to count. Below it a gate is hard to notice. */
	static constexpr int32 ShortcutLeastSaving = 10;

	/** The most cells a shortcut's two ends may be apart, counted along rows and columns. */
	static constexpr int32 ShortcutMostLength = 12;

	/** How wide a shortcut's corridor is: the generator's least connection width. */
	static constexpr int32 ShortcutWidth = LeastConnectionWidth;

	/** How many cells `FindShortcuts` searches from, and how many of the best candidates it checks for real. */
	static constexpr int32 ShortcutSources = 40;
	static constexpr int32 ShortcutMostChecked = 100;

	/**
	 * The gated shortcut that most shortens the walk from `From` to `To`, or false when none saves
	 * `ShortcutLeastSaving`. Does not carve. `Avoid` is cells no new corridor may use.
	 *
	 * Estimated from two breadth-first searches, then the best checked by carving on a copy: the saving must be real,
	 * and a gate of two NEW cells must exist whose closing gives the first walk back with every walkable cell still
	 * reachable from the entrance.
	 */
	static bool FindShortcutBetween(const FCataclysmFloorPlan& Plan, FIntPoint From, FIntPoint To,
									const TSet<FIntPoint>& Avoid, FCataclysmFloorShortcut& Out);

	/**
	 * Up to `Most` gated shortcuts between ANY two places, sharing no cell with each other or with `Avoid`. Each saves
	 * at least `ShortcutLeastSaving` between its own two ends. Searched from `ShortcutSources` cells drawn on `Stream`,
	 * or, when `Near` is a cell, from every walkable cell within `NearCells` of it, so one end is near that cell.
	 */
	static TArray<FCataclysmFloorShortcut> FindShortcuts(const FCataclysmFloorPlan& Plan, FRandomStream& Stream,
														 int32 Most, const TSet<FIntPoint>& Avoid,
														 FIntPoint Near = FIntPoint(-1, -1), int32 NearCells = 0);

	/** Carve a shortcut's corridor, through the same carving every connection uses. Its gate's cells are then floor. */
	static void CarveShortcut(FCataclysmFloorPlan& Plan, const FCataclysmFloorShortcut& Shortcut);

	// ----------------------------------------------------------------------
	// Sections. Issues #1820 and #41. Every figure below is a judged number of 2026-10-08, by the coordinating
	// session under the owner's delegation. None has been played.
	// ----------------------------------------------------------------------

	/** The fewest and the most walkable cells in a line that may be closed. A judged number of 2026-10-08. */
	static constexpr int32 SectionLineLeastCells = 2;
	static constexpr int32 SectionLineMostCells = 6;

	/** The most lines closed together as one boundary. A judged number of 2026-10-08. */
	static constexpr int32 SectionBoundaryMostLines = 3;

	/** The most distinct cells one boundary may close. A judged number of 2026-10-08. */
	static constexpr int32 SectionBoundaryMostCells = 12;

	/** How many boundaries are kept for each of the two wanted shares. A judged number of 2026-10-08. */
	static constexpr int32 SectionBoundariesKept = 8;

	/**
	 * One in this many of the plan's walkable cells: a tenth. A judged number of 2026-10-08. A whole number and not
	 * 0.1, so the rounding is exact. IT IS USED FOR TWO THINGS, and the measurement of 2026-10-08 used one tenth for
	 * both. Every area holds at least that many cells, rounded up. And the search runs between the NEAR part of the
	 * floor, every cell with fewer than a tenth of the walkable cells nearer the entrance than it, and the FAR part,
	 * every cell with nine tenths or more nearer.
	 */
	static constexpr int32 SectionLeastAreaOneIn = 10;

	/**
	 * The most walks the search makes from the near part toward the far part before it stops with what it has. A
	 * judged number of 2026-10-08. Measured that day on 20 Halls floors: one floor reached it, and the slowest floor
	 * took 35.219 milliseconds in a Development build.
	 */
	static constexpr int32 SectionMostWalks = 3000;

	/**
	 * Where a Halls floor can be divided into three sections, or failing that two, by closing short lines of cells.
	 * Does not close anything. Draws nothing at random: the same plan always gives the same answer.
	 *
	 * IT READS THE PLAN AS IT IS GIVEN. A caller with gated shortcuts passes the plan after they are carved, with
	 * their gate cells walkable. A plan whose layout is not Halls, or that is not built, has no sections.
	 *
	 * A LINE is `SectionLineLeastCells` to `SectionLineMostCells` walkable cells in a straight row, along X or along Y,
	 * with a cell that is not walkable at each end, none of them the entrance or the exit. A line is left out when the
	 * same line lies on both its sides, which is the inside of a corridor; the line at the corridor's end stands for it.
	 *
	 * THE SEARCH IS FOR THE FEWEST LINES THAT PART THE NEAR PART OF THE FLOOR FROM THE FAR PART. Ruled 2026-10-08 on a
	 * measurement, replacing a search that offered the ten lines nearest a share. The near part is every cell with
	 * fewer than a tenth of the walkable cells nearer the entrance; the far part is every cell with nine tenths or
	 * more nearer, and the exit. A line with a cell in either part is never closed. With some lines closed, a walk
	 * is looked for from the near part to the far part. No walk: those lines are a SEPARATION. A walk: every
	 * separation must close one of the lines that walk crosses, so each is closed in turn and the walk looked for
	 * again, to `SectionBoundaryMostLines` lines and `SectionBoundaryMostCells` cells, each set of lines once, and
	 * `SectionMostWalks` walks in all. Only a separation that holds no smaller separation is kept, so no line is
	 * closed that parts nothing.
	 *
	 * A BOUNDARY is a separation whose closing leaves exactly two areas, each a tenth of the walkable cells or more,
	 * the entrance in one and the exit in the other.
	 *
	 * FROM THAT ONE COLLECTION the `SectionBoundariesKept` boundaries whose entrance side is nearest a third of the
	 * cells are taken, and the same number nearest two thirds. Each of the first is tried with each of the second:
	 * the pair is a division when closing both leaves exactly three areas, each a tenth or more, the entrance and
	 * the exit in different ones, and the three areas lie in a row: the third area between the two boundaries, and
	 * not a pocket to one side that both of them seal. The division whose smallest area is largest is taken; then
	 * the one closing fewer cells; then the one whose lowest cell is lower, comparing Y and then X. With no division
	 * the boundary of the collection whose smaller side is largest is the answer, in two sections. With none of
	 * those there are no sections.
	 *
	 * `MayClose` IS CELLS THAT MAY BE CLOSED DURING PLAY, a shortcut gate's. The search runs on the plan as given,
	 * with those cells open. A division, and a two-section answer, is then taken only if every rule also holds with
	 * those cells closed: the same number of areas, each a tenth or more, the entrance and the exit apart, every
	 * cell in the section it had, and each boundary alone leaving the same sections on the entrance's side. The two
	 * states are enough for every mix of open and shut gates: sections stay whole because they are whole with every
	 * gate shut, and stay apart because they are apart with every gate open. An empty list, which is the default,
	 * changes nothing and costs nothing.
	 */
	static FCataclysmFloorSections FindSections(const FCataclysmFloorPlan& Plan,
		const TArray<FIntPoint>& MayClose = TArray<FIntPoint>());
};
