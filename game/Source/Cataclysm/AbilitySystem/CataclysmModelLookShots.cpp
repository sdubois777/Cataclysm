// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmModelLookShots.h"
#include "AbilitySystem/CataclysmModelLookStore.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Blueprint/UserWidget.h"
#include "Cataclysm.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkyLight.h"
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

namespace CataclysmModelLookShots
{
	constexpr int32 FramesPerSecond = 60;
	constexpr int32 FramesPerPicture = 2;
	constexpr float SettleSeconds = 0.7f;
	constexpr float RestSeconds = 0.6f;
	constexpr float CostSeconds = 2.5f;
	/** One strike on twelve, so many times and so far apart. ALL TWELVE TOGETHER MAY TAKE ONE MILLISECOND (the coordinator, 2026-12-23). */
	constexpr int32 StrikesOnTwelve = 7;
	/** A strike's work is looked for in so many frames from its own: what is made new may be spread over three, and is sent on as a frame ends. */
	constexpr int32 FramesOfAStrike = 5;
	constexpr float StrikeOnTwelveEverySeconds = 1.0f;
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
		// THE HARD CASE FOR WHAT IS BLACK (the coordinator, 2026-12-23): it must be read by its wet edge and by its movement.
		{TEXT("black"), TEXT("0E0C0B"), 0.85f},
	};

	/** FOR A LIST IN THE DUNGEON'S LIGHT, and alone there. Its colour is only for a room without the film's stone: with this light it is as bright. */
	constexpr FFloor DungeonFloor[] = {{TEXT("dungeon"), TEXT("4A4742"), 0.9f}};

	TConstArrayView<FFloor> FloorsOf(const FList& List)
	{
		return List.bInTheDungeonsLight ? MakeConstArrayView(DungeonFloor) : MakeConstArrayView(Floors);
	}

	TArray<FList>& Lists()
	{
		static TArray<FList> All;
		return All;
	}

	struct FRun : FStage
	{
		FString Folder;
		FList List;
		TWeakObjectPtr<ACataclysmDungeonFloor> Room;
		double StartedAt = 0.0;
		bool bReady = false;
		int32 FloorNumber = 0;
		int32 Frame = 0;
		int32 QuietFrames = 0;
		/** Which part of the cost is measured: -1 not yet, 0 nothing, 1 the list's costliest, 2 one strike on twelve enemies. */
		int32 Cost = -1;
		TArray<float> GpuMs;
		/** The game thread's whole time of each frame while strikes on twelve are measured. */
		TArray<float> GameMs;
		TArray<TWeakObjectPtr<AActor>> Twelve;
	};
	TUniquePtr<FRun> GRun;

	void Quit(bool bDone, const FString& Why)
	{
		if (bDone)
		{
			UE_LOG(LogCataclysm, Display, TEXT("MODEL LOOKS: done. %s"), *Why);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("MODEL LOOKS FAILED: %s"), *Why);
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

	/** THE LIGHT CHOSEN FOR THE DUNGEONS on 2026-12-23, as `CataclysmDungeonLightShots.cpp` of feat/dungeon-light-and-stone lays it on. */
	void WearTheDungeonsLight(UWorld* World)
	{
		int32 Lights = 0;
		for (TActorIterator<ADirectionalLight> Sun(World); Sun; ++Sun)
		{
			Sun->SetActorRotation(FRotator(-45.0f, 150.0f, 0.0f));
			Sun->GetLightComponent()->SetIntensity(3.5355f);
			Sun->GetLightComponent()->SetLightColor(FLinearColor(1.0f, 0.93f, 0.84f));
			++Lights;
		}
		for (TActorIterator<ASkyLight> Sky(World); Sky; ++Sky)
		{
			Sky->GetLightComponent()->SetIntensity(8.32f);
			Sky->GetLightComponent()->SetLightColor(FLinearColor(1.0f, 0.78f, 0.58f));
			++Lights;
		}
		if (Lights != 2)
		{
			UE_LOG(LogCataclysm, Error, TEXT("MODEL LOOKS: %d lights were set and not 2, so this is not the dungeon's light"), Lights);
		}
	}

	void PaintGrey(USkeletalMeshComponent& Body, const TCHAR* ColourHex)
	{
		UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/Materials/M_FX_TestFloor.M_FX_TestFloor"));
		if (!Look || !Look->CheckMaterialUsage_Concurrent(MATUSAGE_SkeletalMesh))
		{
			UE_LOG(LogCataclysm, Error, TEXT("MODEL LOOKS: M_FX_TestFloor is not there or not made for bodies, so a body is not grey"));
			return;
		}
		UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Look, &Body);
		Paint->SetVectorParameterValue(TEXT("Color"), FLinearColor(FColor::FromHex(ColourHex)));
		Paint->SetScalarParameterValue(TEXT("Rough"), 0.6f);
		for (int32 Slot = 0; Slot < Body.GetNumMaterials(); ++Slot)
		{
			Body.SetMaterial(Slot, Paint);
		}
	}

	void LayFloor(FRun& Run, const FFloor& Floor)
	{
		if (Run.List.bInTheDungeonsLight && Run.Room.IsValid())
		{
			WearTheDungeonsLight(Run.World.Get());
			// THE STONE ITSELF, when somebody has copied `Content/Models/Dungeon` here: it is not in this branch (2026-12-24). `Content/Film` holds an
			// older one with larger, paler slabs, on which the sunlit floor is at 102 of 255 instead of 60 to 75.
			UMaterialInterface* const Stone[] = {LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Models/Dungeon/M_Dungeon_Floor.M_Dungeon_Floor")),
												 LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Models/Dungeon/M_Dungeon_Wall.M_Dungeon_Wall"))};
			UInstancedStaticMeshComponent* const Parts[2][2] = {{Run.Room->Ground.Get(), Run.Room->ChamberGround.Get()},
																{Run.Room->Walls.Get(), Run.Room->ChamberWalls.Get()}};
			if (Stone[0] && Stone[1])
			{
				for (int32 Kind = 0; Kind < 2; ++Kind)
				{
					for (UInstancedStaticMeshComponent* Part : Parts[Kind])
					{
						if (Part)
						{
							Part->SetMaterial(0, Stone[Kind]);
						}
					}
				}
				return;
			}
			UE_LOG(LogCataclysm, Display, TEXT("MODEL LOOKS: the dungeon's own stone is not there, so the floor is plain"));
		}
		UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/Materials/M_FX_TestFloor.M_FX_TestFloor"));
		if (!Floor.ColourHex || !Look || !Run.Room.IsValid())
		{
			if (Floor.ColourHex)
			{
				UE_LOG(LogCataclysm, Error, TEXT("MODEL LOOKS: M_FX_TestFloor is not there, so the floor %s is today's"), Floor.Name);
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

	/** One that stands still and looks at the player. An Imp when no class is given. */
	AActor* StandAnEnemy(FRun& Run, const FVector2D& At, UClass* Class = nullptr)
	{
		const bool bImp = !Class || Class == ACataclysmImpCharacter::StaticClass();
		Class = Class ? Class : ACataclysmImpCharacter::StaticClass();
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const float HalfHeight = CastChecked<ACharacter>(Class->GetDefaultObject())->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		ACataclysmEnemyCharacter* Enemy = Run.World->SpawnActor<ACataclysmEnemyCharacter>(
			Class, Run.Spot(At, HalfHeight), (-FVector(At, 0.0)).Rotation(), Parameters);
		if (Enemy)
		{
			Enemy->DetachFromControllerPendingDestroy();
			Enemy->GetCharacterMovement()->bRunPhysicsWithNoController = true;
			Enemy->SetHealth(100000000.0f);
			// WHERE ITS ART IS NOT INSTALLED it wears the player's figure and pose instead of a cylinder, which hid what stood in or behind it
			// and says nothing of how large a look is on a body.
			USkeletalMeshComponent* Body = Enemy->GetMesh();
			USkeletalMeshComponent* Players = Run.Player->GetMesh();
			if (Body && Players && Players->GetSkeletalMeshAsset() && !Body->GetSkeletalMeshAsset())
			{
				Body->SetSkeletalMesh(Players->GetSkeletalMeshAsset());
				Body->SetRelativeLocationAndRotation(FVector(0.0, 0.0, -HalfHeight), Players->GetRelativeRotation());
				Body->SetLeaderPoseComponent(Players);
				Body->SetVisibility(true);
				if (Enemy->PlaceholderBody)
				{
					Enemy->PlaceholderBody->SetVisibility(false);
				}
				UMaterialInterface* Dark = bImp ? nullptr : LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/Materials/M_FX_TestFloor.M_FX_TestFloor"));
				// A material that was not saved for bodies is replaced by the engine's grey one in a running game, so it would paint nothing.
				Dark = Dark && Dark->CheckMaterialUsage_Concurrent(MATUSAGE_SkeletalMesh) ? Dark : nullptr;
				if (Dark)
				{
					// ANOTHER CREATURE IS ASKED FOR BECAUSE IT IS DARK, so the figure that stands in for it is dark too.
					UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Dark, Enemy);
					Paint->SetVectorParameterValue(TEXT("Color"), FLinearColor(FColor::FromHex(TEXT("2A2420"))));
					Paint->SetScalarParameterValue(TEXT("Rough"), 0.7f);
					for (int32 Slot = 0; Slot < Body->GetNumMaterials(); ++Slot)
					{
						Body->SetMaterial(Slot, Paint);
					}
				}
				UE_LOG(LogCataclysm, Display, TEXT("MODEL LOOKS: the body of %s is not installed; it wears the player's figure%s"), *Class->GetName(),
					   Dark ? TEXT(", painted dark") : TEXT(", not painted"));
			}
			else if (!bImp)
			{
				UE_LOG(LogCataclysm, Display, TEXT("MODEL LOOKS: %s stands there in its own body"), *Class->GetName());
			}
			Run.Staged.Add(Enemy);
		}
		return Enemy;
	}

	/** Those who stand in the room, for the whole run. */
	bool SetTheStage(FRun& Run)
	{
		ACataclysmPlayerCharacter& Player = *Run.Player;
		Player.TeleportTo(Run.Spot(FVector2D(0.0, 0.0), Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),
						  FRotator(0.0f, 45.0f, 0.0f), /*bIsATest=*/false, /*bNoCheck=*/true);
		const float HalfHeight = GetDefault<ACataclysmImpCharacter>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		for (int32 Which = 0; Which < UE_ARRAY_COUNT(EnemiesAt); ++Which)
		{
			if (!StandAnEnemy(Run, EnemiesAt[Which], Run.List.WhoStandsAt ? Run.List.WhoStandsAt(Which) : nullptr))
			{
				Quit(false, TEXT("an enemy could not be made"));
				return false;
			}
		}
		ACataclysmMinion* Follower = ACataclysmMinion::Spawn(&Player, Run.Spot(FollowerAt, HalfHeight), 100000.0f, /*bBurns=*/false);
		if (Follower)
		{
			// IT STANDS STILL TOO, so that every floor shows the same scene.
			Follower->DetachFromControllerPendingDestroy();
			Run.Staged.Add(Follower);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("MODEL LOOKS: no follower could be made; the pictures show none"));
		}
		if (Run.List.bInTheDungeonsLight)
		{
			for (const TWeakObjectPtr<AActor>& One : Run.Staged)
			{
				const ACharacter* Body = Cast<ACharacter>(One.Get());
				if (Body && Body->GetMesh())
				{
					PaintGrey(*Body->GetMesh(), TEXT("4C4C4F"));
				}
			}
			PaintGrey(*Player.GetMesh(), TEXT("4C4C4F"));
		}
		return true;
	}

	void FStage::SayWhere(const TCHAR* Name, const FVector& Low, const FVector& High) const
	{
		const APlayerController* Controller = World->GetFirstPlayerController();
		FVector2D A;
		FVector2D B;
		if (bFilming && Controller && Controller->ProjectWorldLocationToScreen(Low, A) && Controller->ProjectWorldLocationToScreen(High, B))
		{
			UE_LOG(LogCataclysm, Display, TEXT("MODEL LOOK AT: %s %s %.0f %.0f %.0f %.0f"), Floor, Name, A.X, A.Y, B.X, B.Y);
		}
	}

	void FStage::Expect(const ACataclysmModelLook* Shown, const TCHAR* What) const
	{
		if (!Shown)
		{
			UE_LOG(LogCataclysm, Error, TEXT("MODEL LOOKS: nothing was shown of %s; have its models and materials been made?"), What);
		}
	}

	FAdds::FAdds(const FList& List)
	{
		Lists().Add(List);
	}

	void Do(FRun& Run, int32 Frame)
	{
		if (Frame == 0 && !Run.List.bInTheDungeonsLight)
		{
			ACataclysmTelegraphMarker::ShowCircle(Run.Staged[0].Get() ? Run.Staged[0].Get() : Run.Player.Get(), Run.Spot(WarningAt),
												  WarningRadiusCm, Run.List.Seconds);
		}
		for (const FMoment& Moment : Run.List.Moments)
		{
			if (Frame == FMath::RoundToInt(Moment.AtSeconds * FramesPerSecond))
			{
				Moment.Show(Run);
			}
		}
	}

	/** One strike on twelve enemies, each with a look of its own in the same frame. Answers whether there is more to measure. */
	bool MeasureTwelve(FRun& Run)
	{
		const int32 Every = FMath::RoundToInt(StrikeOnTwelveEverySeconds * FramesPerSecond);
		if (!Run.List.OnOneBody)
		{
			return false;
		}
		if (const FStatUnitData* Times = GEngine->GameViewport->GetStatUnitData())
		{
			Run.GameMs.Add(Times->RawGameThreadTime);
		}
		if (Run.Frame > Every && Run.Frame % Every == FramesOfAStrike && Run.GameMs.Num() > FramesOfAStrike + 20)
		{
			// THE WHOLE FRAME, because `Show` alone does not know what its looks cost when the frame ends.
			const TArray<float> Its(Run.GameMs.GetData() + Run.GameMs.Num() - FramesOfAStrike, FramesOfAStrike);
			TArray<float> Quiet(Run.GameMs.GetData() + Run.GameMs.Num() - FramesOfAStrike - 20, 20);
			Quiet.Sort();
			UE_LOG(LogCataclysm, Display, TEXT("MODEL LOOKS COST: the longest of its %d frames took %.3f ms of the game thread, and the 20 before it %.3f in the middle"),
				   FramesOfAStrike, FMath::Max(Its), Quiet[Quiet.Num() / 2]);
		}
		if (Run.Frame == 0)
		{
			for (int32 Index = 0; Index < ACataclysmModelLook::MostEnemies; ++Index)
			{
				Run.Twelve.Add(StandAnEnemy(Run, FVector2D(330.0, 0.0).GetRotated(Index * 360.0 / ACataclysmModelLook::MostEnemies)));
			}
		}
		else if (Run.Frame % Every == 0)
		{
			int32 Shown = 0;
			// WHAT IS THERE ALREADY, because the time grew from one strike to the next (Death's run of 2026-12-23).
			int32 There = 0;
			for (TActorIterator<ACataclysmModelLook> Look(Run.World.Get()); Look; ++Look)
			{
				++There;
			}
			const UCataclysmModelLookStore* Store = Run.World->GetSubsystem<UCataclysmModelLookStore>();
			const int32 InTheStore = Store ? Store->Num() : 0;
			FCataclysmModelLookSpent::Now = {};
			const double Before = FPlatformTime::Seconds();
			for (const TWeakObjectPtr<AActor>& Body : Run.Twelve)
			{
				Shown += Body.IsValid() && Run.List.OnOneBody(Run, *Body) ? 1 : 0;
			}
			const double Ms = (FPlatformTime::Seconds() - Before) * 1000.0;
			UE_LOG(LogCataclysm, Display, TEXT("MODEL LOOKS COST: one strike on %d enemies, %s on each: %.3f ms of the game thread, time %d of %d"), Shown,
				   Run.List.OnOneBodyIs, Ms, Run.Frame / Every, StrikesOnTwelve);
			const FCataclysmModelLookSpent& Spent = FCataclysmModelLookSpent::Now;
			UE_LOG(LogCataclysm, Display,
				   TEXT("MODEL LOOKS COST: of that the actors %.3f ms, components and materials %.3f, into the world %.3f, onto the body %.3f; %d looks were there before, %d of them in the store"),
				   Spent.Actor, Spent.PartsAndPaints, Spent.IntoTheWorld, Spent.OntoTheBody, There, InTheStore);
		}
		return Run.Frame++ < Every * StrikesOnTwelve + FramesOfAStrike;
	}

	/** Answers whether there is more to measure. */
	bool MeasureCost(FRun& Run)
	{
		if (Run.Cost == 2)
		{
			return MeasureTwelve(Run);
		}
		const int32 Whole = FMath::RoundToInt(CostSeconds * FramesPerSecond);
		if (Run.Frame == 0)
		{
			if (!GEngine->GameViewport->IsStatEnabled(TEXT("Unit")))
			{
				GEngine->Exec(Run.World.Get(), TEXT("stat unit"));
			}
			if (Run.Cost == 1)
			{
				const double Before = FPlatformTime::Seconds();
				Run.List.Costliest(Run);
				UE_LOG(LogCataclysm, Display, TEXT("MODEL LOOKS COST: %s: made in %.3f ms of the game thread"), Run.List.CostliestIs,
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
		UE_LOG(LogCataclysm, Display, TEXT("MODEL LOOKS COST: %s: median %.3f ms of the graphics card, %d frames"),
			   Run.Cost == 0 ? TEXT("nothing") : Run.List.CostliestIs, Run.GpuMs.IsEmpty() ? 0.0f : Run.GpuMs[Run.GpuMs.Num() / 2],
			   Run.GpuMs.Num());
		Run.GpuMs.Reset();
		Run.Frame = 0;
		++Run.Cost;
		return true;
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
				FCataclysmReadyAssets::LoadAhead(Run.List.Files(), /*bWait=*/true);
				return SetTheStage(Run);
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
		const TConstArrayView<FFloor> Its = FloorsOf(Run.List);
		const FFloor& Floor = Its[Run.FloorNumber];
		// THE DUNGEON'S OWN FLOOR IS FILMED FIRST, because what is laid on it stays.
		Run.Floor = Floor.Name;
		if (Run.Frame == 0)
		{
			LayFloor(Run, Floor);
		}
		const int32 Settling = FMath::RoundToInt(SettleSeconds * FramesPerSecond);
		const int32 Last = FMath::RoundToInt(Run.List.Seconds * FramesPerSecond);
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
		if (++Run.FloorNumber == Its.Num())
		{
			Run.Cost = 0;
		}
		return true;
	}

	void Prepare()
	{
		GRun = MakeUnique<FRun>();
		GRun->StartedAt = FPlatformTime::Seconds();
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmModelLooks="), GRun->Folder);
		FString Name;
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmLooksOf="), Name);
		const FList* List = Lists().FindByPredicate([&Name](const FList& One) { return Name == One.Name; });
		if (!List)
		{
			Quit(false, FString::Printf(TEXT("no list of looks is called \"%s\"; -CataclysmLooksOf= names one"), *Name));
			return;
		}
		GRun->List = *List;
		// A FOLDER OF ITS OWN, because the game saves this run as play does, and those files must not join the player's.
		FString UserFolder;
		if (!FParse::Value(FCommandLine::Get(), TEXT("-UserDir="), UserFolder) || UserFolder.IsEmpty())
		{
			Quit(false, TEXT("it needs -UserDir= naming a folder of its own; tools/model_look_shots.py passes it"));
			return;
		}
		Set(TEXT("Cataclysm.DungeonSeed"), TEXT("547"));
		Set(TEXT("Cataclysm.DungeonFloor"), TEXT("1"));
		Set(TEXT("Cataclysm.DungeonLayout"), TEXT("0"));
		FApp::SetFixedDeltaTime(1.0 / FramesPerSecond);
		FApp::SetUseFixedTimeStep(true);
		FTSTicker::GetCoreTicker().AddTicker(TEXT("CataclysmModelLooks"), 0.0f, &Tick);
	}

	const FDelayedAutoRegisterHelper Register(
		EDelayedRegisterRunPhase::PreObjectSystemReady,
		[]
		{
			FString Folder;
			if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmModelLooks="), Folder))
			{
				FCoreDelegates::GetOnPostEngineInit().AddStatic(&Prepare);
			}
		});
}

#endif // !UE_BUILD_SHIPPING
