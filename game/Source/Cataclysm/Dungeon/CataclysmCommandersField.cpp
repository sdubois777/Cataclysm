// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmCommandersField.h"

#include "Character/CataclysmEnemyCharacter.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFieldStanding.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "EngineUtils.h"

namespace
{
	constexpr double CommandersCellCm = 400.0;
}

int32 FCataclysmCommanderGround::StripOf(const FVector2D& Place) const
{
	return Holds(Place) ? FMath::Clamp(FMath::FloorToInt32((Place.Y - Low.Y) / StripWideCm()), 0, Strips - 1) : INDEX_NONE;
}

bool FCataclysmCommanderGround::Holds(const FVector2D& Place, double InsideCm) const
{
	return Place.X >= Low.X + InsideCm && Place.X <= High.X - InsideCm && Place.Y >= Low.Y + InsideCm && Place.Y <= High.Y - InsideCm;
}

FVector2D FCataclysmCommanderGround::HeldInside(const FVector2D& Place, double InsideCm) const
{
	return FVector2D(FMath::Clamp(Place.X, Low.X + InsideCm, High.X - InsideCm), FMath::Clamp(Place.Y, Low.Y + InsideCm, High.Y - InsideCm));
}

FCataclysmCommanderGround FCataclysmCommanderGround::In(const UWorld* World, const FVector2D& Otherwise)
{
	using Field = FCataclysmCommandersField;
	FCataclysmCommanderGround Ground;
	if (World)
	{
		for (const TActorIterator<ACataclysmDungeonFloor> Floor(World); Floor;)
		{
			if (Floor->IsBuilt() && Field::Is(Floor->GetPlan()))
			{
				const FVector2D Half(0.5 * CommandersCellCm, 0.5 * CommandersCellCm);
				const FIntRect Open = Field::OpenGround();
				Ground.Low = FVector2D(Floor->WorldOfCell(Open.Min)) - Half;
				Ground.High = FVector2D(Floor->WorldOfCell(Open.Max - FIntPoint(1, 1))) + Half;
				return Ground;
			}
			break;
		}
	}
	constexpr double FarEndBehindHimCm = 1200.0;
	const FVector2D Size(Field::Length * CommandersCellCm, Field::Across * CommandersCellCm);
	Ground.High = Otherwise + FVector2D(FarEndBehindHimCm, 0.5 * Size.Y);
	Ground.Low = Ground.High - Size;
	return Ground;
}

FCataclysmFloorPlan FCataclysmCommandersField::Generate(const FCataclysmFloorRequest& Request)
{
	using ECell = ECataclysmFieldCell;
	FCataclysmFloorPlan Plan;
	Plan.Reset(GridX, GridY);
	Plan.Layout = ECataclysmFloorLayout::WarField;
	Plan.Seed = FCataclysmFloorGenerator::SeedForFloor(Request.DungeonSeed, Request.FloorNumber);
	Plan.Attempts = 1;
	Plan.Shape.Width = GridX;
	Plan.Shape.Height = GridY;

	FCataclysmFieldPlan& Field = Plan.Field;
	Field.bCommanders = true;
	// BEHIND THE TRENCH LIES MUD TOO, where nobody walks: the plan's own cells say where one can.
	Field.Cells.Init(ECell::Mud, GridX * GridY);
	const FIntRect Open = OpenGround();
	for (int32 Y = 0; Y < GridY; ++Y)
	{
		for (int32 X = 0; X < GridX; ++X)
		{
			ECell& Cell = Field.Cells[Plan.IndexOf(FIntPoint(X, Y))];
			const bool bBeside = Y == 0 || Y == GridY - 1;
			if (Open.Contains(FIntPoint(X, Y)))
			{
				Plan.Cells[Plan.IndexOf(FIntPoint(X, Y))] = ECataclysmFloorCell::Floor;
			}
			else if (X == 0 || bBeside)
			{
				Cell = ECell::Palisade;
			}
			else if (X == TrenchX)
			{
				Cell = ECell::Trench;
			}
			else if (X == GridX - 1)
			{
				Cell = ECell::Plain;
			}
			else if (X == TrenchX + 2 && !Hill().Contains(FIntPoint(X, Y)))
			{
				// A ROW OF STAKES on each side of the hill.
				Cell = ECell::Stakes;
			}
		}
	}
	FCataclysmFieldTrench Trench;
	Trench.X = TrenchX;
	for (int32& Way : Trench.Ways)
	{
		Way = INDEX_NONE;
	}
	Field.Trenches.Add(Trench);
	Field.Strips.Add(Open);

	// IN THE MIDDLE STRIP, at the near end, and the way on at the far end where the Commander stood.
	Plan.Entrance = FIntPoint(Open.Min.X + 1, GridY / 2);
	Plan.Exit = FIntPoint(Open.Max.X - 2, GridY / 2);
	// THE FIGHT BEGINS a few steps in, not on arrival.
	constexpr int32 QuietCells = 3;
	Plan.BossRoom = FIntRect(Open.Min.X + QuietCells, Open.Min.Y, Open.Max.X, Open.Max.Y);
	Plan.BossSpot = Plan.Exit;

	const TSharedRef<const FCataclysmFieldStanding> Standing = MakeShared<const FCataclysmFieldStanding>(FCataclysmFieldStanding::Of(Plan));
	Plan.TakenCells = Standing->Taken;
	// NO RULE'S OBJECT STANDS IN THE STRIPS. Who comes onto the floor by a rule comes at the near end.
	for (int32 Y = Plan.BossRoom.Min.Y; Y < Plan.BossRoom.Max.Y; ++Y)
	{
		for (int32 X = Plan.BossRoom.Min.X; X < Plan.BossRoom.Max.X; ++X)
		{
			Plan.BarredCells.Add(FIntPoint(X, Y));
		}
	}
	Plan.FieldStands = Standing;
	return Plan;
}

TArray<ECataclysmDungeonCreature> FCataclysmCommandersField::ShieldSquad()
{
	using EKind = ECataclysmDungeonCreature;
	return {EKind::Centurion, EKind::Shieldbearer, EKind::Shieldbearer, EKind::Shieldbearer, EKind::Shieldbearer};
}

TArray<ECataclysmDungeonCreature> FCataclysmCommandersField::ShooterSquad()
{
	using EKind = ECataclysmDungeonCreature;
	return {EKind::Archer, EKind::Gunner, EKind::Archer, EKind::Gunner};
}

FCataclysmFloorPopulation FCataclysmCommandersField::Population(const FCataclysmFloorPlan& Plan)
{
	FCataclysmFloorPopulation Out;
	FCataclysmEnemyPlacement Commander;
	Commander.Cell = Plan.BossSpot;
	Commander.Creature = ECataclysmDungeonCreature::Gunner;
	Commander.Rung = ACataclysmEnemyCharacter::FirstBossRarityStep;
	Commander.bFloorBoss = true;
	Out.Enemies.Add(Commander);

	const auto Stand = [&Out](int32 Pack, const TArray<ECataclysmDungeonCreature>& Who, const TArray<FIntPoint>& Where)
	{
		for (int32 One = 0; One < Who.Num(); ++One)
		{
			FCataclysmEnemyPlacement Soldier;
			Soldier.Cell = Where[One];
			Soldier.Creature = Who[One];
			Soldier.Pack = Pack;
			const bool bLeads = Who[One] == ECataclysmDungeonCreature::Centurion;
			Soldier.Rung = bLeads ? FCataclysmFloorPopulator::WarSquadLeaderRung(SquadsRung) : SquadsRung;
			Out.Enemies.Add(Soldier);
		}
		Out.PackSites.Add(Where[0]);
		++Out.PackCount;
	};
	// THE SHIELDS BEFORE, the shooters behind them, and he behind both.
	const FIntPoint Him = Plan.BossSpot;
	Stand(0, ShieldSquad(), {Him + FIntPoint(-3, 0), Him + FIntPoint(-4, -2), Him + FIntPoint(-4, -1), Him + FIntPoint(-4, 1), Him + FIntPoint(-4, 2)});
	Stand(1, ShooterSquad(), {Him + FIntPoint(-2, -3), Him + FIntPoint(-2, -1), Him + FIntPoint(-2, 3), Him + FIntPoint(-2, 1)});
	Out.Wanted = Out.FullSize = Out.Enemies.Num() - 1;
	return Out;
}
