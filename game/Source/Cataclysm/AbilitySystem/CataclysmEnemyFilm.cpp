// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Blueprint/UserWidget.h"
#include "Cataclysm.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/MeshComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/CataclysmSaveApply.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * `-CataclysmEnemyFilm=<folder>`: DEVELOPMENT ONLY. Lets creatures attack a player who stands still, saves a picture of every second frame,
 * and quits. `tools/enemy_film.py` starts it and joins the pictures. Written 2026-12-23, because the owner judges effects in movement.
 *
 * THE CREATURES ACT BY THEIR OWN BRAINS, so what is filmed is the attack as it is played: its wind-up, its shot, its warning. Only the
 * player's health is held up, and the interface is taken away.
 *
 * `-CataclysmEnemyFilmScenes=soulfire,cost` films only those. A scene whose name ends in `_near` has the camera as near as the wheel brings
 * it and saves every frame of a ninetieth of a second, so its film runs at a third of the speed. `-CataclysmEnemyFilmGround=14110F` paints
 * the ground in the game's own stone in that colour: no ordinary floor is dark yet. Started on `L_Dungeon` instead of the test map, it
 * films in the widest place of a dungeon floor, always the same one.
 *
 * `cost` SAVES NO PICTURE. It writes what a frame costs while ten attack, in turn with their own effects, with those not drawn, and as every
 * attack looked before. It has no automated test: it is a camera, and its films are its check.
 */
namespace CataclysmEnemyFilm
{
	struct FStand
	{
		const TCHAR* Creature;
		/** From the player, up and to the right as the camera sees it, in centimetres. */
		FVector2D At;
	};
	struct FScene
	{
		const TCHAR* Name;
		TArray<FStand> Creatures;
		float Seconds;
	};

	TArray<FStand> Round(const TCHAR* Creature, int32 Count, float Cm, float FromDegrees)
	{
		TArray<FStand> All;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const double Angle = FMath::DegreesToRadians(FromDegrees + 360.0 * Index / Count);
			All.Add({Creature, FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Cm});
		}
		return All;
	}

	TArray<FScene> Scenes()
	{
		const TCHAR* const Succubus = TEXT("Succubus");
		const TCHAR* const Sentinel = TEXT("Corrupted_Sentinel");
		TArray<FStand> Crowd = Round(TEXT("Imp"), 10, 260.0f, 0.0f);
		Crowd.Append(Round(Succubus, 3, 600.0f, 30.0f));
		TArray<FStand> Ten = Round(Succubus, 5, 620.0f, 0.0f);
		Ten.Append(Round(Sentinel, 5, 620.0f, 36.0f));
		return {
			{TEXT("soulfire"), {{Succubus, FVector2D(120.0, -620.0)}}, 8.0f},
			{TEXT("siege"), {{Sentinel, FVector2D(120.0, -680.0)}}, 8.0f},
			{TEXT("backfires"), {{Sentinel, FVector2D(60.0, -380.0)}}, 5.0f},
			{TEXT("both"), {{Succubus, FVector2D(60.0, -620.0)}, {Sentinel, FVector2D(60.0, 680.0)}}, 8.0f},
			{TEXT("crowd"), Crowd, 6.0f},
			{TEXT("soulfire_near"), {{Succubus, FVector2D(60.0, -330.0)}}, 5.0f},
			{TEXT("siege_near"), {{Sentinel, FVector2D(60.0, -380.0)}}, 5.0f},
			{TEXT("cost"), Ten, 72.0f},
		};
	}

	/** When the one of `backfires` dies. ITS BODY FALLS IN ANY OF ITS DEATHS: the one this effect belongs to is its own new body's. */
	constexpr float BackfiresAtSeconds = 1.0f;

	/** One phase of `cost` lasts this long, and its first second is not counted: what the last one drew is still there. */
	constexpr float PhaseSeconds = 3.0f;
	constexpr const TCHAR* Phases[] = {TEXT("own effects"), TEXT("own effects, not drawn"), TEXT("as before")};
	constexpr float RestSeconds = 2.5f;

	struct FTimes
	{
		TArray<float> Game;
		TArray<float> Graphics;
	};

	struct FRun
	{
		FString Folder;
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ACataclysmPlayerCharacter> Player;
		TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> Staged;
		TArray<FScene> Scenes;
		FVector Middle = FVector::ZeroVector;
		double StartedAt = 0.0;
		/** THE FIRST ROUND IS NOT FILMED, so that every shader is compiled in the second. */
		bool bFilming = false;
		int32 Scene = 0;
		int32 Frame = 0;
		int32 QuietFrames = 0;
		float ArmCm = 0.0f;
		FTimes Times[UE_ARRAY_COUNT(Phases)];
	};
	TUniquePtr<FRun> GRun;

	void Quit(bool bDone, const FString& Why)
	{
		if (bDone)
		{
			UE_LOG(LogCataclysm, Display, TEXT("ENEMY FILM: done. %s"), *Why);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("ENEMY FILM FAILED: %s"), *Why);
		}
		FPlatformMisc::RequestExitWithStatus(/*bForce=*/false, bDone ? 0 : 1);
	}

	void Set(const TCHAR* Name, const TCHAR* Value)
	{
		if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Variable->Set(Value, ECVF_SetByConsole);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("ENEMY FILM: there is no console variable %s"), Name);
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

	bool IsNear(const FScene& Scene)
	{
		return FString(Scene.Name).EndsWith(TEXT("_near"));
	}

	bool IsCost(const FScene& Scene)
	{
		return FCString::Strcmp(Scene.Name, TEXT("cost")) == 0;
	}

	/** A stone of one colour. */
	UMaterialInstanceDynamic* Painted(UWorld& World, const FString& Colour)
	{
		UMaterialInterface* const Stone = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/M_WarlordStone.M_WarlordStone"));
		UMaterialInstanceDynamic* const Made = Stone ? UMaterialInstanceDynamic::Create(Stone, &World) : nullptr;
		if (Made)
		{
			Made->SetVectorParameterValue(TEXT("Color"), FLinearColor(FColor::FromHex(Colour)));
		}
		return Made;
	}

	/** The one who stands for the player is dark grey: white, it was the brightest thing in every picture. */
	void PaintThePlayer(ACataclysmPlayerCharacter& Player, UWorld& World)
	{
		UMaterialInstanceDynamic* const Made = Painted(World, TEXT("4A4B4E"));
		Player.ForEachComponent<USkeletalMeshComponent>(false, [Made](USkeletalMeshComponent* Mesh)
		{
			for (int32 Slot = 0; Made && Slot < Mesh->GetNumMaterials(); ++Slot)
			{
				Mesh->SetMaterial(Slot, Made);
			}
		});
	}

	/** Lays the material a word of the command names on these parts of the dungeon. */
	bool Dress(const TCHAR* Word, std::initializer_list<UMeshComponent*> Parts)
	{
		FString Path;
		if (!FParse::Value(FCommandLine::Get(), Word, Path))
		{
			return true;
		}
		UMaterialInterface* const Stone = LoadObject<UMaterialInterface>(nullptr, *Path);
		if (!Stone)
		{
			Quit(false, FString::Printf(TEXT("%s is not there"), *Path));
			return false;
		}
		for (UMeshComponent* const Part : Parts)
		{
			for (int32 Slot = 0; Part && Slot < Part->GetNumMaterials(); ++Slot)
			{
				Part->SetMaterial(Slot, Stone);
			}
		}
		return true;
	}

	void PaintTheGround(UWorld& World)
	{
		FString Colour;
		if (!FParse::Value(FCommandLine::Get(), TEXT("-CataclysmEnemyFilmGround="), Colour))
		{
			return;
		}
		UMaterialInstanceDynamic* const Made = Painted(World, Colour);
		if (!Made)
		{
			Quit(false, TEXT("there is no stone to paint the ground with"));
			return;
		}
		for (TActorIterator<AActor> It(&World); It; ++It)
		{
			if (!It->IsA<APawn>() && !It->GetOwner())
			{
				It->ForEachComponent<UMeshComponent>(false, [Made](UMeshComponent* Mesh)
				{
					for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
					{
						Mesh->SetMaterial(Slot, Made);
					}
				});
			}
		}
	}

	/** No creature but those of the scene, no interface, and a player who is never killed. */
	void Keep(FRun& Run)
	{
		UWorld* const World = Run.World.Get();
		for (TActorIterator<ACataclysmEnemyCharacter> Creature(World); Creature; ++Creature)
		{
			if (!Run.Staged.Contains(*Creature))
			{
				Creature->Destroy();
			}
		}
		for (TObjectIterator<UUserWidget> Widget; Widget; ++Widget)
		{
			if (Widget->GetWorld() == World && Widget->IsInViewport())
			{
				Widget->RemoveFromParent();
			}
		}
		const APlayerController* const Controller = World->GetFirstPlayerController();
		if (AHUD* const Painted = Controller ? Controller->GetHUD() : nullptr)
		{
			Painted->bShowHUD = false;
		}
		if (UAbilitySystemComponent* const Its = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Run.Player.Get()))
		{
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000000.0f);
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000000.0f);
		}
	}

	bool Stage(FRun& Run, const FScene& Scene)
	{
		ACataclysmPlayerCharacter& Player = *Run.Player;
		FApp::SetFixedDeltaTime(IsNear(Scene) ? 1.0 / 90.0 : 1.0 / 60.0);
		for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Old : Run.Staged)
		{
			if (Old.IsValid())
			{
				Old->Destroy();
			}
		}
		Run.Staged.Reset();
		Player.TeleportTo(Run.Middle, FRotator(0.0f, -90.0f, 0.0f), /*bIsATest=*/false, /*bNoCheck=*/true);
		for (const FStand& One : Scene.Creatures)
		{
			const TSubclassOf<ACataclysmEnemyCharacter> Class = FCataclysmSaveApply::ClassForArchetype(FName(One.Creature));
			FActorSpawnParameters Parameters;
			Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			const FVector Feet = Run.Middle - FVector(0.0, 0.0, Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
			const float Half = Class ? Class->GetDefaultObject<ACataclysmEnemyCharacter>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
			ACataclysmEnemyCharacter* const Creature = Class
				? Run.World->SpawnActor<ACataclysmEnemyCharacter>(Class, Feet + FVector(One.At, Half + 2.0), FVector(-One.At, 0.0).Rotation(), Parameters)
				: nullptr;
			if (!Creature)
			{
				Quit(false, FString::Printf(TEXT("%s could not be made"), One.Creature));
				return false;
			}
			Creature->SetHealth(100000000.0f);
			Run.Staged.Add(Creature);
		}
		if (USpringArmComponent* const Arm = Player.FindComponentByClass<USpringArmComponent>())
		{
			// BY THE GAME'S OWN ZOOM, as the wheel does it: a length written into the boom alone is drawn back at the next tick.
			Run.ArmCm = Run.ArmCm > 0.0f ? Run.ArmCm : Player.GetTargetCameraDistance();
			Player.AddCameraZoom(IsNear(Scene) ? 100.0f : -100.0f);
			if (!IsNear(Scene))
			{
				Player.AddCameraZoom((Player.GetTargetCameraDistance() - Run.ArmCm) / 100.0f);
			}
			Arm->TargetArmLength = Player.GetTargetCameraDistance();
		}
		return true;
	}

	float Middling(TArray<float>& Of)
	{
		Of.Sort();
		return Of.IsEmpty() ? -1.0f : Of[Of.Num() / 2];
	}

	/** The middle of each stretch a phase was measured in, in turn: how far they lie apart says what the figure is worth. */
	FString Each(const TArray<float>& Of, int32 Stretches)
	{
		TArray<FString> All;
		for (int32 Index = 0; Index < Stretches; ++Index)
		{
			TArray<float> One(Of.GetData() + Of.Num() * Index / Stretches, Of.Num() * (Index + 1) / Stretches - Of.Num() * Index / Stretches);
			All.Add(FString::Printf(TEXT("%.2f"), Middling(One)));
		}
		return FString::Join(All, TEXT(" "));
	}

	/** One frame of `cost`, whose clock is the game's own: a sixtieth of a second a frame, however long that takes. */
	void Time(FRun& Run, float Seconds, bool bLast)
	{
		const int32 Phase = FMath::FloorToInt(Seconds / PhaseSeconds) % UE_ARRAY_COUNT(Phases);
		Set(TEXT("Cataclysm.EnemyEffects"), Phase == 2 ? TEXT("0") : TEXT("1"));
		Set(TEXT("ShowFlag.Niagara"), Phase == 1 ? TEXT("0") : TEXT("1"));
		if (!GEngine->GameViewport->IsStatEnabled(TEXT("Unit")))
		{
			GEngine->Exec(Run.World.Get(), TEXT("stat unit"));
		}
		if (const FStatUnitData* const Now = GEngine->GameViewport->GetStatUnitData(); Now && FMath::Fmod(Seconds, PhaseSeconds) > 1.0f)
		{
			Run.Times[Phase].Game.Add(Now->RawGameThreadTime);
			Run.Times[Phase].Graphics.Add(Now->RawGPUFrameTime[0]);
		}
		if (!bLast)
		{
			return;
		}
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Phases); ++Index)
		{
			FTimes& Its = Run.Times[Index];
			const int32 Frames = Its.Game.Num();
			const int32 Stretches = FMath::Max(FMath::RoundToInt(Seconds / (PhaseSeconds * UE_ARRAY_COUNT(Phases))), 1);
			UE_LOG(LogCataclysm, Display, TEXT("ENEMY FILM COST: %s: each stretch: game thread %s, graphics card %s"), Phases[Index],
				   *Each(Its.Game, Stretches), *Each(Its.Graphics, Stretches));
			UE_LOG(LogCataclysm, Display, TEXT("ENEMY FILM COST: %s: in the middle %.3f ms of the game thread and %.3f ms of the graphics card, %d frames, %s round"),
				   Phases[Index], Middling(Its.Game), Middling(Its.Graphics), Frames, Run.bFilming ? TEXT("second") : TEXT("first"));
			Its = FTimes();
		}
		Set(TEXT("Cataclysm.EnemyEffects"), TEXT("1"));
		Set(TEXT("ShowFlag.Niagara"), TEXT("1"));
		GEngine->Exec(Run.World.Get(), TEXT("stat unit"));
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
		UE_LOG(LogCataclysm, Display, TEXT("ENEMY FILM: %d of 187 places round the middle of the dungeon's widest place are open floor"), Most);
		return Best;
	}

	bool Begin(FRun& Run)
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			UWorld* const World = Context.WorldType == EWorldType::Game ? Context.World() : nullptr;
			const APlayerController* const Controller = World && World->HasBegunPlay() ? World->GetFirstPlayerController() : nullptr;
			if (ACataclysmPlayerCharacter* const Player = Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr)
			{
				const bool bInADungeon = World->GetMapName().EndsWith(TEXT("L_Dungeon"));
				const ACataclysmDungeonGameMode* const GameMode = World->GetAuthGameMode<ACataclysmDungeonGameMode>();
				if (bInADungeon && !(GameMode && GameMode->CurrentFloor && GameMode->CurrentFloor->IsBuilt()))
				{
					return false;
				}
				Run.World = World;
				Run.Player = Player;
				Run.Middle = bInADungeon
					? OpenGround(*GameMode->CurrentFloor) + FVector(0.0, 0.0, Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0)
					: Player->GetActorLocation();
				PaintThePlayer(*Player, *World);
				if (bInADungeon)
				{
					const ACataclysmDungeonFloor& Floor = *GameMode->CurrentFloor;
					return Dress(TEXT("-CataclysmEnemyFilmFloor="), {Floor.Ground, Floor.ChamberGround})
						&& Dress(TEXT("-CataclysmEnemyFilmWalls="), {Floor.Walls, Floor.ChamberWalls});
				}
				PaintTheGround(*World);
				return true;
			}
		}
		return false;
	}

	bool Tick(float)
	{
		FRun& Run = *GRun;
		if (!Run.World.IsValid() && !Begin(Run))
		{
			if (FPlatformTime::Seconds() - Run.StartedAt > 900.0)
			{
				Quit(false, TEXT("no world with a player in it appeared"));
				return false;
			}
			return true;
		}
		if (!Run.Player.IsValid())
		{
			Quit(false, TEXT("the player is gone"));
			return false;
		}
		Keep(Run);
		if (Run.bFilming && Run.Scene == 0 && Run.Frame == 0)
		{
			Run.QuietFrames = ShadersLeft() ? 0 : Run.QuietFrames + 1;
			if (Run.QuietFrames < 60)
			{
				return true;
			}
		}
		const FScene& Scene = Run.Scenes[Run.Scene];
		if (Run.Frame == 0 && !Stage(Run, Scene))
		{
			return false;
		}
		const int32 ASecond = IsNear(Scene) ? 90 : 60;
		const int32 APicture = IsNear(Scene) ? 1 : 2;
		const int32 Last = FMath::RoundToInt(Scene.Seconds * ASecond);
		if (FCString::Strcmp(Scene.Name, TEXT("backfires")) == 0 && Run.Frame == FMath::RoundToInt(BackfiresAtSeconds * ASecond))
		{
			for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& One : Run.Staged)
			{
				if (One.IsValid())
				{
					FCataclysmEnemyVisuals::PlayDeath(*One, TEXT("Death_Backfires"));
					One->HandleDeath();
				}
			}
		}
		if (Run.Frame < Last)
		{
			if (IsCost(Scene))
			{
				Time(Run, static_cast<float>(Run.Frame) / ASecond, Run.Frame == Last - 1);
			}
			else if (Run.bFilming && Run.Frame % APicture == 0)
			{
				FScreenshotRequest::RequestScreenshot(Run.Folder / Scene.Name / FString::Printf(TEXT("%04d.png"), Run.Frame / APicture),
													  /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
			}
		}
		else if (Run.Frame == Last)
		{
			// THE ATTACKERS GO AND WHAT THEY LEFT IS SEEN TO END, before the next scene.
			for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& One : Run.Staged)
			{
				if (One.IsValid())
				{
					One->Destroy();
				}
			}
		}
		++Run.Frame;
		if (Run.Frame < Last + FMath::RoundToInt(RestSeconds * ASecond))
		{
			return true;
		}
		Run.Frame = 0;
		if (++Run.Scene < Run.Scenes.Num())
		{
			return true;
		}
		Run.Scene = 0;
		if (!Run.bFilming)
		{
			Run.bFilming = true;
			return true;
		}
		Quit(true, FString::Printf(TEXT("%d scenes"), Run.Scenes.Num()));
		return false;
	}

	void Prepare()
	{
		GRun = MakeUnique<FRun>();
		GRun->StartedAt = FPlatformTime::Seconds();
		GRun->Scenes = Scenes();
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmEnemyFilm="), GRun->Folder);
		FString Wanted;
		if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmEnemyFilmScenes="), Wanted, /*bShouldStopOnSeparator=*/false))
		{
			TArray<FString> Names;
			Wanted.ParseIntoArray(Names, TEXT(","));
			GRun->Scenes.RemoveAll([&Names](const FScene& Scene) { return !Names.Contains(Scene.Name); });
			if (GRun->Scenes.Num() != Names.Num())
			{
				Quit(false, FString::Printf(TEXT("-CataclysmEnemyFilmScenes=%s names a scene there is not"), *Wanted));
				return;
			}
		}
		// A FOLDER OF ITS OWN, because the game saves this run as play does, and those files must not join the player's.
		FString UserFolder;
		if (!FParse::Value(FCommandLine::Get(), TEXT("-UserDir="), UserFolder) || UserFolder.IsEmpty())
		{
			Quit(false, TEXT("it needs -UserDir= naming a folder of its own; tools/enemy_film.py passes it"));
			return;
		}
		// THE DUNGEON FLOOR THE PLAYER'S SKILLS ARE FILMED ON, so the two films can be laid side by side.
		Set(TEXT("Cataclysm.DungeonSeed"), TEXT("547"));
		Set(TEXT("Cataclysm.DungeonFloor"), TEXT("1"));
		Set(TEXT("Cataclysm.DungeonLayout"), TEXT("0"));
		Set(TEXT("t.MaxFPS"), TEXT("0"));
		Set(TEXT("r.VSync"), TEXT("0"));
		FApp::SetFixedDeltaTime(1.0 / 60.0);
		FApp::SetUseFixedTimeStep(true);
		FTSTicker::GetCoreTicker().AddTicker(TEXT("CataclysmEnemyFilm"), 0.0f, &Tick);
	}

	const FDelayedAutoRegisterHelper Register(
		EDelayedRegisterRunPhase::PreObjectSystemReady,
		[]
		{
			FString Folder;
			if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmEnemyFilm="), Folder))
			{
				FCoreDelegates::GetOnPostEngineInit().AddStatic(&Prepare);
			}
		});
}

#endif // !UE_BUILD_SHIPPING
