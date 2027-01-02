// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Cataclysm.h"
// Real-time steps, which run while a full screen pauses the game.
#include "Containers/Ticker.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmEmpireMapWidget.h"
#include "Misc/OutputDevice.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerController.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

/**
 * `Cataclysm.EmpireMapShots <seconds>`: DEVELOPMENT ONLY, never in a shipped build. 2027-01-01, when a surge began to bring 24 dungeons:
 * so the empire map and the city screen can be looked at with many dungeons on one city and nobody at the keyboard. That many seconds
 * after the command it begins a run, captures the map with its opening wave and the fullest city pointed at, that city's screen, and
 * both again on day 91, after the second surge, in a run in which nobody cleared a dungeon. Each capture writes an "EMPIRE MAP SHOT n"
 * line with the number of dungeons on that city. It has no automated test: it is a camera, and its captures are its check. IT THROWS
 * AWAY THE RUN IN PROGRESS, so use it in `L_Sandbox`, which saves nothing.
 */
namespace CataclysmEmpireMapShots
{
	/** Runs a step that many real seconds from now, once. */
	void After(float Seconds, TFunction<void()> Step)
	{
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Step](float)
		{
			Step();
			return false;
		}), Seconds);
	}

	ACataclysmPlayerController* ControllerIn(const TWeakObjectPtr<UWorld>& World)
	{
		return World.IsValid() ? Cast<ACataclysmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	}

	UCataclysmEmpireRun* RunIn(const TWeakObjectPtr<UWorld>& World)
	{
		UCataclysmGameInstance* Instance = World.IsValid() ? UCataclysmGameInstance::In(World.Get()) : nullptr;
		return Instance ? Instance->EmpireRun.Get() : nullptr;
	}

	/** The standing city with the most dungeons. */
	int32 FullestCity(const UCataclysmEmpireRun* Run)
	{
		int32 Fullest = INDEX_NONE;
		for (const FCataclysmCity& City : Run->Map->Cities)
		{
			if (!City.bFallen && (Fullest == INDEX_NONE || Run->DungeonsOn(City.CityId).Num() > Run->DungeonsOn(Fullest).Num()))
			{
				Fullest = City.CityId;
			}
		}
		return Fullest;
	}

	/** Points at that city on the open map. */
	void PointAt(const TWeakObjectPtr<UWorld>& World, int32 CityId)
	{
		for (TObjectIterator<UCataclysmEmpireMapWidget> It; It; ++It)
		{
			if (World.IsValid() && It->GetWorld() == World.Get() && It->IsInViewport())
			{
				It->PointAt(CityId);
			}
		}
	}

	void Capture(const TWeakObjectPtr<UWorld>& World, int32 Number, const TCHAR* What)
	{
		const UCataclysmEmpireRun* Run = RunIn(World);
		FScreenshotRequest::RequestScreenshot(/*bInShowUI=*/true);
		UE_LOG(LogCataclysm, Log, TEXT("EMPIRE MAP SHOT %d: %s, day %d, %d dungeons standing, %d on the fullest city"), Number, What,
			   Run ? Run->Day() : -1, Run ? Run->DungeonCount() : -1, Run ? Run->DungeonsOn(FullestCity(Run)).Num() : -1);
	}

	void TwoScreens(TWeakObjectPtr<UWorld> World, float From, int32 First)
	{
		After(From, [World]()
		{
			if (ACataclysmPlayerController* Still = ControllerIn(World))
			{
				Still->ToggleEmpireMap();
			}
		});
		After(From + 1.0f, [World]()
		{
			if (const UCataclysmEmpireRun* Run = RunIn(World))
			{
				PointAt(World, FullestCity(Run));
			}
		});
		After(From + 2.5f, [World, First]() { Capture(World, First, TEXT("the map with the fullest city pointed at")); });
		After(From + 3.5f, [World]()
		{
			ACataclysmPlayerController* Still = ControllerIn(World);
			const UCataclysmEmpireRun* Run = RunIn(World);
			if (Still && Run)
			{
				Still->ToggleEmpireMap(); // Closes it.
				Still->ToggleCityScreen(FullestCity(Run));
			}
		});
		After(From + 5.5f, [World, First]() { Capture(World, First + 1, TEXT("that city's screen")); });
		After(From + 6.5f, [World]()
		{
			ACataclysmPlayerController* Still = ControllerIn(World);
			const UCataclysmEmpireRun* Run = RunIn(World);
			if (Still && Run)
			{
				Still->ToggleCityScreen(FullestCity(Run)); // Closes it.
			}
		});
	}

	void Begin(TWeakObjectPtr<UWorld> World)
	{
		UCataclysmGameInstance* Instance = World.IsValid() ? UCataclysmGameInstance::In(World.Get()) : nullptr;
		if (!ControllerIn(World) || !Instance)
		{
			UE_LOG(LogCataclysm, Log, TEXT("EMPIRE MAP SHOTS: no player, so nothing was opened"));
			return;
		}
		Instance->BeginEmpireRun(/*Seed=*/5, ECataclysmSurgeMode::Static, 0, /*DifficultyTier=*/1);
		TwoScreens(World, 0.5f, 1);
		After(8.5f, [World]()
		{
			if (UCataclysmEmpireRun* Run = RunIn(World))
			{
				// COUNTED INTO THE LOG, which then says what the second pair of captures shows.
				const TArray<FCataclysmDayReport> Days = Run->AdvanceDays(91);
				int32 RanOut = 0;
				for (const FCataclysmDayReport& Day : Days)
				{
					RanOut += Day.Resolved.Num();
				}
				UE_LOG(LogCataclysm, Log, TEXT("EMPIRE MAP SHOTS: %d days passed, and the timers of %d dungeons ran out"), Days.Num(), RanOut);
			}
		});
		TwoScreens(World, 9.5f, 3);
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmEmpireMapShotsCommand(
	TEXT("Cataclysm.EmpireMapShots"),
	TEXT("DEVELOPMENT ONLY. That many seconds later, begin a run and capture the empire map and a city's screen with the fullest city, "
		 "then again after the second surge: Cataclysm.EmpireMapShots 8. It throws away the run in progress. Each capture logs an "
		 "EMPIRE MAP SHOT line."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			const float Start = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 0.0f;
			if (!World || Start <= 0.0f)
			{
				Ar.Logf(TEXT("Cataclysm.EmpireMapShots takes seconds above nought. Nothing was set."));
				return;
			}
			TWeakObjectPtr<UWorld> Where(World);
			CataclysmEmpireMapShots::After(Start, [Where]() { CataclysmEmpireMapShots::Begin(Where); });
			Ar.Logf(TEXT("Cataclysm.EmpireMapShots: four captures from %.0f seconds on."), Start);
		}));

#endif // !UE_BUILD_SHIPPING
