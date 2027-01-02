// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmCommanderOrders.h"

#include "Math/RandomStream.h"

TArray<FVector2D> FCataclysmCommanderOrders::ShellPlaces(const FCataclysmCommanderGround& Ground, const FVector2D& Commander, const FVector2D& Player)
{
	// DOWN THE FIELD when he stands on the player's own place.
	const FVector2D Away = (Player - Commander).IsNearlyZero(1.0) ? FVector2D(-1.0, 0.0) : (Player - Commander).GetSafeNormal();
	TArray<FVector2D> Places;
	for (int32 Shell = 0; Shell < Shells; ++Shell)
	{
		const FVector2D Place = Player + Away * (Shell * ShellsApartCm);
		// THE FIRST ALWAYS: it falls where the player stands.
		if (Shell > 0 && !Ground.Holds(Place))
		{
			break;
		}
		Places.Add(Place);
	}
	return Places;
}

TArray<double> FCataclysmCommanderOrders::ShieldPlaces(const FCataclysmCommanderGround& Ground, int32 Strip)
{
	TArray<double> Places;
	const double ApartCm = (Ground.StripWideCm() - 2.0 * OuterShieldInsideCm) / (ShieldsInTheLine - 1);
	for (int32 Shield = 0; Shield < ShieldsInTheLine; ++Shield)
	{
		Places.Add(Ground.MiddleOf(Strip) + (Shield - 0.5 * (ShieldsInTheLine - 1)) * ApartCm);
	}
	return Places;
}

bool FCataclysmCommanderOrders::LineTouches(const TArray<FVector2D>& Living, float ShieldRadiusCm, const FVector2D& Body, float BodyRadiusCm)
{
	const double Aside = ShieldRadiusCm + BodyRadiusCm;
	return Living.ContainsByPredicate([&](const FVector2D& Shield)
	{
		return FMath::Abs(Body.Y - Shield.Y) < Aside && FMath::Abs(Body.X - Shield.X) < Aside + ShieldReachesCm;
	});
}

TArray<int32> FCataclysmCommanderOrders::OrderOfTheStrips(FRandomStream& Draws, const TArray<int32>& Last)
{
	TArray<TArray<int32>> Orders = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
	Orders.Remove(Last);
	return Orders[Draws.RandRange(0, Orders.Num() - 1)];
}

FVector2D FCataclysmCommanderOrders::PlaceBehindHisMen(const FCataclysmCommanderGround& Ground, const FVector2D& Commander, const FVector2D& Player, const TArray<FVector2D>& Squads)
{
	if (Squads.IsEmpty())
	{
		return Commander;
	}
	FVector2D Nearest = Squads[0];
	for (const FVector2D& Squad : Squads)
	{
		if (FVector2D::DistSquared(Squad, Commander) < FVector2D::DistSquared(Nearest, Commander))
		{
			Nearest = Squad;
		}
	}
	const FVector2D Away = (Nearest - Player).IsNearlyZero(1.0) ? FVector2D(1.0, 0.0) : (Nearest - Player).GetSafeNormal();
	return Ground.HeldInside(Nearest + Away * BehindHisSquadCm, KeepsFromTheEdgeCm);
}
