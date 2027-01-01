// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Dungeon/CataclysmFieldSoil.h"

#if !UE_BUILD_SHIPPING

/** TWENTY-FOUR METRES OF WAR'S BATTLEFIELD, one of each thing, to be looked at and measured (`Cataclysm.FieldStrip`). */
namespace CataclysmFieldStrip
{
	constexpr float SideCm = 2400.0f;
	constexpr float TrenchAt = 1500.0f;

	/** Where somebody stands to look at each thing: up the screen, to the right. */
	inline const FVector2f Crossing(560.0f, 1060.0f);
	inline const FVector2f Troops(1130.0f, 560.0f);
	inline const FVector2f Puddle(520.0f, 1760.0f);
	inline const FVector2f Crater(420.0f, 620.0f);
	inline const FVector2f Trench(1360.0f, 1240.0f);

	inline FCataclysmFieldMarks Marks()
	{
		FCataclysmFieldMarks Made;
		Made.Size = FVector2f(SideCm, SideCm);
		Made.Seed = 11;
		Made.Trenches.Add({TrenchAt, -200.0f, 1700.0f});
		Made.Craters.Add({FVector2f(330.0f, 320.0f), 150.0f, 62.0f});
		// THE ROAD to the way over the trench, and an older one that crosses it once.
		Made.Tracks.Add({{FVector2f(-60.0f, 640.0f), FVector2f(420.0f, 900.0f), FVector2f(820.0f, 1290.0f), FVector2f(1180.0f, 1830.0f), FVector2f(1600.0f, 2050.0f), FVector2f(2020.0f, 2060.0f), FVector2f(2460.0f, 1900.0f)}, 1.0f, 0, 0.60f});
		Made.Tracks.Add({{FVector2f(760.0f, -60.0f), FVector2f(700.0f, 520.0f), FVector2f(600.0f, 1100.0f), FVector2f(740.0f, 1800.0f), FVector2f(800.0f, 2460.0f)}, 0.70f, 1, 0.45f});
		// ALONG THE BRIM and over the way went many; beside the road a few; one alone past the puddle to the road.
		Made.Walks.Add({{FVector2f(1340.0f, -60.0f), FVector2f(1360.0f, 700.0f), FVector2f(1310.0f, 1300.0f), FVector2f(1400.0f, 1860.0f), FVector2f(1700.0f, 2040.0f), FVector2f(2460.0f, 2060.0f)}, 13, 50.0f, 0.3f});
		Made.Walks.Add({{FVector2f(-60.0f, 900.0f), FVector2f(400.0f, 1120.0f), FVector2f(780.0f, 1500.0f), FVector2f(1120.0f, 2060.0f), FVector2f(1500.0f, 2240.0f)}, 5, 48.0f, 0.3f});
		Made.Walks.Add({{FVector2f(120.0f, 2330.0f), FVector2f(300.0f, 1980.0f), FVector2f(430.0f, 1560.0f), FVector2f(330.0f, 1250.0f)}, 1, 20.0f, 0.0f});
		Made.Walks.Add({{FVector2f(-60.0f, 120.0f), FVector2f(560.0f, 60.0f), FVector2f(900.0f, 330.0f), FVector2f(1150.0f, 480.0f)}, 2, 30.0f, 0.0f});
		Made.Stood.Add({FVector2f(1190.0f, 560.0f), FVector2f(130.0f, 330.0f), 0.0f, 460});
		Made.Pools.Add({FVector2f(600.0f, 1940.0f), 165.0f, 10.0f});
		Made.Pools.Add({FVector2f(1000.0f, 1110.0f), 85.0f, 8.0f});
		Made.Burnt.Add({FVector2f(2180.0f, 620.0f), 210.0f});
		return Made;
	}
}

#endif // !UE_BUILD_SHIPPING
