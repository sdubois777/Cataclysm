// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmOpenGround.h"

#include "AI/NavigationSystemBase.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Async/ParallelFor.h"
#include "Cataclysm.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFieldGround.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmIslandGround.h"
#include "Dungeon/CataclysmTownGround.h"
#include "Dungeon/CataclysmVillageGround.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "MeshUVChannelInfo.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshResources.h"
#include "UObject/ConstructorHelpers.h"

const FName ACataclysmOpenGround::EdgeProfile(TEXT("InvisibleWall"));
const FName ACataclysmOpenGround::MaterialSlot(TEXT("Grey"));
const FName ACataclysmOpenGround::UpperSlot(TEXT("UpperGrey"));

namespace CataclysmOpenGround
{
	/** The level's own light, as it was before the first ground with a light of its own: what is put back when the last of them goes. */
	struct FLevelSun
	{
		TWeakObjectPtr<ADirectionalLight> Sun;
		FRotator Turn = FRotator::ZeroRotator;
		float Intensity = 0.0f;
		FLinearColor Colour = FLinearColor::White;
	};
	struct FLevelSky
	{
		TWeakObjectPtr<ASkyLight> Sky;
		float Intensity = 0.0f;
		FLinearColor Colour = FLinearColor::White;
	};
	struct FLevelFog
	{
		TWeakObjectPtr<AExponentialHeightFog> Fog;
		bool bSeen = true;
	};
	TArray<FLevelSun> GLevelSuns;
	TArray<FLevelSky> GLevelSkies;
	TArray<FLevelFog> GLevelFogs;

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
				const float Tone = Models.Grey * (0.94f + 0.12f * Form / FMath::Max(1, Models.Forms));
				Own->SetVectorParameterValue(TEXT("Color"), FLinearColor(Tone, Tone, Tone));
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
	case ECataclysmDungeonPlace::WarField:
		return ACataclysmFieldGround::Files();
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

void ACataclysmOpenGround::BuildModels(UObject* Owner, TConstArrayView<TUniquePtr<FMeshDescription>> Shapes, UMaterialInterface* Look, TArray<UStaticMesh*>& Models)
{
	// THE ENGINE'S OWN `UStaticMesh::BuildFromMeshDescriptions`, its fast way, in three parts: what belongs to the game's thread, what each shape needs for
	// itself, which is nearly all of the time and reads nothing but the shape, and the game's thread again.
	const int32 First = Models.Num();
	TArray<FMeshUVChannelInfo> Densities;
	Densities.SetNum(Shapes.Num());
	for (int32 Which = 0; Which < Shapes.Num(); ++Which)
	{
		UStaticMesh* const Model = NewObject<UStaticMesh>(Owner, NAME_None, RF_Transient);
		FStaticMaterial& Surface = Model->GetStaticMaterials().Emplace_GetRef(Look, MaterialSlot);
#if WITH_EDITORONLY_DATA
		Surface.ImportedMaterialSlotName = MaterialSlot;
#else
		(void)Surface;
#endif
		Model->bSupportRayTracing = false;
		Model->NeverStream = true;
		Model->bDoFastBuild = true;
		Model->SetRenderData(MakeUnique<FStaticMeshRenderData>());
		Model->GetRenderData()->AllocateLODResources(1);
		Model->GetRenderData()->LODResources[0].IndexBuffer.TrySetAllowCPUAccess(false);
		Models.Add(Model);
	}
	ParallelFor(Shapes.Num(), [&](int32 Which)
	{
		UStaticMesh* const Model = Models[First + Which];
		Model->BuildFromMeshDescription(*Shapes[Which], Model->GetRenderData()->LODResources[0]);
		Densities[Which] = DensityOf(*Shapes[Which], MaterialSlot);
	});
	for (int32 Which = 0; Which < Shapes.Num(); ++Which)
	{
		UStaticMesh* const Model = Models[First + Which];
		Model->GetStaticMaterials()[0].UVChannelData = Densities[Which];
		Model->InitResources();
		Model->GetRenderData()->Bounds = Shapes[Which]->GetBounds();
		Model->CalculateExtendedBounds();
		Model->GetRenderData()->ScreenSize[0].Default = 1.0f;
		Model->CreateBodySetup();
		if (Model->GetBodySetup())
		{
			Model->GetBodySetup()->InvalidatePhysicsData();
		}
#if WITH_EDITOR
		const FStaticMeshLODResources& Level = Model->GetRenderData()->LODResources[0];
		for (int32 Section = 0; Section < Level.Sections.Num(); ++Section)
		{
			FMeshSectionInfo Info;
			Info.MaterialIndex = Level.Sections[Section].MaterialIndex;
			Info.bEnableCollision = Level.Sections[Section].bEnableCollision;
			Info.bCastShadow = Level.Sections[Section].bCastShadow;
			Model->GetSectionInfoMap().Set(0, Section, Info);
		}
#endif
	}
}

void ACataclysmOpenGround::ForEachCell(const FIntRect& Cells, TFunctionRef<void(int32, int32)> Do)
{
	const int32 Wide = Cells.Width();
	ParallelFor(Wide * Cells.Height(), [&](int32 Index) { Do(Cells.Min.X + Index % Wide, Cells.Min.Y + Index / Wide); });
}

void ACataclysmOpenGround::MakeTheStops()
{
	const auto Unseen = [this](const TCHAR* Name, const FName& Profile)
	{
		UInstancedStaticMeshComponent* const Made = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Made->SetupAttachment(GetRootComponent());
		Made->SetMobility(PiecesMobility);
		Made->SetVisibility(false);
		Made->SetCastShadow(false);
		Made->SetCollisionProfileName(Profile);
		// TOLD TO THE NAVIGATION, unlike the edge and the other solids: these stand on ground that is walked on.
		Made->SetCanEverAffectNavigation(true);
		Made->SetStaticMesh(Solids->GetStaticMesh());
		return Made;
	};
	HighStops = Unseen(TEXT("HighStops"), TEXT("BlockAll"));
	LowStops = Unseen(TEXT("LowStops"), EdgeProfile);
}

void ACataclysmOpenGround::PutUpTheStops(TConstArrayView<const FCataclysmGroundSolid*> Blocked)
{
	TArray<FTransform> High, Low;
	for (const FCataclysmGroundSolid* const Solid : Blocked)
	{
		if (Solid->IsAStopOfItsOwn())
		{
			// A BODY STEPS ONTO WHAT IS LOWER THAN 45 CM: what stops it is never lower than a wall, and a shot passes `LowStops` whatever its height.
			const bool bLow = Solid->Size.Z < FCataclysmGroundSolid::ShotsPassBelowCm;
			const FVector Size(Solid->Size.X, Solid->Size.Y, bLow ? FCataclysmGroundSolid::LowStopsAreCm : Solid->Size.Z);
			(bLow ? Low : High).Add(FTransform(FRotator(0.0, Solid->YawDegrees, 0.0), Solid->Foot + FVector(0.0, 0.0, Size.Z * 0.5), Size / UnitCm));
		}
	}
	HighStops->ClearInstances();
	LowStops->ClearInstances();
	HighStops->AddInstances(High, /*bShouldReturnIndices=*/false);
	LowStops->AddInstances(Low, /*bShouldReturnIndices=*/false);
	FNavigationSystem::UpdateComponentData(*HighStops);
	FNavigationSystem::UpdateComponentData(*LowStops);
}

int32 ACataclysmOpenGround::PutUpTheRows(TConstArrayView<TArray<FTransform>> Places, TFunctionRef<UInstancedStaticMeshComponent*(int32)> Make)
{
	PieceParts.SetNum(Places.Num());
	int32 Missing = 0;
	for (int32 Row = 0; Row < Places.Num(); ++Row)
	{
		if (PieceParts[Row])
		{
			PieceParts[Row]->ClearInstances();
		}
		if (Places[Row].IsEmpty())
		{
			continue;
		}
		if (!PieceParts[Row])
		{
			PieceParts[Row] = Make(Row);
			if (!PieceParts[Row])
			{
				++Missing;
				continue;
			}
		}
		PieceParts[Row]->AddInstances(Places[Row], /*bShouldReturnIndices=*/false);
	}
	return Missing;
}

UInstancedStaticMeshComponent* ACataclysmOpenGround::MakeARow(const FString& Name, UStaticMesh* Model, bool bCastsShadow, int32 DrawnToCm)
{
	UInstancedStaticMeshComponent* const Part = AddPieces(FName(*Name), Model);
	Part->SetCastShadow(bCastsShadow);
	if (DrawnToCm > 0)
	{
		Part->SetCullDistances(DrawnToCm, DrawnToCm);
	}
	AddInstanceComponent(Part);
	Part->RegisterComponent();
	return Part;
}

UStaticMeshComponent* ACataclysmOpenGround::Stand(UStaticMesh* Model, UMaterialInterface* Look, const FVector& At, const FVector& Size, bool bCastsShadow)
{
	UStaticMeshComponent* const Part = NewObject<UStaticMeshComponent>(this);
	Part->SetMobility(PiecesMobility);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCanEverAffectNavigation(false);
	Part->SetStaticMesh(Model);
	Part->SetMaterial(0, Look);
	Part->SetCastShadow(bCastsShadow);
	Part->SetupAttachment(GetRootComponent());
	Part->SetRelativeLocation(At);
	Part->SetRelativeScale3D(Size);
	AddInstanceComponent(Part);
	Part->RegisterComponent();
	return Part;
}

FString ACataclysmOpenGround::Sow(TConstArrayView<TArray<TArray<FTransform>>> Places, const FVector& Corner, TFunctionRef<void(int32, int32, FMeshDescription&)> Shape, TFunctionRef<FSownSeen(int32)> SeenAs)
{
	for (UInstancedStaticMeshComponent* const Old : SownParts)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	SownParts.Reset();
	SownKinds.Reset();
	if (SownModels.IsEmpty())
	{
		TArray<TUniquePtr<FMeshDescription>> Shapes;
		for (int32 Kind = 0; Kind < Places.Num(); ++Kind)
		{
			for (int32 Form = 0; Form < Places[Kind].Num(); ++Form)
			{
				Shape(Kind, Form, *Shapes.Add_GetRef(MakeUnique<FMeshDescription>()));
			}
		}
		TArray<UStaticMesh*> Made;
		BuildModels(this, Shapes, nullptr, Made);
		for (UStaticMesh* const One : Made)
		{
			SownModels.Add(One);
		}
	}
	FString Said;
	int32 Model = 0;
	for (int32 Kind = 0; Kind < Places.Num(); ++Kind)
	{
		const FSownSeen Seen = SeenAs(Kind);
		int32 Many = 0;
		for (const TArray<FTransform>& Form : Places[Kind])
		{
			UStaticMesh* const Its = SownModels[Model++];
			Many += Form.Num();
			if (Form.IsEmpty() || !SownLooks[Kind])
			{
				continue;
			}
			UInstancedStaticMeshComponent* const Part = NewObject<UInstancedStaticMeshComponent>(this);
			Part->SetMobility(PiecesMobility);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetCanEverAffectNavigation(false);
			Part->SetStaticMesh(Its);
			Part->SetMaterial(0, SownLooks[Kind]);
			Part->SetCastShadow(Seen.bCastsShadow);
			if (Seen.DrawnToCm > 0)
			{
				Part->SetCullDistances(0, Seen.DrawnToCm);
			}
			Part->InstancingRandomSeed = Model;
			Part->SetupAttachment(GetRootComponent());
			Part->SetRelativeLocation(Corner);
			Part->AddInstances(Form, /*bShouldReturnIndices=*/false, /*bWorldSpace=*/false);
			AddInstanceComponent(Part);
			Part->RegisterComponent();
			SownParts.Add(Part);
			SownKinds.Add(static_cast<uint8>(Kind));
		}
		if (UMaterialInstanceDynamic* const Own = Cast<UMaterialInstanceDynamic>(SownLooks[Kind]))
		{
			Own->SetScalarParameterValue(TEXT("FloorAt"), static_cast<float>(GetActorLocation().Z));
		}
		Said += FString::Printf(TEXT(" %d"), Many);
	}
	return Said;
}

void ACataclysmOpenGround::PutUpTheLight(const FCataclysmGroundLight& Light)
{
	using namespace CataclysmOpenGround;
	UWorld* const World = GetWorld();
	if (!World)
	{
		return;
	}
	// WHAT IS LEFT OF A LEVEL THAT IS GONE is forgotten, and what a level's light was is remembered once for the level, before it is changed:
	// a second such ground would else remember the first one's.
	GLevelSuns.RemoveAll([](const FLevelSun& Kept) { return !Kept.Sun.IsValid(); });
	GLevelSkies.RemoveAll([](const FLevelSky& Kept) { return !Kept.Sky.IsValid(); });
	GLevelFogs.RemoveAll([](const FLevelFog& Kept) { return !Kept.Fog.IsValid(); });
	for (TActorIterator<ADirectionalLight> Sun(World); Sun; ++Sun)
	{
		const ADirectionalLight* const Level = *Sun;
		if (!GLevelSuns.ContainsByPredicate([Level](const FLevelSun& Kept) { return Kept.Sun.Get() == Level; }))
		{
			GLevelSuns.Add({*Sun, Sun->GetActorRotation(), Sun->GetLightComponent()->Intensity, Sun->GetLightComponent()->GetLightColor()});
		}
		Sun->SetActorRotation(Light.SunGoes.Rotation());
		Sun->GetLightComponent()->SetIntensity(Light.Sun);
		Sun->GetLightComponent()->SetLightColor(Light.SunColour);
	}
	for (TActorIterator<ASkyLight> Sky(World); Sky; ++Sky)
	{
		const ASkyLight* const Level = *Sky;
		if (!GLevelSkies.ContainsByPredicate([Level](const FLevelSky& Kept) { return Kept.Sky.Get() == Level; }))
		{
			GLevelSkies.Add({*Sky, Sky->GetLightComponent()->Intensity, Sky->GetLightComponent()->GetLightColor()});
		}
		Sky->GetLightComponent()->SetIntensity(Light.Sky);
		Sky->GetLightComponent()->SetLightColor(Light.SkyColour);
	}
	// THE LEVEL'S FOG would lie grey over what is seen beyond the edge, whose own haze is in its material.
	for (TActorIterator<AExponentialHeightFog> Fog(World); Fog; ++Fog)
	{
		if (UExponentialHeightFogComponent* const Own = Fog->GetComponent())
		{
			const AExponentialHeightFog* const Level = *Fog;
			if (!GLevelFogs.ContainsByPredicate([Level](const FLevelFog& Kept) { return Kept.Fog.Get() == Level; }))
			{
				GLevelFogs.Add({*Fog, Own->IsVisible()});
			}
			Own->SetVisibility(false);
		}
	}
	if (!Shade)
	{
		Shade = NewObject<UPostProcessComponent>(this);
		Shade->bUnbound = true;
		Shade->Settings.bOverride_LumenSkylightLeaking = true;
		Shade->Settings.bOverride_LumenFullSkylightLeakingDistance = true;
		// WHERE TWO THINGS TOUCH it stays dark: the share is whole only from a metre and a half on.
		Shade->Settings.LumenFullSkylightLeakingDistance = 150.0f;
		Shade->SetupAttachment(GetRootComponent());
		Shade->RegisterComponent();
	}
	Shade->Settings.LumenSkylightLeaking = Light.IntoTheShade;
}

void ACataclysmOpenGround::PutTheLevelsLightBack()
{
	using namespace CataclysmOpenGround;
	if (Shade)
	{
		Shade->DestroyComponent();
		Shade = nullptr;
	}
	UWorld* const World = GetWorld();
	if (!World)
	{
		return;
	}
	for (TActorIterator<ACataclysmOpenGround> Other(World); Other; ++Other)
	{
		if (*Other != this && Other->Shade && !Other->IsActorBeingDestroyed())
		{
			// ANOTHER GROUND WITH A LIGHT OF ITS OWN STANDS HERE, and the light is its too.
			return;
		}
	}
	GLevelSuns.RemoveAll([World](const FLevelSun& Kept)
	{
		ADirectionalLight* const Sun = Kept.Sun.Get();
		if (Sun && Sun->GetWorld() == World)
		{
			Sun->SetActorRotation(Kept.Turn);
			Sun->GetLightComponent()->SetIntensity(Kept.Intensity);
			Sun->GetLightComponent()->SetLightColor(Kept.Colour);
		}
		return !Sun || Sun->GetWorld() == World;
	});
	GLevelSkies.RemoveAll([World](const FLevelSky& Kept)
	{
		ASkyLight* const Sky = Kept.Sky.Get();
		if (Sky && Sky->GetWorld() == World)
		{
			Sky->GetLightComponent()->SetIntensity(Kept.Intensity);
			Sky->GetLightComponent()->SetLightColor(Kept.Colour);
		}
		return !Sky || Sky->GetWorld() == World;
	});
	GLevelFogs.RemoveAll([World](const FLevelFog& Kept)
	{
		AExponentialHeightFog* const Fog = Kept.Fog.Get();
		if (Fog && Fog->GetWorld() == World)
		{
			Fog->GetComponent()->SetVisibility(Kept.bSeen);
		}
		return !Fog || Fog->GetWorld() == World;
	});
}

void ACataclysmOpenGround::Destroyed()
{
	if (Shade)
	{
		PutTheLevelsLightBack();
	}
	Super::Destroyed();
}
