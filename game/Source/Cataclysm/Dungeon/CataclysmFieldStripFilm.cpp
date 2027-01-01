// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Cataclysm.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmFieldStrip.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "Dungeon/CataclysmTownSoil.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "ImageUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MeshDescription.h"
#include "UnrealClient.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * TWENTY-FOUR METRES OF WAR'S BATTLEFIELD IN THE GAME: `Cataclysm.FieldStrip <folder> pictures` and `Cataclysm.FieldStrip <folder> cost` in the sandbox, for a
 * machine turn (`tools/war_field_strip.py` starts both). Only the ground stands: `CataclysmFieldStrip::Marks` says what lies on it.
 *
 * `pictures`: first the light is searched, by pictures of one place: ground in the sun 84 of 255, a body's shadow 46, and the approved picture's hues. Then how
 * light the sky in the water has to be for the crater's to be as light as the approved one's. Then each place in that light; three of them also with the mud's
 * relief a third weaker and a third stronger; prints in the sun and in a wall's shadow, each with and without the shade that is baked into the pictures; a red warning and blood on water.
 * `cost`: the ground as it is, five rounds. It ends the game. Not in a shipped game.
 *
 * THE LIGHT IS SET HERE: no `ACataclysmOpenGround` stands on the strip that could put it up.
 */
namespace CataclysmFieldStrip
{
	constexpr int32 FramesBefore = 240;
	constexpr int32 FramesAfterTheLight = 90;
	constexpr int32 FramesAFileRests = 12;
	constexpr int32 MostFramesForAFile = 1800;
	constexpr int32 CostFrames = 330;
	constexpr int32 CostFramesNotCounted = 130;
	constexpr int32 CostRounds = 5;
	constexpr int32 MostTries = 12;

	/** What is wanted on the screen: how light, and red and blue as parts of green; both as measured on the approved picture. */
	constexpr float InTheSun = 84.0f;
	constexpr float InTheShade = 46.0f;
	constexpr float SunRed = 1.075f, SunBlue = 0.898f;
	constexpr float ShadeRed = 0.97f, ShadeBlue = 1.04f;
	constexpr float OnTheCrater = 63.5f;
	constexpr int32 MostTriesForTheWater = 6;

	/** Where the light goes, as baked into the pictures: `SUN` in `tools/models/war_mud.py`, whose x is this Y. */
	const FVector SunGoes(0.20, 0.70, -0.62);

	/** Where the strip's corner stands in the sandbox, far from everything there. */
	const FVector Stands(20000.0, 20000.0, 2500.0);

	/** Smooth ground behind the trench, where the light is searched; and where the wall stands, whose shadow falls on prints. */
	const FVector2f Plain(2120.0f, 1130.0f);
	const FVector2f WallAt(1180.0f, 330.0f);

	enum class EShown : uint8
	{
		Nothing,
		Wall,
		Warning,
	};

	struct FShot
	{
		const TCHAR* Name = TEXT("");
		FVector2f Body = FVector2f::ZeroVector;
		EShown Shown = EShown::Nothing;
		float Baked = 1.0f;

		/** From a camera 3 m from the ground in place of the game's. */
		bool bNear = false;

		/** How rough the mud lies, of what the pictures hold. */
		float Relief = 1.0f;
	};

	const FShot Shots[] = {{TEXT("crossing"), Crossing},
						   {TEXT("troops"), Troops},
						   {TEXT("puddle"), Puddle},
						   {TEXT("crater"), Crater},
						   {TEXT("trench"), Trench},
						   {TEXT("near_prints"), FVector2f(1120.0f, 690.0f), EShown::Nothing, 1.0f, true},
						   {TEXT("near_groove"), FVector2f(900.0f, 1410.0f), EShown::Nothing, 1.0f, true},
						   {TEXT("sun_baked"), FVector2f(1000.0f, 760.0f)},
						   {TEXT("sun_plain"), FVector2f(1000.0f, 760.0f), EShown::Nothing, 0.0f},
						   {TEXT("shade_baked"), FVector2f(1000.0f, 760.0f), EShown::Wall},
						   {TEXT("shade_plain"), FVector2f(1000.0f, 760.0f), EShown::Wall, 0.0f},
						   {TEXT("red_on_water"), FVector2f(430.0f, 1700.0f), EShown::Warning},
						   {TEXT("crossing_weaker"), Crossing, EShown::Nothing, 1.0f, false, 0.67f},
						   {TEXT("troops_weaker"), Troops, EShown::Nothing, 1.0f, false, 0.67f},
						   {TEXT("near_prints_weaker"), FVector2f(1120.0f, 690.0f), EShown::Nothing, 1.0f, true, 0.67f},
						   {TEXT("crossing_stronger"), Crossing, EShown::Nothing, 1.0f, false, 1.33f},
						   {TEXT("troops_stronger"), Troops, EShown::Nothing, 1.0f, false, 1.33f},
						   {TEXT("near_prints_stronger"), FVector2f(1120.0f, 690.0f), EShown::Nothing, 1.0f, true, 1.33f}};

	struct FLight
	{
		float Sun = 2.6f;
		float Sky = 7.0f;
		FLinearColor SunColour = FLinearColor(0.80f, 0.86f, 1.0f);
		FLinearColor SkyColour = FLinearColor(1.0f, 0.55f, 0.33f);

		/** How light the sky in the water is, as the material counts it. */
		float Water = 0.0125f;
	};

	enum class EPhase : uint8
	{
		Stand,
		Search,
		Water,
		Stills,
		Cost,
	};

	struct FStrip
	{
		TWeakObjectPtr<UWorld> World;
		FString Folder;
		bool bCost = false;
		EPhase Phase = EPhase::Stand;
		double Began = 0.0;
		int32 Frame = 0;
		int32 Shot = 0;
		int32 Tries = 0;
		int32 Pictures = 0;
		FLight Light;
		FLight Best;
		float BestOff = 1.0e9f;
		FString Asked;
		int32 AskedFor = 0;
		int64 AskedSize = -1;
		int32 AskedRests = 0;
		TWeakObjectPtr<ACameraActor> Camera;
		TWeakObjectPtr<UStaticMeshComponent> Wall;
		TWeakObjectPtr<UStaticMeshComponent> Blood;
		TStrongObjectPtr<UMaterialInstanceDynamic> Ground;
		TArray<TWeakObjectPtr<UStaticMeshComponent>> Parts;
		TArray<float> CardMs;
		TArray<float> GameMs;
		TArray<float> CardOf;
		TArray<float> GameOf;
	};

	bool ShadersLeft()
	{
#if WITH_EDITOR
		return GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#else
		return false;
#endif
	}

	FVector InTheWorld(const FVector2f& Place, double Z = 0.0)
	{
		return Stands + FVector(Place.X, Place.Y, Z);
	}

	float MiddleOf(TArray<float> Values)
	{
		Values.Sort();
		return Values.IsEmpty() ? 0.0f : Values[Values.Num() / 2];
	}

	void SetTheLight(const FStrip& Strip, UWorld& World, const FLight& Light)
	{
		for (TActorIterator<ADirectionalLight> Sun(&World); Sun; ++Sun)
		{
			Sun->SetActorRotation(SunGoes.Rotation());
			Sun->GetLightComponent()->SetIntensity(Light.Sun);
			Sun->GetLightComponent()->SetLightColor(Light.SunColour);
		}
		for (TActorIterator<ASkyLight> Sky(&World); Sky; ++Sky)
		{
			Sky->GetLightComponent()->SetIntensity(Light.Sky);
			Sky->GetLightComponent()->SetLightColor(Light.SkyColour);
		}
		for (TActorIterator<AExponentialHeightFog> Fog(&World); Fog; ++Fog)
		{
			if (UExponentialHeightFogComponent* const Own = Fog->GetComponent())
			{
				Own->SetVisibility(false);
			}
		}
		if (Strip.Ground.IsValid())
		{
			Strip.Ground->SetScalarParameterValue(TEXT("Sky"), Light.Water);
		}
	}

	UStaticMeshComponent* StandOne(UWorld& World, UStaticMesh* Mesh, UMaterialInterface* Look, const FVector& At, const FVector& Size)
	{
		FActorSpawnParameters How;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* const Stood = World.SpawnActor<AStaticMeshActor>(At, FRotator::ZeroRotator, How);
		if (!Stood)
		{
			return nullptr;
		}
		UStaticMeshComponent* const Shown = Stood->GetStaticMeshComponent();
		Shown->SetMobility(EComponentMobility::Movable);
		Shown->SetStaticMesh(Mesh);
		if (Look)
		{
			Shown->SetMaterial(0, Look);
		}
		Shown->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Stood->SetActorScale3D(Size);
		return Shown;
	}

	bool Stand(FStrip& Strip, UWorld& World)
	{
		UMaterialInterface* const Made = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Models/WarField/M_War_Ground.M_War_Ground"));
		UMaterialInterface* const Plainly = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		UStaticMesh* const Block = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		UStaticMesh* const Disc = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		if (!Made || !Plainly || !Block || !Disc)
		{
			UE_LOG(LogCataclysm, Error, TEXT("FIELD STRIP: M_War_Ground is MISSING: tools/generate_war_field.py makes it"));
			return false;
		}
		UMaterialInstanceDynamic* const Ground = UMaterialInstanceDynamic::Create(Made, &World);
		Strip.Ground.Reset(Ground);
		const double Before = FPlatformTime::Seconds();
		const FCataclysmFieldSoil Soil = FCataclysmFieldSoil::Of(Marks());
		const double Worked = FPlatformTime::Seconds();
		TArray<TUniquePtr<FMeshDescription>> Shapes;
		TArray<bool> Shadows;
		Soil.MakeGround(Shapes, Shadows);
		TArray<UStaticMesh*> Models;
		ACataclysmOpenGround::BuildModels(&World, Shapes, Ground, Models);
		const double Built = FPlatformTime::Seconds();
		Soil.Dress(*Ground, Stands);
		int32 Triangles = 0, Prints = 0;
		for (const TUniquePtr<FMeshDescription>& Each : Shapes)
		{
			Triangles += Each->Triangles().Num();
		}
		for (const FCataclysmFieldSoil::FPrint& Each : Soil.Steps)
		{
			Prints += Each.Deep > 0.0f ? 1 : 0;
		}
		UE_LOG(LogCataclysm, Display, TEXT("FIELD STRIP: the fields in %.0f ms, the models in %.0f, the pictures in %.0f; %d triangles in %d models, %d boot prints"), (Worked - Before) * 1000.0,
			   (Built - Worked) * 1000.0, (FPlatformTime::Seconds() - Built) * 1000.0, Triangles, Models.Num(), Prints);
		for (UStaticMesh* const Each : Models)
		{
			Strip.Parts.Add(StandOne(World, Each, Ground, Stands, FVector::OneVector));
		}
		// PLAIN EARTH all round, so that no picture has the sky in it.
		const auto InColour = [&World, Plainly](const FLinearColor& Colour)
		{
			UMaterialInstanceDynamic* const Look = UMaterialInstanceDynamic::Create(Plainly, &World);
			Look->SetVectorParameterValue(TEXT("Color"), Colour);
			return Look;
		};
		UMaterialInstanceDynamic* const Earth = InColour(FLinearColor(0.090f, 0.083f, 0.076f));
		constexpr float Half = SideCm / 2.0f, Far = 6000.0f;
		const FVector2f Round[] = {FVector2f(-Far / 2.0f, Half), FVector2f(SideCm + Far / 2.0f, Half), FVector2f(Half, -Far / 2.0f), FVector2f(Half, SideCm + Far / 2.0f)};
		for (int32 Side = 0; Side < 4; ++Side)
		{
			StandOne(World, Block, Earth, InTheWorld(Round[Side], -56.0), Side < 2 ? FVector(Far / 100.0, (SideCm + 2.0 * Far) / 100.0, 1.0) : FVector(SideCm / 100.0, Far / 100.0, 1.0));
		}
		// WHAT CARRIES THE BODY: an unseen block under everything.
		if (UStaticMeshComponent* const Under = StandOne(World, Block, nullptr, InTheWorld(FVector2f(Half, Half), -50.0), FVector(60.0, 60.0, 1.0)))
		{
			Under->SetCollisionProfileName(TEXT("BlockAll"));
			Under->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			Under->SetVisibility(false);
			Under->SetCastShadow(false);
		}
		Strip.Wall = StandOne(World, Block, InColour(FLinearColor(0.075f, 0.062f, 0.050f)), InTheWorld(WallAt, 125.0), FVector(4.0, 0.3, 2.5));
		// BLOOD: a stand-in, flat and round, for its colour beside the water's.
		Strip.Blood = StandOne(World, Disc, InColour(FLinearColor(0.085f, 0.004f, 0.003f)), InTheWorld(FVector2f(470.0f, 1560.0f), 0.0), FVector(1.1, 0.8, 0.02));
		for (const TWeakObjectPtr<UStaticMeshComponent>& Each : {Strip.Wall, Strip.Blood})
		{
			if (Each.IsValid())
			{
				Each->SetVisibility(false);
			}
		}
		// THE SHARE OF THE SKY that walls do not take away, as in the Void's town.
		if (AActor* const Holder = World.SpawnActor<AActor>())
		{
			UPostProcessComponent* const Shade = NewObject<UPostProcessComponent>(Holder);
			Shade->bUnbound = true;
			Shade->Settings.bOverride_LumenSkylightLeaking = true;
			Shade->Settings.bOverride_LumenFullSkylightLeakingDistance = true;
			Shade->Settings.LumenSkylightLeaking = 0.45f;
			Shade->Settings.LumenFullSkylightLeakingDistance = 150.0f;
			Shade->RegisterComponent();
		}
		return true;
	}

	void Put(FStrip& Strip, UWorld& World, APlayerController& Controller, APawn& Body, const FVector2f& Place, bool bNear)
	{
		if (ACharacter* const Walker = Cast<ACharacter>(&Body))
		{
			Walker->GetCharacterMovement()->StopMovementImmediately();
		}
		// FROM NEAR nobody stands in the picture.
		const FVector2f Stood = bNear ? Plain : Place;
		Body.TeleportTo(InTheWorld(Stood, Body.GetSimpleCollisionHalfHeight() + 2.0), FRotator::ZeroRotator, /*bIsATest=*/false, /*bNoCheck=*/true);
		if (bNear)
		{
			const FVector Eye = InTheWorld(Place, 0.0) + FVector(-150.0, 0.0, 260.0);
			if (!Strip.Camera.IsValid())
			{
				Strip.Camera = World.SpawnActor<ACameraActor>(Eye, FRotator::ZeroRotator);
			}
			if (ACameraActor* const Camera = Strip.Camera.Get())
			{
				Camera->SetActorLocationAndRotation(Eye, FRotator(-60.0, 0.0, 0.0));
				Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
				Camera->GetCameraComponent()->SetFieldOfView(90.0f);
				Controller.SetViewTarget(Camera);
			}
		}
		else
		{
			Controller.SetViewTarget(&Body);
		}
		if (Controller.PlayerCameraManager)
		{
			Controller.PlayerCameraManager->SetGameCameraCutThisFrame();
		}
	}

	/** The mean colour of a piece of ground on a picture, of 255: a square of the world, as the camera sees it now. */
	FVector3f ColourOf(const FImage& Picture, const APlayerController& Controller, const FVector& Middle, double HalfUp, double HalfRight)
	{
		int32 Wide = 0, High = 0;
		Controller.GetViewportSize(Wide, High);
		FVector2D Low(1.0e9, 1.0e9), Most(-1.0e9, -1.0e9);
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			FVector2D On = FVector2D::ZeroVector;
			if (!Controller.ProjectWorldLocationToScreen(Middle + FVector(Corner & 1 ? HalfUp : -HalfUp, Corner & 2 ? HalfRight : -HalfRight, 0.0), On) || Wide <= 0 || High <= 0)
			{
				return FVector3f::ZeroVector;
			}
			On = FVector2D(On.X * Picture.SizeX / Wide, On.Y * Picture.SizeY / High);
			Low = FVector2D::Min(Low, On);
			Most = FVector2D::Max(Most, On);
		}
		const TArrayView64<const FColor> Points = Picture.AsBGRA8();
		FVector3d Sum = FVector3d::ZeroVector;
		int64 Count = 0;
		for (int32 Y = FMath::Max(0, FMath::FloorToInt32(Low.Y)); Y < FMath::Min<int32>(Picture.SizeY, FMath::CeilToInt32(Most.Y)); ++Y)
		{
			for (int32 X = FMath::Max(0, FMath::FloorToInt32(Low.X)); X < FMath::Min<int32>(Picture.SizeX, FMath::CeilToInt32(Most.X)); ++X)
			{
				const FColor& Here = Points[static_cast<int64>(Y) * Picture.SizeX + X];
				Sum += FVector3d(Here.R, Here.G, Here.B);
				++Count;
			}
		}
		return Count ? FVector3f(Sum / static_cast<double>(Count)) : FVector3f::ZeroVector;
	}

	float LightOf(const FVector3f& Colour)
	{
		return 0.299f * Colour.X + 0.587f * Colour.Y + 0.114f * Colour.Z;
	}

	/** What a screen's number is as light, near enough to take a step by. */
	float AsLight(float OfScreen)
	{
		return FMath::Pow(FMath::Max(OfScreen, 1.0f) / 255.0f, 2.2f);
	}

	/** A light's colour moved toward what its ground should show; its strongest part stays one, and what that takes goes into the strength. */
	void Move(FLinearColor& Colour, float& Strength, const FVector3f& Seen, float Red, float Blue)
	{
		const float Green = FMath::Max(Seen.Y, 1.0f);
		Colour.R *= FMath::Clamp(FMath::Pow(Red / FMath::Max(Seen.X / Green, 0.2f), 1.5f), 0.6f, 1.6f);
		Colour.B *= FMath::Clamp(FMath::Pow(Blue / FMath::Max(Seen.Z / Green, 0.2f), 1.5f), 0.6f, 1.6f);
		const float Most = FMath::Max3(Colour.R, Colour.G, Colour.B);
		Colour = FLinearColor(Colour.R / Most, Colour.G / Most, Colour.B / Most);
		Strength *= Most;
	}

	/** One measured picture of the plain place: the next light to try. True when it is good or the tries are over. */
	bool Learn(FStrip& Strip, const FImage& Picture, const APlayerController& Controller)
	{
		// THE BODY'S OWN SHADOW: a metre and a quarter from its feet, the way the light goes; the ground in the sun lies beside and below it.
		const FVector Goes = SunGoes.GetSafeNormal2D();
		const FVector3f Shade = ColourOf(Picture, Controller, InTheWorld(Plain) + Goes * 120.0, 9.0, 9.0);
		const FVector3f Sun = ColourOf(Picture, Controller, InTheWorld(Plain + FVector2f(-95.0f, 150.0f)), 35.0, 90.0);
		const float SunLight = LightOf(Sun), ShadeLight = LightOf(Shade);
		const float Off = FMath::Abs(SunLight - InTheSun) + FMath::Abs(ShadeLight - InTheShade) + 60.0f * FMath::Abs(Sun.X / FMath::Max(Sun.Z, 1.0f) - SunRed / SunBlue);
		UE_LOG(LogCataclysm, Display, TEXT("FIELD STRIP LIGHT: try %d: sun %.3f (%.3f, %.3f, %.3f), sky %.3f (%.3f, %.3f, %.3f): in the sun %.1f of 255 (%.0f, %.0f, %.0f), in a body's shadow %.1f (%.0f, %.0f, %.0f)"),
			   Strip.Tries + 1, Strip.Light.Sun, Strip.Light.SunColour.R, Strip.Light.SunColour.G, Strip.Light.SunColour.B, Strip.Light.Sky, Strip.Light.SkyColour.R, Strip.Light.SkyColour.G,
			   Strip.Light.SkyColour.B, SunLight, Sun.X, Sun.Y, Sun.Z, ShadeLight, Shade.X, Shade.Y, Shade.Z);
		if (Off < Strip.BestOff)
		{
			Strip.BestOff = Off;
			Strip.Best = Strip.Light;
		}
		if (++Strip.Tries >= MostTries || Off < 4.0f)
		{
			Strip.Light = Strip.Best;
			UE_LOG(LogCataclysm, Display, TEXT("FIELD STRIP LIGHT: found, %.1f off: sun %.3f (%.3f, %.3f, %.3f), sky %.3f (%.3f, %.3f, %.3f)"), Strip.BestOff, Strip.Light.Sun, Strip.Light.SunColour.R,
				   Strip.Light.SunColour.G, Strip.Light.SunColour.B, Strip.Light.Sky, Strip.Light.SkyColour.R, Strip.Light.SkyColour.G, Strip.Light.SkyColour.B);
			return true;
		}
		// THE LEVEL'S SKY IS LIT BY THE SUN, so the shadow follows both numbers and the sun's strength moves everything.
		const float Whole = AsLight(InTheSun) / AsLight(SunLight);
		const float Share = (AsLight(InTheShade) / AsLight(InTheSun)) / (AsLight(ShadeLight) / AsLight(SunLight));
		Strip.Light.Sun = FMath::Clamp(Strip.Light.Sun * FMath::Clamp(FMath::Pow(Whole, 0.8f), 0.4f, 2.5f), 0.1f, 20.0f);
		Strip.Light.Sky = FMath::Clamp(Strip.Light.Sky * FMath::Clamp(FMath::Pow(Share, 0.8f), 0.5f, 2.0f), 0.1f, 80.0f);
		Move(Strip.Light.SunColour, Strip.Light.Sun, Sun, SunRed, SunBlue);
		Move(Strip.Light.SkyColour, Strip.Light.Sky, Shade, ShadeRed, ShadeBlue);
		return false;
	}

	/** One measured picture of the crater: how light the sky in its water has to be. True when it is good or the tries are over. */
	bool LearnTheWater(FStrip& Strip, const FImage& Picture, const APlayerController& Controller)
	{
		const FVector3f Seen = ColourOf(Picture, Controller, InTheWorld(FVector2f(330.0f, 320.0f), -Marks().Craters[0].WaterCm), 40.0, 40.0);
		const float Light = LightOf(Seen);
		UE_LOG(LogCataclysm, Display, TEXT("FIELD STRIP LIGHT: the crater's water, try %d: its sky %.4f: %.1f of 255 (%.0f, %.0f, %.0f)"), Strip.Tries + 1, Strip.Light.Water, Light, Seen.X, Seen.Y, Seen.Z);
		if (++Strip.Tries >= MostTriesForTheWater || FMath::Abs(Light - OnTheCrater) < 2.5f)
		{
			return true;
		}
		Strip.Light.Water = FMath::Clamp(Strip.Light.Water * FMath::Clamp(FMath::Pow(AsLight(OnTheCrater) / AsLight(Light), 1.1f), 0.3f, 4.0f), 0.0005f, 1.0f);
		return false;
	}

	/** Asks for a picture and waits until it is written. 1 when it lies there, 0 while it does not, -1 when it never will. */
	int32 Taken(FStrip& Strip, const FString& Name)
	{
		if (Strip.Asked.IsEmpty())
		{
			Strip.Asked = Strip.Folder / (Name + TEXT(".png"));
			Strip.AskedFor = 0;
			Strip.AskedSize = -1;
			Strip.AskedRests = 0;
			IFileManager::Get().Delete(*Strip.Asked, /*RequireExists=*/false, /*EvenReadOnly=*/true, /*Quiet=*/true);
			FScreenshotRequest::RequestScreenshot(Strip.Asked, /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
			return 0;
		}
		const int64 Size = IFileManager::Get().FileSize(*Strip.Asked);
		Strip.AskedRests = Size > 0 && Size == Strip.AskedSize ? Strip.AskedRests + 1 : 0;
		Strip.AskedSize = Size;
		if (Strip.AskedRests >= FramesAFileRests)
		{
			return 1;
		}
		return ++Strip.AskedFor > MostFramesForAFile ? -1 : 0;
	}

	void SetControl(const TCHAR* Name, const TCHAR* Value)
	{
		if (IConsoleVariable* const Found = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Found->Set(Value, ECVF_SetByConsole);
		}
	}

	/** One frame of the cost. False when all of it is measured. */
	bool Measure(FStrip& Strip, UWorld& World, APlayerController& Controller, APawn& Body)
	{
		if (Strip.Frame == 0)
		{
			if (ShadersLeft())
			{
				return true;
			}
			Put(Strip, World, Controller, Body, Troops, false);
			SetTheLight(Strip, World, Strip.Light);
			SetControl(TEXT("r.VSync"), TEXT("0"));
			SetControl(TEXT("t.MaxFPS"), TEXT("0"));
			// THE TIMES ARE FILLED ONLY WHILE THE LINE THAT SHOWS THEM IS ON.
			GEngine->Exec(&World, TEXT("stat unit"));
		}
		const int32 Turn = Strip.Frame / CostFrames, At = Strip.Frame % CostFrames;
		if (At == 0)
		{
			if (Turn > 0)
			{
				Strip.CardOf.Add(MiddleOf(Strip.CardMs));
				Strip.GameOf.Add(MiddleOf(Strip.GameMs));
			}
			Strip.CardMs.Reset();
			Strip.GameMs.Reset();
			if (Turn >= CostRounds)
			{
				FString Each;
				for (const float One : Strip.CardOf)
				{
					Each += FString::Printf(TEXT(" %.3f"), One);
				}
				UE_LOG(LogCataclysm, Display, TEXT("FIELD STRIP COST: the ground: %.3f ms on the graphics card (rounds:%s), %.3f ms on the game thread"), MiddleOf(Strip.CardOf), *Each, MiddleOf(Strip.GameOf));
				return false;
			}
		}
		const FStatUnitData* const Times = GEngine->GameViewport->GetStatUnitData();
		if (At >= CostFramesNotCounted && Times)
		{
			Strip.CardMs.Add(Times->RawGPUFrameTime[0]);
			Strip.GameMs.Add(Times->RawGameThreadTime);
		}
		++Strip.Frame;
		return true;
	}

	/** One frame. False when it is over, well or badly. */
	bool StepOn(FStrip& Strip, bool& bFailed)
	{
		UWorld* const World = Strip.World.Get();
		APlayerController* const Controller = World ? World->GetFirstPlayerController() : nullptr;
		APawn* const Body = Controller ? Controller->GetPawn() : nullptr;
		if (!World || !Body || !GEngine || !GEngine->GameViewport || !GEngine->GameViewport->Viewport)
		{
			bFailed = !World || FPlatformTime::Seconds() - Strip.Began > 180.0;
			if (bFailed)
			{
				UE_LOG(LogCataclysm, Error, TEXT("FIELD STRIP: no player came into the level"));
			}
			return !bFailed;
		}
		if (AHUD* const Painted = Controller->GetHUD())
		{
			Painted->bShowHUD = false;
		}
		switch (Strip.Phase)
		{
		case EPhase::Stand:
			bFailed = !Stand(Strip, *World);
			Strip.Phase = Strip.bCost ? EPhase::Cost : EPhase::Search;
			Strip.Frame = 0;
			return !bFailed;
		case EPhase::Search:
		case EPhase::Water:
		{
			const bool bWater = Strip.Phase == EPhase::Water;
			if (Strip.Frame++ == 0)
			{
				Put(Strip, *World, *Controller, *Body, bWater ? Crater : Plain, false);
				SetTheLight(Strip, *World, Strip.Light);
				Strip.Asked.Reset();
				return true;
			}
			if (Strip.Asked.IsEmpty() && (Strip.Frame < (Strip.Tries == 0 ? FramesBefore : FramesAfterTheLight) || ShadersLeft()))
			{
				return true;
			}
			const int32 Done = Taken(Strip, FString::Printf(TEXT("%s_%02d"), bWater ? TEXT("water") : TEXT("light"), Strip.Tries + 1));
			if (Done == 0)
			{
				return true;
			}
			FImage Picture;
			if (Done < 0 || !FImageUtils::LoadImage(*Strip.Asked, Picture) || Picture.Format != ERawImageFormat::BGRA8)
			{
				UE_LOG(LogCataclysm, Error, TEXT("FIELD STRIP: the picture %s was never written, or not in eight bits"), *Strip.Asked);
				bFailed = true;
				return false;
			}
			++Strip.Pictures;
			Strip.Frame = 0;
			if (bWater ? LearnTheWater(Strip, Picture, *Controller) : Learn(Strip, Picture, *Controller))
			{
				Strip.Phase = bWater ? EPhase::Stills : EPhase::Water;
				Strip.Tries = 0;
			}
			return true;
		}
		case EPhase::Stills:
		{
			if (Strip.Shot >= static_cast<int32>(UE_ARRAY_COUNT(Shots)))
			{
				return false;
			}
			const FShot& Shot = Shots[Strip.Shot];
			if (Strip.Frame++ == 0)
			{
				Put(Strip, *World, *Controller, *Body, Shot.Body, Shot.bNear);
				SetTheLight(Strip, *World, Strip.Light);
				Strip.Ground->SetScalarParameterValue(TEXT("Baked"), Shot.Baked);
				Strip.Ground->SetScalarParameterValue(TEXT("Relief"), Shot.Relief);
				if (Strip.Wall.IsValid())
				{
					Strip.Wall->SetVisibility(Shot.Shown == EShown::Wall);
				}
				if (Strip.Blood.IsValid())
				{
					Strip.Blood->SetVisibility(Shot.Shown == EShown::Warning);
				}
				if (Shot.Shown == EShown::Warning && !ACataclysmTelegraphMarker::ShowCircle(Body, InTheWorld(FVector2f(590.0f, 1850.0f), 10.0), 150.0f, 60.0f))
				{
					UE_LOG(LogCataclysm, Error, TEXT("FIELD STRIP: the warning was not drawn"));
					bFailed = true;
					return false;
				}
				Strip.Asked.Reset();
				return true;
			}
			if (Strip.Asked.IsEmpty() && (Strip.Frame < FramesAfterTheLight || ShadersLeft()))
			{
				return true;
			}
			const int32 Done = Taken(Strip, Shot.Name);
			if (Done == 0)
			{
				return true;
			}
			if (Done < 0)
			{
				UE_LOG(LogCataclysm, Error, TEXT("FIELD STRIP: the picture %s was never written"), *Strip.Asked);
				bFailed = true;
				return false;
			}
			const FVector Feet = Body->GetActorLocation() - FVector(0.0, 0.0, Body->GetSimpleCollisionHalfHeight()) - Stands;
			UE_LOG(LogCataclysm, Display, TEXT("FIELD STRIP VIEW: %s; the feet at (%.0f, %.0f, %.1f)"), Shot.Name, Feet.X, Feet.Y, Feet.Z);
			++Strip.Pictures;
			++Strip.Shot;
			Strip.Frame = 0;
			return true;
		}
		case EPhase::Cost:
			return Measure(Strip, *World, *Controller, *Body);
		}
		return false;
	}

	void Begin(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		if (!World || !World->IsGameWorld() || Args.Num() != 2 || (Args[1] != TEXT("pictures") && Args[1] != TEXT("cost")))
		{
			Ar.Log(TEXT("Cataclysm.FieldStrip <folder> pictures, or cost, in a running game. Nothing was started."));
			return;
		}
		const TSharedRef<FStrip> Strip = MakeShared<FStrip>();
		Strip->World = World;
		Strip->Folder = Args[0];
		Strip->bCost = Args[1] == TEXT("cost");
		Strip->Began = FPlatformTime::Seconds();
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Strip](float)
		{
			bool bFailed = false;
			if (StepOn(*Strip, bFailed))
			{
				return true;
			}
			UE_LOG(LogCataclysm, Display, TEXT("FIELD STRIP: ended with %d pictures%s"), Strip->Pictures, bFailed ? TEXT(", and NOT as it should") : TEXT(", as it should"));
			FPlatformMisc::RequestExit(/*Force=*/false);
			return false;
		}));
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmFieldStripCommand(
	TEXT("Cataclysm.FieldStrip"),
	TEXT("DEVELOPMENT ONLY. Stand twenty-four metres of War's battlefield in the sandbox, search its light and take its pictures, or measure its cost, and quit the game: "
		 "Cataclysm.FieldStrip <folder> pictures, or cost. tools/war_field_strip.py starts it."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar) { CataclysmFieldStrip::Begin(Args, World, Ar); }));

#endif // !UE_BUILD_SHIPPING
