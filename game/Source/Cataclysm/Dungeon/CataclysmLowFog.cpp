// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmLowFog.h"

#include "AbilitySystem/CataclysmBurningFloor.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

const TCHAR* const ACataclysmLowFog::MaterialPath = TEXT("/Game/Effects/Materials/M_Death_LowFog.M_Death_LowFog");

namespace CataclysmLowFog
{
	/** The corners and triangles of one sheet or all of them. A corner's `UV` holds which sheet it is of and how much fog is there. */
	struct FSheets
	{
		TArray<FVector> Corners;
		TArray<int32> Triangles;
		TArray<FVector> Up;
		TArray<FVector2D> UVs;

		void Add(const FVector2D& Low, const FVector2D& High, int32 Sheet, const float (&Thick)[4])
		{
			const int32 First = Corners.Num();
			const FVector2D Places[] = {Low, FVector2D(High.X, Low.Y), High, FVector2D(Low.X, High.Y)};
			for (int32 Each = 0; Each < 4; ++Each)
			{
				Corners.Add(FVector(Places[Each], ACataclysmLowFog::SheetHeightsCm[Sheet]));
				Up.Add(FVector::UpVector);
				UVs.Add(FVector2D(Sheet, Thick[Each]));
			}
			Triangles.Append({First, First + 2, First + 1, First, First + 3, First + 2});
		}
	};
}

ACataclysmLowFog::ACataclysmLowFog()
{
	PrimaryActorTick.bCanEverTick = false;
	Drawn = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Sheets"));
	RootComponent = Drawn;
	Drawn->SetMobility(EComponentMobility::Movable);
	Drawn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Drawn->SetCollisionProfileName(TEXT("NoCollision"));
	Drawn->SetCanEverAffectNavigation(false);
	Drawn->SetCastShadow(false);
	// UNDER THE RED WARNINGS AND UNDER EVERY EFFECT, as the smoke of the lava islands is.
	Drawn->SetTranslucentSortPriority(FCataclysmEnemyVisuals::DrawnBeforeWarnings - 3);
	// NOT SEEN BEFORE IT HAS ITS LOOK: without one the engine would draw three grey sheets.
	Drawn->SetVisibility(false);
}

ACataclysmLowFog* ACataclysmLowFog::Lay(AActor& Owner, const ACataclysmDungeonFloor& Floor)
{
	using namespace CataclysmLowFog;
	const FCataclysmFloorPlan& Plan = Floor.GetPlan();
	if (!Owner.GetWorld() || !Plan.IsBuilt())
	{
		return nullptr;
	}
	const double Cell = FCataclysmFloorGenerator::CellSizeCm;
	const FVector Corner = Floor.WorldOfCell(FIntPoint(0, 0)) - FVector(Cell * 0.5, Cell * 0.5, 0.0);
	FActorSpawnParameters Always;
	// NOT THE GAME MODE'S OWN PART: that is hidden in game, and so is everything fastened to it.
	Always.Owner = &Owner;
	Always.ObjectFlags |= RF_Transient;
	Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmLowFog* const Fog = Owner.GetWorld()->SpawnActor<ACataclysmLowFog>(StaticClass(), FTransform(Corner), Always);
	if (!Fog)
	{
		return nullptr;
	}

	const auto IsFloorOf = [&Plan](int32 X, int32 Y) { return Plan.IsFloor(FIntPoint(X, Y)); };
	const bool bOpen = Floor.HasOpenEdge();
	FSheets Made;
	for (int32 Sheet = 0; Sheet < SheetCount; ++Sheet)
	{
		for (int32 Y = 0; Y < Plan.Height; ++Y)
		{
			for (int32 X = 0; X < Plan.Width; ++X)
			{
				if (!IsFloorOf(X, Y))
				{
					continue;
				}
				if (!bOpen)
				{
					// ONE STRIP FOR EVERY RUN OF CELLS SIDE BY SIDE: walls stand round them, which the fog reaches as it would.
					const int32 First = X;
					while (IsFloorOf(X + 1, Y))
					{
						++X;
					}
					Made.Add(FVector2D(First, Y) * Cell, FVector2D(X + 1, Y + 1) * Cell, Sheet, {1.0f, 1.0f, 1.0f, 1.0f});
					continue;
				}
				// WHERE THE FLOOR ENDS AT A DEPTH, THE FOG IS GONE BY THE EDGE: no sheet hangs out into the air with a straight side.
				const auto ThickAt = [&](int32 HalfX, int32 HalfY)
				{
					// EVERY CELL THAT TOUCHES THIS CORNER OF A QUARTER must be floor.
					return IsFloorOf((HalfX - 1) >> 1, (HalfY - 1) >> 1) && IsFloorOf(HalfX >> 1, (HalfY - 1) >> 1)
						&& IsFloorOf((HalfX - 1) >> 1, HalfY >> 1) && IsFloorOf(HalfX >> 1, HalfY >> 1) ? 1.0f : 0.0f;
				};
				for (int32 Quarter = 0; Quarter < 4; ++Quarter)
				{
					const int32 HalfX = 2 * X + Quarter % 2;
					const int32 HalfY = 2 * Y + Quarter / 2;
					Made.Add(FVector2D(HalfX, HalfY) * Cell * 0.5, FVector2D(HalfX + 1, HalfY + 1) * Cell * 0.5, Sheet,
							 {ThickAt(HalfX, HalfY), ThickAt(HalfX + 1, HalfY), ThickAt(HalfX + 1, HalfY + 1), ThickAt(HalfX, HalfY + 1)});
				}
			}
		}
	}
	Fog->Drawn->CreateMeshSection(0, Made.Corners, Made.Triangles, Made.Up, Made.UVs, TArray<FColor>(), TArray<FProcMeshTangent>(),
								  /*bCreateCollision=*/false);
	Fog->PutOnItsLook();
	return Fog;
}

void ACataclysmLowFog::PutOnItsLook()
{
	if (Drawn->GetVisibleFlag())
	{
		return;
	}
	UMaterialInterface* const Look = FCataclysmReadyAssets::Get<UMaterialInterface>(MaterialPath);
	if (!Look)
	{
		return;
	}
	UMaterialInstanceDynamic* const Paint = UMaterialInstanceDynamic::Create(Look, this);
	Paint->SetScalarParameterValue(TEXT("Most"), MostEachHides);
	Paint->SetScalarParameterValue(TEXT("Bright"), Bright);
	Paint->SetScalarParameterValue(TEXT("Left"), LeftOverWhatHurts);
	Drawn->SetMaterial(0, Paint);
	Drawn->SetVisibility(true);
}

void ACataclysmLowFog::ThinOverWhatHurts(const FVector& Near)
{
	Thinned.Reset();
	for (TActorIterator<ACataclysmGroundZone> It(GetWorld()); It; ++It)
	{
		if (IsValid(*It) && It->CanHurtThePlayer())
		{
			// A CIRCLE ROUND ALL OF IT, for a lane and a wedge too: a little fog less beside them hides nothing.
			const FCataclysmBurningShape Shape = It->ShapeOnTheFloor();
			Thinned.Add(FVector(Shape.Middle().X, Shape.Middle().Y, Shape.HalfSize().X));
		}
	}
	Thinned.Sort([&Near](const FVector& A, const FVector& B) { return FVector::Dist2D(A, Near) - A.Z < FVector::Dist2D(B, Near) - B.Z; });
	Thinned.SetNum(FMath::Min(Thinned.Num(), MostThinned));
	if (UMaterialInstanceDynamic* const Paint = Cast<UMaterialInstanceDynamic>(Drawn->GetMaterial(0)))
	{
		for (int32 Each = 0; Each < MostThinned; ++Each)
		{
			Paint->SetVectorParameterValue(*FString::Printf(TEXT("Thin%d"), Each), Thinned.IsValidIndex(Each) ? FLinearColor(Thinned[Each]) : FLinearColor(0.0f, 0.0f, 0.0f));
		}
	}
}
