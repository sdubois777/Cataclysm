// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmTownGround.h"

#include "Cataclysm.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmTownPieces.h"
#include "Dungeon/CataclysmTownSoil.h"
#include "Dungeon/CataclysmTownSown.h"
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
	MakeTheStops();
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
		if (!Solid.IsAStopOfItsOwn())
		{
			Places.Stop(Solid);
		}
	}
}

void ACataclysmTownGround::PutUpThePieces()
{
	TArray<const FCataclysmGroundSolid*> Blocked;
	for (const FCataclysmTownSolid& Solid : Standing.Blocked)
	{
		Blocked.Add(&Solid);
	}
	PutUpTheStops(Blocked);

	const TConstArrayView<FCataclysmTownPieceRow> Rows = CataclysmTownPieces::All();
	TArray<TArray<FTransform>> Places;
	Places.SetNum(Rows.Num());
	for (const FCataclysmTownPlaced& One : Standing.Pieces)
	{
		Places[One.Row].Add(One.Place);
	}
	PlayersPlace = CataclysmTownPieces::PlaceCollection();
	const int32 Missing = PutUpTheRows(Places, [this, &Rows](int32 Row) -> UInstancedStaticMeshComponent*
	{
		UStaticMesh* const Model = CataclysmTownPieces::ModelOf(Rows[Row]);
		if (!Model)
		{
			return nullptr;
		}
		const ECataclysmTownPieceKind Kind = Rows[Row].Kind;
		const bool bFlat = Kind == ECataclysmTownPieceKind::GrowthOnGround || Kind == ECataclysmTownPieceKind::GrowthOnWall || Kind == ECataclysmTownPieceKind::Slime;
		const bool bSmall = bFlat || Kind == ECataclysmTownPieceKind::Sac || Kind == ECataclysmTownPieceKind::Drum || Kind == ECataclysmTownPieceKind::Small || Kind == ECataclysmTownPieceKind::OnRuinFloor;
		const bool bBelow = Kind == ECataclysmTownPieceKind::City || Kind == ECataclysmTownPieceKind::ArmToCity || Kind == ECataclysmTownPieceKind::Sunken || Kind == ECataclysmTownPieceKind::FountainEye;
		UInstancedStaticMeshComponent* const Part = MakeARow(FString::Printf(TEXT("Town_%s"), Rows[Row].Name), Model, !bSmall && !bBelow, bSmall ? SownDrawnToCm : 0);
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
		return Part;
	});
	PieceTriangles = 0;
	for (int32 Row = 0; Row < Rows.Num(); ++Row)
	{
		PieceTriangles += PieceParts[Row] ? static_cast<int64>(Places[Row].Num()) * Rows[Row].Triangles : 0;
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
	BuildModels(this, Level, Looks[0], Levels);
	BuildModels(this, Hanging, Looks[1], Hangings);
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
	const FCataclysmTownSown Sown = FCataclysmTownSown::Of(Layout, Soil, Standing.Blocked, Corner);
	// THE CLODS ARE THE TORN SIDE'S LEDGES, and are seen as far as that is. None of it throws a shadow.
	const FString Said = Sow(Sown.Places, Corner, [](int32 Kind, int32 Form, FMeshDescription& Into) { FCataclysmTownSown::Shape(static_cast<ECataclysmTownSown>(Kind), Form, Into); },
							 [](int32 Kind) { return FSownSeen{static_cast<ECataclysmTownSown>(Kind) == ECataclysmTownSown::Clod ? 0 : SownDrawnToCm, false}; });
	UE_LOG(LogCataclysm, Log, TEXT("Town: sown, in the order tufts, stones, loose paving stones, slates, clods, drifting stones, dust:%s"), *Said);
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
	PutUpTheLight(CataclysmTownGround::GTownLight);
	const double Ended = FPlatformTime::Seconds();
	RaisedMs = static_cast<float>((Ended - Began) * 1000.0);
	UE_LOG(LogCataclysm, Log, TEXT("Town: the ground raised in %.0f ms: files %.0f, fields %.0f, shapes %.0f, models %.0f, put up %.0f, sown %.0f, pieces %.0f, pictures and light %.0f; %d pieces; %lld triangles of ground in %d models, %lld of the torn side in %d; %d points of gaps closed, %d of scraps taken away"),
		   RaisedMs, (Loaded - Began) * 1000.0, (Worked - Loaded) * 1000.0, (Shaped - Worked) * 1000.0, (Built - Shaped) * 1000.0, (Stood - Built) * 1000.0, (Scattered - Stood) * 1000.0, (Furnished - Scattered) * 1000.0, (Ended - Furnished) * 1000.0, PiecesUp(), Soil.GroundTriangles, Grounds.Num(),
		   Soil.TornTriangles, Sides.Num(), Soil.Closed, Soil.TakenAway);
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
		Town->PutUpTheLight(CataclysmTownGround::GTownLight);
	}
}
