// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmSiege.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Empire/CataclysmSurge.h"

#define LOCTEXT_NAMESPACE "CataclysmSiege"

namespace
{
	/** So that a floor's weapons are not drawn from the numbers its pieces are. */
	constexpr int32 SiegeWeaponsSalt = 40461;

	/** `HEALTH_SHARES_FIRST` and `HEALTH_SHARES_LAST` of `sim/cataclysm_sim/siege.py`: on the first and the last of the four floors, by tier. */
	constexpr float SiegeHealthFirst[] = {1.48f, 0.81f, 0.45f, 0.36f, 0.36f, 0.38f, 0.29f, 0.22f};
	constexpr float SiegeHealthLast[] = {0.9f, 0.6f, 0.36f, 0.3f, 0.3f, 0.33f, 0.25f, 0.19f};
}

const FCataclysmSiegeShotRow& FCataclysmSiege::Shot(ECataclysmSiegeWeapon Weapon)
{
	// RADIUS, WARNING, PAUSE, DAMAGE, PIECES, BURNS, A SECOND, IN THE AIR, RISES.
	static const FCataclysmSiegeShotRow Bombard = {250.0f, 1.3f, 6.0f, 1.5f, 1, 0.0f, 0.0f, 0.35f, 90.0f};
	static const FCataclysmSiegeShotRow Catapult = {200.0f, 1.5f, 8.0f, 1.0f, 3, 0.0f, 0.0f, 0.95f, 450.0f};
	static const FCataclysmSiegeShotRow Trebuchet = {400.0f, 2.2f, 10.0f, 2.2f, 1, 3.0f, 0.2f, 1.55f, 300.0f};
	return Weapon == ECataclysmSiegeWeapon::Catapult ? Catapult : Weapon == ECataclysmSiegeWeapon::Trebuchet ? Trebuchet : Bombard;
}

const TCHAR* FCataclysmSiege::PieceName(ECataclysmSiegeWeapon Weapon)
{
	return Weapon == ECataclysmSiegeWeapon::Catapult ? TEXT("catapult") : Weapon == ECataclysmSiegeWeapon::Trebuchet ? TEXT("trebuchet") : TEXT("bombard");
}

FText FCataclysmSiege::Title(ECataclysmSiegeWeapon Weapon)
{
	return Weapon == ECataclysmSiegeWeapon::Catapult ? LOCTEXT("Catapult", "Catapult")
		: Weapon == ECataclysmSiegeWeapon::Trebuchet ? LOCTEXT("Trebuchet", "Trebuchet") : LOCTEXT("Bombard", "Bombard");
}

float FCataclysmSiege::HealthShare(int32 Tier, int32 Floor)
{
	const int32 Row = FMath::Clamp(Tier, 1, static_cast<int32>(UE_ARRAY_COUNT(SiegeHealthFirst))) - 1;
	const float Deep = static_cast<float>(Floor - UCataclysmSurgeScheduler::SiegeArmyFloors - 1) / static_cast<float>(UCataclysmSurgeScheduler::SiegeWeaponFloors - 1);
	return FMath::Lerp(SiegeHealthFirst[Row], SiegeHealthLast[Row], FMath::Clamp(Deep, 0.0f, 1.0f));
}

int32 FCataclysmSiege::ArmyOpensAt(int32 Started)
{
	return (FMath::Max(0, Started) * ArmyFallenInAHundred + 99) / 100;
}

TArray<ECataclysmSiegeWeapon> FCataclysmSiege::WeaponsFor(int32 FloorSeed)
{
	FRandomStream Luck(FCataclysmFloorGenerator::SeedForFloor(FloorSeed, SiegeWeaponsSalt));
	TArray<ECataclysmSiegeWeapon> Weapons = {ECataclysmSiegeWeapon::Bombard, ECataclysmSiegeWeapon::Catapult, ECataclysmSiegeWeapon::Trebuchet};
	const ECataclysmSiegeWeapon Twice = Weapons[Luck.RandRange(0, Weapons.Num() - 1)];
	Weapons.Add(Twice);
	for (int32 Left = Weapons.Num() - 1; Left > 0; --Left)
	{
		Weapons.Swap(Left, Luck.RandRange(0, Left));
	}
	return Weapons;
}

TArray<FVector> FCataclysmSiege::Circles(ECataclysmSiegeWeapon Weapon, const FVector& From, const FVector& Player)
{
	TArray<FVector> Out;
	const int32 Pieces = Shot(Weapon).Pieces;
	// ACROSS THE PLAYER'S WAY TO THE WEAPON, the middle one where he stands: one gets out of it forward or back.
	const FVector Toward = (Player - From).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Across(-Toward.Y, Toward.X, 0.0);
	for (int32 Piece = 0; Piece < Pieces; ++Piece)
	{
		Out.Add(Player + Across * (BetweenStonesCm * (Piece - 0.5 * (Pieces - 1))));
	}
	return Out;
}

FVector FCataclysmSiege::OnItsWay(ECataclysmSiegeWeapon Weapon, const FVector& From, const FVector& To, float Share, double Higher)
{
	const float Along = FMath::Clamp(Share, 0.0f, 1.0f);
	return FMath::Lerp(From, To, static_cast<double>(Along)) + FVector(0.0, 0.0, 4.0 * Higher * Shot(Weapon).RisesCm * Along * (1.0 - Along));
}

bool FCataclysmSiege::MayFireAt(const FVector& From, const FVector& Player, bool bInItsPit)
{
	const double Away = FVector::Dist2D(From, Player);
	return !bInItsPit && Away >= NearestCm && Away <= FarthestCm;
}

FIntPoint FCataclysmSiege::GateOf(const FIntRect& Pit)
{
	return FIntPoint(Pit.Min.X - 1, (Pit.Min.Y + Pit.Max.Y) / 2);
}

TArray<FIntPoint> FCataclysmSiege::CrewSites(const FCataclysmFloorPlan& Plan, int32 Apart)
{
	TArray<FIntPoint> Sites;
	const int32 Reach = FMath::FloorToInt32(CrewWithinCm / FCataclysmFloorGenerator::CellSizeCm);
	for (const FIntRect& Pit : Plan.Field.Pits)
	{
		// THE NEAREST TO ITS GATE THAT HAS ROOM ROUND IT, and where none has, the nearest.
		const FIntPoint Gate = GateOf(Pit);
		FIntPoint Best(INDEX_NONE, INDEX_NONE);
		int32 Least = MAX_int32;
		for (int32 Y = Pit.Min.Y - Reach; Y < Pit.Max.Y + Reach; ++Y)
		{
			for (int32 X = Pit.Min.X - Reach; X < Pit.Max.X + Reach; ++X)
			{
				const FIntPoint Cell(X, Y);
				const int32 Index = Plan.IndexOf(Cell);
				if (Index == INDEX_NONE || !Plan.IsFloor(Cell) || Plan.Field.Cells[Index] != ECataclysmFieldCell::Mud || Plan.BarredCells.Contains(Cell)
					|| Sites.ContainsByPredicate([&Cell, Apart](const FIntPoint& Other) { return FMath::Abs(Other.X - Cell.X) + FMath::Abs(Other.Y - Cell.Y) < Apart; }))
				{
					continue;
				}
				int32 Shut = 0;
				for (int32 Near = 0; Near < 9; ++Near)
				{
					const FIntPoint Beside = Cell + FIntPoint(Near % 3 - 1, Near / 3 - 1);
					Shut += !Plan.IsFloor(Beside) || Plan.BarredCells.Contains(Beside) ? 1 : 0;
				}
				const int32 Worth = Shut * 4 + FMath::Abs(Gate.X - 1 - X) + FMath::Abs(Gate.Y - Y);
				if (Worth < Least)
				{
					Least = Worth;
					Best = Cell;
				}
			}
		}
		if (Best.X != INDEX_NONE)
		{
			Sites.Add(Best);
		}
	}
	return Sites;
}

FString FCataclysmSiege::ArmyGoalLine(int32 Fallen, int32 Started)
{
	return FString::Printf(TEXT("The army: %d of %d fallen, the stairs open at %d"), Fallen, Started, ArmyOpensAt(Started));
}

FString FCataclysmSiege::WeaponsGoalLine(int32 Destroyed, int32 Placed)
{
	return FString::Printf(TEXT("Siege weapons: %d of %d destroyed"), Destroyed, Placed);
}

void FCataclysmSiegeTurn::Start(int32 Weapons)
{
	Rests.Init(0.0f, FMath::Max(0, Weapons));
	OnTheFloor = 0.0f;
	Last = INDEX_NONE;
}

void FCataclysmSiegeTurn::Advance(float Seconds)
{
	OnTheFloor += Seconds;
	for (float& Rest : Rests)
	{
		Rest = FMath::Max(0.0f, Rest - Seconds);
	}
}

int32 FCataclysmSiegeTurn::Next(const TArray<bool>& May) const
{
	if (OnTheFloor < FCataclysmSiege::QuietSeconds)
	{
		return INDEX_NONE;
	}
	for (int32 Step = 1; Step <= Rests.Num(); ++Step)
	{
		const int32 Weapon = (Last + Step + Rests.Num()) % Rests.Num();
		if (May.IsValidIndex(Weapon) && May[Weapon] && Rests[Weapon] <= 0.0f)
		{
			return Weapon;
		}
	}
	return INDEX_NONE;
}

void FCataclysmSiegeTurn::HasFired(int32 Weapon, float ShotAndPauseSeconds)
{
	if (Rests.IsValidIndex(Weapon))
	{
		Rests[Weapon] = ShotAndPauseSeconds;
		Last = Weapon;
	}
}

#undef LOCTEXT_NAMESPACE
