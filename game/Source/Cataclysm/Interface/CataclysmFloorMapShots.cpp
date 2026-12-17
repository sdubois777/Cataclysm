// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmFloorMapShots.h"

#if !UE_BUILD_SHIPPING

#include "Cataclysm.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmFloorMap.h"
#include "Player/CataclysmPlayerController.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace
{
	/** The timers the last command set. Named for this file: a unity build joins `.cpp` files into one unit. */
	TArray<FTimerHandle> GCataclysmFloorMapShotTimers;

	/** One capture: the screen with the heads-up display, and the log line saying what the map decided. */
	void CataclysmFloorMapShotNow(TWeakObjectPtr<UWorld> WeakWorld, int32 Number)
	{
		UWorld* World = WeakWorld.Get();
		if (!World)
		{
			return;
		}
		FScreenshotRequest::RequestScreenshot(/*bInShowUI=*/true);

		const ACataclysmDungeonGameMode* Mode = World->GetAuthGameMode<ACataclysmDungeonGameMode>();
		const ACataclysmPlayerController* Controller =
			Cast<ACataclysmPlayerController>(World->GetFirstPlayerController());
		const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
		if (!Mode || !Mode->CurrentFloor || !Mode->CurrentFloor->IsBuilt() || !Pawn)
		{
			UE_LOG(LogCataclysm, Log, TEXT("FLOOR MAP SHOT %d: taken; no dungeon floor or no player, so no reading"),
				   Number);
			return;
		}
		const FVector2D PlayerCell = Mode->CurrentFloor->CellPositionOfWorld(Pawn->GetActorLocation());
		const FCataclysmFloorMapStairs Stairs = UCataclysmFloorMap::StairsToMark(*Mode);
		const FCataclysmFloorMapObjectives Objectives = UCataclysmFloorMap::ObjectivesToMark(*Mode, PlayerCell);
		UE_LOG(LogCataclysm, Log,
			   TEXT("FLOOR MAP SHOT %d: floor clock %.1f s, map shown %s, stairs shown %s (%s), marks %d, arrow %s, %d left"),
			   Number, Mode->SecondsOnThisFloor(), Controller->IsFloorMapShown() ? TEXT("yes") : TEXT("NO"),
			   Stairs.bShown ? TEXT("yes") : TEXT("no"), Stairs.bSealed ? TEXT("sealed") : TEXT("open"),
			   Objectives.Marks.Num(), Objectives.bArrow ? TEXT("yes") : TEXT("no"), Objectives.StillNeeded);
	}
}

bool CataclysmFloorMapShots::SecondsFrom(const TArray<FString>& Args, TArray<float>& OutSeconds, FString& OutRefused)
{
	OutSeconds.Reset();
	OutRefused.Reset();
	if (Args.IsEmpty())
	{
		OutRefused = TEXT("(nothing)");
		return false;
	}
	for (const FString& Piece : Args)
	{
		const float Seconds = FCString::Atof(*Piece);
		if (!Piece.IsNumeric() || !(Seconds > 0.0f))
		{
			OutSeconds.Reset();
			OutRefused = Piece;
			return false;
		}
		OutSeconds.Add(Seconds);
	}
	return true;
}

int32 CataclysmFloorMapShots::TakeShotsAfter(UWorld* World, const TArray<float>& Seconds, FOutputDevice& Ar)
{
	GCataclysmFloorMapShotTimers.Reset();
	ACataclysmPlayerController* Controller =
		Cast<ACataclysmPlayerController>(World ? World->GetFirstPlayerController() : nullptr);
	if (!Controller)
	{
		Ar.Log(TEXT("There is no Cataclysm player controller, so there is no floor map to photograph."));
		return 0;
	}
	if (!Controller->IsFloorMapShown())
	{
		Controller->ToggleFloorMap();
	}
	const TWeakObjectPtr<UWorld> WeakWorld(World);
	for (int32 Index = 0; Index < Seconds.Num(); ++Index)
	{
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(
			Handle, FTimerDelegate::CreateStatic(&CataclysmFloorMapShotNow, WeakWorld, Index + 1), Seconds[Index],
			/*bLoop=*/false);
		GCataclysmFloorMapShotTimers.Add(Handle);
	}
	Ar.Logf(TEXT("The floor map is shown; %d capture(s) set."), GCataclysmFloorMapShotTimers.Num());
	return GCataclysmFloorMapShotTimers.Num();
}

const TArray<FTimerHandle>& CataclysmFloorMapShots::LastTimersForTests()
{
	return GCataclysmFloorMapShotTimers;
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmFloorMapShotsCommand(
	TEXT("Cataclysm.FloorMapShots"),
	TEXT("DEVELOPMENT ONLY. Open the floor map and capture the screen with the heads-up display that many seconds of game "
		 "time later, once for each number: Cataclysm.FloorMapShots 6, or Cataclysm.FloorMapShots 290 306. Each capture "
		 "goes to Saved/Screenshots and logs a FLOOR MAP SHOT line."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			TArray<float> Seconds;
			FString Refused;
			if (!CataclysmFloorMapShots::SecondsFrom(Args, Seconds, Refused))
			{
				Ar.Logf(TEXT("Cataclysm.FloorMapShots takes seconds above nought; \"%s\" is not one. Nothing was set."),
						*Refused);
				return;
			}
			CataclysmFloorMapShots::TakeShotsAfter(World, Seconds, Ar);
		}));

#endif // !UE_BUILD_SHIPPING
