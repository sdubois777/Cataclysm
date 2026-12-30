// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmTerrain.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMeshComponent;
class USceneComponent;
class ACataclysmGroundLook;

/**
 * What kind of terrain a skill left, as written in the sheet.
 *
 * THE CLOSED LIST `TERRAIN_KINDS` IN `tools/generate_datatables.py` HOLDS, and
 * this enum must agree with it. When the shape list and the generator disagreed
 * before, on issue #621, the consequence was silent: a row naming the missing
 * value read as None, was granted a placeholder that did nothing, and filled its
 * slot for as long as nobody ran the full automation suite.
 */
UENUM(BlueprintType)
enum class ECataclysmTerrainKind : uint8
{
	/** Nothing. A row that named a kind this build does not know. */
	None		UMETA(DisplayName = "None"),

	/**
	 * A hole in the floor. Knocks down whatever falls into it.
	 *
	 * Break the World: "What is left is a broken bowl for 12 seconds: anything
	 * inside must climb to leave, and anything that falls back in is knocked
	 * down again." Crater: "anything inside has to climb out: enemies in the pit
	 * cannot charge or leap."
	 */
	Pit			UMETA(DisplayName = "Pit"),

	/**
	 * A ridge of rock that blocks movement and projectiles.
	 *
	 * Upthrust: "drive a ridge of broken rock up out of the ground along a 10
	 * meter line. The ridge blocks movement and projectiles for 8 seconds."
	 *
	 * THE ONLY KIND THAT IS GEOMETRY RATHER THAN A ZONE. The other three change
	 * what happens to whoever stands in them and let everything walk through.
	 */
	Wall		UMETA(DisplayName = "Wall"),

	/**
	 * A crack that knocks down the next creature to cross it, once.
	 *
	 * Groundbreaker: "every blow you land cracks the ground beneath what it
	 * hits, leaving a fissure that knocks down the next enemy to cross it."
	 */
	Fissure		UMETA(DisplayName = "Fissure"),

	/**
	 * Standing spears that pin whatever walks into them.
	 *
	 * Thicket: "The spears stand for 12 seconds afterward, and anything that
	 * walks into them is pinned as well."
	 */
	Thicket		UMETA(DisplayName = "Thicket"),
};

/**
 * Persistent geometry a skill leaves behind, which changes where a fight can
 * happen.
 *
 * DISTINCT FROM `ACataclysmGroundZone`, AND THE PARAMETER HEADER SAYS SO: that is
 * a damage patch and this decides where "there" is. One burns you for standing
 * in it; this one holds you, floors you, or stops you walking through at all.
 * They are separate actors because they share almost nothing: a ground zone
 * refuses to do anything at all when its damage is zero, and terrain deals no
 * damage by design -- not one of the five rows that states `Terrain` states a
 * figure for it to deal.
 *
 * FOUR KINDS AND ONLY ONE OF THEM IS GEOMETRY. Pit, Fissure and Thicket are
 * swept zones that do something to whoever is standing in them, and reuse the
 * pin and the knockdown that `UCataclysmSkillEffects` already carries. A Wall is
 * a solid thing in the world with collision, built the way
 * `ACataclysmDungeonFloor` builds its walls.
 *
 * IT IS A CAPSULE, NOT A CIRCLE, for the reason the ground zone is one: a wall
 * has a length and a pit has a radius, and a circle is the case where the two
 * ends are the same point. `TerrainSize` is documented as "radius for a pit,
 * fissure or thicket, length for a wall", so the sheet already draws that line.
 *
 * WHAT IT DELIBERATELY DOES NOT DO. Break the World and Crater both say a
 * creature inside "must climb to leave", and nothing here makes leaving cost
 * anything: a pit knocks down whatever falls in and does not slow anyone
 * climbing out. This said the project had no route for a movement cost, and
 * that stopped being true (issue #1698): a creature's walk is
 * `DesignedWalkSpeedCmPerSecond * SpeedMultiplier()` on
 * `ACataclysmEnemyCharacter`, which Cripple lowers, and the player's
 * `MovementSpeed` attribute is moved by a status effect row's `MovesStat`.
 * Both routes exist and nothing here calls either; wiring a climb cost is
 * a choice not yet made, not a missing mechanism.
 */
UCLASS()
class CATACLYSM_API ACataclysmTerrain : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmTerrain();

	/**
	 * Read a kind out of the sheet's own word for it.
	 *
	 * @return the kind, or None for an empty or unknown cell
	 */
	static ECataclysmTerrainKind KindFromCell(const FString& Cell);

	/**
	 * Put terrain in the world along a segment.
	 *
	 * ON THE FLOOR, WHATEVER HEIGHT IT IS HANDED. Issue #2878. The actor is moved
	 * straight down (or up) onto the walking surface under `Start`, found by
	 * `CataclysmEffectPlacement::FloorSurfaceUnder`, and the far end keeps its
	 * offset from it, so a wall's base is on the floor and its top a wall's
	 * height above it. With no floor under `Start` -- a test world that builds
	 * none, a point over the void -- it is left at `Start`.
	 *
	 * @param Owner      whose skill left it. It never affects that side
	 * @param Kind       which of the four
	 * @param Start      the near end; a round kind puts both ends here. Every
	 *                   caller hands a capsule centre
	 * @param End        the far end
	 * @param SizeCm     radius for a pit, fissure or thicket; ignored for a wall,
	 *                   whose length is the distance from Start to End
	 * @param Duration   seconds before it goes away
	 * @param HoldSeconds how long a pin or a knockdown it applies lasts
	 * @return the terrain, or null if any of the numbers is not positive
	 */
	static ACataclysmTerrain* Spawn(AActor* Owner, ECataclysmTerrainKind Kind,
									const FVector& Start, const FVector& End,
									float SizeCm, float Duration,
									float HoldSeconds);

	/**
	 * Raise a wall as a ring round `Centre` instead of along a line: Upthrust's skill enchantment (DEM-HAM-S-2, accepted
	 * by the coordinating session 2026-12-13), "Upthrust raises a 5 meter ring of rock around you instead of a line".
	 *
	 * SIXTEEN STRAIGHT PIECES WITH NO GAP (Q9), each a chord of the circle, all on this one actor and gone with it.
	 *
	 * IT HOLDS THE ENEMY SIDE ONLY (ruled 2026-12-13, after the building session found that every leap, blink and charge
	 * is a sweep that stops at a wall). Its raiser, and every creature on the raiser's side standing when it rises,
	 * passes through it by walking and by every movement skill: each one's moving body ignores it
	 * (`UPrimitiveComponent::IgnoreActorWhenMoving`) for the ring's life. A projectile whose firer is its raiser or on
	 * the raiser's side passes through it too (`LetsThrough`, asked by `ACataclysmProjectile::TraceStep`). An enemy and
	 * an enemy's projectile are stopped by it, as by any wall.
	 *
	 * @param Owner         who raised it
	 * @param Centre        the middle of the ring, put on the floor as `Spawn` puts a wall's near end
	 * @param RingRadiusCm  the ring's radius to the middle of its thickness
	 * @param Duration      seconds before it goes away
	 * @param HoldSeconds   as `Spawn`'s
	 * @return the ring, or null if any of the numbers is not positive
	 */
	static ACataclysmTerrain* SpawnWallRing(AActor* Owner, const FVector& Centre, float RingRadiusCm, float Duration,
											float HoldSeconds, float ArcDegrees = 360.0f,
											const FVector& Facing = FVector::ForwardVector);

	/** The ring's radius in centimetres, nought for every terrain that is not a ring of wall. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Terrain")
	float RingRadiusCm = 0.0f;

	/** How many straight pieces a ring of wall is built of (Q9). */
	static constexpr int32 WallRingPieces = 16;

	/**
	 * How much of the circle a ring of wall stands on, in degrees: 360 for a whole ring. Below 360 (`SpawnWallRing`'s
	 * `ArcDegrees`, Shield Wall's half ring, WAR-SHD-S-3, 2026-12-19) only the pieces of a whole ring within the arc are
	 * raised, its middle facing `RingFacing`; such a part of a ring LETS NOBODY THROUGH and cuts the navigation mesh, as
	 * a wall along a line does, since it is open behind and shuts nobody in. Read by tests.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Terrain")
	float RingArcDegrees = 360.0f;

	/** The way the middle of a part of a ring faces, along the floor, unit length. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Terrain")
	FVector RingFacing = FVector::ForwardVector;

	/** Whether this ring of wall stands on the whole circle. */
	bool IsWholeRing() const { return RingArcDegrees >= 360.0f - KINDA_SMALL_NUMBER; }

	/** How many pieces a ring of wall is raised as: `WallRingPieces` for a whole ring, those of its arc otherwise. */
	int32 PiecesInTheArc() const;

	/**
	 * For a part of a ring that shelters (WAR-SHD-S-3): whether a defender at `DefenderAt` stands inside the bend, within
	 * its radius of its middle along the floor, and a blow from `AttackerAt`, outside that radius, crosses the bend on
	 * its way: the point where the line from the defender to the attacker leaves the circle lies within the arc. A
	 * judgement of the building session: "behind it" for a bent wall is inside its bend.
	 */
	bool SheltersInsideTheBend(const FVector& DefenderAt, const FVector& AttackerAt) const;

	/** How many pieces this wall stands as: one for a wall along a line, `WallRingPieces` for a ring. Read by tests. */
	int32 WallPieces() const;

	/** What a wall's blocks are drawn in: see `WearTheFloorsStone`. Read by tests. */
	UMaterialInterface* WallMaterial() const;

	/** The colour of a wall raised where there is no floor whose stone it could wear: a dark, worn grey. A judgement. */
	static FLinearColor WallColourWithoutAFloor();

	/**
	 * Whether `Who` passes through this terrain: true only for a ring of wall and only for its raiser or a creature on
	 * its raiser's side (`UCataclysmTargeting::IsFriendlyTo`). See `SpawnWallRing`.
	 */
	bool LetsThrough(const AActor* Who) const;

	/** Every ring of wall in `World` that `Who` passes through, so a trace on `Who`'s behalf can ignore them. */
	static TArray<AActor*> RingsThatLetThrough(const UWorld* World, const AActor* Who);

	/**
	 * Draw it as this skill's broken ground in place of the flat disc or the bare blocks, with what bursts out as it opens. The owner's
	 * rule of 2026-12-22. ONLY THE LOOK: what it stops, trips and holds is unchanged. Nothing happens for a skill without a look.
	 * What bursts out runs at least `BlowReachCm` far, as wide as the blow that broke the ground strikes. Nought: as far as the ground breaks.
	 * And no farther than that when `bOnlyAsFarAsTheBlow`: Black Star halves the blow and not the ground.
	 */
	void WearTheLookOf(FName SkillRow, FName DamageType, float BlowReachCm = 0.0f, bool bOnlyAsFarAsTheBlow = false);
	const TArray<TWeakObjectPtr<ACataclysmGroundLook>>& LooksWorn() const { return Looks; }

	/**
	 * FROM NOW ON WHAT STOPS IN THIS WALL STAYS SEEN IN IT, as this skill's look at the moment `Stuck`, until the wall ends. ONLY THE LOOK: what
	 * the wall stops is unchanged. Nothing is shown for a skill with no such look.
	 *
	 * @param SeenToCm  how high the wall is drawn, over its foot. Its blocks stand higher, and a shot that met them there sticks in its top.
	 */
	void HoldWhatSticksFor(FName SkillRow, FName DamageType, float SeenToCm);
	/** A shot stopped here, on its way from there. It is seen in the middle of the wall's thickness, where the drawn wall stands. */
	void LetItStick(const FVector& At, const FVector& CameFrom);
	/** One wall holds no more; the one that has been in it longest goes for the next. */
	static constexpr int32 MostThatStick = 12;
	int32 HowManyStick() const { return StuckInIt.Num(); }

	/**
	 * Move each of these bodies out of this wall, to come down beside it. NOBODY THROWN UP BY A RIDGE LANDS ON TOP OF IT, ruled
	 * 2026-12-23: the blow throws a body up and the ridge then rises under it, so it came down on the ridge and stood there.
	 *
	 * ON THE SIDE WHERE IT STOOD, and exactly on the line on the nearer free side. Where a wall of the room, a pillar or the edge of
	 * the floor is in the way, the nearest free place along the ridge on that side, and then the other side; never inside or behind
	 * such a wall. With no free place at all it stays where it is. At the height it has, so it still falls.
	 *
	 * @return how many were moved: nought for terrain that is not a wall and for bodies that are not over it
	 */
	int32 SetBesideTheWall(TConstArrayView<TWeakObjectPtr<AActor>> Thrown) const;

	/**
	 * Whether this actor is standing in any terrain of this kind right now.
	 *
	 * WHAT ASKS FOR IT. Crater: "enemies in the pit cannot charge or leap." So a
	 * charge and a leap both have to be able to ask, and neither of them holds a
	 * pointer to anything that would know.
	 *
	 * IT WALKS THE LEVEL'S TERRAIN RATHER THAN KEEPING A REGISTRY, because the
	 * count is tiny -- five rows in the whole sheet leave any, and a fissure is
	 * spent by the first creature to cross it -- and a registry would need
	 * sweeping for actors that were destroyed.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Terrain")
	static bool IsStandingIn(const AActor* Actor, ECataclysmTerrainKind Kind);

	/**
	 * Whether this actor stands in a pit that keeps it from charging or leaping: one that an enemy of its own opened. "ENEMIES
	 * in the grave cannot charge or leap" (Open Grave, Crater), so whoever opened a pit, and its side, move out of it as
	 * they like (2026-12-23). A pit whose raiser is gone holds everybody.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Terrain")
	static bool IsHeldInAPit(const AActor* Actor);

	/** Which of the four this is. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Terrain")
	ECataclysmTerrainKind Kind = ECataclysmTerrainKind::None;

	/** How wide it is, in centimetres. Its radius when round, half its width when long. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Terrain")
	float RadiusCm = 0.0f;

	/**
	 * The far end, in world space. Equal to the actor's own location when round.
	 *
	 * The near end is the actor's own location, so terrain is where it says it is
	 * in the outliner and its two ends cannot disagree. The same rule
	 * `ACataclysmGroundZone` follows.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Terrain")
	FVector FarEnd = FVector::ZeroVector;

	/** Seconds a pin or a knockdown from this terrain lasts on its target. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Terrain")
	float HoldSeconds = 0.0f;

	/** How many times it has swept. Read by tests; there is nothing else to see. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Terrain")
	int32 TicksElapsed = 0;

	/** How many creatures the last sweep held. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Terrain")
	int32 LastSweepCount = 0;

	/**
	 * The flat strip a crack is drawn as, or null before the constructor ran. Shown only for a fissure whose two ends
	 * differ, which is Groundbreaker's crack (DEM-HAM-P-3, accepted by the coordinating session 2026-12-12: "drawn as a
	 * crack, a stretched or line-shaped marker the player can see along its length"); hidden for every other terrain.
	 * Read by tests.
	 */
	const UStaticMeshComponent* CrackDrawing() const;

	/**
	 * The flat disc a round fissure is drawn as, or null before the constructor ran. Shown only for a fissure whose two
	 * ends are one point, which is Groundbreaker's patch without its enchantment (the coordinating session,
	 * 2026-12-12: "draw Groundbreaker's round fissures too, as a flat disc of their radius with the same material"),
	 * and under every pit and thicket, whose ends are always one point (the owner, 2026-12-12: "yes, draw them");
	 * hidden for a crack and a wall. Read by tests.
	 */
	const UStaticMeshComponent* DiscDrawing() const;

	/** The colour of a fissure's drawing, a crack's or a disc's: a dark ember red, so it reads against the floor. */
	static FLinearColor CrackColour();

	/**
	 * The colour `Kind` is drawn in: a fissure's `CrackColour`, a pit's indigo (`4A3B8C`) and a thicket's sea green
	 * (`2E8B57`), each far from the others and from the attack telegraphs' red. The pit's and the thicket's were ruled by
	 * the coordinating session 2026-12-12 under the owner's delegation, as placeholders open to the owner. Black for a
	 * kind that is not drawn flat.
	 */
	static FLinearColor ColourOf(ECataclysmTerrainKind Kind);

	/** Whether `Kind` is drawn on the floor as a flat shape of its area: a fissure, a pit and a thicket. A wall is
	 *  drawn by its own geometry. */
	static bool IsDrawnFlat(ECataclysmTerrainKind Kind);

	/** How thick the drawn strip is, and how far its underside sits above the floor, so it does not flicker in it. */
	static constexpr float CrackDrawnThicknessCm = 4.0f;
	static constexpr float CrackDrawnLiftCm = 2.0f;

	/** Seconds between one sweep of who is standing in it and the next. */
	static constexpr float TickSeconds = 0.5f;

	/**
	 * How long a pin or a knockdown lasts when the row states none.
	 *
	 * ONLY A FISSURE NEEDS IT. Groundbreaker states `Terrain=Fissure` and no
	 * `ForcedMovementDuration`, because the duration it does state belongs to the
	 * self buff. Thicket, Break the World and Crater all state one.
	 *
	 * TWO SECONDS IS THE SHORTER OF THE TWO LENGTHS THE DESIGN NAMES for an
	 * Ultimate that knocks down for longer than every stun: 2 seconds, and
	 * Worldbreaker's 3 (section VI of `docs/Cataclysm_GDD_v2.md`). A fissure is
	 * a Support skill's leftover rather than an Ultimate, so it takes the
	 * shorter.
	 */
	static constexpr float DefaultHoldSeconds = 2.0f;

	/**
	 * Hold everything standing in it now. Called on a timer, and by tests.
	 *
	 * A WALL DOES NOTHING HERE and has no timer at all. It stops things by being
	 * solid, which needs no sweep.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Terrain")
	void Sweep();

	// ----------------------------------------------------------------------
	// A wall that shelters what stands behind it. The War weapon skills' slice WS4d (issue #2972, the WS4 plan's P13):
	// the War Shield's Shield Wall, "reduces incoming damage from the front by 50% for all allies behind it", with the
	// owner's ruling of 2026-11-28 that minions are allies and that the player behind it is sheltered too.
	// ----------------------------------------------------------------------

	/**
	 * Make this wall shelter whoever stands behind it, for as long as it stands. Called once, by the self buff that
	 * raised it (`UCataclysmSelfBuffSkill::RaiseItsWall`). Nothing for a kind that is not a wall, a front of no length or
	 * a share of nought or less.
	 *
	 * @param Front        the way the wall faces: from its sheltered side toward its front, along the floor. The
	 *                     raising buff's aim
	 * @param LessPercent  how much less damage a sheltered defender takes from a blow from the front, below 100
	 * @param DepthCm      how far behind the wall's line the shelter reaches
	 */
	void ShelterBehind(const FVector& Front, float LessPercent, float DepthCm);

	/** How much less damage this wall's shelter lets through, in percent; nought for a wall that shelters nobody. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Terrain")
	float ShelterLessPercent = 0.0f;

	/** The way a sheltering wall faces, along the floor, unit length; zero for one that shelters nobody. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Terrain")
	FVector ShelterFront = FVector::ZeroVector;

	/** How far behind its line a sheltering wall reaches, in centimetres. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Terrain")
	float ShelterDepthCm = 0.0f;

	/**
	 * Whether this wall shelters `Defender` from a blow struck from `AttackerAt`. HOW "BEHIND" AND "FROM THE FRONT" ARE
	 * DECIDED, the slice's judgements, all measured along the floor from the middle of the wall's line:
	 *   - `Defender` is the wall's owner or friendly to it (`UCataclysmTargeting::IsFriendlyTo`, which a player's
	 *     minions are);
	 *   - BEHIND: `Defender` stands on the sheltered side of the line (its distance along `ShelterFront` below nought),
	 *     no further than `ShelterDepthCm` behind it, and within the wall's length to either side of its middle;
	 *   - FROM THE FRONT: `AttackerAt` lies on the far side of the line (its distance along `ShelterFront` above nought),
	 *     wherever along it. A blow from behind the line, or from level with it, is not sheltered.
	 */
	bool Shelters(const AActor* Defender, const FVector& AttackerAt) const;

	/**
	 * How much less damage `Defender` takes from a blow struck from `AttackerAt`, from the sheltering walls standing in
	 * its world: the largest of the walls that shelter it, never their sum (a judgement: two shields are not twice the
	 * cover). Nought with none. Asked by `UCataclysmVitalAttributeSet` for every blow that is not a tick, the one place
	 * with both characters in hand, and applied at step 6a4 of the damage calculation.
	 */
	static float ShelterLessPercentFor(const AActor* Defender, const FVector& AttackerAt);

protected:
	virtual void BeginPlay() override;

	/** Takes a sheltering wall out of `ShelteringWalls`, however it ends. */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/**
	 * An empty root so the actor has a position at all.
	 *
	 * NOT DECORATION, and `ACataclysmGroundZone` carries the same comment for the
	 * same reason: an actor whose components are all non-scene components has no
	 * root, and an actor with no root reports its location as the world origin
	 * however it was spawned.
	 */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Terrain")
	TObjectPtr<USceneComponent> Anchor;

	/**
	 * The solid part, and a Wall is the only kind that has one.
	 *
	 * BUILT THE WAY `ACataclysmDungeonFloor` BUILDS ITS WALLS, including both
	 * traps its comments record: the component must be `Movable` or its geometry
	 * stays at the world origin while the actor reports its real position, and
	 * `SetCanEverAffectNavigation(true)` is required because the default is false
	 * and a solid wall is otherwise invisible to pathfinding.
	 */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Terrain")
	TObjectPtr<UInstancedStaticMeshComponent> Blocks;

	/**
	 * A WALL A SKILL RAISES LOOKS LIKE A WALL OF THE DUNGEON, which is what the cube was chosen for: it wears the stone
	 * of the floor's walls (`ACataclysmDungeonFloor::WallStoneIn`). Where there is no floor it stays the painted cube the
	 * constructor made it, in `WallColourWithoutAFloor`. Until 2026-12-30 it wore the cube's own material, the engine's
	 * grey checker, as the pillars of a rule did (the owner, 2026-12-26: "Some sections of wall aren't being painted with
	 * the texture"). A skill with a look of its own draws that over it (`WearTheLookOf`).
	 */
	void WearTheFloorsStone();

	/**
	 * The drawn part of a crack: the engine's cube squashed into a flat strip, in the telegraph markers' unlit material,
	 * as `ACataclysmDeviceWire` draws its line. No collision and no navigation: it is a drawing, and the fissure's
	 * sweep is what trips enemies. Hidden unless `DrawCrack` shows it.
	 */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Terrain")
	TObjectPtr<UStaticMeshComponent> Crack;

	/**
	 * The drawn part of a round fissure: the engine's cylinder squashed into a flat disc of the fissure's radius, in the
	 * same material as `Crack`, with no collision and no navigation. Hidden unless `DrawCrack` shows it.
	 */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Terrain")
	TObjectPtr<UStaticMeshComponent> Disc;

	/** The telegraph markers' material, found in the constructor; null where the project's content is missing. */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> CrackMaterial;

private:
	/** Raise the blocking geometry a Wall is made of. Does nothing for the rest. */
	void BuildWall();

	/** Whether there was a floor under the near end when it was left: every dungeon, and no test world without geometry. */
	bool bOnAFloor = false;

	/** What this terrain is drawn as when its skill has a look of its own, closed when it ends. See `WearTheLookOf`. */
	TArray<TWeakObjectPtr<ACataclysmGroundLook>> Looks;

	/** What stuck in it, the oldest first, and as whose look. See `HoldWhatSticksFor`. */
	TArray<TArray<TWeakObjectPtr<UObject>>> StuckInIt;
	FName SticksForRow;
	FName SticksAsType;
	float SticksUpToCm = 0.0f;
	/** And what stands on it, `Open`'s looks of the same skill: a wood of spears. */
	TArray<TWeakObjectPtr<UObject>> StandingLooks;

	/** `BuildWall` for a ring: `WallRingPieces` chords of a circle of `RingRadiusCm` round the actor. */
	void BuildWallRing();

	/** Let the raiser and every creature on its side pass through this ring while it stands. See `SpawnWallRing`. */
	void LetItsSideThrough();

	/** The moving bodies told to ignore this ring, told to stop ignoring it when it goes. */
	TArray<TWeakObjectPtr<UPrimitiveComponent>> BodiesLetThrough;

	/**
	 * Show `Crack` along a fissure, pit or thicket whose ends differ, or `Disc` under one whose ends are one point,
	 * covering the whole of its area either way. Does nothing for a wall or an unknown kind.
	 */
	void DrawCrack();

	/** Paint a drawing in the telegraph markers' material, in `ColourOf` this terrain's kind, drawn whole, and show it. */
	void PaintAndShow(UStaticMeshComponent* Drawing);

	/**
	 * Who was standing in it at the end of the last sweep.
	 *
	 * WHAT IT IS FOR. A pit knocks down "anything that FALLS BACK IN", not
	 * anything standing in it, so a creature already inside must not be floored
	 * twice a second for the whole twelve. Comparing this sweep against the last
	 * is what makes "entered" a question with an answer.
	 *
	 * NOT A `UPROPERTY`, because Unreal Header Tool refuses a container of weak
	 * pointers as a Blueprint type and a weak pointer needs no garbage collection
	 * tracking of its own.
	 */
	TArray<TWeakObjectPtr<AActor>> InsideLastSweep;

	/** Its lifetime is SetLifeSpan; only the sweep needs a timer of its own. */
	FTimerHandle SweepTimer;

	/**
	 * Every wall that shelters, in every world, so a blow asks a handful rather than walking the level's actors. A wall
	 * joins in `ShelterBehind` and leaves in `EndPlay`; a gone entry is dropped when next asked. Not a `UPROPERTY`, for
	 * the reason `InsideLastSweep` is not, and as `ACataclysmGroundZone::PullZones` is kept.
	 */
	static TArray<TWeakObjectPtr<ACataclysmTerrain>> ShelteringWalls;
};
