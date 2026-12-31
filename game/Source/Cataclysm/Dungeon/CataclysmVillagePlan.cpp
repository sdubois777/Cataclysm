// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmVillagePlan.h"

#include "Cataclysm.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmVillageFile.h"

bool FCataclysmVillageMaker::MakeFrom(FCataclysmFloorPlan& OutPlan, const FCataclysmVillageFile& File, const FString& Name, int32 Seed, bool bBossRoom)
{
	OutPlan = FCataclysmFloorPlan();
	OutPlan.Layout = ECataclysmFloorLayout::DeathVillage;
	OutPlan.Seed = Seed;
	if (!File.CanBePlayed())
	{
		return false;
	}
	OutPlan.Reset(File.Cells, File.Cells);
	OutPlan.Shape.Width = File.Cells;
	OutPlan.Shape.Height = File.Cells;
	OutPlan.Attempts = 1;
	OutPlan.Village.Cells.SetNumUninitialized(OutPlan.Cells.Num());
	for (int32 Index = 0; Index < OutPlan.Cells.Num(); ++Index)
	{
		// THE FILE'S GRIDS HAVE X FIRST and the plan's have Y first.
		const FIntPoint Cell = OutPlan.CellAt(Index);
		const ECataclysmVillageCell Kind = static_cast<ECataclysmVillageCell>(File.KindOf(Cell.X, Cell.Y));
		OutPlan.Village.Cells[Index] = Kind;
		OutPlan.Cells[Index] = FCataclysmVillagePlan::IsOpen(Kind) ? ECataclysmFloorCell::Floor : ECataclysmFloorCell::Solid;
	}
	OutPlan.Village.File = Name;
	OutPlan.Village.Quarters = File.Quarters;
	OutPlan.Entrance = File.Start;
	OutPlan.Exit = File.Stairs;
	if (bBossRoom && File.BossPlace.Area() > 0 && File.IsGroundCell(File.Boss.X, File.Boss.Y))
	{
		// THE BOSS IS FOUGHT ON THE OPEN PLACE NEAREST TO THE CHAPEL'S DOOR, 16 to 20 m across, and the stairs lie where it stands:
		// before the door where that place holds the door, in its middle where the court before the door is too small for a fight.
		OutPlan.BossRoom = File.BossPlace;
		OutPlan.BossSpot = File.Boss;
		OutPlan.Exit = File.Boss;
	}
	return OutPlan.IsBuilt();
}

bool FCataclysmVillageMaker::Make(FCataclysmFloorPlan& OutPlan, int32 DungeonSeed, int32 FloorNumber, bool bBossRoom)
{
	const int32 Seed = FCataclysmFloorGenerator::SeedForFloor(DungeonSeed, FloorNumber);
	FString Why;
	const TSharedPtr<const FCataclysmVillageFile> File = FCataclysmVillageFile::FloorOf(DungeonSeed, FloorNumber, Why);
	if (!File.IsValid())
	{
		OutPlan = FCataclysmFloorPlan();
		UE_LOG(LogCataclysm, Warning, TEXT("Death's village: no floor for seed %d, floor %d, so halls are carved instead: %s"), DungeonSeed, FloorNumber, *Why);
		return false;
	}
	const TArray<FString> All = FCataclysmVillageFile::Floors();
	int32 Which = 0;
	int32 Quarters = 0;
	FCataclysmVillageFile::ChoiceOf(DungeonSeed, FloorNumber, All.Num(), Which, Quarters);
	if (!MakeFrom(OutPlan, *File, All[Which], Seed, bBossRoom))
	{
		OutPlan = FCataclysmFloorPlan();
		UE_LOG(LogCataclysm, Warning, TEXT("Death's village: %s gives no floor with a start and stairs, so halls are carved instead"), *All[Which]);
		return false;
	}
	return true;
}
