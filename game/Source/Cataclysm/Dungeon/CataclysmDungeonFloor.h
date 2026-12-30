// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Dungeon/CataclysmColosseumShape.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "CataclysmDungeonFloor.generated.h"

class ACataclysmArenaGate;
class ACataclysmArenaStands;
class ACataclysmBreakablePillar;
class ACataclysmNexusSeal;
class ACataclysmOpenGround;
class UFXSystemComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UPrimitiveComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UProceduralMeshComponent;

/**
 * The geometry of one dungeon floor: the thing a player can actually stand on.
 *
 * WHAT IT IS FOR. `FCataclysmFloorGenerator` decides which cells can be walked
 * on and stops there. This turns that decision into blocks in the world. Until
 * it existed the generator produced data nothing read, and the combat systems
 * had no level to run in except `L_Sandbox`, which is a flat square.
 *
 * BUILT FROM C++ RATHER THAN AUTHORED INTO A MAP, which is the pattern
 * `ACataclysmGameMode::StartPlay` already follows for the sandbox's creatures and
 * says why: "Spawning from here rather than from the level means the sandbox's
 * contents are reviewable text rather than bytes inside L_Sandbox.umap." A
 * procedural floor has a harder version of the same requirement. It does not
 * exist until the game runs, so there is no map to author it into at all.
 *
 * TWO INSTANCED MESH COMPONENTS, NOT HUNDREDS OF ACTORS. A 40 by 40 floor is
 * 1,600 cells and a typical one is around 700 walkable cells and 400 walls. That
 * is a number of separate actors nothing would survive, so both are drawn as
 * instances of one block mesh.
 *
 * THE GROUND IS EXACTLY THE WALKABLE CELLS. One ground block per walkable cell
 * and none anywhere else, rather than one large plane under everything. It costs
 * more instances and it buys the property that matters: **the surface a player
 * can stand on is the same set of cells the generator's tests measured.** A
 * plane would put walkable surface outside the walls, where the navigation mesh
 * would then cover ground no floor plan knows about.
 *
 * WHAT IT DOES NOT DO. It does not place the player, spawn enemies, build a
 * navigation mesh, or handle the stairs down. Those are the next piece of work.
 */
UCLASS()
class CATACLYSM_API ACataclysmDungeonFloor : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmDungeonFloor();

	// ----------------------------------------------------------------------
	// Size
	// ----------------------------------------------------------------------

	/**
	 * How tall a wall block is, in centimetres.
	 *
	 * A JUDGEMENT, AND IT HAS NOT BEEN LOOKED AT. One cell, so a wall block is a
	 * cube rather than a slab. The camera looks down, so a taller wall hides more
	 * of the floor beside it and a shorter one stops reading as a wall. Four
	 * metres is about twice the height of the player's capsule, which is the
	 * least that cannot be seen over.
	 */
	static constexpr float WallHeightCm = 400.0f;

	/**
	 * How thick a wall is, in centimetres.
	 *
	 * HALF A CELL. A wall used to fill a whole cell, so every wall between two
	 * rooms was four metres of solid rock and a floor read as blocks with gaps
	 * rather than as rooms with walls. Set by the project owner on 2026-08-21:
	 * "maybe make the walls half as thick".
	 *
	 * THE HEIGHT IS UNCHANGED at `WallHeightCm`. Thickness is what was asked
	 * about; how tall a wall is under a camera that looks down is a separate
	 * question and nobody has looked at it yet.
	 */
	static constexpr float WallThicknessCm = 200.0f;

	/**
	 * How thick the ground block under a walkable cell is, in centimetres.
	 *
	 * Its top surface sits at the actor's own height, so a character placed at
	 * the actor's Z stands on the floor rather than inside it. `L_Sandbox`'s
	 * generator does the same thing with its flat floor and says why.
	 */
	static constexpr float GroundThicknessCm = 40.0f;

	/** The engine's unit cube, which both components draw. 100 cm on a side. */
	static const TCHAR* BlockMeshPath;

	/**
	 * Our own stone, which every floor wears until its Cataclysm's own world is built (`docs/DECISIONS.md`, 2026-12-23). Made by
	 * `tools/generate_dungeon_stone.py`. The Nexus room has a stone of its own.
	 */
	static const TCHAR* GroundStonePath;
	static const TCHAR* WallStonePath;

	/** The broken tops of the walls: six models of 4 by 2 m, then two of 2 by 2 m, as `tools/models/dungeon_wall_tops.py` makes them. */
	static constexpr int32 LongWallTops = 6;
	static constexpr int32 WallTopKinds = 8;
	static constexpr float LongWallTopCm = 400.0f;
	static constexpr float ShortWallTopCm = 200.0f;
	static FString WallTopPath(int32 Kind);

	/** One piece on a block of wall: which of the `WallTopKinds` models, and where it lies. */
	struct FWallTop
	{
		int32 Kind = 0;
		FTransform Lies;
	};

	/**
	 * The pieces that lie on a block of wall of this size with its middle here, in the space the middle is given in.
	 * One piece on an ordinary block; on a longer one a row of them, and two rows on one that is 4 m wide. Which model
	 * and which way round comes from the place alone. The floor's own walls are laid with it, and so is a pillar a
	 * rule raises on the floor (`ACataclysmFloorObstacle`), which is a piece of wall as well.
	 */
	static TArray<FWallTop> WallTopsOver(const FVector& Middle, const FVector& SizeCm);

	/**
	 * The stone the walls of the built floor in `World` wear, or null where there is no floor. It is laid by the place
	 * in the world, so a block of any size wears it as the walls beside it do. A wall a skill raises wears it
	 * (`ACataclysmTerrain`), 2026-12-30.
	 */
	static UMaterialInterface* WallStoneIn(const UWorld* World);

	// ----------------------------------------------------------------------
	// The round Cataclysm boss room. Issue #3037
	// ----------------------------------------------------------------------

	/**
	 * The radius of a Cataclysm boss room's wall at its inner face, in centimetres: 22 m from the room's centre, which
	 * is the actor's location. Issue #3037.
	 *
	 * 2 M BEYOND THE FURTHEST CELL CENTRE. The plan's walkable cells reach 20 m from the centre
	 * (`FCataclysmFloorGenerator::CataclysmBossRoomRadiusCells`), and anything the game puts on a cell is put on its
	 * centre, so every one of them stands 2 m inside the wall. The wall is as thick and as tall as every other wall
	 * (`WallThicknessCm`, `WallHeightCm`), and the round floor reaches under all of it, to 24 m.
	 */
	static constexpr float RoundRoomWallRadiusCm = 2200.0f;

	/**
	 * How many sides the round floor and the round wall have. Every round mesh is a polygon, the engine's own
	 * cylinder included. At 128 the largest gap between a side and a true circle of 22 m is
	 * 2200 x (1 - cos(180 / 128 degrees)), 0.66 cm. The curved faces have smooth normals, so the light does not show the
	 * sides either.
	 */
	static constexpr int32 RoundRoomSides = 128;

	// ----------------------------------------------------------------------
	// The Death Cataclysm's graveyard. `docs/Proposal_Death_Cataclysm_Boss.md`, "The room: the graveyard". Every
	// figure is the proposal's judgement unless it says otherwise.
	// ----------------------------------------------------------------------

	/**
	 * How far the graveyard's wall stands from its centre, the bier, at its inner face, in centimetres: 20 m along X,
	 * the yard's length (40 m, the gate at minus X and the mausoleum at plus X), and 15 m along Y, its width (30 m).
	 * Each is 2 m beyond the furthest walkable cell centre along its axis
	 * (`FCataclysmFloorGenerator::CataclysmGraveyardReachCellsX` and `Y`, asserted in `CataclysmDungeonFloor.cpp`).
	 * The wall is as thick and as tall as every wall (`WallThicknessCm`, `WallHeightCm`), and the floor reaches under
	 * all of it.
	 */
	static constexpr float GraveyardInnerHalfLengthCm = 2000.0f;
	static constexpr float GraveyardInnerHalfWidthCm = 1500.0f;

	/**
	 * The mausoleum: a solid block against the wall at plus X, 8 m wide along Y and standing 2 m into the yard, as
	 * tall as a wall. It stops walking and shots. Its front face is 18 m from the bier, wholly between the last
	 * walkable cells and the wall, so it covers no walkable cell. The depth of 2 m was accepted by the coordinating
	 * session, 2026-12-09.
	 */
	static constexpr float GraveyardMausoleumDepthCm = 200.0f;
	static constexpr float GraveyardMausoleumHalfWidthCm = 400.0f;

	/**
	 * How many wall blocks the graveyard has: its four walls and the mausoleum, each one scaled cube at its exact size.
	 * THE COORDINATING SESSION ACCEPTED SCALED CUBES, 2026-12-10, as a judgement: a cube scales to any box, and the two
	 * cube components already carry the materials, the collision and what the navigation system reads, which is why the
	 * round room needed a mesh of its own and this one does not.
	 */
	static constexpr int32 GraveyardWallBlocks = 5;

	// THE GRAVEYARD'S DRESSING, the owner's picks of 2026-12-11: what is drawn on and before the mausoleum, and the bier.
	// None of it collides or is seen by the navigation system, so walking, shots and the Reaping's place are what the
	// blocks above make them. Each is drawn only on the graveyard, and only when its pack loads, but the bier, whose
	// fallback is the engine's cylinder in the walls' stone.

	/** HallowedDepths' carved crypt arch, on the mausoleum's face, scaled to the wall's height. */
	static const TCHAR* const GraveyardFrontPath;
	/** MysticDungeon's short flight of steps, 3 m by 3 m, before the mausoleum's face: R6's steps. */
	static const TCHAR* const GraveyardStepsPath;
	/** Sevarog's round platform, drawn 4 m across on the bier. */
	static const TCHAR* const GraveyardBierPath;
	/** The glow in the mausoleum's doorway while the Reaping's doorway is lit. */
	static const TCHAR* const GraveyardDoorwayGlowPath;
	/**
	 * The glow's scale: its made size. The owner asked for it bigger on 2026-12-11 ("Make it bigger"); in the editor's
	 * captures a scale of 1, 5 or 12 drew the same picture, and raising it onto the steps' landing is what made it fill
	 * the lower middle of the opening. So it stands on the landing (`DoorwayGlowHeightCm`) at this scale.
	 */
	static constexpr float GraveyardDoorwayGlowScale = 1.0f;

	/** The bier: 4 m across; its fallback cylinder is 10 cm tall. */
	static constexpr float GraveyardBierAcrossCm = 400.0f;
	static constexpr float GraveyardBierFallbackHeightCm = 10.0f;
	/** The steps: 3 m deep, the proposal's, and as wide. */
	static constexpr float GraveyardStepsDepthCm = 300.0f;
	/**
	 * The steps are turned so they climb towards the doorway with their landing at it: as made they climb towards minus
	 * Y, and a turn of 90 degrees takes minus Y to plus X, which is towards the mausoleum's face. The owner, 2026-12-11,
	 * shown them running across the face: "Turn them to the door".
	 */
	static constexpr float GraveyardStepsYawDegrees = 90.0f;
	/**
	 * JUDGEMENTS, to be checked against the window's screenshots: how the arch is turned (0 is as it was made), and how
	 * far its front stands proud of the mausoleum's face, so the two faces do not fight.
	 */
	static constexpr float GraveyardFrontYawDegrees = 0.0f;
	static constexpr float GraveyardFrontProudCm = 2.0f;

	/**
	 * Lights the mausoleum's doorway with its glow for `Seconds`, then puts it out. False, and nothing drawn, off the
	 * graveyard or without the pack, when the caller's own lit rectangle is all there is.
	 */
	bool LightTheMausoleumDoorway(float Seconds);

	/**
	 * How high above the floor the doorway's glow stands: on the top of the steps' bounds, which is their landing at the
	 * doorway, when the steps are drawn, and on the ground otherwise. Read by tests, which cannot see the glow itself.
	 */
	double DoorwayGlowHeightCm() const;

	/** Puts the doorway's glow out now. */
	void PutOutTheMausoleumDoorway();

	/** Whether the doorway's glow is burning. Read by tests; always false under -nullrhi (issue #559). */
	bool IsMausoleumDoorwayLit() const;

	/**
	 * Whether the doorway was asked to be lit and has not been put out: set by `LightTheMausoleumDoorway` on the graveyard
	 * even when no glow can be made, which is every automation test (no effect component exists under -nullrhi, issue
	 * #559). Read by tests.
	 */
	bool IsMausoleumDoorwayAskedToBeLit() const { return bDoorwayAskedToBeLit; }

	/**
	 * The radius of a Cataclysm boss room's round pillars, in centimetres: 2 m across, half the width of the cell each
	 * stands on, and as tall as a wall. Each pillar is an `ACataclysmBreakablePillar` of its own since P4 of the
	 * Psyker's fight, built with the same round mesh.
	 *
	 * HALVED AFTER THE OWNER'S SEVENTH PLAY OF THE PSYKER'S FIGHT, 2026-12-06, verbatim: "I think we should cut the width of the pillars by around half, it's ok if the player needs to use a movement skill to get to safety so don't adjust the speed of the abilities."
	 * Until then 4 m across, the cell's whole width, as the coordinating session approved on 2026-12-04. Only these
	 * stone pillars changed; the Soul Anchors and Psychic Conduits that fire the shots are creatures with bodies of
	 * their own. No warning time or speed changed, so the worst-placed player now takes 3.4 s at 4 m a second to reach
	 * the shelter of one, and may need a Movement skill. `docs/DECISIONS.md` has the entry.
	 */
	static constexpr float RoundRoomPillarRadiusCm = 100.0f;

	/**
	 * The round room's sections in `RoundRoom`: its floor and its wall. Its pillars were a third section until P4 of
	 * the Psyker's fight gave each an actor that can break (`RoundRoomPillars`).
	 */
	static constexpr int32 RoundRoomFloorSection = 0;
	static constexpr int32 RoundRoomWallSection = 1;
	static constexpr int32 RoundRoomSectionsBuilt = 2;

	// ----------------------------------------------------------------------
	// The War Cataclysm's colosseum. `docs/Proposal_War_Cataclysm_Boss.md`, "The room: the arena". Slices W1 (the oval
	// floor and wall) and W2 (the centre stone). Every figure is the proposal's judgement unless it says otherwise.
	// ----------------------------------------------------------------------

	/**
	 * How far the colosseum's wall stands from its centre at its inner face, in centimetres: 24 m along X, the
	 * arena's length (48 m, the west great gate at minus X), and 18 m along Y, its width (36 m). The inner face is a
	 * true ellipse (`CataclysmRoundMesh::OvalRing`). Each is 2 m beyond the walkable ellipse
	 * (`FCataclysmFloorGenerator::CataclysmColosseumWalkHalfLengthCm` and `WalkHalfWidthCm`, asserted in
	 * `CataclysmDungeonFloor.cpp`). The wall is as thick and as tall as every wall (`WallThicknessCm`, `WallHeightCm`),
	 * thick measured square to its inner face at every point, and the oval floor reaches under all of it.
	 */
	static constexpr float ColosseumInnerHalfLengthCm = 2400.0f;
	static constexpr float ColosseumInnerHalfWidthCm = 1800.0f;

	/**
	 * How many sides the oval floor and wall have, as the round room's. At 128 sides, equal steps of the ellipse's
	 * parametric angle, the largest gap between a side and the true inner ellipse is 0.72 cm, and between a side and the
	 * outer face 0.83 cm: computed in Python for this branch, 2026-12-11, against the round room's 0.66 cm.
	 */
	static constexpr int32 ColosseumSides = 128;

	/**
	 * THE CENTRE STONE (slice W2): a round flat stone 9.4 m across, centred on the plan's centre cell
	 * (`FCataclysmFloorPlan::Exit`), where the boss and the stairs stand. It is the 4.7 m circle of the Warlord's
	 * Reforged and Kingsfall, drawn on the floor for the whole fight. A MARK, AND NOTHING ELSE: its section is made
	 * with no collision, so walking, shots and the navigation mesh are what the floor and the wall make them.
	 * `ColosseumCentreStoneHeightCm` is enough to stand clear of the floor's top and of the paths, so no two are drawn
	 * at one height, and too little to read as a step. 1 CM SINCE 2026-12-30; it was 2 cm, a judgement of 2026-12-11,
	 * which is the height every drawing on the floor is put at (`CataclysmEffectPlacement::LiftCm`), and the stone
	 * has no collision, so a telegraph's flat pieces, burning ground and the rest lay in the stone's own top over all
	 * 9.4 m of it and flickered there. The owner, 2026-12-27: "the telegraph textures were tearing and weird looking".
	 * It stays under `CataclysmEffectPlacement::FloorMarksStayUnderCm`, and a `static_assert` in the source holds it.
	 */
	static constexpr float ColosseumCentreStoneRadiusCm = 470.0f;
	static constexpr float ColosseumCentreStoneHeightCm = 1.0f;

	/**
	 * THE TWO PATHS (slice W3): "Paved, 2 m wide, running gate to gate and crossing at the centre". One along X, the long
	 * axis, from the west great gate to the east, and one along Y from the north lesser gate to the south, each to the
	 * wall's inner face. MARKS, AND NOTHING ELSE: they "change nothing in play", so their section is made with no
	 * collision. `ColosseumPathHeightCm` is clear of the floor's top, and under the centre stone's 1 cm so the stone is
	 * drawn over the crossing. HALF A CENTIMETRE SINCE 2026-12-30, when the stone came down from 2 cm to 1; it was 1 cm.
	 * Half a centimetre is what a raised pit's plate stands over the floor without flickering against it
	 * (`ACataclysmFloorObstacle::PitTopAboveFloorCm`, seen in play, issue #2989).
	 */
	static constexpr float ColosseumPathHalfWidthCm = 100.0f;
	static constexpr float ColosseumPathHeightCm = 0.5f;

	/**
	 * The colosseum's sections in `RoundRoom`: its floor, its wall, its centre stone and its paths. The floor and the
	 * wall are made with collision; the centre stone and the paths without.
	 */
	static constexpr int32 ColosseumFloorSection = 0;
	static constexpr int32 ColosseumWallSection = 1;
	static constexpr int32 ColosseumCentreStoneSection = 2;
	static constexpr int32 ColosseumPathsSection = 3;
	static constexpr int32 ColosseumSectionsBuilt = 4;

	// ----------------------------------------------------------------------
	// The Void Cataclysm's Nexus room. Step 6 of the Void plan the owner approved on 2026-12-21: round and black, made
	// in code, with five seals at its edge. Every figure is a judgement of this branch unless it says otherwise.
	// ----------------------------------------------------------------------

	/**
	 * The radius of the Nexus room's wall at its inner face, in centimetres: 18 m from the middle, which is the actor's
	 * location, so the room is 36 m across. SMALLER THAN THE ROUND BOSS ROOM'S 22 M, because the player has to reach a
	 * lit seal in time and may have no movement skill: the page written for the owner on 2026-12-21 works that walk out.
	 * 2 m beyond the furthest cell centre (`FCataclysmFloorGenerator::CataclysmNexusRoomRadiusCells`, asserted in
	 * `CataclysmDungeonFloor.cpp`), the built rooms' rule. The wall is as thick and as tall as every wall
	 * (`WallThicknessCm`, `WallHeightCm`), and the round floor reaches under all of it.
	 */
	static constexpr float NexusRoomWallRadiusCm = 1800.0f;

	/** How many sides its round meshes have, as the round boss room's. The largest gap from a true circle is 0.54 cm. */
	static constexpr int32 NexusRoomSides = 128;

	/**
	 * THE FIVE SEALS, the plan's number, stand 14.5 m from the middle and 72 degrees apart, the first along plus X, the
	 * top of the screen. A seal is 3 m in radius (`ACataclysmNexusSeal::RadiusCm`), so its rim is 50 cm inside the wall
	 * at its nearest and a body can stand on all of it. The player arrives along minus X, midway between two of them.
	 */
	static constexpr int32 NexusSealCount = 5;
	static constexpr float NexusSealFromMiddleCm = 1450.0f;

	/** Seal `Which`'s bearing from the middle, in degrees: 0 along plus X, turning towards plus Y. */
	static double NexusSealBearingDegrees(int32 Which) { return 360.0 * Which / NexusSealCount; }

	/** The middle of seal `Which` in world space, at the floor's height. */
	FVector NexusSealMiddle(int32 Which) const;

	/**
	 * THE LINES ON THE FLOOR: a ring 6 m from the middle and one 10 m from it, a ring at the wall's foot, an arc from each
	 * seal to the next through their middles, and a straight line from the middle to each seal. MARKS, AND NOTHING ELSE:
	 * their section is made with no collision.
	 *
	 * WHY THEY ARE THERE. The Nexus draws the player slowly towards the middle for the whole fight, and on a black
	 * floor with nothing on it a player would see no sign of being moved, nor where the floor ends at a black wall. The
	 * straight lines point the way to a seal that is off the screen.
	 *
	 * DIM ENOUGH TO BE GROUND AND NOT AN EFFECT. The design document: "A world surface may not exceed 30% brightness."
	 * The Void's purple is at 61.9%, and at this opacity over black it is at 29.6%.
	 */
	static constexpr float NexusInnerRingRadiusCm = 600.0f;
	static constexpr float NexusOuterRingRadiusCm = 1000.0f;
	static constexpr float NexusLineWidthCm = 10.0f;
	static constexpr float NexusLineHeightCm = 1.0f;
	static constexpr float NexusLineOpacity = 0.2f;

	/**
	 * The floor's colour, nearly black, the wall's, the Void's dark one, and the lines', the Void's purple, as hex
	 * (`docs/Cataclysm_GDD_v2.md`, the visual themes). The Void Nexus's body is tinted with the last too.
	 */
	static const TCHAR* const NexusFloorColourHex;
	static const TCHAR* const NexusWallColourHex;
	static const TCHAR* const NexusLineColourHex;

	/** The Nexus room's sections in `RoundRoom`: its floor and its wall, with collision, and its lines, without. */
	static constexpr int32 NexusFloorSection = 0;
	static constexpr int32 NexusWallSection = 1;
	static constexpr int32 NexusLinesSection = 2;
	static constexpr int32 NexusSectionsBuilt = 3;

	// ----------------------------------------------------------------------
	// Building
	// ----------------------------------------------------------------------

	/**
	 * Builds the geometry for a floor plan, discarding anything built before.
	 *
	 * REBUILDING IS THE ORDINARY CASE, not an edge one: going down the stairs
	 * replaces the floor. So this clears first rather than adding, and
	 * `Cataclysm.DungeonFloor.BuildingTwiceDoesNotDoubleTheGeometry` holds it.
	 *
	 * @return false when the plan has nothing to stand on
	 */
	bool Build(const FCataclysmFloorPlan& InPlan);

	/** The plan this was built from. Empty until `Build` is called. */
	const FCataclysmFloorPlan& GetPlan() const { return Plan; }

	/**
	 * Turn a walkable cell Solid in the plan, for an obstacle a rule raised on it during play. Issues #1820 and #41.
	 *
	 * THE PLAN ONLY. The ground block stays and no wall is added: the obstacle standing on the cell is what blocks
	 * movement and the navigation mesh (`ACataclysmFloorObstacle`). What this changes is every rule that chooses a
	 * cell from the plan, which then passes the cell by without being told about obstacles.
	 *
	 * @return false for a cell that was not walkable, which is left as it was
	 */
	bool BlockCell(FIntPoint Cell);

	/**
	 * Walkable again, for an obstacle removed. Only a cell `BlockCell` closed: a rebuilt floor has none, so a cell
	 * an old obstacle names is never carved into the new plan's rock.
	 */
	void UnblockCell(FIntPoint Cell);

	/** The cells `BlockCell` has closed since the floor was built. */
	const TArray<FIntPoint>& BlockedCells() const { return Blocked; }

	/**
	 * Walkable again, for a round boss room's pillar that has broken (`ACataclysmBreakablePillar`). Issue #3037, P4 of
	 * the Psyker's fight. Only a cell the plan lists as a pillar spot and that is still Solid, so nothing else can be
	 * carved by it.
	 *
	 * @return true when the cell was opened
	 */
	bool OpenPillarCell(FIntPoint Cell);

	/**
	 * Builds a hidden chamber beside the floor: `Side` by `Side` cells of ground, walled all round, whose least cell
	 * is `Origin`. Issues #1820 and #41. It is Reality Rifts' "access hidden areas", ruled 2026-10-08.
	 *
	 * THE CHAMBER IS NOT IN THE PLAN. Its cells are off the plan's grid, so `FCataclysmFloorPlan::IsFloor` and
	 * `Contains` answer false for every one of them, and nothing that reads the plan can see it: not the populator,
	 * not a rule that chooses a cell, not the reachability questions, not the sections. `WorldOfCell` and
	 * `CellOfWorld` are arithmetic and answer for a cell off the grid as they do for one on it.
	 *
	 * ITS BLOCKS ARE ITS OWN TWO COMPONENTS, so `GroundBlockCount` stays the plan's walkable cells and
	 * `WallBlockCount` stays `WallPiecesFor`. They are built as `Build` builds a cell: one ground block a cell, a
	 * wall on each side that is not another chamber cell, and a piece in each corner.
	 *
	 * @return false, with nothing built, when the floor is not built, `Side` is not positive, or a chamber cell or a
	 *         cell touching one is on the plan's grid
	 */
	bool BuildHiddenChamber(FIntPoint Origin, int32 Side);

	/**
	 * Draws the hidden chamber, or does not; its ground carries and its walls stop either way. `BuildHiddenChamber` leaves
	 * it undrawn on a floor with an open edge, where no rock hides it, and drawn on every other.
	 */
	void ShowHiddenChamber(bool bShown);

	/** Whether the hidden chamber is drawn. */
	bool HiddenChamberIsShown() const;

	/** Removes the hidden chamber's blocks and forgets its cells. `Build` calls it, so a new floor begins with none. */
	void ClearHiddenChamber();

	/** The hidden chamber's cells, row by row from its least cell. Empty when the floor has none. */
	const TArray<FIntPoint>& HiddenChamberCells() const { return ChamberCells; }

	/** Whether this cell is one of the hidden chamber's. */
	bool IsAHiddenChamberCell(FIntPoint Cell) const { return ChamberCells.Contains(Cell); }

	/** Whether `Build` has run and produced ground to stand on. */
	bool IsBuilt() const;

	/**
	 * How far one can go straight from `From` along `Way` over this world's floor before it ends, `MostCm` at most. All of
	 * it in a world with no built floor, which has no walls to ask about. To a quarter of a metre.
	 */
	static float FloorAlong(const UWorld* World, const FVector& From, const FVector& Way, float MostCm);

	// ----------------------------------------------------------------------
	// What the player has seen of it. Issue #2805
	// ----------------------------------------------------------------------

	/**
	 * Marks the cells seen from this one, by `UCataclysmFloorMap::RevealAround` at
	 * `UCataclysmFloorMap::RevealRadiusCells`. Called by the player controller when the player enters a new cell.
	 *
	 * @return how many cells were newly seen
	 */
	int32 RevealAround(FIntPoint Cell);

	/** One bit a cell of the plan, row by row: whether the player has seen it. Emptied by `Build`. */
	const TBitArray<>& SeenCells() const { return Seen; }

	/** Moves whenever a cell is newly seen or the floor is built, so the map rebuilds its runs only then. */
	int32 SeenChangeCount() const { return SeenChanges; }

	/**
	 * How many times `Build` has run on this actor. Going down the stairs rebuilds the same actor, so this is how the
	 * controller tells a new floor from the old one when the player happens to stand in the same cell.
	 */
	int32 BuildGeneration() const { return Builds; }

	/**
	 * Whether `Piece` is ground of this floor that stays as `Build` made it until the next `Build`: `Ground` and
	 * `RoundRoom`. NOT the hidden chamber's ground, which is made and cleared during a floor. A creature standing still
	 * on such a piece keeps the ground it found (`UCataclysmCreatureMovement`). Issue #3032.
	 */
	bool IsGroundThatStays(const UPrimitiveComponent* Piece) const;

	/**
	 * Where a world position is, in cell coordinates that are not rounded: a cell's centre is a whole number. The map
	 * centres on this, so it moves smoothly rather than a cell at a time.
	 */
	FVector2D CellPositionOfWorld(FVector World) const;

	// ----------------------------------------------------------------------
	// Where things are
	// ----------------------------------------------------------------------

	/**
	 * The middle of a cell in world space, at the height a character stands.
	 *
	 * THE FLOOR IS CENTRED ON THE ACTOR rather than growing out of it in one
	 * direction, so moving the actor moves the middle of the floor and not its
	 * corner.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Dungeon")
	FVector WorldOfCell(FIntPoint Cell) const;

	/** `WorldOfCell` for a place between cells: the inverse of `CellPositionOfWorld`. */
	FVector WorldOfCellPosition(FVector2D CellPosition) const;

	/**
	 * Which cell a world position stands in.
	 *
	 * The inverse of `WorldOfCell`, and a test walks a position through both to
	 * prove they agree. Height is ignored. A position outside the floor answers
	 * with the cell it would be, which may be off the grid; ask
	 * `FCataclysmFloorPlan::Contains` if that matters.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Dungeon")
	FIntPoint CellOfWorld(FVector World) const;

	/**
	 * `World` itself when somebody can stand there, else the middle of the nearest walkable cell, at the height of `World`.
	 *
	 * FOR WHAT A LOAD PUTS BACK. A save keeps where everybody stood and not the floor's cells, which are carved again from
	 * the seed. When the generator has changed since, the same seed can carve rock where somebody stood.
	 *
	 * ONLY ON A FLOOR CARVED FROM ITS SEED. The four Cataclysm rooms are the same for every seed, and their round walls do
	 * not follow the cells, so there it is always `World`.
	 */
	FVector OutOfTheRock(const FVector& World) const;

	/** Where the player arrives, in world space. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Dungeon")
	FVector EntranceWorld() const { return WorldOfCell(Plan.Entrance); }

	/** Where the stairs down are, in world space. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Dungeon")
	FVector ExitWorld() const { return WorldOfCell(Plan.Exit); }

	/**
	 * The middle of the walkable cell beside `From`'s cell that is one step nearer the exit on the floor grid, or the
	 * exit itself from the exit's cell, from a cell that is not walkable, or when no neighbour is nearer. Four
	 * neighbours, never a diagonal, so a step never cuts a corner of rock. Issue #3005: what Demonic Guide's guide
	 * walks to when the navigation mesh refuses its way to the exit, so it moves with or without a mesh there.
	 */
	FVector NextCellTowardTheExit(const FVector& From) const;

	/**
	 * How far the floor reaches from its middle, in centimetres, on each axis.
	 *
	 * What a navigation bounds volume has to cover. Z reaches from under the
	 * ground blocks to over the wall blocks.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Dungeon")
	FVector Extent() const;

	// ----------------------------------------------------------------------
	// What was built
	// ----------------------------------------------------------------------

	/** One block per walkable cell. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	TObjectPtr<UInstancedStaticMeshComponent> Ground;

	/** One block per solid cell that touches a walkable one. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	TObjectPtr<UInstancedStaticMeshComponent> Walls;

	/** The hidden chamber's ground: one block per chamber cell, and none on a floor without one. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	TObjectPtr<UInstancedStaticMeshComponent> ChamberGround;

	/** The hidden chamber's walls: none on a floor without one. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	TObjectPtr<UInstancedStaticMeshComponent> ChamberWalls;

	/**
	 * What lies on top of every block of `Walls` and `ChamberWalls`, one component for each model. ONLY TO BE LOOKED AT: nothing collides with
	 * them, the navigation system does not see them, and the blocks under them go on being the wall. Round walls have none.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> WallTops;

	/** How many pieces lie on the walls. */
	int32 WallTopCount() const;

	/**
	 * A Cataclysm boss room's round floor and round wall, built in code, and empty on every other floor. Issue #3037.
	 * The colosseum's sections and the Nexus room's are built in it too.
	 *
	 * A PROCEDURAL MESH, the engine's `ProceduralMeshComponent` plugin, which is on by default. The engine's basic
	 * shapes have no ring, and a ring made once in the editor would be a binary asset nobody can read in a diff.
	 *
	 * ITS TRIANGLES ARE ITS COLLISION (`bUseComplexAsSimpleCollision`), BlockAll like the blocks, so a character's
	 * capsule and a trace both stop on the wall's inner face. It is seen by the navigation system as the blocks are,
	 * and the navigation mesh is built from those same triangles.
	 *
	 * ON A BOSS ROOM `Ground` AND `Walls` HOLD NOTHING. The round floor is the only ground, since two surfaces at one
	 * height would both be drawn there, and the pillars are round too. Its sections take the materials `Ground` and
	 * `Walls` draw with: the floor as the ground, the wall and the pillars as the walls.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	TObjectPtr<UProceduralMeshComponent> RoundRoom;

	/** The graveyard's dressing: the arch, the steps and the bier, hidden on every other floor. Read by tests. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	TObjectPtr<UStaticMeshComponent> GraveyardFront;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	TObjectPtr<UStaticMeshComponent> GraveyardSteps;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	TObjectPtr<UStaticMeshComponent> GraveyardBier;

	/** The doorway's glow, made the first time it is lit, or null. Read by tests. */
	UFXSystemComponent* MausoleumDoorwayGlow() const { return DoorwayGlow; }

	/** Whether the floor built is a Cataclysm boss room: a round floor, wall and pillars rather than a block per cell. */
	bool IsRoundRoom() const { return Plan.Layout == ECataclysmFloorLayout::CataclysmBossRoom; }

	/**
	 * Whether the floor built is the Death Cataclysm's graveyard: one ground block and `GraveyardWallBlocks` wall blocks
	 * at their exact sizes rather than a block per cell.
	 */
	bool IsGraveyard() const { return Plan.Layout == ECataclysmFloorLayout::CataclysmGraveyard; }

	/**
	 * Whether the floor built is the War Cataclysm's colosseum: an oval floor, an oval wall, a centre stone and two
	 * paths, the four sections of `RoundRoom`, rather than a block per cell; and its four gates.
	 */
	bool IsColosseum() const { return Plan.Layout == ECataclysmFloorLayout::CataclysmColosseum; }

	/**
	 * Whether the floor built is the Void Cataclysm's Nexus room: a round black floor, a round black wall and the lines
	 * on the floor, the three sections of `RoundRoom`, rather than a block per cell; and its five seals.
	 */
	bool IsNexusRoom() const { return Plan.Layout == ECataclysmFloorLayout::CataclysmNexusRoom; }

	/**
	 * Whether the ground of the floor built ends at an open edge rather than at rock: the Void's town over its depth, or
	 * War's field with its trenches. Its ground is a block a cell as everywhere, not drawn; `OpenGround` holds the rest.
	 */
	bool HasOpenEdge() const { return Plan.HasOpenEdge(); }

	/** The edge, the solid things and what is drawn of such a floor, raised by `Build`; null on any other floor. */
	ACataclysmOpenGround* OpenGround() const { return PastTheGround; }

	/** The built floor with an open edge in `World`, or null when the floor there is anything else. */
	static const ACataclysmDungeonFloor* FindWithAnOpenEdge(const UWorld* World);

	/**
	 * Whether a body whose middle is at `World` has ground under it, `InsideCm` or more from an open edge. True on
	 * every other floor, whose ground ends at walls no body passes.
	 */
	bool HasGroundUnder(const FVector& World, float InsideCm = 0.0f) const;

	/**
	 * The nearest place to `World` with ground under it and `InsideCm` free to every side where the ground ends,
	 * at `World`'s own height. `World` itself on every other floor.
	 *
	 * WITH `From`, only places within `ReachCm` of it along the ground are answered with, and `From` when none is.
	 */
	FVector NearestGroundTo(const FVector& World, float InsideCm, const FVector* From = nullptr,
							  float ReachCm = 0.0f) const;

	/**
	 * Whether a body whose middle is at `World` is past an open edge, over the Void's depth, a trench or the plain below a
	 * War field, or stands on ground less than `InsideCm` from one. NO FOR A HOUSE, A WALL, STAKES AND EVERY OTHER SOLID, and for ground beside one: a move aimed there is
	 * stopped by the solid thing, as on every other floor. No on every other floor.
	 */
	bool IsOverTheDepth(const FVector& World, float InsideCm = 0.0f) const;

	/**
	 * The nearest place to `World` as `NearestGroundTo` answers, among those with NO SOLID CELL ON THE STRAIGHT LINE from
	 * `World`: a body that a house stopped over the depth is put on ground on its own side of the house. `CameFrom` is
	 * answered with when a solid cell stands before every other place, since the way a body came was free.
	 */
	FVector NearestGroundInTheOpen(const FVector& World, float InsideCm, const FVector& CameFrom) const;

	/** Whether something solid stands on `Cell` of a floor with an open edge: neither ground nor past the edge. */
	bool IsASolidCell(FIntPoint Cell) const;

	/** Whether the floor built is one of the four above: a room whose boss begins on the cell of the way out, its middle. */
	bool IsACataclysmsRoom() const { return IsRoundRoom() || IsGraveyard() || IsColosseum() || IsNexusRoom(); }

	/** The Nexus room's seals, raised by `Build`, in order: five in the Nexus room, and none on any other floor. */
	TArray<ACataclysmNexusSeal*> Seals() const;

	/**
	 * The colosseum's answers to its boss (slice W3): its centre, which is this actor's location, and the half-lengths of
	 * its wall's inner face. Asked of any floor, it answers with the colosseum's figures round this actor; ask
	 * `IsColosseum` first.
	 */
	FCataclysmColosseumShape ColosseumShape() const;

	/** The built colosseum in `World`, or null when there is none. */
	static ACataclysmDungeonFloor* FindColosseum(const UWorld* World);

	/**
	 * The colosseum's four gates, raised by `Build`, east, west, north and south: four on the colosseum, and none on any
	 * other floor. Slice W3.
	 */
	TArray<ACataclysmArenaGate*> Gates() const;

	/**
	 * The colosseum's four sections of stands, raised by `Build`, one over each quarter of the sand: four on the
	 * colosseum, and none on any other floor. Slice L2.
	 */
	TArray<ACataclysmArenaStands*> Stands() const;

	/** The section of stands over quarter `Quarter`, or null: none on any floor but the colosseum. */
	ACataclysmArenaStands* StandsOver(ECataclysmArenaQuarter Quarter) const;

	/**
	 * How many sections `RoundRoom` holds: two on a boss room, its floor and its wall; four on the colosseum, its floor,
	 * its wall, its centre stone and its paths; three on the Nexus room, its floor, its wall and its lines; and none on
	 * any other floor.
	 */
	int32 RoundRoomSectionCount() const;

	/** Whether section `Section` of `RoundRoom` was made with collision. False for a section that is not built. */
	bool RoundRoomSectionCollides(int32 Section) const;

	/**
	 * A round boss room's pillars still standing, raised by `Build` on the plan's pillar spots: four on a boss room
	 * until any breaks, and none on any other floor. Issue #3037, P4 of the Psyker's fight.
	 */
	TArray<ACataclysmBreakablePillar*> StandingPillars() const;

	/**
	 * The vertices and triangles of one section of a round room, in the actor's own space, for a test that checks
	 * the mesh's shape and which way each triangle faces. Empty for a section that is not built.
	 */
	void RoundRoomSection(int32 Section, TArray<FVector>& OutPositions, TArray<FVector>& OutNormals,
						  TArray<int32>& OutTriangles) const;

	/** How many ground blocks the hidden chamber has. */
	int32 HiddenChamberGroundBlockCount() const;

	/** How many wall blocks the hidden chamber has. */
	int32 HiddenChamberWallBlockCount() const;

	/** How many ground blocks were placed. Equals the plan's walkable cells, except on a boss room, which has none. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Dungeon")
	int32 GroundBlockCount() const;

	/** How many wall blocks were placed. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Dungeon")
	int32 WallBlockCount() const;

	/**
	 * How many wall pieces a floor needs.
	 *
	 * A WALL IS A FACE, NOT A CELL. One piece stands on each side where walkable
	 * ground meets rock, just outside the ground rather than filling a cell of
	 * its own. That is what makes a wall half a cell thick instead of a whole
	 * one, and it means no piece is ever built against rock nobody can see.
	 *
	 * PLUS ONE PIECE PER CONVEX CORNER. Two walls meeting at a right angle each
	 * span their own cell's width and leave a square hole between them, because
	 * neither walkable cell owns that corner. It is filled by a piece the
	 * thickness of a wall on each side. Without it every corner of every room has
	 * a hole you can see through.
	 *
	 * A CORNER IS NEEDED WHENEVER BOTH SIDES ARE ROCK, whatever lies diagonally
	 * beyond it. The rule once also asked that the diagonal cell be rock, which
	 * left the hole open wherever two walkable cells touch only at a corner.
	 * Nothing can walk that diagonal -- movement is along sides -- but the hole is
	 * two metres across and the navigation mesh would route a character through
	 * it, taking a shortcut the floor plan says is solid.
	 *
	 * A CATACLYSM BOSS ROOM NEEDS NONE. Its wall is `RoundRoom`'s and its pillars are actors of their own. Issue #3037.
	 *
	 * NOR DOES A TOWN OR A WAR FIELD: the same pieces stand at the same places and are its unseen edge
	 * (`ACataclysmOpenGround::Edge`).
	 */
	static int32 WallPiecesFor(const FCataclysmFloorPlan& Plan);

private:
	/** The plan the geometry was built from. */
	FCataclysmFloorPlan Plan;

	/** See `BlockedCells`. Emptied by `Build`, with the plan it belonged to. */
	TArray<FIntPoint> Blocked;

	/** See `HiddenChamberCells`. Emptied by `Build` and by `ClearHiddenChamber`. */
	TArray<FIntPoint> ChamberCells;

	/** See `SeenCells`. NOT SAVED: a floor loaded mid-way starts with nothing seen. Issue #2805, accepted 2026-11-21. */
	TBitArray<> Seen;

	/** See `SeenChangeCount`. */
	int32 SeenChanges = 0;

	/** See `BuildGeneration`. */
	int32 Builds = 0;

	/** See `StandingPillars`. Destroyed and emptied by `Build`, and by the floor's own end. */
	TArray<TWeakObjectPtr<ACataclysmBreakablePillar>> RoundRoomPillars;

	/** Destroys every pillar `RoundRoomPillars` holds and empties it. */
	void DestroyRoundRoomPillars();

	/** See `Gates`. Destroyed and emptied by `Build`, and by the floor's own end. */
	TArray<TWeakObjectPtr<ACataclysmArenaGate>> ColosseumGates;

	/** Destroys every gate `ColosseumGates` holds and empties it. */
	void DestroyColosseumGates();

	/** See `Stands`. Destroyed and emptied by `Build`, and by the floor's own end, as the gates are. */
	TArray<TWeakObjectPtr<ACataclysmArenaStands>> ColosseumStands;

	/** Destroys every section `ColosseumStands` holds and empties it. */
	void DestroyColosseumStands();

	/** See `OpenGround`. Destroyed by `Build` for any floor without an open edge, and by the floor's own end. */
	UPROPERTY()
	TObjectPtr<ACataclysmOpenGround> PastTheGround;

	/** `Build`'s Nexus room: the three sections and the five seals. */
	bool BuildTheNexusRoom();

	/** See `Seals`. Destroyed and emptied by `Build`, and by the floor's own end, as the gates are. */
	TArray<TWeakObjectPtr<ACataclysmNexusSeal>> NexusSeals;

	/** Destroys every seal `NexusSeals` holds and empties it. */
	void DestroyNexusSeals();

	/** Takes every piece off the walls, and lays them again on the blocks that stand now. */
	void ClearTheWallTops();
	void LayTheWallTops();

	/** The project's lit stone, which the Nexus room's floor and wall are drawn with, each in its own colour. */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> NexusStone;

	/** The telegraph markers' unlit material, which the Nexus room's lines are drawn with. */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> NexusLinePaint;

	/** Draws the graveyard's arch, steps and bier; `Build` hides them first on every floor. */
	void DressTheGraveyard();
	void HideTheGraveyardDressing();

	UPROPERTY()
	TObjectPtr<UFXSystemComponent> DoorwayGlow;

	UPROPERTY()
	TObjectPtr<UStaticMesh> BierFallbackMesh;

	FTimerHandle DoorwayGlowTimer;

	/** See `IsMausoleumDoorwayAskedToBeLit`. */
	bool bDoorwayAskedToBeLit = false;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
};
