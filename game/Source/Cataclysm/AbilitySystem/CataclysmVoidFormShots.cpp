// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVoidForm.h"
#include "Blueprint/UserWidget.h"
#include "Cataclysm.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * `-CataclysmVoidForms=<folder>`: DEVELOPMENT ONLY. Shows the Void's forms (`CataclysmVoidForm.h`) in a dungeon room at the game's own
 * camera, among three enemies and a follower and before an enemy's warning, on four floors one after another, saves a picture of every
 * second frame and quits. `tools/void_form_shots.py` starts it and reads the pictures. Written 2026-12-23, because black is hard to see
 * on a dark floor and nobody had seen any of these forms yet.
 *
 * THE FOUR FLOORS: the dungeon's as it is today, a light one, a dark stone and a nearly black one that mirrors, as the Void's own dungeon
 * is planned. Everything is played once unseen first, so that its shaders are compiled. At the end it measures the graphics card with
 * nothing, and with twelve arms and three tears.
 *
 * THE CLOCK GOES A SIXTIETH OF A SECOND A FRAME, however long a picture takes to save. It has no automated test: it is a camera, and its
 * pictures are its check.
 */
namespace CataclysmVoidFormShots
{
	constexpr int32 FramesPerSecond = 60;
	constexpr int32 FramesPerPicture = 2;
	constexpr float SettleSeconds = 0.7f;
	constexpr float TakeSeconds = 8.0f;
	constexpr float RestSeconds = 0.6f;
	constexpr float TearAtSeconds = 1.9f;
	constexpr float ThreadsAtSeconds = 3.2f;
	constexpr float HolesAtSeconds = 5.0f;
	constexpr float MouthAtSeconds = 6.7f;
	constexpr float CostSeconds = 2.5f;
	constexpr double MostSecondsToAFloor = 900.0;

	struct FFloor
	{
		const TCHAR* Name;
		/** sRGB, or null for the dungeon's own. */
		const TCHAR* ColourHex;
		float Rough;
	};
	constexpr FFloor Floors[] = {
		{TEXT("today"), nullptr, 0.0f},
		{TEXT("light"), TEXT("B4B0A8"), 0.9f},
		{TEXT("dark"), TEXT("2A2622"), 0.85f},
		{TEXT("mirror"), TEXT("17102A"), 0.12f},
	};

	/** RIGHT IN THE PICTURE IS +Y, AND UP IS +X. In cm from the middle of the room. */
	const FVector2D EnemiesAt[] = {FVector2D(170.0, 190.0), FVector2D(170.0, -210.0), FVector2D(-120.0, 280.0)};
	const FVector2D FollowerAt(-150.0, -170.0);
	const FVector2D WarningAt(230.0, 0.0);
	constexpr float WarningRadiusCm = 300.0f;

	struct FRun
	{
		FString Folder;
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ACataclysmPlayerCharacter> Player;
		TWeakObjectPtr<ACataclysmDungeonFloor> Room;
		TArray<TWeakObjectPtr<AActor>> Staged;
		TArray<TWeakObjectPtr<ACataclysmVoidForm>> Shown;
		FVector Middle = FVector::ZeroVector;
		double StartedAt = 0.0;
		bool bReady = false;
		bool bFilming = false;
		int32 Floor = 0;
		int32 Frame = 0;
		int32 QuietFrames = 0;
		/** Which part of the cost is measured: -1 not yet, 0 nothing, 1 the forms. */
		int32 Cost = -1;
		TArray<float> GpuMs;
	};
	TUniquePtr<FRun> GRun;

	void Quit(bool bDone, const FString& Why)
	{
		if (bDone)
		{
			UE_LOG(LogCataclysm, Display, TEXT("VOID FORMS: done. %s"), *Why);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("VOID FORMS FAILED: %s"), *Why);
		}
		FPlatformMisc::RequestExitWithStatus(/*bForce=*/false, bDone ? 0 : 1);
	}

	void Set(const TCHAR* Name, const TCHAR* Value)
	{
		if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Variable->Set(Value, ECVF_SetByConsole);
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

	/** The place with the most open floor round it. */
	FVector OpenGround(const ACataclysmDungeonFloor& Floor)
	{
		const FCataclysmFloorPlan& Plan = Floor.GetPlan();
		FVector Best = Floor.EntranceWorld();
		int32 Most = -1;
		for (int32 Index = 0; Index < Plan.Width * Plan.Height; ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			if (!Plan.IsFloor(Cell))
			{
				continue;
			}
			const FVector Here = Floor.WorldOfCell(Cell);
			int32 Open = 0;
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

	/** Nobody but those of the scene, and no interface. */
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
		APlayerController* Controller = World->GetFirstPlayerController();
		if (AHUD* Painted = Controller ? Controller->GetHUD() : nullptr)
		{
			Painted->bShowHUD = false;
		}
	}

	void LayFloor(FRun& Run, const FFloor& Floor)
	{
		UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/Materials/M_Void_TestFloor.M_Void_TestFloor"));
		if (!Floor.ColourHex || !Look || !Run.Room.IsValid())
		{
			if (Floor.ColourHex)
			{
				UE_LOG(LogCataclysm, Error, TEXT("VOID FORMS: M_Void_TestFloor is not there, so the floor %s is today's"), Floor.Name);
			}
			return;
		}
		UMaterialInstanceDynamic* Made = UMaterialInstanceDynamic::Create(Look, Run.Room.Get());
		Made->SetVectorParameterValue(TEXT("Color"), FLinearColor(FColor::FromHex(Floor.ColourHex)));
		Made->SetScalarParameterValue(TEXT("Rough"), Floor.Rough);
		for (UInstancedStaticMeshComponent* Part :
			 {Run.Room->Ground.Get(), Run.Room->ChamberGround.Get(), Run.Room->Walls.Get(), Run.Room->ChamberWalls.Get()})
		{
			if (Part)
			{
				Part->SetMaterial(0, Made);
			}
		}
	}

	FVector Spot(const FRun& Run, const FVector2D& Where, float UpCm = 0.0f)
	{
		return Run.Middle + FVector(Where, UpCm);
	}

	/** Those who stand in the room, for the whole run. */
	bool Stage(FRun& Run)
	{
		ACataclysmPlayerCharacter& Player = *Run.Player;
		Player.TeleportTo(Spot(Run, FVector2D(0.0, 0.0), Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),
						  FRotator(0.0f, 45.0f, 0.0f), /*bIsATest=*/false, /*bNoCheck=*/true);
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const float HalfHeight = GetDefault<ACataclysmImpCharacter>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		for (const FVector2D& At : EnemiesAt)
		{
			ACataclysmEnemyCharacter* Enemy = Run.World->SpawnActor<ACataclysmImpCharacter>(
				ACataclysmImpCharacter::StaticClass(), Spot(Run, At, HalfHeight), (-FVector(At, 0.0)).Rotation(), Parameters);
			if (!Enemy)
			{
				Quit(false, TEXT("an enemy could not be made"));
				return false;
			}
			Enemy->DetachFromControllerPendingDestroy();
			Enemy->GetCharacterMovement()->bRunPhysicsWithNoController = true;
			Enemy->SetHealth(100000000.0f);
			Run.Staged.Add(Enemy);
		}
		ACataclysmMinion* Follower = ACataclysmMinion::Spawn(&Player, Spot(Run, FollowerAt, HalfHeight), 100000.0f, /*bBurns=*/false);
		if (Follower)
		{
			// IT STANDS STILL TOO, so that every floor shows the same scene.
			Follower->DetachFromControllerPendingDestroy();
			Run.Staged.Add(Follower);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("VOID FORMS: no follower could be made; the pictures show none"));
		}
		return true;
	}

	/** Says where on the picture a form stands, for the tool that measures it. */
	void SayWhere(const FRun& Run, const TCHAR* Name, const FVector& Low, const FVector& High)
	{
		const APlayerController* Controller = Run.World->GetFirstPlayerController();
		FVector2D A;
		FVector2D B;
		if (Run.bFilming && Controller && Controller->ProjectWorldLocationToScreen(Low, A) && Controller->ProjectWorldLocationToScreen(High, B))
		{
			UE_LOG(LogCataclysm, Display, TEXT("VOID FORM AT: %s %s %.0f %.0f %.0f %.0f"), Floors[Run.Floor].Name, Name, A.X, A.Y, B.X, B.Y);
		}
	}

	void ShowForms(FRun& Run, TConstArrayView<FCataclysmVoidFormAsk> Asks)
	{
		ACataclysmVoidForm* Made = ACataclysmVoidForm::Show(*Run.Player, Asks);
		if (!Made)
		{
			UE_LOG(LogCataclysm, Error, TEXT("VOID FORMS: nothing was shown; run tools/generate_void_forms.py first"));
			return;
		}
		Run.Shown.Add(Made);
	}

	FCataclysmVoidFormAsk ArmAt(const FRun& Run, const FVector2D& At, const FVector2D& Toward, float LongCm, float ThickCm, float SeeThrough)
	{
		FCataclysmVoidFormAsk Ask;
		Ask.Form = ECataclysmVoidForm::Arm;
		Ask.At = Spot(Run, At);
		Ask.Toward = Spot(Run, Toward);
		Ask.LengthCm = LongCm;
		Ask.SizeCm = ThickCm;
		Ask.SeeThrough = SeeThrough;
		return Ask;
	}

	FCataclysmVoidFormAsk TearFrom(const FVector& From, const FVector& To, float WideCm)
	{
		FCataclysmVoidFormAsk Ask;
		Ask.Form = ECataclysmVoidForm::Tear;
		Ask.At = (From + To) * 0.5;
		Ask.Toward = To;
		Ask.LengthCm = static_cast<float>(FVector::Dist(From, To));
		Ask.SizeCm = WideCm;
		return Ask;
	}

	void Do(FRun& Run, int32 Frame)
	{
		if (Frame == 0)
		{
			ACataclysmTelegraphMarker::ShowCircle(Run.Staged[0].Get() ? Run.Staged[0].Get() : Run.Player.Get(), Spot(Run, WarningAt),
												  WarningRadiusCm, TakeSeconds);
		}
		if (Frame == FMath::RoundToInt(0.2f * FramesPerSecond))
		{
			// ONE SOLID AND ONE DISSOLVED, both tall and before the warning, and three low ones at an enemy's feet.
			TArray<FCataclysmVoidFormAsk> Asks;
			Asks.Add(ArmAt(Run, FVector2D(60.0, 110.0), EnemiesAt[0], 260.0f, 34.0f, 0.0f));
			Asks.Add(ArmAt(Run, FVector2D(60.0, -120.0), EnemiesAt[1], 260.0f, 34.0f, 0.55f));
			for (int32 Low = 0; Low < 3; ++Low)
			{
				const FVector2D Out = FVector2D(45.0, 0.0).GetRotated(Low * 120.0 + 20.0);
				Asks.Add(ArmAt(Run, EnemiesAt[2] + Out, EnemiesAt[2], 85.0f, 13.0f, 0.0f));
				Asks.Last().LateSeconds = Low * 0.06f;
				Asks.Last().Bend = 2.4f;
			}
			for (FCataclysmVoidFormAsk& Ask : Asks)
			{
				Ask.Seconds = 1.6f;
			}
			ShowForms(Run, Asks);
			SayWhere(Run, TEXT("arm"), Asks[0].At, Asks[0].At + FVector(60.0, 40.0, 190.0));
			SayWhere(Run, TEXT("arm_dissolved"), Asks[1].At, Asks[1].At + FVector(60.0, -40.0, 190.0));
			SayWhere(Run, TEXT("arms_low"), Asks[2].At - FVector(60.0, 70.0, 0.0), Asks[2].At + FVector(0.0, 50.0, 70.0));
		}
		if (Frame == FMath::RoundToInt(TearAtSeconds * FramesPerSecond))
		{
			// ONE WIDE AND LEVEL BEFORE THE PLAYER, as Erasure leaves it, and a small one through an enemy.
			const FVector From = Spot(Run, FVector2D(75.0, -140.0), 110.0f);
			const FVector To = Spot(Run, FVector2D(75.0, 140.0), 110.0f);
			const FVector Struck = Spot(Run, EnemiesAt[2], 90.0f);
			TArray<FCataclysmVoidFormAsk> Asks = {TearFrom(From, To, 55.0f),
												  TearFrom(Struck + FVector(-35.0, -45.0, 30.0), Struck + FVector(-35.0, 40.0, -25.0), 22.0f)};
			Asks[0].Seconds = 0.9f;
			Asks[1].Seconds = 0.7f;
			ShowForms(Run, Asks);
			SayWhere(Run, TEXT("tear"), From - FVector(0.0, 0.0, 25.0), To + FVector(0.0, 0.0, 25.0));
		}
		if (Frame == FMath::RoundToInt(ThreadsAtSeconds * FramesPerSecond))
		{
			// TWO ENEMIES ON THREADS TO THE PLAYER'S FEET, and the third with shards in it. Nobody is moved: only the look is judged.
			TArray<FCataclysmVoidFormAsk> Asks;
			for (int32 Index = 0; Index < 2; ++Index)
			{
				FCataclysmVoidFormAsk& Ask = Asks.AddDefaulted_GetRef();
				Ask.Form = ECataclysmVoidForm::Threads;
				Ask.At = Spot(Run, EnemiesAt[Index], 70.0f);
				Ask.Toward = Spot(Run, FVector2D(30.0, 0.0), 25.0f);
				Ask.SizeCm = 4.5f;
				Ask.Seconds = 1.1f;
			}
			FCataclysmVoidFormAsk& Shards = Asks.AddDefaulted_GetRef();
			Shards.Form = ECataclysmVoidForm::Shards;
			Shards.At = Spot(Run, EnemiesAt[2], 75.0f);
			Shards.SizeCm = 60.0f;
			Shards.LengthCm = 130.0f;
			Shards.Seconds = 1.6f;
			ShowForms(Run, Asks);
			SayWhere(Run, TEXT("threads"), Asks[0].Toward, Asks[0].At);
			SayWhere(Run, TEXT("shards"), Asks[2].At - FVector(0.0, 30.0, 50.0), Asks[2].At + FVector(0.0, 30.0, 50.0));
		}
		if (Frame == FMath::RoundToInt(HolesAtSeconds * FramesPerSecond))
		{
			// A DEEP ONE HALF UNDER THE WARNING'S EDGE, which must stay whole over it, and a small flat one.
			TArray<FCataclysmVoidFormAsk> Asks;
			for (const bool bDeep : {true, false})
			{
				FCataclysmVoidFormAsk& Ask = Asks.AddDefaulted_GetRef();
				Ask.Form = ECataclysmVoidForm::Hole;
				Ask.At = Spot(Run, bDeep ? FVector2D(-60.0, 130.0) : FVector2D(-170.0, -60.0));
				Ask.SizeCm = bDeep ? 220.0f : 90.0f;
				Ask.LengthCm = bDeep ? 420.0f : 0.0f;
				Ask.Seconds = 1.5f;
			}
			ShowForms(Run, Asks);
			SayWhere(Run, TEXT("hole"), Asks[0].At - FVector(110.0, 110.0, 0.0), Asks[0].At + FVector(110.0, 110.0, 0.0));
			SayWhere(Run, TEXT("hole_flat"), Asks[1].At - FVector(45.0, 45.0, 0.0), Asks[1].At + FVector(45.0, 45.0, 0.0));
		}
		if (Frame == FMath::RoundToInt(MouthAtSeconds * FramesPerSecond))
		{
			// FROM THE PLAYER'S FIST over the enemy at the right, as Swallow will do it.
			TArray<FCataclysmVoidFormAsk> Asks;
			FCataclysmVoidFormAsk& Ask = Asks.AddDefaulted_GetRef();
			Ask.Form = ECataclysmVoidForm::Mouth;
			Ask.At = Spot(Run, FVector2D(40.0, 45.0), 105.0f);
			Ask.Toward = Spot(Run, EnemiesAt[0], 90.0f);
			Ask.SizeCm = 170.0f;
			Ask.LengthCm = 190.0f;
			Ask.Seconds = 1.0f;
			// AND AN EYE ABOVE THE ENEMY AT THE LEFT, once its model is there.
			FCataclysmVoidFormAsk& Eye = Asks.AddDefaulted_GetRef();
			Eye.Form = ECataclysmVoidForm::Eye;
			Eye.At = Spot(Run, EnemiesAt[1], 250.0f);
			Eye.Toward = Spot(Run, EnemiesAt[1], 90.0f);
			Eye.SizeCm = 80.0f;
			Eye.Seconds = 1.1f;
			ShowForms(Run, Asks);
			SayWhere(Run, TEXT("mouth"), Asks[0].At - FVector(40.0, 60.0, 20.0), Asks[0].Toward + FVector(40.0, 60.0, 90.0));
			SayWhere(Run, TEXT("eye"), Asks[1].At - FVector(0.0, 45.0, 45.0), Asks[1].At + FVector(0.0, 45.0, 45.0));
		}
	}

	/** Answers whether there is more to measure. */
	bool MeasureCost(FRun& Run)
	{
		const int32 Whole = FMath::RoundToInt(CostSeconds * FramesPerSecond);
		if (Run.Frame == 0)
		{
			if (!GEngine->GameViewport->IsStatEnabled(TEXT("Unit")))
			{
				GEngine->Exec(Run.World.Get(), TEXT("stat unit"));
			}
			if (Run.Cost == 1)
			{
				TArray<FCataclysmVoidFormAsk> Asks;
				for (int32 Index = 0; Index < 12; ++Index)
				{
					const FVector2D Out = FVector2D(1.0, 0.0).GetRotated(Index * 30.0);
					Asks.Add(ArmAt(Run, Out * 220.0, Out * 400.0, 300.0f, 34.0f, 0.0f));
				}
				for (int32 Index = 0; Index < 3; ++Index)
				{
					Asks.Add(TearFrom(Spot(Run, FVector2D(-150.0 + 150.0 * Index, -140.0), 110.0f),
									  Spot(Run, FVector2D(-150.0 + 150.0 * Index, 140.0), 110.0f), 55.0f));
				}
				const double Before = FPlatformTime::Seconds();
				ShowForms(Run, Asks);
				UE_LOG(LogCataclysm, Display, TEXT("VOID FORMS COST: twelve arms and three tears are made in %.3f ms of the game thread"),
					   (FPlatformTime::Seconds() - Before) * 1000.0);
			}
		}
		const FStatUnitData* Times = GEngine->GameViewport->GetStatUnitData();
		if (Times && Run.Frame > Whole / 3)
		{
			Run.GpuMs.Add(Times->RawGPUFrameTime[0]);
		}
		if (++Run.Frame < Whole)
		{
			return true;
		}
		Run.GpuMs.Sort();
		UE_LOG(LogCataclysm, Display, TEXT("VOID FORMS COST: %s: median %.3f ms of the graphics card, %d frames"),
			   Run.Cost == 0 ? TEXT("nothing") : TEXT("twelve arms and three tears"), Run.GpuMs.IsEmpty() ? 0.0f : Run.GpuMs[Run.GpuMs.Num() / 2],
			   Run.GpuMs.Num());
		Run.GpuMs.Reset();
		Run.Frame = 0;
		return ++Run.Cost < 2;
	}

	bool FindTheRoom(FRun& Run)
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			UWorld* World = Context.WorldType == EWorldType::Game ? Context.World() : nullptr;
			ACataclysmDungeonGameMode* GameMode = World ? World->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
			const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
			ACataclysmPlayerCharacter* Player = Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
			if (GameMode && Player && World->HasBegunPlay() && GameMode->CurrentFloor && GameMode->CurrentFloor->IsBuilt())
			{
				Run.World = World;
				Run.Player = Player;
				Run.Room = GameMode->CurrentFloor;
				Run.Middle = OpenGround(*GameMode->CurrentFloor);
				Run.bReady = true;
				const ECataclysmVoidForm Forms[] = {ECataclysmVoidForm::Arm, ECataclysmVoidForm::Tear, ECataclysmVoidForm::Threads,
													 ECataclysmVoidForm::Shards, ECataclysmVoidForm::Hole, ECataclysmVoidForm::Mouth,
													 ECataclysmVoidForm::Eye};
				FCataclysmReadyAssets::LoadAhead(ACataclysmVoidForm::FilesOf(Forms), /*bWait=*/true);
				return Stage(Run);
			}
		}
		if (FPlatformTime::Seconds() - Run.StartedAt > MostSecondsToAFloor)
		{
			Quit(false, TEXT("no dungeon floor with a player on it appeared; start it on /Game/Maps/L_Dungeon"));
			return false;
		}
		return true;
	}

	bool Tick(float)
	{
		FRun& Run = *GRun;
		if (!Run.bReady)
		{
			return FindTheRoom(Run);
		}
		UWorld* World = Run.World.Get();
		if (!World || !Run.Player.IsValid())
		{
			Quit(false, TEXT("the player or the floor is gone"));
			return false;
		}
		ClearTheScene(Run, World);
		if (Run.Cost >= 0)
		{
			if (MeasureCost(Run))
			{
				return true;
			}
			Quit(true, TEXT("every floor is filmed and the cost is measured"));
			return false;
		}
		// NOTHING IS FILMED WHILE A SHADER COMPILES, that of a floor just laid included: what is not ready is drawn grey.
		if (Run.bFilming && Run.Frame == 1)
		{
			Run.QuietFrames = ShadersLeft() ? 0 : Run.QuietFrames + 1;
			if (Run.QuietFrames < FramesPerSecond)
			{
				return true;
			}
		}
		const FFloor& Floor = Floors[Run.Floor];
		// THE DUNGEON'S OWN FLOOR IS FILMED FIRST, because what is laid on it stays.
		if (Run.Frame == 0)
		{
			LayFloor(Run, Floor);
		}
		const int32 Settling = FMath::RoundToInt(SettleSeconds * FramesPerSecond);
		const int32 Last = FMath::RoundToInt(TakeSeconds * FramesPerSecond);
		const int32 Frame = Run.Frame - Settling;
		if (Frame >= 0 && Frame < Last)
		{
			Do(Run, Frame);
			if (Run.bFilming && Frame % FramesPerPicture == 0)
			{
				FScreenshotRequest::RequestScreenshot(Run.Folder / Floor.Name / FString::Printf(TEXT("%04d.png"), Frame / FramesPerPicture),
													  /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
			}
		}
		if (++Run.Frame < Settling + Last + FMath::RoundToInt(RestSeconds * FramesPerSecond))
		{
			return true;
		}
		Run.Frame = 0;
		Run.QuietFrames = 0;
		if (!Run.bFilming)
		{
			// ONCE UNSEEN ON TODAY'S FLOOR, which every form and body is drawn on; another floor changes only the floor's own shader.
			Run.bFilming = true;
			return true;
		}
		if (++Run.Floor == UE_ARRAY_COUNT(Floors))
		{
			Run.Cost = 0;
		}
		return true;
	}

	void Prepare()
	{
		GRun = MakeUnique<FRun>();
		GRun->StartedAt = FPlatformTime::Seconds();
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmVoidForms="), GRun->Folder);
		// A FOLDER OF ITS OWN, because the game saves this run as play does, and those files must not join the player's.
		FString UserFolder;
		if (!FParse::Value(FCommandLine::Get(), TEXT("-UserDir="), UserFolder) || UserFolder.IsEmpty())
		{
			Quit(false, TEXT("it needs -UserDir= naming a folder of its own; tools/void_form_shots.py passes it"));
			return;
		}
		Set(TEXT("Cataclysm.DungeonSeed"), TEXT("547"));
		Set(TEXT("Cataclysm.DungeonFloor"), TEXT("1"));
		Set(TEXT("Cataclysm.DungeonLayout"), TEXT("0"));
		FApp::SetFixedDeltaTime(1.0 / FramesPerSecond);
		FApp::SetUseFixedTimeStep(true);
		FTSTicker::GetCoreTicker().AddTicker(TEXT("CataclysmVoidForms"), 0.0f, &Tick);
	}

	const FDelayedAutoRegisterHelper Register(
		EDelayedRegisterRunPhase::PreObjectSystemReady,
		[]
		{
			FString Folder;
			if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmVoidForms="), Folder))
			{
				FCoreDelegates::GetOnPostEngineInit().AddStatic(&Prepare);
			}
		});
}

#endif // !UE_BUILD_SHIPPING
