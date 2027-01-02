// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmPlacedThingRoom.h"

#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Cataclysm.h"
#include "Character/CataclysmFloorSourceCharacter.h"
#include "Character/CataclysmSiegeWeaponCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmFloorObject.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorWay.h"
#include "Dungeon/CataclysmRuleModel.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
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

	/** Whose floor it is, or null. */
	const ACataclysmDungeonGameMode* ModeOf(const ACataclysmDungeonFloor& Floor)
	{
		for (TActorIterator<ACataclysmDungeonGameMode> It(Floor.GetWorld()); It; ++It)
		{
			if (It->CurrentFloor == &Floor)
			{
				return *It;
			}
		}
		return nullptr;
	}

	/** Whether a thing of `Row` at `Where`, the last of `Things`, leaves the wagon's and the procession's ways free. */
	bool KeepsOffTheWaysOfOthers(const ACataclysmDungeonFloor& Floor, const FCataclysmPlacedThing& Row, const FVector& Where,
								 const TArray<FVector>& Things)
	{
		const ACataclysmDungeonGameMode* Mode = ModeOf(Floor);
		if (!Mode)
		{
			return true;
		}
		const float Needs = FCataclysmPlacedThingRoom::RadiusOf(Row) + FCataclysmPlacedThingRoom::WidestCreatureRadiusCm;
		if (!Mode->AWayIsYetToBePlanned())
		{
			return Mode->NearestToAWayAheadCm(Where) >= Needs;
		}
		FCataclysmFloorPlan Before = Floor.GetPlan();
		for (const FIntPoint& Barrier : Mode->ClosedSectionBarrierCells())
		{
			Before.Carve(Barrier);
		}
		FCataclysmFloorPlan After = Before;
		for (const FIntPoint& Cell :
			 FCataclysmPlacedThingRoom::CellsTakenBy(Things, FCataclysmPlacedThingRoom::WidestWalkerOn(Floor)))
		{
			After.Fill(Cell);
		}
		return FCataclysmFloorWay::StaysWide(Before, After);
	}

	/**
	 * Every way round `Things` on this floor, with `AlsoClosed` and the chasms no way and the barriers closed and open. A CHASM
	 * IS NO WAY FOR THE THREE BY THREE CELLS ROUND IT, as where the chasms are chosen: a way through them is within 6 metres
	 * of its middle, where its pull is not walked out of. Until 2026-12-30 it was the chasm's own cell.
	 */
	bool WaysStayOpen(const ACataclysmDungeonFloor& Floor, const TArray<FIntPoint>& AlsoClosed, const TArray<FVector>& Things)
	{
		FCataclysmFloorPlan Plan = Floor.GetPlan();
		TArray<FIntPoint> Barriers;
		if (const ACataclysmDungeonGameMode* Mode = ModeOf(Floor))
		{
			Barriers = Mode->ClosedSectionBarrierCells();
			for (const FIntPoint& Chasm : Mode->ThoseInTheDarkChasmCellsNow())
			{
				for (const FIntPoint& Cell : UCataclysmDungeonModifierEffects::ThoseInTheDarkBlockOf(Floor.GetPlan(), Chasm))
				{
					Plan.Fill(Cell);
				}
			}
		}
		for (const FIntPoint& Cell : AlsoClosed)
		{
			Plan.Fill(Cell);
		}
		return FCataclysmPlacedThingRoom::EveryWayStaysOpenBesideBarriers(
			Plan, Barriers, Things, FCataclysmPlacedThingRoom::WidestWalkerOn(Floor));
	}
}

float FCataclysmPlacedThingRoom::SolidRadiusToward(const AActor* Thing, const FVector& From)
{
	return Cast<ACataclysmSiegeWeaponCharacter>(Thing) ? UCataclysmTargeting::BodyRadiusToward(Thing, From) : SolidRadiusOf(Thing);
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

bool FCataclysmPlacedThingRoom::NoWayBesideIsClosed(const FCataclysmFloorPlan& Plan, const TArray<FVector>& Things,
													float WalkerRadius)
{
	/** So far round a thing: both sides of a trench, and not the next way over it, which is four cells on or more. */
	constexpr int32 Near = 2;

	if (!Plan.HasOpenEdge())
	{
		return true;
	}
	for (const FVector& Thing : Things)
	{
		// THE GROUND ROUND IT AS A FLOOR OF ITS OWN, on which no other way leads on.
		const FIntPoint First(FMath::RoundToInt32(Thing.X) - Near, FMath::RoundToInt32(Thing.Y) - Near);
		FCataclysmFloorPlan Round;
		Round.Reset(2 * Near + 1, 2 * Near + 1);
		for (int32 Index = 0; Index < Round.Cells.Num(); ++Index)
		{
			if (Plan.IsFloor(First + Round.CellAt(Index)))
			{
				Round.Carve(Round.CellAt(Index));
			}
		}
		TArray<FVector> Here;
		for (const FVector& One : Things)
		{
			Here.Add(One - FVector(First.X, First.Y, 0.0));
		}
		if (!EveryWayStaysOpen(Round, Here, WalkerRadius))
		{
			return false;
		}
	}
	return true;
}

bool FCataclysmPlacedThingRoom::EveryWayStaysOpenBesideBarriers(const FCataclysmFloorPlan& Plan,
																const TArray<FIntPoint>& ClosedBarriers,
																const TArray<FVector>& Things, float WalkerRadius)
{
	if (!EveryWayStaysOpen(Plan, Things, WalkerRadius) || !NoWayBesideIsClosed(Plan, Things, WalkerRadius))
	{
		return false;
	}
	if (ClosedBarriers.IsEmpty())
	{
		return true;
	}
	FCataclysmFloorPlan Open = Plan;
	for (const FIntPoint& Cell : ClosedBarriers)
	{
		Open.Carve(Cell);
	}
	return EveryWayStaysOpen(Open, Things, WalkerRadius) && NoWayBesideIsClosed(Open, Things, WalkerRadius);
}

float FCataclysmPlacedThingRoom::WidestWalkerOn(const ACataclysmDungeonFloor& Floor)
{
	return WidestCreatureRadiusCm / CataclysmPlacedThingRoomFile::CellSizeOf(Floor);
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
	for (TActorIterator<ACataclysmRuleModel> It(Floor.GetWorld()); It; ++It)
	{
		if (!ButOfRules.Contains(It->RuleKey))
		{
			Add(*It);
		}
	}
	// AND WHAT A TOWN OR A WAR FIELD HAS ON ITS OPEN GROUND, which fills its cells: a wagon, a procession and everybody else go round it. 2027-01-01.
	for (const FIntPoint& Cell : Floor.GetPlan().TakenCells)
	{
		Out.Add(FVector(Cell.X, Cell.Y, 0.5));
	}
	return Out;
}

TSet<FIntPoint> FCataclysmPlacedThingRoom::CellsTakenOn(const ACataclysmDungeonFloor& Floor)
{
	return CellsTakenBy(SolidOn(Floor), WidestWalkerOn(Floor));
}

TSet<FIntPoint> FCataclysmPlacedThingRoom::CellsTakenBy(const TArray<FVector>& Things, float WalkerRadius)
{
	TSet<FIntPoint> Out;
	for (const FVector& Thing : Things)
	{
		const double Free = Thing.Z + WalkerRadius - CataclysmPlacedThingRoomFile::Hair;
		for (int32 Y = FMath::FloorToInt32(Thing.Y - Free); Y <= FMath::CeilToInt32(Thing.Y + Free); ++Y)
		{
			for (int32 X = FMath::FloorToInt32(Thing.X - Free); X <= FMath::CeilToInt32(Thing.X + Free); ++X)
			{
				if (FVector2D::Distance(FVector2D(X, Y), FVector2D(Thing.X, Thing.Y)) < Free)
				{
					Out.Add(FIntPoint(X, Y));
				}
			}
		}
	}
	return Out;
}

FVector FCataclysmPlacedThingRoom::PlaceFor(const APawn& Body, const FVector& Where)
{
	/** How far from touching the body is put, and how far the engine's own fit may move it from there. */
	constexpr float GapCm = 5.0f;
	/** 15 degrees each, all the way round. */
	constexpr int32 Directions = 24;

	for (TActorIterator<ACataclysmDungeonFloor> It(Body.GetWorld()); It; ++It)
	{
		const ACataclysmDungeonFloor& Floor = **It;
		if (!Floor.IsBuilt())
		{
			continue;
		}
		const TArray<FVector> Things = SolidOn(Floor, &Body);
		const FVector First = Floor.WorldOfCell(FIntPoint(0, 0));
		const double Size = CataclysmPlacedThingRoomFile::CellSizeOf(Floor);
		const double Own = Body.GetSimpleCollisionRadius() / Size;
		const auto ThingAt = [&Things, &First, Size, Own](const FVector& At)
		{
			return Things.FindByPredicate([&At, &First, Size, Own](const FVector& Thing)
			{
				const FVector2D Cell((At.X - First.X) / Size, (At.Y - First.Y) / Size);
				return FVector2D::Distance(Cell, FVector2D(Thing.X, Thing.Y))
					< Thing.Z + Own - CataclysmPlacedThingRoomFile::Hair;
			});
		};
		const FVector* Thing = ThingAt(Where);
		if (!Thing)
		{
			continue;
		}
		const FVector Middle(First.X + Thing->X * Size, First.Y + Thing->Y * Size, Where.Z);
		const FVector Away = (Where - Middle).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
		for (int32 Index = 0; Index < Directions; ++Index)
		{
			// THE WAY IT ALREADY LEANS FIRST, then a step to one side and the same to the other.
			const double Degrees = 360.0 / Directions * ((Index + 1) / 2) * (Index % 2 == 0 ? 1.0 : -1.0);
			const FVector Asked =
				Middle + Away.RotateAngleAxis(Degrees, FVector::UpVector) * ((Thing->Z + Own) * Size + GapCm);
			FVector Spot = Asked;
			if (!ThingAt(Asked) && Floor.GetPlan().IsFloor(Floor.CellOfWorld(Asked))
				&& Body.GetWorld()->FindTeleportSpot(&Body, Spot, Body.GetActorRotation())
				&& FVector::Dist2D(Spot, Asked) <= GapCm && UCataclysmMovement::AutomaticMoveMayEndAt(&Body, Spot))
			{
				return Spot;
			}
		}
	}
	return Where;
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
	return !OnASquadsPlace(Floor.GetPlan(), Things.Last()) && CataclysmPlacedThingRoomFile::WaysStayOpen(Floor, {}, Things)
		&& CataclysmPlacedThingRoomFile::KeepsOffTheWaysOfOthers(Floor, *Row, Where, Things);
}

bool FCataclysmPlacedThingRoom::OnASquadsPlace(const FCataclysmFloorPlan& Plan, const FVector& Thing)
{
	return Plan.Field.Squads.ContainsByPredicate([&Thing](const FIntRect& Place)
	{
		// A CELL'S MIDDLE IS ITS NUMBER, so the ground of a rectangle begins half a cell before its first.
		const FVector2D Nearest(FMath::Clamp(Thing.X, Place.Min.X - 0.5, Place.Max.X - 0.5),
								FMath::Clamp(Thing.Y, Place.Min.Y - 0.5, Place.Max.Y - 0.5));
		return FVector2D::Distance(Nearest, FVector2D(Thing.X, Thing.Y)) < Thing.Z - CataclysmPlacedThingRoomFile::Hair;
	});
}

bool FCataclysmPlacedThingRoom::MayCloseCells(const ACataclysmDungeonFloor& Floor, const TArray<FIntPoint>& Cells)
{
	const TArray<FVector> Things = SolidOn(Floor);
	return Things.IsEmpty() || CataclysmPlacedThingRoomFile::WaysStayOpen(Floor, Cells, Things);
}

bool FCataclysmPlacedThingRoom::TakeRoom(AActor& Thing, UCataclysmPlacedThingLook& Look)
{
	const FCataclysmPlacedThing& Row = *Look.Row();
	for (TActorIterator<ACataclysmDungeonFloor> It(Thing.GetWorld()); It; ++It)
	{
		if (IsValid(*It) && It->IsBuilt() && !MayStandAt(**It, Look.Row(), Thing.GetActorLocation(), SolidOn(**It, &Thing)))
		{
			UE_LOG(LogCataclysm, Log, TEXT("%s at %s would close a way or a squad's place, so it is walked through."), *Row.Name.ToString(),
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

UCapsuleComponent* FCataclysmPlacedThingRoom::GiveBody(AActor& Thing, const FCataclysmPlacedThing& Row)
{
	UCapsuleComponent* Body = NewObject<UCapsuleComponent>(&Thing);
	Body->InitCapsuleSize(RadiusOf(Row), HalfHeightOf(Row));
	Body->SetRelativeLocation(FVector(0.0f, 0.0f, HalfHeightOf(Row)));
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetCollisionObjectType(ECC_WorldDynamic);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Body->SetGenerateOverlapEvents(false);
	Body->CanCharacterStepUpOn = ECB_No;
	Body->SetCanEverAffectNavigation(false);
	Body->SetupAttachment(Thing.GetRootComponent());
	Body->RegisterComponent();
	return Body;
}

void FCataclysmPlacedThingRoom::GiveUpRoom(AActor& Thing, UCataclysmPlacedThingLook& Look)
{
	if (!Look.bTakesRoom)
	{
		return;
	}
	Look.bTakesRoom = false;
	if (UNavModifierComponent* Round = Thing.FindComponentByClass<UNavModifierComponent>())
	{
		Round->DestroyComponent();
	}
}
