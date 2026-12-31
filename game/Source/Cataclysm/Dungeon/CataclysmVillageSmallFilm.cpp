// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Cataclysm.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Dungeon/CataclysmVillageGround.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/GameViewportClient.h"
#include "Engine/PointLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * THE SMALL SCENE OF DEATH'S VILLAGE IN THE GAME: `Cataclysm.VillageSmall <folder> <list>` in the sandbox, for a machine turn.
 *
 * The drawing's small sheet (`tools/models/village_small_sheet.py`: a tree, grass on earth and on frost, a road with ruts and ice,
 * a lantern, boards) is baked into pictures and files (`village_small_bake.py`) and brought in by `tools/generate_village_small.py`,
 * which also writes the list this reads: for every row its models with their looks, its lamp, and the places its two pictures are
 * taken from, in the world's own numbers, and the nights to take them in. This turns the level's moon as the village's night has it
 * (`ACataclysmVillageGround::SetTheNight`), stands every row where the village itself would stand, and takes one picture of each row
 * from near and one from the player's own camera IN EVERY NIGHT OF THE LIST, so that one run shows which night is the ordered one.
 * `tools/village_small.py` lays those pictures beside the drawing's, row for row, and says how light and what colour each is.
 *
 * UNDER EVERY ROW LIES AN UNSEEN BLOCK THAT CARRIES, and a picture from the player's camera is taken only when the body stands where
 * it was put: in the first run nothing carried, the body fell, and five pictures showed another place. Not in a shipped game.
 */
namespace CataclysmVillageSmall
{
	/** Frames a view is left alone before its picture, after the camera has jumped and after only the night has changed (the sky's
	 * light is a picture of the sky that the engine takes again over some frames), and the most a picture's file is waited for. */
	constexpr int32 FramesBefore = 240;
	constexpr int32 FramesAfterANight = 100;
	constexpr int32 MostFramesForAFile = 1800;

	/** The body may stand so far, in cm, from where it was put when its picture is taken: it rests about 2 above a floor. */
	constexpr double BodyMayBeOff = 5.0;

	/** A file is whole when its size has stayed the same for so many frames. */
	constexpr int32 FramesAFileRests = 12;

	/** The drawing's near picture is this many points wide and high: the game's is as high and shows the same from top to bottom. */
	constexpr double DrawnWide = 870.0;
	constexpr double DrawnHigh = 605.0;

	struct FShot
	{
		FString Name;
		/** From the player's own camera, with the body at `Body`; or from `Eye` towards `At`, `Wide` degrees across the drawing. */
		bool bFromThePlayer = false;
		FVector Body = FVector::ZeroVector;
		FVector Eye = FVector::ZeroVector;
		FVector At = FVector::ZeroVector;
		double Wide = 60.0;
	};

	/** One night: the moon's and the sky's strength and colour, as the level's two lights take them. */
	struct FNight
	{
		FString Name;
		float Moon = 0.0f;
		FLinearColor MoonColour = FLinearColor::White;
		float Sky = 0.0f;
		FLinearColor SkyColour = FLinearColor::White;
	};

	struct FSmall
	{
		TWeakObjectPtr<UWorld> World;
		FString Folder;
		FString List;
		double Began = 0.0;
		bool bStands = false;
		TArray<FShot> Shots;
		TArray<FNight> Nights;
		int32 Shot = 0;
		int32 Night = 0;
		int32 Frame = 0;
		int32 Pictures = 0;
		int32 Models = 0;
		TWeakObjectPtr<ACameraActor> Camera;

		FString Asked;
		int32 AskedFor = 0;
		int64 AskedSize = -1;
		int32 AskedRests = 0;
	};

	bool ShadersLeft()
	{
#if WITH_EDITOR
		return GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#else
		return false;
#endif
	}

	/** Three numbers of a list as a place. False when they are not there. */
	bool PlaceOf(const TSharedPtr<FJsonObject>& In, const TCHAR* Name, FVector& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Numbers = nullptr;
		if (!In.IsValid() || !In->TryGetArrayField(Name, Numbers) || !Numbers || Numbers->Num() != 3)
		{
			return false;
		}
		Out = FVector((*Numbers)[0]->AsNumber(), (*Numbers)[1]->AsNumber(), (*Numbers)[2]->AsNumber());
		return true;
	}

	FLinearColor ColourOf(const FVector& Three)
	{
		return FLinearColor(static_cast<float>(Three.X), static_cast<float>(Three.Y), static_cast<float>(Three.Z));
	}

	/** Gives the level's moon and sky one night's strength and colour. */
	void Light(UWorld& World, const FNight& Night)
	{
		for (TActorIterator<ADirectionalLight> Moon(&World); Moon; ++Moon)
		{
			Moon->GetLightComponent()->SetIntensity(Night.Moon);
			Moon->GetLightComponent()->SetLightColor(Night.MoonColour);
		}
		for (TActorIterator<ASkyLight> Sky(&World); Sky; ++Sky)
		{
			Sky->GetLightComponent()->SetIntensity(Night.Sky);
			Sky->GetLightComponent()->SetLightColor(Night.SkyColour);
		}
		UE_LOG(LogCataclysm, Display, TEXT("VILLAGE SMALL NIGHT: %s: the moon %.3f of colour (%.2f, %.2f, %.2f), the sky %.2f of colour (%.2f, %.2f, %.2f)"), *Night.Name, Night.Moon,
			   Night.MoonColour.R, Night.MoonColour.G, Night.MoonColour.B, Night.Sky, Night.SkyColour.R, Night.SkyColour.G, Night.SkyColour.B);
	}

	/** Stands every row of the list in the world and notes its pictures. False, with the reason logged, when the list is not right. */
	bool Stand(FSmall& Small, UWorld& World)
	{
		FString Text;
		TSharedPtr<FJsonObject> Told;
		if (!FFileHelper::LoadFileToString(Text, *Small.List) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Told) || !Told.IsValid())
		{
			UE_LOG(LogCataclysm, Error, TEXT("VILLAGE SMALL: %s is not there or is not a list. tools/generate_village_small.py writes it."), *Small.List);
			return false;
		}
		// THE MOON GOES WHERE THE VILLAGE'S GOES, and the level's own fog stands back; each night's strength and colour comes from the list.
		ACataclysmVillageGround::SetTheNight(&World, 1.0f);
		int32 Moons = 0, Skies = 0, Taken = 0, Airs = 0, Fogs = 0;
		for (TActorIterator<ADirectionalLight> Moon(&World); Moon; ++Moon)
		{
			++Moons;
		}
		for (TActorIterator<ASkyLight> Sky(&World); Sky; ++Sky)
		{
			++Skies;
			Taken += Sky->GetLightComponent()->bRealTimeCapture ? 1 : 0;
		}
		for (TActorIterator<ASkyAtmosphere> Air(&World); Air; ++Air)
		{
			++Airs;
		}
		for (TActorIterator<AExponentialHeightFog> Fog(&World); Fog; ++Fog)
		{
			++Fogs;
		}
		UE_LOG(LogCataclysm, Display, TEXT("VILLAGE SMALL: the level holds %d lights that fall from one side, %d lights of the sky (%d of them a picture of the sky taken "
										   "as the game runs), %d skies of air that the moon lights, and %d fogs of its own, which stand back"), Moons, Skies, Taken, Airs, Fogs);
		const TArray<TSharedPtr<FJsonValue>>* Nights = nullptr;
		if (Told->TryGetArrayField(TEXT("lights"), Nights) && Nights)
		{
			for (const TSharedPtr<FJsonValue>& NightValue : *Nights)
			{
				const TSharedPtr<FJsonObject> One = NightValue->AsObject();
				FNight Night;
				FVector MoonColour, SkyColour;
				if (!PlaceOf(One, TEXT("moon_colour"), MoonColour) || !PlaceOf(One, TEXT("sky_colour"), SkyColour))
				{
					UE_LOG(LogCataclysm, Error, TEXT("VILLAGE SMALL: a night of the list has no colour for its moon or its sky"));
					return false;
				}
				Night.Name = One->GetStringField(TEXT("name"));
				Night.Moon = static_cast<float>(One->GetNumberField(TEXT("moon")));
				Night.Sky = static_cast<float>(One->GetNumberField(TEXT("sky")));
				Night.MoonColour = ColourOf(MoonColour);
				Night.SkyColour = ColourOf(SkyColour);
				Small.Nights.Add(Night);
			}
		}
		FVector Carries;
		if (Small.Nights.IsEmpty() || Moons != 1 || Skies != 1 || !PlaceOf(Told, TEXT("carries"), Carries))
		{
			UE_LOG(LogCataclysm, Error, TEXT("VILLAGE SMALL: the list names %d nights and the level holds %d moons and %d skies' lights; one of each is needed, and how far the "
											 "block under a row reaches"), Small.Nights.Num(), Moons, Skies);
			return false;
		}
		UStaticMesh* Block = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		const FRotator Turn(0.0, Told->GetNumberField(TEXT("turn")), 0.0);
		const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
		if (!Told->TryGetArrayField(TEXT("rows"), Rows) || !Rows)
		{
			UE_LOG(LogCataclysm, Error, TEXT("VILLAGE SMALL: the list names no rows"));
			return false;
		}
		bool bGood = true;
		FActorSpawnParameters How;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		for (const TSharedPtr<FJsonValue>& RowValue : *Rows)
		{
			const TSharedPtr<FJsonObject> Row = RowValue->AsObject();
			FVector At;
			if (!PlaceOf(Row, TEXT("at"), At))
			{
				UE_LOG(LogCataclysm, Error, TEXT("VILLAGE SMALL: a row has no place"));
				return false;
			}
			const FString RowName = Row->GetStringField(TEXT("name"));
			// WHAT CARRIES THE BODY: an unseen block whose top is the row's ground. The engine's cube is 1 m a side.
			AStaticMeshActor* Under = Block ? World.SpawnActor<AStaticMeshActor>(At - FVector(0.0, 0.0, Carries.Z), FRotator::ZeroRotator, How) : nullptr;
			if (!Under)
			{
				UE_LOG(LogCataclysm, Error, TEXT("VILLAGE SMALL: nothing carries the row %s: the engine's cube is not there"), *RowName);
				return false;
			}
			Under->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			Under->GetStaticMeshComponent()->SetStaticMesh(Block);
			Under->SetActorScale3D(Carries / 50.0);
			Under->GetStaticMeshComponent()->SetVisibility(false);
			Under->GetStaticMeshComponent()->SetCastShadow(false);
			Under->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
			const TArray<TSharedPtr<FJsonValue>>* Models = nullptr;
			if (Row->TryGetArrayField(TEXT("models"), Models) && Models)
			{
				for (const TSharedPtr<FJsonValue>& ModelValue : *Models)
				{
					const TSharedPtr<FJsonObject> Model = ModelValue->AsObject();
					const FString MeshPath = Model->GetStringField(TEXT("mesh"));
					const FString LookPath = Model->GetStringField(TEXT("look"));
					UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *MeshPath);
					UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, *LookPath);
					if (!Mesh || !Look)
					{
						UE_LOG(LogCataclysm, Error, TEXT("VILLAGE SMALL: %s of the row %s is MISSING, AND LEFT OUT: %s"), Mesh ? *LookPath : *MeshPath, *RowName,
							   TEXT("tools/generate_village_small.py makes it"));
						bGood = false;
						continue;
					}
					AStaticMeshActor* Stood = World.SpawnActor<AStaticMeshActor>(At, Turn, How);
					if (!Stood)
					{
						continue;
					}
					UStaticMeshComponent* Shown = Stood->GetStaticMeshComponent();
					Shown->SetMobility(EComponentMobility::Movable);
					Shown->SetStaticMesh(Mesh);
					Shown->SetMaterial(0, Look);
					Shown->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					bool bShadow = true;
					Model->TryGetBoolField(TEXT("shadow"), bShadow);
					Shown->SetCastShadow(bShadow);
					++Small.Models;
				}
			}
			const TSharedPtr<FJsonObject>* Lamp = nullptr;
			FVector LampAt;
			if (Row->TryGetObjectField(TEXT("lamp"), Lamp) && Lamp && PlaceOf(*Lamp, TEXT("at"), LampAt))
			{
				FVector Colour(1.0, 0.56, 0.22);
				PlaceOf(*Lamp, TEXT("colour"), Colour);
				if (APointLight* Lit = World.SpawnActor<APointLight>(LampAt, FRotator::ZeroRotator, How))
				{
					if (UPointLightComponent* Flame = Cast<UPointLightComponent>(Lit->GetLightComponent()))
					{
						Flame->SetMobility(EComponentMobility::Movable);
						// NOT AS A BARE FLAME FALLS OFF: by its own curve, so that it ends where the order says and not far beyond.
						Flame->bUseInverseSquaredFalloff = false;
						Flame->SetLightFalloffExponent(static_cast<float>((*Lamp)->GetNumberField(TEXT("exponent"))));
						Flame->SetAttenuationRadius(static_cast<float>((*Lamp)->GetNumberField(TEXT("reach"))));
						Flame->SetIntensity(static_cast<float>((*Lamp)->GetNumberField(TEXT("strength"))));
						Flame->SetLightColor(ColourOf(Colour));
						Flame->SetSourceRadius(static_cast<float>((*Lamp)->GetNumberField(TEXT("source"))));
						// THE BARS' SHADES ARE PAINTED INTO THE LIGHT ITSELF, soft and wider the farther out, as a flame that has a size
						// throws them. A shadow of this project's kind has one hardness at every distance, whatever size its light has, so
						// the lamp casts none.
						UMaterialInterface* Bars = LoadObject<UMaterialInterface>(nullptr, *(*Lamp)->GetStringField(TEXT("function")));
						if (!Bars)
						{
							UE_LOG(LogCataclysm, Error, TEXT("VILLAGE SMALL: the lamp's bars are MISSING, AND LEFT OUT: tools/generate_village_small.py makes them"));
							bGood = false;
						}
						Flame->SetLightFunctionMaterial(Bars);
						Flame->SetCastShadows(false);
						Flame->MarkRenderStateDirty();
					}
				}
			}
			const TArray<TSharedPtr<FJsonValue>>* Views = nullptr;
			if (Row->TryGetArrayField(TEXT("views"), Views) && Views)
			{
				for (const TSharedPtr<FJsonValue>& ViewValue : *Views)
				{
					const TSharedPtr<FJsonObject> View = ViewValue->AsObject();
					FShot Shot;
					Shot.Name = View->GetStringField(TEXT("name"));
					Shot.bFromThePlayer = PlaceOf(View, TEXT("body"), Shot.Body);
					if (!Shot.bFromThePlayer && !(PlaceOf(View, TEXT("eye"), Shot.Eye) && PlaceOf(View, TEXT("at"), Shot.At) && View->TryGetNumberField(TEXT("wide"), Shot.Wide)))
					{
						UE_LOG(LogCataclysm, Error, TEXT("VILLAGE SMALL: the picture %s says neither where the body stands nor from where it is taken"), *Shot.Name);
						return false;
					}
					Small.Shots.Add(Shot);
				}
			}
		}
		UE_LOG(LogCataclysm, Display, TEXT("VILLAGE SMALL: %d rows stand with %d models, each on a block that carries; %d pictures are to be taken, in %d nights each"), Rows->Num(),
			   Small.Models, Small.Shots.Num(), Small.Nights.Num());
		return bGood && !Small.Shots.IsEmpty();
	}

	void Stage(FSmall& Small, UWorld& World, APlayerController& Controller, APawn& Body, const FShot& Shot)
	{
		if (Shot.bFromThePlayer)
		{
			// SET DOWN A LITTLE ABOVE THE ROW'S GROUND, on which it then stands as it stands on any floor.
			if (const ACharacter* Walker = Cast<ACharacter>(&Body))
			{
				Walker->GetCharacterMovement()->StopMovementImmediately();
			}
			Body.TeleportTo(Shot.Body + FVector(0.0, 0.0, Body.GetSimpleCollisionHalfHeight() + 2.0), FRotator::ZeroRotator, /*bIsATest=*/false, /*bNoCheck=*/true);
			Controller.SetViewTarget(&Body);
			return;
		}
		const FRotator Looks = (Shot.At - Shot.Eye).Rotation();
		if (!Small.Camera.IsValid())
		{
			Small.Camera = World.SpawnActor<ACameraActor>(Shot.Eye, Looks);
		}
		if (ACameraActor* Camera = Small.Camera.Get())
		{
			Camera->SetActorLocationAndRotation(Shot.Eye, Looks);
			// AS HIGH A VIEW AS THE DRAWING'S on the game's wider picture: the script cuts the drawing's part out of its middle.
			const FIntPoint Size = GEngine->GameViewport->Viewport->GetSizeXY();
			const double High = FMath::Tan(FMath::DegreesToRadians(Shot.Wide / 2.0)) * DrawnHigh / DrawnWide;
			Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
			Camera->GetCameraComponent()->SetFieldOfView(static_cast<float>(2.0 * FMath::RadiansToDegrees(FMath::Atan(High * Size.X / FMath::Max(Size.Y, 1)))));
			Controller.SetViewTarget(Camera);
		}
	}

	/** One frame. False when it is over, well or badly. */
	bool StepOn(FSmall& Small, bool& bFailed)
	{
		UWorld* World = Small.World.Get();
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		APawn* Body = Controller ? Controller->GetPawn() : nullptr;
		if (!World || !Body)
		{
			if (!World || FPlatformTime::Seconds() - Small.Began > 180.0)
			{
				UE_LOG(LogCataclysm, Error, TEXT("VILLAGE SMALL: no player came into the level; start it on the sandbox level, L_Sandbox"));
				bFailed = true;
				return false;
			}
			return true;
		}
		if (!GEngine || !GEngine->GameViewport || !GEngine->GameViewport->Viewport)
		{
			UE_LOG(LogCataclysm, Error, TEXT("VILLAGE SMALL: the game has no view to take a picture of"));
			bFailed = true;
			return false;
		}
		if (AHUD* const Painted = Controller->GetHUD())
		{
			Painted->bShowHUD = false;
		}
		if (!Small.bStands)
		{
			if (!World->GetMapName().Contains(TEXT("L_Sandbox")) || !Stand(Small, *World))
			{
				UE_LOG(LogCataclysm, Error, TEXT("VILLAGE SMALL: the small scene does not stand; it stands only in the sandbox level, L_Sandbox"));
				bFailed = true;
				return false;
			}
			Small.bStands = true;
			Small.Frame = 0;
			return true;
		}
		if (!Small.Shots.IsValidIndex(Small.Shot))
		{
			return false;
		}
		const FShot& Shot = Small.Shots[Small.Shot];
		const FNight& Night = Small.Nights[Small.Night];
		if (Small.Frame == 0)
		{
			if (Small.Night == 0)
			{
				Stage(Small, *World, *Controller, *Body, Shot);
				// NOTHING OF THE FRAMES BEFORE THE JUMP stays in the picture.
				if (Controller->PlayerCameraManager)
				{
					Controller->PlayerCameraManager->SetGameCameraCutThisFrame();
				}
			}
			Light(*World, Night);
			Small.Asked.Reset();
		}
		++Small.Frame;
		if (Small.Asked.IsEmpty())
		{
			if (Small.Frame < (Small.Night == 0 ? FramesBefore : FramesAfterANight) || ShadersLeft())
			{
				return true;
			}
			if (Shot.bFromThePlayer)
			{
				// THE PICTURE SHOWS THE PLACE IT IS NAMED FOR only when the body stands where it was put.
				const FVector Off = Body->GetActorLocation() - FVector(0.0, 0.0, Body->GetSimpleCollisionHalfHeight()) - Shot.Body;
				if (Off.Size() > BodyMayBeOff)
				{
					UE_LOG(LogCataclysm, Error, TEXT("VILLAGE SMALL VIEW: %s is NOT TAKEN: the body stands (%.1f, %.1f, %.1f) cm from where it was put"), *Shot.Name, Off.X, Off.Y,
						   Off.Z);
					bFailed = true;
					return false;
				}
			}
			Small.Asked = Small.Folder / (Shot.Name + TEXT("_") + Night.Name + TEXT(".png"));
			Small.AskedFor = 0;
			Small.AskedSize = -1;
			Small.AskedRests = 0;
			IFileManager::Get().Delete(*Small.Asked, /*RequireExists=*/false, /*EvenReadOnly=*/true, /*Quiet=*/true);
			FScreenshotRequest::RequestScreenshot(Small.Asked, /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
			return true;
		}
		// THE FILE IS WRITTEN BESIDE THE GAME: it is whole when it has stopped growing.
		const int64 Size = IFileManager::Get().FileSize(*Small.Asked);
		Small.AskedRests = Size > 0 && Size == Small.AskedSize ? Small.AskedRests + 1 : 0;
		Small.AskedSize = Size;
		if (Small.AskedRests >= FramesAFileRests)
		{
			const FVector Eye = Controller->PlayerCameraManager ? Controller->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
			const FVector Feet = Body->GetActorLocation() - FVector(0.0, 0.0, Body->GetSimpleCollisionHalfHeight());
			UE_LOG(LogCataclysm, Display, TEXT("VILLAGE SMALL VIEW: %s in the night %s is taken from (%.0f, %.0f, %.0f), %s; the body's feet at (%.0f, %.0f, %.1f)"), *Shot.Name,
				   *Night.Name, Eye.X, Eye.Y, Eye.Z, Shot.bFromThePlayer ? TEXT("the player's own camera") : TEXT("a camera of its own"), Feet.X, Feet.Y, Feet.Z);
			++Small.Pictures;
			Small.Frame = 0;
			if (++Small.Night >= Small.Nights.Num())
			{
				Small.Night = 0;
				++Small.Shot;
			}
			return true;
		}
		if (++Small.AskedFor > MostFramesForAFile)
		{
			UE_LOG(LogCataclysm, Error, TEXT("VILLAGE SMALL: the picture %s was never written"), *Small.Asked);
			bFailed = true;
			return false;
		}
		return true;
	}

	void Begin(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		if (!World || !World->IsGameWorld() || Args.Num() != 2)
		{
			Ar.Log(TEXT("Cataclysm.VillageSmall <folder> <list>, in a running game. Nothing was started."));
			return;
		}
		const TSharedRef<FSmall> Small = MakeShared<FSmall>();
		Small->World = World;
		Small->Folder = Args[0];
		Small->List = Args[1];
		Small->Began = FPlatformTime::Seconds();
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Small](float)
		{
			bool bFailed = false;
			if (StepOn(*Small, bFailed))
			{
				return true;
			}
			UE_LOG(LogCataclysm, Display, TEXT("VILLAGE SMALL: ended with %d pictures of %d%s"), Small->Pictures, Small->Shots.Num() * Small->Nights.Num(),
				   bFailed ? TEXT(", and NOT as it should") : TEXT(""));
			FPlatformMisc::RequestExit(/*Force=*/false);
			return false;
		}));
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmVillageSmallCommand(
	TEXT("Cataclysm.VillageSmall"),
	TEXT("DEVELOPMENT ONLY. Stand the small scene of Death's village in the sandbox, take a picture of each row from near and from the "
		 "player's camera in every night of the list, and quit the game: Cataclysm.VillageSmall <folder> <list>. "
		 "tools/generate_village_small.py writes the list."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar) { CataclysmVillageSmall::Begin(Args, World, Ar); }));

#endif // !UE_BUILD_SHIPPING
