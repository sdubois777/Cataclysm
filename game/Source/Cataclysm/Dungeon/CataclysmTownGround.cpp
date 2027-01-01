// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmTownGround.h"

#include "AI/NavigationSystemBase.h"
#include "Cataclysm.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmTownPieces.h"
#include "Dungeon/CataclysmTownSoil.h"
#include "Dungeon/CataclysmTownSown.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "MeshDescription.h"

namespace CataclysmTownGround
{
	/** The town's light, the same for every town that stands. */
	FCataclysmTownLight GTownLight;

	/** The level's own light, as it was before the first town's: what is put back when its last town goes. */
	struct FTownLevelSun
	{
		TWeakObjectPtr<ADirectionalLight> Sun;
		FRotator Turn = FRotator::ZeroRotator;
		float Intensity = 0.0f;
		FLinearColor Colour = FLinearColor::White;
	};
	struct FTownLevelSky
	{
		TWeakObjectPtr<ASkyLight> Sky;
		float Intensity = 0.0f;
		FLinearColor Colour = FLinearColor::White;
	};
	struct FTownLevelFog
	{
		TWeakObjectPtr<AExponentialHeightFog> Fog;
		bool bSeen = true;
	};
	TArray<FTownLevelSun> GTownLevelSuns;
	TArray<FTownLevelSky> GTownLevelSkies;
	TArray<FTownLevelFog> GTownLevelFogs;

	/** Where the sun's light goes: down, away from the camera and to the right, so shadows lie beside what stands. */
	const FVector SunGoes(0.24, 0.62, -0.75);

	/** How far the bottom of the depth reaches past the floor. */
	constexpr float DepthRoomCm = 9000.0f;

	FString PathOf(const TCHAR* Name)
	{
		return FString::Printf(TEXT("/Game/Models/VoidTown/M_Void_%s.M_Void_%s"), Name, Name);
	}

	UMaterialInterface* LookNamed(const TCHAR* Name)
	{
		UMaterialInterface* const Made = LoadObject<UMaterialInterface>(nullptr, *PathOf(Name));
		if (!Made)
		{
			UE_LOG(LogCataclysm, Error, TEXT("Town: M_Void_%s is MISSING: tools/generate_void_town.py makes it"), Name);
		}
		return Made;
	}

	/** What each kind of sown thing wears, and its stone's own colour. The clods wear the torn side's look and have no name here. */
	struct FSownLook
	{
		const TCHAR* Name;
		FLinearColor Tint;
	};
	const FSownLook SownWears[FCataclysmTownSown::Kinds] = {
		{TEXT("Grass"), FLinearColor::White},				// Tuft
		{TEXT("Small"), FLinearColor(0.135f, 0.130f, 0.122f)}, // Stone
		{TEXT("Small"), FLinearColor(0.185f, 0.178f, 0.165f)}, // Loose
		{TEXT("Small"), FLinearColor(0.078f, 0.083f, 0.091f)}, // Slate
		{nullptr, FLinearColor::White},						// Clod
		{TEXT("Drifting"), FLinearColor(0.15f, 0.148f, 0.142f)}, // Drifting: no lighter than the paving
		{TEXT("Dust"), FLinearColor::White},					// Dust
	};
}

TArray<FString> ACataclysmTownGround::Files()
{
	TArray<FString> All;
	for (const TCHAR* Name : {TEXT("Ground"), TEXT("Torn"), TEXT("Depth"), TEXT("Grass"), TEXT("Small"), TEXT("Drifting"), TEXT("Dust")})
	{
		All.Add(CataclysmTownGround::PathOf(Name));
	}
	// THE PIECES BRING their materials and pictures with them.
	for (const FCataclysmTownPieceRow& Row : CataclysmTownPieces::All())
	{
		// THE PLATES ARE NOT USED: the ground hangs its own.
		if (Row.Kind != ECataclysmTownPieceKind::Plate)
		{
			All.Add(FString::Printf(TEXT("/Game/Models/VoidTown/Pieces/SM_Void_%s.SM_Void_%s"), Row.Name, Row.Name));
		}
	}
	All.Add(TEXT("/Game/Models/VoidTown/Pieces/MPC_Void_Town.MPC_Void_Town"));
	return All;
}

ACataclysmTownGround::ACataclysmTownGround()
{
	// ONLY TO TELL THE EYES where the player is.
	PrimaryActorTick.bCanEverTick = true;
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

void ACataclysmTownGround::Tick(float Seconds)
{
	Super::Tick(Seconds);
	const APlayerController* const Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const APawn* const Body = Player ? Player->GetPawn() : nullptr;
	CataclysmTownPieces::TellThePlayersPlace(GetWorld(), PlayersPlace, Body ? TOptional<FVector>(Body->GetActorLocation()) : TOptional<FVector>());
}

TConstArrayView<FCataclysmGroundPieceKind> ACataclysmTownGround::Kinds() const
{
	// NOTHING IS GREY ANY MORE: every piece has a model of its own (`PutUpThePieces`).
	return TConstArrayView<FCataclysmGroundPieceKind>();
}

FVector ACataclysmTownGround::Shaped(int32 Kind, int32 Form, const FVector& At) const
{
	return At;
}

TArray<FCataclysmTownSolid> ACataclysmTownGround::SolidsOf(const FCataclysmFloorPlan& Plan)
{
	return FCataclysmTownStanding::Of(Plan).Blocked;
}

void ACataclysmTownGround::Place(const FCataclysmFloorPlan& Plan, FPlaces& Places) const
{
	Standing = FCataclysmTownStanding::Of(Plan);
	for (const FCataclysmTownSolid& Solid : Standing.Blocked)
	{
		// WHAT IS LOW OR STANDS ON WALKED GROUND has blocks of its own: `PutUpThePieces`.
		if (!Solid.bOnWalkedGround && Solid.Size.Z >= FCataclysmTownSolid::ShotsPassBelowCm)
		{
			Places.Stop(Solid);
		}
	}
}

void ACataclysmTownGround::PutUpThePieces()
{
	// WHAT STOPS ONE where one walks, and what is so low that a shot passes it.
	TArray<FTransform> High, Low;
	for (const FCataclysmTownSolid& Solid : Standing.Blocked)
	{
		const bool bLow = Solid.Size.Z < FCataclysmTownSolid::ShotsPassBelowCm;
		if (bLow || Solid.bOnWalkedGround)
		{
			// A BODY STEPS ONTO WHAT IS LOWER THAN 45 CM: what stops it is never lower than a wall, and a shot passes `LowStops` whatever its height.
			const FVector Size(Solid.Size.X, Solid.Size.Y, bLow ? FCataclysmTownSolid::LowStopsAreCm : Solid.Size.Z);
			(bLow ? Low : High).Add(FTransform(FRotator(0.0, Solid.YawDegrees, 0.0), Solid.Foot + FVector(0.0, 0.0, Size.Z * 0.5), Size / UnitCm));
		}
	}
	HighStops->ClearInstances();
	LowStops->ClearInstances();
	HighStops->AddInstances(High, /*bShouldReturnIndices=*/false);
	LowStops->AddInstances(Low, /*bShouldReturnIndices=*/false);
	FNavigationSystem::UpdateComponentData(*HighStops);
	FNavigationSystem::UpdateComponentData(*LowStops);

	const TConstArrayView<FCataclysmTownPieceRow> Rows = CataclysmTownPieces::All();
	TArray<TArray<FTransform>> Places;
	Places.SetNum(Rows.Num());
	for (const FCataclysmTownPlaced& One : Standing.Pieces)
	{
		Places[One.Row].Add(One.Place);
	}
	PieceParts.SetNum(Rows.Num());
	PlayersPlace = CataclysmTownPieces::PlaceCollection();
	PieceTriangles = 0;
	int32 Missing = 0;
	for (int32 Row = 0; Row < Rows.Num(); ++Row)
	{
		UInstancedStaticMeshComponent* Part = PieceParts[Row];
		if (Part)
		{
			Part->ClearInstances();
		}
		if (Places[Row].IsEmpty())
		{
			continue;
		}
		if (!Part)
		{
			UStaticMesh* const Model = CataclysmTownPieces::ModelOf(Rows[Row]);
			if (!Model)
			{
				++Missing;
				continue;
			}
			Part = NewObject<UInstancedStaticMeshComponent>(this, FName(*FString::Printf(TEXT("Town_%s"), Rows[Row].Name)));
			Part->SetMobility(PiecesMobility);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetCanEverAffectNavigation(false);
			Part->SetStaticMesh(Model);
			Part->SetupAttachment(GetRootComponent());
			// ITS MATERIAL HAS TO KNOW HOW HIGH THE FLOOR LIES: below it everything fades into the depth.
			TObjectPtr<UMaterialInstanceDynamic>& Look = PieceLooks.FindOrAdd(static_cast<uint8>(Rows[Row].Look));
			if (!Look && Model->GetMaterial(0))
			{
				Look = UMaterialInstanceDynamic::Create(Model->GetMaterial(0), this);
				Look->SetScalarParameterValue(TEXT("FloorAt"), static_cast<float>(GetActorLocation().Z));
			}
			if (Look)
			{
				Part->SetMaterial(0, Look);
			}
			const ECataclysmTownPieceKind Kind = Rows[Row].Kind;
			const bool bFlat = Kind == ECataclysmTownPieceKind::GrowthOnGround || Kind == ECataclysmTownPieceKind::GrowthOnWall || Kind == ECataclysmTownPieceKind::Slime;
			const bool bSmall = bFlat || Kind == ECataclysmTownPieceKind::Sac || Kind == ECataclysmTownPieceKind::Drum || Kind == ECataclysmTownPieceKind::Small || Kind == ECataclysmTownPieceKind::OnRuinFloor;
			const bool bBelow = Kind == ECataclysmTownPieceKind::City || Kind == ECataclysmTownPieceKind::ArmToCity || Kind == ECataclysmTownPieceKind::Sunken || Kind == ECataclysmTownPieceKind::FountainEye;
			Part->SetCastShadow(!bSmall && !bBelow);
			if (bSmall)
			{
				Part->SetCullDistances(SownDrawnToCm, SownDrawnToCm);
			}
			AddInstanceComponent(Part);
			Part->RegisterComponent();
			PieceParts[Row] = Part;
		}
		Part->AddInstances(Places[Row], /*bShouldReturnIndices=*/false);
		PieceTriangles += static_cast<int64>(Places[Row].Num()) * Rows[Row].Triangles;
	}
	if (Missing > 0)
	{
		UE_LOG(LogCataclysm, Error, TEXT("Town: %d kinds of piece have NO MODEL: tools/generate_void_pieces.py makes them"), Missing);
	}
}

void ACataclysmTownGround::ShowThePieces(bool bHouses, bool bChapel, bool bArms)
{
	const TConstArrayView<FCataclysmTownPieceRow> Rows = CataclysmTownPieces::All();
	for (int32 Row = 0; Row < PieceParts.Num(); ++Row)
	{
		if (PieceParts[Row])
		{
			const ECataclysmTownPieceLook Look = Rows[Row].Look;
			PieceParts[Row]->SetVisibility(Look == ECataclysmTownPieceLook::House || Look == ECataclysmTownPieceLook::Things ? bHouses : Look == ECataclysmTownPieceLook::Chapel ? bChapel : bArms);
		}
	}
}

void ACataclysmTownGround::LetTheArmsCastShadows(bool bCast)
{
	const TConstArrayView<FCataclysmTownPieceRow> Rows = CataclysmTownPieces::All();
	for (int32 Row = 0; Row < PieceParts.Num(); ++Row)
	{
		const ECataclysmTownPieceKind Kind = Rows[Row].Kind;
		if (PieceParts[Row] && (Kind == ECataclysmTownPieceKind::ArmStanding || Kind == ECataclysmTownPieceKind::ArmOverEdge || Kind == ECataclysmTownPieceKind::ArmRoundHouse))
		{
			PieceParts[Row]->SetCastShadow(bCast);
		}
	}
}

int32 ACataclysmTownGround::PiecesUp() const
{
	int32 Count = 0;
	for (const UInstancedStaticMeshComponent* const Part : PieceParts)
	{
		Count += Part ? Part->GetInstanceCount() : 0;
	}
	return Count;
}

UStaticMeshComponent* ACataclysmTownGround::Stand(UStaticMesh* Model, UMaterialInterface* Look, const FVector& At, const FVector& Size, bool bCastsShadow)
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

void ACataclysmTownGround::RaiseMore(const FCataclysmFloorPlan& Plan)
{
	const double Began = FPlatformTime::Seconds();
	for (TArray<TObjectPtr<UStaticMeshComponent>>* Last : {&Grounds, &Sides, &Bottom})
	{
		for (UStaticMeshComponent* Part : *Last)
		{
			if (Part)
			{
				Part->DestroyComponent();
			}
		}
		Last->Reset();
	}
	// THE NEXT FLOOR WEARS THE LOOKS THAT ARE THERE.
	if (Looks.IsEmpty())
	{
		for (const TCHAR* Name : {TEXT("Ground"), TEXT("Torn"), TEXT("Depth")})
		{
			UMaterialInterface* const Made = CataclysmTownGround::LookNamed(Name);
			Looks.Add(Made ? UMaterialInstanceDynamic::Create(Made, this) : nullptr);
		}
		for (const CataclysmTownGround::FSownLook& Wears : CataclysmTownGround::SownWears)
		{
			UMaterialInterface* const Made = Wears.Name ? CataclysmTownGround::LookNamed(Wears.Name) : nullptr;
			UMaterialInstanceDynamic* const Own = Made ? UMaterialInstanceDynamic::Create(Made, this) : nullptr;
			if (Own)
			{
				Own->SetVectorParameterValue(TEXT("Tint"), Wears.Tint);
				Own->SetScalarParameterValue(TEXT("Far"), FCataclysmTownSown::DriftCm);
			}
			SownLooks.Add(Wears.Name ? static_cast<UMaterialInterface*>(Own) : static_cast<UMaterialInterface*>(Looks[1]));
		}
	}
	const double Loaded = FPlatformTime::Seconds();
	FCataclysmTownLayout Layout = FCataclysmTownLayout::Of(Plan);
	Layout.Dark = Standing.Dark;
	const FCataclysmTownSoil Soil = FCataclysmTownSoil::Of(Layout);
	const double Worked = FPlatformTime::Seconds();
	TArray<TUniquePtr<FMeshDescription>> Level, Hanging;
	Soil.MakeGround(Level);
	Soil.MakeTorn(Hanging);
	const double Shaped = FPlatformTime::Seconds();
	TArray<UStaticMesh*> Levels, Hangings;
	FCataclysmTownSoil::Build(this, Level, Looks[0], Levels);
	FCataclysmTownSoil::Build(this, Hanging, Looks[1], Hangings);
	const double Built = FPlatformTime::Seconds();
	const FVector Corner = FromTheMiddle(Plan, 0.0, 0.0);
	for (UStaticMesh* const Model : Levels)
	{
		Grounds.Add(Stand(Model, Looks[0], Corner, FVector::OneVector, true));
	}
	for (UStaticMesh* const Model : Hangings)
	{
		Sides.Add(Stand(Model, Looks[1], Corner, FVector::OneVector, true));
	}
	if (UStaticMesh* const Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")))
	{
		if (Looks[2])
		{
			// THE HOLE over the burning city, or none.
			const FVector Hole = Standing.City ? GetActorLocation() + *Standing.City : FVector::ZeroVector;
			Looks[2]->SetScalarParameterValue(TEXT("HoleX"), static_cast<float>(Hole.X));
			Looks[2]->SetScalarParameterValue(TEXT("HoleY"), static_cast<float>(Hole.Y));
			Looks[2]->SetScalarParameterValue(TEXT("HoleDeep"), Standing.City ? FCataclysmTownStanding::HoleDeepCm : 0.0f);
			Looks[2]->SetScalarParameterValue(TEXT("HoleWide"), FCataclysmTownStanding::HoleWideCm);
			Looks[2]->SetScalarParameterValue(TEXT("FloorAt"), static_cast<float>(GetActorLocation().Z));
		}
		// The engine's plane is a metre wide.
		const float Cell = FCataclysmFloorGenerator::CellSizeCm;
		Bottom.Add(Stand(Plane, Looks[2], FVector(0.0, 0.0, -DepthBelowCm), FVector((Plan.Width * Cell + 2.0 * CataclysmTownGround::DepthRoomCm) / 100.0, (Plan.Height * Cell + 2.0 * CataclysmTownGround::DepthRoomCm) / 100.0, 1.0), false));
	}
	const double Stood = FPlatformTime::Seconds();
	Sow(FCataclysmTownSown::Of(Layout, Soil, Standing.Blocked, Corner), Corner);
	const double Scattered = FPlatformTime::Seconds();
	PutUpThePieces();
	const double Furnished = FPlatformTime::Seconds();
	if (Looks[0])
	{
		Soil.Dress(*Looks[0], GetActorLocation() + Corner);
	}
	if (Looks[1])
	{
		Looks[1]->SetScalarParameterValue(TEXT("FloorAt"), static_cast<float>(GetActorLocation().Z));
	}
	SoilTriangles = Soil.GroundTriangles + Soil.TornTriangles;
	PutUpTheLight(*GetWorld());
	const double Ended = FPlatformTime::Seconds();
	RaisedMs = static_cast<float>((Ended - Began) * 1000.0);
	UE_LOG(LogCataclysm, Log, TEXT("Town: the ground raised in %.0f ms: files %.0f, fields %.0f, shapes %.0f, models %.0f, put up %.0f, sown %.0f, pieces %.0f, pictures and light %.0f; %d pieces; %lld triangles of ground in %d models, %lld of the torn side in %d; %d points of gaps closed, %d of scraps taken away"),
		   RaisedMs, (Loaded - Began) * 1000.0, (Worked - Loaded) * 1000.0, (Shaped - Worked) * 1000.0, (Built - Shaped) * 1000.0, (Stood - Built) * 1000.0, (Scattered - Stood) * 1000.0, (Furnished - Scattered) * 1000.0, (Ended - Furnished) * 1000.0, PiecesUp(), Soil.GroundTriangles, Grounds.Num(),
		   Soil.TornTriangles, Sides.Num(), Soil.Closed, Soil.TakenAway);
}

void ACataclysmTownGround::Sow(const FCataclysmTownSown& Sown, const FVector& Corner)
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
		for (int32 Kind = 0; Kind < FCataclysmTownSown::Kinds; ++Kind)
		{
			for (int32 Form = 0; Form < FCataclysmTownSown::FormsOf(static_cast<ECataclysmTownSown>(Kind)); ++Form)
			{
				FCataclysmTownSown::Shape(static_cast<ECataclysmTownSown>(Kind), Form, *Shapes.Add_GetRef(MakeUnique<FMeshDescription>()));
			}
		}
		TArray<UStaticMesh*> Made;
		FCataclysmTownSoil::Build(this, Shapes, nullptr, Made);
		for (UStaticMesh* const One : Made)
		{
			SownModels.Add(One);
		}
	}
	FString Said;
	int32 Model = 0;
	for (int32 Kind = 0; Kind < FCataclysmTownSown::Kinds; ++Kind)
	{
		const ECataclysmTownSown What = static_cast<ECataclysmTownSown>(Kind);
		for (const TArray<FTransform>& Places : Sown.Places[Kind])
		{
			UStaticMesh* const Its = SownModels[Model++];
			if (Places.IsEmpty() || !SownLooks[Kind])
			{
				continue;
			}
			UInstancedStaticMeshComponent* const Part = NewObject<UInstancedStaticMeshComponent>(this);
			Part->SetMobility(PiecesMobility);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetCanEverAffectNavigation(false);
			Part->SetStaticMesh(Its);
			Part->SetMaterial(0, SownLooks[Kind]);
			// NONE THROWS A SHADOW: most are smaller than a hand, and what drifts would draw its shadow anew in every frame.
			Part->SetCastShadow(false);
			if (What != ECataclysmTownSown::Clod)
			{
				Part->SetCullDistances(0, SownDrawnToCm);
			}
			Part->InstancingRandomSeed = Model;
			Part->SetupAttachment(GetRootComponent());
			Part->SetRelativeLocation(Corner);
			Part->AddInstances(Places, /*bShouldReturnIndices=*/false, /*bWorldSpace=*/false);
			AddInstanceComponent(Part);
			Part->RegisterComponent();
			SownParts.Add(Part);
			SownKinds.Add(static_cast<uint8>(Kind));
		}
		if (UMaterialInstanceDynamic* const Own = Cast<UMaterialInstanceDynamic>(SownLooks[Kind]))
		{
			Own->SetScalarParameterValue(TEXT("FloorAt"), static_cast<float>(GetActorLocation().Z));
		}
		Said += FString::Printf(TEXT(" %d"), Sown.CountOf(What));
	}
	UE_LOG(LogCataclysm, Log, TEXT("Town: sown, in the order tufts, stones, loose paving stones, slates, clods, drifting stones, dust:%s"), *Said);
}

bool ACataclysmTownGround::IsSown(const UInstancedStaticMeshComponent& Part) const
{
	return SownParts.ContainsByPredicate([&Part](const TObjectPtr<UInstancedStaticMeshComponent>& One) { return One.Get() == &Part; });
}

void ACataclysmTownGround::ShowTheSown(bool bLying, bool bClods, bool bHanging)
{
	for (int32 Index = 0; Index < SownParts.Num(); ++Index)
	{
		const ECataclysmTownSown Kind = static_cast<ECataclysmTownSown>(SownKinds[Index]);
		if (UInstancedStaticMeshComponent* const Part = SownParts[Index])
		{
			Part->SetVisibility(Kind == ECataclysmTownSown::Clod ? bClods : Kind == ECataclysmTownSown::Drifting || Kind == ECataclysmTownSown::Dust ? bHanging : bLying);
		}
	}
}

void ACataclysmTownGround::SetTheLight(UWorld* World, const FCataclysmTownLight& Light)
{
	CataclysmTownGround::GTownLight = Light;
	if (!World)
	{
		return;
	}
	for (TActorIterator<ACataclysmTownGround> Town(World); Town; ++Town)
	{
		Town->PutUpTheLight(*World);
	}
}

void ACataclysmTownGround::PutUpTheLight(UWorld& World)
{
	using namespace CataclysmTownGround;
	const FCataclysmTownLight& Light = GTownLight;
	// WHAT IS LEFT OF A LEVEL THAT IS GONE is forgotten, and what a level's light was is remembered once for the level, before it is changed:
	// a second town would else remember the first one's.
	GTownLevelSuns.RemoveAll([](const FTownLevelSun& Kept) { return !Kept.Sun.IsValid(); });
	GTownLevelSkies.RemoveAll([](const FTownLevelSky& Kept) { return !Kept.Sky.IsValid(); });
	GTownLevelFogs.RemoveAll([](const FTownLevelFog& Kept) { return !Kept.Fog.IsValid(); });
	for (TActorIterator<ADirectionalLight> Sun(&World); Sun; ++Sun)
	{
		const ADirectionalLight* const Level = *Sun;
		if (!GTownLevelSuns.ContainsByPredicate([Level](const FTownLevelSun& Kept) { return Kept.Sun.Get() == Level; }))
		{
			GTownLevelSuns.Add({*Sun, Sun->GetActorRotation(), Sun->GetLightComponent()->Intensity, Sun->GetLightComponent()->GetLightColor()});
		}
		Sun->SetActorRotation(SunGoes.Rotation());
		Sun->GetLightComponent()->SetIntensity(Light.Sun);
		Sun->GetLightComponent()->SetLightColor(Light.SunColour);
	}
	for (TActorIterator<ASkyLight> Sky(&World); Sky; ++Sky)
	{
		const ASkyLight* const Level = *Sky;
		if (!GTownLevelSkies.ContainsByPredicate([Level](const FTownLevelSky& Kept) { return Kept.Sky.Get() == Level; }))
		{
			GTownLevelSkies.Add({*Sky, Sky->GetLightComponent()->Intensity, Sky->GetLightComponent()->GetLightColor()});
		}
		Sky->GetLightComponent()->SetIntensity(Light.Sky);
		Sky->GetLightComponent()->SetLightColor(Light.SkyColour);
	}
	// THE LEVEL'S FOG would lie grey over the depth, whose own haze is in its material.
	for (TActorIterator<AExponentialHeightFog> Fog(&World); Fog; ++Fog)
	{
		if (UExponentialHeightFogComponent* const Own = Fog->GetComponent())
		{
			const AExponentialHeightFog* const Level = *Fog;
			if (!GTownLevelFogs.ContainsByPredicate([Level](const FTownLevelFog& Kept) { return Kept.Fog.Get() == Level; }))
			{
				GTownLevelFogs.Add({*Fog, Own->IsVisible()});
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

void ACataclysmTownGround::PutTheLevelsLightBack()
{
	using namespace CataclysmTownGround;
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
	for (TActorIterator<ACataclysmTownGround> Town(World); Town; ++Town)
	{
		if (*Town != this && !Town->IsActorBeingDestroyed())
		{
			// ANOTHER TOWN STANDS HERE, and the light is its too.
			return;
		}
	}
	GTownLevelSuns.RemoveAll([World](const FTownLevelSun& Kept)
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
	GTownLevelSkies.RemoveAll([World](const FTownLevelSky& Kept)
	{
		ASkyLight* const Sky = Kept.Sky.Get();
		if (Sky && Sky->GetWorld() == World)
		{
			Sky->GetLightComponent()->SetIntensity(Kept.Intensity);
			Sky->GetLightComponent()->SetLightColor(Kept.Colour);
		}
		return !Sky || Sky->GetWorld() == World;
	});
	GTownLevelFogs.RemoveAll([World](const FTownLevelFog& Kept)
	{
		AExponentialHeightFog* const Fog = Kept.Fog.Get();
		if (Fog && Fog->GetWorld() == World)
		{
			Fog->GetComponent()->SetVisibility(Kept.bSeen);
		}
		return !Fog || Fog->GetWorld() == World;
	});
}

void ACataclysmTownGround::Destroyed()
{
	PutTheLevelsLightBack();
	Super::Destroyed();
}
