// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmTownGround.h"

#include "Cataclysm.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Math/RandomStream.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "UObject/ConstructorHelpers.h"

const FName ACataclysmTownGround::EdgeProfile(TEXT("InvisibleWall"));

namespace CataclysmTownGround
{
	/** Mixed into the floor's seed, so what is only drawn takes no number from what is carved. */
	constexpr int32 LookSalt = 0x6C6F6F6B;

	/** The engine's cube and the models made here are 100 cm a side, so a scale of one is a metre. */
	constexpr float UnitCm = 100.0f;

	/** How high things are, in centimetres, where the camera's view allows it. */
	constexpr float HouseHighCm = 550.0f;
	constexpr float BrokenHouseHighCm = 280.0f;
	constexpr float WallHighCm = 400.0f;
	constexpr float ColumnHighCm = 400.0f;
	constexpr float TombHighCm = 80.0f;
	constexpr float RuinHighCm = 75.0f;
	constexpr float FountainHighCm = 80.0f;

	/** What `FCataclysmTownMaker` leaves free on each side of a house's cells: its houses are turned within that. */
	constexpr float HouseInsetCm = 30.0f;

	FVector FromTheMiddle(const FCataclysmFloorPlan& Plan, double CellsX, double CellsY)
	{
		// `CellsX` COUNTS FROM THE GRID'S CORNER and a cell's middle is its number and a half: `WorldOfCell` puts cell
		// (Width - 1) / 2 on the middle of the floor.
		const double Cell = FCataclysmFloorGenerator::CellSizeCm;
		return FVector((CellsX - Plan.Width * 0.5) * Cell, (CellsY - Plan.Height * 0.5) * Cell, 0.0);
	}

	/** Whether walked ground lies straight behind these cells, seen from the camera, which looks along +X. */
	bool HidesWalkedGround(const FCataclysmFloorPlan& Plan, const FIntRect& Cells)
	{
		for (int32 Y = Cells.Min.Y; Y < Cells.Max.Y; ++Y)
		{
			if (Plan.IsFloor(FIntPoint(Cells.Max.X, Y)))
			{
				return true;
			}
		}
		return false;
	}

	/** A model's points are moved by this: 0 for a plain box. `At` is a point of the unit cube, -0.5 to 0.5. */
	FVector Shaped(ECataclysmTownPiece Piece, int32 Form, const FVector& At)
	{
		const FVector Asked = At * 4.0 + FVector(Form * 17.3 + 0.5, static_cast<int32>(Piece) * 9.1 + 0.5, 0.5);
		const double Rough = FMath::PerlinNoise3D(Asked);
		const double Fine = FMath::PerlinNoise3D(Asked * 3.0);
		switch (Piece)
		{
		case ECataclysmTownPiece::TornEdge:
		{
			// ITS OUTER SIDE, +Y, IS TORN AND HANGS INWARDS; its top is level.
			const double Out = FMath::Max(0.0, At.Y + 0.5);
			const double Below = 0.5 - At.Z;
			return FVector(At.X, At.Y - Out * (0.22 + 0.45 * Rough + 0.15 * Fine + 0.45 * Below * Below),
						   At.Z - (At.Z < 0.0 ? 0.35 * Rough : 0.0));
		}
		case ECataclysmTownPiece::Arm:
		{
			// THICK AT ITS FOOT, THIN AT ITS TOP, AND BENT.
			const double Up = At.Z + 0.5;
			const double Thick = 1.0 - 0.75 * Up;
			const double Bend = FMath::Sin(Up * 2.6 + Form) * 0.6 * Up;
			return FVector(At.X * Thick + Bend + 0.08 * Fine, At.Y * Thick + Bend * 0.5 + 0.08 * Rough, At.Z);
		}
		case ECataclysmTownPiece::Drift:
		case ECataclysmTownPiece::Rubble:
		case ECataclysmTownPiece::Eye:
			return At * (0.85 + 0.45 * Rough + 0.15 * Fine);
		case ECataclysmTownPiece::Ground:
		case ECataclysmTownPiece::CityBelow:
			return At;
		default:
			return At * (1.0 + 0.03 * Fine);
		}
	}

	/** A box of `Squares` by `Squares` squares a side, shaped for its kind. No collision. */
	UStaticMesh* MakeModel(UObject* Outer, ECataclysmTownPiece Piece, int32 Form, int32 Squares, UMaterialInterface* Material)
	{
		static const FName Slot(TEXT("Grey"));
		FMeshDescription Shape;
		FStaticMeshAttributes Attributes(Shape);
		Attributes.Register();
		const int32 Points = 6 * (Squares + 1) * (Squares + 1);
		Shape.ReserveNewVertices(Points);
		Shape.ReserveNewVertexInstances(Points);
		Shape.ReserveNewTriangles(12 * Squares * Squares);
		const FPolygonGroupID Group = Shape.CreatePolygonGroup();
		Attributes.GetPolygonGroupMaterialSlotNames()[Group] = Slot;
		TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
		TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
		TVertexInstanceAttributesRef<FVector3f> Tangents = Attributes.GetVertexInstanceTangents();
		TVertexInstanceAttributesRef<float> Signs = Attributes.GetVertexInstanceBinormalSigns();
		TVertexInstanceAttributesRef<FVector2f> UVs = Attributes.GetVertexInstanceUVs();

		const FVector Sides[6] = {FVector(1, 0, 0), FVector(-1, 0, 0), FVector(0, 1, 0),
								  FVector(0, -1, 0), FVector(0, 0, 1), FVector(0, 0, -1)};
		for (const FVector& Out : Sides)
		{
			const FVector Along = FMath::Abs(Out.Z) > 0.5 ? FVector(1, 0, 0) : FVector(0, 0, 1);
			const FVector Across = FVector::CrossProduct(Out, Along);
			const auto PointAt = [&](double U, double V)
			{
				return Shaped(Piece, Form, Out * 0.5 + Along * (U - 0.5) + Across * (V - 0.5)) * UnitCm;
			};
			TArray<FVertexInstanceID> Made;
			Made.Reserve((Squares + 1) * (Squares + 1));
			const double Step = 1.0 / Squares;
			for (int32 J = 0; J <= Squares; ++J)
			{
				for (int32 I = 0; I <= Squares; ++I)
				{
					const double U = I * Step;
					const double V = J * Step;
					const FVector Here = PointAt(U, V);
					// THE SHAPED SURFACE'S OWN NORMAL, from the points a little way along and across.
					const double Little = 0.25 * Step;
					const FVector DAlong = PointAt(U + Little, V) - PointAt(U - Little, V);
					const FVector DAcross = PointAt(U, V + Little) - PointAt(U, V - Little);
					const FVector Normal = FVector::CrossProduct(DAlong, DAcross).GetSafeNormal(UE_SMALL_NUMBER, Out);
					const FVertexID Vertex = Shape.CreateVertex();
					Positions[Vertex] = FVector3f(Here);
					const FVertexInstanceID Corner = Shape.CreateVertexInstance(Vertex);
					Normals[Corner] = FVector3f(Normal);
					Tangents[Corner] = FVector3f(DAlong.GetSafeNormal(UE_SMALL_NUMBER, Along));
					Signs[Corner] = 1.0f;
					UVs.Set(Corner, 0, FVector2f(static_cast<float>(U), static_cast<float>(V)));
					Made.Add(Corner);
				}
			}
			for (int32 J = 0; J < Squares; ++J)
			{
				for (int32 I = 0; I < Squares; ++I)
				{
					const int32 A = J * (Squares + 1) + I;
					const int32 B = A + 1;
					const int32 C = A + Squares + 1;
					const int32 D = C + 1;
					// THE ENGINE DRAWS THE SIDE FROM WHICH THE CORNERS RUN CLOCKWISE.
					Shape.CreateTriangle(Group, MakeArrayView<const FVertexInstanceID>({Made[A], Made[C], Made[B]}));
					Shape.CreateTriangle(Group, MakeArrayView<const FVertexInstanceID>({Made[B], Made[C], Made[D]}));
				}
			}
		}

		UStaticMesh* Model = NewObject<UStaticMesh>(Outer, NAME_None, RF_Transient);
		FStaticMaterial& Surface = Model->GetStaticMaterials().Emplace_GetRef(Material, Slot);
#if WITH_EDITORONLY_DATA
		// AN EDITOR BUILD LOOKS A TRIANGLE'S MATERIAL UP BY THIS NAME, which a packaged game does not have.
		Surface.ImportedMaterialSlotName = Slot;
#else
		(void)Surface;
#endif
		// NO SECOND COPY OF ITS TRIANGLES FOR RAY TRACING, which the project does not draw with.
		Model->bSupportRayTracing = false;
		UStaticMesh::FBuildMeshDescriptionsParams Params;
		Params.bMarkPackageDirty = false;
		Params.bCommitMeshDescription = false;
		Params.bFastBuild = true;
		const TArray<const FMeshDescription*> Levels = {&Shape};
		return Model->BuildFromMeshDescriptions(Levels, Params) ? Model : nullptr;
	}
}

ACataclysmTownGround::ACataclysmTownGround()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(PiecesMobility);
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(ACataclysmDungeonFloor::BlockMeshPath);
	const auto Unseen = [this, Root](const TCHAR* Name, const FName& Profile)
	{
		UInstancedStaticMeshComponent* Made = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Made->SetupAttachment(Root);
		Made->SetMobility(PiecesMobility);
		Made->SetVisibility(false);
		Made->SetCastShadow(false);
		Made->SetCollisionProfileName(Profile);
		// NOT TOLD TO THE NAVIGATION. The mesh ends where the ground does, and nothing here stands on walked ground.
		Made->SetCanEverAffectNavigation(false);
		if (Cube.Succeeded())
		{
			Made->SetStaticMesh(Cube.Object);
		}
		return Made;
	};
	Edge = Unseen(TEXT("Edge"), EdgeProfile);
	Solids = Unseen(TEXT("Solids"), TEXT("BlockAll"));

	AimSurface = CreateDefaultSubobject<UBoxComponent>(TEXT("AimSurface"));
	AimSurface->SetupAttachment(Root);
	AimSurface->SetMobility(PiecesMobility);
	AimSurface->SetRelativeLocation(FVector(0.0, 0.0, -AimSurfaceBelowCm - AimSurfaceThickCm * 0.5f));
	AimSurface->SetCanEverAffectNavigation(false);
	AimSurface->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	AimSurface->SetCollisionObjectType(ECC_WorldDynamic);
	AimSurface->SetCollisionResponseToAllChannels(ECR_Ignore);
	AimSurface->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	AimSurface->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	AimSurface->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
}

const FCataclysmTownPieceKind& ACataclysmTownGround::KindOf(ECataclysmTownPiece Piece)
{
	// THE PLAN'S EXPECTATION OF THE FINISHED TOWN, part 4 of the plan the owner's floor is built from: 82 models. The
	// triangles are the middle or the upper end of what it names for each.
	static const FCataclysmTownPieceKind Kinds[] = {
		{12, 11, false},	// Ground: 1,452 triangles
		{10, 11, false},	// TornEdge: 1,452
		{6, 41, true},		// House: 20,172
		{8, 16, true},		// Masonry: 3,072
		{5, 29, true},		// Arm: 10,092
		{4, 6, false},		// Eye: 432
		{12, 11, true},		// Thing: 1,452
		{10, 6, false},		// Rubble: 432
		{6, 10, false},		// Drift: 1,200
		{8, 36, true},		// Large: 15,552
		{1, 1, false},		// CityBelow: 12
	};
	static_assert(UE_ARRAY_COUNT(Kinds) == static_cast<int32>(ECataclysmTownPiece::Count),
				  "every kind of piece needs its models");
	return Kinds[FMath::Clamp(static_cast<int32>(Piece), 0, static_cast<int32>(ECataclysmTownPiece::Count) - 1)];
}

int32 ACataclysmTownGround::FirstForm(ECataclysmTownPiece Piece)
{
	int32 First = 0;
	for (int32 Before = 0; Before < static_cast<int32>(Piece); ++Before)
	{
		First += KindOf(static_cast<ECataclysmTownPiece>(Before)).Forms;
	}
	return First;
}

int32 ACataclysmTownGround::PieceCount(ECataclysmTownPiece Piece) const
{
	int32 Count = 0;
	const int32 First = FirstForm(Piece);
	for (int32 Form = 0; Form < KindOf(Piece).Forms; ++Form)
	{
		const int32 Index = First + Form;
		Count += Drawn.IsValidIndex(Index) && Drawn[Index] ? Drawn[Index]->GetInstanceCount() : 0;
	}
	return Count;
}

int64 ACataclysmTownGround::TriangleCount() const
{
	int64 Triangles = 0;
	for (int32 Piece = 0; Piece < static_cast<int32>(ECataclysmTownPiece::Count); ++Piece)
	{
		const ECataclysmTownPiece Kind = static_cast<ECataclysmTownPiece>(Piece);
		Triangles += static_cast<int64>(PieceCount(Kind)) * KindOf(Kind).Triangles();
	}
	return Triangles;
}

TArray<FCataclysmTownSolid> ACataclysmTownGround::SolidsOf(const FCataclysmFloorPlan& Plan)
{
	using namespace CataclysmTownGround;
	TArray<FCataclysmTownSolid> Found;
	const FCataclysmTownPlan& Town = Plan.Town;
	if (Town.Cells.Num() != Plan.Cells.Num())
	{
		return Found;
	}
	const float Cell = FCataclysmFloorGenerator::CellSizeCm;

	for (const FCataclysmTownHouse& House : Town.Houses)
	{
		FCataclysmTownSolid Solid;
		Solid.Kind = ECataclysmTownCell::House;
		Solid.bLow = HidesWalkedGround(Plan, House.Cells);
		Solid.Foot = FromTheMiddle(Plan, House.MiddleCm.X / static_cast<double>(Cell),
								   House.MiddleCm.Y / static_cast<double>(Cell));
		Solid.Size = FVector(House.Cells.Width() * Cell - 2.0f * HouseInsetCm,
							 House.Cells.Height() * Cell - 2.0f * HouseInsetCm,
							 Solid.bLow ? LowCm : House.bBroken ? BrokenHouseHighCm : HouseHighCm);
		Solid.YawDegrees = House.TurnDegrees;
		Found.Add(Solid);
	}

	for (int32 Index = 0; Index < Town.Cells.Num(); ++Index)
	{
		const FIntPoint Here = Plan.CellAt(Index);
		FCataclysmTownSolid Solid;
		Solid.Kind = Town.Cells[Index];
		Solid.bLow = HidesWalkedGround(Plan, FIntRect(Here, Here + FIntPoint(1, 1)));
		Solid.Foot = FromTheMiddle(Plan, Here.X + 0.5, Here.Y + 0.5);
		switch (Solid.Kind)
		{
		case ECataclysmTownCell::Wall:
			Solid.Size = FVector(Cell, Cell, Solid.bLow ? LowCm : WallHighCm);
			break;
		case ECataclysmTownCell::Column:
			Solid.Size = FVector(110.0f, 110.0f, Solid.bLow ? LowCm : ColumnHighCm);
			break;
		case ECataclysmTownCell::Tomb:
			Solid.Size = FVector(230.0f, 120.0f, TombHighCm);
			break;
		case ECataclysmTownCell::Ruin:
			Solid.Size = FVector(330.0f, 330.0f, RuinHighCm);
			break;
		case ECataclysmTownCell::Fountain:
			// ONE BASIN ON ITS FOUR CELLS, put up at the first of them.
			if (Here != Town.Fountain)
			{
				continue;
			}
			Solid.Foot = FromTheMiddle(Plan, Here.X + 1.0, Here.Y + 1.0);
			Solid.Size = FVector(2.0f * Cell - 80.0f, 2.0f * Cell - 80.0f, FountainHighCm);
			break;
		default:
			// A HOUSE'S CELLS ARE ITS HOUSE'S, above, and the rest is walked on or is the depth.
			continue;
		}
		Found.Add(Solid);
	}
	return Found;
}

UInstancedStaticMeshComponent* ACataclysmTownGround::AddPieces(const FName& Name, UStaticMesh* Mesh)
{
	UInstancedStaticMeshComponent* Made = NewObject<UInstancedStaticMeshComponent>(this, Name);
	Made->SetMobility(PiecesMobility);
	Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Made->SetCanEverAffectNavigation(false);
	Made->SetStaticMesh(Mesh);
	Made->SetupAttachment(GetRootComponent());
	return Made;
}

void ACataclysmTownGround::MakeTheForms(UMaterialInterface* Grey)
{
	if (!Drawn.IsEmpty())
	{
		return;
	}
	const double Began = FPlatformTime::Seconds();
	// ONE GREY FOR EACH KIND, a little different for each model.
	const float Greys[] = {0.20f, 0.13f, 0.30f, 0.26f, 0.05f, 0.60f, 0.22f, 0.16f, 0.10f, 0.32f, 0.03f};
	static_assert(UE_ARRAY_COUNT(Greys) == static_cast<int32>(ECataclysmTownPiece::Count), "every kind needs its grey");
	for (int32 Piece = 0; Piece < static_cast<int32>(ECataclysmTownPiece::Count); ++Piece)
	{
		const ECataclysmTownPiece Kind = static_cast<ECataclysmTownPiece>(Piece);
		const FCataclysmTownPieceKind& Models = KindOf(Kind);
		for (int32 Form = 0; Form < Models.Forms; ++Form)
		{
			UMaterialInterface* Paint = Grey;
			if (UMaterialInstanceDynamic* Own = Grey ? UMaterialInstanceDynamic::Create(Grey, this) : nullptr)
			{
				const float Shade = Greys[Piece] * (0.94f + 0.12f * Form / FMath::Max(1, Models.Forms));
				Own->SetVectorParameterValue(TEXT("Color"), FLinearColor(Shade, Shade, Shade));
				Paint = Own;
			}
			UStaticMesh* Model = CataclysmTownGround::MakeModel(this, Kind, Form, Models.Squares, Paint);
			UInstancedStaticMeshComponent* Pieces =
				AddPieces(FName(*FString::Printf(TEXT("Piece_%d_%d"), Piece, Form)), Model);
			Pieces->SetCastShadow(Models.bCastsShadow);
			AddInstanceComponent(Pieces);
			Pieces->RegisterComponent();
			Drawn.Add(Pieces);
		}
	}
	UE_LOG(LogCataclysm, Log, TEXT("Town: %d grey models made in %.0f ms, once for as long as towns follow each other"),
		   Drawn.Num(), (FPlatformTime::Seconds() - Began) * 1000.0);
}

ACataclysmTownGround* ACataclysmTownGround::Raise(UWorld* World, const ACataclysmDungeonFloor& Floor,
												  ACataclysmTownGround* Standing)
{
	if (!World)
	{
		return nullptr;
	}
	ACataclysmTownGround* Town = IsValid(Standing) ? Standing : nullptr;
	// THE PIECES ARE FIXED, so a floor standing somewhere else is given new ones. A floor has always stood at one place.
	if (Town && !Town->GetActorLocation().Equals(Floor.GetActorLocation()))
	{
		Town->Destroy();
		Town = nullptr;
	}
	if (!Town)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Town = World->SpawnActor<ACataclysmTownGround>(Floor.GetActorLocation(), FRotator::ZeroRotator, Spawn);
		return Town;
	}
	Town->Edge->ClearInstances();
	Town->Solids->ClearInstances();
	for (UInstancedStaticMeshComponent* Pieces : Town->Drawn)
	{
		if (Pieces)
		{
			Pieces->ClearInstances();
		}
	}
	return Town;
}

void ACataclysmTownGround::Fill(const ACataclysmDungeonFloor& Floor, UMaterialInterface* Grey)
{
	using namespace CataclysmTownGround;
	MakeTheForms(Grey);
	const double Began = FPlatformTime::Seconds();
	const FCataclysmFloorPlan& Plan = Floor.GetPlan();
	const float Cell = FCataclysmFloorGenerator::CellSizeCm;

	AimSurface->SetBoxExtent(FVector(Plan.Width * Cell * 0.5f + AimSurfaceMarginCm,
									 Plan.Height * Cell * 0.5f + AimSurfaceMarginCm, AimSurfaceThickCm * 0.5f));
	// ITS BODY MADE AGAIN, because the body of a component fixed in place is not resized where it stands.
	AimSurface->RecreatePhysicsState();

	// GATHERED FIRST AND GIVEN TO EACH COMPONENT IN ONE CALL, which costs far less than one call for each piece.
	TArray<TArray<FTransform>> Placed;
	Placed.SetNum(Drawn.Num());
	FRandomStream Stream(FCataclysmFloorGenerator::SeedForFloor(Plan.Seed, LookSalt));
	const auto Put = [&](ECataclysmTownPiece Kind, const FVector& Middle, const FVector& Size, const FRotator& Turn)
	{
		const int32 Form = FirstForm(Kind) + Stream.RandRange(0, KindOf(Kind).Forms - 1);
		Placed[Form].Add(FTransform(Turn, Middle, Size / UnitCm));
	};
	const auto Yaw = [](double Degrees) { return FRotator(0.0, Degrees, 0.0); };

	// THE GROUND, under everything that is not the depth, and its torn side wherever the depth begins.
	TArray<FIntPoint> Rim;
	TArray<FIntPoint> Closed;
	const FIntPoint Steps[4] = {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)};
	const auto IsDepth = [&Plan](const FIntPoint& At)
	{
		const int32 Index = Plan.IndexOf(At);
		return Index == INDEX_NONE || Plan.Town.Cells[Index] == ECataclysmTownCell::Depth;
	};
	for (int32 Index = 0; Index < Plan.Town.Cells.Num(); ++Index)
	{
		const FIntPoint Here = Plan.CellAt(Index);
		if (IsDepth(Here))
		{
			continue;
		}
		const FVector Middle = FromTheMiddle(Plan, Here.X + 0.5, Here.Y + 0.5);
		constexpr float Slab = 40.0f;
		Put(ECataclysmTownPiece::Ground, Middle - FVector(0.0, 0.0, Slab * 0.5), FVector(Cell, Cell, Slab),
			FRotator::ZeroRotator);
		if (!Plan.IsFloor(Here))
		{
			Closed.Add(Here);
		}
		for (const FIntPoint& Step : Steps)
		{
			if (!IsDepth(Here + Step))
			{
				continue;
			}
			Rim.AddUnique(Here);
			// ITS TORN SIDE LOOKS OUT and reaches at most `TornReachCm` past the ground; 5 cm lower, so the two are never
			// drawn at one height.
			constexpr float Deep = 160.0f;
			const float High = Stream.FRandRange(180.0f, 340.0f);
			const FVector Out(Step.X, Step.Y, 0.0);
			Put(ECataclysmTownPiece::TornEdge,
				Middle + Out * (Cell * 0.5f + TornReachCm - Deep * 0.5f) - FVector(0.0, 0.0, 5.0f + High * 0.5f),
				FVector(Cell, Deep, High), Yaw(Out.Rotation().Yaw - 90.0));
		}
	}

	// WHAT IS SOLID: a block that stops, and what is drawn of it.
	const TArray<FCataclysmTownSolid> Standing = SolidsOf(Plan);
	TArray<FTransform> Stops;
	for (const FCataclysmTownSolid& Solid : Standing)
	{
		const FVector Middle = Solid.Foot + FVector(0.0, 0.0, Solid.Size.Z * 0.5);
		Stops.Add(FTransform(Yaw(Solid.YawDegrees), Middle, Solid.Size / UnitCm));
		Put(Solid.Kind == ECataclysmTownCell::House		? ECataclysmTownPiece::House
				: Solid.Kind == ECataclysmTownCell::Fountain ? ECataclysmTownPiece::Large
															 : ECataclysmTownPiece::Masonry,
			Middle, Solid.Size, Yaw(Solid.YawDegrees));
	}
	Solids->AddInstances(Stops, /*bShouldReturnIndices=*/false);

	// THE CHAPEL'S CORNERS, higher than its walls, where the camera sees past them.
	const FIntRect& Room = Plan.Town.ChapelRoom;
	for (const FIntPoint& Corner : {FIntPoint(Room.Min.X - 1, Room.Min.Y - 1), FIntPoint(Room.Max.X, Room.Min.Y - 1),
									FIntPoint(Room.Min.X - 1, Room.Max.Y), FIntPoint(Room.Max.X, Room.Max.Y)})
	{
		const int32 Index = Plan.IndexOf(Corner);
		if (Index != INDEX_NONE && Plan.Town.Cells[Index] == ECataclysmTownCell::Wall
			&& !HidesWalkedGround(Plan, FIntRect(Corner, Corner + FIntPoint(1, 1))))
		{
			constexpr float High = 650.0f;
			Put(ECataclysmTownPiece::Large, FromTheMiddle(Plan, Corner.X + 0.5, Corner.Y + 0.5) + FVector(0, 0, High * 0.5),
				FVector(Cell * 0.8f, Cell * 0.8f, High), FRotator::ZeroRotator);
		}
	}

	// THE ARMS, out of the depth beside the ground, and eyes on them. None rises where it would hide walked ground.
	constexpr int32 Arms = 30;
	constexpr int32 EyesOnAnArm = 5;
	for (int32 Arm = 0; Arm < Arms && !Rim.IsEmpty(); ++Arm)
	{
		const FIntPoint At = Rim[Stream.RandRange(0, Rim.Num() - 1)];
		const FIntPoint Step = Steps[Stream.RandRange(0, 3)];
		const FIntPoint Beside = IsDepth(At + Step) ? At + Step : At;
		const bool bLow = !IsDepth(Beside) || HidesWalkedGround(Plan, FIntRect(Beside, Beside + FIntPoint(1, 1)));
		const float Top = bLow ? -30.0f : Stream.FRandRange(120.0f, 420.0f);
		constexpr float Long = 1400.0f;
		const FVector Middle = FromTheMiddle(Plan, Beside.X + 0.5, Beside.Y + 0.5) + FVector(0.0, 0.0, Top - Long * 0.5f);
		Put(ECataclysmTownPiece::Arm, Middle, FVector(190.0f, 190.0f, Long), Yaw(Stream.FRandRange(0.0f, 360.0f)));
		for (int32 Eye = 0; Eye < EyesOnAnArm; ++Eye)
		{
			const FVector Off(Stream.FRandRange(-90.0f, 90.0f), Stream.FRandRange(-90.0f, 90.0f),
							  Stream.FRandRange(-Long * 0.5f, Long * 0.5f));
			Put(ECataclysmTownPiece::Eye, Middle + Off, FVector(Stream.FRandRange(18.0f, 40.0f)), FRotator::ZeroRotator);
		}
	}

	// THINGS stand on closed cells only, beside what is there, so nothing drawn on walked ground is higher than a step.
	constexpr int32 Things = 200;
	for (int32 Thing = 0; Thing < Things && !Closed.IsEmpty(); ++Thing)
	{
		const FIntPoint At = Closed[Stream.RandRange(0, Closed.Num() - 1)];
		const FIntPoint Side = Steps[Stream.RandRange(0, 3)];
		const float High = Stream.FRandRange(40.0f, 80.0f);
		const FVector Along(Side.Y, Side.X, 0.0);
		const FVector Where = FromTheMiddle(Plan, At.X + 0.5, At.Y + 0.5) + FVector(Side.X, Side.Y, 0.0) * (Cell * 0.5f - 45.0f)
			+ Along * Stream.FRandRange(-120.0f, 120.0f);
		Put(ECataclysmTownPiece::Thing, Where + FVector(0.0, 0.0, High * 0.5f),
			FVector(Stream.FRandRange(50.0f, 85.0f), Stream.FRandRange(50.0f, 85.0f), High),
			Yaw(Stream.FRandRange(0.0f, 360.0f)));
	}
	constexpr int32 Stones = 1200;
	for (int32 Stone = 0; Stone < Stones; ++Stone)
	{
		const FIntPoint At(Stream.RandRange(0, Plan.Width - 1), Stream.RandRange(0, Plan.Height - 1));
		if (IsDepth(At))
		{
			continue;
		}
		const float Wide = Stream.FRandRange(12.0f, 55.0f);
		Put(ECataclysmTownPiece::Rubble,
			FromTheMiddle(Plan, At.X + Stream.FRandRange(0.1f, 0.9f), At.Y + Stream.FRandRange(0.1f, 0.9f)),
			FVector(Wide, Wide, FMath::Min(Wide, 22.0f)), Yaw(Stream.FRandRange(0.0f, 360.0f)));
	}

	// AND IN THE DEPTH: drifting pieces, and far below them one flat piece for the city.
	constexpr int32 Drifting = 80;
	for (int32 Piece = 0; Piece < Drifting; ++Piece)
	{
		const FIntPoint At(Stream.RandRange(-3, Plan.Width + 2), Stream.RandRange(-3, Plan.Height + 2));
		if (!IsDepth(At))
		{
			continue;
		}
		const float Wide = Stream.FRandRange(80.0f, 320.0f);
		Put(ECataclysmTownPiece::Drift,
			FromTheMiddle(Plan, At.X + 0.5, At.Y + 0.5) - FVector(0.0, 0.0, Stream.FRandRange(300.0f, 1500.0f)),
			FVector(Wide, Wide, Wide * 0.6f), Yaw(Stream.FRandRange(0.0f, 360.0f)));
	}
	constexpr float CityBelowCm = 6000.0f;
	Put(ECataclysmTownPiece::CityBelow, FVector(0.0, 0.0, -CityBelowCm),
		FVector(Plan.Width * Cell * 2.0f, Plan.Height * Cell * 2.0f, 10.0f), FRotator::ZeroRotator);

	for (int32 Form = 0; Form < Drawn.Num(); ++Form)
	{
		if (Drawn[Form] && !Placed[Form].IsEmpty())
		{
			Drawn[Form]->AddInstances(Placed[Form], /*bShouldReturnIndices=*/false);
		}
	}
	UE_LOG(LogCataclysm, Log, TEXT("Town: %d solid things, %d edge blocks and %lld triangles in %d models put up in %.0f ms"),
		   Standing.Num(), Edge->GetInstanceCount(), TriangleCount(), Drawn.Num(),
		   (FPlatformTime::Seconds() - Began) * 1000.0);
}
