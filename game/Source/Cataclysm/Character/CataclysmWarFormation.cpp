// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmWarFormation.h"
#include "Dungeon/CataclysmFloorPlan.h"

bool FCataclysmWarFormation::PlaceOf(ECataclysmDungeonCreature Kind, int32 IndexInKind, FVector2D& OutOffsetCm) const
{
	for (const FCataclysmWarFormationSlot& Slot : Slots)
	{
		if (Slot.Kind == Kind && Slot.IndexInKind == IndexInKind)
		{
			OutOffsetCm = Slot.OffsetCm;
			return true;
		}
	}
	return false;
}

namespace CataclysmWarFormationLayout
{
	/** The `Index`th place out from a centre: 0, then +1, -1, +2, -2 spacings. */
	float CentreOutCm(int32 Index, float SpacingCm)
	{
		if (Index == 0)
		{
			return 0.0f;
		}
		const int32 Step = (Index + 1) / 2;
		return (Index % 2 == 1 ? 1.0f : -1.0f) * Step * SpacingCm;
	}

	/** The `Index`th place beyond the ends of a row reaching `HalfWidthCm` each way: right end first, then left. */
	float BeyondTheEndsCm(int32 Index, float HalfWidthCm, float SpacingCm)
	{
		const int32 Step = Index / 2 + 1;
		return (Index % 2 == 0 ? 1.0f : -1.0f) * (HalfWidthCm + Step * SpacingCm);
	}

	FCataclysmWarFormation Lined(const FCataclysmFloorPopulator::FWarSquadShape& Living, bool bLeader, float SpacingCm)
	{
		FCataclysmWarFormation Out;
		const float Ranked = -FCataclysmWarFormationRules::RangedRankBehindCm;

		// THE SHIELD LINE, centred on X 0, left to right.
		const float LineHalfCm = (Living.Shieldbearers - 1) * 0.5f * SpacingCm;
		for (int32 Index = 0; Index < Living.Shieldbearers; ++Index)
		{
			Out.Slots.Add({ECataclysmDungeonCreature::Shieldbearer, Index,
						   FVector2D(0.0f, -LineHalfCm + Index * SpacingCm)});
		}

		// THE FLANKERS AT THE LINE'S ENDS, one spacing beyond them, the right end first.
		for (int32 Index = 0; Index < Living.Legionaries; ++Index)
		{
			Out.Slots.Add({ECataclysmDungeonCreature::Legionary, Index,
						   FVector2D(0.0f, BeyondTheEndsCm(Index, LineHalfCm, SpacingCm))});
		}

		// THE RANGED RANK, the Gunner at its centre and the Archers out from it, alternately right and left.
		int32 Ranged = 0;
		float RankRightCm = 0.0f;
		float RankLeftCm = 0.0f;
		const auto AddRanged = [&](ECataclysmDungeonCreature Kind, int32 IndexInKind)
		{
			const float Y = CentreOutCm(Ranged++, SpacingCm);
			RankRightCm = FMath::Max(RankRightCm, Y);
			RankLeftCm = FMath::Min(RankLeftCm, Y);
			Out.Slots.Add({Kind, IndexInKind, FVector2D(Ranked, Y)});
		};
		for (int32 Index = 0; Index < Living.Gunners; ++Index)
		{
			AddRanged(ECataclysmDungeonCreature::Gunner, Index);
		}
		for (int32 Index = 0; Index < Living.Archers; ++Index)
		{
			AddRanged(ECataclysmDungeonCreature::Archer, Index);
		}

		// THE FLANKER HELD BACK, one spacing beyond the ranged rank's right end, then its left.
		for (int32 Index = 0; Index < Living.Divers; ++Index)
		{
			const float Y = Index % 2 == 0 ? RankRightCm + (Index / 2 + 1) * SpacingCm
										   : RankLeftCm - (Index / 2 + 1) * SpacingCm;
			Out.Slots.Add({ECataclysmDungeonCreature::Diver, Index, FVector2D(Ranked, Y)});
		}

		if (bLeader)
		{
			Out.Slots.Add({ECataclysmDungeonCreature::Centurion, 0,
						   FVector2D(-FCataclysmWarFormationRules::LeaderRankBehindCm, 0.0f)});
		}
		return Out;
	}

	FCataclysmWarFormation Columned(const FCataclysmFloorPopulator::FWarSquadShape& Living, bool bLeader,
									float SpacingCm)
	{
		FCataclysmWarFormation Out;
		Out.Shape = ECataclysmWarFormationShape::Column;
		int32 Rank = 0;
		const auto Add = [&](ECataclysmDungeonCreature Kind, int32 Count)
		{
			for (int32 Index = 0; Index < Count; ++Index)
			{
				Out.Slots.Add({Kind, Index, FVector2D(-SpacingCm * Rank++, 0.0f)});
			}
		};
		Add(ECataclysmDungeonCreature::Shieldbearer, Living.Shieldbearers);
		Add(ECataclysmDungeonCreature::Legionary, Living.Legionaries);
		Add(ECataclysmDungeonCreature::Gunner, Living.Gunners);
		Add(ECataclysmDungeonCreature::Archer, Living.Archers);
		Add(ECataclysmDungeonCreature::Centurion, bLeader ? 1 : 0);
		Add(ECataclysmDungeonCreature::Diver, Living.Divers);
		return Out;
	}
}

FCataclysmWarFormation FCataclysmWarFormationRules::ArrangeWarSquad(
	const FCataclysmFloorPopulator::FWarSquadShape& Living, bool bLeader, float FreeWidthCm, float CapsuleRadiusCm)
{
	// NO SHIELDBEARER, NO FORMATION: ruling 9 and its answer Q1, "nobody keeps a place".
	if (Living.Shieldbearers <= 0)
	{
		return FCataclysmWarFormation();
	}

	FCataclysmWarFormation Line = CataclysmWarFormationLayout::Lined(Living, bLeader, ShieldSpacingCm);
	if (WidthOf(Line, CapsuleRadiusCm) <= FreeWidthCm)
	{
		return Line;
	}

	const float ClosedCm = 2.0f * CapsuleRadiusCm + ClosedUpGapCm;
	FCataclysmWarFormation Closed = CataclysmWarFormationLayout::Lined(Living, bLeader, ClosedCm);
	Closed.Shape = ECataclysmWarFormationShape::ClosedLine;
	if (WidthOf(Closed, CapsuleRadiusCm) <= FreeWidthCm)
	{
		return Closed;
	}

	return CataclysmWarFormationLayout::Columned(Living, bLeader, ClosedCm);
}

float FCataclysmWarFormationRules::WidthOf(const FCataclysmWarFormation& Formation, float CapsuleRadiusCm)
{
	if (Formation.Slots.IsEmpty())
	{
		return 0.0f;
	}
	float Left = TNumericLimits<float>::Max();
	float Right = TNumericLimits<float>::Lowest();
	for (const FCataclysmWarFormationSlot& Slot : Formation.Slots)
	{
		Left = FMath::Min(Left, static_cast<float>(Slot.OffsetCm.Y));
		Right = FMath::Max(Right, static_cast<float>(Slot.OffsetCm.Y));
	}
	return Right - Left + 2.0f * CapsuleRadiusCm;
}

void FCataclysmWarFormationRules::StepAnchor(FVector2D& Anchor, float& YawDegrees, const FVector2D& Aim,
											 float GoalYawDegrees, float PaceCmPerSecond, float DtSeconds)
{
	const float Dt = FMath::Clamp(DtSeconds, 0.0f, LongestAnchorStepSeconds);

	const float Turn = FMath::FindDeltaAngleDegrees(YawDegrees, GoalYawDegrees);
	const float MostTurn = TurnDegreesPerSecond * Dt;
	YawDegrees = FRotator::NormalizeAxis(YawDegrees + FMath::Clamp(Turn, -MostTurn, MostTurn));

	const FVector2D ToAim = Aim - Anchor;
	const double Left = ToAim.Size();
	const double MostMove = FMath::Max(0.0f, PaceCmPerSecond) * Dt;
	Anchor = Left <= MostMove ? Aim : Anchor + ToAim / Left * MostMove;
}

bool FCataclysmWarFormationRules::LineCrossesOnlyFloor(const FCataclysmFloorPlan& Plan, const FVector2D& FromCells,
														const FVector2D& ToCells)
{
	const int32 Samples = FMath::Max(1, FMath::CeilToInt(FVector2D::Distance(FromCells, ToCells) / WidthSampleCells));
	for (int32 Step = 0; Step <= Samples; ++Step)
	{
		const FVector2D At = FMath::Lerp(FromCells, ToCells, static_cast<double>(Step) / Samples);
		if (!Plan.IsFloor(FIntPoint(FMath::FloorToInt(At.X), FMath::FloorToInt(At.Y))))
		{
			return false;
		}
	}
	return true;
}

FVector2D FCataclysmWarFormationRules::AimOnTheGrid(const FCataclysmFloorPlan& Plan, const FVector2D& AnchorCells,
													const FVector2D& GoalCells)
{
	const FIntPoint Here(FMath::FloorToInt(AnchorCells.X), FMath::FloorToInt(AnchorCells.Y));
	const FIntPoint There(FMath::FloorToInt(GoalCells.X), FMath::FloorToInt(GoalCells.Y));
	if (!Plan.IsFloor(Here) || !Plan.IsFloor(There) || LineCrossesOnlyFloor(Plan, AnchorCells, GoalCells))
	{
		return GoalCells;
	}

	// THE SHORTEST WALK, the breadth-first search the floor's generator and the Demonic Guide's step share. Worked out
	// afresh on each step: a floor is at most a few thousand cells and a squad steps four times a second.
	const TArray<int32> Distances = CataclysmFloorDistancesFrom(Plan, There);
	const int32 HereIndex = Plan.IndexOf(Here);
	if (!Distances.IsValidIndex(HereIndex) || Distances[HereIndex] < 0)
	{
		return AnchorCells;
	}

	// TO THE MIDDLE OF THE CELL IT STANDS IN FIRST, when it is not already there: a point near a cell's corner that
	// stepped straight at a neighbour's middle could cut through the rock beside it.
	const FVector2D HereMiddle(Here.X + 0.5, Here.Y + 0.5);
	const FIntPoint Steps[4] = {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)};
	for (const FIntPoint& Step : Steps)
	{
		const FIntPoint Next = Here + Step;
		const int32 Index = Plan.IndexOf(Next);
		if (Plan.IsFloor(Next) && Distances.IsValidIndex(Index) && Distances[Index] >= 0
			&& Distances[Index] < Distances[HereIndex])
		{
			const FVector2D NextMiddle(Next.X + 0.5, Next.Y + 0.5);
			return LineCrossesOnlyFloor(Plan, AnchorCells, NextMiddle) ? NextMiddle : HereMiddle;
		}
	}
	return AnchorCells;
}

namespace
{
	/** Walked ground on which nothing stands. A group of a town or a field stands on cells the plan has as ground (`TakenCells`), and nobody of a squad can take a place there. */
	bool IsFreeGroundAt(const FCataclysmFloorPlan& Plan, const FVector2D& At)
	{
		const FIntPoint Cell(FMath::FloorToInt(At.X), FMath::FloorToInt(At.Y));
		return Plan.IsFloor(Cell) && !Plan.TakenCells.Contains(Cell);
	}
}

FVector2D FCataclysmWarFormationRules::GoalOnGround(const FCataclysmFloorPlan& Plan, const FVector2D& GoalCells,
													const FVector2D& TargetCells)
{
	const auto IsFloorAt = [&Plan](const FVector2D& At)
	{
		return Plan.IsFloor(FIntPoint(FMath::FloorToInt(At.X), FMath::FloorToInt(At.Y)));
	};
	return Plan.HasOpenEdge() && !IsFreeGroundAt(Plan, GoalCells) && IsFloorAt(TargetCells) ? TargetCells : GoalCells;
}

FVector2D FCataclysmWarFormationRules::PlaceOnGround(const FCataclysmFloorPlan& Plan, const FVector2D& AnchorCells,
													 const FVector2D& PlaceCells)
{
	const auto IsFloorAt = [&Plan](const FVector2D& At)
	{
		return Plan.IsFloor(FIntPoint(FMath::FloorToInt(At.X), FMath::FloorToInt(At.Y)));
	};
	if (!Plan.HasOpenEdge() || !IsFloorAt(AnchorCells))
	{
		return PlaceCells;
	}
	// THE CENTRE POINT IS NO BODY and may go through a group. While it is in one, the line first has to come out of it.
	bool bOut = IsFreeGroundAt(Plan, AnchorCells);
	const double Length = FVector2D::Distance(AnchorCells, PlaceCells);
	const int32 Samples = FMath::Max(1, FMath::CeilToInt(Length / WidthSampleCells));
	double Reached = 0.0;
	for (int32 Step = 1; Step <= Samples; ++Step)
	{
		// NEVER PAST THE PLACE: the last sample is the place itself.
		const double Share = static_cast<double>(Step) / Samples;
		const FVector2D At = FMath::Lerp(AnchorCells, PlaceCells, Share);
		const bool bFree = IsFreeGroundAt(Plan, At);
		if (!bFree && (bOut || !IsFloorAt(At)))
		{
			return FMath::Lerp(AnchorCells, PlaceCells, FMath::Max(0.0, Reached - InsideTheEdgeCells) / Length);
		}
		bOut = bOut || bFree;
		Reached = Share * Length;
	}
	return PlaceCells;
}

float FCataclysmWarFormationRules::FreeWidthAcrossCells(const FCataclysmFloorPlan& Plan, const FVector2D& AtCells,
														const FVector2D& AcrossUnit, float MaxCells)
{
	const auto IsFloorAt = [&Plan](const FVector2D& At)
	{
		return Plan.IsFloor(FIntPoint(FMath::FloorToInt(At.X), FMath::FloorToInt(At.Y)));
	};
	if (!IsFloorAt(AtCells))
	{
		return 0.0f;
	}
	const FVector2D Across = AcrossUnit.GetSafeNormal();
	float Width = 0.0f;
	for (const float Side : {1.0f, -1.0f})
	{
		float Reached = 0.0f;
		while (Reached + WidthSampleCells <= MaxCells && IsFloorAt(AtCells + Across * Side * (Reached + WidthSampleCells)))
		{
			Reached += WidthSampleCells;
		}
		Width += Reached;
	}
	return Width;
}

bool FCataclysmWarFormationRules::UpdateStandingStill(FVector2D& StillAt, double& StillSinceSeconds,
													   const FVector2D& Target, const FVector2D& Anchor,
													   float YawDegrees, double NowSeconds)
{
	const FVector2D FromAnchor = Target - Anchor;
	const FVector2D Facing = Rotate(FVector2D(1.0, 0.0), YawDegrees);
	const bool bInFront = FVector2D::DotProduct(FromAnchor, Facing) > 0.0
		&& FromAnchor.SizeSquared() <= FMath::Square(StandingStillReachCm);
	const bool bStayed = StillSinceSeconds >= 0.0 && FVector2D::DistSquared(Target, StillAt) < FMath::Square(StandingStillMoveCm);
	if (!bInFront)
	{
		StillSinceSeconds = -1.0;
		return false;
	}
	if (!bStayed)
	{
		StillAt = Target;
		StillSinceSeconds = NowSeconds;
		return false;
	}
	return NowSeconds - StillSinceSeconds >= StandingStillSeconds;
}

float FCataclysmWarOrderRules::AdvanceLaneWidthCm(int32 Shieldbearers)
{
	return FMath::Max(0, Shieldbearers - 1) * FCataclysmWarFormationRules::ShieldSpacingCm + 2.0f * AdvanceSideMarginCm;
}

bool FCataclysmWarOrderRules::InAdvanceLane(const FVector2D& Point, const FVector2D& LineAt, float YawDegrees,
											float WidthCm)
{
	const FVector2D Facing = FCataclysmWarFormationRules::Rotate(FVector2D(1.0, 0.0), YawDegrees);
	const FVector2D Across(-Facing.Y, Facing.X);
	const FVector2D From = Point - LineAt;
	const double Along = FVector2D::DotProduct(From, Facing);
	return Along > 0.0 && Along <= AdvanceDepthCm && FMath::Abs(FVector2D::DotProduct(From, Across)) <= WidthCm * 0.5;
}

FVector2D FCataclysmWarFormationRules::Rotate(const FVector2D& Offset, float YawDegrees)
{
	float Sin = 0.0f;
	float Cos = 1.0f;
	FMath::SinCos(&Sin, &Cos, FMath::DegreesToRadians(YawDegrees));
	return FVector2D(Offset.X * Cos - Offset.Y * Sin, Offset.X * Sin + Offset.Y * Cos);
}
