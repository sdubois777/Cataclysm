// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Cataclysm.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmOpenDungeon.h"
#include "Dungeon/CataclysmTownPlan.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * `Cataclysm.TownShots <folder> <seed>`: DEVELOPMENT ONLY. Opens the town of that seed as `Cataclysm.VoidTown` does, saves
 * four pictures of its first floor and quits the game: `square`, `street` and `edge` from the game's own camera with the
 * player standing there, and `above` with the whole town in view. No creature and no interface is in them. IT THROWS AWAY
 * THE RUN IN PROGRESS, so start the game with a `-UserDir` of its own.
 *
 * It has no automated test: it is a camera, and its pictures are its check.
 */
namespace CataclysmTownShots
{
	constexpr float MostSecondsToATown = 120.0f;
	/** Frames a view stands before its picture, and after it: the picture is taken at the end of a frame. */
	constexpr int32 FramesBefore = 90;
	constexpr int32 FramesAfter = 5;
	const TCHAR* const Views[] = {TEXT("square"), TEXT("street"), TEXT("edge"), TEXT("above")};

	struct FRun
	{
		TWeakObjectPtr<UWorld> World;
		FString Folder;
		FString Seed;
		double Began = 0.0;
		bool bAsked = false;
		int32 View = 0;
		int32 Frame = 0;
	};

	bool ShadersLeft()
	{
#if WITH_EDITOR
		return GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#else
		return false;
#endif
	}

	/** How many cells within `Reach` of `Cell` are `Kind`; a cell outside the plan is over the depth. */
	int32 Near(const FCataclysmFloorPlan& Plan, FIntPoint Cell, int32 Reach, ECataclysmTownCell Kind)
	{
		int32 Found = 0;
		for (int32 Y = -Reach; Y <= Reach; ++Y)
		{
			for (int32 X = -Reach; X <= Reach; ++X)
			{
				const FIntPoint At = Cell + FIntPoint(X, Y);
				const bool bInside = At.X >= 0 && At.Y >= 0 && At.X < Plan.Width && At.Y < Plan.Height;
				Found += (bInside ? Plan.Town.Cells[At.Y * Plan.Width + At.X] : ECataclysmTownCell::Depth) == Kind ? 1 : 0;
			}
		}
		return Found;
	}

	/** The walkable cell that shows the view best: beside the fountain, between houses, or where the ground is most torn. */
	FIntPoint CellFor(const FCataclysmFloorPlan& Plan, int32 View)
	{
		FIntPoint Best = Plan.Entrance;
		int32 Most = TNumericLimits<int32>::Lowest();
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			if (!Plan.IsFloor(Cell))
			{
				continue;
			}
			const int32 Depth = Near(Plan, Cell, 2, ECataclysmTownCell::Depth);
			int32 Worth = 0;
			if (View == 0)
			{
				Worth = -(Cell - Plan.Town.Fountain).SizeSquared();
			}
			else if (View == 1)
			{
				Worth = Plan.Town.Cells[Index] == ECataclysmTownCell::Street
					? Near(Plan, Cell, 2, ECataclysmTownCell::House) - 4 * Depth
					: -1000;
			}
			else
			{
				// HALF OF WHAT IS SEEN, so that ground is in the picture on both sides of the depth.
				Worth = -FMath::Abs(Depth - 12) * 4 + Near(Plan, Cell, 3, ECataclysmTownCell::House);
			}
			if (Worth > Most)
			{
				Most = Worth;
				Best = Cell;
			}
		}
		return Best;
	}

	/** Puts the player, or a camera of its own, where the view is. */
	void Stage(const FRun& Run, UWorld* World, const ACataclysmDungeonFloor& Floor, APlayerController& Controller)
	{
		const FCataclysmFloorPlan& Plan = Floor.GetPlan();
		APawn* Pawn = Controller.GetPawn();
		if (Run.View < 3)
		{
			const FIntPoint Cell = CellFor(Plan, Run.View);
			const FVector Ground = Floor.WorldOfCell(Cell);
			// AT THE HEIGHT IT STANDS AT, which is the same everywhere in a town.
			Pawn->TeleportTo(FVector(Ground.X, Ground.Y, Pawn->GetActorLocation().Z), FRotator::ZeroRotator);
			UE_LOG(LogCataclysm, Display, TEXT("TOWN SHOTS: %s, seed %s, cell %d %d"), Views[Run.View], *Run.Seed, Cell.X, Cell.Y);
			return;
		}
		// HIGH ENOUGH FOR THE WHOLE GRID at the camera's 90 degrees, whose height is nine sixteenths of its width.
		const FVector First = Floor.WorldOfCell(FIntPoint(0, 0));
		const FVector Last = Floor.WorldOfCell(FIntPoint(Plan.Width - 1, Plan.Height - 1));
		const FVector Size = (Last - First).GetAbs() + FVector(2000.0);
		const double Up = FMath::Max(Size.X * 0.5 * 16.0 / 9.0, Size.Y * 0.5);
		FActorSpawnParameters Always;
		Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACameraActor* Camera = World->SpawnActor<ACameraActor>((First + Last) * 0.5 + FVector(0.0, 0.0, Up),
															  FRotator(-90.0f, 0.0f, 0.0f), Always);
		if (Camera)
		{
			Camera->GetCameraComponent()->SetFieldOfView(90.0f);
			Controller.SetViewTarget(Camera);
		}
		UE_LOG(LogCataclysm, Display, TEXT("TOWN SHOTS: above, seed %s, %d by %d cells from %.0f m"), *Run.Seed, Plan.Width,
			   Plan.Height, Up / 100.0);
	}

	/** No creature and no interface: the creatures would come at the player, and the pictures are of the ground. */
	void ClearTheScene(UWorld* World)
	{
		for (TActorIterator<ACataclysmEnemyCharacter> Enemy(World); Enemy; ++Enemy)
		{
			Enemy->Destroy();
		}
		for (TObjectIterator<UUserWidget> Widget; Widget; ++Widget)
		{
			if (Widget->GetWorld() == World && Widget->IsInViewport())
			{
				Widget->RemoveFromParent();
			}
		}
	}

	/** One frame. Answers whether there is another. */
	bool Step(FRun& Run)
	{
		UWorld* World = Run.World.Get();
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		const ACataclysmDungeonFloor* Floor = World ? ACataclysmDungeonFloor::FindTown(World) : nullptr;
		if (!World || !Controller || !Controller->GetPawn() || !Run.bAsked || !Floor)
		{
			if (!World || FPlatformTime::Seconds() - Run.Began > MostSecondsToATown)
			{
				UE_LOG(LogCataclysm, Error, TEXT("TOWN SHOTS: no town with a player in it; start it on /Game/Maps/L_Dungeon"));
				return false;
			}
			if (Controller && Controller->GetPawn() && !Run.bAsked)
			{
				Run.bAsked = true;
				UE_LOG(LogCataclysm, Display, TEXT("TOWN SHOTS: %s"),
					   *FCataclysmOpenDungeon::OpenATown(World, {TEXT("1"), Run.Seed, TEXT("yes")}));
			}
			return true;
		}
		ClearTheScene(World);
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
			FScreenshotRequest::RequestScreenshot(Run.Folder / Views[Run.View] + TEXT(".png"), /*bInShowUI=*/false,
												  /*bAddFilenameSuffix=*/false);
		}
		if (++Run.Frame > FramesBefore + FramesAfter)
		{
			Run.Frame = 0;
			++Run.View;
		}
		return Run.View < UE_ARRAY_COUNT(Views);
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmTownShotsCommand(
	TEXT("Cataclysm.TownShots"),
	TEXT("DEVELOPMENT ONLY. Open the Void's town of a seed, save four pictures of it into a folder and quit the game: "
		 "Cataclysm.TownShots <folder> <seed>. IT THROWS AWAY THE RUN IN PROGRESS."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			if (!World || Args.Num() != 2 || !Args[1].IsNumeric())
			{
				Ar.Log(TEXT("Cataclysm.TownShots <folder> <seed>. Nothing was started."));
				return;
			}
			const TSharedRef<CataclysmTownShots::FRun> Run = MakeShared<CataclysmTownShots::FRun>();
			Run->World = World;
			Run->Folder = Args[0];
			Run->Seed = Args[1];
			Run->Began = FPlatformTime::Seconds();
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Run](float)
			{
				if (CataclysmTownShots::Step(*Run))
				{
					return true;
				}
				UE_LOG(LogCataclysm, Display, TEXT("TOWN SHOTS: ended after %d of %d views"), Run->View,
					   static_cast<int32>(UE_ARRAY_COUNT(CataclysmTownShots::Views)));
				FPlatformMisc::RequestExit(/*Force=*/false);
				return false;
			}));
		}));

#endif // !UE_BUILD_SHIPPING
