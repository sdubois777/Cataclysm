// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmPlacedThingRoom.h"

#include "Cataclysm.h"
#include "Character/CataclysmFloorSourceCharacter.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorObject.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NavAreas/NavArea_Obstacle.h"
#include "NavModifierComponent.h"

namespace CataclysmPlacedThingRoomFile
{
	/** A touch is not an overlap. */
	constexpr float Hair = 0.0001f;

	float CellSizeOf(const ACataclysmDungeonFloor& Floor)
	{
		return static_cast<float>(FVector::Dist2D(Floor.WorldOfCell(FIntPoint(0, 0)), Floor.WorldOfCell(FIntPoint(1, 0))));
	}
}

float FCataclysmPlacedThingRoom::SolidRadiusOf(const AActor* Thing)
{
	const UCataclysmPlacedThingLook* Look = UCataclysmPlacedThingLook::Of(Thing);
	return Look && Look->bTakesRoom ? RadiusOf(*Look->Row()) : 0.0f;
}

bool FCataclysmPlacedThingRoom::EveryWayStaysOpen(const FCataclysmFloorPlan& Plan, const TArray<FVector>& Things,
												  float WalkerRadius)
{
	if (Things.IsEmpty())
	{
		return true;
	}
	const FIntPoint Ways[] = {FIntPoint(1, 0), FIntPoint(0, 1)};
	FCataclysmFloorPlan Left = Plan;
	// THE STEPS LOST, by the cell each begins at: one set along X and one along Y.
	TSet<FIntPoint> Barred[2];
	for (const FVector& Thing : Things)
	{
		const double Free = Thing.Z + WalkerRadius - CataclysmPlacedThingRoomFile::Hair;
		const FVector2D Middle(Thing.X, Thing.Y);
		const int32 Far = FMath::CeilToInt32(Free) + 1;
		const FIntPoint Near(FMath::RoundToInt32(Thing.X), FMath::RoundToInt32(Thing.Y));
		for (int32 Y = Near.Y - Far; Y <= Near.Y + Far; ++Y)
		{
			for (int32 X = Near.X - Far; X <= Near.X + Far; ++X)
			{
				const FIntPoint Cell(X, Y);
				if (!Plan.IsFloor(Cell))
				{
					continue;
				}
				if (FVector2D::Distance(FVector2D(X, Y), Middle) < Free)
				{
					Left.Fill(Cell);
				}
				for (int32 Way = 0; Way < 2; ++Way)
				{
					const FVector2D From(X, Y);
					const FVector2D To(X + Ways[Way].X, Y + Ways[Way].Y);
					if (FVector2D::Distance(FMath::ClosestPointOnSegment2D(Middle, From, To), Middle) < Free)
					{
						Barred[Way].Add(Cell);
					}
				}
			}
		}
	}
	if (Plan.IsFloor(Plan.Entrance) != Left.IsFloor(Plan.Entrance) || Plan.IsFloor(Plan.Exit) != Left.IsFloor(Plan.Exit))
	{
		return false;
	}

	// NO MORE SEPARATE AREAS THAN BEFORE, walked cell by cell.
	TSet<FIntPoint> Seen;
	int32 Areas = 0;
	TArray<FIntPoint> Queue;
	for (int32 Index = 0; Index < Left.Cells.Num(); ++Index)
	{
		const FIntPoint First = Left.CellAt(Index);
		if (!Left.IsFloor(First) || Seen.Contains(First))
		{
			continue;
		}
		++Areas;
		Seen.Add(First);
		Queue.Reset();
		Queue.Add(First);
		for (int32 Taken = 0; Taken < Queue.Num(); ++Taken)
		{
			const FIntPoint Standing = Queue[Taken];
			for (int32 Way = 0; Way < 2; ++Way)
			{
				const FIntPoint On = Standing + Ways[Way];
				const FIntPoint Back = Standing - Ways[Way];
				if (Left.IsFloor(On) && !Seen.Contains(On) && !Barred[Way].Contains(Standing))
				{
					Seen.Add(On);
					Queue.Add(On);
				}
				if (Left.IsFloor(Back) && !Seen.Contains(Back) && !Barred[Way].Contains(Back))
				{
					Seen.Add(Back);
					Queue.Add(Back);
				}
			}
		}
	}
	return Areas <= CataclysmFloorAreaCount(Plan);
}

FVector FCataclysmPlacedThingRoom::InCells(const ACataclysmDungeonFloor& Floor, const FCataclysmPlacedThing& Row,
										   const FVector& Where)
{
	const FVector First = Floor.WorldOfCell(FIntPoint(0, 0));
	const float Size = CataclysmPlacedThingRoomFile::CellSizeOf(Floor);
	return FVector(Where.X - First.X, Where.Y - First.Y, RadiusOf(Row)) / Size;
}

TArray<FVector> FCataclysmPlacedThingRoom::SolidOn(const ACataclysmDungeonFloor& Floor, const AActor* But,
												   TConstArrayView<FName> ButOfRules)
{
	TArray<FVector> Out;
	const auto Add = [&Out, &Floor, But](const AActor* Thing)
	{
		if (IsValid(Thing) && Thing != But && SolidRadiusOf(Thing) > 0.0f)
		{
			Out.Add(InCells(Floor, *UCataclysmPlacedThingLook::Of(Thing)->Row(), Thing->GetActorLocation()));
		}
	};
	for (TActorIterator<ACataclysmFloorObject> It(Floor.GetWorld()); It; ++It)
	{
		if (!ButOfRules.Contains(It->RuleKey))
		{
			Add(*It);
		}
	}
	for (TActorIterator<ACataclysmFloorSourceCharacter> It(Floor.GetWorld()); It; ++It)
	{
		Add(*It);
	}
	return Out;
}

bool FCataclysmPlacedThingRoom::MayStandAt(const ACataclysmDungeonFloor& Floor, const FCataclysmPlacedRow& Row,
										   const FVector& Where, const TArray<FVector>& Others)
{
	if (!Row.IsValid() || !Floor.IsBuilt() || !Row->HasItsModels())
	{
		return true;
	}
	TArray<FVector> Things = Others;
	Things.Add(InCells(Floor, *Row, Where));
	return EveryWayStaysOpen(Floor.GetPlan(), Things,
							 WidestCreatureRadiusCm / CataclysmPlacedThingRoomFile::CellSizeOf(Floor));
}

bool FCataclysmPlacedThingRoom::MayCloseCells(const ACataclysmDungeonFloor& Floor, const TArray<FIntPoint>& Cells)
{
	const TArray<FVector> Things = SolidOn(Floor);
	if (Things.IsEmpty())
	{
		return true;
	}
	FCataclysmFloorPlan Shut = Floor.GetPlan();
	for (const FIntPoint& Cell : Cells)
	{
		Shut.Fill(Cell);
	}
	return EveryWayStaysOpen(Shut, Things, WidestCreatureRadiusCm / CataclysmPlacedThingRoomFile::CellSizeOf(Floor));
}

bool FCataclysmPlacedThingRoom::TakeRoom(AActor& Thing, UCataclysmPlacedThingLook& Look)
{
	const FCataclysmPlacedThing& Row = *Look.Row();
	for (TActorIterator<ACataclysmDungeonFloor> It(Thing.GetWorld()); It; ++It)
	{
		if (IsValid(*It) && It->IsBuilt() && !MayStandAt(**It, Look.Row(), Thing.GetActorLocation(), SolidOn(**It, &Thing)))
		{
			UE_LOG(LogCataclysm, Log, TEXT("%s at %s would close a way, so it is walked through."), *Row.Name.ToString(),
				   *Thing.GetActorLocation().ToCompactString());
			return false;
		}
	}
	Look.bTakesRoom = true;

	// ROUND IT, AND NOT "NO GROUND HERE": a walk TO the thing keeps its goal, and only what goes past it goes round.
	UNavModifierComponent* Round = NewObject<UNavModifierComponent>(&Thing);
	Round->FailsafeExtent = FVector(RadiusOf(Row), RadiusOf(Row), HalfHeightOf(Row));
	Round->SetAreaClass(UNavArea_Obstacle::StaticClass());
	Thing.AddInstanceComponent(Round);
	Round->RegisterComponent();
	return true;
}
