// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmVillageGround.h"

#include "AI/NavigationSystemBase.h"
#include "Cataclysm.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ConvexVolume.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "UObject/ConstructorHelpers.h"

namespace CataclysmVillage
{
	/** What the night was last set with: `Cataclysm.VillageLight`, or the film. */
	float GLight = 1.0f;
	float GMist = 1.0f;

	/** The level's own light, as it was before the first night was set: what `LeaveTheNight` puts back. */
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
		TWeakObjectPtr<UExponentialHeightFogComponent> Fog;
		bool bSeen = true;
	};
	TArray<FLevelSun> GLevelSuns;
	TArray<FLevelSky> GLevelSkies;
	TArray<FLevelFog> GLevelFogs;

	/** The engine's cube is a metre a side. */
	constexpr float CubeCm = 100.0f;

	/** The flat box that answers the cursor lies so far under the walked ground and is so thick, in cm. */
	constexpr float AimBelowCm = 2.0f;
	constexpr float AimThickCm = 20.0f;

	/** The floor's box reaches so far under and over the walked ground, in cm: the land breaks off to 12.65 m down. */
	constexpr float BoxBelowCm = 1400.0f;
	constexpr float BoxOverCm = 1600.0f;

	/** A number that depends on a place and on nothing else: the same on every machine. */
	uint32 Mixed(int32 X, int32 Y, uint32 Salt)
	{
		uint32 Hash = static_cast<uint32>(X) * 0x9E3779B1u ^ static_cast<uint32>(Y) * 0x85EBCA77u ^ Salt * 0xC2B2AE3Du;
		Hash ^= Hash >> 15;
		Hash *= 0x2C1B3C6Du;
		Hash ^= Hash >> 12;
		Hash *= 0x297A2D39u;
		Hash ^= Hash >> 15;
		return Hash;
	}

	/** From 0 to under 1. */
	float Chance(int32 X, int32 Y, uint32 Salt)
	{
		return static_cast<float>(Mixed(X, Y, Salt) >> 8) / 16777216.0f;
	}

	/** Chance that changes smoothly over `EveryM` metres, from 0 to 1. */
	float Rolling(const FVector2D& AtM, float EveryM, uint32 Salt)
	{
		const double X = AtM.X / EveryM;
		const double Y = AtM.Y / EveryM;
		const int32 X0 = FMath::FloorToInt32(X);
		const int32 Y0 = FMath::FloorToInt32(Y);
		const float S = FMath::SmoothStep(0.0f, 1.0f, static_cast<float>(X - X0));
		const float T = FMath::SmoothStep(0.0f, 1.0f, static_cast<float>(Y - Y0));
		return FMath::Lerp(FMath::Lerp(Chance(X0, Y0, Salt), Chance(X0 + 1, Y0, Salt), S),
						   FMath::Lerp(Chance(X0, Y0 + 1, Salt), Chance(X0 + 1, Y0 + 1, Salt), S), T);
	}

	/** A picture of the floor that is not a colour, `Side` points each way. `Written` fills its bytes. */
	UTexture2D* Picture(int32 Side, EPixelFormat Format, TFunctionRef<void(void*)> Written)
	{
		UTexture2D* const Made = UTexture2D::CreateTransient(Side, Side, Format);
		if (!Made || !Made->GetPlatformData() || Made->GetPlatformData()->Mips.IsEmpty())
		{
			return nullptr;
		}
		Made->SRGB = false;
		Made->CompressionSettings = TC_VectorDisplacementmap;
		Made->Filter = TF_Bilinear;
		Made->AddressX = TA_Clamp;
		Made->AddressY = TA_Clamp;
		FTexture2DMipMap& Mip = Made->GetPlatformData()->Mips[0];
		Written(Mip.BulkData.Lock(LOCK_READ_WRITE));
		Mip.BulkData.Unlock();
		Made->UpdateResource();
		return Made;
	}

	/** A component of the floor that only shows: fixed in place, no body, unknown to the navigation. */
	template <typename T>
	T* Shown(AActor& Owner, const FName& Name = NAME_None)
	{
		T* const Made = NewObject<T>(&Owner, Name);
		Made->SetMobility(ACataclysmOpenGround::PiecesMobility);
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetCanEverAffectNavigation(false);
		Made->SetupAttachment(Owner.GetRootComponent());
		return Made;
	}

	void Stand(AActor& Owner, UActorComponent& Made)
	{
		Owner.AddInstanceComponent(&Made);
		Made.RegisterComponent();
	}

	/** Puts `Look` on every slot of a component whose model wears a material made from `Base`. */
	void WearOver(UInstancedStaticMeshComponent& Component, const UStaticMesh& Model, const UMaterial* Base, UMaterialInterface* Look)
	{
		if (!Base || !Look)
		{
			return;
		}
		for (int32 Slot = 0; Slot < Model.GetStaticMaterials().Num(); ++Slot)
		{
			UMaterialInterface* Worn = Model.GetMaterial(Slot);
			if (Worn && Worn->GetBaseMaterial() == Base)
			{
				Component.SetMaterial(Slot, Look);
			}
		}
	}
}

int32 FCataclysmVillageSown::TuftCount() const
{
	int32 Count = 0;
	for (const TArray<FTransform>& Piece : Tufts)
	{
		Count += Piece.Num();
	}
	return Count;
}

int32 FCataclysmVillageSown::StoneCount() const
{
	int32 Count = 0;
	for (const TArray<FTransform>& Piece : Stones)
	{
		Count += Piece.Num();
	}
	return Count;
}

ACataclysmVillageGround::ACataclysmVillageGround()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(ACataclysmOpenGround::PiecesMobility);
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(ACataclysmDungeonFloor::BlockMeshPath);
	const auto Unseen = [this, Root](const TCHAR* Name, const FName& Profile, bool bNavigation)
	{
		UInstancedStaticMeshComponent* Made = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Made->SetupAttachment(Root);
		Made->SetMobility(ACataclysmOpenGround::PiecesMobility);
		Made->SetVisibility(false);
		Made->SetCastShadow(false);
		Made->SetCollisionProfileName(Profile);
		Made->SetCanEverAffectNavigation(bNavigation);
		if (Cube.Succeeded())
		{
			Made->SetStaticMesh(Cube.Object);
		}
		return Made;
	};
	// THE NAVIGATION IS MADE FROM THE WALKED GROUND AND FROM WHAT STANDS ON IT, and the edge is not told to it: the mesh ends
	// where the ground does.
	Ground = Unseen(TEXT("Ground"), TEXT("BlockAll"), true);
	Edge = Unseen(TEXT("Edge"), ACataclysmOpenGround::EdgeProfile, false);
	Stops = Unseen(TEXT("Stops"), TEXT("BlockAll"), true);

	AimSurface = CreateDefaultSubobject<UBoxComponent>(TEXT("AimSurface"));
	AimSurface->SetupAttachment(Root);
	// IT CAN BE MOVED, because it is set under the middle of the floor when the floor is known: the engine refuses to move a
	// registered component that is fixed in place, and the box then lies round the floor's corner and under a quarter of it.
	AimSurface->SetMobility(EComponentMobility::Movable);
	AimSurface->SetCanEverAffectNavigation(false);
	AimSurface->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	AimSurface->SetCollisionObjectType(ECC_WorldDynamic);
	AimSurface->SetCollisionResponseToAllChannels(ECR_Ignore);
	AimSurface->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	Mist = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Mist"));
	Mist->SetupAttachment(Root);
}

FVector ACataclysmVillageGround::SandboxCorner(const FCataclysmVillageFile& File)
{
	return FVector(50000.0, -File.SideM() * 50.0, 0.0);
}

FString ACataclysmVillageGround::AssetPath(const FString& Name)
{
	return FString::Printf(TEXT("/Game/Models/Village/%s.%s"), *Name, *Name);
}

FVector ACataclysmVillageGround::WorldOf(const FVector2D& AtM, double UpCm) const
{
	return GetActorLocation() + FVector(AtM.X * 100.0, AtM.Y * 100.0, UpCm);
}

FBox ACataclysmVillageGround::BoxOf(const FCataclysmVillageFile& File, const FVector& Corner)
{
	const double SideCm = File.SideM() * 100.0;
	return FBox(Corner - FVector(0.0, 0.0, CataclysmVillage::BoxBelowCm), Corner + FVector(SideCm, SideCm, CataclysmVillage::BoxOverCm));
}

FTransform ACataclysmVillageGround::PlaceOf(const FCataclysmVillagePiece& Piece)
{
	// A TURN ON THE SCREEN IS A YAW THE OTHER WAY: the plan's X is up the screen and the world's Y is to its right.
	return FTransform(FRotator(0.0, -Piece.TurnDegrees, 0.0), Piece.PlaceM * 100.0, FVector(Piece.Size));
}

TArray<FTransform> ACataclysmVillageGround::GroundBlocksOf(const FCataclysmVillageFile& File)
{
	using namespace CataclysmVillage;
	TArray<FTransform> Blocks;
	const double CellCm = File.CellM * 100.0;
	for (int32 X = 0; X < File.Cells; ++X)
	{
		// ONE BLOCK FOR EVERY RUN OF WALKED CELLS ACROSS, so that a body crosses fewer seams.
		for (int32 Y = 0; Y < File.Cells; ++Y)
		{
			if (!File.IsWalkedCell(X, Y))
			{
				continue;
			}
			int32 End = Y;
			while (File.IsWalkedCell(X, End + 1))
			{
				++End;
			}
			const int32 Long = End - Y + 1;
			Blocks.Add(FTransform(FRotator::ZeroRotator, FVector((X + 0.5) * CellCm, (Y + 0.5 * Long) * CellCm, -0.5 * GroundThickCm),
								  FVector(CellCm, Long * CellCm, GroundThickCm) / CubeCm));
			Y = End;
		}
	}
	return Blocks;
}

TArray<FTransform> ACataclysmVillageGround::EdgeBlocksOf(const FCataclysmVillageFile& File)
{
	using namespace CataclysmVillage;
	TArray<FTransform> Blocks;
	const double CellCm = File.CellM * 100.0;
	const FIntPoint Sides[4] = {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)};
	for (int32 X = 0; X < File.Cells; ++X)
	{
		for (int32 Y = 0; Y < File.Cells; ++Y)
		{
			if (!File.IsWalkedCell(X, Y))
			{
				continue;
			}
			for (const FIntPoint& Side : Sides)
			{
				if (File.IsWalkedCell(X + Side.X, Y + Side.Y))
				{
					continue;
				}
				// JUST OUTSIDE THE CELL, as long as its side.
				const FVector Middle((X + 0.5) * CellCm + Side.X * 0.5 * (CellCm + EdgeThickCm), (Y + 0.5) * CellCm + Side.Y * 0.5 * (CellCm + EdgeThickCm),
									 0.5 * EdgeHighCm);
				const FVector Size(Side.X != 0 ? EdgeThickCm : CellCm, Side.Y != 0 ? EdgeThickCm : CellCm, EdgeHighCm);
				Blocks.Add(FTransform(FRotator::ZeroRotator, Middle, Size / CubeCm));
			}
		}
	}
	return Blocks;
}

TArray<FTransform> ACataclysmVillageGround::StopBlocksOf(const FCataclysmVillageFile& File)
{
	TArray<FTransform> Blocks;
	for (const FCataclysmVillageStop& Stop : File.Stops)
	{
		// ITS LENGTH RUNS ALONG ITS OWN X, which set down is the model's Y: `tools/bake_village_floor.py`, `set_down`.
		const double Turn = FMath::DegreesToRadians(Stop.TurnDegrees);
		const double Middle = 0.5 * (Stop.FromM + Stop.ToM);
		const FVector At((Stop.AtM.X + FMath::Sin(Turn) * Middle) * 100.0, (Stop.AtM.Y + FMath::Cos(Turn) * Middle) * 100.0, Stop.HighM * 50.0);
		Blocks.Add(FTransform(FRotator(0.0, -Stop.TurnDegrees, 0.0), At, FVector(2.0 * Stop.HalfM, Stop.ToM - Stop.FromM, Stop.HighM)));
	}
	return Blocks;
}

FCataclysmVillageSown ACataclysmVillageGround::Sow(const FCataclysmVillageFile& File)
{
	using namespace CataclysmVillage;
	FCataclysmVillageSown Out;
	const float SideM = File.SideM();
	Out.PiecesASide = FMath::CeilToInt32(SideM / SownPieceM);
	Out.Tufts.SetNum(Out.PiecesASide * Out.PiecesASide);
	Out.Stones.SetNum(Out.PiecesASide * Out.PiecesASide);
	const uint32 Salt = static_cast<uint32>(File.Seed) * 7919u + static_cast<uint32>(File.Floor);
	const auto PieceOf = [&Out](const FVector2D& AtM)
	{
		return FMath::Min(FMath::FloorToInt32(AtM.X / SownPieceM), Out.PiecesASide - 1) * Out.PiecesASide
			+ FMath::Min(FMath::FloorToInt32(AtM.Y / SownPieceM), Out.PiecesASide - 1);
	};
	// NOTHING STANDS where something is built, in an open grave, or deep down where the land has broken off.
	const auto Free = [&File](const FVector2D& AtM, float& High)
	{
		if (File.IsBuiltAt(AtM))
		{
			return false;
		}
		const int32 Squares = File.Points - 1;
		const int32 X = FMath::Clamp(FMath::FloorToInt32(AtM.X / File.StepM), 0, Squares - 1);
		const int32 Y = FMath::Clamp(FMath::FloorToInt32(AtM.Y / File.StepM), 0, Squares - 1);
		if (File.Holes[X * Squares + Y] != 0)
		{
			return false;
		}
		High = File.HighAt(AtM);
		return High > NothingBelowM;
	};
	static const FName Mud(TEXT("mud"));
	static const FName Churn(TEXT("churn"));
	static const FName Road(TEXT("on"));
	static const FName Worn(TEXT("worn"));

	const int32 Places = FMath::FloorToInt32(SideM / TuftEveryM);
	for (int32 X = 0; X < Places; ++X)
	{
		for (int32 Y = 0; Y < Places; ++Y)
		{
			const FVector2D At((X + Chance(X, Y, Salt + 1)) * TuftEveryM, (Y + Chance(X, Y, Salt + 2)) * TuftEveryM);
			float High = 0.0f;
			if (!Free(At, High) || File.LayerAt(Mud, At) >= NoTuftInMud || File.LayerAt(Churn, At) >= NoTuftOnChurned
				|| File.LayerAt(Road, At) >= NoTuftOnTheRoad)
			{
				continue;
			}
			const bool bWalked = File.IsWalkedAt(At);
			const float Share = TuftChance * (1.0f + TuftChanceSwings * (2.0f * Rolling(At, 6.0f, Salt + 3) - 1.0f)) * (bWalked ? TuftsOnWalked : 1.0f)
				* (1.0f - TuftsLostToWear * File.LayerAt(Worn, At));
			if (Chance(X, Y, Salt + 4) >= Share)
			{
				continue;
			}
			const float Tall = FMath::Lerp(16.0f, 46.0f, Chance(X, Y, Salt + 5)) / TuftModelCm * (bWalked ? TuftLowerOnWalked : 1.0f);
			const float Broad = Tall * FMath::Lerp(0.8f, 1.25f, Chance(X, Y, Salt + 6));
			Out.Tufts[PieceOf(At)].Add(FTransform(FRotator(0.0, 360.0 * Chance(X, Y, Salt + 7), 0.0), FVector(At.X * 100.0, At.Y * 100.0, High * 100.0),
												  FVector(Broad, Broad, Tall)));
		}
	}
	// STONES: a place every metre.
	const int32 Metres = FMath::FloorToInt32(SideM);
	for (int32 X = 0; X < Metres; ++X)
	{
		for (int32 Y = 0; Y < Metres; ++Y)
		{
			if (Chance(X, Y, Salt + 11) >= StonesASquareMetre)
			{
				continue;
			}
			const FVector2D At(X + Chance(X, Y, Salt + 12), Y + Chance(X, Y, Salt + 13));
			float High = 0.0f;
			if (!Free(At, High))
			{
				continue;
			}
			const float Size = FMath::Lerp(7.0f, 17.0f, FMath::Square(Chance(X, Y, Salt + 14))) / StoneModelCm;
			// A fifth of it lies in the earth.
			Out.Stones[PieceOf(At)].Add(FTransform(FRotator(0.0, 360.0 * Chance(X, Y, Salt + 15), 0.0),
												   FVector(At.X * 100.0, At.Y * 100.0, High * 100.0 - 0.2 * Size * StoneModelCm), FVector(Size)));
		}
	}
	return Out;
}

ACataclysmVillageGround* ACataclysmVillageGround::InWorld(const UWorld* World)
{
	if (World)
	{
		for (TActorIterator<ACataclysmVillageGround> Village(World); Village; ++Village)
		{
			return *Village;
		}
	}
	return nullptr;
}

float ACataclysmVillageGround::LightScale()
{
	return CataclysmVillage::GLight;
}

int32 ACataclysmVillageGround::SetTheNight(UWorld* World, float Scale, float MistScale)
{
	CataclysmVillage::GLight = Scale;
	CataclysmVillage::GMist = MistScale;
	if (!World)
	{
		return 0;
	}
	using namespace CataclysmVillage;
	// WHAT IS LEFT OF A LEVEL THAT IS GONE is forgotten, and what a level's light was is remembered once, before it is changed.
	GLevelSuns.RemoveAll([](const FLevelSun& Kept) { return !Kept.Sun.IsValid(); });
	GLevelSkies.RemoveAll([](const FLevelSky& Kept) { return !Kept.Sky.IsValid(); });
	GLevelFogs.RemoveAll([](const FLevelFog& Kept) { return !Kept.Fog.IsValid(); });
	int32 Changed = 0;
	// THE MOON GOES ROUND WITH A FLOOR THAT WAS TURNED.
	const ACataclysmVillageGround* Standing = InWorld(World);
	const FRotator MoonTurn = MoonGoesOver(Standing ? Standing->File.Quarters : 0).Rotation();
	for (TActorIterator<ADirectionalLight> Sun(World); Sun; ++Sun)
	{
		ADirectionalLight* Level = *Sun;
		if (!GLevelSuns.ContainsByPredicate([Level](const FLevelSun& Kept) { return Kept.Sun.Get() == Level; }))
		{
			FLevelSun& Kept = GLevelSuns.AddDefaulted_GetRef();
			Kept.Sun = Level;
			Kept.Turn = Level->GetActorRotation();
			Kept.Intensity = Level->GetLightComponent()->Intensity;
			Kept.Colour = Level->GetLightComponent()->GetLightColor();
		}
		Sun->SetActorRotation(MoonTurn);
		Sun->GetLightComponent()->SetIntensity(MoonIntensity * Scale);
		Sun->GetLightComponent()->SetLightColor(MoonColour());
		++Changed;
	}
	for (TActorIterator<ASkyLight> Sky(World); Sky; ++Sky)
	{
		ASkyLight* Level = *Sky;
		if (!GLevelSkies.ContainsByPredicate([Level](const FLevelSky& Kept) { return Kept.Sky.Get() == Level; }))
		{
			FLevelSky& Kept = GLevelSkies.AddDefaulted_GetRef();
			Kept.Sky = Level;
			Kept.Intensity = Level->GetLightComponent()->Intensity;
			Kept.Colour = Level->GetLightComponent()->GetLightColor();
		}
		Sky->GetLightComponent()->SetIntensity(SkyIntensity * Scale);
		Sky->GetLightComponent()->SetLightColor(SkyColour());
		++Changed;
	}
	// THE ENGINE DRAWS ONE HEIGHT FOG, so the level's own stands back for the village's mist.
	for (TActorIterator<AExponentialHeightFog> Fog(World); Fog; ++Fog)
	{
		if (UExponentialHeightFogComponent* Own = Fog->GetComponent())
		{
			if (!GLevelFogs.ContainsByPredicate([Own](const FLevelFog& Kept) { return Kept.Fog.Get() == Own; }))
			{
				FLevelFog& Kept = GLevelFogs.AddDefaulted_GetRef();
				Kept.Fog = Own;
				Kept.bSeen = Own->IsVisible();
			}
			Own->SetVisibility(false);
		}
	}
	if (Standing)
	{
		Standing->Mist->SetFogInscatteringColor(MistColour() * Scale * MistScale);
	}
	return Changed;
}

int32 ACataclysmVillageGround::LeaveTheNight(UWorld* World)
{
	using namespace CataclysmVillage;
	int32 PutBack = 0;
	for (int32 Index = GLevelSuns.Num() - 1; Index >= 0; --Index)
	{
		ADirectionalLight* Sun = GLevelSuns[Index].Sun.Get();
		if (Sun && Sun->GetWorld() == World)
		{
			Sun->SetActorRotation(GLevelSuns[Index].Turn);
			Sun->GetLightComponent()->SetIntensity(GLevelSuns[Index].Intensity);
			Sun->GetLightComponent()->SetLightColor(GLevelSuns[Index].Colour);
			++PutBack;
		}
		if (!Sun || Sun->GetWorld() == World)
		{
			GLevelSuns.RemoveAt(Index);
		}
	}
	for (int32 Index = GLevelSkies.Num() - 1; Index >= 0; --Index)
	{
		ASkyLight* Sky = GLevelSkies[Index].Sky.Get();
		if (Sky && Sky->GetWorld() == World)
		{
			Sky->GetLightComponent()->SetIntensity(GLevelSkies[Index].Intensity);
			Sky->GetLightComponent()->SetLightColor(GLevelSkies[Index].Colour);
			++PutBack;
		}
		if (!Sky || Sky->GetWorld() == World)
		{
			GLevelSkies.RemoveAt(Index);
		}
	}
	for (int32 Index = GLevelFogs.Num() - 1; Index >= 0; --Index)
	{
		UExponentialHeightFogComponent* Fog = GLevelFogs[Index].Fog.Get();
		if (Fog && Fog->GetWorld() == World)
		{
			Fog->SetVisibility(GLevelFogs[Index].bSeen);
		}
		if (!Fog || Fog->GetWorld() == World)
		{
			GLevelFogs.RemoveAt(Index);
		}
	}
	return PutBack;
}

ACataclysmVillageGround* ACataclysmVillageGround::Raise(UWorld* World, const FCataclysmVillageFile& File, const FVector& Corner, FString& Said, bool bOfADungeon)
{
	if (!World)
	{
		Said = TEXT("There is no world to raise the village in.");
		return nullptr;
	}
	FActorSpawnParameters How;
	How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmVillageGround* Village = World->SpawnActor<ACataclysmVillageGround>(Corner, FRotator::ZeroRotator, How);
	if (!Village)
	{
		Said = TEXT("The world would not take the village.");
		return nullptr;
	}
	Village->File = File;
	Village->bOfADungeon = bOfADungeon;
	Village->Fill(Said);
	return Village;
}

void ACataclysmVillageGround::TellTheFloor(UMaterialInstanceDynamic& Look) const
{
	const FVector Corner = GetActorLocation();
	const FCataclysmVillageLayer* Cold = File.Layers.Find(TEXT("cold"));
	const int32 WideSide = Cold ? Cold->Side : File.Points;
	Look.SetScalarParameterValue(TEXT("FromX"), static_cast<float>(Corner.X));
	Look.SetScalarParameterValue(TEXT("FromY"), static_cast<float>(Corner.Y));
	Look.SetScalarParameterValue(TEXT("Step"), File.StepM * 100.0f);
	Look.SetScalarParameterValue(TEXT("Points"), static_cast<float>(File.Points));
	Look.SetScalarParameterValue(TEXT("WideStep"), File.SideM() * 100.0f / (WideSide - 1));
	Look.SetScalarParameterValue(TEXT("WidePoints"), static_cast<float>(WideSide));
	if (Pictures.IsValidIndex(0) && Pictures[0])
	{
		Look.SetTextureParameterValue(TEXT("Wide"), Pictures[0]);
	}
}

void ACataclysmVillageGround::MakeThePictures()
{
	// A PICTURE'S POINT (u, v) IS THE LAND'S POINT (x, y): the material finds it from the world's X and Y.
	const auto Bytes = [this](std::initializer_list<const TCHAR*> Names) -> UTexture2D*
	{
		TArray<const FCataclysmVillageLayer*, TInlineAllocator<4>> Found;
		int32 Side = 0;
		for (const TCHAR* Name : Names)
		{
			const FCataclysmVillageLayer* Layer = File.Layers.Find(Name);
			Found.Add(Layer);
			Side = Layer ? FMath::Max(Side, Layer->Side) : Side;
		}
		if (Side < 2)
		{
			return nullptr;
		}
		return CataclysmVillage::Picture(Side, PF_B8G8R8A8, [&Found, Side](void* Into)
		{
			FColor* const Points = static_cast<FColor*>(Into);
			const auto At = [&Found, Side](int32 Which, int32 X, int32 Y) -> uint8
			{
				return Found.IsValidIndex(Which) && Found[Which] && Found[Which]->Side == Side ? Found[Which]->Values[X * Side + Y] : 0;
			};
			for (int32 Y = 0; Y < Side; ++Y)
			{
				for (int32 X = 0; X < Side; ++X)
				{
					Points[Y * Side + X] = FColor(At(0, X, Y), At(1, X, Y), At(2, X, Y), At(3, X, Y));
				}
			}
		});
	};
	Pictures.Reset();
	Pictures.Add(Bytes({TEXT("cold"), TEXT("lee"), TEXT("dry")}));
	Pictures.Add(Bytes({TEXT("worn"), TEXT("mud"), TEXT("fresh"), TEXT("soot")}));
	Pictures.Add(Bytes({TEXT("ice"), TEXT("on"), TEXT("churn")}));
	// THE ROAD: how far along it a point lies, and how far to its side, 16 bits each. Half the second number's range is nought.
	const int32 Side = File.Points;
	Pictures.Add(CataclysmVillage::Picture(Side, PF_G16R16, [this, Side](void* Into)
	{
		uint16* const Points = static_cast<uint16*>(Into);
		for (int32 Y = 0; Y < Side; ++Y)
		{
			for (int32 X = 0; X < Side; ++X)
			{
				Points[2 * (Y * Side + X)] = File.LaneAlongCm[X * Side + Y];
				Points[2 * (Y * Side + X) + 1] = static_cast<uint16>(File.LaneAsideHalfCm[X * Side + Y] + 32768);
			}
		}
	}));
}

void ACataclysmVillageGround::RaiseTheLand(TArray<FString>& Missing)
{
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *AssetPath(TEXT("M_Village_Ground"))))
	{
		GroundLook = UMaterialInstanceDynamic::Create(Base, this);
		TellTheFloor(*GroundLook);
		const TCHAR* Names[] = {TEXT("Wide"), TEXT("Fine"), TEXT("Fine2"), TEXT("Lane")};
		for (int32 Which = 1; Which < Pictures.Num() && Which < 4; ++Which)
		{
			if (Pictures[Which])
			{
				GroundLook->SetTextureParameterValue(Names[Which], Pictures[Which]);
			}
		}
	}
	else
	{
		Missing.Add(TEXT("M_Village_Ground"));
	}

	const int32 Points = File.Points;
	const int32 Squares = Points - 1;
	const double StepCm = File.StepM * 100.0;
	const auto High = [this, Points](int32 X, int32 Y)
	{
		return 0.5 * File.HighHalfCm[FMath::Clamp(X, 0, Points - 1) * Points + FMath::Clamp(Y, 0, Points - 1)];
	};
	for (int32 FromX = 0; FromX < Squares; FromX += SquaresAPart)
	{
		for (int32 FromY = 0; FromY < Squares; FromY += SquaresAPart)
		{
			const int32 Wide = FMath::Min(SquaresAPart, Squares - FromX);
			const int32 Deep = FMath::Min(SquaresAPart, Squares - FromY);
			FMeshDescription Shape;
			FStaticMeshAttributes Attributes(Shape);
			Attributes.Register();
			Shape.ReserveNewVertices((Wide + 1) * (Deep + 1));
			Shape.ReserveNewVertexInstances((Wide + 1) * (Deep + 1));
			Shape.ReserveNewTriangles(2 * Wide * Deep);
			const FPolygonGroupID Group = Shape.CreatePolygonGroup();
			Attributes.GetPolygonGroupMaterialSlotNames()[Group] = ACataclysmOpenGround::MaterialSlot;
			TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
			TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
			TVertexInstanceAttributesRef<FVector3f> Tangents = Attributes.GetVertexInstanceTangents();
			TVertexInstanceAttributesRef<float> Signs = Attributes.GetVertexInstanceBinormalSigns();
			TVertexInstanceAttributesRef<FVector2f> UVs = Attributes.GetVertexInstanceUVs();
			TVertexInstanceAttributesRef<FVector4f> Colours = Attributes.GetVertexInstanceColors();
			TArray<FVertexInstanceID> Made;
			Made.Reserve((Wide + 1) * (Deep + 1));
			for (int32 J = 0; J <= Deep; ++J)
			{
				for (int32 I = 0; I <= Wide; ++I)
				{
					const int32 X = FromX + I;
					const int32 Y = FromY + J;
					const double RiseX = (High(X + 1, Y) - High(X - 1, Y)) / (2.0 * StepCm);
					const double RiseY = (High(X, Y + 1) - High(X, Y - 1)) / (2.0 * StepCm);
					const FVertexID Vertex = Shape.CreateVertex();
					Positions[Vertex] = FVector3f(FVector(X * StepCm, Y * StepCm, High(X, Y)));
					const FVertexInstanceID Corner = Shape.CreateVertexInstance(Vertex);
					Normals[Corner] = FVector3f(FVector(-RiseX, -RiseY, 1.0).GetSafeNormal());
					Tangents[Corner] = FVector3f(FVector(1.0, 0.0, RiseX).GetSafeNormal());
					Signs[Corner] = 1.0f;
					// In metres: the material does not read it, the engine sizes pictures by it.
					UVs.Set(Corner, 0, FVector2f(X * File.StepM, Y * File.StepM));
					// BLACK IS THE LAND. An open grave's own strip of ground says in blue that it is one.
					Colours[Corner] = FVector4f(0.0f, 0.0f, 0.0f, 1.0f);
					Made.Add(Corner);
				}
			}
			int32 Drawn = 0;
			for (int32 J = 0; J < Deep; ++J)
			{
				for (int32 I = 0; I < Wide; ++I)
				{
					// AN OPEN GRAVE BRINGS ITS OWN GROUND, so the land has a hole there.
					if (File.Holes[(FromX + I) * Squares + FromY + J] != 0)
					{
						continue;
					}
					const int32 A = J * (Wide + 1) + I;
					const int32 B = A + 1;
					const int32 C = A + Wide + 1;
					const int32 D = C + 1;
					// THE ENGINE DRAWS THE SIDE FROM WHICH THE CORNERS RUN CLOCKWISE: `ACataclysmOpenGround::MakeModel`.
					Shape.CreateTriangle(Group, MakeArrayView<const FVertexInstanceID>({Made[A], Made[C], Made[B]}));
					Shape.CreateTriangle(Group, MakeArrayView<const FVertexInstanceID>({Made[B], Made[C], Made[D]}));
					++Drawn;
				}
			}
			UStaticMesh* Model = Drawn > 0 ? ACataclysmOpenGround::BuildModel(this, Shape, GroundLook) : nullptr;
			if (!Model)
			{
				continue;
			}
			Models.Add(Model);
			UStaticMeshComponent* Part = CataclysmVillage::Shown<UStaticMeshComponent>(*this);
			// THE LAND THROWS NO SHADOW: it is nearly flat where one walks, and 590,000 triangles more in every shadow are not worth a mound's.
			Part->SetCastShadow(false);
			Part->SetStaticMesh(Model);
			CataclysmVillage::Stand(*this, *Part);
			Land.Add(Part);
		}
	}
}

void ACataclysmVillageGround::RaiseThePieces(TArray<FString>& Missing)
{
	TArray<TArray<int32>> ByName;
	ByName.SetNum(File.Names.Num());
	for (int32 Index = 0; Index < File.Pieces.Num(); ++Index)
	{
		ByName[File.Pieces[Index].Name].Add(Index);
	}
	const UMaterial* GroundBase = GroundLook ? GroundLook->GetBaseMaterial() : nullptr;
	for (int32 Name = 0; Name < ByName.Num(); ++Name)
	{
		if (ByName[Name].IsEmpty())
		{
			continue;
		}
		// WHERE THE PLAN HAS CANDLES THE SMALL SCENE'S LANTERN STANDS, which was accepted with its light. 2026-12-31.
		if (File.Names[Name] == TEXT("candles"))
		{
			if (RaiseTheLanterns(ByName[Name]))
			{
				continue;
			}
			Missing.Add(TEXT("the lantern (SM_Small_lantern_*, MI_Small_*, M_Small_Bars of tools/generate_village_small.py), so candles stand in its place"));
		}
		// AND WHERE IT HAS A TREE ON THE GROUND ONE WALKS, the small scene's tree. The trees beyond the fence stay as they were drawn.
		if (File.Names[Name].StartsWith(TEXT("tree_")) && !File.Names[Name].StartsWith(TEXT("tree_far_")))
		{
			if (RaiseTheSmallTrees(FCString::Atoi(*File.Names[Name].Mid(5)), ByName[Name]))
			{
				continue;
			}
			Missing.AddUnique(TEXT("the small scene's tree (SM_Small_tree_*, MI_Village_small_bark, MI_Village_twig), so the trees stand as they were first drawn"));
		}
		const FString Asset = TEXT("SM_Village_") + File.Names[Name];
		UStaticMesh* Model = LoadObject<UStaticMesh>(nullptr, *AssetPath(Asset));
		if (!Model)
		{
			Missing.Add(FString::Printf(TEXT("%s (%d places)"), *Asset, ByName[Name].Num()));
			continue;
		}
		UInstancedStaticMeshComponent* Made = CataclysmVillage::Shown<UInstancedStaticMeshComponent>(*this, FName(*(TEXT("Piece_") + File.Names[Name])));
		Made->SetStaticMesh(Model);
		// ONE NUMBER FOR EVERY PLACE: how light its fresh wood is there. The material reads it as `Lighter`.
		Made->SetNumCustomDataFloats(1);
		// AN OPEN GRAVE'S STRIP OF GROUND wears the land's material, which knows this floor.
		CataclysmVillage::WearOver(*Made, *Model, GroundBase, GroundLook);
		TArray<FTransform> Places;
		Places.Reserve(ByName[Name].Num());
		for (const int32 Index : ByName[Name])
		{
			Places.Add(PlaceOf(File.Pieces[Index]));
		}
		Made->AddInstances(Places, /*bShouldReturnIndices=*/false, /*bWorldSpace=*/false);
		for (int32 Place = 0; Place < ByName[Name].Num(); ++Place)
		{
			Made->SetCustomDataValue(Place, 0, File.Pieces[ByName[Name][Place]].Light);
		}
		CataclysmVillage::Stand(*this, *Made);
		Pieces.Add(Made);
	}
}

bool ACataclysmVillageGround::RaiseTheLanterns(const TArray<int32>& AtPieces)
{
	struct FPart
	{
		const TCHAR* Model;
		const TCHAR* Look;
	};
	const FPart Parts[] = {{TEXT("lantern_iron"), TEXT("iron")}, {TEXT("lantern_ring"), TEXT("iron")}, {TEXT("lantern_horn"), TEXT("horn")},
						   {TEXT("lantern_wax"), TEXT("wax")}, {TEXT("lantern_flame"), TEXT("flame")}};
	TArray<UStaticMesh*> Forms;
	TArray<UMaterialInterface*> Looks;
	for (const FPart& Part : Parts)
	{
		Forms.Add(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Models/Village/Small/SM_Small_%s.SM_Small_%s"), Part.Model, Part.Model)));
		Looks.Add(LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Models/Village/Small/MI_Small_%s.MI_Small_%s"), Part.Look, Part.Look)));
	}
	if (Forms.Contains(nullptr) || Looks.Contains(nullptr))
	{
		return false;
	}
	for (const int32 Index : AtPieces)
	{
		LanternFeet.Add(File.Pieces[Index].PlaceM * 100.0);
		for (int32 Part = 0; Part < UE_ARRAY_COUNT(Parts); ++Part)
		{
			UStaticMeshComponent* Made = CataclysmVillage::Shown<UStaticMeshComponent>(*this);
			Made->SetStaticMesh(Forms[Part]);
			Made->SetMaterial(0, Looks[Part]);
			// NO SHADOW: its own flame is the light, and the moon's shadow of a thing 30 cm high is not missed.
			Made->SetCastShadow(false);
			Made->SetRelativeLocationAndRotation(LanternFeet.Last(), FRotator(0.0, LanternYawDegrees, 0.0));
			CataclysmVillage::Stand(*this, *Made);
			Lanterns.Add(Made);
		}
	}
	return true;
}

bool ACataclysmVillageGround::RaiseTheSmallTrees(const int32 Tree, const TArray<int32>& AtPieces)
{
	// THREE WERE DRAWN, a to c; the plan has eight.
	const TCHAR Which = TEXT("abc")[FMath::Max(Tree - 1, 0) % 3];
	const auto Small = [Which](const TCHAR* Part)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Models/Village/Small/SM_Small_tree_%c_%s.SM_Small_tree_%c_%s"), Which, Part, Which, Part));
	};
	UStaticMesh* const Forms[] = {Small(TEXT("bark")), Small(TEXT("twigs"))};
	// THE VILLAGE'S OWN MATERIAL WITH THE SMALL SCENE'S PICTURES (`tools/generate_village.py`): it is made for instances.
	UMaterialInterface* const Looks[] = {LoadObject<UMaterialInterface>(nullptr, *AssetPath(TEXT("MI_Village_small_bark"))),
										 LoadObject<UMaterialInterface>(nullptr, *AssetPath(TEXT("MI_Village_twig")))};
	if (!Forms[0] || !Forms[1] || !Looks[0] || !Looks[1])
	{
		return false;
	}
	const float Larger = Tree >= FirstGrownTree ? GrownTreeTimes : 1.0f;
	TArray<FTransform> Places;
	for (const int32 Index : AtPieces)
	{
		FTransform Place = PlaceOf(File.Pieces[Index]);
		Place.SetScale3D(Place.GetScale3D() * Larger);
		Places.Add(Place);
	}
	for (int32 Part = 0; Part < 2; ++Part)
	{
		UInstancedStaticMeshComponent* Made = CataclysmVillage::Shown<UInstancedStaticMeshComponent>(*this, FName(*FString::Printf(TEXT("Tree_%d_%d"), Tree, Part)));
		Made->SetStaticMesh(Forms[Part]);
		Made->SetMaterial(0, Looks[Part]);
		Made->SetNumCustomDataFloats(1);
		Made->AddInstances(Places, /*bShouldReturnIndices=*/false, /*bWorldSpace=*/false);
		for (int32 Place = 0; Place < Places.Num(); ++Place)
		{
			Made->SetCustomDataValue(Place, 0, 1.0f);
		}
		CataclysmVillage::Stand(*this, *Made);
		// THE BARK IS THE PIECE, as the file counts it; the twigs are more of the same piece.
		(Part == 0 ? Pieces : Twigs).Add(Made);
	}
	return true;
}

void ACataclysmVillageGround::RaiseTheSown(TArray<FString>& Missing)
{
	const FCataclysmVillageSown All = Sow(File);
	TArray<UStaticMesh*> TuftModels;
	TArray<UStaticMesh*> StoneModels;
	const auto Load = [this, &Missing](const TCHAR* Kind, int32 Many, TArray<UStaticMesh*>& Into)
	{
		for (int32 Number = 1; Number <= Many; ++Number)
		{
			const FString Asset = FString::Printf(TEXT("SM_Village_%s_%d"), Kind, Number);
			if (UStaticMesh* Model = LoadObject<UStaticMesh>(nullptr, *AssetPath(Asset)))
			{
				Into.Add(Model);
			}
			else
			{
				Missing.Add(Asset);
			}
		}
	};
	// THE SMALL SCENE'S TUFTS, accepted 2026-12-30: cards that carry the picture of thin blades, in three sizes, with the village's own
	// material for them (`tools/generate_village.py` makes it when the small scene's pictures are there). Else the first tufts.
	TArray<UStaticMesh*> Cards;
	for (const TCHAR* Size : {TEXT("small"), TEXT("medium"), TEXT("large")})
	{
		if (UStaticMesh* Card = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Models/Village/Small/SM_Small_tuft_%s.SM_Small_tuft_%s"), Size, Size)))
		{
			Cards.Add(Card);
		}
	}
	UMaterialInterface* const CardLook = LoadObject<UMaterialInterface>(nullptr, *AssetPath(TEXT("M_Village_Card")));
	const bool bCards = Cards.Num() == 3 && CardLook;
	if (bCards)
	{
		TuftModels = Cards;
	}
	else
	{
		Load(TEXT("tuft"), 4, TuftModels);
	}
	Load(TEXT("pebble"), 3, StoneModels);
	const UMaterial* TuftBase = nullptr;
	if (bCards)
	{
		// A CARD WEARS IT WHOLE: its model came with the small scene's own material, which is not made for instances.
		TuftLook = UMaterialInstanceDynamic::Create(CardLook, this);
		TellTheFloor(*TuftLook);
	}
	else if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *AssetPath(TEXT("M_Village_Tuft"))))
	{
		TuftLook = UMaterialInstanceDynamic::Create(Base, this);
		TellTheFloor(*TuftLook);
		TuftBase = Base->GetBaseMaterial();
	}
	else
	{
		Missing.Add(TEXT("M_Village_Tuft"));
	}
	// EVERY PIECE OF THE FLOOR HAS ITS OWN, one for each model, so that the engine leaves out what is far: none is drawn in a
	// picture of the whole village, as the drawing has none there.
	const auto Put = [this](const TArray<FTransform>& Places, const TArray<UStaticMesh*>& Kinds, const UMaterial* Base, UMaterialInterface* Look)
	{
		for (int32 Which = 0; Which < Kinds.Num(); ++Which)
		{
			TArray<FTransform> Its;
			for (int32 Index = Which; Index < Places.Num(); Index += Kinds.Num())
			{
				Its.Add(Places[Index]);
			}
			if (Its.IsEmpty())
			{
				continue;
			}
			UInstancedStaticMeshComponent* Made = CataclysmVillage::Shown<UInstancedStaticMeshComponent>(*this);
			Made->SetStaticMesh(Kinds[Which]);
			Made->SetCastShadow(false);
			Made->SetCullDistance(SownDrawnToCm());
			if (Look && !Base)
			{
				Made->SetMaterial(0, Look);
			}
			else
			{
				CataclysmVillage::WearOver(*Made, *Kinds[Which], Base, Look);
			}
			Made->AddInstances(Its, /*bShouldReturnIndices=*/false, /*bWorldSpace=*/false);
			CataclysmVillage::Stand(*this, *Made);
			Sown.Add(Made);
		}
	};
	for (int32 Piece = 0; Piece < All.Tufts.Num(); ++Piece)
	{
		Put(All.Tufts[Piece], TuftModels, TuftBase, TuftLook);
		Put(All.Stones[Piece], StoneModels, nullptr, nullptr);
	}
}

void ACataclysmVillageGround::RaiseTheLamps()
{
	const auto Light = [this](ULocalLightComponent* Made, const FVector& AtM, float Candelas, const FLinearColor& Colour, float ReachCm, bool bShadow)
	{
		Made->SetMobility(EComponentMobility::Movable);
		Made->SetupAttachment(GetRootComponent());
		Made->SetRelativeLocation(AtM * 100.0);
		Made->SetIntensityUnits(ELightUnits::Candelas);
		Made->SetIntensity(Candelas);
		Made->SetLightColor(Colour);
		Made->SetAttenuationRadius(ReachCm);
		Made->SetCastShadows(bShadow);
		CataclysmVillage::Stand(*this, *Made);
		Lamps.Add(Made);
	};
	// THE ONE LIT WINDOW IS COLD: somebody, or something, is awake in there. Candles are the only warm light of the floor.
	const FLinearColor Cold(0.66f, 0.82f, 1.0f);
	const FLinearColor Warm(1.0f, 0.60f, 0.28f);
	// EACH LANTERN'S FLAME: by its own curve and not as a bare flame falls off, so that it ends where the order says; its bars' shades
	// in the light itself; no shadow.
	UMaterialInterface* const Bars = LanternFeet.IsEmpty() ? nullptr
		: LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Models/Village/Small/M_Small_Bars.M_Small_Bars"));
	UE_CLOG(!LanternFeet.IsEmpty() && !Bars, LogCataclysm, Error,
			TEXT("Death's village: the lanterns' bars (M_Small_Bars) are MISSING, AND LEFT OUT: tools/generate_village_small.py makes them"));
	for (const FVector& Foot : LanternFeet)
	{
		UPointLightComponent* Flame = NewObject<UPointLightComponent>(this);
		Flame->SetMobility(EComponentMobility::Movable);
		Flame->SetupAttachment(GetRootComponent());
		Flame->SetRelativeLocation(Foot + FVector(0.0, 0.0, LanternFlameHighCm));
		Flame->bUseInverseSquaredFalloff = false;
		Flame->SetLightFalloffExponent(LanternExponent);
		Flame->SetAttenuationRadius(LanternReachCm);
		Flame->SetIntensity(LanternStrength);
		Flame->SetLightColor(LanternColour());
		Flame->SetSourceRadius(LanternFlameRadiusCm);
		Flame->SetLightFunctionMaterial(Bars);
		Flame->SetCastShadows(false);
		CataclysmVillage::Stand(*this, *Flame);
		Lamps.Add(Flame);
	}
	for (const FCataclysmVillageLamp& Lamp : File.Lamps)
	{
		// THE CANDLES' OWN LIGHT only where no lantern stands for them.
		if (Lamp.What == FCataclysmVillageLamp::Candles && !LanternFeet.IsEmpty())
		{
			continue;
		}
		if (Lamp.What == FCataclysmVillageLamp::Window)
		{
			USpotLightComponent* Spot = NewObject<USpotLightComponent>(this);
			Spot->SetRelativeRotation((Lamp.ToM - Lamp.FromM).Rotation());
			Spot->SetInnerConeAngle(22.0f);
			Spot->SetOuterConeAngle(40.0f);
			Light(Spot, Lamp.FromM, WindowCandelas, Cold, static_cast<float>(FVector::Dist(Lamp.FromM, Lamp.ToM)) * 100.0f * 2.2f, true);
		}
		else
		{
			const bool bRoom = Lamp.What == FCataclysmVillageLamp::Room;
			Light(NewObject<UPointLightComponent>(this), Lamp.FromM, bRoom ? RoomCandelas : CandleCandelas, bRoom ? Cold : Warm, bRoom ? 600.0f : 500.0f, bRoom);
		}
	}
}

void ACataclysmVillageGround::Fill(FString& Said)
{
	using namespace CataclysmVillage;
	const double Began = FPlatformTime::Seconds();
	TArray<FString> Missing;
	MakeThePictures();
	RaiseTheLand(Missing);
	RaiseThePieces(Missing);
	RaiseTheSown(Missing);
	RaiseTheLamps();

	// A DUNGEON'S FLOOR HAS ITS OWN GROUND, EDGE AND CURSOR'S SURFACE: see `Raise`.
	const TArray<FTransform> Under = bOfADungeon ? TArray<FTransform>() : GroundBlocksOf(File);
	const TArray<FTransform> Along = bOfADungeon ? TArray<FTransform>() : EdgeBlocksOf(File);
	const TArray<FTransform> Round = StopBlocksOf(File);
	Ground->AddInstances(Under, /*bShouldReturnIndices=*/false, /*bWorldSpace=*/false);
	Edge->AddInstances(Along, /*bShouldReturnIndices=*/false, /*bWorldSpace=*/false);
	Stops->AddInstances(Round, /*bShouldReturnIndices=*/false, /*bWorldSpace=*/false);
	// AND THE NAVIGATION IS TOLD, because instances added to a registered component are not noticed (`ACataclysmDungeonFloor::Build`).
	FNavigationSystem::UpdateComponentData(*Ground);
	FNavigationSystem::UpdateComponentData(*Stops);
	const double SideCm = File.SideM() * 100.0;
	if (bOfADungeon)
	{
		AimSurface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	else
	{
		AimSurface->SetBoxExtent(FVector(SideCm * 0.5, SideCm * 0.5, AimThickCm * 0.5));
		AimSurface->SetRelativeLocation(FVector(SideCm * 0.5, SideCm * 0.5, -AimBelowCm - AimThickCm * 0.5));
		// ITS BODY MADE AGAIN at its new size and place, as the open ground's is.
		AimSurface->RecreatePhysicsState();
	}

	// THE MIST. The engine takes the falloff in thousandths of a centimetre and halves the fog once for each.
	Mist->SetRelativeLocation(FVector(0.0, 0.0, MistTopCm));
	Mist->SetFogDensity(MistDensity);
	Mist->SetFogHeightFalloff(1000.0f / MistHalvesEveryCm);
	Mist->SetFogMaxOpacity(1.0f);
	Mist->SetStartDistance(0.0f);
	Mist->SetDirectionalInscatteringColor(FLinearColor::Black);
	const int32 Lights = SetTheNight(GetWorld(), GLight, GMist);

	// THE NAVIGATION'S BOUNDS OVER THE WALKED GROUND, as a dungeon covers its floor: a click walks only where there is a mesh.
	const FVector Corner = GetActorLocation();
	const int32 Widened = bOfADungeon ? 0 : ACataclysmDungeonGameMode::CoverABoxWithNavigationBounds(
		GetWorld(), FBox(Corner - FVector(400.0, 400.0, 200.0), Corner + FVector(SideCm + 400.0, SideCm + 400.0, 400.0)), TEXT("Death's village"));

	int32 Tufts = 0;
	for (const UInstancedStaticMeshComponent* Each : Sown)
	{
		Tufts += Each->GetInstanceCount();
	}
	Said = FString::Printf(TEXT("Death's village %s, seed %d, floor %d: %.0f m a side, the land in %d parts, %d pieces of %d models, %d tufts and stones in %d "
								"parts, %lld triangles in all, %d lights of its own and %d of the level's made the night's, %d unseen blocks, the "
								"navigation's bounds %s. Made in %.0f ms."),
						   *File.Outline, File.Seed, File.Floor, File.SideM(), Land.Num(), PieceCount(), Pieces.Num(), Tufts, Sown.Num(), TriangleCount(),
						   Lamps.Num(), Lights, Under.Num() + Along.Num() + Round.Num(), Widened > 0 ? TEXT("widened over it") : TEXT("left as they were"),
						   (FPlatformTime::Seconds() - Began) * 1000.0);
	if (!Missing.IsEmpty())
	{
		Said += FString::Printf(TEXT(" MISSING, AND LEFT OUT: %s. tools/generate_village.py makes them."), *FString::Join(Missing, TEXT(", ")));
		UE_LOG(LogCataclysm, Warning, TEXT("%s"), *Said);
	}
	else
	{
		UE_LOG(LogCataclysm, Display, TEXT("%s"), *Said);
	}
}

int32 ACataclysmVillageGround::PieceCount() const
{
	int32 Count = 0;
	for (const UInstancedStaticMeshComponent* Each : Pieces)
	{
		Count += Each->GetInstanceCount();
	}
	// A LANTERN STANDS FOR ONE PIECE OF THE FILE, the candles, whatever number of parts it has.
	return Count + LanternFeet.Num();
}

int64 ACataclysmVillageGround::TriangleCount() const
{
	int64 Count = 0;
	for (const UStaticMeshComponent* Part : Land)
	{
		Count += Part->GetStaticMesh() ? Part->GetStaticMesh()->GetNumTriangles(0) : 0;
	}
	for (const TArray<TObjectPtr<UInstancedStaticMeshComponent>>* Group : {&Pieces, &Sown, &Twigs})
	{
		for (const UInstancedStaticMeshComponent* Each : *Group)
		{
			Count += Each->GetStaticMesh() ? static_cast<int64>(Each->GetInstanceCount()) * Each->GetStaticMesh()->GetNumTriangles(0) : 0;
		}
	}
	for (const UStaticMeshComponent* Part : Lanterns)
	{
		Count += Part->GetStaticMesh() ? Part->GetStaticMesh()->GetNumTriangles(0) : 0;
	}
	return Count;
}

int64 ACataclysmVillageGround::TrianglesIn(const FConvexVolume& View, const FVector& Eye) const
{
	int64 Seen = 0;
	for (const UStaticMeshComponent* Part : Land)
	{
		if (Part->GetStaticMesh() && View.IntersectBox(Part->Bounds.Origin, Part->Bounds.BoxExtent))
		{
			Seen += Part->GetStaticMesh()->GetNumTriangles(0);
		}
	}
	for (const UInstancedStaticMeshComponent* Each : Pieces)
	{
		const UStaticMesh* Model = Each->GetStaticMesh();
		if (!Model || !Each->IsVisible())
		{
			continue;
		}
		const FBoxSphereBounds Its = Model->GetBounds();
		const int32 Triangles = Model->GetNumTriangles(0);
		for (int32 Index = 0; Index < Each->GetInstanceCount(); ++Index)
		{
			FTransform Place;
			Each->GetInstanceTransform(Index, Place, /*bWorldSpace=*/true);
			if (View.IntersectSphere(Place.TransformPosition(Its.Origin), static_cast<float>(Its.SphereRadius * Place.GetMaximumAxisScale())))
			{
				Seen += Triangles;
			}
		}
	}
	for (const UInstancedStaticMeshComponent* Each : Sown)
	{
		// AS THE ENGINE LEAVES THEM OUT: by how far the piece's middle is.
		if (Each->GetStaticMesh() && Each->IsVisible() && FVector::Dist(Eye, Each->Bounds.Origin) <= SownDrawnToCm()
			&& View.IntersectBox(Each->Bounds.Origin, Each->Bounds.BoxExtent))
		{
			Seen += static_cast<int64>(Each->GetInstanceCount()) * Each->GetStaticMesh()->GetNumTriangles(0);
		}
	}
	return Seen;
}

void ACataclysmVillageGround::ShowMist(bool bShown)
{
	Mist->SetVisibility(bShown);
}

void ACataclysmVillageGround::ShowSown(bool bShown)
{
	for (UInstancedStaticMeshComponent* Each : Sown)
	{
		Each->SetVisibility(bShown);
	}
}

void ACataclysmVillageGround::ShowPieces(bool bShown)
{
	for (UInstancedStaticMeshComponent* Each : Pieces)
	{
		Each->SetVisibility(bShown);
	}
}

FString ACataclysmVillageGround::Open(UWorld* World, const TArray<FString>& Args)
{
	static const TCHAR* Usage = TEXT("Cataclysm.DeathVillage [seed] yes");
	int32 Seed = 41;
	bool bYes = false;
	for (const FString& Word : Args)
	{
		if (Word.Equals(TEXT("yes"), ESearchCase::IgnoreCase))
		{
			bYes = true;
		}
		else if (Word.IsNumeric())
		{
			Seed = FCString::Atoi(*Word);
		}
		else
		{
			return FString::Printf(TEXT("\"%s\" is neither a seed nor the word yes. %s"), *Word, Usage);
		}
	}
	if (!World || !World->IsGameWorld())
	{
		return TEXT("There is no game running to raise the village in. Nothing has changed.");
	}
	if (!World->GetMapName().Contains(TEXT("L_Sandbox")))
	{
		return TEXT("This line raises the village in the sandbox level, L_Sandbox, only. A dungeon of Death through it is opened with Cataclysm.SilentVillage. Nothing has changed.");
	}
	if (!bYes)
	{
		return FString::Printf(TEXT("This makes the level's light a night's until the level is opened again, and sets you down in the village. "
									"Nothing has changed. Add the word yes to do it: %s"),
							   Usage);
	}
	FCataclysmVillageFile Read;
	FString Why;
	const FString Path = FCataclysmVillageFile::FindForSeed(Seed);
	if (Path.IsEmpty())
	{
		Why = FString::Printf(TEXT("no floor is baked for the seed %d in %s. tools/bake_village_floor.py bakes one."), Seed, *FCataclysmVillageFile::Folder());
	}
	if (!Why.IsEmpty() || !FCataclysmVillageFile::Load(Path, Read, Why))
	{
		UE_LOG(LogCataclysm, Warning, TEXT("Death's village: %s"), *Why);
		return FString::Printf(TEXT("No village: %s Nothing has changed."), *Why);
	}
	if (ACataclysmVillageGround* Stood = InWorld(World))
	{
		Stood->Destroy();
	}
	FString Said;
	const ACataclysmVillageGround* Village = Raise(World, Read, SandboxCorner(Read), Said);
	if (!Village)
	{
		return Said;
	}
	// THE PLAYER AT THE VILLAGE'S GATE, looking up the road.
	APlayerController* Controller = World->GetFirstPlayerController();
	APawn* Body = Controller ? Controller->GetPawn() : nullptr;
	const FVector2D* Start = Read.RoadM.FindByPredicate([&Read](const FVector2D& At) { return Read.IsWalkedAt(At); });
	if (Body && Start)
	{
		Body->TeleportTo(Village->WorldOf(*Start, 120.0), FRotator::ZeroRotator, /*bIsATest=*/false, /*bNoCheck=*/true);
		Said += TEXT(" You stand at its gate.");
	}
	else
	{
		Said += TEXT(" Nobody was set down in it: there is no player, or no road on walked ground.");
	}
	return Said;
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmDeathVillage(
	TEXT("Cataclysm.DeathVillage"),
	TEXT("Raise one floor of Death's silent village in the sandbox and stand at its gate: Cataclysm.DeathVillage [seed] yes. The seed is "
		 "41 when none is named. No enemies and no stairs here: Cataclysm.SilentVillage opens a dungeon of Death through it. IT MAKES THE LEVEL'S LIGHT A NIGHT'S until "
		 "the level is opened again, and does nothing without the word yes. Only in the sandbox level, L_Sandbox. WHILE THE VILLAGE "
		 "STANDS THE SANDBOX'S OWN FLOOR HAS NO NAVIGATION: the level's one navigation volume is moved over the village, so a click "
		 "walks there and not on the sandbox's floor."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			Ar.Log(ACataclysmVillageGround::Open(World, Args));
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmVillageLight(
	TEXT("Cataclysm.VillageLight"),
	TEXT("How strong the moon and the night's sky are over Death's village, against what the code has, and after it the mist's "
		 "brightness alone: Cataclysm.VillageLight <times> [mist]. 1 1 is what the code has."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			if (Args.IsEmpty() || !Args[0].IsNumeric() || (Args.Num() > 1 && !Args[1].IsNumeric()))
			{
				Ar.Log(TEXT("Cataclysm.VillageLight <times> [mist], both numbers. Nothing has changed."));
				return;
			}
			const float Times = FCString::Atof(*Args[0]);
			const float MistTimes = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 1.0f;
			const int32 Changed = ACataclysmVillageGround::SetTheNight(World, Times, MistTimes);
			Ar.Log(FString::Printf(TEXT("The moon %.3f and the sky %.2f, the mist %.2f times as light: %d lights of the level changed."),
								   ACataclysmVillageGround::MoonIntensity * Times, ACataclysmVillageGround::SkyIntensity * Times, MistTimes, Changed));
		}));

void ACataclysmVillagePlace::Place(const FCataclysmFloorPlan& Plan, FPlaces& Places) const
{
	// A HOUSE, A SHED AND THE CHAPEL STOP A SHOT: an unseen block on each of their cells. Bodies are stopped by the edge already,
	// and what stands on the walked ground brings its own blocks with the village.
	const double Cell = FCataclysmFloorGenerator::CellSizeCm;
	for (int32 Index = 0; Index < Plan.Village.Cells.Num(); ++Index)
	{
		if (Plan.Village.Cells[Index] != ECataclysmVillageCell::Solid)
		{
			continue;
		}
		const FIntPoint At = Plan.CellAt(Index);
		FCataclysmGroundSolid House;
		House.Foot = FromTheMiddle(Plan, At.X + 0.5, At.Y + 0.5);
		House.Size = FVector(Cell, Cell, HouseStopsCm);
		Places.Stop(House);
	}
}

void ACataclysmVillagePlace::RaiseMore(const FCataclysmFloorPlan& Plan)
{
	if (Village)
	{
		Village->Destroy();
		Village = nullptr;
	}
	FString Why;
	const TSharedPtr<const FCataclysmVillageFile> File = FCataclysmVillageFile::Turned(Plan.Village.File, Plan.Village.Quarters, Why);
	if (!File.IsValid())
	{
		UE_LOG(LogCataclysm, Warning, TEXT("Death's village: the floor stands without its village, because %s"), *Why);
		return;
	}
	// THE FLOOR'S MIDDLE IS WHERE THIS STANDS, and the village is set down by its corner.
	const double Cell = FCataclysmFloorGenerator::CellSizeCm;
	const FVector Corner = GetActorLocation() - FVector(Plan.Width * Cell * 0.5, Plan.Height * Cell * 0.5, 0.0);
	FString Said;
	Village = ACataclysmVillageGround::Raise(GetWorld(), *File, Corner, Said, /*bOfADungeon=*/true);
}

int64 ACataclysmVillagePlace::MoreTriangles() const
{
	return Village ? Village->TriangleCount() : 0;
}

void ACataclysmVillagePlace::Destroyed()
{
	if (Village)
	{
		Village->Destroy();
		Village = nullptr;
	}
	// A FLOOR THAT IS NOT A VILLAGE FOLLOWS, or none: the level has its own sun, sky and fog again.
	ACataclysmVillageGround::LeaveTheNight(GetWorld());
	Super::Destroyed();
}
