// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Empire/CataclysmDungeonKind.h"

struct FCataclysmFloorPlan;

/** What fires at the player on floors 4 to 7 of War's siege. */
enum class ECataclysmSiegeWeapon : uint8
{
	Bombard,
	Catapult,
	Trebuchet,
	Count
};

/** One weapon's shot, as `sim/cataclysm_sim/siege.py` has it: `tools/tests/test_wars_siege_in_the_model_and_in_the_game.py` holds the two equal. */
struct FCataclysmSiegeShotRow
{
	/** How far from the middle of a circle one is struck. */
	float RadiusCm = 0.0f;

	/** How long the circle lies there before the first piece comes down, and how long the weapon rests after its shot. */
	float WarningSeconds = 0.0f;
	float PauseSeconds = 0.0f;

	/** A share of the ordinary hit of an Elite of this floor. */
	float Damage = 0.0f;

	/** How many come down, `FCataclysmSiege::SecondsBetweenStones` after one another, each in a circle of its own. */
	int32 Pieces = 1;

	/** The flames that stay in the circle, and the share a second. */
	float BurnSeconds = 0.0f;
	float BurnASecond = 0.0f;

	/** How long a piece is in the air. Shorter than the warning: the weapon is seen to fire. */
	float FlightSeconds = 0.0f;

	/** How high its way rises over the straight line. */
	float RisesCm = 0.0f;
};

/**
 * THE RULES OF WAR'S SIEGE, without a world: who counts as fallen, which weapon stands in which pit, who fires next, where its
 * circles lie. Ruled for 2026-12-23 and 2026-12-31; `docs/DECISIONS.md` has them. The game mode asks; nothing here knows it.
 *
 * FLOORS 1 TO 3 ARE THE ARMY, 4 to 7 the weapons and 8 the commander: `UCataclysmSurgeScheduler::SiegePartOfFloor`.
 */
struct CATACLYSM_API FCataclysmSiege
{
	/** The stairs open when so many of a hundred of those who stood there at the start are dead. */
	static constexpr int32 ArmyFallenInAHundred = 80;

	/** What the army's floor says to do is said until so many are dead. */
	static constexpr int32 HelpUntilFallen = 10;

	static constexpr int32 WeaponsAFloor = 4;

	/** They let the player arrive, and then fire at one who is so far away. */
	static constexpr float QuietSeconds = 5.0f;
	static constexpr float NearestCm = 800.0f;
	static constexpr float FarthestCm = 4500.0f;

	static constexpr float SecondsBetweenStones = 0.35f;

	/** The catapult's three circles lie side by side: they touch and do not overlap, so nobody is struck twice. */
	static constexpr float BetweenStonesCm = 400.0f;

	/** A squad guards each weapon and stands this near its pit. */
	static constexpr float CrewWithinCm = 1200.0f;

	/** The gap in a pit's bank, on the side its road comes from. */
	static constexpr float GapCm = 300.0f;

	/**
	 * How large a weapon is drawn in its pit, its blocks and its wreck with it. THE TREBUCHET AT 0.85: 940 cm long as the field's is, 799 here, in a
	 * pit whose bank leaves 980. So 90 cm stay free before and behind it, where the player is 84 wide, and one walks round all four sides.
	 */
	static constexpr double DrawnAt(ECataclysmSiegeWeapon Weapon) { return Weapon == ECataclysmSiegeWeapon::Trebuchet ? 0.85 : 1.0; }

	/** A weapon's rung: it pays as a Legendary. */
	static constexpr int32 WeaponRarityStep = 2;

	static const FCataclysmSiegeShotRow& Shot(ECataclysmSiegeWeapon Weapon);

	/** The piece's name in `CataclysmFieldPieceRows.inl`, and the word for it over its health bar. */
	static const TCHAR* PieceName(ECataclysmSiegeWeapon Weapon);
	static FText Title(ECataclysmSiegeWeapon Weapon);

	/** A weapon's health as a share of a Gatekeeper's of its rung on that floor: about nine seconds for the tier's reference character. */
	static float HealthShare(int32 Tier, int32 Floor);

	/** How many of `Started` have to fall, and whether `Fallen` are enough. A floor nobody stood on is open. */
	static int32 ArmyOpensAt(int32 Started);

	/**
	 * Each of the three once and one of them twice, in an order of the floor's own. WHAT STANDS IN THE PITS can differ from it: a trebuchet goes
	 * only where the way keeps 6 m from it, and where no such pit is free a bombard stands in its place (`FCataclysmFieldStanding`).
	 */
	static TArray<ECataclysmSiegeWeapon> WeaponsFor(int32 FloorSeed);

	/** The circles of a shot at somebody who stands at `Player`, fired from `From`, in the order they are struck. */
	static TArray<FVector> Circles(ECataclysmSiegeWeapon Weapon, const FVector& From, const FVector& Player);

	/** Where a piece is when it has flown `Share` of its way. */
	static FVector OnItsWay(ECataclysmSiegeWeapon Weapon, const FVector& From, const FVector& To, float Share, double Higher = 1.0);

	/** Whether a weapon at `From` may fire at one who stands at `Player`. Not at one who stands in its own pit. */
	static bool MayFireAt(const FVector& From, const FVector& Player, bool bInItsPit);

	/** The pit's cells, and the cell before its gap. */
	static FIntPoint GateOf(const FIntRect& Pit);

	/** A place for a squad near each pit, a walked cell with walked cells round it where there is one, no two nearer than `Apart`. */
	static TArray<FIntPoint> CrewSites(const FCataclysmFloorPlan& Plan, int32 Apart);

	static FString ArmyGoalLine(int32 Fallen, int32 Started);
	static FString WeaponsGoalLine(int32 Destroyed, int32 Placed);
};

/** Who fires next: one shot of the floor at a time, in turn, and none sooner than its own pause after its last. */
struct CATACLYSM_API FCataclysmSiegeTurn
{
	void Start(int32 Weapons);

	void Advance(float Seconds);

	/** The next in turn of those that may, or none. */
	int32 Next(const TArray<bool>& May) const;

	void HasFired(int32 Weapon, float ShotAndPauseSeconds);

	float SecondsOnTheFloor() const { return OnTheFloor; }

private:
	TArray<float> Rests;
	float OnTheFloor = 0.0f;
	int32 Last = INDEX_NONE;
};
