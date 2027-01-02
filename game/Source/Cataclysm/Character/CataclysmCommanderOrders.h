// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmCommandersField.h"

struct FRandomStream;

/**
 * The Siege Commander's orders as numbers: where his shells fall and when, how the line of shields walks and whom it touches,
 * and in which order the great weapon strikes the strips. `docs/Cataclysm_GDD_v2.md`, "The Siege Commander".
 *
 * WITHOUT A WORLD, so that every rule of an order is tested alone. `ACataclysmSiegeCommanderCharacter` carries them out.
 */
struct CATACLYSM_API FCataclysmCommanderOrders
{
	/** The slowest a player is taken to walk when a warning is judged, as everywhere in the design. */
	static constexpr float SlowWalkCmPerSecond = 350.0f;

	// ---- Signal Shot -------------------------------------------------------------------------------------------------

	static constexpr int32 Shells = 4;
	static constexpr float ShellRadiusCm = 300.0f;
	static constexpr float FirstShellSeconds = 1.3f;
	static constexpr float SecondsBetweenShells = 0.7f;
	static constexpr float ShellDamagePercent = 200.0f;
	static constexpr float SignalCooldownSeconds = 12.0f;
	/** From one circle's middle to the next: they overlap by a metre, so nobody stands between two, and who runs along the line is caught up with. A judgement. */
	static constexpr float ShellsApartCm = 500.0f;
	static_assert(ShellRadiusCm <= FirstShellSeconds * SlowWalkCmPerSecond, "The first shell falls before one has walked out of its circle.");

	/** The circles, the first where the player stands and the others onward, straight away from him. One that would lie outside the field is not fired, so there are fewer at an edge. */
	static TArray<FVector2D> ShellPlaces(const FCataclysmCommanderGround& Ground, const FVector2D& Commander, const FVector2D& Player);
	static constexpr float ShellLandsAfter(int32 Shell) { return FirstShellSeconds + static_cast<float>(Shell) * SecondsBetweenShells; }

	// ---- Forward -----------------------------------------------------------------------------------------------------

	static constexpr int32 ShieldsInTheLine = 8;
	/** From the outermost shield's middle to the strip's border: its own 48 cm and the player's 42, so that nobody whose middle is beside the marked strip is touched. */
	static constexpr float OuterShieldInsideCm = 90.0f;
	static constexpr float ForwardWarningSeconds = 1.5f;
	static constexpr float ForwardCooldownSeconds = 20.0f;
	static constexpr float ForwardDamagePercent = 150.0f;
	static constexpr float LineSpeedCmPerSecond = 300.0f;
	static constexpr float LinePushCm = 400.0f;
	static constexpr float SecondsBetweenPushes = 1.0f;
	/** How far before a shield's middle it pushes, past the two bodies. */
	static constexpr float ShieldReachesCm = 15.0f;
	/** Two bodies nearer than their widths by more than this stand in one another. */
	static constexpr float MayTouchCm = 2.0f;
	/** He gives no new Forward while more of the last line than this are alive, wherever they are. The coordinating session, 2027-01-01. */
	static constexpr int32 MostLeftOfTheLastLine = 3;
	/** The fight's first Forward comes no sooner: the player reads the signal shot and the pistol first. A judgement. */
	static constexpr float FirstForwardAfterSeconds = 6.0f;
	static_assert(LinePushCm > LineSpeedCmPerSecond * SecondsBetweenPushes, "The line walks over whoever it has just pushed.");

	/** Where the line sets out and where it ends, by X: with room behind it for whoever was pushed to the near end. */
	static double LineBegins(const FCataclysmCommanderGround& Ground) { return Ground.High.X - 100.0; }
	static double LineEnds(const FCataclysmCommanderGround& Ground) { return Ground.Low.X + 250.0; }

	/** The place of each shield across the strip, by Y. */
	static TArray<double> ShieldPlaces(const FCataclysmCommanderGround& Ground, int32 Strip);

	/** Whether one of the living shields touches a body. A DEAD ONE LEAVES A GAP: a body of 66 cm, and the player's own of 84, passes where one is missing and not between two that stand. */
	static bool LineTouches(const TArray<FVector2D>& Living, float ShieldRadiusCm, const FVector2D& Body, float BodyRadiusCm);

	// ---- The great weapon --------------------------------------------------------------------------------------------

	static constexpr float GreatWeaponCooldownSeconds = 25.0f;
	static constexpr float FirstStripSeconds = 4.0f;
	static constexpr float SecondsBetweenStrips = 2.0f;
	static constexpr float StripDamagePercent = 600.0f;
	static constexpr float StripStruckAfter(int32 Turn) { return FirstStripSeconds + static_cast<float>(Turn) * SecondsBetweenStrips; }

	/** The strips in the order they are struck, drawn anew and never the same as `Last`. An empty `Last` is none. */
	static TArray<int32> OrderOfTheStrips(FRandomStream& Draws, const TArray<int32>& Last);

	// ---- Squads ------------------------------------------------------------------------------------------------------

	static constexpr float SecondsBetweenSquads = 40.0f;
	static constexpr int32 MostSquads = 2;
	/** Called soldiers alive at once, squads and lines together. The coordinating session, 2027-01-01. */
	static constexpr int32 MostCalled = 24;

	// ---- Where he stands ---------------------------------------------------------------------------------------------

	static constexpr float BehindHisSquadCm = 450.0f;
	static constexpr float KeepsFromTheEdgeCm = 200.0f;

	/** Behind the nearest squad, seen from the player. `Squads` are the middles of those alive; with none he stays where he is. */
	static FVector2D PlaceBehindHisMen(const FCataclysmCommanderGround& Ground, const FVector2D& Commander, const FVector2D& Player, const TArray<FVector2D>& Squads);
};
