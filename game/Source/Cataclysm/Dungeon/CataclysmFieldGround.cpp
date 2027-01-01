// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFieldGround.h"

#include "Cataclysm.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmFieldSown.h"
#include "Dungeon/CataclysmFieldTraces.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MeshDescription.h"

namespace CataclysmFieldGround
{
	/** The field's light, the same for every field that stands. */
	FCataclysmFieldLight GFieldLight;

	FString PathOf(const TCHAR* Name)
	{
		return FString::Printf(TEXT("/Game/Models/WarField/M_War_%s.M_War_%s"), Name, Name);
	}

	UMaterialInterface* LookNamed(const TCHAR* Name)
	{
		UMaterialInterface* const Made = LoadObject<UMaterialInterface>(nullptr, *PathOf(Name));
		if (!Made)
		{
			UE_LOG(LogCataclysm, Error, TEXT("War field: M_War_%s is MISSING: tools/generate_war_field.py makes it"), Name);
		}
		return Made;
	}

	/** What each kind of sown thing has for a colour, in the kinds' order. All wear `M_War_Sown`. */
	const FLinearColor SownTints[FCataclysmFieldSown::Kinds] = {
		FLinearColor(0.098f, 0.087f, 0.074f), // Clod: dried, so paler than the bank it lies on
		FLinearColor(0.118f, 0.113f, 0.104f), // Stone
		FLinearColor(0.122f, 0.110f, 0.086f), // Tuft
		FLinearColor(0.150f, 0.132f, 0.100f), // Straw
		FLinearColor(0.105f, 0.086f, 0.065f), // Splinter
		FLinearColor(0.175f, 0.150f, 0.112f), // Arrow
	};

	/** What is flat, lies deep in a trench or is far below throws no shadow that anybody sees, and flames throw none. */
	bool CastsShadow(const FCataclysmFieldPieceRow& Row)
	{
		using EKind = ECataclysmFieldPieceKind;
		return Row.Kind != EKind::TrenchFloor && Row.Kind != EKind::FilledWay && Row.Kind != EKind::Fire && Row.Kind != EKind::FarEnd && Row.High.Z > 8.0;
	}

	/** Where the marks count from: a little before the grid's corner. */
	FVector CornerOf(const FCataclysmFloorPlan& Plan)
	{
		return ACataclysmOpenGround::FromTheMiddle(Plan, 0.0, 0.0) - FVector(FCataclysmFieldTraces::BeyondCm, FCataclysmFieldTraces::BeyondCm, 0.0);
	}
}

FCataclysmFieldLight::FCataclysmFieldLight()
{
	Sun = 1.815f;
	SunColour = FLinearColor(0.922f, 0.939f, 1.0f);
	// THE LEVEL'S SKY is blue already, so its colour takes blue away.
	Sky = 8.360f;
	SkyColour = FLinearColor(1.0f, 0.611f, 0.390f);
	IntoTheShade = 0.45f;
	// AS BAKED INTO THE MUD'S PICTURES: `SUN` in `tools/models/war_mud.py`, whose x is this Y.
	SunGoes = FVector(0.20, 0.70, -0.62);
}

TArray<FString> ACataclysmFieldGround::Files()
{
	TArray<FString> All;
	for (const TCHAR* Name : {TEXT("Ground"), TEXT("Sown")})
	{
		All.Add(CataclysmFieldGround::PathOf(Name));
	}
	// THE PIECES BRING their materials and pictures with them.
	for (const FCataclysmFieldPieceRow& Row : CataclysmFieldPieces::All())
	{
		All.Add(FString::Printf(TEXT("/Game/Models/WarField/Pieces/SM_War_%s.SM_War_%s"), Row.Name, Row.Name));
	}
	return All;
}

ACataclysmFieldGround::ACataclysmFieldGround()
{
	PrimaryActorTick.bCanEverTick = true;
	MakeTheStops();
}

void ACataclysmFieldGround::Tick(float Seconds)
{
	Super::Tick(Seconds);
	const UWorld* const World = GetWorld();
	const APlayerController* const Player = World ? World->GetFirstPlayerController() : nullptr;
	if (const APawn* const Body = Player ? Player->GetPawn() : nullptr)
	{
		Fires.Follow(Body->GetActorLocation(), World->GetTimeSeconds());
	}
}

TConstArrayView<FCataclysmGroundPieceKind> ACataclysmFieldGround::Kinds() const
{
	// NOTHING IS GREY ANY MORE: every piece has a model of its own (`PutUpThePieces`).
	return TConstArrayView<FCataclysmGroundPieceKind>();
}

FVector ACataclysmFieldGround::Shaped(int32 Kind, int32 Form, const FVector& At) const
{
	return At;
}

void ACataclysmFieldGround::Place(const FCataclysmFloorPlan& Plan, FPlaces& Places) const
{
	Began = FPlatformTime::Seconds();
	Standing = *FCataclysmFieldStanding::For(Plan);
	Marks = FCataclysmFieldTraces::Of(Plan, Standing);
	Soil = MakeShared<FCataclysmFieldSoil>(FCataclysmFieldSoil::Of(Marks));
	Worked = FPlatformTime::Seconds();
	for (const FCataclysmFieldSolid& Solid : Standing.Blocked)
	{
		// WHAT IS LOW OR STANDS ON WALKED GROUND has blocks of its own: `PutUpThePieces`.
		if (!Solid.IsAStopOfItsOwn())
		{
			Places.Stop(Solid);
		}
	}
}

void ACataclysmFieldGround::PutUpThePieces(const FVector& Corner)
{
	TArray<const FCataclysmGroundSolid*> Blocked;
	for (const FCataclysmFieldSolid& Solid : Standing.Blocked)
	{
		Blocked.Add(&Solid);
	}
	PutUpTheStops(Blocked);

	const TConstArrayView<FCataclysmFieldPieceRow> Rows = CataclysmFieldPieces::All();
	TArray<TArray<FTransform>> Places;
	Places.SetNum(Rows.Num());
	TArray<FVector> Lamps;
	for (const FCataclysmFieldStood& One : Standing.Pieces)
	{
		FTransform At = One.Place;
		if (One.bOnABank)
		{
			At.AddToTranslation(FVector(0.0, 0.0, Soil->HeightAt(FVector2f(FVector2D(At.GetLocation() - Corner)))));
		}
		Places[One.Row].Add(At);
		for (const FCataclysmFieldPieceFire& Fire : Rows[One.Row].Fires)
		{
			if (const FCataclysmFieldPieceRow* const Flames = CataclysmFieldPieces::Find(Fire.Flames))
			{
				const FTransform Burns = Fire.Standing(At);
				Places[static_cast<int32>(Flames - Rows.GetData())].Add(Burns);
				// THE CITY'S FIRES light nothing up here.
				if (FCString::Stricmp(Fire.Flames, TEXT("fire")) == 0)
				{
					Lamps.Add(GetActorLocation() + Burns.GetLocation());
				}
			}
		}
	}
	const int32 Missing = PutUpTheRows(Places, [this, &Rows](int32 Row) -> UInstancedStaticMeshComponent*
	{
		UStaticMesh* const Model = CataclysmFieldPieces::ModelOf(Rows[Row]);
		return Model ? MakeARow(FString::Printf(TEXT("Field_%s"), Rows[Row].Name), Model, CataclysmFieldGround::CastsShadow(Rows[Row])) : nullptr;
	});
	PieceTriangles = 0;
	for (int32 Row = 0; Row < Rows.Num(); ++Row)
	{
		PieceTriangles += PieceParts[Row] ? static_cast<int64>(Places[Row].Num()) * Rows[Row].Triangles : 0;
	}
	if (Missing > 0)
	{
		UE_LOG(LogCataclysm, Error, TEXT("War field: %d kinds of piece have NO MODEL: tools/generate_war_pieces.py makes them"), Missing);
	}
	Fires.Begin(*this, MoveTemp(Lamps));
}

int32 ACataclysmFieldGround::PieceCount(ECataclysmFieldPieceKind Kind) const
{
	const TConstArrayView<FCataclysmFieldPieceRow> Rows = CataclysmFieldPieces::All();
	int32 Count = 0;
	for (int32 Row = 0; Row < PieceParts.Num(); ++Row)
	{
		Count += PieceParts[Row] && Rows[Row].Kind == Kind ? PieceParts[Row]->GetInstanceCount() : 0;
	}
	return Count;
}

int32 ACataclysmFieldGround::PiecesUp() const
{
	int32 Count = 0;
	for (const UInstancedStaticMeshComponent* const Part : PieceParts)
	{
		Count += Part ? Part->GetInstanceCount() : 0;
	}
	return Count;
}

void ACataclysmFieldGround::RaiseMore(const FCataclysmFloorPlan& Plan)
{
	using namespace CataclysmFieldGround;
	if (!Soil)
	{
		return;
	}
	const FVector Corner = CornerOf(Plan);
	PutUpThePieces(Corner);
	const double Placed = FPlatformTime::Seconds();
	for (UStaticMeshComponent* const Part : Grounds)
	{
		if (Part)
		{
			Part->DestroyComponent();
		}
	}
	Grounds.Reset();
	// THE NEXT FLOOR WEARS THE LOOKS THAT ARE THERE.
	if (SownLooks.IsEmpty())
	{
		UMaterialInterface* const Mud = LookNamed(TEXT("Ground"));
		Look = Mud ? UMaterialInstanceDynamic::Create(Mud, this) : nullptr;
		UMaterialInterface* const Small = LookNamed(TEXT("Sown"));
		for (int32 Kind = 0; Kind < FCataclysmFieldSown::Kinds; ++Kind)
		{
			UMaterialInstanceDynamic* const Own = Small ? UMaterialInstanceDynamic::Create(Small, this) : nullptr;
			if (Own)
			{
				Own->SetVectorParameterValue(TEXT("Tint"), SownTints[Kind]);
				Own->SetScalarParameterValue(TEXT("Foot"), static_cast<ECataclysmFieldSown>(Kind) == ECataclysmFieldSown::Tuft ? 1.0f : 0.0f);
			}
			SownLooks.Add(Own);
		}
	}
	const double Loaded = FPlatformTime::Seconds();
	TArray<TUniquePtr<FMeshDescription>> Shapes;
	TArray<bool> Shadows;
	Soil->MakeGround(Shapes, Shadows);
	SoilTriangles = 0;
	for (const TUniquePtr<FMeshDescription>& Each : Shapes)
	{
		SoilTriangles += Each->Triangles().Num();
	}
	const double Shaped = FPlatformTime::Seconds();
	TArray<UStaticMesh*> Models;
	BuildModels(this, Shapes, Look, Models);
	for (int32 Which = 0; Which < Models.Num(); ++Which)
	{
		Grounds.Add(Stand(Models[Which], Look, Corner, FVector::OneVector, Shadows[Which]));
	}
	const double Stood = FPlatformTime::Seconds();
	const FCataclysmFieldSown Sown = FCataclysmFieldSown::Of(*Soil, Marks, Plan, Standing);
	// ONLY THE CLODS THROW A SHADOW: earth on earth is not seen without.
	const FString Said = Sow(Sown.Places, Corner, [](int32 Kind, int32 Form, FMeshDescription& Into) { FCataclysmFieldSown::Shape(static_cast<ECataclysmFieldSown>(Kind), Form, Into); },
							 [](int32 Kind) { return FSownSeen{SownDrawnToCm, static_cast<ECataclysmFieldSown>(Kind) == ECataclysmFieldSown::Clod}; });
	const double Scattered = FPlatformTime::Seconds();
	if (Look)
	{
		Soil->Dress(*Look, GetActorLocation() + Corner);
	}
	PutUpTheLight(GFieldLight);
	Soil.Reset();
	const double Ended = FPlatformTime::Seconds();
	RaisedMs = static_cast<float>((Ended - Began) * 1000.0);
	UE_LOG(LogCataclysm, Log, TEXT("War field: the ground raised in %.0f ms: fields %.0f, pieces %.0f, files %.0f, shapes %.0f, models %.0f, sown %.0f, pictures and light %.0f; %lld triangles of ground in %d models; %d pieces with %lld triangles, %d groups; clods, stones, tufts, straw, splinters, arrows:%s"),
		   RaisedMs, (Worked - Began) * 1000.0, (Placed - Worked) * 1000.0, (Loaded - Placed) * 1000.0, (Shaped - Loaded) * 1000.0, (Stood - Shaped) * 1000.0, (Scattered - Stood) * 1000.0,
		   (Ended - Scattered) * 1000.0, SoilTriangles, Grounds.Num(), PiecesUp(), PieceTriangles, Standing.Groups.Num(), *Said);
}

TArray<UInstancedStaticMeshComponent*> ACataclysmFieldGround::SownPartsOf(bool bClods) const
{
	TArray<UInstancedStaticMeshComponent*> Found;
	for (int32 Index = 0; Index < SownParts.Num(); ++Index)
	{
		if (SownParts[Index] && (static_cast<ECataclysmFieldSown>(SownKinds[Index]) == ECataclysmFieldSown::Clod) == bClods)
		{
			Found.Add(SownParts[Index]);
		}
	}
	return Found;
}

void ACataclysmFieldGround::SetTheLight(UWorld* World, const FCataclysmFieldLight& Light)
{
	CataclysmFieldGround::GFieldLight = Light;
	if (!World)
	{
		return;
	}
	for (TActorIterator<ACataclysmFieldGround> Field(World); Field; ++Field)
	{
		Field->PutUpTheLight(CataclysmFieldGround::GFieldLight);
	}
}
