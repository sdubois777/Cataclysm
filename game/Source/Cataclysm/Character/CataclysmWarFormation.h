// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmFloorPopulation.h"

struct FCataclysmFloorPlan;

/**
 * How a War squad's formation is laid out: a line, the line closed up, or a column where the closed-up line does not
 * fit (the coordinating session's ruling 7 of 2026-12-13).
 */
enum class ECataclysmWarFormationShape : uint8
{
	Line,
	ClosedLine,
	Column,
};

/** One member's place in its squad's formation. */
struct FCataclysmWarFormationSlot
{
	/** Which kind of member: a Shieldbearer, an Archer, a Gunner, a Legionary, a Diver, or the Centurion leading. */
	ECataclysmDungeonCreature Kind = ECataclysmDungeonCreature::Shieldbearer;

	/** Which of its kind, in the order the squad's living members of that kind are sorted. */
	int32 IndexInKind = 0;

	/** From the shield line's centre, in cm: X toward the target, Y to the line's right. */
	FVector2D OffsetCm = FVector2D::ZeroVector;
};

/** Every living member's place, and the shape they make. Empty when the squad is in no formation. */
struct FCataclysmWarFormation
{
	ECataclysmWarFormationShape Shape = ECataclysmWarFormationShape::Line;
	TArray<FCataclysmWarFormationSlot> Slots;

	/** The place of the `IndexInKind`th of `Kind`; false when it has none. */
	bool PlaceOf(ECataclysmDungeonCreature Kind, int32 IndexInKind, FVector2D& OutOffsetCm) const;
};

/**
 * THE RULES OF A WAR SQUAD'S FORMATION, slice S3a of the War creature squads plan (`docs/Proposal_War_Creatures.md`,
 * "The formation"). Every figure here is a prototype figure the coordinating session ruled on 2026-12-13 under the
 * owner's delegation of unstated numbers, and every one is labelled a judgement in `docs/DECISIONS.md`.
 *
 * WHAT THE GENRE SETTLES (read 2026-12-13; the sources are named in `docs/DECISIONS.md`): a group moves at its slowest
 * member's pace, each member keeps a place set relative to the formation's facing, and a formation closes up first at
 * a narrow passage (Dave Pottinger's "Implementing Coordinated Movement", 1999, on Age of Empires). Everything else
 * here, every figure included, is this game's own judgement.
 *
 * PURE: nothing here reads a world. `ACataclysmWarCreatureCharacter` holds a squad's state and asks these.
 */
struct CATACLYSM_API FCataclysmWarFormationRules
{
	/** Ruling 1: Shieldbearers 1.5 m apart, centre to centre. Every other spacing in a Line is the same. */
	static constexpr float ShieldSpacingCm = 150.0f;

	/** Ruling 2: the ranged rank, the Gunner at its centre and the Archers beside it, 2.5 m behind the shield line. */
	static constexpr float RangedRankBehindCm = 250.0f;

	/** Ruling 2 and its answer Q2: the leader stands one rank behind the ranged rank, at the line's centre. */
	static constexpr float LeaderRankBehindCm = 500.0f;

	/** Ruling 4: a member further than this from its place walks back to it; one within it stands and faces. */
	static constexpr float DriftBeforeWalkingBackCm = 100.0f;

	/** Ruling 4: the line turns to face its target at no more than this. */
	static constexpr float TurnDegreesPerSecond = 90.0f;

	/** Ruling 7: where the line does not fit, every spacing closes to a capsule's width plus this. */
	static constexpr float ClosedUpGapCm = 20.0f;

	/** Ruling 8: after its leader dies, no member of the squad starts an attack for this long. */
	static constexpr float LeaderFallPauseSeconds = 2.0f;

	/**
	 * A squad's formation is stepped at most this often: once per thinking pass of its brain, which thinks four times
	 * a second. The coordinating session, 2026-12-13: the grid walk once per squad per pass, on the leader.
	 */
	static constexpr float StepEverySeconds = 0.25f;

	/**
	 * Ruling 5: a target "stands still in front of the line" while it is on the line's front side within this of the
	 * squad's centre point (the coordinating session's reading, 2026-12-13) ...
	 */
	static constexpr float StandingStillReachCm = 800.0f;

	/** ... has moved less than this from where its standing began ... */
	static constexpr float StandingStillMoveCm = 50.0f;

	/** ... for this long. Then the Legionaries and the Diver leave their places (slice S3b). */
	static constexpr float StandingStillSeconds = 2.0f;

	/** The longest step the centre point takes in one go, so a squad that thought last long ago does not jump. */
	static constexpr float LongestAnchorStepSeconds = 1.0f;

	/** Measured across a floor plan in this fraction of a cell, as `ACataclysmDungeonGameMode::CellSeesCell` samples. */
	static constexpr float WidthSampleCells = 0.25f;

	/** The width the free-width measurement answers where it knows no floor: wide enough for any squad. */
	static constexpr float UnlimitedWidthCm = 1.0e6f;

	/**
	 * Every living member's place. `Living` counts the living members by kind, the leader not among them; `bLeader`
	 * gives the leader a place. EMPTY WITH NO SHIELDBEARER (ruling 9 and its answer Q1): the whole squad then fights
	 * as individuals. Line where its whole width at `ShieldSpacingCm` fits in `FreeWidthCm`; else ClosedLine at
	 * `2 x CapsuleRadiusCm + ClosedUpGapCm` where that fits; else Column at that spacing, front to back Shieldbearers,
	 * Legionaries, Gunners, Archers, the leader, Divers (answer Q3).
	 */
	static FCataclysmWarFormation ArrangeWarSquad(const FCataclysmFloorPopulator::FWarSquadShape& Living, bool bLeader,
												  float FreeWidthCm, float CapsuleRadiusCm);

	/** The width the formation's outermost places take, capsules included; zero for an empty formation. */
	static float WidthOf(const FCataclysmWarFormation& Formation, float CapsuleRadiusCm);

	/**
	 * One step of the squad's centre point: its facing turned toward `GoalYawDegrees` by at most `TurnDegreesPerSecond`
	 * times `DtSeconds`, and the point moved toward `Aim` by at most `PaceCmPerSecond` times `DtSeconds`. `DtSeconds`
	 * is held to `LongestAnchorStepSeconds`. The line keeps closing while it turns: a judgement (Pottinger's line
	 * stops to turn; an enemy standing still in sight of the player is not what this game wants).
	 */
	static void StepAnchor(FVector2D& Anchor, float& YawDegrees, const FVector2D& Aim, float GoalYawDegrees,
						   float PaceCmPerSecond, float DtSeconds);

	/**
	 * WHERE THE CENTRE POINT AIMS NEXT ON A FLOOR'S GRID, so it never crosses rock. Positions are in cell space: a
	 * cell `C` spans `[C, C + 1)` on each axis, its middle at `C + 0.5`, as `ACataclysmDungeonGameMode::CellSeesCell`
	 * counts. The goal itself when the straight line to it crosses only floor, sampled every `WidthSampleCells`;
	 * otherwise the middle of the next cell on the shortest walk to the goal's cell (`CataclysmFloorDistancesFrom`);
	 * the anchor itself when no walk reaches the goal. The goal itself when either end is off the floor, where the
	 * grid has nothing to say.
	 */
	static FVector2D AimOnTheGrid(const FCataclysmFloorPlan& Plan, const FVector2D& AnchorCells,
								  const FVector2D& GoalCells);

	/**
	 * WHERE THE CENTRE POINT IS TO END ON GROUND WITH AN OPEN EDGE (`FCataclysmFloorPlan::HasOpenEdge`), in cell space. A squad
	 * holds a swing's reach before its target, on the straight line to it. With a target close behind a trench that place is IN
	 * the trench: the line went there, every place of the formation with it, and the squad stood at the edge for ever. The goal is
	 * then the target's own place, so the squad walks round; on the target's side the line crosses ground and the goal is the
	 * ordinary one again. THE SAME BEHIND A GROUP that stands on walked ground (`FCataclysmFloorPlan::TakenCells`). Unchanged on
	 * every other floor and for a target off the ground. 2027-01-01.
	 */
	static FVector2D GoalOnGround(const FCataclysmFloorPlan& Plan, const FVector2D& GoalCells, const FVector2D& TargetCells);

	/**
	 * A MEMBER'S PLACE, on the same ground as the centre point: the place itself when the line to it from the centre point crosses
	 * only ground on which nothing stands, otherwise the last of that line before the edge or the group, `InsideTheEdgeCells` back
	 * from it, and so never farther from the centre point than the place. Unchanged on every floor without an open edge. 2027-01-01.
	 */
	static FVector2D PlaceOnGround(const FCataclysmFloorPlan& Plan, const FVector2D& AnchorCells, const FVector2D& PlaceCells);
	static constexpr float InsideTheEdgeCells = 0.25f;

	/** Whether the straight line between two cell-space points crosses only floor, sampled every `WidthSampleCells`. */
	static bool LineCrossesOnlyFloor(const FCataclysmFloorPlan& Plan, const FVector2D& FromCells,
									 const FVector2D& ToCells);

	/**
	 * The free floor across `AtCells`, in cells, along `AcrossUnit` both ways, sampled every `WidthSampleCells`, up to
	 * `MaxCells` each way. Zero when `AtCells` is not on the floor.
	 */
	static float FreeWidthAcrossCells(const FCataclysmFloorPlan& Plan, const FVector2D& AtCells,
									  const FVector2D& AcrossUnit, float MaxCells);

	/**
	 * ONE CHECK OF WHETHER THE TARGET STANDS STILL IN FRONT OF THE LINE, made on each step of the formation. True when,
	 * at `NowSeconds`, the target at `Target` has been on the front side of the line (the side its facing `YawDegrees`
	 * points to from `Anchor`), within `StandingStillReachCm` of `Anchor`, and within `StandingStillMoveCm` of
	 * `StillAt` since `StillSinceSeconds`, for at least `StandingStillSeconds`. When any of that fails, the record
	 * starts again. Off the front, or out of reach, it is cleared (`StillSinceSeconds` below zero), so time spent
	 * behind the line never counts; a target that moved is recorded afresh, `StillAt` at `Target` and
	 * `StillSinceSeconds` at `NowSeconds`. A cleared record starts at the next check made in front.
	 */
	static bool UpdateStandingStill(FVector2D& StillAt, double& StillSinceSeconds, const FVector2D& Target,
									const FVector2D& Anchor, float YawDegrees, double NowSeconds);

	/** `Offset` turned by `YawDegrees` about the vertical: X toward the facing, Y to its right. */
	static FVector2D Rotate(const FVector2D& Offset, float YawDegrees);
};

/**
 * THE FIGURES OF A WAR SQUAD'S ORDERS, slice S4a (2026-12-13): the coordinating session's rulings F1 to F6 of that day,
 * under the owner's delegation of unstated numbers. Every figure is a prototype figure and a judgement, to be moved
 * by play; `tools/tests/test_war_squad_orders_figures.py` holds each to its ruling. `docs/Proposal_War_Creatures.md`,
 * "The leader's orders". In S4a the only order is the Volley.
 */
/** A War squad leader's orders (slices S4a and S4b). */
enum class ECataclysmWarOrder : uint8
{
	Volley,
	Advance,
	Hold,
	Focus,
};

struct CATACLYSM_API FCataclysmWarOrderRules
{
	/** F1: the leader calls an order this often, the proposal's "about every eight seconds". */
	static constexpr float OrderIntervalSeconds = 8.0f;

	/** F2: its first order comes this long after the squad forms on a target. */
	static constexpr float FirstOrderSeconds = 3.0f;

	/** F6: an order is called only with its target within this of the leader, Artillery Barrage's reach. */
	static constexpr float OrderReachCm = 2000.0f;

	/** F3: the Volley's one circle, drawn on the floor where the target stood when it was called. */
	static constexpr float VolleyRadiusCm = 400.0f;

	/**
	 * F4: the Volley lands this long after it is called. Derived by Artillery Barrage's rule: twice the time a player
	 * at the base 400 cm a second takes to walk out of the circle from its middle.
	 */
	static constexpr float VolleyWarningSeconds = 2.0f;

	/** F5: each Archer alive when the Volley lands strikes everything in the circle for this many of its own hits. */
	static constexpr float VolleyArcherHits = 1.5f;

	static_assert(VolleyWarningSeconds * 400.0f >= VolleyRadiusCm * 2.0f,
				  "a player at the base walk speed must be able to walk out of the Volley's circle twice over");
	static_assert(VolleyWarningSeconds < OrderIntervalSeconds, "a Volley must land before the next order is called");

	// ---- Slice S4b (2026-12-13): Hold the line and Advance, the coordinating session's rulings F1 to F8 ----------

	/** F1: Hold the line lasts this long, a judgement; Diablo IV's Unstoppable aspect lasts 4 s. */
	static constexpr float HoldSeconds = 4.0f;

	/**
	 * F2: each Shieldbearer's crowd control resistance while it holds: Unyielding's figure, which the existing rules
	 * read as immunity to a stun, a knockdown and a shove alike.
	 */
	static constexpr float HoldCrowdControlResistance = 100.0f;

	/** F3: the Advance's lane runs this far forward of the shield line, a judgement (Wide Swing reaches 2.5 m). */
	static constexpr float AdvanceDepthCm = 300.0f;

	/** F4: and this far past each end of the line, a judgement; the line is `ShieldSpacingCm` between Shieldbearers. */
	static constexpr float AdvanceSideMarginCm = 100.0f;

	/**
	 * F5: the Advance lands this long after it is called. Artillery Barrage's rule gives 0.75 s (the lane's nearest
	 * edge is half its 3 m depth from its middle: twice 150 cm at 400 cm a second); rounded up to 1.0 s, a judgement.
	 */
	static constexpr float AdvanceWarningSeconds = 1.0f;

	/** F6: what is in the lane is pushed this far straight away from the line, the Diver's Wing Flap's 4 m. */
	static constexpr float AdvancePushCm = 400.0f;

	/** F7: and struck once for this many of one Shieldbearer's hits, as an area blow never a critical strike. */
	static constexpr float AdvanceShieldbearerHits = 1.0f;

	/** The formation's centre point steps this far forward when an Advance lands, a judgement: half the push. */
	static constexpr float AdvanceStepCm = 200.0f;

	static_assert(AdvanceWarningSeconds * 400.0f >= AdvanceDepthCm,
				  "a player at the base walk speed must be able to walk out of the lane twice over from its middle");
	static_assert(HoldSeconds < OrderIntervalSeconds, "a hold must end before the next order is called");

	/**
	 * F8: THE ORDERS IN THE ORDER THE LEADER CALLS THEM, Focus last since slice S4c (G7), so a player with no minion
	 * sees the order of slice S4b unchanged. Each call takes the next order here that can act now, and an
	 * order that cannot is passed over at the same call. A judgement; the alternative was choosing by the situation.
	 */
	static constexpr int32 RotationLength = 4;
	static constexpr ECataclysmWarOrder Rotation[RotationLength] = {ECataclysmWarOrder::Volley,
																	 ECataclysmWarOrder::Advance,
																	 ECataclysmWarOrder::Hold,
																	 ECataclysmWarOrder::Focus};

	// ---- Slice S4c (2026-12-13): Focus, the coordinating session's rulings G1 to G7 ----------------------------------

	/**
	 * G4: Focus chooses only a minion within this distance of the formation's centre point: the Archer's arrow range
	 * (`ACataclysmArcherCharacter::ArrowRangeCm`), the shorter of its two ranged kinds' main reaches. A judgement.
	 */
	static constexpr float FocusReachCm = 1000.0f;

	/** G5: the ranged members keep to the focused minion this long, or until it dies. A judgement; Quarry is 12 s. */
	static constexpr float FocusSeconds = 6.0f;

	static_assert(FocusSeconds < OrderIntervalSeconds, "a Focus must end before the next order is called");

	/** G1: which members obey a Focus: the squad's ranged kinds, its Archers and its Gunner. */
	static bool ObeysFocus(ECataclysmDungeonCreature Kind)
	{
		return Kind == ECataclysmDungeonCreature::Archer || Kind == ECataclysmDungeonCreature::Gunner;
	}

	/** How wide an Advance's lane is for `Shieldbearers` in the line: the line's width and `AdvanceSideMarginCm` each side. */
	static float AdvanceLaneWidthCm(int32 Shieldbearers);

	/**
	 * Whether `Point` is in the lane an Advance from a line at `LineAt`, facing `YawDegrees`, `WidthCm` wide, sweeps:
	 * in front of the line by more than nothing and at most `AdvanceDepthCm`, and within half the width either side.
	 */
	static bool InAdvanceLane(const FVector2D& Point, const FVector2D& LineAt, float YawDegrees, float WidthCm);
};
