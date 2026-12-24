// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Cataclysm.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Blueprint/UserWidget.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmWraithCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "NiagaraComponent.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * `-CataclysmReaperShots=<folder>`: DEVELOPMENT ONLY. Stands Wraiths and the Reaper on a dungeon floor, saves pictures of them
 * from the game's own camera, and quits. `tools/reaper_shots.py` starts it. Issue #3502: the owner judges the Reaper's look from
 * these. It has no automated test: it is a camera, and its pictures are its check.
 *
 * `-Scenes=film` saves 30 pictures a second of the Reaper walking up to the player at its own speed; the script joins them.
 * `-Scenes=swing` saves the same of it raising its scythe over the half circle and striking, twice.
 * `-Scenes=cost` saves none: it logs the frame time with the Reaper's light on and off in turn.
 *
 * The creatures otherwise stand still, and the interface is taken away. The rest is the game: its floor, its light and its camera.
 */
namespace CataclysmReaperShots
{
	constexpr int32 FramesPerSecond = 60;
	/** Long enough for the glow to reach its full strength and for the light to settle. */
	constexpr float SettleSeconds = 4.0f;
	constexpr double MostSecondsToAFloor = 900.0;
	constexpr float FilmSeconds = 6.0f;
	constexpr int32 FramesPerFilmPicture = 2;
	/** Where the walking Reaper stops: as near as it comes before it strikes. */
	constexpr float NearestCm = 140.0f;
	/** The cost is measured in turns, light on and light off, and the first frames of each turn are left out. */
	constexpr int32 CostTurns = 12;
	constexpr int32 CostFrames = 150;
	constexpr int32 CostFramesLeftOut = 50;

	/** One creature: where it stands in cm from the player (+X is up in the picture, +Y is right), and which way it looks. */
	struct FStand
	{
		FVector2D At = FVector2D::ZeroVector;
		float Yaw = 180.0f;
		bool bReaper = false;
		/** One of the pack's four skins, or 0 for the one it wears in play. */
		int32 Skin = 0;
	};

	struct FScene
	{
		FString Name;
		TArray<FStand> Stands;
		/** 5, 8 and 12 m are the nearest, the first and the farthest the player can choose. */
		float CameraCm = 800.0f;
		/** Whether an enemy's warning lies under the Reaper. */
		bool bWarning = false;
		/** Whether the Reaper walks to the player, and every second frame is saved. */
		bool bFilm = false;
		/** And stands and strikes instead of walking. */
		bool bSwings = false;
		bool bCost = false;
	};

	TArray<FScene> Scenes()
	{
		TArray<FScene> All;
		for (int32 Skin = 1; Skin <= 4; ++Skin)
		{
			All.Add({FString::Printf(TEXT("skin%d"), Skin),
					 {{FVector2D(60, -190), 180.0f, true, Skin}, {FVector2D(60, 190), 0.0f, true, Skin}}});
		}
		const TArray<FStand> Between = {
			{FVector2D(60, -230)}, {FVector2D(120, 0), 180.0f, true}, {FVector2D(60, 230)}};
		All.Add({TEXT("between_5m"), Between, 500.0f});
		All.Add({TEXT("between_8m"), Between});
		All.Add({TEXT("between_12m"), Between, 1200.0f});
		All.Add({TEXT("warning"), Between, 800.0f, true});
		// FOURTEEN ORDINARY ONES ROUND THE PLAYER, and the Reaper coming in at the edge.
		FScene Crowd{TEXT("crowd")};
		const FVector2D Ordinary[] = {{260, -520}, {340, -300}, {300, -90}, {360, 130}, {270, 330}, {90, -420}, {60, -210},
									  {40, 240}, {-120, -540}, {-160, -300}, {-190, -60}, {-150, 190}, {-90, 420}, {160, 60}};
		for (const FVector2D& At : Ordinary)
		{
			Crowd.Stands.Add({At, static_cast<float>(FVector(-At, 0.0).Rotation().Yaw)});
		}
		Crowd.Stands.Add({FVector2D(170, 660), static_cast<float>(FVector(-170, -660, 0).Rotation().Yaw), true});
		All.Add(MoveTemp(Crowd));
		// FROM OUTSIDE THE PICTURE, whose edge is about 7.5 m from the player at 8 m, between ordinary ones.
		FScene Film{TEXT("film")};
		const FVector2D Beside[] = {{270, 580}, {-120, 440}, {240, 270}, {-190, 170}, {250, -120}, {60, -290}, {-150, -400}};
		for (const FVector2D& At : Beside)
		{
			Film.Stands.Add({At, static_cast<float>(FVector(-At, 0.0).Rotation().Yaw)});
		}
		Film.Stands.Add({FVector2D(200, 1230), static_cast<float>(FVector(-200, -1230, 0).Rotation().Yaw), true});
		Film.bFilm = true;
		All.Add(MoveTemp(Film));
		FScene Swing{TEXT("swing"), {{FVector2D(150, 0), 180.0f, true}}, 500.0f};
		Swing.bFilm = true;
		Swing.bSwings = true;
		All.Add(MoveTemp(Swing));
		FScene Cost{TEXT("cost"), Between};
		Cost.bCost = true;
		All.Add(MoveTemp(Cost));
		return All;
	}

	struct FRun
	{
		FString Folder;
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ACataclysmPlayerCharacter> Player;
		TArray<TWeakObjectPtr<ACataclysmWraithCharacter>> Staged;
		TArray<FScene> Scenes;
		FVector Middle = FVector::ZeroVector;
		double StartedAt = 0.0;
		int32 Scene = 0;
		/** The scenes are taken once on the floor as it is, and once with its ground painted dark. */
		bool bDark = false;
		int32 Frame = 0;
		bool bReady = false;
		/** The summed milliseconds and the frames counted, with the light off [0] and on [1]. */
		double GpuMs[2] = {0.0, 0.0};
		double GameMs[2] = {0.0, 0.0};
		int32 Counted[2] = {0, 0};
	};
	TUniquePtr<FRun> GRun;

	void Quit(bool bDone, const FString& Why)
	{
		UE_CLOG(bDone, LogCataclysm, Display, TEXT("REAPER SHOTS: done. %s"), *Why);
		UE_CLOG(!bDone, LogCataclysm, Error, TEXT("REAPER SHOTS FAILED: %s"), *Why);
		FPlatformMisc::RequestExitWithStatus(/*bForce=*/false, bDone ? 0 : 1);
	}

	bool ShadersLeft()
	{
#if WITH_EDITOR
		return GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#else
		return false;
#endif
	}

	/** The floor cell with the most open floor round it, or the entrance. */
	FVector OpenGround(const ACataclysmDungeonFloor& Floor)
	{
		const FCataclysmFloorPlan& Plan = Floor.GetPlan();
		FVector Best = Floor.EntranceWorld();
		int32 Most = -1;
		for (int32 Index = 0; Index < Plan.Width * Plan.Height; ++Index)
		{
			const FVector Here = Floor.WorldOfCell(Plan.CellAt(Index));
			int32 Open = Plan.IsFloor(Plan.CellAt(Index)) ? 0 : -1000;
			for (int32 X = -500; X <= 500; X += 100)
			{
				for (int32 Y = -800; Y <= 800; Y += 100)
				{
					Open += Plan.IsFloor(Floor.CellOfWorld(Here + FVector(X, Y, 0.0))) ? 1 : 0;
				}
			}
			if (Open > Most)
			{
				Most = Open;
				Best = Here;
			}
		}
		return Best;
	}

	/** Puts one of the pack's four skins on a Wraith, each slot by the name of what it wears. Answers how many slots wear it. */
	int32 WearSkin(ACataclysmWraithCharacter& Wraith, int32 Skin)
	{
		int32 Worn = 0;
		const TArray<UMeshComponent*> Parts = {Wraith.GetMesh(), Wraith.Helm, Wraith.Scythe};
		for (UMeshComponent* Part : Parts)
		{
			for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
			{
				const UMaterialInterface* Now = Part->GetMaterial(Slot);
				FString Path = Now ? Now->GetPathName() : FString();
				for (int32 Other = 1; Other <= 4; ++Other)
				{
					Path.ReplaceInline(*FString::Printf(TEXT("_Skin%d_"), Other), *FString::Printf(TEXT("_Skin%d_"), Skin));
				}
				UMaterialInterface* Wanted = Cast<UMaterialInterface>(FSoftObjectPath(Path).TryLoad());
				UE_LOG(LogCataclysm, Display, TEXT("REAPER SHOTS: %s slot %d (%s) wears %s"), *Part->GetName(), Slot,
					   *Part->GetMaterialSlotNames()[Slot].ToString(), Wanted ? *Path : TEXT("nothing of the pack"));
				if (Wanted)
				{
					Part->SetMaterial(Slot, Wanted);
					++Worn;
				}
			}
		}
		return Worn;
	}

	/** No creature but those of the scene, and no interface. */
	void ClearTheScene(const FRun& Run, UWorld* World)
	{
		for (TActorIterator<ACataclysmEnemyCharacter> Enemy(World); Enemy; ++Enemy)
		{
			if (!Run.Staged.Contains(*Enemy))
			{
				Enemy->Destroy();
			}
		}
		for (TObjectIterator<UUserWidget> Widget; Widget; ++Widget)
		{
			if (Widget->GetWorld() == World && Widget->IsInViewport())
			{
				Widget->RemoveFromParent();
			}
		}
		const APlayerController* Controller = World->GetFirstPlayerController();
		if (AHUD* Painted = Controller ? Controller->GetHUD() : nullptr)
		{
			Painted->bShowHUD = false;
		}
	}

	/** No ordinary floor of the game is dark yet (2026-12-23), and a glow looks another way on one. As `Cataclysm.EffectShots` does. */
	void PaintTheGroundDark(const FRun& Run)
	{
		UMaterialInterface* Stone = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/M_WarlordStone.M_WarlordStone"));
		UMaterialInstanceDynamic* Made = Stone ? UMaterialInstanceDynamic::Create(Stone, Run.World.Get()) : nullptr;
		if (!Made)
		{
			return;
		}
		Made->SetVectorParameterValue(TEXT("Color"), FLinearColor(FColor::FromHex(TEXT("14110F"))));
		// A PLANE OVER IT, 60 m wide: the floor's own pieces are instanced, and this material is not made for those.
		AStaticMeshActor* Plane = Run.World->SpawnActor<AStaticMeshActor>(Run.Middle + FVector(0, 0, 1.0), FRotator::ZeroRotator);
		Plane->SetMobility(EComponentMobility::Movable);
		Plane->SetActorScale3D(FVector(60.0, 60.0, 1.0));
		Plane->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Plane->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
		Plane->GetStaticMeshComponent()->SetMaterial(0, Made);
	}

	bool Stage(FRun& Run, const FScene& Scene)
	{
		for (const TWeakObjectPtr<ACataclysmWraithCharacter>& Old : Run.Staged)
		{
			if (Old.IsValid())
			{
				Old->Destroy();
			}
		}
		Run.Staged.Reset();
		ACataclysmPlayerCharacter& Player = *Run.Player;
		Player.TeleportTo(Run.Middle + FVector(0, 0, Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),
						  FRotator::ZeroRotator, /*bIsATest=*/false, /*bNoCheck=*/true);
		Player.AddCameraZoom((Player.GetTargetCameraDistance() - Scene.CameraCm) / 100.0f);
		for (const FStand& One : Scene.Stands)
		{
			FActorSpawnParameters Parameters;
			Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const float HalfHeight =
				GetDefault<ACataclysmWraithCharacter>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			ACataclysmWraithCharacter* Wraith = Run.World->SpawnActor<ACataclysmWraithCharacter>(
				ACataclysmWraithCharacter::StaticClass(), Run.Middle + FVector(One.At, HalfHeight), FRotator(0.0f, One.Yaw, 0.0f),
				Parameters);
			if (!Wraith)
			{
				Quit(false, TEXT("a Wraith could not be made"));
				return false;
			}
			Wraith->DetachFromControllerPendingDestroy();
			if (One.bReaper)
			{
				Wraith->BecomeTheReaper();
				if (Scene.bWarning)
				{
					ACataclysmTelegraphMarker::ShowCircle(Wraith, Run.Middle + FVector(One.At, 0.0), 300.0f, SettleSeconds + 1.0f);
				}
			}
			if (One.Skin > 0)
			{
				UE_LOG(LogCataclysm, Display, TEXT("REAPER SHOTS: skin %d on %d material slots"), One.Skin,
					   WearSkin(*Wraith, One.Skin));
			}
			Run.Staged.Add(Wraith);
		}
		return true;
	}

	bool FindTheFloor(FRun& Run)
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			UWorld* World = Context.WorldType == EWorldType::Game ? Context.World() : nullptr;
			const ACataclysmDungeonGameMode* GameMode = World ? World->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
			const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
			ACataclysmPlayerCharacter* Player = Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
			if (GameMode && Player && World->HasBegunPlay() && GameMode->CurrentFloor && GameMode->CurrentFloor->IsBuilt())
			{
				Run.World = World;
				Run.Player = Player;
				Run.Middle = OpenGround(*GameMode->CurrentFloor);
				return true;
			}
		}
		return false;
	}

	ACataclysmWraithCharacter* TheReaper(const FRun& Run)
	{
		for (const TWeakObjectPtr<ACataclysmWraithCharacter>& One : Run.Staged)
		{
			if (One.IsValid() && One->bIsTheReaper)
			{
				return One.Get();
			}
		}
		return nullptr;
	}

	/** The Reaper raises and strikes as its brain orders it in play: the raise, the blow a second later, and its interval. */
	void SwingOneFrame(ACataclysmWraithCharacter& Reaper, int32 Since)
	{
		using Wraith = ACataclysmWraithCharacter;
		const int32 Raise = FMath::RoundToInt(Wraith::ReaperReapWindUpSeconds * FramesPerSecond);
		const int32 Turn = Since % (Raise + FMath::RoundToInt(Wraith::DesignedAttackIntervalSeconds * FramesPerSecond));
		const FVector Feet = Reaper.GetActorLocation() - FVector(0, 0, Reaper.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		if (Turn == 0)
		{
			ACataclysmTelegraphMarker::ShowCone(&Reaper, Feet, Reaper.GetActorForwardVector(), Wraith::ReaperReapRadiusCm,
												Wraith::ReaperReapAngleDegrees, Wraith::ReaperReapWindUpSeconds);
			Reaper.BeginEnemyAbilityWindUp(Wraith::TheReapersReap, nullptr);
		}
		else if (Turn == Raise)
		{
			// AIMED WHERE NOBODY STANDS, so the player is there for the next one too.
			Reaper.UseEnemyAbility(Wraith::TheReapersReap, nullptr, Reaper.GetActorLocation() - Reaper.GetActorForwardVector() * 100.0);
		}
	}

	/** One frame of the film. Answers false when it is over. */
	bool FilmOneFrame(const FRun& Run, int32 Since)
	{
		ACataclysmWraithCharacter* Reaper = TheReaper(Run);
		const FScene& Scene = Run.Scenes[Run.Scene];
		if (!Reaper || Since > FMath::RoundToInt(FilmSeconds * FramesPerSecond))
		{
			return false;
		}
		if (Scene.bSwings)
		{
			SwingOneFrame(*Reaper, Since);
		}
		// AT THE SPEED IT HAS IN PLAY, against a player who walks at the default speed.
		Reaper->GetCharacterMovement()->bRunPhysicsWithNoController = true;
		Reaper->FollowThePlayersWalk(ACataclysmPlayerCharacter::DefaultWalkSpeedCmPerSecond);
		const FVector Way = (Run.Player->GetActorLocation() - Reaper->GetActorLocation()) * FVector(1.0, 1.0, 0.0);
		if (!Scene.bSwings && Way.Size2D() > NearestCm)
		{
			Reaper->SetActorRotation(FRotator(0.0, Way.Rotation().Yaw, 0.0));
			Reaper->AddMovementInput(Way.GetSafeNormal2D(), 1.0f, /*bForce=*/true);
		}
		if (Since % FramesPerFilmPicture == 0)
		{
			FScreenshotRequest::RequestScreenshot(
				Run.Folder / (Scene.Name + (Run.bDark ? TEXT("_dark") : TEXT(""))) / FString::Printf(TEXT("%04d.png"), Since / FramesPerFilmPicture),
				/*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
		}
		return true;
	}

	/** One frame of the cost. Answers false when it is over, and logs it then. */
	bool MeasureOneFrame(FRun& Run, int32 Since)
	{
		ACataclysmWraithCharacter* Reaper = TheReaper(Run);
		const int32 Turn = Since / CostFrames;
		const auto ShowUnit = [&Run](bool bShown)
		{
			if (GEngine->GameViewport && GEngine->GameViewport->IsStatEnabled(TEXT("Unit")) != bShown)
			{
				GEngine->Exec(Run.World.Get(), TEXT("stat unit"));
			}
		};
		ShowUnit(true);
		if (!Reaper || !Reaper->ReaperGlow || Turn >= CostTurns)
		{
			for (int32 On = 0; On < 2; ++On)
			{
				const int32 Frames = FMath::Max(1, Run.Counted[On]);
				UE_LOG(LogCataclysm, Display, TEXT("REAPER SHOTS: cost with the light %s, floor %s: graphics %.1f us, game thread %.1f us, over %d frames"),
					   On ? TEXT("ON") : TEXT("OFF"), Run.bDark ? TEXT("dark") : TEXT("light"), 1000.0 * Run.GpuMs[On] / Frames,
					   1000.0 * Run.GameMs[On] / Frames, Run.Counted[On]);
				Run.GpuMs[On] = Run.GameMs[On] = 0.0;
				Run.Counted[On] = 0;
			}
			ShowUnit(false);
			return false;
		}
		const int32 On = Turn % 2;
		if (Since % CostFrames == 0)
		{
			UMaterialInterface* Outline =
				On ? Cast<UMaterialInterface>(FSoftObjectPath(ACataclysmWraithCharacter::ReaperOutlinePath).TryLoad()) : nullptr;
			const TArray<UMeshComponent*> Parts = {Reaper->GetMesh(), Reaper->Helm, Reaper->Scythe};
			for (UMeshComponent* Part : Parts)
			{
				Part->SetOverlayMaterial(Outline);
			}
			Reaper->ReaperGlow->SetVisibility(On == 1);
			Reaper->ReaperGlow->SetPaused(On == 0);
		}
		else if (Since % CostFrames >= CostFramesLeftOut)
		{
			// THE FIGURES OF `stat unit`, which the engine keeps only while that is shown.
			if (const FStatUnitData* Times = GEngine->GameViewport ? GEngine->GameViewport->GetStatUnitData() : nullptr)
			{
				Run.GpuMs[On] += Times->RawGPUFrameTime[0];
				Run.GameMs[On] += Times->RawGameThreadTime;
				++Run.Counted[On];
			}
		}
		return true;
	}

	bool Tick(float)
	{
		FRun& Run = *GRun;
		if (!Run.bReady)
		{
			Run.bReady = FindTheFloor(Run);
			if (!Run.bReady && FPlatformTime::Seconds() - Run.StartedAt > MostSecondsToAFloor)
			{
				Quit(false, TEXT("no dungeon floor with a player on it appeared; start it on /Game/Maps/L_Dungeon"));
				return false;
			}
			return true;
		}
		UWorld* World = Run.World.Get();
		if (!World || !Run.Player.IsValid())
		{
			Quit(false, TEXT("the player or the floor is gone"));
			return false;
		}
		ClearTheScene(Run, World);
		const FScene& Scene = Run.Scenes[Run.Scene];
		if (Run.Frame == 0 && !Stage(Run, Scene))
		{
			return false;
		}
		const int32 Taken = FMath::RoundToInt(SettleSeconds * FramesPerSecond);
		if (Run.Frame == Taken && ShadersLeft())
		{
			// STAGED AGAIN once they are ready: what has no shader yet is not drawn.
			Run.Frame = 0;
			return true;
		}
		if (Scene.bFilm || Scene.bCost)
		{
			if (Run.Frame < Taken || (Scene.bFilm ? FilmOneFrame(Run, Run.Frame - Taken) : MeasureOneFrame(Run, Run.Frame - Taken)))
			{
				++Run.Frame;
				return true;
			}
			Run.Frame = Taken + 10;
		}
		else if (Run.Frame == Taken)
		{
			FScreenshotRequest::RequestScreenshot(Run.Folder / Scene.Name + (Run.bDark ? TEXT("_dark.png") : TEXT(".png")), /*bInShowUI=*/false,
												  /*bAddFilenameSuffix=*/false);
		}
		if (++Run.Frame <= Taken + 10)
		{
			return true;
		}
		Run.Frame = 0;
		if (++Run.Scene < Run.Scenes.Num())
		{
			return true;
		}
		if (!Run.bDark)
		{
			Run.bDark = true;
			Run.Scene = 0;
			PaintTheGroundDark(Run);
			return true;
		}
		Quit(true, FString::Printf(TEXT("%d pictures"), 2 * Run.Scenes.Num()));
		return false;
	}

	/** After the engine is up and before the first level loads, so the floor is built from these settings. */
	void Prepare()
	{
		GRun = MakeUnique<FRun>();
		GRun->StartedAt = FPlatformTime::Seconds();
		GRun->Scenes = Scenes();
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmReaperShots="), GRun->Folder);
		// ONLY THE SCENES NAMED, when some are: `-Scenes=crowd+between_8m`.
		FString Named;
		TArray<FString> Only;
		if (FParse::Value(FCommandLine::Get(), TEXT("-Scenes="), Named) && Named.ParseIntoArray(Only, TEXT("+")) > 0)
		{
			GRun->Scenes.RemoveAll([&Only](const FScene& One) { return !Only.Contains(One.Name); });
		}
		// A FOLDER OF ITS OWN, because the game saves this run as play does, and those files must not join the player's.
		FString UserFolder;
		if (GRun->Scenes.IsEmpty() || !FParse::Value(FCommandLine::Get(), TEXT("-UserDir="), UserFolder) || UserFolder.IsEmpty())
		{
			Quit(false, TEXT("it needs a scene that exists and -UserDir= naming a folder of its own; tools/reaper_shots.py"));
			return;
		}
		const TPair<const TCHAR*, const TCHAR*> Settings[] = {{TEXT("Cataclysm.DungeonSeed"), TEXT("547")},
															  {TEXT("Cataclysm.DungeonFloor"), TEXT("1")},
															  {TEXT("Cataclysm.DungeonLayout"), TEXT("0")}};
		for (const TPair<const TCHAR*, const TCHAR*>& One : Settings)
		{
			if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(One.Key))
			{
				Variable->Set(One.Value, ECVF_SetByConsole);
			}
		}
		FApp::SetFixedDeltaTime(1.0 / FramesPerSecond);
		FApp::SetUseFixedTimeStep(true);
		FTSTicker::GetCoreTicker().AddTicker(TEXT("CataclysmReaperShots"), 0.0f, &Tick);
	}

	const FDelayedAutoRegisterHelper Register(
		EDelayedRegisterRunPhase::PreObjectSystemReady,
		[]
		{
			FString Folder;
			if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmReaperShots="), Folder))
			{
				FCoreDelegates::GetOnPostEngineInit().AddStatic(&Prepare);
			}
		});
}

#endif // !UE_BUILD_SHIPPING
