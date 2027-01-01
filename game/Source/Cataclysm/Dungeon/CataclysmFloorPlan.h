// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmFieldPlan.h"
#include "Dungeon/CataclysmIslandPlan.h"
#include "Dungeon/CataclysmTownPlan.h"
#include "Dungeon/CataclysmVillagePlan.h"
#include "CataclysmFloorPlan.generated.h"

struct FCataclysmFieldStanding;

/**
 * Which layout family carved a floor.
 *
 * THERE IS MORE THAN ONE ON PURPOSE. The project owner asked on 2026-08-21 for
 * variety -- "maybe some dungeons are rectangle rooms and such and others are
 * more cavernous, theme to each cataclysm" -- and that is what shipped games in
 * this genre do. Diablo 1 carries four separate generators, one per theme:
 * recursive room budding for the Cathedral, recursive subdivision for the
 * Catacombs, edge-based growth followed by erosion for the Caves, and a mirrored
 * variant for Hell. The sources are recorded on issue #34.
 *
 * ALL THREE CARVE THE SAME GRID. The grid is bookkeeping, not appearance: it is
 * what makes "the same seed gives the same floor" and "the exit is reachable"
 * provable in a headless test. A cavern and a hall differ in which cells are
 * carved, not in what a cell is.
 *
 * REFLECTED, WHILE THE STRUCTS BELOW ARE NOT. `FCataclysmFloorPlan`'s comment
 * says to add reflection when something actually needs it, and
 * `ACataclysmDungeonGameMode` does: a layout that cannot be chosen in the
 * editor is a layout nobody can try. Unreal's header tool refuses a
 * `UPROPERTY` of an unreflected type outright. The enum is reflected and
 * nothing else in this file is.
 */
UENUM(BlueprintType)
enum class ECataclysmFloorLayout : uint8
{
	/** Large rectangular rooms joined by connections two cells wide. */
	Halls UMETA(DisplayName = "Halls"),

	/** Organic, rounded chambers with no straight walls. */
	Caverns UMETA(DisplayName = "Caverns"),

	/** One open space. What a Horde floor is, and what a boss floor wants. */
	Arena UMETA(DisplayName = "Arena"),

	/**
	 * The round room a Cataclysm boss is fought in: every arena of a Cataclysm dungeon, the Gatekeeper's included.
	 * Issue #3037, `docs/Proposal_Cataclysm_Boss_Room.md`.
	 *
	 * NOT CARVED FROM THE SEED. It is one room, the same on every seed: the cells whose centres are within
	 * `FCataclysmFloorGenerator::CataclysmBossRoomRadiusCells` of the centre cell, the stairs and the boss on the
	 * centre cell, the player arriving at the west edge on the centre row, and four solid pillar cells
	 * (`FCataclysmFloorPlan::PillarSpots`). The owner, 2026-12-04: "I just don't want it to be too big and wonky so
	 * it's better to make it kinda intentionally of there's room mechanics", and "If you can actually make the room
	 * circular that would be cool too."
	 *
	 * THE GRID IS FOR WHAT READS IT, NOT FOR THE WALL. `ACataclysmDungeonFloor` builds this layout as one round floor,
	 * one round wall (`ACataclysmDungeonFloor::RoundRoomWallRadiusCm`) and four round pillars, not as a block per cell. The cells say
	 * where creatures, the player, the stairs and the pillars go, and what the floor map draws.
	 */
	CataclysmBossRoom UMETA(DisplayName = "Cataclysm Boss Room"),

	/**
	 * The walled graveyard the Death Cataclysm's boss is fought in: Death's arena of a Cataclysm dungeon
	 * (`FCataclysmDungeonFloorRules::LayoutFor`). `docs/Proposal_Death_Cataclysm_Boss.md`, "What the room generator
	 * needs"; the owner, 2026-12-09: "the death room to be a graveyard or something like that".
	 *
	 * NOT CARVED FROM THE SEED, as the round room is not. A yard 40 m long along X and 30 m wide along Y inside a stone
	 * wall: the cells whose centres are at least 2 m inside the wall, 9 by 7, with the stairs and the boss on the centre
	 * cell and the player arriving 16 m towards minus X, the bottom of the screen. No cell inside the wall is Solid.
	 *
	 * THE GRID IS FOR WHAT READS IT, NOT FOR THE WALL. `ACataclysmDungeonFloor` builds the floor, the wall and the
	 * mausoleum at their exact sizes (`ACataclysmDungeonFloor::GraveyardInnerHalfLengthCm` and its neighbours), not
	 * as a block per cell: a cell is 4 m and the yard is 30 m wide.
	 */
	CataclysmGraveyard UMETA(DisplayName = "Cataclysm Graveyard"),

	/**
	 * The oval gladiator arena the War Cataclysm's boss is fought in: War's arena of a Cataclysm dungeon
	 * (`FCataclysmDungeonFloorRules::LayoutFor`). `docs/Proposal_War_Cataclysm_Boss.md`, "The room: the arena"; the
	 * owner, 2026-12-09: "I thought the war room would be like a colleseum or gladiator arena".
	 *
	 * NOT CARVED FROM THE SEED, as the round room and the graveyard are not. Sand inside an oval wall whose inner face
	 * is 24 m from the centre along X and 18 m along Y: the 67 cells whose centres are inside the ellipse 2 m smaller on
	 * each axis, in a grid of 13 by 11, with the stairs and the boss on the centre cell and the player arriving 20 m
	 * towards minus X, the bottom of the screen. No cell inside the wall is Solid.
	 *
	 * THE GRID IS FOR WHAT READS IT, NOT FOR THE WALL. `ACataclysmDungeonFloor` builds the oval floor, the oval wall
	 * and the centre stone as meshes (`ACataclysmDungeonFloor::ColosseumInnerHalfLengthCm` and its neighbours).
	 */
	CataclysmColosseum UMETA(DisplayName = "Cataclysm Colosseum"),

	/**
	 * The round black room the Void Cataclysm's boss, the Void Nexus, is fought in: the Void's arena of a Cataclysm
	 * dungeon (`FCataclysmDungeonFloorRules::LayoutFor`). Step 6 of the Void plan the owner approved on 2026-12-21: the
	 * room is round and black, made in code, with five seals at its edge.
	 *
	 * NOT CARVED FROM THE SEED, as the three rooms above are not. A floor inside a round wall whose inner face is 18 m
	 * from the middle: the 49 cells whose centres are within 16 m of the centre cell, in a grid of 11 by 11, with the
	 * stairs and the boss on the centre cell and the player arriving 16 m towards minus X, the bottom of the screen. No
	 * cell inside the wall is Solid, and nothing stands on the floor: the seals are drawn on it.
	 *
	 * THE GRID IS FOR WHAT READS IT, NOT FOR THE WALL. `ACataclysmDungeonFloor` builds the round floor, the round wall
	 * and the lines drawn on the floor as meshes (`ACataclysmDungeonFloor::NexusRoomWallRadiusCm` and its neighbours),
	 * and raises the five seals (`ACataclysmNexusSeal`).
	 */
	CataclysmNexusRoom UMETA(DisplayName = "Cataclysm Nexus Room"),

	/**
	 * A piece of a town that floats in the Void's depth (`FCataclysmTownMaker`). The owner, 2026-12-23, on the pictures of
	 * it: "yes the void one looks incredible".
	 *
	 * CARVED FROM THE SEED, as halls and caverns are, and kept to the same guarantees. WHAT IS PAST ITS GROUND IS NOT
	 * ROCK: a `Solid` cell is a house, a wall or the depth, and `FCataclysmFloorPlan::Town` says which. Bodies stop at the
	 * depth's edge and shots pass over it.
	 *
	 * TWO IN THREE OF THE VOID'S ORDINARY DUNGEONS ARE ONE on every floor, since 2027-01-01 (`FCataclysmDungeon::PlaceItIsMadeAs`).
	 * `Cataclysm.DungeonLayout` and `Cataclysm.VoidTown` open one too.
	 */
	VoidTown UMETA(DisplayName = "Void Town"),

	/**
	 * War's battlefield (`FCataclysmFieldMaker`): mud with trenches right across it, three ways over each, gun pits and a
	 * camp, before a city. The owner, 2026-12-23, on the pictures of it: "Yes, build it".
	 *
	 * CARVED FROM THE SEED, and as in a town what is past its ground is not rock: `FCataclysmFloorPlan::Field` says what
	 * each `Solid` cell is. Bodies stop at a trench and at the brow above the plain; shots and leaps pass over them.
	 *
	 * TWO IN THREE OF WAR'S ORDINARY DUNGEONS ARE ONE on every floor, since 2027-01-01 (`FCataclysmDungeon::PlaceItIsMadeAs`).
	 * `Cataclysm.DungeonLayout` and `Cataclysm.WarField` open one too.
	 */
	WarField UMETA(DisplayName = "War Field"),

	/**
	 * Demonic's lava islands (`FCataclysmIslandMaker`): seven to nine islands of rock in a sea of lava, joined by roads. The owner,
	 * 2026-12-25, on the pictures of it: "Yes, build it".
	 *
	 * CARVED FROM THE SEED, and as in a town what is past its ground is not rock: `FCataclysmFloorPlan::Islands` says what
	 * each `Solid` cell is. Bodies stop at the lava's edge; shots and leaps pass over it.
	 *
	 * TWO IN THREE OF DEMONIC'S ORDINARY DUNGEONS ARE CARVED AS ONE (`FCataclysmDungeon::PlaceItIsMadeAs`). `Cataclysm.DungeonLayout`
	 * and `Cataclysm.LavaIslands` open one too.
	 */
	LavaIslands UMETA(DisplayName = "Lava Islands"),

	/**
	 * Death's silent village at night (`FCataclysmVillageMaker`): houses in groups, a churchyard with its chapel, a road, open
	 * places for a fight. The owner asked for it on 2026-12-24 from four pictures.
	 *
	 * NOT CARVED FROM THE SEED BUT CHOSEN BY IT: each floor is one of the floors baked by `tools/bake_village_floor.py`, turned
	 * by a quarter, a half or three quarters, and never the same one twice in a row. As in a town what is past its ground is
	 * not rock: `FCataclysmFloorPlan::Village` says what each `Solid` cell is. Bodies stop where the walked ground ends; shots
	 * pass over the land outside and stop at a house.
	 *
	 * TWO IN THREE OF DEATH'S ORDINARY DUNGEONS ARE MADE AS ONE (`FCataclysmDungeon::PlaceItIsMadeAs`). `Cataclysm.DungeonLayout`
	 * and `Cataclysm.SilentVillage` open one too. WITHOUT A BAKED FLOOR the generator carves halls and the log says so.
	 */
	DeathVillage UMETA(DisplayName = "Death Village"),

	/** Not a layout. The number of them, for a test that must cover every one. */
	Count UMETA(Hidden)
};

/** What one cell of a floor is. */
enum class ECataclysmFloorCell : uint8
{
	Solid = 0,
	Floor = 1,
};

/**
 * What one floor is LIKE, as opposed to how it is arranged.
 *
 * WHY THIS EXISTS. Every number here used to be a compile-time constant, so
 * every floor of every dungeon was 40 by 40 cells, held ten to sixteen
 * rectangular rooms, and joined them with corridors exactly two cells wide.
 * The arrangement varied and nothing else did. Over a dungeon of fifty floors
 * that reads as the same floor fifty times, which is what the project owner
 * said on 2026-08-21: "Nobody wants to play a 50 floor dungeon where every
 * floor is the same layout."
 *
 * ROLLED PER FLOOR FROM ITS SEED, so it costs nothing and stays deterministic.
 * The same seed still gives the same floor, which issue #40 requires twice over
 * -- a dungeon must look the same when the player leaves and returns, and a bug
 * in a floor has to be reproducible from its seed.
 *
 * THESE ARE THE KNOBS THE GENRE SAYS MATTER. Cogmind's author, writing about
 * keeping procedurally generated maps from repeating, puts the question as
 * "Many small rooms or fewer large rooms? Lots of long corridors, or no
 * corridors at all?", and notes these change how a map PLAYS rather than only
 * how it looks. Diablo 1 reached the same place from the other direction: its
 * four dungeon themes differ in exactly these terms -- the Cathedral is large
 * rooms joined by doors, the Catacombs are cramped with tight passages, Hell is
 * very large rooms joined by short wide halls. Sources are on issue #34.
 *
 * WHAT IS NOT HERE, and is the next thing worth adding: hand-built set pieces.
 * The same writing is clear that a memorable floor comes from a deliberate room
 * somebody placed, not from a knob. That needs art direction.
 */
struct CATACLYSM_API FCataclysmFloorShape
{
	/** Cells across. */
	int32 Width = 40;

	/** Cells down. Rolled separately, so a floor can be long rather than square. */
	int32 Height = 40;

	/** The smallest area the room splitter will divide. Decides room size. */
	int32 MinLeafSide = 8;

	/** How many cells across a connection between two rooms is. */
	int32 ConnectionWidth = 2;

	/** Connections beyond the ones that make the floor one piece. Loops. */
	int32 ExtraConnections = 3;

	/** How much a room may be smaller than the space it was given. */
	int32 MostRoomShrink = 2;

	/** How much of the grid a cavern starts as floor, before smoothing. */
	float CavernInitialFloorChance = 0.48f;

	/** How many times a cavern's smoothing rule is applied. */
	int32 CavernSmoothingPasses = 5;

	/**
	 * How many of a cell's eight neighbours must be solid for it to become
	 * solid, when a cavern is smoothed.
	 *
	 * A LOWER NUMBER FILLS MORE IN, so four gives tight chambers joined by necks
	 * and six gives wide open caves, which start with less ground. It was fixed
	 * at five, which is why every cavern came out about equally open.
	 */
	int32 CavernSolidNeighboursToFill = 5;

	/**
	 * How far an arena reaches across and along, as a fraction of the floor.
	 *
	 * ROLLED SEPARATELY SO AN ARENA CAN BE LONG. Both were between 0.88 and 1.00,
	 * so every arena was a near-circle and the walk across one was the floor's
	 * width whatever the seed. An arena is one open space by definition, so its
	 * shape is the only thing it has to vary.
	 */
	float ArenaScaleX = 1.0f;
	float ArenaScaleY = 1.0f;
};

/**
 * One floor, as a grid of cells, with an entrance and an exit.
 *
 * WHAT IT IS NOT: geometry. There is no mesh, no actor and no map here. This is
 * the walkability pass and nothing else, and it is deliberately the first thing
 * built.
 *
 * WHY WALKABILITY FIRST. Diablo 1 generates a "predungeon" -- a floor-versus-
 * solid map with no tileset in it at all -- and only afterwards converts that
 * map into tileset pieces. The reason to copy that order here is narrower than
 * the reason Blizzard had: **the automation tests run with `-nullrhi`**, which
 * is what issue #559 records about Niagara. A grid of cells can be asserted on
 * in a headless test. A room full of static meshes cannot. Every property worth
 * having -- the exit is reachable, the same seed gives the same floor, the floor
 * is not a maze of one-cell passages -- is a property of this grid, and pinning
 * them now costs a test each and retrofitting them later costs a rewrite.
 *
 * NOT A `USTRUCT`, AND NOT REFLECTED. Nothing in Blueprint reads a floor plan
 * and nothing serialises one; the plan is regenerated from its seed instead,
 * which is the whole point of generating from a seed. `CataclysmEmpire`'s build
 * file states the same preference for its own layer -- "plain arithmetic on
 * plain structs". Make it a `USTRUCT` when something actually needs reflection.
 */
struct CATACLYSM_API FCataclysmFloorPlan
{
	/** Cells across. */
	int32 Width = 0;

	/** Cells down. */
	int32 Height = 0;

	/** `Width * Height` cells, row major: index = Y * Width + X. */
	TArray<ECataclysmFloorCell> Cells;

	/** Where the player arrives. `(-1, -1)` when the floor is empty. */
	FIntPoint Entrance = FIntPoint(-1, -1);

	/** The stairs down. `(-1, -1)` when the floor is empty. */
	FIntPoint Exit = FIntPoint(-1, -1);

	/**
	 * The floor's boss room, or an empty rectangle when it has none. `Min` is its first cell and `Max` one past its
	 * last, as `FIntRect` reads. Issue #3047.
	 *
	 * THE OWNER, 2026-12-02: "for Elite dungeons and normal dungeons anytime there's a boss, it should have it's own
	 * \"Boss Room\" with the stairs." A floor asked for one (`FCataclysmFloorRequest::bBossRoom`) gets a walled
	 * rectangle with one doorway, holding `Exit` and `BossSpot`. The wall is the ring of cells just outside the
	 * rectangle; the doorway is the run of ring cells left open.
	 */
	FIntRect BossRoom = FIntRect(0, 0, 0, 0);

	/**
	 * Where the floor's boss stands: on the stairs, against the room's far wall, as a floor's boss stood before the room.
	 * Kept as its own field so the rule can move without the callers changing. `(-1, -1)` with no room.
	 */
	FIntPoint BossSpot = FIntPoint(-1, -1);

	/**
	 * The pillar cells of a Cataclysm boss room, each solid in `Cells`. Empty on every other layout. Issue #3037.
	 *
	 * LISTED FOR SLICE P4 of `docs/Proposal_Psyker_Boss_Fight.md`, the pillars Hurled Ruin's blocks stop on. This
	 * slice builds them as round pillars 4 m across that do not break: nothing opens them (2 m across since the owner's
	 * seventh play of the Psyker's fight, 2026-12-06, `ACataclysmDungeonFloor::RoundRoomPillarRadiusCm`). Making a pillar break
	 * after three blocks is P4's work, on these cells.
	 */
	TArray<FIntPoint> PillarSpots;

	/** What stands on each cell of a town (`ECataclysmFloorLayout::VoidTown`). Empty on every other layout. */
	FCataclysmTownPlan Town;

	/**
	 * WALKED GROUND THAT SOMETHING OF A TOWN OR A WAR FIELD STANDS ON, though the plan has it as ground. `TakenCells`: a group stands in them; wagon and
	 * procession go round them, and a creature that walks by itself is led round by the navigation. `BarredCells`: those and every other in whose middle the widest creature
	 * would stand in something solid: the floor's population, `ConvergenceArrivalCells`, `FarthestWalkableCellFrom` and `NecroticBloomWaveCells` put nobody there, and nothing
	 * that asks `CellsTheFloorHolds` comes up there. `ColumnFeetCm`: where the chapel's columns on walked ground stand, from the floor's middle; a field has none.
	 * `FCataclysmFloorGenerator` fills them from `FCataclysmTownStanding` and `FCataclysmFieldStanding`. Empty on every other layout.
	 */
	TArray<FIntPoint> TakenCells;
	TArray<FIntPoint> BarredCells;
	TArray<FVector2D> ColumnFeetCm;

	/** Whether something stands in this cell of walked ground: in Death's village a grave or a cart, in the Void's town and on War's field what `BarredCells` says. */
	bool IsBarredAt(int32 Index) const
	{
		return Village.IsBarredAt(Index) || (!BarredCells.IsEmpty() && BarredCells.Contains(CellAt(Index)));
	}

	/** What stands on each cell of a War field (`ECataclysmFloorLayout::WarField`). Empty on every other layout. */
	FCataclysmFieldPlan Field;

	/** What stands on that field and where, worked out once by `FCataclysmFloorGenerator`. Ask `FCataclysmFieldStanding::For`. Null on every other layout. */
	TSharedPtr<const FCataclysmFieldStanding> FieldStands;

	/** What stands on each cell of the lava islands (`ECataclysmFloorLayout::LavaIslands`). Empty on every other layout. */
	FCataclysmIslandPlan Islands;

	/** What stands on each cell of Death's village (`ECataclysmFloorLayout::DeathVillage`). Empty on every other layout. */
	FCataclysmVillagePlan Village;

	/**
	 * Whether the ground ends at an edge with nothing beyond it rather than at rock: a town over the Void's depth, a War
	 * field with its trenches, islands in lava, or Death's village in its fields. Bodies stop at such an edge, and shots and
	 * leaps pass over it.
	 */
	bool HasOpenEdge() const
	{
		return Layout == ECataclysmFloorLayout::VoidTown || Layout == ECataclysmFloorLayout::WarField
			|| Layout == ECataclysmFloorLayout::LavaIslands || Layout == ECataclysmFloorLayout::DeathVillage;
	}

	/** Whether something solid stands on a cell of a floor with an open edge: neither ground nor a drop. */
	bool HasASolidOn(FIntPoint Cell) const;

	/** Whether the floor has a boss room. */
	bool HasBossRoom() const
	{
		return BossRoom.Area() > 0;
	}

	/**
	 * Whether a cell of the lava islands is ground of an island that is not the boss's. `BossRoom` is the box round the last
	 * island, which is bent, so a corner of a neighbour across the lava can lie in it: a boss noticed a player who stood there.
	 */
	bool IsOnAnotherIslandThanTheBoss(FIntPoint Cell) const
	{
		const int32 Index = Layout == ECataclysmFloorLayout::LavaIslands ? IndexOf(Cell) : INDEX_NONE;
		const int32 Island = Islands.IslandOf.IsValidIndex(Index) ? Islands.IslandOf[Index] : INDEX_NONE;
		return Island != INDEX_NONE && Island != Islands.Islands.Num() - 1;
	}

	/** Whether a cell is inside the boss room. False on a floor with none. */
	bool IsInBossRoom(FIntPoint Cell) const
	{
		return HasBossRoom() && !IsOnAnotherIslandThanTheBoss(Cell) && Cell.X >= BossRoom.Min.X && Cell.Y >= BossRoom.Min.Y && Cell.X < BossRoom.Max.X
			&& Cell.Y < BossRoom.Max.Y;
	}

	/**
	 * Whether a cell is inside the boss room or on the ring of cells around it, its wall and its doorway. Nothing
	 * carved after the floor is generated may open a second way in, and no section line may close the doorway, so
	 * both ask this. False on a floor with none.
	 */
	bool IsInBossRoomOrItsWall(FIntPoint Cell) const
	{
		return HasBossRoom() && !IsOnAnotherIslandThanTheBoss(Cell) && Cell.X >= BossRoom.Min.X - 1 && Cell.Y >= BossRoom.Min.Y - 1
			&& Cell.X <= BossRoom.Max.X && Cell.Y <= BossRoom.Max.Y;
	}

	/** Which family carved it. */
	ECataclysmFloorLayout Layout = ECataclysmFloorLayout::Halls;

	/** The seed this floor was carved from. Derived, not the dungeon's own. */
	int32 Seed = 0;

	/**
	 * What this floor was rolled to be like: its size, its room size, how wide
	 * its corridors are, how loopy it is.
	 *
	 * KEPT SO IT CAN BE ASKED ABOUT. A test that wants to show floors differ in
	 * character rather than only in arrangement has to be able to read the
	 * character.
	 */
	FCataclysmFloorShape Shape;

	/**
	 * How many times generation had to re-roll before this floor was accepted.
	 *
	 * One means the first try was good. A cavern occasionally falls out of the
	 * random fill as a handful of small chambers, and the generator re-rolls
	 * rather than shipping one. Recorded rather than hidden, so a test can show
	 * that re-rolling is rare instead of assuming it.
	 */
	int32 Attempts = 0;

	/** Empties the grid to solid rock at the given size. */
	void Reset(int32 InWidth, int32 InHeight);

	/** Whether a cell coordinate is on the grid at all. */
	bool Contains(FIntPoint Cell) const
	{
		return Cell.X >= 0 && Cell.Y >= 0 && Cell.X < Width && Cell.Y < Height;
	}

	/** The index of a cell, or `INDEX_NONE` when it is off the grid. */
	int32 IndexOf(FIntPoint Cell) const
	{
		return Contains(Cell) ? Cell.Y * Width + Cell.X : INDEX_NONE;
	}

	/** Whether a cell can be walked on. Off the grid answers false. */
	bool IsFloor(FIntPoint Cell) const
	{
		const int32 Index = IndexOf(Cell);
		return Index != INDEX_NONE && Cells[Index] == ECataclysmFloorCell::Floor;
	}

	/** Makes a cell walkable. Off the grid does nothing. */
	void Carve(FIntPoint Cell)
	{
		const int32 Index = IndexOf(Cell);
		if (Index != INDEX_NONE)
		{
			Cells[Index] = ECataclysmFloorCell::Floor;
		}
	}

	/** Makes a cell solid. Off the grid does nothing. */
	void Fill(FIntPoint Cell)
	{
		const int32 Index = IndexOf(Cell);
		if (Index != INDEX_NONE)
		{
			Cells[Index] = ECataclysmFloorCell::Solid;
		}
	}

	/** How many cells can be walked on. */
	int32 FloorCount() const;

	/**
	 * How many of a cell's four orthogonal neighbours are walkable.
	 *
	 * ORTHOGONAL AND NOT DIAGONAL, because a diagonal gap is not a doorway: a
	 * character with a capsule cannot squeeze through one corner-to-corner.
	 */
	int32 OrthogonalNeighbours(FIntPoint Cell) const;

	/** The cell at an index, for walking a distance field back to coordinates. */
	FIntPoint CellAt(int32 Index) const
	{
		return (Width > 0 && Cells.IsValidIndex(Index))
			? FIntPoint(Index % Width, Index / Width)
			: FIntPoint(-1, -1);
	}

	/** Whether the plan holds a floor at all: a grid, an entrance and an exit. */
	bool IsBuilt() const
	{
		return Width > 0 && Height > 0 && Cells.Num() == Width * Height
			&& IsFloor(Entrance) && IsFloor(Exit);
	}
};

/**
 * How far every cell is from `Start`, in cells, walking orthogonally.
 *
 * `INDEX_NONE` for a solid cell and for a walkable cell that cannot be reached.
 * The array is `Width * Height` long, indexed the same way `Cells` is.
 *
 * ONE IMPLEMENTATION WITH TWO CALLERS, deliberately. The generator uses it to
 * place the entrance and the exit as far apart as the floor allows, and the
 * measurement below uses it to decide whether the exit is reachable and how long
 * the walk is. Two breadth-first searches would be two chances to disagree.
 */
CATACLYSM_API TArray<int32> CataclysmFloorDistancesFrom(const FCataclysmFloorPlan& Plan,
														FIntPoint Start);

/**
 * Whether these cells may be closed by an obstacle raised during play. Issues #1820 and #41.
 *
 * NO when any of them is not walkable, is the entrance or the exit, is `From` -- where the player stands -- or is one
 * of `Held`, the cells the floor still has a use for (`ACataclysmDungeonGameMode::CellsTheFloorHolds`).
 *
 * AND NO WHEN CLOSING THEM WOULD STRAND ANY WALKABLE CELL: after closing, every walkable cell left must be reachable
 * from `From`. That one rule serves every floor. On an ordinary floor it includes the exit; on a Horde arena, which has
 * no stairs, it includes the rim the waves arrive on; and because it is asked again for every obstacle, obstacles
 * that last the floor can never add up to a cut floor. The same breadth-first search as `CataclysmFloorDistancesFrom`,
 * on a copy of the plan.
 *
 * `TreatedAsOpen` IS CELLS MADE WALKABLE ON THAT COPY BEFORE THE STRANDING QUESTION IS ASKED, and for that question
 * only. It is for a barrier that is closed now and will open: with its cells Solid in the plan, everything beyond it
 * is already out of reach of `From`, so without this every obstacle anywhere would be refused. The first paragraph's
 * refusals still read the plan as it is, so a cell that is Solid in the plan is refused even when it is listed here.
 * A caller that passes nothing gets exactly what it got before the argument existed.
 */
CATACLYSM_API bool CataclysmFloorCanBlock(const FCataclysmFloorPlan& Plan, const TArray<FIntPoint>& Cells,
										  FIntPoint From, const TSet<FIntPoint>& Held,
										  const TArray<FIntPoint>& TreatedAsOpen = TArray<FIntPoint>());

/**
 * How many connected areas of walkable cells the plan holds, walking orthogonally. A built floor with nothing closed
 * has one. Issues #1820 and #41.
 */
CATACLYSM_API int32 CataclysmFloorAreaCount(const FCataclysmFloorPlan& Plan);

/**
 * Whether closing these cells leaves the plan with more connected areas of walkable cells than it has now. The plan is
 * read as it is, so a barrier that is Solid in it is shut for this question.
 */
CATACLYSM_API bool CataclysmFloorClosingSplitsAnArea(const FCataclysmFloorPlan& Plan, const TArray<FIntPoint>& Cells);

/**
 * `CataclysmFloorCanBlock` for a floor on which section barriers may be closed. Issues #1820 and #41. Ruled 2026-10-08.
 *
 * `ClosedBarriers` IS THE CELLS OF EVERY SECTION BARRIER STILL CLOSED, which are Solid in `Plan`. WITH NONE this is
 * `CataclysmFloorCanBlock(Plan, Cells, From, Held)` and nothing else. WITH ANY, the cells are refused when either:
 * (a) closing them would strand a cell with those barriers treated as open, which is `CataclysmFloorCanBlock` given
 *     them as `TreatedAsOpen`; or
 * (b) with those barriers shut, closing them would split a connected area of the floor in two
 *     (`CataclysmFloorClosingSplitsAnArea`).
 * (b) IS WHY A FLOOR WITH SEALED SECTIONS MAY REFUSE AN OBSTACLE THE SAME FLOOR WITHOUT SECTIONS WOULD ALLOW. A
 * boundary may be several lines. An obstacle can cut a sealed section into the part the player stands in and a pocket
 * that is reached only round through the next section: question (a) allows that, because with the barrier open the
 * pocket is reached, and yet the pocket's creatures could not be reached to open the barrier.
 */
CATACLYSM_API bool CataclysmFloorCanBlockBesideBarriers(const FCataclysmFloorPlan& Plan, const TArray<FIntPoint>& Cells,
														FIntPoint From, const TSet<FIntPoint>& Held,
														const TArray<FIntPoint>& ClosedBarriers);

/**
 * How far every cell is from the floor's rim, in cells, walking orthogonally.
 *
 * THE RIM IS EVERY WALKABLE CELL THAT TOUCHES SOMETHING THAT IS NOT FLOOR --
 * solid rock, or the edge of the grid. Those cells are at distance 0 and every
 * other walkable cell counts its steps to the nearest of them. `INDEX_NONE` for
 * a solid cell, and for a walkable cell no rim cell can be walked to, which a
 * built floor does not have.
 *
 * WHY IT EXISTS: "AROUND THE OUTSIDE" HAD NO MEANING BEFORE IT. The project
 * owner's rule for a Horde dungeon is that the enemies spawn around the outside
 * of the arena and rush inward, and nothing in `FCataclysmFloorPlan` could say
 * where the outside of a floor was. An arena is carved as an ellipse with a
 * wobbled edge, so "the outside" is not a rectangle and cannot be read off the
 * width and the height.
 *
 * ONE SEARCH FROM EVERY RIM CELL AT ONCE, not one search per cell. It is the
 * same breadth-first search `CataclysmFloorDistancesFrom` runs, started with the
 * whole rim already in the queue, so it costs one sweep of the floor rather than
 * one per cell.
 *
 * IT IS NOT ARENA-SPECIFIC, and that is deliberate. A Halls floor has a rim too
 * -- every cell against a wall -- so a test can measure the same quantity on a
 * floor that is not an arena and show the difference is the rule rather than the
 * layout.
 */
CATACLYSM_API TArray<int32> CataclysmFloorRimDistances(const FCataclysmFloorPlan& Plan);

/**
 * What is measurably true about a floor, so "annoying to navigate" can be a test
 * rather than an opinion.
 *
 * WHY THIS EXISTS AT ALL. The project owner set the constraint on 2026-08-21: "I
 * mostly just want to avoid tiny tedious rooms and hallways that make it annoying
 * for the player to navigate." That is the best-documented layout lesson in this
 * genre and it is not a matter of taste:
 *
 *   - Diablo 4 shipped dungeons that sent the player down a hallway to a side
 *     room and back again, was told they were tedious, and patched them to
 *     "minimize the need for backtracking", moving objectives onto the main path.
 *   - Path of Exile's players sort map layouts into linear, open and maze, and
 *     avoid the maze ones. Years of it, in the most-played game in the genre.
 *
 * The sources are on issue #34. The point of this struct is that the complaint
 * has a shape a program can check, so a new layout family cannot quietly be a
 * maze.
 */
struct CATACLYSM_API FCataclysmFloorQuality
{
	/** How many cells can be walked on. */
	int32 FloorCells = 0;

	/** Walkable cells as a fraction of the whole grid. */
	float OpenFraction = 0.0f;

	/**
	 * Walkable cells with exactly one walkable neighbour: the tip of a dead end.
	 *
	 * A dead end is a trip the player takes and has to take back. That is the
	 * fault Diablo 4 patched out.
	 */
	int32 DeadEnds = 0;

	/**
	 * Walkable cells with two or fewer walkable neighbours.
	 *
	 * THIS IS THE "TINY TEDIOUS HALLWAY" NUMBER, and it is exact rather than a
	 * proxy. A cell in a passage one cell wide can only be left the way it was
	 * entered, so it has at most two walkable neighbours. A cell in a passage two
	 * cells wide has three: forward, back, and its partner alongside. So a
	 * one-wide corridor counts every one of its cells here and a two-wide
	 * corridor counts only its two end caps.
	 *
	 * IT IS NEVER ZERO AND IS NOT MEANT TO BE. The corners of a rectangular room
	 * have two neighbours each, so a floor of sixteen rooms carries at least
	 * sixty-four. It is the FRACTION that says whether a floor is a maze.
	 */
	int32 NarrowCells = 0;

	/** `NarrowCells` over `FloorCells`. Zero when there is no floor. */
	float NarrowFraction = 0.0f;

	/**
	 * The longest unbroken stretch of single-file cells, counted as one group of
	 * narrow cells touching each other.
	 *
	 * THE SHARP VERSION OF THE SAME QUESTION, AND THE ONE WORTH ASSERTING ON.
	 * `NarrowFraction` turned out to be too blunt to catch the fault it exists
	 * for: setting `ConnectionWidth` to 1, which makes every corridor in a Halls
	 * floor single file, moved the fraction from 0.0836 to only 0.1549, because
	 * rooms are most of a floor's cells either way. It was measured on
	 * 2026-08-21 and the guard did not fire.
	 *
	 * This does fire, because it asks a different question. The four corners of a
	 * rectangular room are narrow cells but they do not touch each other, so each
	 * is a group of one. A corridor one cell wide and eight cells long is a group
	 * of eight. Legitimate floors sit at a handful; a floor of single-file
	 * corridors cannot.
	 */
	int32 LongestNarrowRun = 0;

	/**
	 * Walkable cells that cannot be reached from the entrance.
	 *
	 * Any number above zero is a bug in the carve, not a style choice: it is
	 * floor the player can see across a wall and never stand on.
	 */
	int32 UnreachableCells = 0;

	/** Whether the stairs down can be walked to from where the player arrives. */
	bool bExitReachable = false;

	/** The shortest walk from entrance to exit in cells, or -1 if there is none. */
	int32 PathLength = -1;
};

/** Measures a floor. See `FCataclysmFloorQuality` for what each figure means. */
CATACLYSM_API FCataclysmFloorQuality CataclysmMeasureFloor(const FCataclysmFloorPlan& Plan);

/** The layout's name, for a test failure message that says which one broke. */
CATACLYSM_API const TCHAR* CataclysmFloorLayoutName(ECataclysmFloorLayout Layout);
