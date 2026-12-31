// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Cataclysm.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "ConvexVolume.h"
#include "Dungeon/CataclysmVillageFile.h"
#include "Dungeon/CataclysmVillageGround.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformMisc.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "SceneView.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * THE FILM AND THE MEASURES OF DEATH'S VILLAGE: `Cataclysm.VillageFilm <folder> [seed]` in the sandbox, for a machine turn
 * (`-RenderOffscreen -nosound`, 2560 by 1080). It raises the floor as `Cataclysm.DeathVillage` does and then, by itself:
 *
 * 1. THE LIGHT. From the game's camera over the open place it reads its own picture and makes the moon and the sky stronger or
 *    weaker until the floor where the moon falls is 60 to 72 of 255. "VILLAGE LIGHT" says each try and the scale it ended with.
 * 2. THE PICTURES. The whole floor from where the drawing of December looks, and seven places from the game's camera; twelve
 *    stand-ins for enemies in the open place. "VILLAGE VIEW" says for each how many triangles stand in the view and how light
 *    its floor is: where the moon falls (three points in four are darker) and at its darkest (one in twenty is darker).
 * 3. THE WALK. Twenty seconds along the road into the churchyard, a picture every second frame of sixty a second.
 * 4. THE COST. In the view with the most triangles: everything, then without the mist, without tufts and stones, without the
 *    pieces; then the walk again with no pictures taken. "VILLAGE COST" and "VILLAGE MEMORY". `Cataclysm.IslandCost` says the
 *    lava islands' in the same words, and `Cataclysm.SayMemory` their memory.
 *
 * THE FLOOR'S LIGHTNESS IS READ at points of walked ground that nothing stands on, 1.8 m from every piece and 4 m from a tree,
 * so a roof or a crown between the camera and the floor is not counted as floor. It ends the game. Not in a shipped game.
 */
namespace CataclysmVillageFilm
{
	constexpr int32 GameFramesASecond = 60;

	/** Frames a view is left alone before its picture, and the most a picture's file is waited for. */
	constexpr int32 FramesBefore = 90;
	constexpr int32 MostFramesForAFile = 1800;

	/** A file is whole when its size has stayed the same for so many frames. */
	constexpr int32 FramesAFileRests = 12;

	/** The floor where the moon falls is to be this light, of 255, and nowhere darker than the last. The order of 2026-12-30. */
	constexpr float LitFrom = 60.0f;
	constexpr float LitTo = 72.0f;
	constexpr float LitWanted = 66.0f;
	constexpr float NeverUnder = 40.0f;
	constexpr int32 MostTries = 8;

	constexpr float WalkSeconds = 20.0f;
	constexpr int32 StandIns = 12;

	/** The cost: frames each way of showing, and how many of the first are not counted. */
	constexpr int32 CostFrames = 360;
	constexpr int32 CostFramesNotCounted = 120;

	/** The whole village is looked at from so far, along this line, at a point so high over the walked ground: `village_draw`. */
	constexpr double WholeFromCm = 9940.0;
	constexpr double WholeAtCm = 420.0;
	const FVector WholeFrom(-0.8849, -0.0975, 0.4555);

	struct FView
	{
		const TCHAR* Name;
		bool bFromAbove;
	};
	const FView Views[] = {{TEXT("whole"), true}, {TEXT("gate"), false}, {TEXT("graves"), false}, {TEXT("court"), false},
						   {TEXT("gallows"), false}, {TEXT("makers"), false}, {TEXT("belt"), false}, {TEXT("place"), false}};
	const TCHAR* const Ways[] = {TEXT("everything"), TEXT("without the mist"), TEXT("without tufts and stones"), TEXT("without the pieces")};

	enum class EPhase : uint8
	{
		Raise,
		Light,
		Stills,
		Walk,
		Cost,
		CostWalk,
	};

	/** What a picture shows of the floor. */
	struct FSeen
	{
		float Lit = 0.0f;
		float Middle = 0.0f;
		float Dark = 0.0f;
		int32 Points = 0;
	};

	struct FFilm
	{
		TWeakObjectPtr<UWorld> World;
		FString Folder;
		FString Seed;
		EPhase Phase = EPhase::Raise;
		int32 Frame = 0;
		int32 View = 0;
		int32 Try = 0;
		/** Every try of the light that had enough points to say: the scale (X) and what the floor was where the moon falls (Y). */
		TArray<FVector2f> Tried;
		int32 Pictures = 0;
		double Began = 0.0;

		/** The picture asked for and not yet read: its file, since when, its size when last looked at and for how long. */
		FString Asked;
		int32 AskedFor = 0;
		int64 AskedSize = -1;
		int32 AskedRests = 0;

		/** Where on that picture walked ground lies that nothing stands on, each from 0 to 1, and the triangles in its view. */
		TArray<FVector2D> Marks;
		int64 Triangles = 0;

		TWeakObjectPtr<ACameraActor> Above;
		TArray<TWeakObjectPtr<AActor>> Stood;

		/** The game's view with the most triangles. */
		int32 Fullest = INDEX_NONE;
		int64 FullestTriangles = 0;

		/** The walk: its places, the next of them, and for how many frames the player has not moved. */
		TArray<FVector> Way;
		int32 Next = 0;
		FVector Last = FVector::ZeroVector;
		int32 Stuck = 0;
		double Walked = 0.0;

		TArray<float> FrameMs;
		TArray<float> CardMs;
		TArray<float> GameMs;
	};

	void SetControl(const TCHAR* Name, const TCHAR* Value)
	{
		if (IConsoleVariable* Control = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Control->Set(Value, ECVF_SetByConsole);
			return;
		}
		UE_LOG(LogCataclysm, Error, TEXT("VILLAGE FILM: there is no console variable %s"), Name);
	}

	bool ShadersLeft()
	{
#if WITH_EDITOR
		return GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#else
		return false;
#endif
	}

	/** The part of a sorted row below which `Share` of it lies. */
	float PartOf(const TArray<float>& Sorted, float Share)
	{
		return Sorted.IsEmpty() ? 0.0f : Sorted[FMath::Clamp(FMath::FloorToInt32(Share * Sorted.Num()), 0, Sorted.Num() - 1)];
	}

	float MeanOf(const TArray<float>& Values)
	{
		double Sum = 0.0;
		for (const float Value : Values)
		{
			Sum += Value;
		}
		return Values.IsEmpty() ? 0.0f : static_cast<float>(Sum / Values.Num());
	}

	/** The camera as the picture is drawn: its matrix, the picture's size and where the eye is. False without a view. */
	bool ViewOf(const APlayerController& Controller, FMatrix& Whole, FIntPoint& Size, FVector& Eye)
	{
		if (!Controller.PlayerCameraManager || !GEngine || !GEngine->GameViewport || !GEngine->GameViewport->Viewport)
		{
			return false;
		}
		Size = GEngine->GameViewport->Viewport->GetSizeXY();
		if (Size.X < 1 || Size.Y < 1)
		{
			return false;
		}
		// THE WIDTH OF THE VIEW IS KEPT and its height follows the picture's shape, as the game draws it.
		FMinimalViewInfo View = Controller.PlayerCameraManager->GetCameraCacheView();
		View.bConstrainAspectRatio = false;
		View.AspectRatio = static_cast<float>(Size.X) / Size.Y;
		FMatrix Looks;
		FMatrix Projects;
		UGameplayStatics::GetViewProjectionMatrix(View, Looks, Projects, Whole);
		Eye = View.Location;
		return true;
	}

	/** Marks where the picture shows walked ground with nothing on it, round `MiddleM`. */
	void MarkTheFloor(FFilm& Film, const ACataclysmVillageGround& Village, const FMatrix& Whole, const FIntPoint& Size, const FVector2D& MiddleM)
	{
		const FCataclysmVillageFile& File = Village.GetFile();
		Film.Marks.Reset();
		struct FKept
		{
			FVector2D AtM;
			double ClearM;
		};
		TArray<FKept> Near;
		for (const FCataclysmVillagePiece& Piece : File.Pieces)
		{
			const FVector2D At(Piece.PlaceM.X, Piece.PlaceM.Y);
			if (FVector2D::Distance(At, MiddleM) < 30.0)
			{
				Near.Add({At, File.Names[Piece.Name].StartsWith(TEXT("tree")) ? 4.0 : 1.8});
			}
		}
		const TArray<FTransform> Blocks = ACataclysmVillageGround::StopBlocksOf(File);
		for (double X = MiddleM.X - 14.0; X <= MiddleM.X + 14.0; X += 0.5)
		{
			for (double Y = MiddleM.Y - 20.0; Y <= MiddleM.Y + 20.0; Y += 0.5)
			{
				const FVector2D At(X, Y);
				// The player stands in the middle of the picture.
				if (!File.IsWalkedAt(At) || File.IsBuiltAt(At) || FVector2D::Distance(At, MiddleM) < 1.5
					|| Near.ContainsByPredicate([&At](const FKept& Each) { return FVector2D::Distance(At, Each.AtM) < Each.ClearM; }))
				{
					continue;
				}
				const FVector Local(X * 100.0, Y * 100.0, 50.0);
				if (Blocks.ContainsByPredicate([&Local](const FTransform& Block)
					{
						const FVector In = Block.InverseTransformPosition(Local);
						const FVector Half = FVector(50.0) + FVector(50.0) / Block.GetScale3D();
						return FMath::Abs(In.X) < Half.X && FMath::Abs(In.Y) < Half.Y;
					}))
				{
					continue;
				}
				FVector2D On;
				if (FSceneView::ProjectWorldToScreen(Village.WorldOf(At), FIntRect(0, 0, Size.X, Size.Y), Whole, On) && On.X > 0.02 * Size.X
					&& On.X < 0.98 * Size.X && On.Y > 0.02 * Size.Y && On.Y < 0.98 * Size.Y)
				{
					Film.Marks.Add(FVector2D(On.X / Size.X, On.Y / Size.Y));
				}
			}
		}
	}

	/** Reads a picture's file and says how light the marked floor is. False while the file cannot be read. */
	bool ReadSeen(const FString& Path, const TArray<FVector2D>& Marks, FSeen& Out)
	{
		FImage Image;
		if (!FImageUtils::LoadImage(*Path, Image) || Image.Format != ERawImageFormat::BGRA8 || Image.SizeX < 3 || Image.SizeY < 3)
		{
			return false;
		}
		const FColor* const Points = reinterpret_cast<const FColor*>(Image.RawData.GetData());
		TArray<float> Light;
		Light.Reserve(Marks.Num());
		for (const FVector2D& Mark : Marks)
		{
			// THREE POINTS EACH WAY, so that one grain of the picture does not speak for the floor.
			const int32 X = FMath::Clamp(FMath::RoundToInt32(Mark.X * Image.SizeX), 1, Image.SizeX - 2);
			const int32 Y = FMath::Clamp(FMath::RoundToInt32(Mark.Y * Image.SizeY), 1, Image.SizeY - 2);
			float Sum = 0.0f;
			for (int32 Down = -1; Down <= 1; ++Down)
			{
				for (int32 Across = -1; Across <= 1; ++Across)
				{
					const FColor& Point = Points[(Y + Down) * Image.SizeX + X + Across];
					Sum += 0.2126f * Point.R + 0.7152f * Point.G + 0.0722f * Point.B;
				}
			}
			Light.Add(Sum / 9.0f);
		}
		Light.Sort();
		Out.Points = Light.Num();
		Out.Lit = PartOf(Light, 0.75f);
		Out.Middle = PartOf(Light, 0.5f);
		Out.Dark = PartOf(Light, 0.05f);
		return true;
	}

	/** Twelve bodies of a man's size in the open place, where enemies would stand. */
	void StandThemIn(FFilm& Film, UWorld& World, const ACataclysmVillageGround& Village, const FVector2D& MiddleM)
	{
		UStaticMesh* Body = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		if (!Body)
		{
			UE_LOG(LogCataclysm, Error, TEXT("VILLAGE FILM: the engine's cylinder is missing, so nobody stands in the open place"));
			return;
		}
		const FCataclysmVillageFile& File = Village.GetFile();
		for (int32 Place = 0; Place < 200 && Film.Stood.Num() < StandIns; ++Place)
		{
			// Round the middle, each a little farther out and a good part of a turn on: 2.5 to 7 m.
			const double Turn = Place * 2.39996;
			const double Out = 2.5 + 0.4 * Place;
			const FVector2D At = MiddleM + FVector2D(FMath::Cos(Turn), FMath::Sin(Turn)) * FMath::Min(Out, 7.0);
			if (!File.IsWalkedAt(At) || File.IsBuiltAt(At))
			{
				continue;
			}
			AStaticMeshActor* One = World.SpawnActor<AStaticMeshActor>(Village.WorldOf(At, 90.0), FRotator::ZeroRotator);
			if (!One)
			{
				continue;
			}
			UStaticMeshComponent* Shape = One->GetStaticMeshComponent();
			Shape->SetMobility(EComponentMobility::Movable);
			Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Shape->SetStaticMesh(Body);
			Shape->SetWorldScale3D(FVector(0.6, 0.6, 1.8));
			if (UMaterialInstanceDynamic* Look = Plain ? UMaterialInstanceDynamic::Create(Plain, One) : nullptr)
			{
				// A body's tone: leather and dried blood.
				Look->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.18f, 0.10f, 0.09f));
				Shape->SetMaterial(0, Look);
			}
			Film.Stood.Add(One);
		}
	}

	void SendThemAway(FFilm& Film)
	{
		for (const TWeakObjectPtr<AActor>& One : Film.Stood)
		{
			if (One.IsValid())
			{
				One->Destroy();
			}
		}
		Film.Stood.Reset();
	}

	/** Sets the camera for a view: the player at its place, or the camera above the whole village. */
	void Stage(FFilm& Film, UWorld& World, const ACataclysmVillageGround& Village, APlayerController& Controller, APawn& Body, const FView& View,
			   const FVector2D& AtM)
	{
		if (!View.bFromAbove)
		{
			Body.TeleportTo(Village.WorldOf(AtM, 110.0), FRotator::ZeroRotator, /*bIsATest=*/false, /*bNoCheck=*/true);
			Controller.SetViewTarget(&Body);
			return;
		}
		const FVector Looked = Village.WorldOf(AtM, WholeAtCm);
		const FVector From = Looked + WholeFrom.GetSafeNormal() * WholeFromCm;
		if (!Film.Above.IsValid())
		{
			Film.Above = World.SpawnActor<ACameraActor>(From, (Looked - From).Rotation());
		}
		if (ACameraActor* Camera = Film.Above.Get())
		{
			Camera->SetActorLocationAndRotation(From, (Looked - From).Rotation());
			// THE DRAWING IS 60 DEGREES WIDE AT 16 TO 9. As high a view on a wider picture is a wider one.
			const FIntPoint Size = GEngine->GameViewport->Viewport->GetSizeXY();
			const double High = FMath::Tan(FMath::DegreesToRadians(30.0)) * 9.0 / 16.0;
			Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
			Camera->GetCameraComponent()->SetFieldOfView(
				static_cast<float>(2.0 * FMath::RadiansToDegrees(FMath::Atan(High * Size.X / FMath::Max(Size.Y, 1)))));
			Controller.SetViewTarget(Camera);
		}
	}

	/**
	 * One frame of a still picture: the view is staged on the first, its picture asked for when it has stood, and then its file
	 * read. True when `Seen` is filled. `Film.Frame` counts the frames and the caller sets it back.
	 */
	bool Still(FFilm& Film, UWorld& World, const ACataclysmVillageGround& Village, APlayerController& Controller, APawn& Body, const FView& View,
			   const FString& Name, FSeen& Seen, bool& bFailed)
	{
		const FVector2D* AtM = Village.GetFile().Views.Find(View.Name);
		if (!AtM)
		{
			UE_LOG(LogCataclysm, Error, TEXT("VILLAGE FILM: the floor's file names no place \"%s\""), View.Name);
			bFailed = true;
			return false;
		}
		if (Film.Frame == 0)
		{
			Stage(Film, World, Village, Controller, Body, View, *AtM);
			Film.Asked.Reset();
		}
		if (Film.Asked.IsEmpty())
		{
			if (Film.Frame < FramesBefore || ShadersLeft())
			{
				return false;
			}
			FMatrix Whole;
			FIntPoint Size;
			FVector Eye;
			if (!ViewOf(Controller, Whole, Size, Eye))
			{
				UE_LOG(LogCataclysm, Error, TEXT("VILLAGE FILM: the game has no view to take a picture of"));
				bFailed = true;
				return false;
			}
			MarkTheFloor(Film, Village, Whole, Size, *AtM);
			FConvexVolume Frustum;
			GetViewFrustumBounds(Frustum, Whole, /*bUseNearPlane=*/false);
			Film.Triangles = Village.TrianglesIn(Frustum, Eye);
			Film.Asked = Film.Folder / Name + TEXT(".png");
			Film.AskedFor = 0;
			Film.AskedSize = -1;
			Film.AskedRests = 0;
			IFileManager::Get().Delete(*Film.Asked, /*RequireExists=*/false, /*EvenReadOnly=*/true, /*Quiet=*/true);
			FScreenshotRequest::RequestScreenshot(Film.Asked, /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
			++Film.Pictures;
			return false;
		}
		// THE FILE IS WRITTEN BESIDE THE GAME: it is whole when it has stopped growing.
		const int64 Size = IFileManager::Get().FileSize(*Film.Asked);
		Film.AskedRests = Size > 0 && Size == Film.AskedSize ? Film.AskedRests + 1 : 0;
		Film.AskedSize = Size;
		if (Film.AskedRests >= FramesAFileRests && ReadSeen(Film.Asked, Film.Marks, Seen))
		{
			Film.Asked.Reset();
			return true;
		}
		if (++Film.AskedFor > MostFramesForAFile)
		{
			UE_LOG(LogCataclysm, Error, TEXT("VILLAGE FILM: the picture %s was not written, or cannot be read"), *Film.Asked);
			bFailed = true;
		}
		return false;
	}

	/** The road from twenty seconds before the churchyard to six metres inside its gate. */
	void FindTheWay(FFilm& Film, const ACataclysmVillageGround& Village, const APawn& Body)
	{
		const FCataclysmVillageFile& File = Village.GetFile();
		Film.Way.Reset();
		const FVector2D* Ends = File.Views.Find(TEXT("walk_ends"));
		if (!Ends || File.RoadM.Num() < 2)
		{
			return;
		}
		int32 Last = 0;
		for (int32 Index = 1; Index < File.RoadM.Num(); ++Index)
		{
			Last = FVector2D::Distance(File.RoadM[Index], *Ends) < FVector2D::Distance(File.RoadM[Last], *Ends) ? Index : Last;
		}
		const float Speed = Body.GetMovementComponent() && Body.GetMovementComponent()->GetMaxSpeed() > 1.0f ? Body.GetMovementComponent()->GetMaxSpeed() : 600.0f;
		double LeftM = Speed * WalkSeconds / 100.0;
		int32 First = Last;
		while (First > 0 && LeftM > 0.0 && File.IsWalkedAt(File.RoadM[First - 1]))
		{
			LeftM -= FVector2D::Distance(File.RoadM[First], File.RoadM[First - 1]);
			--First;
		}
		for (int32 Index = First; Index <= Last; ++Index)
		{
			Film.Way.Add(Village.WorldOf(File.RoadM[Index]));
		}
		UE_LOG(LogCataclysm, Display, TEXT("VILLAGE FILM: the walk is %d places of the road, %.0f m, at %.1f m a second"), Film.Way.Num(),
			   Speed * WalkSeconds / 100.0 - LeftM, Speed / 100.0f);
	}

	/** Walks the player on. False when the way has ended, or the player has stood for two seconds. */
	bool WalkOn(FFilm& Film, APawn& Body)
	{
		const FVector At = Body.GetActorLocation();
		while (Film.Next < Film.Way.Num() && FVector::Dist2D(At, Film.Way[Film.Next]) < 80.0)
		{
			++Film.Next;
		}
		if (Film.Next >= Film.Way.Num())
		{
			return false;
		}
		Film.Stuck = FVector::Dist2D(At, Film.Last) < 0.5 ? Film.Stuck + 1 : 0;
		Film.Last = At;
		if (Film.Stuck > 2 * GameFramesASecond)
		{
			UE_LOG(LogCataclysm, Error, TEXT("VILLAGE FILM: the player is stuck before place %d of %d of the walk, at %s"), Film.Next, Film.Way.Num(),
				   *At.ToCompactString());
			return false;
		}
		Body.AddMovementInput((Film.Way[Film.Next] - At).GetSafeNormal2D(), 1.0f, /*bForce=*/false);
		return true;
	}

	void BeginTheWalk(FFilm& Film, APlayerController& Controller, APawn& Body)
	{
		Controller.SetViewTarget(&Body);
		Body.TeleportTo(Film.Way[0] + FVector(0.0, 0.0, 110.0), FRotator::ZeroRotator, /*bIsATest=*/false, /*bNoCheck=*/true);
		Film.Next = 1;
		Film.Stuck = 0;
		Film.Walked = 0.0;
		Film.Last = FVector::ZeroVector;
	}

	/** One frame. Answers whether there is another. */
	bool StepOn(FFilm& Film)
	{
		UWorld* World = Film.World.Get();
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		APawn* Body = Controller ? Controller->GetPawn() : nullptr;
		if (!World || !Body)
		{
			if (!World || FPlatformTime::Seconds() - Film.Began > 180.0)
			{
				UE_LOG(LogCataclysm, Error, TEXT("VILLAGE FILM: no player came into the level; start it on the sandbox level, L_Sandbox"));
				return false;
			}
			return true;
		}
		if (AHUD* const Painted = Controller->GetHUD())
		{
			Painted->bShowHUD = false;
		}
		if (Film.Phase == EPhase::Raise)
		{
			UE_LOG(LogCataclysm, Display, TEXT("VILLAGE FILM: %s"), *ACataclysmVillageGround::Open(World, {Film.Seed, TEXT("yes")}));
			if (!ACataclysmVillageGround::InWorld(World))
			{
				UE_LOG(LogCataclysm, Error, TEXT("VILLAGE FILM: no village was raised"));
				return false;
			}
			Film.Phase = EPhase::Light;
			Film.Frame = 0;
			return true;
		}
		ACataclysmVillageGround* Village = ACataclysmVillageGround::InWorld(World);
		if (!Village)
		{
			UE_LOG(LogCataclysm, Error, TEXT("VILLAGE FILM: the village is gone"));
			return false;
		}
		bool bFailed = false;
		FSeen Seen;
		switch (Film.Phase)
		{
		case EPhase::Light:
		{
			// THE OPEN PLACE, before anybody stands in it.
			if (Still(Film, *World, *Village, *Controller, *Body, Views[UE_ARRAY_COUNT(Views) - 1], FString::Printf(TEXT("light_%d"), Film.Try), Seen, bFailed))
			{
				const float Scale = ACataclysmVillageGround::LightScale();
				const bool bRight = Seen.Lit >= LitFrom && Seen.Lit <= LitTo;
				UE_LOG(LogCataclysm, Display, TEXT("VILLAGE LIGHT: try %d, the moon and the sky %.3f times the code's: the floor is %.1f of 255 where the "
												   "moon falls, %.1f in the middle, %.1f at its darkest, at %d points%s"),
					   Film.Try + 1, Scale, Seen.Lit, Seen.Middle, Seen.Dark, Seen.Points,
					   Seen.Points < 50 ? TEXT(". TOO FEW POINTS TO SAY") : bRight ? TEXT(". That is as ordered.") : TEXT(""));
				Film.Frame = -1;
				if (Seen.Points >= 50)
				{
					Film.Tried.Add(FVector2f(Scale, Seen.Lit));
				}
				if (bRight || Seen.Points < 50 || ++Film.Try >= MostTries)
				{
					// THE BEST OF THE TRIES, not the last: the last may be the worse of two that lie on both sides of what was ordered.
					FVector2f Best(Scale, Seen.Lit);
					for (const FVector2f& One : Film.Tried)
					{
						if (FMath::Abs(One.Y - LitWanted) < FMath::Abs(Best.Y - LitWanted))
						{
							Best = One;
						}
					}
					if (Best.Y < LitFrom || Best.Y > LitTo)
					{
						UE_LOG(LogCataclysm, Error, TEXT("VILLAGE LIGHT: NOT REACHED. The floor is %.1f of 255 at %.3f times the code's light, the best of %d tries; %.0f to %.0f was ordered"),
							   Best.Y, Best.X, Film.Tried.Num(), LitFrom, LitTo);
					}
					if (!FMath::IsNearlyEqual(Best.X, Scale))
					{
						ACataclysmVillageGround::SetTheNight(World, Best.X);
					}
					UE_LOG(LogCataclysm, Display, TEXT("VILLAGE LIGHT: the pictures are taken at %.3f times the code's light, where the floor was %.1f: a moon of %.3f and a sky of %.2f"),
						   Best.X, Best.Y, ACataclysmVillageGround::MoonIntensity * Best.X, ACataclysmVillageGround::SkyIntensity * Best.X);
					Film.Phase = EPhase::Stills;
					Film.View = 0;
				}
				else
				{
					// BETWEEN TWO TRIES that lie on both sides of what was ordered, when there are such: the middle of the nearest two, as
					// factors. Else in proportion to the picture, and no steeper: the sky's light follows the moon here, so a steeper step
					// swings from one side to the other and back.
					const FVector2f* Under = nullptr;
					const FVector2f* Over = nullptr;
					for (const FVector2f& One : Film.Tried)
					{
						if (One.Y < LitWanted && (!Under || One.Y > Under->Y))
						{
							Under = &One;
						}
						if (One.Y >= LitWanted && (!Over || One.Y < Over->Y))
						{
							Over = &One;
						}
					}
					const float Next = Under && Over ? FMath::Sqrt(Under->X * Over->X) : Scale * FMath::Clamp(LitWanted / FMath::Max(Seen.Lit, 1.0f), 0.25f, 4.0f);
					UE_LOG(LogCataclysm, Display, TEXT("VILLAGE LIGHT: the next try is at %.3f times the code's light, %s"), Next,
						   Under && Over ? TEXT("between the two nearest tries on both sides") : TEXT("in proportion to the picture"));
					ACataclysmVillageGround::SetTheNight(World, Next);
				}
			}
			break;
		}
		case EPhase::Stills:
		{
			const FView& View = Views[Film.View];
			const bool bLast = Film.View == UE_ARRAY_COUNT(Views) - 1;
			if (Film.Frame == 0 && bLast)
			{
				if (const FVector2D* AtM = Village->GetFile().Views.Find(View.Name))
				{
					StandThemIn(Film, *World, *Village, *AtM);
				}
			}
			if (Still(Film, *World, *Village, *Controller, *Body, View, View.Name, Seen, bFailed))
			{
				if (View.bFromAbove)
				{
					UE_LOG(LogCataclysm, Display, TEXT("VILLAGE VIEW: %s: %lld triangles in the view, of %lld"), View.Name, Film.Triangles, Village->TriangleCount());
				}
				else
				{
					UE_LOG(LogCataclysm, Display, TEXT("VILLAGE VIEW: %s: %lld triangles in the view; the floor is %.1f of 255 where the moon falls, %.1f in "
													   "the middle, %.1f at its darkest, at %d points%s"),
						   View.Name, Film.Triangles, Seen.Lit, Seen.Middle, Seen.Dark, Seen.Points,
						   Seen.Points < 50 ? TEXT(" (too few to say)") : Seen.Dark < NeverUnder ? TEXT(". DARKER THAN 40") : TEXT(""));
					if (Film.Triangles > Film.FullestTriangles)
					{
						Film.FullestTriangles = Film.Triangles;
						Film.Fullest = Film.View;
					}
				}
				Film.Frame = -1;
				if (bLast)
				{
					FindTheWay(Film, *Village, *Body);
					Film.Phase = Film.Way.Num() > 1 ? EPhase::Walk : EPhase::Cost;
					if (Film.Way.Num() < 2)
					{
						UE_LOG(LogCataclysm, Error, TEXT("VILLAGE FILM: the floor has no road into the churchyard, so there is no walk"));
					}
				}
				else
				{
					++Film.View;
				}
			}
			break;
		}
		case EPhase::Walk:
		{
			if (Film.Frame == 0)
			{
				SendThemAway(Film);
				BeginTheWalk(Film, *Controller, *Body);
				// THE GAME'S TIME and not the machine's: every frame is a sixtieth, however long its picture takes to write.
				FApp::SetFixedDeltaTime(1.0 / GameFramesASecond);
				FApp::SetUseFixedTimeStep(true);
			}
			const int32 Since = Film.Frame - FramesBefore;
			if (Since >= 0)
			{
				if (Since % 2 == 0)
				{
					FScreenshotRequest::RequestScreenshot(Film.Folder / TEXT("walk") / FString::Printf(TEXT("%05d.png"), Since / 2), /*bInShowUI=*/false,
														  /*bAddFilenameSuffix=*/false);
					++Film.Pictures;
				}
				if (!WalkOn(Film, *Body) || Since >= FMath::RoundToInt32(WalkSeconds * GameFramesASecond))
				{
					UE_LOG(LogCataclysm, Display, TEXT("VILLAGE FILM: the walk ended after %.1f s, at place %d of %d"), static_cast<float>(Since) / GameFramesASecond,
						   Film.Next, Film.Way.Num());
					FApp::SetUseFixedTimeStep(false);
					Film.Phase = EPhase::Cost;
					Film.Frame = -1;
				}
			}
			break;
		}
		case EPhase::Cost:
		{
			constexpr int32 WayCount = UE_ARRAY_COUNT(Ways);
			const int32 Way = Film.Frame / CostFrames;
			const int32 At = Film.Frame % CostFrames;
			if (Film.Frame == 0)
			{
				SendThemAway(Film);
				const FView& View = Views[Film.Fullest != INDEX_NONE ? Film.Fullest : UE_ARRAY_COUNT(Views) - 1];
				if (const FVector2D* AtM = Village->GetFile().Views.Find(View.Name))
				{
					Stage(Film, *World, *Village, *Controller, *Body, View, *AtM);
				}
				SetControl(TEXT("r.VSync"), TEXT("0"));
				SetControl(TEXT("t.MaxFPS"), TEXT("0"));
				// THE TIMES ARE FILLED ONLY WHILE THE LINE THAT SHOWS THEM IS ON.
				GEngine->Exec(World, TEXT("stat unit"));
			}
			if (At == 0)
			{
				if (Way > 0)
				{
					UE_LOG(LogCataclysm, Display, TEXT("VILLAGE COST: the view with the most triangles (%s, %lld), %s: %.3f ms on the graphics card, %.3f ms "
													   "on the game thread, %.3f ms a frame, %d frames"),
						   Views[Film.Fullest != INDEX_NONE ? Film.Fullest : UE_ARRAY_COUNT(Views) - 1].Name, Film.FullestTriangles, Ways[Way - 1],
						   MeanOf(Film.CardMs), MeanOf(Film.GameMs), MeanOf(Film.FrameMs), Film.FrameMs.Num());
				}
				Film.FrameMs.Reset();
				Film.CardMs.Reset();
				Film.GameMs.Reset();
				Village->ShowMist(Way != 1 || Way >= WayCount);
				Village->ShowSown(Way != 2 || Way >= WayCount);
				Village->ShowPieces(Way != 3 || Way >= WayCount);
				if (Way >= WayCount)
				{
					const FPlatformMemoryStats Memory = FPlatformMemory::GetStats();
					UE_LOG(LogCataclysm, Display, TEXT("VILLAGE MEMORY: %.0f MB used, %.0f MB at most"), Memory.UsedPhysical / 1048576.0,
						   Memory.PeakUsedPhysical / 1048576.0);
					Film.Phase = Film.Way.Num() > 1 ? EPhase::CostWalk : EPhase::Raise;
					Film.Frame = -1;
					if (Film.Way.Num() < 2)
					{
						return false;
					}
					break;
				}
			}
			const FStatUnitData* Times = GEngine->GameViewport ? GEngine->GameViewport->GetStatUnitData() : nullptr;
			if (At >= CostFramesNotCounted && Times)
			{
				Film.FrameMs.Add(Times->RawFrameTime);
				Film.CardMs.Add(Times->RawGPUFrameTime[0]);
				Film.GameMs.Add(Times->RawGameThreadTime);
			}
			break;
		}
		case EPhase::CostWalk:
		{
			if (Film.Frame == 0)
			{
				BeginTheWalk(Film, *Controller, *Body);
			}
			bool bMore = true;
			if (Film.Frame >= FramesBefore)
			{
				Film.Walked += FApp::GetDeltaTime();
				bMore = WalkOn(Film, *Body) && Film.Walked < WalkSeconds;
				if (const FStatUnitData* Times = GEngine->GameViewport ? GEngine->GameViewport->GetStatUnitData() : nullptr)
				{
					Film.FrameMs.Add(Times->RawFrameTime);
					Film.CardMs.Add(Times->RawGPUFrameTime[0]);
					Film.GameMs.Add(Times->RawGameThreadTime);
				}
			}
			if (!bMore)
			{
				const float Mean = MeanOf(Film.FrameMs);
				const float Card = MeanOf(Film.CardMs);
				const float Game = MeanOf(Film.GameMs);
				Film.FrameMs.Sort();
				Film.CardMs.Sort();
				const FPlatformMemoryStats Memory = FPlatformMemory::GetStats();
				UE_LOG(LogCataclysm, Display, TEXT("VILLAGE COST: the walk, no pictures taken: %.3f ms a frame and %.3f for the slowest in a hundred; %.3f ms on "
												   "the graphics card and %.3f for the slowest in a hundred; %.3f ms on the game thread; %d frames in %.1f s"),
					   Mean, PartOf(Film.FrameMs, 0.99f), Card, PartOf(Film.CardMs, 0.99f), Game, Film.FrameMs.Num(), Film.Walked);
				UE_LOG(LogCataclysm, Display, TEXT("VILLAGE MEMORY: after the walk %.0f MB used, %.0f MB at most"), Memory.UsedPhysical / 1048576.0,
					   Memory.PeakUsedPhysical / 1048576.0);
				return false;
			}
			break;
		}
		default:
			return false;
		}
		++Film.Frame;
		return !bFailed;
	}

	void Begin(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		if (!World || Args.IsEmpty() || Args.Num() > 2 || (Args.Num() == 2 && !Args[1].IsNumeric()))
		{
			Ar.Log(TEXT("Cataclysm.VillageFilm <folder> [seed]. Nothing was started."));
			return;
		}
		const TSharedRef<FFilm> Film = MakeShared<FFilm>();
		Film->World = World;
		Film->Folder = Args[0];
		Film->Seed = Args.Num() == 2 ? Args[1] : TEXT("41");
		Film->Began = FPlatformTime::Seconds();
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Film](float)
		{
			if (StepOn(*Film))
			{
				return true;
			}
			UE_LOG(LogCataclysm, Display, TEXT("VILLAGE FILM: ended with %d pictures"), Film->Pictures);
			FPlatformMisc::RequestExit(/*Force=*/false);
			return false;
		}));
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmVillageFilmCommand(
	TEXT("Cataclysm.VillageFilm"),
	TEXT("DEVELOPMENT ONLY. Raise Death's village in the sandbox, find the light at which its floor is as light as ordered, take its "
		 "pictures, film a walk into the churchyard, say what it costs, and quit the game: Cataclysm.VillageFilm <folder> [seed]."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar) { CataclysmVillageFilm::Begin(Args, World, Ar); }));

static FAutoConsoleCommand GCataclysmSayMemoryCommand(
	TEXT("Cataclysm.SayMemory"),
	TEXT("DEVELOPMENT ONLY. Say in the log every five seconds how much memory the game uses, until it ends: Cataclysm.SayMemory."),
	FConsoleCommandDelegate::CreateStatic([]()
	{
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
		{
			const FPlatformMemoryStats Memory = FPlatformMemory::GetStats();
			UE_LOG(LogCataclysm, Display, TEXT("MEMORY: %.0f MB used, %.0f MB at most"), Memory.UsedPhysical / 1048576.0, Memory.PeakUsedPhysical / 1048576.0);
			return true;
		}), 5.0f);
	}));

#endif // !UE_BUILD_SHIPPING
