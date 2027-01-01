// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmOpenGround.h"

#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Cataclysm.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFieldGround.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmIslandGround.h"
#include "Dungeon/CataclysmTownGround.h"
#include "Dungeon/CataclysmVillageGround.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "MeshUVChannelInfo.h"
#include "StaticMeshAttributes.h"
#include "UObject/ConstructorHelpers.h"

const FName ACataclysmOpenGround::EdgeProfile(TEXT("InvisibleWall"));
const FName ACataclysmOpenGround::MaterialSlot(TEXT("Grey"));
const FName ACataclysmOpenGround::UpperSlot(TEXT("UpperGrey"));

namespace CataclysmOpenGround
{
	/** Mixed into the floor's seed, so what is only drawn takes no number from what is carved. */
	constexpr int32 LookSalt = 0x6C6F6F6B;
}

FVector ACataclysmOpenGround::FromTheMiddle(const FCataclysmFloorPlan& Plan, double CellsX, double CellsY)
{
	// `CellsX` COUNTS FROM THE GRID'S CORNER and a cell's middle is its number and a half: `WorldOfCell` puts cell
	// (Width - 1) / 2 on the middle of the floor.
	const double Cell = FCataclysmFloorGenerator::CellSizeCm;
	return FVector((CellsX - Plan.Width * 0.5) * Cell, (CellsY - Plan.Height * 0.5) * Cell, 0.0);
}

bool ACataclysmOpenGround::HidesWalkedGround(const FCataclysmFloorPlan& Plan, const FIntRect& Cells)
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

ACataclysmOpenGround::FPlaces::FPlaces(const ACataclysmOpenGround& InGround, int32 Seed)
	: Stream(FCataclysmFloorGenerator::SeedForFloor(Seed, CataclysmOpenGround::LookSalt)), Ground(InGround)
{
	Placed.SetNum(Ground.Drawn.Num());
}

void ACataclysmOpenGround::FPlaces::Put(int32 Kind, const FVector& Middle, const FVector& Size, const FRotator& Turn)
{
	PutForm(Kind, Stream.RandRange(0, Ground.Kinds()[Kind].Forms - 1), Middle, Size, Turn);
}

void ACataclysmOpenGround::FPlaces::PutForm(int32 Kind, int32 Form, const FVector& Middle, const FVector& Size, const FRotator& Turn)
{
	Placed[Ground.FirstForm(Kind) + Form].Add(FTransform(Turn, Middle, Size / UnitCm));
}

void ACataclysmOpenGround::FPlaces::Stop(const FCataclysmGroundSolid& Solid)
{
	Stops.Add(FTransform(Yaw(Solid.YawDegrees), Solid.Foot + FVector(0.0, 0.0, Solid.Size.Z * 0.5), Solid.Size / UnitCm));
}

ACataclysmOpenGround::ACataclysmOpenGround()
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
		// NOT TOLD TO THE NAVIGATION. The mesh ends where the ground does. What stands on walked ground in Death's village is told
		// by the village itself (`ACataclysmVillageGround`, its `Stops`).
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

int32 ACataclysmOpenGround::FirstForm(int32 Kind) const
{
	int32 First = 0;
	for (int32 Before = 0; Before < Kind; ++Before)
	{
		First += Kinds()[Before].Forms;
	}
	return First;
}

int32 ACataclysmOpenGround::PiecesOfKind(int32 Kind) const
{
	int32 Count = 0;
	const int32 First = FirstForm(Kind);
	for (int32 Form = 0; Form < Kinds()[Kind].Forms; ++Form)
	{
		const int32 Index = First + Form;
		Count += Drawn.IsValidIndex(Index) && Drawn[Index] ? Drawn[Index]->GetInstanceCount() : 0;
	}
	return Count;
}

int64 ACataclysmOpenGround::TriangleCount() const
{
	int64 Triangles = MoreTriangles();
	for (const UInstancedStaticMeshComponent* Pieces : Drawn)
	{
		const UStaticMesh* Model = Pieces ? Pieces->GetStaticMesh().Get() : nullptr;
		Triangles += Model ? static_cast<int64>(Pieces->GetInstanceCount()) * Model->GetNumTriangles(0) : 0;
	}
	return Triangles;
}

UStaticMesh* ACataclysmOpenGround::MakeModel(int32 Kind, int32 Form, int32 Squares, UMaterialInterface* Material)
{
	FMeshDescription Shape;
	FStaticMeshAttributes Attributes(Shape);
	Attributes.Register();
	const int32 Points = 6 * (Squares + 1) * (Squares + 1);
	Shape.ReserveNewVertices(Points);
	Shape.ReserveNewVertexInstances(Points);
	Shape.ReserveNewTriangles(12 * Squares * Squares);
	const FPolygonGroupID Group = Shape.CreatePolygonGroup();
	Attributes.GetPolygonGroupMaterialSlotNames()[Group] = MaterialSlot;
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
			return Shaped(Kind, Form, Out * 0.5 + Along * (U - 0.5) + Across * (V - 0.5)) * UnitCm;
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

	return BuildModel(this, Shape, Material);
}

FMeshUVChannelInfo ACataclysmOpenGround::DensityOf(const FMeshDescription& Shape, const FName& Slot)
{
	FMeshUVChannelInfo Density(0.0f);
	const FStaticMeshConstAttributes Attributes(Shape);
	const TVertexAttributesConstRef<FVector3f> Positions = Attributes.GetVertexPositions();
	const TVertexInstanceAttributesConstRef<FVector2f> UVs = Attributes.GetVertexInstanceUVs();
	const TPolygonGroupAttributesConstRef<FName> Slots = Attributes.GetPolygonGroupMaterialSlotNames();
	const int32 Channels = FMath::Min<int32>(UVs.GetNumChannels(), UE_ARRAY_COUNT(Density.LocalUVDensities));
	for (int32 Channel = 0; Channel < Channels; ++Channel)
	{
		double Surface = 0.0;
		double Picture = 0.0;
		for (const FTriangleID Triangle : Shape.Triangles().GetElementIDs())
		{
			if (Slots[Shape.GetTrianglePolygonGroup(Triangle)] != Slot)
			{
				continue;
			}
			const TArrayView<const FVertexInstanceID> Corners = Shape.GetTriangleVertexInstances(Triangle);
			const FVector3f At = Positions[Shape.GetVertexInstanceVertex(Corners[0])];
			const FVector2f On = UVs.Get(Corners[0], Channel);
			const double InThePicture = FMath::Abs(FVector2f::CrossProduct(UVs.Get(Corners[1], Channel) - On, UVs.Get(Corners[2], Channel) - On));
			// A TRIANGLE THAT SHOWS ONE POINT OF THE PICTURE says nothing of how large the picture lies on it.
			if (InThePicture > UE_SMALL_NUMBER)
			{
				Picture += InThePicture;
				Surface += FVector3f::CrossProduct(Positions[Shape.GetVertexInstanceVertex(Corners[1])] - At, Positions[Shape.GetVertexInstanceVertex(Corners[2])] - At).Size();
			}
		}
		Density.LocalUVDensities[Channel] = Picture > 0.0 ? static_cast<float>(FMath::Sqrt(Surface / Picture)) : 0.0f;
	}
	return Density;
}

UStaticMesh* ACataclysmOpenGround::BuildModel(UObject* Owner, const FMeshDescription& Shape, UMaterialInterface* Material,
											   UMaterialInterface* Upper)
{
	UStaticMesh* Model = NewObject<UStaticMesh>(Owner, NAME_None, RF_Transient);
	const auto Wear = [Model](UMaterialInterface* Look, const FName& Slot)
	{
		FStaticMaterial& Surface = Model->GetStaticMaterials().Emplace_GetRef(Look, Slot);
#if WITH_EDITORONLY_DATA
		// AN EDITOR BUILD LOOKS A TRIANGLE'S MATERIAL UP BY THIS NAME, which a packaged game does not have.
		Surface.ImportedMaterialSlotName = Slot;
#else
		(void)Surface;
#endif
	};
	Wear(Material, MaterialSlot);
	if (Upper)
	{
		Wear(Upper, UpperSlot);
	}
	// NO SECOND COPY OF ITS TRIANGLES FOR RAY TRACING, which the project does not draw with.
	Model->bSupportRayTracing = false;
	// A PACKAGED GAME DOES NOT WORK THIS OUT ITSELF. Without it the texture streaming stops the game for an error report, for seconds, and cannot tell how sharp a picture has to be.
	for (FStaticMaterial& Surface : Model->GetStaticMaterials())
	{
		Surface.UVChannelData = DensityOf(Shape, Surface.MaterialSlotName);
	}
	UStaticMesh::FBuildMeshDescriptionsParams Params;
	Params.bMarkPackageDirty = false;
	Params.bCommitMeshDescription = false;
	Params.bFastBuild = true;
	const TArray<const FMeshDescription*> Levels = {&Shape};
	return Model->BuildFromMeshDescriptions(Levels, Params) ? Model : nullptr;
}

UInstancedStaticMeshComponent* ACataclysmOpenGround::AddPieces(const FName& Name, UStaticMesh* Mesh)
{
	UInstancedStaticMeshComponent* Made = NewObject<UInstancedStaticMeshComponent>(this, Name);
	Made->SetMobility(PiecesMobility);
	Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Made->SetCanEverAffectNavigation(false);
	Made->SetStaticMesh(Mesh);
	Made->SetupAttachment(GetRootComponent());
	return Made;
}

void ACataclysmOpenGround::MakeTheForms(UMaterialInterface* Grey)
{
	if (!Drawn.IsEmpty())
	{
		return;
	}
	const double Began = FPlatformTime::Seconds();
	double Files = 0.0;
	for (int32 Kind = 0; Kind < Kinds().Num(); ++Kind)
	{
		// ONE GREY FOR EACH KIND, a little different for each model.
		const FCataclysmGroundPieceKind& Models = Kinds()[Kind];
		for (int32 Form = 0; Form < Models.Forms; ++Form)
		{
			const double Asked = FPlatformTime::Seconds();
			UMaterialInterface* const Finished = OwnLook(Kind, Form);
			UStaticMesh* const Finer = OwnModel(Kind, Form);
			Files += FPlatformTime::Seconds() - Asked;
			UMaterialInterface* Paint = Finished ? Finished : Grey;
			if (UMaterialInstanceDynamic* Own = Grey && !Finished ? UMaterialInstanceDynamic::Create(Grey, this) : nullptr)
			{
				const float Shade = Models.Grey * (0.94f + 0.12f * Form / FMath::Max(1, Models.Forms));
				Own->SetVectorParameterValue(TEXT("Color"), FLinearColor(Shade, Shade, Shade));
				Paint = Own;
			}
			UInstancedStaticMeshComponent* Pieces = AddPieces(FName(*FString::Printf(TEXT("Piece_%d_%d"), Kind, Form)),
															  Finer ? Finer : MakeModel(Kind, Form, Models.Squares, Paint));
			// A FINISHED MODEL THAT IS TOLD NO LOOK keeps the ones it was imported with, one for each of its slots.
			if (Finer && Finished)
			{
				Pieces->SetMaterial(0, Paint);
			}
			Pieces->SetCastShadow(Models.bCastsShadow);
			AddInstanceComponent(Pieces);
			Pieces->RegisterComponent();
			Drawn.Add(Pieces);
		}
	}
	UE_LOG(LogCataclysm, Log, TEXT("%s: %d models made in %.0f ms, once for as long as such floors follow each other; %.0f ms of it for files"),
		   PlaceName(), Drawn.Num(), (FPlatformTime::Seconds() - Began) * 1000.0, Files * 1000.0);
}

ACataclysmOpenGround* ACataclysmOpenGround::Raise(UWorld* World, const ACataclysmDungeonFloor& Floor,
												  ACataclysmOpenGround* Standing)
{
	const ECataclysmFloorLayout Layout = Floor.GetPlan().Layout;
	UClass* Wanted = Layout == ECataclysmFloorLayout::VoidTown	 ? ACataclysmTownGround::StaticClass()
		: Layout == ECataclysmFloorLayout::WarField ? ACataclysmFieldGround::StaticClass()
		: Layout == ECataclysmFloorLayout::LavaIslands ? ACataclysmIslandGround::StaticClass()
		: Layout == ECataclysmFloorLayout::DeathVillage ? ACataclysmVillagePlace::StaticClass()
													   : nullptr;
	ACataclysmOpenGround* Raised = IsValid(Standing) ? Standing : nullptr;
	// ANOTHER KIND OF PLACE HAS OTHER MODELS. AND THE PIECES ARE FIXED, so a floor standing somewhere else is given new
	// ones; a floor has always stood at one place.
	if (Raised && (Raised->GetClass() != Wanted || !Raised->GetActorLocation().Equals(Floor.GetActorLocation())))
	{
		Raised->Destroy();
		Raised = nullptr;
	}
	if (!World || !Wanted)
	{
		return nullptr;
	}
	if (!Raised)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<ACataclysmOpenGround>(Wanted, Floor.GetActorLocation(), FRotator::ZeroRotator, Spawn);
	}
	Raised->Edge->ClearInstances();
	Raised->Solids->ClearInstances();
	for (UInstancedStaticMeshComponent* Pieces : Raised->Drawn)
	{
		if (Pieces)
		{
			Pieces->ClearInstances();
		}
	}
	return Raised;
}

TArray<FString> ACataclysmOpenGround::FilesOf(ECataclysmDungeonPlace Place)
{
	switch (Place)
	{
	case ECataclysmDungeonPlace::VoidTown:
		return ACataclysmTownGround::Files();
	case ECataclysmDungeonPlace::LavaIslands:
		return ACataclysmIslandGround::Files();
	default:
		return {};
	}
}

void ACataclysmOpenGround::ReadAheadFor(ECataclysmDungeonPlace Place)
{
	// WHAT IS HERE OR ON ITS WAY ALREADY IS NOT ASKED FOR AGAIN.
	FCataclysmReadyAssets::LoadAhead(FilesOf(Place), /*bWait=*/false);
}

void ACataclysmOpenGround::Fill(const ACataclysmDungeonFloor& Floor, UMaterialInterface* Grey)
{
	MakeTheForms(Grey);
	const double Began = FPlatformTime::Seconds();
	const FCataclysmFloorPlan& Plan = Floor.GetPlan();
	const float Cell = FCataclysmFloorGenerator::CellSizeCm;

	AimSurface->SetBoxExtent(FVector(Plan.Width * Cell * 0.5f + AimSurfaceMarginCm,
									 Plan.Height * Cell * 0.5f + AimSurfaceMarginCm, AimSurfaceThickCm * 0.5f));
	// ITS BODY MADE AGAIN, because the body of a component fixed in place is not resized where it stands.
	AimSurface->RecreatePhysicsState();

	// GATHERED FIRST AND GIVEN TO EACH COMPONENT IN ONE CALL, which costs far less than one call for each piece.
	FPlaces Places(*this, Plan.Seed);
	Place(Plan, Places);
	Solids->AddInstances(Places.Stops, /*bShouldReturnIndices=*/false);
	for (int32 Form = 0; Form < Drawn.Num(); ++Form)
	{
		if (Drawn[Form] && !Places.Placed[Form].IsEmpty())
		{
			Drawn[Form]->AddInstances(Places.Placed[Form], /*bShouldReturnIndices=*/false);
		}
	}
	RaiseMore(Plan);
	UE_LOG(LogCataclysm, Log, TEXT("%s: %d solid things, %d edge blocks and %lld triangles in %d models put up in %.0f ms"),
		   PlaceName(), Places.Stops.Num(), Edge->GetInstanceCount(), TriangleCount(), Drawn.Num(),
		   (FPlatformTime::Seconds() - Began) * 1000.0);
}
