// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmHollowSeals.h"

#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/SceneComponent.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmRoundMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

static TAutoConsoleVariable<float> CVarHollowSealSeconds(
	TEXT("Cataclysm.HollowSealSeconds"),
	0.0f,
	TEXT("How many seconds a seal of the Void's Quest dungeon is held until it shuts. 0 or less: the game's own 120. ")
	TEXT("Its four waves come at the start and after each quarter of it."),
	ECVF_Default);

// ---------------------------------------------------------------------------
// The rules, without a world
// ---------------------------------------------------------------------------

float FCataclysmHollowSeal::HoldSeconds()
{
	const float Tried = CVarHollowSealSeconds.GetValueOnGameThread();
	return Tried > 0.0f ? Tried : FullHoldSeconds;
}

int32 FCataclysmHollowSeal::CreaturesASeal()
{
	int32 All = 0;
	for (const FWave& Wave : TheWaves)
	{
		All += Wave.Creatures;
	}
	return All;
}

int32 FCataclysmHollowSeal::WaveOf(int32 Place, int32& OutPlaceInWave)
{
	OutPlaceInWave = Place;
	for (int32 Wave = 0; Wave < WavesASeal; ++Wave)
	{
		if (OutPlaceInWave < TheWaves[Wave].Creatures)
		{
			return Wave;
		}
		OutPlaceInWave -= TheWaves[Wave].Creatures;
	}
	return INDEX_NONE;
}

int32 FCataclysmHollowSeal::Called() const
{
	int32 All = 0;
	for (int32 Wave = 0; Wave < Waves; ++Wave)
	{
		All += TheWaves[Wave].Creatures;
	}
	return All;
}

FCataclysmHollowSeal::FAsked FCataclysmHollowSeal::Step(bool bPlayerOnIt, float Seconds, bool bWaveCreaturesLeft,
														int32 VoidlingsStanding)
{
	FAsked Asked;
	if (bShut || Seconds <= 0.0f)
	{
		return Asked;
	}
	if (!bPlayerOnIt)
	{
		// AS FAST AS IT FILLS. The voidlings' time stands still, so stepping off and on brings none sooner.
		Held = FMath::Max(0.0f, Held - Seconds);
		return Asked;
	}

	Held += Seconds;
	const float Hold = HoldSeconds();
	// EACH WAVE ONCE, by how many have come and never by the progress alone, so letting it fall and rise brings none again.
	// THE FIRST AT ONCE, at a share of nought. TWO IN ONE STEP when the progress passed two marks in it.
	while (Waves < WavesASeal && Held >= Hold * Waves / WavesASeal)
	{
		++Waves;
		++Asked.WavesCalled;
	}
	if (Asked.WavesCalled > 0 || bWaveCreaturesLeft)
	{
		SinceVoidlings = 0.0f;
	}
	else
	{
		SinceVoidlings += Seconds;
		if (SinceVoidlings >= SecondsBetweenVoidlings)
		{
			// NONE IS OWED for the time the most were there.
			SinceVoidlings = VoidlingsStanding < VoidlingsAtMost ? SinceVoidlings - SecondsBetweenVoidlings : 0.0f;
			Asked.bVoidling = VoidlingsStanding < VoidlingsAtMost;
		}
	}
	if (Held >= Hold)
	{
		bShut = true;
		Asked.bShutNow = true;
	}
	return Asked;
}

TArray<int32> FCataclysmHollowSeal::TakeNext(float Seconds, int32 Room)
{
	TArray<int32> Now;
	ToTheNextTurn = FMath::Max(0.0f, ToTheNextTurn - FMath::Max(0.0f, Seconds));
	if (ToTheNextTurn > UE_KINDA_SMALL_NUMBER || Waiting() <= 0)
	{
		return Now;
	}
	int32 Place = 0;
	const FWave& Wave = TheWaves[WaveOf(Gone, Place)];
	const int32 TurnEnds = FMath::Min(Wave.Creatures, (Place / Wave.Cracks + 1) * Wave.Cracks);
	while (Place < TurnEnds && Now.Num() < Room)
	{
		Now.Add(Gone++);
		++Place;
	}
	// A TURN CUT SHORT BY THE MOST ALIVE GOES ON AS SOON AS THERE IS ROOM.
	if (Place == TurnEnds)
	{
		ToTheNextTurn = SecondsBetweenTurns;
	}
	return Now;
}

void FCataclysmHollowSeal::RaiseToTheTable(int32 Wave, TArray<int32>& Rungs, const TArray<bool>& bIsAVoidling)
{
	constexpr int32 BossRung = ACataclysmEnemyCharacter::FirstBossRarityStep;
	const auto Raise = [&](int32 To, int32 Least)
	{
		int32 Have = 0;
		for (const int32 Rung : Rungs)
		{
			Have += Rung == To ? 1 : 0;
		}
		for (; Have < Least; ++Have)
		{
			int32 Best = INDEX_NONE;
			for (int32 Index = 0; Index < Rungs.Num(); ++Index)
			{
				if (Rungs[Index] >= To)
				{
					continue;
				}
				const auto Worth = [&](int32 One) { return Rungs[One] + (bIsAVoidling[One] ? 0 : 100); };
				Best = Best == INDEX_NONE || Worth(Index) > Worth(Best) ? Index : Best;
			}
			if (Best == INDEX_NONE)
			{
				return;
			}
			Rungs[Best] = To;
		}
	};
	if (Wave >= 0 && Wave < WavesASeal && Rungs.Num() == bIsAVoidling.Num())
	{
		Raise(BossRung, TheWaves[Wave].Bosses);
		Raise(BossRung - 1, TheWaves[Wave].LeastHeralds);
	}
}

void FCataclysmHollowSeal::Restore(float HeldThen, int32 WavesThen, int32 TakenThen, bool bShutThen)
{
	Held = FMath::Clamp(HeldThen, 0.0f, HoldSeconds());
	Waves = FMath::Clamp(WavesThen, 0, WavesASeal);
	Gone = FMath::Clamp(TakenThen, 0, Called());
	SinceVoidlings = 0.0f;
	ToTheNextTurn = 0.0f;
	bShut = bShutThen;
}

TArray<FIntPoint> FCataclysmHollowSeal::Cells(const FCataclysmFloorPlan& Plan, const TSet<FIntPoint>& Taken,
											  const TArray<FIntPoint>& Lights, FLaid& Out)
{
	const TArray<int32> FromTheEntrance = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
	const TArray<int32> FromTheStairs = CataclysmFloorDistancesFrom(Plan, Plan.Exit);
	const auto HasRoom = [&Plan, &Taken](const FIntPoint& Cell)
	{
		for (int32 Y = -1; Y <= 1; ++Y)
		{
			for (int32 X = -1; X <= 1; ++X)
			{
				const FIntPoint Beside = Cell + FIntPoint(X, Y);
				if (!Plan.IsFloor(Beside) || Taken.Contains(Beside))
				{
					return false;
				}
			}
		}
		return true;
	};
	const auto IsNearALight = [&Lights](const FIntPoint& Cell)
	{
		return Lights.ContainsByPredicate([&Cell](const FIntPoint& Light)
		{
			const double Away = FVector2D(Cell - Light).Size() * FCataclysmFloorGenerator::CellSizeCm;
			return Away >= LightNearestCm && Away <= LightFarthestCm;
		});
	};

	// HOW OFTEN AN ORDER OF THE CELLS IS TRIED BEFORE SOMETHING IS GIVEN UP: the first cell taken decides whether another
	// fits, and on a narrow floor many orders leave no place for one.
	constexpr int32 OrdersTried = 24;
	FRandomStream Stream(FCataclysmFloorGenerator::SeedForFloor(Plan.Seed, CellsSalt));
	TArray<FIntPoint> Best;
	for (const bool bRoom : {true, false})
	{
		for (int32 Apart = ApartCells; Apart >= 1; Apart /= 2)
		{
			TArray<FIntPoint> Possible;
			TArray<FIntPoint> ByALight;
			for (int32 Index = 0; Index < FromTheEntrance.Num(); ++Index)
			{
				const FIntPoint Cell = Plan.CellAt(Index);
				if (FromTheEntrance[Index] >= Apart && FromTheStairs[Index] >= FMath::Min(Apart, 3) && !Taken.Contains(Cell)
					&& (!bRoom || HasRoom(Cell)))
				{
					Possible.Add(Cell);
					if (IsNearALight(Cell))
					{
						ByALight.Add(Cell);
					}
				}
			}
			// THE FIRST `Near` OF THEM FROM THE CELLS BY A LIGHT, the others from all.
			for (int32 Near = ByALight.IsEmpty() ? 0 : SealsAFloor; Near >= 0; --Near)
			{
				for (int32 Order = 0; Order < OrdersTried && Possible.Num() >= SealsAFloor; ++Order)
				{
					TArray<FIntPoint> Chosen;
					TArray<TArray<int32>> Walks;
					while (Chosen.Num() < SealsAFloor)
					{
						const TArray<FIntPoint> Left = (Chosen.Num() < Near ? ByALight : Possible).FilterByPredicate(
							[&](const FIntPoint& Cell)
							{
								return !Walks.ContainsByPredicate(
									[&](const TArray<int32>& From) { return From[Plan.IndexOf(Cell)] < Apart; });
							});
						if (Left.IsEmpty())
						{
							break;
						}
						Chosen.Add(Left[Stream.RandRange(0, Left.Num() - 1)]);
						Walks.Add(CataclysmFloorDistancesFrom(Plan, Chosen.Last()));
					}
					if (Chosen.Num() > Best.Num())
					{
						Best = MoveTemp(Chosen);
						Out.Apart = Apart;
						Out.bRoom = bRoom;
						Out.NearALight = 0;
						for (const FIntPoint& Cell : Best)
						{
							Out.NearALight += IsNearALight(Cell) ? 1 : 0;
						}
					}
					if (Best.Num() == SealsAFloor)
					{
						return Best;
					}
				}
			}
		}
	}
	return Best;
}

TArray<FIntPoint> FCataclysmHollowSeal::CrackCells(const FCataclysmFloorPlan& Plan, FIntPoint Seal, int32 Count,
												   FRandomStream& Stream)
{
	const TArray<int32> Steps = CataclysmFloorDistancesFrom(Plan, Seal);
	const float CellCm = FCataclysmFloorGenerator::CellSizeCm;
	const int32 LongestWalk = FMath::CeilToInt32(2.0f * RiseFarthestCm / CellCm);
	TArray<FIntPoint> Band;
	TArray<FIntPoint> Beside;
	for (int32 Index = 0; Index < Steps.Num(); ++Index)
	{
		if (Steps[Index] <= 0 || Steps[Index] > LongestWalk)
		{
			continue;
		}
		const FIntPoint Cell = Plan.CellAt(Index);
		if (FMath::Max(FMath::Abs(Cell.X - Plan.Exit.X), FMath::Abs(Cell.Y - Plan.Exit.Y)) <= 1)
		{
			// NOT ON THE STAIRS NOR BESIDE THEM, where a last floor's boss lies.
			continue;
		}
		const double Away = FVector2D(Cell - Seal).Size() * CellCm;
		if (Away >= RiseNearestCm && Away <= RiseFarthestCm)
		{
			Band.Add(Cell);
		}
		else if (Steps[Index] <= 3)
		{
			Beside.Add(Cell);
		}
	}
	const TArray<FIntPoint>& From = Band.IsEmpty() ? Beside : Band;
	TArray<FIntPoint> Out;
	if (From.IsEmpty())
	{
		return Out;
	}

	// ONE AT RANDOM, AND THEN EACH TIME THE CELL WHOSE DIRECTION IS FURTHEST FROM EVERY CRACK THERE IS, so that four lie on
	// four sides wherever the floor has four.
	TArray<FIntPoint> Free = From;
	int32 Next = Stream.RandRange(0, Free.Num() - 1);
	while (Out.Num() < Count)
	{
		Out.Add(Free[Next]);
		Free.RemoveAt(Next);
		if (Free.IsEmpty())
		{
			Free = From;
		}
		double Furthest = -1.0;
		for (int32 Which = 0; Which < Free.Num(); ++Which)
		{
			const FVector2D Way = FVector2D(Free[Which] - Seal).GetSafeNormal();
			double Nearest = 4.0;
			for (const FIntPoint& Crack : Out)
			{
				Nearest = FMath::Min(Nearest, (FVector2D(Crack - Seal).GetSafeNormal() - Way).SizeSquared());
			}
			if (Nearest > Furthest)
			{
				Furthest = Nearest;
				Next = Which;
			}
		}
	}
	return Out;
}

// ---------------------------------------------------------------------------
// The seal as it is seen
// ---------------------------------------------------------------------------

namespace
{
	/** NAMED FOR THIS FILE: an anonymous namespace is shared by every file of a unity build. */
	void PaintAHollowSealsPart(UProceduralMeshComponent& Part, int32 Section, const FCataclysmRoundMesh& Mesh,
							   UMaterialInterface* Paint, AActor* Outer)
	{
		Part.CreateMeshSection(Section, Mesh.Positions, Mesh.Triangles, Mesh.Normals, Mesh.UVs, TArray<FColor>(),
							   TArray<FProcMeshTangent>(), /*bCreateCollision=*/false);
		if (UMaterialInstanceDynamic* Made = Paint ? UMaterialInstanceDynamic::Create(Paint, Outer) : nullptr)
		{
			// DRAWN WHOLE, or the material's band test draws it transparent once the world clock runs.
			ACataclysmTelegraphMarker::DrawWhole(Made);
			Made->SetScalarParameterValue(TEXT("Opacity"), 0.9f);
			Part.SetMaterial(Section, Made);
		}
	}

	void ColourAHollowSealsPart(const UProceduralMeshComponent& Part, int32 Section, const FLinearColor& Colour)
	{
		if (UMaterialInstanceDynamic* Made = Cast<UMaterialInstanceDynamic>(Part.GetMaterial(Section)))
		{
			Made->SetVectorParameterValue(TEXT("Colour"), Colour);
		}
	}
}

const TCHAR* const ACataclysmHollowSeal::OpenHex = TEXT("6B3FA0");
const TCHAR* const ACataclysmHollowSeal::ShutHex = TEXT("EFE4FF");

ACataclysmHollowSeal::ACataclysmHollowSeal()
{
	PrimaryActorTick.bCanEverTick = false;

	Middle = CreateDefaultSubobject<USceneComponent>(TEXT("Middle"));
	RootComponent = Middle;
	Middle->SetMobility(EComponentMobility::Movable);
	Slab = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Slab"));
	Eye = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Eye"));
	// UNDER AN ATTACK'S MARKER, which is drawn at 0, and the eye over the slab.
	int32 Priority = -2;
	for (UProceduralMeshComponent* Part : {Slab.Get(), Eye.Get()})
	{
		Part->SetupAttachment(Middle);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCollisionProfileName(TEXT("NoCollision"));
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCastShadow(false);
		Part->SetTranslucentSortPriority(Priority++);
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
		TEXT("/Game/Effects/M_TelegraphMarker.M_TelegraphMarker"));
	if (Material.Succeeded())
	{
		Paint = Material.Object;
	}
}

ACataclysmHollowSeal* ACataclysmHollowSeal::Raise(UWorld* World, const FVector& Where)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmHollowSeal* Seal = World->SpawnActor<ACataclysmHollowSeal>(
		ACataclysmHollowSeal::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
	if (!Seal)
	{
		return nullptr;
	}

	constexpr int32 Sides = 48;
	const double Outer = FCataclysmHollowSeal::RadiusCm;
	const double Inner = Outer - RimWidthCm;
	FCataclysmRoundMesh Stone;
	CataclysmRoundMesh::AddFlatArc(Stone, 0.0, Inner, 0.0, 360.0, DrawnHeightCm, Sides);
	FCataclysmRoundMesh Rim;
	CataclysmRoundMesh::AddFlatArc(Rim, Inner, Outer, 0.0, 360.0, DrawnHeightCm, Sides);
	FCataclysmRoundMesh Open;
	CataclysmRoundMesh::AddFlatArc(Open, 0.0, Inner * 0.8, 0.0, 360.0, DrawnHeightCm + 0.5, Sides);
	PaintAHollowSealsPart(*Seal->Slab, 0, Stone, Seal->Paint, Seal);
	PaintAHollowSealsPart(*Seal->Slab, 1, Rim, Seal->Paint, Seal);
	PaintAHollowSealsPart(*Seal->Eye, 0, Open, Seal->Paint, Seal);
	Seal->Draw();
	return Seal;
}

void ACataclysmHollowSeal::Draw()
{
	const FLinearColor Violet(FColor::FromHex(OpenHex));
	const FLinearColor Pale(FColor::FromHex(ShutHex));
	const bool bShut = Shown >= 1.0f;
	ColourAHollowSealsPart(*Slab, 0, FLinearColor::Black);
	ColourAHollowSealsPart(*Slab, 1, bShut ? Pale : Violet);
	ColourAHollowSealsPart(*Eye, 0, bShut ? Pale : Violet);
	// THE LIDS: the eye narrows to a line, which stays, so that a shut seal is still seen to be an eye.
	Eye->SetRelativeScale3D(FVector(FMath::Max(0.04f, 1.0f - Shown), 1.0f, 1.0f));
}

void ACataclysmHollowSeal::ShowProgress(float Share)
{
	const float Now = FMath::Clamp(Share, 0.0f, 1.0f);
	if (Now != Shown)
	{
		Shown = Now;
		Draw();
	}
}
