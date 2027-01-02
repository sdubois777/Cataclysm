// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Animation/AnimSequence.h"
#include "Animation/SkeletalMeshActor.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Cataclysm.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmOpenDungeon.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "Rendering/SkeletalMeshLODModel.h"
#include "Rendering/SkeletalMeshModel.h"
#include "ShaderCompiler.h"
#endif

/**
 * `Cataclysm.CommanderBodies <folder> <seed> <body+body...>`: DEVELOPMENT ONLY. Opens War's battlefield, stands bodies named by
 * their asset paths on free ground in its light, four in a row, each with the clip `Idle` of its pack, and takes pictures: a row
 * from the game's own camera, and each body near at the height of its eyes, from the front and from behind. Then it quits the game. The Siege Commander's
 * body is chosen from them. With a fourth word, `clip+clip...`, the first body shows each of those movements instead: a picture for each, the body six
 * times side by side from its first moment to its last, seen from before and a little aside; and `<body>.points.csv` and `<body>.bones.csv` in the folder say
 * where its skin and its bones are, for his coat is cut to them. IT THROWS AWAY THE RUN IN PROGRESS, so start the game with a `-UserDir` of its own.
 *
 * It has no automated test: it is a camera, and its pictures are its check.
 */
namespace CataclysmCommanderBodies
{
	constexpr double MostSecondsToAFloor = 180.0;
	constexpr int32 FramesBefore = 90;
	constexpr int32 FramesAfter = 5;
	constexpr int32 InARow = 4;
	constexpr double ApartCm = 220.0;
	/** The row stands this far before the player's place, up the screen. */
	constexpr double BeforeThePlayerCm = 120.0;
	constexpr double NearCm = 420.0;
	constexpr double EyesCm = 165.0;
	constexpr double MiddleOfABodyCm = 100.0;
	constexpr float NearDegrees = 32.0f;
	constexpr double NobodyNearCm = 1600.0;
	constexpr int32 MomentsOfAClip = 6;
	constexpr double MomentsApartCm = 230.0;
	constexpr double ClipSeenFromCm = 1250.0;
	constexpr float ClipDegrees = 60.0f;
	/** What he does is seen half from the side. */
	constexpr float ClipTurnedDegrees = 50.0f;

	struct FRun
	{
		TWeakObjectPtr<UWorld> World;
		FString Folder;
		FString Seed;
		TArray<FString> Bodies;
		TArray<FString> Clips;
		double Began = 0.0;
		bool bAsked = false;
		int32 View = 0;
		int32 Frame = 0;
		TArray<TWeakObjectPtr<ASkeletalMeshActor>> Standing;
		TWeakObjectPtr<ACameraActor> Camera;

		int32 Rows() const
		{
			return FMath::DivideAndRoundUp(Bodies.Num(), InARow);
		}

		/** The rows first, then two near pictures of each body. */
		int32 ViewCount() const
		{
			return ShowsClips() ? Clips.Num() : Rows() + 2 * Bodies.Num();
		}

		bool ShowsClips() const
		{
			return !Clips.IsEmpty();
		}

		bool IsARow() const
		{
			return !ShowsClips() && View < Rows();
		}

		int32 Body() const
		{
			return (View - Rows()) / 2;
		}

		bool IsFromBehind() const
		{
			return (View - Rows()) % 2 == 1;
		}

		int32 Row() const
		{
			return IsARow() ? View : Body() / InARow;
		}

		FString ViewName() const
		{
			if (ShowsClips())
			{
				return FString::Printf(TEXT("clip_%s"), *Clips[View]);
			}
			return IsARow() ? FString::Printf(TEXT("row_%d"), View + 1)
							: FString::Printf(TEXT("%s_%s"), *FPaths::GetBaseFilename(Bodies[Body()]), IsFromBehind() ? TEXT("behind") : TEXT("front"));
		}
	};

	bool ShadersLeft()
	{
#if WITH_EDITOR
		return GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#else
		return false;
#endif
	}

	/** The middle of the nearest ground kept for a squad that nothing stands on. */
	FIntPoint FreeGround(const FCataclysmFloorPlan& Plan)
	{
		for (const FIntRect& Kept : Plan.Field.Squads)
		{
			if (!Plan.BarredCells.ContainsByPredicate([&Kept](const FIntPoint& Cell) { return Kept.Contains(Cell); }))
			{
				return (Kept.Min + Kept.Max) / 2;
			}
		}
		UE_LOG(LogCataclysm, Warning, TEXT("COMMANDER BODIES: no ground of a squad is free on this seed"));
		return Plan.Entrance;
	}

	/** `/Game/Paragon<X>/Characters/Heroes/<X>/...`, and its clips lie in `<X>/Animations`. */
	UAnimSequence* ClipOf(const FString& Body, const FString& Name)
	{
		const int32 Heroes = Body.Find(TEXT("/Heroes/"));
		if (Heroes == INDEX_NONE)
		{
			return nullptr;
		}
		const int32 After = Body.Find(TEXT("/"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Heroes + 8);
		return LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s/Animations/%s.%s"), *Body.Left(After), *Name, *Name));
	}

	void StandTheRow(FRun& Run, UWorld* World, const FVector& Middle)
	{
		for (const TWeakObjectPtr<ASkeletalMeshActor>& Old : Run.Standing)
		{
			if (Old.IsValid())
			{
				Old->Destroy();
			}
		}
		Run.Standing.Reset();
		const int32 First = Run.Row() * InARow;
		const int32 Count = FMath::Min(InARow, Run.Bodies.Num() - First);
		for (int32 Each = 0; Each < Count; ++Each)
		{
			const FString& Path = Run.Bodies[First + Each];
			USkeletalMesh* const Mesh = LoadObject<USkeletalMesh>(nullptr, *Path);
			if (!Mesh)
			{
				UE_LOG(LogCataclysm, Error, TEXT("COMMANDER BODIES: not here: %s"), *Path);
				continue;
			}
			const FVector At = Middle + FVector(0.0, (Each - 0.5 * (Count - 1)) * ApartCm, 0.0);
			FActorSpawnParameters Always;
			Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			// THE PACK'S BODIES LOOK ALONG +Y: turned so, they look down the screen at the camera.
			ASkeletalMeshActor* const Body = World->SpawnActor<ASkeletalMeshActor>(At, FRotator(0.0f, 90.0f, 0.0f), Always);
			if (!Body)
			{
				continue;
			}
			USkeletalMeshComponent* const Shown = Body->GetSkeletalMeshComponent();
			Shown->SetSkeletalMesh(Mesh);
			if (UAnimSequence* const Idle = ClipOf(Path, TEXT("Idle")))
			{
				UCataclysmCreatureAnimInstance::PlayLoop(Shown, Idle, /*bLooping=*/true);
			}
			Body->PrestreamTextures(30.0f, /*bEnableStreaming=*/true);
			const FName Head(TEXT("head"));
			UE_LOG(LogCataclysm, Display, TEXT("COMMANDER BODIES: %s, its head bone %.0f cm high, %d materials"), *FPaths::GetBaseFilename(Path),
				   Shown->DoesSocketExist(Head) ? Shown->GetSocketLocation(Head).Z - At.Z : 0.0, Shown->GetNumMaterials());
			Run.Standing.Add(Body);
		}
	}

	/** Every point of the skin with the bone that holds it most, and every bone where it rests, in the body's own space. */
	void Measure(const FRun& Run, const USkeletalMesh& Mesh)
	{
#if WITH_EDITOR
		const FReferenceSkeleton& Bones = Mesh.GetRefSkeleton();
		TArray<FTransform> Rests;
		FString Said = TEXT("bone,parent,x,y,z,qx,qy,qz,qw\n");
		for (int32 Bone = 0; Bone < Bones.GetNum(); ++Bone)
		{
			const int32 Parent = Bones.GetParentIndex(Bone);
			Rests.Add(Parent == INDEX_NONE ? Bones.GetRefBonePose()[Bone] : Bones.GetRefBonePose()[Bone] * Rests[Parent]);
			const FVector At = Rests[Bone].GetLocation();
			const FQuat Turn = Rests[Bone].GetRotation();
			Said += FString::Printf(TEXT("%s,%s,%.3f,%.3f,%.3f,%.6f,%.6f,%.6f,%.6f\n"), *Bones.GetBoneName(Bone).ToString(),
									Parent == INDEX_NONE ? TEXT("-") : *Bones.GetBoneName(Parent).ToString(), At.X, At.Y, At.Z, Turn.X, Turn.Y, Turn.Z, Turn.W);
		}
		FFileHelper::SaveStringToFile(Said, *(Run.Folder / Mesh.GetName() + TEXT(".bones.csv")));
		const FSkeletalMeshModel* const Model = Mesh.GetImportedModel();
		if (!Model || Model->LODModels.IsEmpty())
		{
			return;
		}
		Said = TEXT("x,y,z,bone,share,section\n");
		int32 Number = 0;
		for (const FSkelMeshSection& Section : Model->LODModels[0].Sections)
		{
			for (const FSoftSkinVertex& Point : Section.SoftVertices)
			{
				int32 Most = 0;
				for (int32 Each = 1; Each < MAX_TOTAL_INFLUENCES; ++Each)
				{
					Most = Point.InfluenceWeights[Each] > Point.InfluenceWeights[Most] ? Each : Most;
				}
				const int32 Bone = Section.BoneMap.IsValidIndex(Point.InfluenceBones[Most]) ? Section.BoneMap[Point.InfluenceBones[Most]] : 0;
				Said += FString::Printf(TEXT("%.2f,%.2f,%.2f,%s,%.2f,%d\n"), Point.Position.X, Point.Position.Y, Point.Position.Z, *Bones.GetBoneName(Bone).ToString(),
										Point.InfluenceWeights[Most] / 65535.0f, Number);
			}
			++Number;
		}
		FFileHelper::SaveStringToFile(Said, *(Run.Folder / Mesh.GetName() + TEXT(".points.csv")));
#endif
	}

	/** The first body six times side by side, each at another moment of the movement. */
	void StandTheClip(FRun& Run, UWorld* World, const FVector& Middle)
	{
		for (const TWeakObjectPtr<ASkeletalMeshActor>& Old : Run.Standing)
		{
			if (Old.IsValid())
			{
				Old->Destroy();
			}
		}
		Run.Standing.Reset();
		USkeletalMesh* const Mesh = LoadObject<USkeletalMesh>(nullptr, *Run.Bodies[0]);
		UAnimSequence* const Clip = ClipOf(Run.Bodies[0], Run.Clips[Run.View]);
		if (!Mesh || !Clip)
		{
			UE_LOG(LogCataclysm, Error, TEXT("COMMANDER BODIES: no movement %s for %s"), *Run.Clips[Run.View], *Run.Bodies[0]);
			return;
		}
		if (Run.View == 0)
		{
			Measure(Run, *Mesh);
		}
		UE_LOG(LogCataclysm, Display, TEXT("COMMANDER BODIES: CLIP %s %.3f s, additive %d"), *Clip->GetName(), Clip->GetPlayLength(), Clip->IsValidAdditive() ? 1 : 0);
		for (int32 Each = 0; Each < MomentsOfAClip; ++Each)
		{
			FActorSpawnParameters Always;
			Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FVector At = Middle + FVector(0.0, (Each - 0.5 * (MomentsOfAClip - 1)) * MomentsApartCm, 0.0);
			ASkeletalMeshActor* const Body = World->SpawnActor<ASkeletalMeshActor>(At, FRotator(0.0f, 90.0f + ClipTurnedDegrees, 0.0f), Always);
			if (!Body)
			{
				continue;
			}
			USkeletalMeshComponent* const Shown = Body->GetSkeletalMeshComponent();
			Shown->SetSkeletalMesh(Mesh);
			UCataclysmCreatureAnimInstance::PlayLoop(Shown, Clip, /*bLooping=*/false);
			Shown->SetPosition(Clip->GetPlayLength() * Each / (MomentsOfAClip - 1), /*bFireNotifies=*/false);
			Shown->SetPlayRate(0.0f);
			Body->PrestreamTextures(30.0f, /*bEnableStreaming=*/true);
			Run.Standing.Add(Body);
		}
	}

	void Stage(FRun& Run, UWorld* World, const ACataclysmDungeonFloor& Floor, APlayerController& Controller)
	{
		APawn* const Pawn = Controller.GetPawn();
		const FVector Ground = Floor.WorldOfCell(FreeGround(Floor.GetPlan()));
		Pawn->TeleportTo(FVector(Ground.X, Ground.Y, Pawn->GetActorLocation().Z), FRotator::ZeroRotator);
		Pawn->SetActorHiddenInGame(true);
		const FVector Middle = Ground + FVector(BeforeThePlayerCm, 0.0, 0.0);
		for (TActorIterator<ACataclysmEnemyCharacter> Enemy(World); Enemy; ++Enemy)
		{
			if (FVector::Dist2D(Enemy->GetActorLocation(), Ground) < NobodyNearCm)
			{
				Enemy->Destroy();
			}
		}
		if (Run.ShowsClips())
		{
			StandTheClip(Run, World, Middle);
		}
		else if (Run.IsARow() || (Run.Body() % InARow == 0 && !Run.IsFromBehind()))
		{
			StandTheRow(Run, World, Middle);
		}
		if (Run.Camera.IsValid())
		{
			Run.Camera->Destroy();
		}
		if (Run.IsARow())
		{
			Controller.SetViewTarget(Pawn);
			return;
		}
		const int32 Count = FMath::Min(InARow, Run.Bodies.Num() - Run.Row() * InARow);
		const FVector Chest = Middle + FVector(0.0, Run.ShowsClips() ? 0.0 : (Run.Body() % InARow - 0.5 * (Count - 1)) * ApartCm, MiddleOfABodyCm);
		const FVector From = Chest + FVector(Run.ShowsClips() ? -ClipSeenFromCm : Run.IsFromBehind() ? NearCm : -NearCm, 0.0, EyesCm - MiddleOfABodyCm);
		ACameraActor* const Camera = World->SpawnActor<ACameraActor>(From, (Chest - From).Rotation());
		if (Camera)
		{
			Camera->GetCameraComponent()->SetFieldOfView(Run.ShowsClips() ? ClipDegrees : NearDegrees);
			Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
			Controller.SetViewTarget(Camera);
		}
		Run.Camera = Camera;
	}

	/** For the names under them on the sheet: how far across the picture each body of the row stands. */
	void SayWhereTheyStand(const FRun& Run, const APlayerController& Controller)
	{
		int32 Wide = 0;
		int32 High = 0;
		Controller.GetViewportSize(Wide, High);
		for (const TWeakObjectPtr<ASkeletalMeshActor>& Body : Run.Standing)
		{
			FVector2D Feet = FVector2D::ZeroVector;
			const USkeletalMesh* const Mesh = Body.IsValid() ? Body->GetSkeletalMeshComponent()->GetSkeletalMeshAsset() : nullptr;
			if (Mesh && Wide > 0 && High > 0 && Controller.ProjectWorldLocationToScreen(Body->GetActorLocation(), Feet))
			{
				UE_LOG(LogCataclysm, Display, TEXT("COMMANDER BODIES: PLACE %s %.4f %.4f"), *Mesh->GetName(), Feet.X / Wide, Feet.Y / High);
			}
		}
	}

	void ClearTheScene(UWorld* World, const APlayerController& Controller)
	{
		for (TActorIterator<ACataclysmEnemyCharacter> Enemy(World); Enemy; ++Enemy)
		{
			if (Enemy->GetController())
			{
				Enemy->DetachFromControllerPendingDestroy();
			}
		}
		for (TObjectIterator<UUserWidget> Widget; Widget; ++Widget)
		{
			if (Widget->GetWorld() == World && Widget->IsInViewport())
			{
				Widget->RemoveFromParent();
			}
		}
		if (AHUD* const Painted = Controller.GetHUD())
		{
			Painted->bShowHUD = false;
		}
	}

	/** One frame. Answers whether there is another. */
	bool Step(FRun& Run)
	{
		UWorld* const World = Run.World.Get();
		APlayerController* const Controller = World ? World->GetFirstPlayerController() : nullptr;
		const ACataclysmDungeonFloor* const Floor = World ? ACataclysmDungeonFloor::FindWithAnOpenEdge(World) : nullptr;
		if (!World || !Controller || !Controller->GetPawn() || !Run.bAsked || !Floor)
		{
			if (!World || FPlatformTime::Seconds() - Run.Began > MostSecondsToAFloor)
			{
				UE_LOG(LogCataclysm, Error, TEXT("COMMANDER BODIES: no field with a player on it; start it on /Game/Maps/L_Dungeon"));
				return false;
			}
			if (Controller && Controller->GetPawn() && !Run.bAsked)
			{
				Run.bAsked = true;
				UE_LOG(LogCataclysm, Display, TEXT("COMMANDER BODIES: %s"),
					   *FCataclysmOpenDungeon::OpenAPlace(World, ECataclysmDungeonPlace::WarField, {TEXT("1"), Run.Seed, TEXT("yes")}));
			}
			return true;
		}
		ClearTheScene(World, *Controller);
		if (Run.Frame == 0)
		{
			Stage(Run, World, *Floor, *Controller);
		}
		if (Run.Frame == FramesBefore)
		{
			if (ShadersLeft())
			{
				return true;
			}
			if (Run.IsARow())
			{
				SayWhereTheyStand(Run, *Controller);
			}
			FScreenshotRequest::RequestScreenshot(Run.Folder / Run.ViewName() + TEXT(".png"), /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
		}
		if (++Run.Frame > FramesBefore + FramesAfter)
		{
			Run.Frame = 0;
			++Run.View;
		}
		return Run.View < Run.ViewCount();
	}

	void Start(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		const TSharedRef<FRun> Run = MakeShared<FRun>();
		if (!World || Args.Num() < 3 || Args.Num() > 4 || !Args[1].IsNumeric() || Args[2].ParseIntoArray(Run->Bodies, TEXT("+")) == 0)
		{
			Ar.Log(TEXT("Cataclysm.CommanderBodies <folder> <seed> <body+body...> [clip+clip...]. Nothing was started."));
			return;
		}
		if (Args.Num() == 4)
		{
			Args[3].ParseIntoArray(Run->Clips, TEXT("+"));
		}
		Run->World = World;
		Run->Folder = Args[0];
		Run->Seed = Args[1];
		Run->Began = FPlatformTime::Seconds();
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Run](float)
		{
			if (Step(*Run))
			{
				return true;
			}
			UE_LOG(LogCataclysm, Display, TEXT("COMMANDER BODIES: ended after %d of %d pictures"), Run->View, Run->ViewCount());
			FPlatformMisc::RequestExit(/*Force=*/false);
			return false;
		}));
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmCommanderBodies(
	TEXT("Cataclysm.CommanderBodies"),
	TEXT("DEVELOPMENT ONLY. Stand bodies on War's battlefield, save pictures of each into a folder and quit the game: "
		 "Cataclysm.CommanderBodies <folder> <seed> <body+body...> [clip+clip...]. IT THROWS AWAY THE RUN IN PROGRESS."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			CataclysmCommanderBodies::Start(Args, World, Ar);
		}));

#endif // !UE_BUILD_SHIPPING
