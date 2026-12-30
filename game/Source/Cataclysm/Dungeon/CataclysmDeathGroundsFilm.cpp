// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Cataclysm.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmFloorObstacle.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Parse.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * PICTURES OF CRYPTQUAKE AND NECROTIC GROUND out of the game itself, from its own camera: a floor with both rows and no
 * creature but the swarm, on which a section falls in before the player. `tools/death_grounds_film.py` starts it. It needs
 * `-CataclysmDeathGrounds=<folder>` and a `-UserDir=` of its own, because the game saves this run as it saves any.
 */
namespace CataclysmDeathGroundsFilm
{
	constexpr int32 FramesPerSecond = 30;
	/** For the looks to load and the fog to be laid. */
	constexpr int32 FramesBefore = 3 * FramesPerSecond;
	/** A picture of every frame while it cracks and falls in, 1.6 seconds, then six a second while they climb out, then two. */
	constexpr int32 EveryFrames = 48;
	constexpr int32 CloseFrames = 5 * FramesPerSecond;
	constexpr int32 LastFrame = 12 * FramesPerSecond;
	constexpr double MostSecondsToAFloor = 900.0;

	FString Folder;
	double StartedAt = 0.0;
	int32 Frame = 0;
	TWeakObjectPtr<ACataclysmFloorObstacle> Pit;

	void Quit(bool bDone, const FString& Why)
	{
		if (bDone)
		{
			UE_LOG(LogCataclysm, Display, TEXT("DEATH GROUNDS FILM: done. %s"), *Why);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("DEATH GROUNDS FILM FAILED: %s"), *Why);
		}
		FPlatformMisc::RequestExitWithStatus(/*bForce=*/false, bDone ? 0 : 1);
	}

	void Set(const TCHAR* Name, const FString& Value)
	{
		if (IConsoleVariable* const Variable = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Variable->Set(*Value, ECVF_SetByConsole);
		}
	}

	bool ShadersLeft()
	{
#if WITH_EDITOR
		return GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#else
		return false;
#endif
	}

	/** How many frames lie between two pictures at this point. */
	int32 Between(int32 Since)
	{
		return Since < EveryFrames ? 1 : Since < CloseFrames ? FramesPerSecond / 6 : FramesPerSecond / 2;
	}

	/**
	 * THE PIT'S PICTURE, showing nothing, AND ITS DUST ARE DRAWN ONCE BEFORE THE FILM, because the editor compiles a material's shaders only when it
	 * is first seen and draws its own pale green stand-in until then: that was the flat square of the first film. A packaged
	 * game has them all, and no decal is drawn there before its drawing states are ready (`UDecalComponent::CreateSceneProxy`).
	 */
	void DrawOnceBefore(UWorld& World, const FVector& Where)
	{
		if (UMaterialInterface* const Look = LoadObject<UMaterialInterface>(nullptr, ACataclysmFloorObstacle::PitMaterialPath))
		{
			UGameplayStatics::SpawnDecalAtLocation(&World, Look, FVector(100.0), Where, FRotator(-90.0f, 0.0f, 0.0f), /*LifeSpan=*/2.0f);
		}
		if (UNiagaraSystem* const Dust = LoadObject<UNiagaraSystem>(nullptr, ACataclysmFloorObstacle::PitDustPath))
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(&World, Dust, Where);
		}
	}

	/** The section that may fall nearest to a place seven metres up the picture from the player. */
	ACataclysmFloorObstacle* FallBefore(ACataclysmDungeonGameMode& Mode, const FVector& Player)
	{
		const FCataclysmFloorPlan& Plan = Mode.CurrentFloor->GetPlan();
		TArray<TPair<double, FIntPoint>> Tries;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			const FVector Middle = (Mode.CurrentFloor->WorldOfCell(Cell) + Mode.CurrentFloor->WorldOfCell(Cell + FIntPoint(1, 1))) * 0.5;
			Tries.Emplace(FVector::Dist2D(Middle, Player + FVector(700.0, 0.0, 0.0)), Cell);
		}
		Tries.Sort([](const TPair<double, FIntPoint>& A, const TPair<double, FIntPoint>& B) { return A.Key < B.Key; });
		for (const TPair<double, FIntPoint>& Try : Tries)
		{
			const FIntPoint Cell = Try.Value;
			if (ACataclysmFloorObstacle* const Made = Mode.WarnOfAnObstacle(
					{Cell, Cell + FIntPoint(1, 0), Cell + FIntPoint(0, 1), Cell + FIntPoint(1, 1)}, ECataclysmObstacleKind::Pit,
					FName(UCataclysmDungeonModifierEffects::CryptquakeKey)))
			{
				return Made;
			}
		}
		return nullptr;
	}

	bool Tick(float)
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			UWorld* const World = Context.WorldType == EWorldType::Game ? Context.World() : nullptr;
			ACataclysmDungeonGameMode* const Mode = World ? World->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
			const APlayerController* const Controller = World ? World->GetFirstPlayerController() : nullptr;
			const APawn* const Player = Controller ? Controller->GetPawn() : nullptr;
			if (!Mode || !Player || !World->HasBegunPlay() || !Mode->CurrentFloor || !Mode->CurrentFloor->IsBuilt())
			{
				continue;
			}
			if (Frame < FramesBefore && ShadersLeft())
			{
				return true;
			}
			const int32 Since = Frame++ - FramesBefore;
			if (Since == -FramesBefore)
			{
				DrawOnceBefore(*World, Player->GetActorLocation());
			}
			if (Since == 0)
			{
				Pit = FallBefore(*Mode, Player->GetActorLocation());
				if (!Pit.IsValid())
				{
					Quit(false, TEXT("no section of this floor may fall"));
					return false;
				}
			}
			if (Since >= 0 && Since % Between(Since) == 0)
			{
				FScreenshotRequest::RequestScreenshot(Folder / FString::Printf(TEXT("death_grounds_%04d.png"), Since), /*bInShowUI=*/false,
													  /*bAddFilenameSuffix=*/false);
			}
			if (Since >= LastFrame)
			{
				const bool bFell = Pit.IsValid() && !Pit->IsWarning();
				Quit(bFell && Pit->Pit() && Mode->NecroticGroundFogNow(),
					 FString::Printf(TEXT("The section %s, its picture %s, the fog %s."), bFell ? TEXT("fell in") : TEXT("DID NOT FALL"),
									 Pit.IsValid() && Pit->Pit() ? TEXT("is there") : TEXT("IS MISSING"),
									 Mode->NecroticGroundFogNow() ? TEXT("lies") : TEXT("IS MISSING")));
				return false;
			}
			return true;
		}
		if (FPlatformTime::Seconds() - StartedAt > MostSecondsToAFloor)
		{
			Quit(false, TEXT("no dungeon floor with a player on it appeared; start it on /Game/Maps/L_Dungeon"));
			return false;
		}
		return true;
	}

	void Prepare()
	{
		StartedAt = FPlatformTime::Seconds();
		FString UserFolder;
		if (!FParse::Value(FCommandLine::Get(), TEXT("-UserDir="), UserFolder) || UserFolder.IsEmpty())
		{
			Quit(false, TEXT("it needs -UserDir= naming a folder of its own"));
			return;
		}
		Set(TEXT("Cataclysm.DungeonModifiers"), FString(UCataclysmDungeonModifierEffects::CryptquakeKey) + TEXT(",")
													+ UCataclysmDungeonModifierEffects::NecroticGroundKey);
		Set(TEXT("Cataclysm.DungeonEnemyScale"), TEXT("0"));
		Set(TEXT("Cataclysm.DungeonFloorCount"), TEXT("10"));
		Set(TEXT("Cataclysm.DungeonFloor"), TEXT("2"));
		Set(TEXT("Cataclysm.DungeonSeed"), TEXT("547"));
		FApp::SetFixedDeltaTime(1.0 / FramesPerSecond);
		FApp::SetUseFixedTimeStep(true);
		FTSTicker::GetCoreTicker().AddTicker(TEXT("CataclysmDeathGroundsFilm"), 0.0f, &Tick);
	}

	const FDelayedAutoRegisterHelper Register(
		EDelayedRegisterRunPhase::PreObjectSystemReady,
		[]
		{
			if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmDeathGrounds="), Folder))
			{
				FCoreDelegates::GetOnPostEngineInit().AddStatic(&Prepare);
			}
		});
}

#endif // !UE_BUILD_SHIPPING
