// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmIslandGround.h"

#include "Cataclysm.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmIslandAir.h"
#include "Dungeon/CataclysmIslandTerrain.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace CataclysmIslandGround
{
	/** How thick the ground is drawn. */
	constexpr float SlabCm = 40.0f;

	/** Kept free round a thing inside its cells. */
	constexpr float InsetCm = 25.0f;

	/** How far past the grid the lava is drawn: as far as the aiming surface reaches. */
	constexpr float LavaMarginCm = ACataclysmOpenGround::AimSurfaceMarginCm;

	const FIntPoint Steps[4] = {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)};

	/** So many cells of lava lie behind a horn, as the camera looks. */
	constexpr int32 ClearBehindAHorn = 2;

	/** Where a horn's foot stands: past the road's beam, and before the road's corner. */
	constexpr double HornOutCm = 32.0;
	constexpr double HornFromTheCornerCm = 70.0;

	/** The old stone road is left only so near where the player comes in. Elsewhere the lava has covered it. */
	constexpr double OldRoadCm = 1500.0;

	/** The broken lava's models: a short and a long one for what is solid, two for the land, a hill, two loose groups of single blocks, and two blocks of 40 cm by themselves. */
	constexpr int32 LandHeap = 2;
	constexpr int32 HillHeap = 4;
	constexpr int32 LooseHeap = 5;
	constexpr int32 LoneBlock = 7;
	constexpr int32 HeapForms = 9;

	/** WHICH WAY A SIDE'S PIECE IS TURNED: its models have their outer side at -Y, and then run on toward +X. */
	double TurnedOut(const FIntPoint& Out)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(static_cast<double>(Out.X), -static_cast<double>(Out.Y)));
	}

	/** Every cell of the roads of iron. */
	TSet<FIntPoint> IronCellsOf(const FCataclysmIslandPlan& Islands)
	{
		TSet<FIntPoint> Iron;
		for (const FCataclysmIslandRoad& Road : Islands.Roads)
		{
			for (int32 Y = Road.Cells.Min.Y; Road.bIron && Y < Road.Cells.Max.Y; ++Y)
			{
				for (int32 X = Road.Cells.Min.X; X < Road.Cells.Max.X; ++X)
				{
					Iron.Add(FIntPoint(X, Y));
				}
			}
		}
		return Iron;
	}

	/** How high a thing is. WHAT IS HIGH STANDS ONLY WHERE NO WALKED GROUND LIES STRAIGHT BEHIND IT: the plan sees to that. */
	float HighOf(ECataclysmIslandCell Kind)
	{
		switch (Kind)
		{
		case ECataclysmIslandCell::Furnace: return 470.0f;
		case ECataclysmIslandCell::Cage: return 250.0f;
		case ECataclysmIslandCell::House: return 287.0f;
		case ECataclysmIslandCell::Crag: return 407.0f;
		case ECataclysmIslandCell::Anvil: return 80.0f;
		case ECataclysmIslandCell::Rubble: return 65.0f;
		default: return ACataclysmOpenGround::LowCm;
		}
	}
}

TConstArrayView<FCataclysmGroundPieceKind> ACataclysmIslandGround::Kinds() const
{
	// WHAT HAS NO MODEL OF ITS OWN is a box with this many squares, and grey where it has no material of its own either.
	static const FCataclysmGroundPieceKind Pieces[] = {
		{1, 1, false, 0.20f},	 // Ground: 12 triangles
		{WholeCobbles + SideCobbles + EndCobbles, 1, false, 0.30f},	 // Cobble
		{3, 9, false, 0.26f},	 // RoadStone
		{WideShards + NarrowShards, 1, false, 0.26f},	 // RoadShard
		{4, 3, false, 0.42f},	 // Plate
		{4, 3, true, 0.42f},	 // Rail
		{1, 2, false, 0.10f},	 // Pile: 48
		{1, 1, false, 0.03f},	 // Lava: 12
		{6, 3, false, 0.06f},	 // Block
		{1, 1, true, 0.13f},	 // Furnace
		{4, 1, true, 0.10f},	 // Cage
		{1, 1, true, 0.08f},	 // Anvil
		{2, 1, true, 0.16f},	 // Spikes
		{2, 1, true, 0.10f},	 // Horn
		{3, 1, true, 0.34f},	 // House
		{1, 1, true, 0.38f},	 // Well
		{1, 1, true, 0.30f},	 // Cart
		{2, 1, true, 0.10f},	 // Tree
		{3, 1, true, 0.12f},	 // Crag
		{CataclysmIslandGround::HeapForms, 1, true, 0.06f},	 // Heap
		{3, 4, false, 0.15f},	 // Clod: a block, small and on the ground
		{1, 1, true, 0.12f},	 // Statue
	};
	static_assert(UE_ARRAY_COUNT(Pieces) == static_cast<int32>(ECataclysmIslandPiece::Count),
				  "every kind of piece needs its models");
	return Pieces;
}

FVector ACataclysmIslandGround::Shaped(int32 Kind, int32 Form, const FVector& At) const
{
	const FVector Asked = At * 4.0 + FVector(Form * 17.3 + 0.5, Kind * 9.1 + 0.5, 0.5);
	const double Rough = FMath::PerlinNoise3D(Asked);
	const double Fine = FMath::PerlinNoise3D(Asked * 3.0);
	const double Up = At.Z + 0.5;
	switch (static_cast<ECataclysmIslandPiece>(Kind))
	{
	case ECataclysmIslandPiece::Clod:
		return At * (0.85 + 0.45 * Rough + 0.15 * Fine) * FVector(1.0, 1.0, 1.0 - 0.1 * Up);
	default:
		return At;
	}
}

FString ACataclysmIslandGround::AssetPath(const FString& Name)
{
	return FString::Printf(TEXT("/Game/Models/LavaIslands/%s.%s"), *Name, *Name);
}

FString ACataclysmIslandGround::ModelName(int32 Kind, int32 Form)
{
	FString Name;
	switch (static_cast<ECataclysmIslandPiece>(Kind))
	{
	case ECataclysmIslandPiece::Cobble:
	{
		const TCHAR* const Names[] = {TEXT("SM_Lava_cobble_%d"), TEXT("SM_Lava_cobble_side_%d"), TEXT("SM_Lava_cobble_end_%d")};
		int32 Which = Form;
		int32 Group = 0;
		for (const int32 Many : {WholeCobbles, SideCobbles})
		{
			if (Which < Many)
			{
				break;
			}
			Which -= Many;
			++Group;
		}
		Name = FString(Names[Group]).Replace(TEXT("%d"), *FString::FromInt(Which + 1));
		break;
	}
	case ECataclysmIslandPiece::RoadShard:
		Name = Form < WideShards ? FString::Printf(TEXT("SM_Lava_slabs_end_%d"), Form + 1) : FString::Printf(TEXT("SM_Lava_slabs_edge_%d"), Form - WideShards + 1);
		break;
	case ECataclysmIslandPiece::RoadStone: Name = FString::Printf(TEXT("SM_Lava_slabs_%d"), Form + 1); break;
	case ECataclysmIslandPiece::Plate: Name = FString::Printf(TEXT("SM_Lava_plates_%d"), Form + 1); break;
	case ECataclysmIslandPiece::Rail:
		Name = Form == LastRail ? TEXT("SM_Lava_rail_end")
			: Form == TornRail	? TEXT("SM_Lava_rail_torn")
								: FString::Printf(TEXT("SM_Lava_rail_%d"), Form + 1);
		break;
	case ECataclysmIslandPiece::Block:
	case ECataclysmIslandPiece::Clod: Name = FString::Printf(TEXT("SM_Lava_block_%d"), Form + 1); break;
	case ECataclysmIslandPiece::Furnace: Name = TEXT("SM_Lava_furnace"); break;
	case ECataclysmIslandPiece::Cage: Name = Form == TornCage ? TEXT("SM_Lava_cage_low") : FString::Printf(TEXT("SM_Lava_cage_%d"), Form + 1); break;
	case ECataclysmIslandPiece::Anvil: Name = TEXT("SM_Lava_anvil"); break;
	case ECataclysmIslandPiece::Spikes: Name = FString::Printf(TEXT("SM_Lava_spikes_%d"), Form + 1); break;
	case ECataclysmIslandPiece::Horn: Name = FString::Printf(TEXT("SM_Lava_horn_%d"), Form + 1); break;
	case ECataclysmIslandPiece::House: Name = Form == LowHouse ? TEXT("SM_Lava_house_low") : FString::Printf(TEXT("SM_Lava_house_%d"), Form + 1); break;
	case ECataclysmIslandPiece::Well: Name = TEXT("SM_Lava_well"); break;
	case ECataclysmIslandPiece::Cart: Name = TEXT("SM_Lava_cart"); break;
	case ECataclysmIslandPiece::Tree: Name = FString::Printf(TEXT("SM_Lava_tree_%d"), Form + 1); break;
	case ECataclysmIslandPiece::Crag: Name = FString::Printf(TEXT("SM_Lava_crag_%d"), Form + 1); break;
	case ECataclysmIslandPiece::Heap: Name = FString::Printf(TEXT("SM_Lava_heap_%d"), Form + 1); break;
	case ECataclysmIslandPiece::Statue: Name = TEXT("SM_Lava_statue"); break;
	default: break;
	}
	return Name;
}

UStaticMesh* ACataclysmIslandGround::OwnModel(int32 Kind, int32 Form)
{
	const FString Name = ModelName(Kind, Form);
	return Name.IsEmpty() ? nullptr : LoadObject<UStaticMesh>(nullptr, *AssetPath(Name));
}

TArray<FString> ACataclysmIslandGround::Files()
{
	TArray<FString> All;
	const TConstArrayView<FCataclysmGroundPieceKind> Pieces = GetDefault<ACataclysmIslandGround>()->Kinds();
	for (int32 Kind = 0; Kind < Pieces.Num(); ++Kind)
	{
		for (int32 Form = 0; Form < Pieces[Kind].Forms; ++Form)
		{
			if (const FString Name = ModelName(Kind, Form); !Name.IsEmpty())
			{
				All.AddUnique(AssetPath(Name));
			}
		}
	}
	for (const TCHAR* Look : {TEXT("M_Lava_Ground"), TEXT("M_Lava_Lava"), TEXT("M_Lava_Iron"), TEXT("M_Lava_Broken"), TEXT("M_Lava_Rubble"), TEXT("MI_Lava_Statue"),
							  TEXT("M_Lava_AirFlakes"), TEXT("M_Lava_AirSmoke"), TEXT("M_Lava_AirSparks")})
	{
		All.Add(AssetPath(Look));
	}
	return All;
}

UMaterialInterface* ACataclysmIslandGround::BrokenRock(float Bright, float Tiles, float Glow)
{
	UMaterialInterface* Rock = LoadObject<UMaterialInterface>(nullptr, *AssetPath(TEXT("M_Lava_Broken")));
	UMaterialInstanceDynamic* Own = Rock ? UMaterialInstanceDynamic::Create(Rock, this) : nullptr;
	if (Own)
	{
		Own->SetScalarParameterValue(TEXT("Bright"), Bright);
		Own->SetScalarParameterValue(TEXT("Tiles"), Tiles);
		Own->SetScalarParameterValue(TEXT("Glow"), Glow);
		Own->SetScalarParameterValue(TEXT("LavaAt"), static_cast<float>(GetActorLocation().Z) - LavaBelowCm);
		Levelled.Add(Own);
	}
	return Own;
}

UMaterialInterface* ACataclysmIslandGround::AtTheLava(const TCHAR* Name)
{
	UMaterialInterface* const Look = LoadObject<UMaterialInterface>(nullptr, *AssetPath(Name));
	// THE NEXT FLOOR TAKES THE ONE THAT IS THERE, or there would be one more with every floor of a dungeon.
	for (UMaterialInstanceDynamic* Each : Levelled)
	{
		if (Look && Each && Each->Parent == Look)
		{
			return Each;
		}
	}
	UMaterialInstanceDynamic* const Own = Look ? UMaterialInstanceDynamic::Create(Look, this) : nullptr;
	if (Own)
	{
		const float At = static_cast<float>(GetActorLocation().Z) - LavaBelowCm;
		Own->SetScalarParameterValue(TEXT("BuiltAt"), At);
		Own->SetScalarParameterValue(TEXT("LavaAt"), At);
		Levelled.Add(Own);
	}
	return Own;
}

void ACataclysmIslandGround::SetLavaLevel(float BelowCm)
{
	for (UMaterialInstanceDynamic* Look : Levelled)
	{
		if (Look)
		{
			Look->SetScalarParameterValue(TEXT("LavaAt"), static_cast<float>(GetActorLocation().Z) - BelowCm);
		}
	}
}

void ACataclysmIslandGround::ShowAir(bool bShown)
{
	for (UStaticMeshComponent* Part : Air)
	{
		if (Part)
		{
			Part->SetVisibility(bShown);
		}
	}
	for (UMaterialInstanceDynamic* Look : Levelled)
	{
		if (Look)
		{
			Look->SetScalarParameterValue(TEXT("Haze"), bShown ? 1.0f : 0.0f);
		}
	}
}

UMaterialInterface* ACataclysmIslandGround::OwnLook(int32 Kind, int32 Form)
{
	const auto Look = [](const TCHAR* Name) { return LoadObject<UMaterialInterface>(nullptr, *AssetPath(Name)); };
	switch (static_cast<ECataclysmIslandPiece>(Kind))
	{
	case ECataclysmIslandPiece::Ground: return AtTheLava(TEXT("M_Lava_Ground"));
	case ECataclysmIslandPiece::Lava: return AtTheLava(TEXT("M_Lava_Lava"));
	case ECataclysmIslandPiece::Plate:
	case ECataclysmIslandPiece::Rail:
	case ECataclysmIslandPiece::Pile: return Look(TEXT("M_Lava_Iron"));
	case ECataclysmIslandPiece::Cobble: return BrokenRock(0.27f, 1.0f, 0.0f);
	case ECataclysmIslandPiece::RoadStone:
	case ECataclysmIslandPiece::RoadShard: return BrokenRock(0.24f, 1.0f, 0.0f);
	case ECataclysmIslandPiece::Clod: return BrokenRock(0.10f, 0.35f, 0.0f);
	case ECataclysmIslandPiece::Heap: return AtTheLava(TEXT("M_Lava_Rubble"));
	case ECataclysmIslandPiece::Block: return BrokenRock(0.16f, 0.8f, 1.0f);
	// ITS FIRST SLOT IS ITS STONE, whose foot the lava lights. Its iron keeps what it was imported with.
	case ECataclysmIslandPiece::Statue: return AtTheLava(TEXT("MI_Lava_Statue"));
	// THE LARGE THINGS wear what they were imported with.
	default: return nullptr;
	}
}

void ACataclysmIslandGround::RaiseMore(const FCataclysmFloorPlan& Plan)
{
	const double Began = FPlatformTime::Seconds();
	for (const TArray<TObjectPtr<UStaticMeshComponent>>* Last : {&Shores, &Air})
	{
		for (UStaticMeshComponent* Part : *Last)
		{
			if (Part)
			{
				Part->DestroyComponent();
			}
		}
	}
	Shores.Reset();
	Air.Reset();
	const TSharedPtr<FCataclysmIslandTerrain> Made = Land.IsValid() ? Land : MakeShared<FCataclysmIslandTerrain>(FCataclysmIslandTerrain::Of(Plan, LavaBelowCm));
	Land.Reset();
	// ROUND EVERY STONE AND EVERY PILE that is wide enough to be seen to turn it.
	Made->RunRound(InTheLava);
	InTheLava.Reset();
	Runs = Made->Picture();
	Lands = Made->Lands(OldRoad);
	OldRoad.Reset();
	const FVector From = GetActorLocation();
	// MADE BEFORE THE PICTURES ARE HANDED OUT, or the land would not know where the lava and the walked ground are.
	UMaterialInterface* const LandLook = AtTheLava(TEXT("M_Lava_Ground"));
	for (UStaticMeshComponent* Part : FCataclysmIslandAir().Raise(*this, *Made, Levelled))
	{
		Air.Add(Part);
	}
	for (UMaterialInstanceDynamic* Look : Levelled)
	{
		if (Look && Runs && Lands)
		{
			// THE MIDDLE OF THE PICTURE'S FIRST POINT is the first place of the grid.
			const double Half = 0.5 * FCataclysmIslandTerrain::StepCm;
			Look->SetTextureParameterValue(TEXT("Runs"), Runs);
			Look->SetTextureParameterValue(TEXT("Lands"), Lands);
			Look->SetScalarParameterValue(TEXT("FromX"), static_cast<float>(From.X + Made->Corner.X - Half));
			Look->SetScalarParameterValue(TEXT("FromY"), static_cast<float>(From.Y + Made->Corner.Y - Half));
			Look->SetScalarParameterValue(TEXT("SpanX"), static_cast<float>(Made->Wide * FCataclysmIslandTerrain::StepCm));
			Look->SetScalarParameterValue(TEXT("SpanY"), static_cast<float>(Made->Deep * FCataclysmIslandTerrain::StepCm));
			Look->SetScalarParameterValue(TEXT("FloorAt"), static_cast<float>(From.Z));
		}
	}
	// THE LAND IS MADE FOR THIS LEVEL, whatever the floor before had come to.
	SetLavaLevel(LavaBelowCm);
	ShowAir(FCataclysmIslandAir::IsShown());
	TArray<UStaticMesh*> Models;
	Made->MakeModels(this, Plan, LandLook, Models);
	for (UStaticMesh* Model : Models)
	{
		UStaticMeshComponent* Shore = NewObject<UStaticMeshComponent>(this);
		Shore->SetMobility(PiecesMobility);
		Shore->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shore->SetCanEverAffectNavigation(false);
		Shore->SetStaticMesh(Model);
		Shore->SetupAttachment(GetRootComponent());
		AddInstanceComponent(Shore);
		Shore->RegisterComponent();
		Shores.Add(Shore);
	}
	UE_LOG(LogCataclysm, Log, TEXT("%s: the land in %d parts of %lld triangles made in %.0f ms"), PlaceName(), Shores.Num(), MoreTriangles(),
		   (FPlatformTime::Seconds() - Began) * 1000.0);
}

int64 ACataclysmIslandGround::MoreTriangles() const
{
	int64 Triangles = 0;
	for (const UStaticMeshComponent* Shore : Shores)
	{
		Triangles += Shore && Shore->GetStaticMesh() ? Shore->GetStaticMesh()->GetNumTriangles(0) : 0;
	}
	return Triangles;
}

TArray<FCataclysmIslandSolid> ACataclysmIslandGround::SolidsOf(const FCataclysmFloorPlan& Plan)
{
	using namespace CataclysmIslandGround;
	TArray<FCataclysmIslandSolid> Found;
	const float Cell = FCataclysmFloorGenerator::CellSizeCm;
	for (const FCataclysmIslandThing& Thing : Plan.Islands.Things)
	{
		FCataclysmIslandSolid Solid;
		Solid.Kind = Thing.Kind;
		Solid.bLow = FCataclysmIslandPlan::IsLow(Thing.Kind) || HidesWalkedGround(Plan, Thing.Cells);
		Solid.Foot = FromTheMiddle(Plan, (Thing.Cells.Min.X + Thing.Cells.Max.X) * 0.5,
								   (Thing.Cells.Min.Y + Thing.Cells.Max.Y) * 0.5);
		Solid.Size = FVector(Thing.Cells.Width() * Cell - 2.0f * InsetCm, Thing.Cells.Height() * Cell - 2.0f * InsetCm,
							 Solid.bLow ? FMath::Min(LowCm, HighOf(Thing.Kind)) : HighOf(Thing.Kind));
		Found.Add(Solid);
	}
	return Found;
}

TArray<FCataclysmIslandHorn> ACataclysmIslandGround::HornsOf(const FCataclysmFloorPlan& Plan)
{
	using namespace CataclysmIslandGround;
	TArray<FCataclysmIslandHorn> Found;
	const TSet<FIntPoint> Iron = IronCellsOf(Plan.Islands);
	const float Cell = FCataclysmFloorGenerator::CellSizeCm;
	const auto IsLava = [&Plan](const FIntPoint& At)
	{
		const int32 Index = Plan.IndexOf(At);
		return Index == INDEX_NONE || Plan.Islands.Cells[Index] == ECataclysmIslandCell::Lava;
	};
	for (int32 Index = 0; Index < Plan.Islands.Cells.Num(); ++Index)
	{
		const FIntPoint Here = Plan.CellAt(Index);
		for (const FIntPoint& Step : Steps)
		{
			const FIntPoint Ahead(-Step.Y, Step.X);
			const auto HasASide = [&](const FIntPoint& At)
			{
				const int32 Each = Plan.IndexOf(At);
				return Each != INDEX_NONE && Plan.Islands.Cells[Each] == ECataclysmIslandCell::Road && Iron.Contains(At) && IsLava(At + Step);
			};
			const bool bBegins = !HasASide(Here - Ahead);
			const bool bEnds = !HasASide(Here + Ahead);
			// ONE CELL OF ROAD ALONE has no corner to hold.
			if (!HasASide(Here) || bBegins == bEnds)
			{
				continue;
			}
			// THE CAMERA LOOKS ALONG +X, and a horn is almost three metres high: so far behind it must be lava.
			bool bHidesNothing = true;
			for (int32 Behind = 1; Behind <= ClearBehindAHorn; ++Behind)
			{
				bHidesNothing = bHidesNothing && IsLava(Here + Step + FIntPoint(Behind, 0));
			}
			if (!bHidesNothing)
			{
				continue;
			}
			FCataclysmIslandHorn Horn;
			const FVector2D Off = FVector2D(Step) * (Cell * 0.5 + HornOutCm) + FVector2D(Ahead) * ((bEnds ? 1.0 : -1.0) * (Cell * 0.5 - HornFromTheCornerCm));
			Horn.Foot = FromTheMiddle(Plan, Here.X + 0.5, Here.Y + 0.5) + FVector(Off, 0.0);
			Horn.YawDegrees = static_cast<float>(TurnedOut(Step));
			Horn.bChainBack = bEnds;
			Found.Add(Horn);
		}
	}
	return Found;
}

void ACataclysmIslandGround::Place(const FCataclysmFloorPlan& Plan, FPlaces& Places) const
{
	using namespace CataclysmIslandGround;
	using EPiece = ECataclysmIslandPiece;
	const FCataclysmIslandPlan& Islands = Plan.Islands;
	const float Cell = FCataclysmFloorGenerator::CellSizeCm;
	FRandomStream& Stream = Places.Stream;
	const auto Put = [&Places](EPiece Kind, const FVector& Middle, const FVector& Size, double Turned = 0.0)
	{
		Places.Put(static_cast<int32>(Kind), Middle, Size, FPlaces::Yaw(Turned));
	};
	const auto Up = [](double Cm) { return FVector(0.0, 0.0, Cm); };

	const TSet<FIntPoint> Iron = IronCellsOf(Islands);
	const auto KindAt = [&Plan, &Islands](const FIntPoint& At)
	{
		const int32 Index = Plan.IndexOf(At);
		return Index == INDEX_NONE ? ECataclysmIslandCell::Lava : Islands.Cells[Index];
	};
	const auto IsIron = [&](const FIntPoint& At) { return KindAt(At) == ECataclysmIslandCell::Road && Iron.Contains(At); };

	// THE GROUND, THE ROADS AND THEIR EDGES.
	TArray<FIntPoint> Walked;
	TArray<FVector2D> Piles;
	OldRoad.Reset();
	const FVector In = FromTheMiddle(Plan, Plan.Entrance.X + 0.5, Plan.Entrance.Y + 0.5);
	const auto IsOldRoad = [&](const FIntPoint& At)
	{ return KindAt(At) == ECataclysmIslandCell::Cobble && FVector::Dist2D(FromTheMiddle(Plan, At.X + 0.5, At.Y + 0.5), In) < OldRoadCm; };
	for (int32 Index = 0; Index < Islands.Cells.Num(); ++Index)
	{
		const FIntPoint Here = Plan.CellAt(Index);
		const ECataclysmIslandCell Kind = Islands.Cells[Index];
		if (Kind == ECataclysmIslandCell::Lava)
		{
			continue;
		}
		const FVector Middle = FromTheMiddle(Plan, Here.X + 0.5, Here.Y + 0.5);
		const bool bIron = IsIron(Here);
		const FVector Whole(UnitCm);
		const auto IsAt = [&](const FIntPoint& At, ECataclysmIslandCell Wanted) { return KindAt(At) == Wanted; };
		if (bIron)
		{
			Put(EPiece::Plate, Middle, Whole, 90.0 * Stream.RandRange(0, 3));
			for (const FIntPoint& Step : Steps)
			{
				if (!IsAt(Here + Step, ECataclysmIslandCell::Lava))
				{
					continue;
				}
				const FIntPoint Ahead(-Step.Y, Step.X);
				const bool bGoesOn = IsIron(Here + Ahead) && IsAt(Here + Ahead + Step, ECataclysmIslandCell::Lava);
				const int32 Form = !bGoesOn ? LastRail : Stream.FRand() < 0.12f ? TornRail : Stream.RandRange(0, WholeRails - 1);
				const FVector Side = Middle + FVector(Step.X, Step.Y, 0.0) * (Cell * 0.5);
				Places.PutForm(static_cast<int32>(EPiece::Rail), Form, Side, Whole, FPlaces::Yaw(TurnedOut(Step)));
				if ((Here.X + Here.Y) % 2 == 0)
				{
					Put(EPiece::Pile, Side - FVector(Step.X, Step.Y, 0.0) * 45.0 + Up(-LavaBelowCm * 0.5 - 12.0), FVector(46.0f, 46.0f, LavaBelowCm), 45.0);
					Piles.Add(FVector2D(Side - FVector(Step.X, Step.Y, 0.0) * 45.0));
				}
			}
			continue;
		}
		if (Kind == ECataclysmIslandCell::Road)
		{
			Put(EPiece::RoadStone, Middle, Whole, 90.0 * Stream.RandRange(0, 3));
			// NO STRAIGHT CUT ends it: along every side where the road stops lies what has broken off, far out on the ground and
			// close by where the lava is near.
			for (const FIntPoint& Step : Steps)
			{
				const ECataclysmIslandCell Next = KindAt(Here + Step);
				if (Next != ECataclysmIslandCell::Road)
				{
					const bool bGround = Next == ECataclysmIslandCell::Rock || Next == ECataclysmIslandCell::Cobble;
					const int32 Form = bGround ? Stream.RandRange(0, WideShards - 1) : WideShards + Stream.RandRange(0, NarrowShards - 1);
					Places.PutForm(static_cast<int32>(EPiece::RoadShard), Form, Middle + FVector(Step.X, Step.Y, 0.0) * (Cell * 0.5), Whole, FPlaces::Yaw(TurnedOut(Step)));
				}
			}
			continue;
		}
		Put(EPiece::Ground, Middle + Up(-SlabCm * 0.5), FVector(Cell, Cell, SlabCm));
		if (Kind == ECataclysmIslandCell::Rock || Kind == ECataclysmIslandCell::Cobble)
		{
			Walked.Add(Here);
		}
		if (IsOldRoad(Here))
		{
			OldRoad.Add(FVector2D(Middle));
			// ITS ROWS LIE ACROSS X and fit from cell to cell as they are or turned half round. They thin out to its sides and at
			// its end. EACH PART HAS SUNK a little into the ash.
			const auto IsOld = [&](int32 X, int32 Y) { return IsOldRoad(Here + FIntPoint(X, Y)); };
			const FVector Sunk = Middle - Up(Stream.FRandRange(1.5f, 4.0f));
			const auto Lay = [&](int32 First, int32 Many, const FVector& At, double Turned)
			{
				Places.PutForm(static_cast<int32>(EPiece::Cobble), First + Stream.RandRange(0, Many - 1), At, Whole, FPlaces::Yaw(Turned));
			};
			constexpr int32 Ends = WholeCobbles + SideCobbles;
			const bool bRight = IsOld(0, 1);
			if (!IsOld(1, 0))
			{
				Lay(Ends, EndCobbles, Sunk, 0.0);
			}
			else if (bRight != IsOld(0, -1))
			{
				Lay(WholeCobbles, SideCobbles, Sunk, TurnedOut(FIntPoint(0, bRight ? -1 : 1)));
			}
			else
			{
				Lay(0, WholeCobbles, Sunk, Stream.FRand() < 0.5f ? 0.0 : 180.0);
			}
		}
	}

	// WHAT IS SOLID: a block that stops, and the model that is drawn there, in its own size. A model's front is -X, toward the camera.
	const FVector AsItIs(UnitCm);
	const auto Model = [&](EPiece Kind, int32 Form, const FVector& Foot, double Turned)
	{
		Places.PutForm(static_cast<int32>(Kind), Form, Foot, AsItIs, FPlaces::Yaw(Turned));
	};
	// STONES ALONG the longer side of what they fill: a long heap for every two cells, a short one for what is left.
	const auto Fill = [&](const FVector& Foot, const FVector& Size)
	{
		const bool bAlongX = Size.X > Size.Y;
		const FVector Way = bAlongX ? FVector(1.0, 0.0, 0.0) : FVector(0.0, 1.0, 0.0);
		const int32 Cells = FMath::RoundToInt32((FMath::Max(Size.X, Size.Y) + 2.0 * InsetCm) / Cell);
		for (int32 At = 0; At < Cells;)
		{
			const int32 Long = Cells - At >= 2 ? 2 : 1;
			Model(EPiece::Heap, Long - 1, Foot + Way * ((At + Long * 0.5 - Cells * 0.5) * Cell), (bAlongX ? 90.0 : 0.0) + Stream.FRandRange(-5.0f, 5.0f));
			At += Long;
		}
	};
	for (const FCataclysmIslandSolid& Thing : SolidsOf(Plan))
	{
		Places.Stop(Thing);
		const FVector& Foot = Thing.Foot;
		const FVector& Size = Thing.Size;
		const bool bWide = Size.Y > 1.5f * Cell;
		switch (Thing.Kind)
		{
		case ECataclysmIslandCell::Furnace:
			Model(EPiece::Furnace, 0, Foot, 0.0);
			break;
		case ECataclysmIslandCell::Cage:
		{
			// THREE IN A ROW, each another one.
			const int32 First = Stream.RandRange(0, WholeCages - 1);
			for (int32 Each = 0; Each < WholeCages; ++Each)
			{
				const int32 Form = Thing.bLow ? TornCage : (First + Each) % WholeCages;
				Model(EPiece::Cage, Form, Foot + FVector(65.0 + Stream.FRandRange(-12.0f, 12.0f), (Each - 1) * 245.0, 0.0), Stream.FRandRange(-6.0f, 6.0f));
			}
			break;
		}
		case ECataclysmIslandCell::Anvil:
			Model(EPiece::Anvil, 0, Foot + FVector(40.0, 0.0, 0.0), 0.0);
			break;
		case ECataclysmIslandCell::Spikes:
			Model(EPiece::Spikes, Stream.RandRange(0, 1), Foot, 0.0);
			break;
		case ECataclysmIslandCell::House:
			// THE LOW ONE has one size only, so on three cells it is drawn longer.
			Places.PutForm(static_cast<int32>(EPiece::House), Thing.bLow ? LowHouse : Size.Y > 2.5f * Cell ? 1 : 0, Foot,
						   AsItIs * FVector(1.0, Thing.bLow && Size.Y > 2.5f * Cell ? 1.5 : 1.0, 1.0), FPlaces::Yaw(0.0));
			break;
		case ECataclysmIslandCell::Well:
			Model(EPiece::Well, 0, Foot, 0.0);
			break;
		case ECataclysmIslandCell::Cart:
			Model(EPiece::Cart, 0, Foot, (Size.X > Size.Y ? 90.0 : 0.0) + Stream.FRandRange(-8.0f, 8.0f));
			break;
		case ECataclysmIslandCell::Crag:
		{
			// ON THE PLAYER'S OWN LAND dead trees stand, elsewhere mostly crags.
			const FIntPoint Under(FMath::FloorToInt32(Foot.X / Cell + Plan.Width * 0.5), FMath::FloorToInt32(Foot.Y / Cell + Plan.Height * 0.5));
			const int32 Index = Plan.IndexOf(Under);
			const bool bHome = Index != INDEX_NONE && Islands.IslandOf[Index] == 0;
			if (Thing.bLow)
			{
				Fill(Foot, Size);
			}
			else if (Stream.FRand() < (bHome ? 1.0f : 0.2f))
			{
				Fill(Foot, Size);
				Model(EPiece::Tree, Stream.RandRange(0, 1), Foot + FVector(0.0, bWide ? 150.0 * (Stream.FRand() < 0.5f ? -1.0 : 1.0) : 0.0, 0.0), Stream.FRandRange(0.0f, 360.0f));
			}
			else
			{
				Model(EPiece::Crag, bWide ? LongCrag : Stream.RandRange(0, 1), Foot, Stream.FRandRange(-6.0f, 6.0f));
			}
			break;
		}
		default:
			Fill(Foot, Size);
			break;
		}
	}
	for (const FCataclysmIslandHorn& Horn : HornsOf(Plan))
	{
		Model(EPiece::Horn, Horn.bChainBack ? 1 : 0, Horn.Foot, Horn.YawDegrees);
	}

	// THE LAVA, ONE PLATE UNDER EVERYTHING, and broken rock in it: thick along the shores, thin farther out.
	const FVector Whole(Plan.Width * Cell + 2.0f * LavaMarginCm, Plan.Height * Cell + 2.0f * LavaMarginCm, 10.0f);
	Put(EPiece::Lava, Up(-LavaBelowCm - 5.0), Whole);
	// THE FALLEN STATUE of a dungeon's last floor lies where no other rock is thrown.
	const FIntPoint StatueShore = FCataclysmIslandMaker::StatueShoreOf(Plan);
	const FVector Statue = FromTheMiddle(Plan, StatueShore.X + 0.5, StatueShore.Y + 0.5) + FVector(StatuePastItsShoreCm, 0.0, -LavaBelowCm - StatueSinksCm);
	if (StatueShore.X >= 0)
	{
		Model(EPiece::Statue, 0, Statue, 0.0);
	}
	Land = MakeShared<FCataclysmIslandTerrain>(FCataclysmIslandTerrain::Of(Plan, LavaBelowCm));
	InTheLava.Reset();
	const auto Throw = [&](const FVector2D& At, float Wide)
	{
		if (StatueShore.X >= 0 && FMath::Abs(At.X - Statue.X) < StatueHalfDeepCm + Wide * 0.5 && FMath::Abs(At.Y - Statue.Y) < StatueHalfWideCm + Wide * 0.5)
		{
			return;
		}
		Places.Put(static_cast<int32>(EPiece::Block), FVector(At, -LavaBelowCm - Wide * Stream.FRandRange(-0.05f, 0.22f)),
				   FVector(Wide, Wide, Wide * Stream.FRandRange(0.6f, 1.0f)),
				   FRotator(Stream.FRandRange(-14.0f, 14.0f), Stream.FRandRange(0.0f, 360.0f), Stream.FRandRange(-14.0f, 14.0f)));
		constexpr float LeastThatTurnsIt = 70.0f;
		if (Wide > LeastThatTurnsIt && Land->HeightAt(At) < -LavaBelowCm)
		{
			InTheLava.Add(FVector3f(FVector2f(At), 0.5f * Wide));
		}
	};
	// ON THE BANKS AND HALF IN THE LAVA: large ones that lie apart, with small ones round them, and loose stones on the dry side.
	const auto Somewhere = [&](int32& X, int32& Y)
	{
		X = Stream.RandRange(1, Land->Wide - 2);
		Y = Stream.RandRange(1, Land->Deep - 2);
		return Land->IndexOf(X, Y);
	};
	constexpr float SeenWithinM = 16.0f;
	constexpr int32 ShoreTries = 9000;
	for (int32 Try = 0; Try < ShoreTries; ++Try)
	{
		int32 X, Y;
		const int32 Index = Somewhere(X, Y);
		const float High = Land->Height[Index] + LavaBelowCm;
		if (Land->FromGround[Index] < 0.8f || Land->FromGround[Index] > SeenWithinM || High < -60.0f || High > 45.0f)
		{
			continue;
		}
		const FVector2D At = Land->PlaceOf(X, Y);
		if (High > 6.0f)
		{
			const float Wide = 7.0f + 24.0f * FMath::Square(Stream.FRand());
			Places.Put(static_cast<int32>(EPiece::Clod), FVector(At, Land->Height[Index] - 0.1 * Wide), FVector(Wide, Wide, 0.8f * Wide), FPlaces::Yaw(Stream.FRandRange(0.0f, 360.0f)));
		}
		else if (FMath::PerlinNoise2D(At / 900.0) > 0.0f && Stream.FRand() < 0.5f)
		{
			const int32 Many = Stream.RandRange(1, 5);
			for (int32 Each = 0; Each < Many; ++Each)
			{
				const FVector2D Off = Each == 0 ? FVector2D::ZeroVector : FVector2D(Stream.FRandRange(-170.0f, 170.0f), Stream.FRandRange(-170.0f, 170.0f));
				Throw(At + Off, Each == 0 ? Stream.FRandRange(60.0f, 150.0f) : Stream.FRandRange(25.0f, 70.0f));
			}
		}
	}
	// WHERE NO LAVA IS NEAR the walked ground ends at low rocks, so that one sees where it ends.
	for (int32 Index = 0; Index < Islands.Cells.Num(); ++Index)
	{
		const FIntPoint Here = Plan.CellAt(Index);
		for (const FIntPoint& Step : Steps)
		{
			if (Islands.Cells[Index] == ECataclysmIslandCell::Lava || Islands.Cells[Index] == ECataclysmIslandCell::Road || KindAt(Here + Step) != ECataclysmIslandCell::Lava)
			{
				continue;
			}
			const FVector Side = FromTheMiddle(Plan, Here.X + 0.5, Here.Y + 0.5) + FVector(Step.X, Step.Y, 0.0) * (Cell * 0.5);
			bool bDry = true;
			for (int32 Out = 1; Out <= 8; ++Out)
			{
				bDry = bDry && Land->HeightAt(FVector2D(Side) + FVector2D(Step) * Out * FCataclysmIslandTerrain::StepCm) > -LavaBelowCm;
			}
			if (bDry)
			{
				const double Turned = (Step.X != 0 ? 0.0 : 90.0) + Stream.FRandRange(-14.0f, 14.0f);
				Model(EPiece::Heap, 0, Side + FVector(Step.X, Step.Y, 0.0) * Stream.FRandRange(140.0f, 185.0f) - Up(4.0), Turned);
			}
		}
	}
	// BROKEN LAVA covers what nobody walks on, except along the lava, whose own edge stays free. A HILL stands only where no walked ground lies near
	// it or behind it, as the camera looks: that is along +X.
	constexpr double TriesApartCm = 130.0;
	constexpr float HeapsReachM = 2.1f;
	constexpr float SmallestHeapM = 0.95f;
	TArray<FVector3f> Lying;
	constexpr float HeapsWithinM = 13.0f;
	constexpr float HillFromGroundM = 3.2f;
	int32 Heaps = 0;
	int32 Hills = 0;
	for (double PlaceY = 0.5 * TriesApartCm; PlaceY < Land->Deep * FCataclysmIslandTerrain::StepCm; PlaceY += TriesApartCm)
	{
		for (double PlaceX = 0.5 * TriesApartCm; PlaceX < Land->Wide * FCataclysmIslandTerrain::StepCm; PlaceX += TriesApartCm)
		{
			const FVector2D At = Land->Corner + FVector2D(PlaceX + Stream.FRandRange(-60.0f, 60.0f), PlaceY + Stream.FRandRange(-60.0f, 60.0f));
			const auto OutFrom = [&](const FVector2D& Where)
			{
				const FIntPoint Near = Land->NearestTo(Where);
				return Land->FromGround[Land->IndexOf(Near.X, Near.Y)];
			};
			const FIntPoint Near = Land->NearestTo(At);
			const float ToLava = Land->FromLava[Land->IndexOf(Near.X, Near.Y)];
			const float Out = OutFrom(At);
			// AS WIDE AS THERE IS ROOM between the walked ground and the lava's own edge, so narrow strips have some too.
			const float Reach = FMath::Min3(Out - 0.15f, ToLava - 0.7f, HeapsReachM);
			const auto IsInTheWay = [&](const FVector3f& Each) { return FVector2D::Distance(FVector2D(Each.X, Each.Y), At) < 0.86 * 100.0 * (Each.Z + Reach); };
			if (Reach < SmallestHeapM || Out > HeapsWithinM || (Out > 7.0f && Stream.FRand() < 0.8f) || Lying.ContainsByPredicate(IsInTheWay))
			{
				continue;
			}
			Lying.Add(FVector3f(FVector2f(At), Reach));
			const bool bHill = ToLava > 3.2f && Out > HillFromGroundM && OutFrom(At + FVector2D(250.0, 0.0)) > HillFromGroundM && OutFrom(At + FVector2D(500.0, 0.0)) > HillFromGroundM
				&& Stream.FRand() < 0.5f;
			const int32 Form = bHill ? HillHeap : Reach < 1.7f ? 0 : Stream.RandRange(LandHeap, HillHeap - 1);
			const double Larger = bHill ? Stream.FRandRange(0.8f, 1.35f) : Reach / (Form == 0 ? 1.7 : 2.1);
			Places.PutForm(static_cast<int32>(EPiece::Heap), Form, FVector(At, Land->HeightAt(At) - 6.0), AsItIs * Larger, FPlaces::Yaw(Stream.FRandRange(0.0f, 360.0f)));
			++Heaps;
			Hills += bHill ? 1 : 0;
		}
	}
	// SINGLE BLOCKS lie in loose groups on the small rubble between the heaps, or that would be one even carpet.
	constexpr int32 LooseTries = 4000;
	constexpr float LooseReachM = 1.3f;
	int32 Loose = 0;
	for (int32 Try = 0; Try < LooseTries; ++Try)
	{
		int32 X, Y;
		const int32 Index = Somewhere(X, Y);
		const FVector2D At = Land->PlaceOf(X, Y);
		const float Out = Land->FromGround[Index];
		const auto IsInTheWay = [&](const FVector3f& Each) { return FVector2D::Distance(FVector2D(Each.X, Each.Y), At) < 100.0 * (0.8 * Each.Z + LooseReachM); };
		if (Out < LooseReachM + 0.5f || Out > HeapsWithinM || Land->FromLava[Index] < LooseReachM + 0.6f || FMath::PerlinNoise2D(At / 650.0) < -0.12f || Lying.ContainsByPredicate(IsInTheWay))
		{
			continue;
		}
		Lying.Add(FVector3f(FVector2f(At), LooseReachM));
		Places.PutForm(static_cast<int32>(EPiece::Heap), LooseHeap + Stream.RandRange(0, 1), FVector(At, Land->Height[Index]), AsItIs * Stream.FRandRange(0.85f, 1.15f), FPlaces::Yaw(Stream.FRandRange(0.0f, 360.0f)));
		++Loose;
	}
	// WHERE THE PLAYER IS STOPPED lie blocks of 20 to 60 cm, in some places many and in others few, also where only a narrow strip parts the walked ground from the
	// lava. Toward the bank they are smaller. Where the lava itself is the edge there is no room for one.
	constexpr int32 EdgeTries = 60000;
	constexpr float EdgeReachM = 2.4f;
	constexpr float BlockM = 0.20f;
	int32 Blocks = 0;
	for (int32 Try = 0; Try < EdgeTries; ++Try)
	{
		int32 X, Y;
		const int32 Index = Somewhere(X, Y);
		if (Land->FromGround[Index] > EdgeReachM || Land->FromLava[Index] <= 0.0f || (Land->FromGround[Index] <= 0.0f && Try % 2 == 0))
		{
			continue;
		}
		const FVector2D At = Land->PlaceOf(X, Y) + FVector2D(Stream.FRandRange(-25.0f, 25.0f), Stream.FRandRange(-25.0f, 25.0f));
		const FIntPoint Here = FIntPoint(FMath::FloorToInt32(At.X / FCataclysmFloorGenerator::CellSizeCm + Plan.Width * 0.5), FMath::FloorToInt32(At.Y / FCataclysmFloorGenerator::CellSizeCm + Plan.Height * 0.5));
		const float Out = Land->OutsideAt(Land->FromGround, At);
		const float ToLava = Land->OutsideAt(Land->FromLava, At);
		const float Larger = Stream.FRandRange(0.5f, 1.45f) * FMath::GetMappedRangeValueClamped(FVector2f(0.2f, 1.4f), FVector2f(0.55f, 1.0f), ToLava);
		const float Reach = BlockM * Larger;
		const auto IsInTheWay = [&](const FVector3f& Each) { return FVector2D::Distance(FVector2D(Each.X, Each.Y), At) < 100.0 * (0.75 * Each.Z + 0.9 * Reach); };
		if (KindAt(Here) != ECataclysmIslandCell::Lava || Out < Reach - 0.12f || ToLava < Reach + 0.05f || FMath::PerlinNoise2D(At / 330.0) < (Out < 0.7f ? -0.22f : 0.05f) || Lying.ContainsByPredicate(IsInTheWay))
		{
			continue;
		}
		Lying.Add(FVector3f(FVector2f(At), Reach));
		Places.PutForm(static_cast<int32>(EPiece::Heap), LoneBlock + Stream.RandRange(0, 1), FVector(At, Land->HeightAt(At) - 1.0), AsItIs * Larger, FPlaces::Yaw(Stream.FRandRange(0.0f, 360.0f)));
		++Blocks;
	}
	// BLACK CRUMBS on the ash, close to the lava only, in some places many and in others none.
	constexpr int32 CrumbTries = 15000;
	int32 Crumbs = 0;
	for (int32 Try = 0; Try < CrumbTries && !Walked.IsEmpty(); ++Try)
	{
		const FIntPoint Cells = Walked[Stream.RandRange(0, Walked.Num() - 1)];
		const FVector At = FromTheMiddle(Plan, Cells.X + Stream.FRand(), Cells.Y + Stream.FRand());
		const FIntPoint Near = Land->NearestTo(FVector2D(At));
		if (Land->FromLava[Land->IndexOf(Near.X, Near.Y)] > 3.0f || FMath::PerlinNoise2D(FVector2D(At) / 700.0) < 0.05f)
		{
			continue;
		}
		const float Wide = 4.0f + 10.0f * FMath::Square(Stream.FRand());
		Put(EPiece::Clod, At, FVector(Wide, Wide, 0.8f * Wide), Stream.FRandRange(0.0f, 360.0f));
		++Crumbs;
	}
	UE_LOG(LogCataclysm, Log, TEXT("%s: %d heaps of broken lava on the land, %d of them hills, %d loose groups of blocks, %d blocks at the edge and %d crumbs"), PlaceName(), Heaps, Hills, Loose, Blocks, Crumbs);
	// FARTHER OFF stand crags, dead trees and burnt walls, where nobody gets and where they hide nothing.
	constexpr int32 FarTries = 900;
	constexpr float FarFromGroundM = 14.0f;
	constexpr double ApartCm = 900.0;
	TArray<FVector2D> Stand;
	for (int32 Try = 0; Try < FarTries; ++Try)
	{
		int32 X, Y;
		const int32 Index = Somewhere(X, Y);
		const FVector2D At = Land->PlaceOf(X, Y);
		if (Land->FromGround[Index] < FarFromGroundM || Land->FromLava[Index] < 4.0f || Stand.ContainsByPredicate([&At](const FVector2D& Each) { return FVector2D::Distance(Each, At) < ApartCm; }))
		{
			continue;
		}
		Stand.Add(At);
		const float Luck = Stream.FRand();
		const EPiece Kind = Luck < 0.45f ? EPiece::Crag : Luck < 0.85f ? EPiece::Tree : EPiece::House;
		const int32 Form = Kind == EPiece::House ? LowHouse : Stream.RandRange(0, 1);
		Model(Kind, Form, FVector(At, Land->Height[Index] - 12.0), Stream.FRandRange(0.0f, 360.0f));
	}
	for (const FVector2D& Pile : Piles)
	{
		InTheLava.Add(FVector3f(FVector2f(Pile), 33.0f));
	}
}
