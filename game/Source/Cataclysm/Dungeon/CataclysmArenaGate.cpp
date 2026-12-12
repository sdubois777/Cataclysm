// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmArenaGate.h"

#include "Cataclysm.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmRoundMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

ACataclysmArenaGate::ACataclysmArenaGate()
{
	PrimaryActorTick.bCanEverTick = false;

	// DRAWN AND NOTHING ELSE: no collision and no part in navigation, so the wall behind it does what a wall does.
	Drawn = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Bars"));
	RootComponent = Drawn;
	Drawn->SetMobility(EComponentMobility::Movable);
	Drawn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Drawn->SetCollisionProfileName(TEXT("NoCollision"));
	Drawn->SetCanEverAffectNavigation(false);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Basic(
		TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (Basic.Succeeded())
	{
		CrashedMaterial = Basic.Object;
	}
}

int32 ACataclysmArenaGate::BarsFor(float WidthCm)
{
	return FMath::Max(2, FMath::CeilToInt(WidthCm / BarSpacingCm) + 1);
}

ACataclysmArenaGate* ACataclysmArenaGate::Raise(UWorld* World, const ACataclysmDungeonFloor& Floor,
												ECataclysmArenaGate Which, UMaterialInterface* Material)
{
	const float Width = FCataclysmColosseumShape::GateWidthCm(Which);
	if (!World || Width <= 0.0f)
	{
		return nullptr;
	}

	// ON THE WALL'S INNER FACE AT THE GATE'S MIDDLE, AT THE WALL'S TOP, its plus X towards the centre.
	const FCataclysmColosseumShape Room = Floor.ColosseumShape();
	const FVector OnTheFace = Room.GateCentre(Which);
	const FVector Top = OnTheFace + FVector(0.0, 0.0, ACataclysmDungeonFloor::WallHeightCm);
	const FRotator Facing = (Room.Centre - OnTheFace).GetSafeNormal2D().Rotation();

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmArenaGate* Gate =
		World->SpawnActor<ACataclysmArenaGate>(ACataclysmArenaGate::StaticClass(), Top, Facing, Spawn);
	if (!Gate)
	{
		return nullptr;
	}
	Gate->Gate = Which;
	Gate->Upright = Facing;

	// THE BARS, hanging from its top edge to the floor.
	const double Tall = ACataclysmDungeonFloor::WallHeightCm;
	const double Half = BarSizeCm * 0.5;
	const double Out = FromFaceCm + Half;
	const int32 Bars = BarsFor(Width);
	FCataclysmRoundMesh Mesh;
	for (int32 Bar = 0; Bar < Bars; ++Bar)
	{
		const double Across = -Width * 0.5 + Half + (Width - BarSizeCm) * Bar / (Bars - 1);
		CataclysmRoundMesh::AddBox(Mesh, FVector(Out, Across, -Tall * 0.5), FVector(Half, Half, Tall * 0.5));
	}
	for (const float Depth : {UpperCrossbarDepthCm, LowerCrossbarDepthCm})
	{
		CataclysmRoundMesh::AddBox(Mesh, FVector(Out, 0.0, -Depth), FVector(Half, Width * 0.5, Half));
	}
	const TArray<FColor> NoColours;
	const TArray<FProcMeshTangent> NoTangents;
	Gate->Drawn->CreateMeshSection(0, Mesh.Positions, Mesh.Triangles, Mesh.Normals, Mesh.UVs, NoColours, NoTangents,
								   /*bCreateCollision=*/false);
	Gate->Drawn->SetMaterial(0, Material);
	return Gate;
}

bool ACataclysmArenaGate::TakeACrash()
{
	if (!WillStopACharge())
	{
		return false;
	}
	++Crashes;
	UE_LOG(LogCataclysm, Display, TEXT("%s"), *CrashLine(Gate, Crashes));
	if (Crashes == 1)
	{
		ShowCrashes(TiltAfterOneCrashDegrees, BrightnessAfterOneCrash);
	}
	else
	{
		ShowCrashes(TiltAfterTwoCrashesDegrees, BrightnessAfterTwoCrashes);
	}
	return true;
}

FString ACataclysmArenaGate::CrashLine(ECataclysmArenaGate Which, int32 CrashesTaken)
{
	const int32 Left = FMath::Max(0, CrashesToHold - CrashesTaken);
	if (Left == 0)
	{
		return FString::Printf(TEXT("ARENA GATE %s took crash %d of %d: it hangs broken and stops no more charges"),
							   FCataclysmColosseumShape::GateName(Which), CrashesTaken, CrashesToHold);
	}
	return FString::Printf(TEXT("ARENA GATE %s took crash %d of %d: %d left"), FCataclysmColosseumShape::GateName(Which),
						   CrashesTaken, CrashesToHold, Left);
}

void ACataclysmArenaGate::ShowCrashes(float Degrees, float InBrightness)
{
	// LEANING INTO THE SAND: a positive pitch turns its plus X, which points at the centre, upward, and so swings its
	// bottom, below the top edge it turns about, toward the centre.
	Tilt = Degrees;
	SetActorRotation(FRotator(Degrees, Upright.Yaw, 0.0f));

	Brightness = InBrightness;
	if (!CrashedMaterial)
	{
		return;
	}
	if (UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(CrashedMaterial, this))
	{
		Paint->SetVectorParameterValue(TEXT("Color"), FLinearColor(InBrightness, InBrightness, InBrightness, 1.0f));
		Drawn->SetMaterial(0, Paint);
	}
}
