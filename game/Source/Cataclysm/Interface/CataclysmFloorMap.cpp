// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmFloorMap.h"
#include "Interface/CataclysmHudScale.h"
#include "Interface/CataclysmSkillBar.h"

#include "Character/CataclysmEnemyCharacter.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmDungeonStairs.h"
#include "Dungeon/CataclysmFloorObject.h"
#include "Dungeon/CataclysmFunerealProcession.h"
#include "Dungeon/CataclysmSupplyWagon.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "EngineUtils.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmDroppedItem.h"
#include "Algo/StableSort.h"

const TCHAR* UCataclysmFloorMap::FloorHex = TEXT("D8D2C4");
const TCHAR* UCataclysmFloorMap::HouseHex = TEXT("15121F");
const TCHAR* UCataclysmFloorMap::PlayerHex = TEXT("FFFFFF");
const TCHAR* UCataclysmFloorMap::ExitHex = TEXT("F0B040");
const TCHAR* UCataclysmFloorMap::ObjectiveHex = TEXT("E05050");

bool UCataclysmFloorMap::LineOfSight(const FCataclysmFloorPlan& Plan, FIntPoint From, FIntPoint To)
{
	// BRESENHAM'S LINE ON THE GRID, asking every cell strictly between the two ends. The ends are not asked: the
	// player stands on one, and the other may be the wall the line ends at.
	int32 X = From.X;
	int32 Y = From.Y;
	const int32 DeltaX = FMath::Abs(To.X - From.X);
	const int32 DeltaY = -FMath::Abs(To.Y - From.Y);
	const int32 StepX = From.X < To.X ? 1 : -1;
	const int32 StepY = From.Y < To.Y ? 1 : -1;
	int32 Error = DeltaX + DeltaY;
	while (X != To.X || Y != To.Y)
	{
		const int32 Twice = 2 * Error;
		if (Twice >= DeltaY)
		{
			Error += DeltaY;
			X += StepX;
		}
		if (Twice <= DeltaX)
		{
			Error += DeltaX;
			Y += StepY;
		}
		if ((X != To.X || Y != To.Y) && !Plan.IsFloor(FIntPoint(X, Y)))
		{
			return false;
		}
	}
	return true;
}

bool UCataclysmFloorMap::IsSeen(const FCataclysmFloorPlan& Plan, const TBitArray<>& Seen, FIntPoint Cell)
{
	const int32 Index = Plan.IndexOf(Cell);
	return Index != INDEX_NONE && Seen.Num() == Plan.Width * Plan.Height && Seen[Index];
}

int32 UCataclysmFloorMap::RevealAround(const FCataclysmFloorPlan& Plan, TBitArray<>& Seen, FIntPoint From,
									   int32 RadiusCells)
{
	const int32 Cells = Plan.Width * Plan.Height;
	if (Seen.Num() != Cells)
	{
		Seen.Init(false, Cells);
	}
	// NOTHING IS SEEN FROM OFF THE FLOOR: off the grid (a hidden chamber's cells are), or a solid cell.
	if (!Plan.IsFloor(From) || RadiusCells < 0)
	{
		return 0;
	}

	int32 Newly = 0;
	const int32 RadiusSquared = RadiusCells * RadiusCells;
	for (int32 DeltaX = -RadiusCells; DeltaX <= RadiusCells; ++DeltaX)
	{
		for (int32 DeltaY = -RadiusCells; DeltaY <= RadiusCells; ++DeltaY)
		{
			if (DeltaX * DeltaX + DeltaY * DeltaY > RadiusSquared)
			{
				continue;
			}
			const FIntPoint Cell(From.X + DeltaX, From.Y + DeltaY);
			const int32 Index = Plan.IndexOf(Cell);
			if (Index == INDEX_NONE || Seen[Index] || !LineOfSight(Plan, From, Cell))
			{
				continue;
			}
			Seen[Index] = true;
			++Newly;
		}
	}
	return Newly;
}

/** The seen cells that `Drawn` names, as runs along cell Y. */
static TArray<FCataclysmFloorMapRun> SeenRunsOf(const FCataclysmFloorPlan& Plan, const TBitArray<>& Seen, TFunctionRef<bool(FIntPoint)> Drawn)
{
	TArray<FCataclysmFloorMapRun> Runs;
	if (Seen.Num() != Plan.Width * Plan.Height)
	{
		return Runs;
	}
	for (int32 X = 0; X < Plan.Width; ++X)
	{
		int32 First = INDEX_NONE;
		for (int32 Y = 0; Y <= Plan.Height; ++Y)
		{
			const FIntPoint Cell(X, Y);
			const bool bDrawn = Y < Plan.Height && Seen[Plan.IndexOf(Cell)] && Drawn(Cell);
			if (bDrawn && First == INDEX_NONE)
			{
				First = Y;
			}
			else if (!bDrawn && First != INDEX_NONE)
			{
				Runs.Add(FCataclysmFloorMapRun{X, First, Y - 1});
				First = INDEX_NONE;
			}
		}
	}
	return Runs;
}

TArray<FCataclysmFloorMapRun> UCataclysmFloorMap::RunsOf(const FCataclysmFloorPlan& Plan, const TBitArray<>& Seen)
{
	return SeenRunsOf(Plan, Seen, [&Plan](FIntPoint Cell) { return Plan.IsFloor(Cell); });
}

TArray<FCataclysmFloorMapRun> UCataclysmFloorMap::HouseRunsOf(const FCataclysmFloorPlan& Plan, const TBitArray<>& Seen)
{
	if (Plan.Town.IsEmpty() && Plan.Field.IsEmpty())
	{
		return {};
	}
	return SeenRunsOf(Plan, Seen, [&Plan](FIntPoint Cell)
	{
		// A TRENCH AS WELL, so that the ways over it are read at a glance. The plain below the brow is drawn no more than the depth is.
		const int32 Index = Plan.IndexOf(Cell);
		return Plan.HasASolidOn(Cell) || (Plan.Field.Cells.IsValidIndex(Index) && Plan.Field.Cells[Index] == ECataclysmFieldCell::Trench);
	});
}

FCataclysmFloorMapLayout UCataclysmFloorMap::LayoutFor(const FVector2D& ScreenPx)
{
	FCataclysmFloorMapLayout Layout;
	const float Width = static_cast<float>(ScreenPx.X);
	const float Height = static_cast<float>(ScreenPx.Y);
	Layout.Scale = UCataclysmHudScale::For(Width, Height);
	Layout.Centre = ScreenPx * 0.5;
	Layout.PxPerCell = PxPerCellAt1080 * Layout.Scale;

	// THE SHARE, CUT SO A MARK ON THE EDGE STAYS CLEAR OF THE SKILL BAR: see the header. The bar is centred along the
	// bottom, so its first box's top is every box's top.
	const float Share = FMath::Min(Width, Height) * AreaShareOfShorterSide * 0.5f;
	const float BarEdgeTop = static_cast<float>(UCataclysmSkillBar::BoxOriginFor(0, 1, Width, Height, Layout.Scale).Y)
		- SkillBarEdgePx * Layout.Scale;
	const float Clear = BarEdgeTop - (EdgeMarkReachPx() + ClearOfTheBarPx) * Layout.Scale - static_cast<float>(Layout.Centre.Y);
	Layout.HalfSide = FMath::Max(0.0f, FMath::Min(Share, Clear));
	return Layout;
}

float UCataclysmFloorMap::EdgeMarkReachPx()
{
	return FMath::Max3(FMath::Max(ExitMarkerPxAt1080, ObjectiveMarkerPxAt1080), FMath::Max(DropMarkerPxAt1080, TheRestMarkerPxAt1080),
					   FMath::Max3(ProcessionMarkerPxAt1080, SupplyWagonMarkerPxAt1080, MarkedPreyMarkerPxAt1080)) * 0.5f
		+ EdgeChevronPxAt1080 + 2.0f;
}

FVector2D UCataclysmFloorMap::ScreenOf(const FVector2D& CellPosition, const FVector2D& PlayerCell,
									   const FCataclysmFloorMapLayout& Layout)
{
	// +X IS UP AND +Y IS RIGHT, as the camera shows the world: it looks along world +X.
	const FVector2D Offset = CellPosition - PlayerCell;
	return Layout.Centre + FVector2D(Offset.Y, -Offset.X) * Layout.PxPerCell;
}

FBox2D UCataclysmFloorMap::BoxOf(const FCataclysmFloorMapRun& Run, const FVector2D& PlayerCell,
								 const FCataclysmFloorMapLayout& Layout)
{
	// A CELL REACHES HALF A CELL EACH SIDE OF ITS CENTRE.
	const FVector2D Near = ScreenOf(FVector2D(Run.X - 0.5, Run.FirstY - 0.5), PlayerCell, Layout);
	const FVector2D Far = ScreenOf(FVector2D(Run.X + 0.5, Run.LastY + 0.5), PlayerCell, Layout);
	return FBox2D(FVector2D(FMath::Min(Near.X, Far.X), FMath::Min(Near.Y, Far.Y)),
				  FVector2D(FMath::Max(Near.X, Far.X), FMath::Max(Near.Y, Far.Y)));
}

bool UCataclysmFloorMap::ClipToArea(FBox2D& Box, const FCataclysmFloorMapLayout& Layout)
{
	const FBox2D Area = Layout.Area();
	const FVector2D Min(FMath::Max(Box.Min.X, Area.Min.X), FMath::Max(Box.Min.Y, Area.Min.Y));
	const FVector2D Max(FMath::Min(Box.Max.X, Area.Max.X), FMath::Min(Box.Max.Y, Area.Max.Y));
	if (Min.X >= Max.X || Min.Y >= Max.Y)
	{
		return false;
	}
	Box = FBox2D(Min, Max);
	return true;
}

FVector2D UCataclysmFloorMap::MarkerAt(const FVector2D& CellPosition, const FVector2D& PlayerCell,
									   const FCataclysmFloorMapLayout& Layout, bool& bOutOnTheEdge)
{
	const FVector2D At = ScreenOf(CellPosition, PlayerCell, Layout);
	const FVector2D Offset = At - Layout.Centre;
	const double Furthest = FMath::Max(FMath::Abs(Offset.X), FMath::Abs(Offset.Y));
	bOutOnTheEdge = Furthest > Layout.HalfSide;
	if (!bOutOnTheEdge)
	{
		return At;
	}
	// ALONG THE SAME DIRECTION, scaled until its larger component reaches the square's edge.
	return Layout.Centre + Offset * (Layout.HalfSide / Furthest);
}

void UCataclysmFloorMap::FacingTriangle(const FVector2D& Centre, float YawDegrees, float SizePx,
										FVector2D OutCorners[3])
{
	// WORLD YAW TO THE MAP: world +X (yaw 0) is up the screen, world +Y (yaw 90) is right.
	const float Radians = FMath::DegreesToRadians(YawDegrees);
	const FVector2D Forward(FMath::Sin(Radians), -FMath::Cos(Radians));
	const FVector2D Side(-Forward.Y, Forward.X);
	OutCorners[0] = Centre + Forward * SizePx;
	OutCorners[1] = Centre - Forward * (SizePx * 0.6f) + Side * (SizePx * 0.6f);
	OutCorners[2] = Centre - Forward * (SizePx * 0.6f) - Side * (SizePx * 0.6f);
}

bool UCataclysmFloorMap::ShouldDraw(bool bShown, bool bHasFloor, bool bAFullScreenIsOpen)
{
	return bShown && bHasFloor && !bAFullScreenIsOpen;
}

bool UCataclysmFloorMap::MarksDrop(bool bIsGear, bool bIsGem, ECataclysmRarity Rarity, bool bCellSeen)
{
	if (!bCellSeen || !(bIsGear || bIsGem))
	{
		return false;
	}
	return Rarity >= LowestMarkedRarity;
}

TArray<FCataclysmFloorMapDrop> UCataclysmFloorMap::DropsToMark(UWorld* World, const ACataclysmDungeonFloor& Floor)
{
	TArray<FCataclysmFloorMapDrop> Marked;
	if (!World)
	{
		return Marked;
	}

	const UDataTable* Rarities = UCataclysmDropRoll::LoadGearRarityTable();
	const FCataclysmFloorPlan& Plan = Floor.GetPlan();
	for (TActorIterator<ACataclysmDroppedItem> It(World); It; ++It)
	{
		const ACataclysmDroppedItem* Drop = *It;
		const FVector2D CellPosition = Floor.CellPositionOfWorld(Drop->GetActorLocation());
		const FIntPoint Cell(FMath::RoundToInt(CellPosition.X), FMath::RoundToInt(CellPosition.Y));
		if (!MarksDrop(!Drop->IsAQuantity(), Drop->IsGem(), Drop->Rarity, IsSeen(Plan, Floor.SeenCells(), Cell)))
		{
			continue;
		}
		FCataclysmFloorMapDrop& Mark = Marked.AddDefaulted_GetRef();
		Mark.CellPosition = CellPosition;
		Mark.Rarity = Drop->Rarity;
		Mark.Colour = UCataclysmDropSpawner::ColourFor(Rarities, Drop->Rarity);
	}

	// COMMONEST FIRST, so the rarest is drawn last and on top. Stable, so drops of one rarity keep the world's order.
	Algo::StableSortBy(Marked, [](const FCataclysmFloorMapDrop& Mark) { return static_cast<int32>(Mark.Rarity); });
	return Marked;
}

void UCataclysmFloorMap::DiamondCorners(const FVector2D& Centre, float SizePx, FVector2D OutCorners[4])
{
	const float Half = SizePx * 0.5f;
	OutCorners[0] = Centre + FVector2D(0.0f, -Half);
	OutCorners[1] = Centre + FVector2D(Half, 0.0f);
	OutCorners[2] = Centre + FVector2D(0.0f, Half);
	OutCorners[3] = Centre + FVector2D(-Half, 0.0f);
}

bool UCataclysmFloorMap::ShowsTheStairs(bool bStairsStand, bool bCellSeen, float SecondsOnTheFloor, bool bFromTheStart)
{
	return bStairsStand && (bFromTheStart || bCellSeen || SecondsOnTheFloor >= StairsRevealSeconds);
}

const TCHAR* UCataclysmFloorMap::MarkedPreyHex = TEXT("7FE0FF");

bool UCataclysmFloorMap::MarkedPreyToMark(const ACataclysmDungeonGameMode& Mode, FVector2D& OutCellPosition)
{
	const ACataclysmEnemyCharacter* Prey = Mode.MarkedPreyNow();
	const ACataclysmDungeonFloor* Floor = Mode.CurrentFloor.Get();
	if (!Prey || !Floor || !Floor->IsBuilt())
	{
		return false;
	}
	OutCellPosition = Floor->CellPositionOfWorld(Prey->GetActorLocation());
	return true;
}

void UCataclysmFloorMap::GunsightEnds(const FVector2D& Centre, float SizePx, FVector2D OutEnds[8])
{
	// FROM THE RIM INWARD TO TWO FIFTHS OF THE WAY OUT, so the middle stays open round its square.
	const FVector2D Ways[4] = {FVector2D(0.0, -1.0), FVector2D(1.0, 0.0), FVector2D(0.0, 1.0), FVector2D(-1.0, 0.0)};
	for (int32 Index = 0; Index < 4; ++Index)
	{
		OutEnds[Index * 2] = Centre + Ways[Index] * (SizePx * 0.5f);
		OutEnds[Index * 2 + 1] = Centre + Ways[Index] * (SizePx * 0.2f);
	}
}

const TCHAR* UCataclysmFloorMap::TheRestHex = TEXT("B6F05A");

TArray<FVector2D> UCataclysmFloorMap::TheRestToMark(const ACataclysmDungeonGameMode& Mode)
{
	TArray<FVector2D> Out;
	const ACataclysmDungeonFloor* Floor = Mode.CurrentFloor.Get();
	if (!Floor || !Floor->IsBuilt() || !Mode.CleanSweepShowsTheRest())
	{
		return Out;
	}
	for (const ACataclysmEnemyCharacter* Enemy : Mode.FloorEnemiesStanding())
	{
		if (!Enemy->bIsMarkedPrey)
		{
			Out.Add(Floor->CellPositionOfWorld(Enemy->GetActorLocation()));
		}
	}
	return Out;
}

const TCHAR* UCataclysmFloorMap::ProcessionHex = TEXT("9FBFA0");

bool UCataclysmFloorMap::ProcessionToMark(const ACataclysmDungeonGameMode& Mode, FVector2D& OutCellPosition)
{
	const ACataclysmFunerealProcession* Procession = Mode.FunerealProcessionNow();
	const ACataclysmDungeonFloor* Floor = Mode.CurrentFloor.Get();
	if (!Procession || !Floor || !Floor->IsBuilt() || Procession->PhaseNow() == ECataclysmProcessionPhase::Broken
		|| Procession->PhaseNow() == ECataclysmProcessionPhase::Left)
	{
		return false;
	}
	OutCellPosition = Floor->CellPositionOfWorld(Procession->GroundPlace());
	return true;
}

const TCHAR* UCataclysmFloorMap::SupplyWagonHex = TEXT("E0C48C");

bool UCataclysmFloorMap::SupplyWagonToMark(const ACataclysmDungeonGameMode& Mode, FVector2D& OutCellPosition)
{
	const ACataclysmSupplyWagon* Wagon = Mode.SupplyWagonNow();
	const ACataclysmDungeonFloor* Floor = Mode.CurrentFloor.Get();
	if (!Wagon || !Floor || !Floor->IsBuilt() || Wagon->StateNow() == ECataclysmWagonState::Destroyed)
	{
		return false;
	}
	OutCellPosition = Floor->CellPositionOfWorld(Wagon->GroundPlace());
	return true;
}

TArray<FVector2D> UCataclysmFloorMap::SupplyWagonWayToMark(const ACataclysmDungeonGameMode& Mode)
{
	TArray<FVector2D> Out;
	FVector2D Unused;
	if (SupplyWagonToMark(Mode, Unused))
	{
		for (const FVector& Point : Mode.SupplyWagonNow()->WayYetToRoll())
		{
			Out.Add(Mode.CurrentFloor->CellPositionOfWorld(Point));
		}
	}
	return Out;
}

bool UCataclysmFloorMap::ClipLineToArea(FVector2D& From, FVector2D& To, const FCataclysmFloorMapLayout& Layout)
{
	const FBox2D Area = Layout.Area();
	const FVector2D Along = To - From;
	double Begins = 0.0;
	double Ends = 1.0;
	for (int32 Axis = 0; Axis < 2; ++Axis)
	{
		if (FMath::IsNearlyZero(Along[Axis]))
		{
			if (From[Axis] < Area.Min[Axis] || From[Axis] > Area.Max[Axis])
			{
				return false;
			}
			continue;
		}
		const double One = (Area.Min[Axis] - From[Axis]) / Along[Axis];
		const double Other = (Area.Max[Axis] - From[Axis]) / Along[Axis];
		Begins = FMath::Max(Begins, FMath::Min(One, Other));
		Ends = FMath::Min(Ends, FMath::Max(One, Other));
	}
	To = From + Along * Ends;
	From += Along * Begins;
	return Begins < Ends;
}

void UCataclysmFloorMap::WagonEnds(const FVector2D& Centre, float SizePx, FVector2D OutEnds[24])
{
	// A box and two wheels, each four sides. Middle and half size in shares of the length, down the screen.
	const FVector2D Parts[3][2] = {{FVector2D(0.0, -0.1), FVector2D(0.5, 0.25)},
								   {FVector2D(-0.28, 0.27), FVector2D(0.12, 0.12)},
								   {FVector2D(0.28, 0.27), FVector2D(0.12, 0.12)}};
	const FVector2D Round[4] = {FVector2D(-1.0, -1.0), FVector2D(1.0, -1.0), FVector2D(1.0, 1.0), FVector2D(-1.0, 1.0)};
	int32 End = 0;
	for (const FVector2D (&Part)[2] : Parts)
	{
		for (int32 Side = 0; Side < 4; ++Side)
		{
			OutEnds[End++] = Centre + (Part[0] + Part[1] * Round[Side]) * SizePx;
			OutEnds[End++] = Centre + (Part[0] + Part[1] * Round[(Side + 1) % 4]) * SizePx;
		}
	}
}

void UCataclysmFloorMap::CoffinCorners(const FVector2D& Centre, float SizePx, FVector2D OutCorners[6])
{
	// A coffin's six sides: narrow at the head, widest at the shoulders, narrowing to the foot. In shares of its height.
	static const FVector2D Shares[6] = {FVector2D(-0.14, -0.5), FVector2D(0.14, -0.5), FVector2D(0.25, -0.22),
										FVector2D(0.14, 0.5),	FVector2D(-0.14, 0.5), FVector2D(-0.25, -0.22)};
	for (int32 Index = 0; Index < 6; ++Index)
	{
		OutCorners[Index] = Centre + Shares[Index] * SizePx;
	}
}

FCataclysmFloorMapStairs UCataclysmFloorMap::StairsToMark(const ACataclysmDungeonGameMode& Mode)
{
	FCataclysmFloorMapStairs Marked;
	const ACataclysmDungeonFloor* Floor = Mode.CurrentFloor.Get();
	const ACataclysmDungeonStairs* Standing = Mode.Stairs.Get();
	if (!Floor || !Floor->IsBuilt() || !IsValid(Standing))
	{
		return Marked;
	}
	// FROM THE STAIRS ACTOR, NOT THE PLAN'S EXIT: the two are the same cell on an ordinary floor, and a cleared Horde
	// arena's stairwell stands in its middle (`ClearedArenasStairwellCell`), where the plan's exit is not.
	Marked.CellPosition = Floor->CellPositionOfWorld(Standing->GetActorLocation());
	const FIntPoint Cell(FMath::RoundToInt(Marked.CellPosition.X), FMath::RoundToInt(Marked.CellPosition.Y));
	Marked.bShown = ShowsTheStairs(true, IsSeen(Floor->GetPlan(), Floor->SeenCells(), Cell), Mode.SecondsOnThisFloor(),
								   Mode.TheTreeShowsTheStairs());
	Marked.bSealed = Mode.StairsSealedBy().Num() > 0;
	return Marked;
}

bool UCataclysmFloorMap::ShowsTheArrow(int32 StillNeeded)
{
	return StillNeeded > 0 && StillNeeded <= ArrowAtOrBelow;
}

FCataclysmFloorMapObjectives UCataclysmFloorMap::ObjectivesToMark(const ACataclysmDungeonGameMode& Mode,
																 const FVector2D& PlayerCell)
{
	using Effects = UCataclysmDungeonModifierEffects;
	using GameMode = ACataclysmDungeonGameMode;

	FCataclysmFloorMapObjectives Objectives;
	const ACataclysmDungeonFloor* Floor = Mode.CurrentFloor.Get();
	if (!Floor || !Floor->IsBuilt())
	{
		return Objectives;
	}

	// ONLY WHILE ITS RULE HOLDS THE STAIRS, so a creature that is a boss or a bearer by its kind but holds nothing -- a
	// Horde arena's boss, whose arena has no stairs to seal (`FloorBossGuardsTheStairsHere`) -- is not marked.
	const TArray<FName> Sealing = Mode.StairsSealedBy();
	const auto Seals = [&Sealing](const TCHAR* Key) { return Sealing.Contains(FName(Key)); };
	// EACH THING ONCE, though two rules name it: an Elite floor's boss is chosen first as an Infernal Seals bearer
	// (`ChooseTheSealBearers` takes the highest rungs first) and also seals the stairs as the floor's boss.
	TSet<const AActor*> Marked;
	const auto Mark = [&Objectives, &Marked, Floor](const AActor* Thing)
	{
		if (IsValid(Thing) && !Marked.Contains(Thing))
		{
			Marked.Add(Thing);
			Objectives.Marks.Add(Floor->CellPositionOfWorld(Thing->GetActorLocation()));
		}
	};
	if (Seals(Effects::InfernalSealsKey))
	{
		for (const ACataclysmEnemyCharacter* Bearer : Mode.InfernalSealBearersNow())
		{
			Mark(Bearer);
		}
	}
	if (Seals(Effects::SanctionedPassageKey))
	{
		Mark(Mode.DivineGateNow());
	}
	if (Seals(GameMode::HeavenlyCoreSealKey))
	{
		Mark(Mode.HeavenlyCoreNow());
	}
	if (Seals(GameMode::CataclysmBossSealKey))
	{
		Mark(Mode.CataclysmBossNow());
	}
	if (Seals(GameMode::RiftAltarsSealKey))
	{
		for (const ACataclysmEnemyCharacter* Altar : Mode.RiftAltarsStandingNow())
		{
			Mark(Altar);
		}
	}
	// A HOLLOW'S OPEN SEALS, all from the start; a shut one is no longer marked. 2026-12-23.
	if (Seals(GameMode::HollowSealKey))
	{
		for (const GameMode::FHollowSealHere& Seal : Mode.HollowSealsNow())
		{
			if (!Seal.Rules.IsShut())
			{
				Mark(Seal.Body.Get());
			}
		}
	}
	// THE WEAPONS OF WAR'S SIEGE, ALL FROM THE START AND NONE EVER GONE: a destroyed one is crossed out. 2027-01-01.
	for (const GameMode::FSiegeWeaponHere& Weapon : Mode.SiegeWeaponsNow())
	{
		if (Floor)
		{
			FCataclysmFloorMapObjectives::FWeapon& One = Objectives.Weapons.AddDefaulted_GetRef();
			One.Where = Floor->CellPositionOfWorld(Weapon.Where);
			One.bDestroyed = !GameMode::SiegeWeaponStands(Weapon);
		}
	}
	if (Seals(GameMode::RiftBossSealKey))
	{
		Mark(Mode.RiftBossNow());
	}
	if (Seals(GameMode::FloorBossSealKey))
	{
		Mark(Mode.FloorBossNow());
	}

	// THE ARROW, towards the counted creature nearest the player, once few enough are left.
	TArray<ACataclysmEnemyCharacter*> Counted;
	Objectives.StillNeeded = Mode.KillsStillNeededForTheStairs(Counted);
	if (!ShowsTheArrow(Objectives.StillNeeded))
	{
		return Objectives;
	}
	double Nearest = TNumericLimits<double>::Max();
	for (const ACataclysmEnemyCharacter* Creature : Counted)
	{
		if (!IsValid(Creature))
		{
			continue;
		}
		const FVector2D At = Floor->CellPositionOfWorld(Creature->GetActorLocation());
		const double Distance = FVector2D::DistSquared(At, PlayerCell);
		if (Distance < Nearest)
		{
			Nearest = Distance;
			Objectives.bArrow = true;
			Objectives.ArrowToward = At;
		}
	}
	return Objectives;
}

FVector2D UCataclysmFloorMap::EdgePointToward(const FVector2D& CellPosition, const FVector2D& PlayerCell,
											  const FCataclysmFloorMapLayout& Layout)
{
	const FVector2D Offset = ScreenOf(CellPosition, PlayerCell, Layout) - Layout.Centre;
	const double Furthest = FMath::Max(FMath::Abs(Offset.X), FMath::Abs(Offset.Y));
	if (Furthest <= UE_KINDA_SMALL_NUMBER)
	{
		return Layout.Centre;
	}
	return Layout.Centre + Offset * (Layout.HalfSide / Furthest);
}

void UCataclysmFloorMap::ChevronCorners(const FVector2D& Tip, const FVector2D& Centre, float SizePx,
										FVector2D OutCorners[3])
{
	const FVector2D Out = (Tip - Centre).GetSafeNormal();
	const FVector2D Side(-Out.Y, Out.X);
	OutCorners[0] = Tip;
	OutCorners[1] = Tip - Out * SizePx + Side * (SizePx * 0.6f);
	OutCorners[2] = Tip - Out * SizePx - Side * (SizePx * 0.6f);
}
