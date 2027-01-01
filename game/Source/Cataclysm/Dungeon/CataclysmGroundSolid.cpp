// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmGroundSolid.h"

#include "Dungeon/CataclysmFloorPlan.h"

void FCataclysmGroundSolid::BarCells(const FCataclysmFloorPlan& Plan, float RadiusCm, TArray<FIntPoint>& Out) const
{
	constexpr double CellCm = 400.0;
	const double Turned = FMath::DegreesToRadians(static_cast<double>(YawDegrees)), Cos = FMath::Cos(Turned), Sin = FMath::Sin(Turned);
	const double Reach = 0.5 * FMath::Sqrt(Size.X * Size.X + Size.Y * Size.Y) + RadiusCm;
	const FVector2D At(Foot.X + Plan.Width * CellCm * 0.5, Foot.Y + Plan.Height * CellCm * 0.5);
	for (int32 Y = FMath::FloorToInt32((At.Y - Reach) / CellCm); Y <= FMath::FloorToInt32((At.Y + Reach) / CellCm); ++Y)
	{
		for (int32 X = FMath::FloorToInt32((At.X - Reach) / CellCm); X <= FMath::FloorToInt32((At.X + Reach) / CellCm); ++X)
		{
			const FVector2D To((X + 0.5) * CellCm - At.X, (Y + 0.5) * CellCm - At.Y);
			const double AwayX = FMath::Max(0.0, FMath::Abs(To.X * Cos + To.Y * Sin) - 0.5 * Size.X);
			const double AwayY = FMath::Max(0.0, FMath::Abs(To.Y * Cos - To.X * Sin) - 0.5 * Size.Y);
			if (AwayX * AwayX + AwayY * AwayY < static_cast<double>(RadiusCm) * RadiusCm && Plan.IsFloor(FIntPoint(X, Y)))
			{
				Out.AddUnique(FIntPoint(X, Y));
			}
		}
	}
}
