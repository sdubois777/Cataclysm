// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Cataclysm.h"
#include "Character/CataclysmClingingVoidlings.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmVoidlingCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmFloorHazardSource.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Items/CataclysmItem.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/PhysicsConstraintTemplate.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "Player/CataclysmPlayerState.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * `-CataclysmBodyFilm=<folder>`: DEVELOPMENT ONLY. Shows the Voidling's own body on a floor of the Void beside the body it
 * has today, saves a picture of every second frame, and quits. `tools/body_film.py` starts it and joins the pictures.
 * Written 2026-12-23, because the owner judges the body in the game and not in the program it was made in.
 *
 * ONE RUN FILMS THE TAKES named after `-Takes=`, all of them without it. `-Things=<asset>@<x>,<y>,<yaw>,<scale>;...` stands
 * static meshes on the floor for the take `things`. With `-Measure` nothing is filmed: twenty Voidlings fight the player
 * with today's body, with their own and with their own and three physics parts, three times each, and the log says what a
 * frame cost.
 *
 * THE CLOCK GOES A SIXTIETH OF A SECOND A FRAME while filming, however long a picture takes to save. It has no automated
 * test: it is a camera, and its films are its check.
 */
namespace CataclysmBodyFilm
{
	constexpr int32 FramesPerSecond = 60;
	constexpr int32 FramesPerPicture = 2;
	constexpr double MostSecondsToAFloor = 900.0;
	constexpr int32 MeasuredVoidlings = 20;
	constexpr int32 MeasuredFrames = 600;
	constexpr int32 FramesBeforeMeasuring = 240;
	constexpr int32 MeasuredRounds = 3;

	/** Which body a Voidling of a take wears: a number of its own bodies, or today's. */
	constexpr int32 Today = -1;

	enum class EDoes : uint8
	{
		Stands,
		/** Its own brain runs it at the player, as in play. */
		Fights,
		/** Runs to `RunsTo` and swings there at the air. */
		RunsAndSwings,
		/** Runs to `RunsTo` and on, past the edge of the picture. */
		RunsPast,
		/** Stands until `After` and then runs at the player, to cling where the take lets it. */
		RunsAtThePlayer,
		/** One of the rest: each stands where it is put, and from `After` on shows what is done to it. */
		Climbs,
		Swings,
		IsStruck,
		IsStunned,
		IsKnockedDown,
		IsDragged,
		IsFrightened,
	};

	struct FOne
	{
		int32 Body = Today;
		FVector2D At = FVector2D::ZeroVector;
		float Yaw = 180.0f;
		EDoes Does = EDoes::Stands;
		FVector2D RunsTo = FVector2D::ZeroVector;
		float After = 0.0f;
		/** How many of its five blows it has already behind it, so that two show all five in a short film. */
		int32 BlowsBefore = 0;
	};

	struct FTake
	{
		const TCHAR* Name = nullptr;
		float Seconds = 0.0f;
		FVector2D PlayerAt = FVector2D::ZeroVector;
		/** The game's own camera at this many cm; zero for a camera of the film's own. */
		float GameCameraCm = 0.0f;
		/** The film's camera: where it stands from what it looks at, which is the first Voidling or the scene's middle. */
		FVector EyeFrom = FVector::ZeroVector;
		bool bFollows = false;
		bool bPlayerSeen = true;
		bool bThings = false;
		TArray<FOne> Cast;
		/** Those that reach the player cling, as on any floor but this one. */
		bool bTheyCling = false;
		/** When the player walks into the light that lies to its right, in seconds; never when below nought. */
		float WalksIntoTheLight = -1.0f;
		/** When one blow of the player kills all of them; never when below nought. */
		float TheyDie = -1.0f;
	};

	/** Where that light lies from the scene's middle. */
	const FVector2D LightAt(0.0, 430.0);

	/** RIGHT IN THE PICTURE IS +Y, and the game's camera looks along +X. */
	TArray<FTake> Takes()
	{
		using FAt = FVector2D;
		TArray<FTake> All;
		All.Add({TEXT("beside"), 3.0f, FAt(-60.0, 0.0), 800.0f, FVector::ZeroVector, false, true, false,
				 {FOne{Today, FAt(90.0, -110.0), 200.0f}, FOne{0, FAt(90.0, 110.0), 160.0f}}});
		All.Add({TEXT("beside_near"), 3.0f, FAt(-60.0, 0.0), 500.0f, FVector::ZeroVector, false, true, false,
				 {FOne{Today, FAt(90.0, -110.0), 200.0f}, FOne{0, FAt(90.0, 110.0), 160.0f}}});
		All.Add({TEXT("fight"), 6.0f, FAt(0.0, 0.0), 800.0f, FVector::ZeroVector, false, true, false,
				 {FOne{Today, FAt(330.0, -420.0), 180.0f, EDoes::Fights}, FOne{0, FAt(330.0, 420.0), 180.0f, EDoes::Fights}}});
		for (const int32 Body : {0, Today})
		{
			All.Add({Body == Today ? TEXT("near_today") : TEXT("near_own"), 6.0f, FAt(-1200.0, 0.0), 0.0f,
					 FVector(-250.0, 60.0, 130.0), true, false, false,
					 {FOne{Body, FAt(0.0, -420.0), 90.0f, EDoes::RunsAndSwings, FAt(0.0, 220.0)}}});
		}
		All.Add({TEXT("portrait"), 2.0f, FAt(-1200.0, 0.0), 0.0f, FVector(-210.0, 60.0, 70.0), false, false, false,
				 {FOne{0, FAt(0.0, 0.0), 180.0f}}});
		FTake Pack{TEXT("pack"), 7.0f, FAt(-60.0, 0.0), 800.0f, FVector::ZeroVector, false, true, false, {}};
		for (int32 Each = 0; Each < 8; ++Each)
		{
			Pack.Cast.Add(FOne{Each, FAt(330.0 + 120.0 * (Each % 2), -490.0 + 140.0 * Each), 180.0f, EDoes::Fights});
		}
		All.Add(Pack);
		// WHAT THE OWNER JUDGES THE MOVEMENTS BY, all at the game's own camera; those at the end of the list from 5 m as well.
		FTake Runs{TEXT("runs"), 1.8f, FAt(-60.0, 0.0), 800.0f, FVector::ZeroVector, false, true, false, {}};
		for (int32 Each = 0; Each < 5; ++Each)
		{
			const double Row = 110.0 + 95.0 * Each;
			Runs.Cast.Add(FOne{Each, FAt(Row, -560.0 - 110.0 * (Each * 3 % 5)), 90.0f, EDoes::RunsPast, FAt(Row, 2600.0)});
		}
		All.Add(Runs);
		// EVERY OTHER MOVEMENT ONCE, all at the same time: two rows, and the frightened one before them.
		FTake Moves{TEXT("moves"), 3.5f, FAt(-60.0, 0.0), 800.0f, FVector::ZeroVector, false, true, false, {}};
		Moves.Cast = {
			FOne{0, FAt(420.0, -450.0), 180.0f, EDoes::Climbs, FAt::ZeroVector, 0.2f},
			FOne{1, FAt(420.0, -150.0), 180.0f, EDoes::IsStunned, FAt::ZeroVector, 0.6f},
			FOne{2, FAt(420.0, 150.0), 180.0f, EDoes::IsKnockedDown, FAt::ZeroVector, 0.6f},
			FOne{3, FAt(420.0, 450.0), 180.0f, EDoes::IsStruck, FAt::ZeroVector, 0.4f},
			FOne{4, FAt(170.0, -430.0), 180.0f, EDoes::Swings, FAt::ZeroVector, 0.1f},
			FOne{5, FAt(170.0, -190.0), 180.0f, EDoes::Swings, FAt::ZeroVector, 0.4f, 3},
			FOne{6, FAt(190.0, 480.0), -90.0f, EDoes::IsDragged, FAt(190.0, 130.0), 0.8f},
			FOne{7, FAt(-60.0, 150.0), 90.0f, EDoes::IsFrightened, FAt::ZeroVector, 1.2f},
		};
		All.Add(Moves);
		FTake Cling{TEXT("cling"), 6.9f, FAt(-40.0, 0.0), 800.0f, FVector::ZeroVector, false, true, false, {}};
		Cling.bTheyCling = true;
		Cling.WalksIntoTheLight = 3.5f;
		Cling.Cast.Add(FOne{0, FAt(420.0, -520.0), 130.0f, EDoes::RunsAtThePlayer, FAt::ZeroVector, 0.1f});
		for (int32 Each = 0; Each < 4; ++Each)
		{
			Cling.Cast.Add(FOne{Each + 1, FAt(520.0 - 40.0 * (Each % 2), -420.0 + 280.0 * Each), 180.0f, EDoes::RunsAtThePlayer,
								FAt::ZeroVector, 1.3f + 0.2f * Each});
		}
		All.Add(Cling);
		FTake Dies{TEXT("dies"), 2.8f, FAt(-60.0, 0.0), 800.0f, FVector::ZeroVector, false, true, false, {}};
		Dies.TheyDie = 0.95f;
		for (int32 Each = 0; Each < 3; ++Each)
		{
			// PAST the player and not at them, so that the three fall side by side and none on another.
			const double Lane = -230.0 + 230.0 * Each;
			Dies.Cast.Add(FOne{Each + 5, FAt(640.0, Lane), 180.0f, EDoes::RunsPast, FAt(-900.0, Lane)});
		}
		All.Add(Dies);
		for (FTake Near : {Runs, Moves, Dies})
		{
			Near.Name = Near.Name == Runs.Name ? TEXT("runs_near") : Near.Name == Moves.Name ? TEXT("moves_near") : TEXT("dies_near");
			Near.GameCameraCm = 500.0f;
			All.Add(MoveTemp(Near));
		}
		All.Add({TEXT("things"), 2.0f, FAt(-250.0, 0.0), 1000.0f, FVector::ZeroVector, false, true, true, {}});
		All.Add({TEXT("things_near"), 2.0f, FAt(-1200.0, 0.0), 0.0f, FVector(-820.0, 0.0, 520.0), false, false, true, {}});
		return All;
	}

	struct FThing
	{
		UStaticMesh* Mesh = nullptr;
		FVector2D At = FVector2D::ZeroVector;
		float Yaw = 0.0f;
		float Scale = 1.0f;
	};

	struct FRun
	{
		FString Folder;
		bool bMeasure = false;
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ACataclysmPlayerCharacter> Player;
		TWeakObjectPtr<ACameraActor> Camera;
		TArray<TWeakObjectPtr<ACataclysmVoidlingCharacter>> Staged;
		TArray<TWeakObjectPtr<AStaticMeshActor>> Standing;
		TArray<FTake> Takes;
		TArray<FThing> Things;
		FVector Middle = FVector::ZeroVector;
		double StartedAt = 0.0;
		bool bAskedForTheVoid = false;
		bool bReady = false;
		bool bFilming = false;
		int32 FloorFrames = 0;
		int32 Take = 0;
		int32 Frame = 0;
		TWeakObjectPtr<AActor> Light;
		bool bLetGo = false;
		bool bTheyDied = false;
		/** How often each of those staged was already struck, stunned and so on in this take. */
		TArray<int32> Done;
		int32 QuietFrames = 0;
		// ---- measuring
		int32 Setup = 0;
		int32 Round = 0;
		TArray<float> Whole;
		TArray<float> Game;
		TArray<float> Render;
		TArray<float> Graphics;
		TStrongObjectPtr<UPhysicsAsset> FewParts;
	};
	TUniquePtr<FRun> GRun;

	void Quit(bool bDone, const FString& Why)
	{
		if (bDone)
		{
			UE_LOG(LogCataclysm, Display, TEXT("BODY FILM: done. %s"), *Why);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("BODY FILM FAILED: %s"), *Why);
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
			UE_LOG(LogCataclysm, Error, TEXT("BODY FILM: there is no console variable %s"), Name);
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

	/** The middle of the ground with the most open floor for the scene, or the entrance. */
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
			for (int32 X = -600; X <= 600; X += 100)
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
		UE_LOG(LogCataclysm, Display, TEXT("BODY FILM: %d of 221 places round the middle are open floor"), Most);
		return Best;
	}

	void ClearTheScene(const FRun& Run, UWorld* World)
	{
		for (TActorIterator<ACataclysmEnemyCharacter> Enemy(World); Enemy; ++Enemy)
		{
			if (!Run.Staged.Contains(Cast<ACataclysmVoidlingCharacter>(*Enemy)))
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

	void KeepAlive(AActor* Who)
	{
		if (UAbilitySystemComponent* Its = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Who))
		{
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
										 Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
		}
	}

	ACataclysmVoidlingCharacter* Make(FRun& Run, const FOne& One)
	{
		const float HalfHeight = ACataclysmVoidlingCharacter::VoidlingCapsuleHalfHeight;
		const FTransform Place(FRotator(0.0f, One.Yaw, 0.0f), Run.Middle + FVector(One.At, HalfHeight));
		ACataclysmVoidlingCharacter* Voidling = Run.World->SpawnActorDeferred<ACataclysmVoidlingCharacter>(
			ACataclysmVoidlingCharacter::StaticClass(), Place, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Voidling || (One.Body != Today && !Voidling->ChooseItsOwnBody(One.Body)))
		{
			Quit(false, FString::Printf(TEXT("a Voidling with the body %d could not be made"), One.Body));
			return nullptr;
		}
		Voidling->FinishSpawning(Place);
		if (One.Does != EDoes::Fights)
		{
			Voidling->DetachFromControllerPendingDestroy();
			// WALKING NEEDS A CONTROLLER UNLESS THIS IS SET, and its brain is what was just taken away.
			Voidling->GetCharacterMovement()->bRunPhysicsWithNoController = true;
		}
		else if (!Voidling->GetController())
		{
			Voidling->SpawnDefaultController();
		}
		for (int32 Blow = 0; Blow < One.BlowsBefore; ++Blow)
		{
			Voidling->AttackTarget(nullptr);
		}
		Run.Staged.Add(Voidling);
		Run.Done.Add(0);
		return Voidling;
	}

	void TakeAway(FRun& Run)
	{
		for (const TWeakObjectPtr<ACataclysmVoidlingCharacter>& Old : Run.Staged)
		{
			if (Old.IsValid())
			{
				Old->Destroy();
			}
		}
		Run.Staged.Reset();
		Run.Done.Reset();
		for (const TWeakObjectPtr<AStaticMeshActor>& Old : Run.Standing)
		{
			if (Old.IsValid())
			{
				Old->Destroy();
			}
		}
		Run.Standing.Reset();
	}

	void PutPlayer(FRun& Run, const FVector2D& At, bool bSeen)
	{
		ACataclysmPlayerCharacter& Player = *Run.Player;
		const FVector Was = Player.GetActorLocation();
		Player.TeleportTo(Run.Middle + FVector(At, Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),
						  FRotator::ZeroRotator, /*bIsATest=*/false, /*bNoCheck=*/true);
		UCataclysmMovement::NoteRelocatedInstantly(&Player, Was);
		Player.SetActorHiddenInGame(!bSeen);
	}

	bool Stage(FRun& Run, const FTake& Take)
	{
		TakeAway(Run);
		PutPlayer(Run, Take.PlayerAt, Take.bPlayerSeen);
		// TODAY'S BODY clings unseen, so the drawn ones belong to the takes without it.
		const bool bOwn = !Take.Cast.ContainsByPredicate([](const FOne& One) { return One.Body == Today; });
		Set(TEXT("Cataclysm.OwnBodies"), bOwn ? TEXT("1") : TEXT("0"));
		ACataclysmVoidlingCharacter::bNoneClings = !Take.bTheyCling;
		// THOSE STILL ON THE PLAYER from the take before are gone at once.
		Run.Player->ClingingVoidlings->Follow(0, 0.0f);
		if (ACataclysmDungeonGameMode* Mode = Run.World->GetAuthGameMode<ACataclysmDungeonGameMode>())
		{
			Mode->TakeTheVoidlingsOff(TEXT("the film's next take"));
		}
		Run.bLetGo = false;
		Run.bTheyDied = false;
		if (Run.Light.IsValid())
		{
			Run.Light->Destroy();
		}
		if (Take.WalksIntoTheLight >= 0.0f)
		{
			// AS A FLOOR OF THE VOID DRAWS ITS LIGHTS (`ACataclysmDungeonGameMode::StepVoidParasite`).
			const FVector Where = Run.Middle + FVector(LightAt, 0.0);
			Run.Light = ACataclysmGroundZone::SpawnForTheFloor(ACataclysmFloorHazardSource::ForFloor(Run.World.Get()), Where, Where,
															   UCataclysmDungeonModifierEffects::VoidParasiteLightRadiusCm, 0.0f,
															   /*bAffectsEveryone=*/false, FName(TEXT("Celestial")));
		}
		for (const FOne& One : Take.Cast)
		{
			if (!Make(Run, One))
			{
				return false;
			}
		}
		if (Take.bThings)
		{
			for (const FThing& Thing : Run.Things)
			{
				AStaticMeshActor* Standing = Run.World->SpawnActor<AStaticMeshActor>(
					Run.Middle + FVector(Thing.At, 0.0), FRotator(0.0f, Thing.Yaw, 0.0f));
				Standing->SetMobility(EComponentMobility::Movable);
				Standing->GetStaticMeshComponent()->SetStaticMesh(Thing.Mesh);
				Standing->SetActorScale3D(FVector(Thing.Scale));
				Run.Standing.Add(Standing);
			}
		}
		APlayerController* Controller = Cast<APlayerController>(Run.Player->GetController());
		if (!Controller)
		{
			return true;
		}
		if (Take.GameCameraCm > 0.0f)
		{
			Controller->SetViewTarget(Run.Player.Get());
			Run.Player->AddCameraZoom((Run.Player->GetTargetCameraDistance() - Take.GameCameraCm) / 100.0f);
		}
		else
		{
			if (!Run.Camera.IsValid())
			{
				Run.Camera = Run.World->SpawnActor<ACameraActor>();
				Run.Camera->GetCameraComponent()->SetFieldOfView(50.0f);
				Run.Camera->GetCameraComponent()->bConstrainAspectRatio = false;
			}
			Controller->SetViewTarget(Run.Camera.Get());
		}
		return true;
	}

	/** What is done to one of the take `moves`, `Seconds` after its own beginning, by the game's own rules. */
	void ShowItsMovement(FRun& Run, ACataclysmVoidlingCharacter& Voidling, const FOne& One, float Seconds, int32& Done)
	{
		constexpr float LastsSeconds = 1.9f;
		const FVector Here = Voidling.GetActorLocation();
		bool bTaken = true;
		switch (One.Does)
		{
		case EDoes::Climbs:
			// UNSEEN UNTIL IT COMES: it would stand there for the first moments.
			Voidling.SetActorHiddenInGame(Seconds < 0.0f);
			if (Seconds >= 0.0f && Done == 0)
			{
				Voidling.BeginTheClimb(Here.Z);
				++Done;
			}
			return;
		case EDoes::Swings:
			if (Seconds >= 0.0f && !Voidling.IsPlayingAOneShot())
			{
				Voidling.AttackTarget(nullptr);
			}
			return;
		case EDoes::IsStruck:
			// FROM EACH OF ITS FOUR SIDES.
			if (Seconds >= 0.7f * Done && Done < 4)
			{
				bTaken = Voidling.FlinchFrom(Here + Voidling.GetActorQuat().RotateVector(FRotator(0.0, 90.0 * Done, 0.0).Vector()) * 200.0);
				++Done;
			}
			break;
		case EDoes::IsStunned:
			if (Seconds >= 0.0f && Done == 0)
			{
				bTaken = UCataclysmSkillEffects::ApplyStun(Run.Player.Get(), &Voidling, LastsSeconds, 0.0f, /*bStunIsDesigned=*/true);
				++Done;
			}
			break;
		case EDoes::IsKnockedDown:
			if (Seconds >= 0.0f && Done == 0)
			{
				bTaken = UCataclysmSkillEffects::ApplyKnockdown(Run.Player.Get(), &Voidling, LastsSeconds, 0.0f,
																/*bKnockdownIsDesigned=*/true);
				++Done;
			}
			break;
		case EDoes::IsDragged:
			if (Seconds >= 0.0f)
			{
				const FVector Goal = Run.Middle + FVector(One.RunsTo, 0.0);
				Voidling.SetActorLocation(FVector(FMath::Vector2DInterpConstantTo(FVector2D(Here), FVector2D(Goal),
																				 1.0f / FramesPerSecond, 200.0f), Here.Z));
			}
			return;
		case EDoes::IsFrightened:
			if (Seconds >= 0.0f)
			{
				if (Done == 0)
				{
					bTaken = UCataclysmFear::ApplyFear(Run.Player.Get(), &Voidling, 5.0f, Run.Player->GetActorLocation());
					++Done;
				}
				Voidling.AddMovementInput((Here - Run.Player->GetActorLocation()).GetSafeNormal2D());
			}
			break;
		default:
			return;
		}
		if (!bTaken)
		{
			UE_LOG(LogCataclysm, Warning, TEXT("BODY FILM: the Voidling with the body %d was refused its movement, so it is not in the film"),
				   One.Body);
		}
	}

	void Do(FRun& Run, const FTake& Take, float Seconds)
	{
		KeepAlive(Run.Player.Get());
		if (Take.WalksIntoTheLight >= 0.0f && Seconds > Take.WalksIntoTheLight)
		{
			const FVector Way = Run.Middle + FVector(LightAt, 0.0) - Run.Player->GetActorLocation();
			if (Way.Size2D() > 120.0)
			{
				Run.Player->AddMovementInput(Way.GetSafeNormal2D());
			}
			ACataclysmDungeonGameMode* Mode = Run.World->GetAuthGameMode<ACataclysmDungeonGameMode>();
			if (!Run.bLetGo && Mode && Way.Size2D() < UCataclysmDungeonModifierEffects::VoidParasiteLightRadiusCm)
			{
				Run.bLetGo = true;
				Mode->TakeTheVoidlingsOff(TEXT("the film's light"));
			}
		}
		if (Take.TheyDie >= 0.0f && Seconds > Take.TheyDie && !Run.bTheyDied)
		{
			Run.bTheyDied = true;
			for (int32 Each = 0; Each < Run.Staged.Num(); ++Each)
			{
				ACataclysmVoidlingCharacter* Voidling = Run.Staged[Each].Get();
				if (UAbilitySystemComponent* Its = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Voidling))
				{
					// THE GAME DRAWS A DEATH BY CHANCE. The film shows each of them once.
					if (Voidling->DeathAnimations.Num() > 1)
					{
						Voidling->DeathAnimations = {Voidling->DeathAnimations[Each % Voidling->DeathAnimations.Num()]};
					}
					Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
					UCataclysmSkillEffects::ApplyHit(Run.Player.Get(), Voidling, 1000000.0f);
				}
			}
		}
		for (int32 Each = 0; Each < Run.Staged.Num(); ++Each)
		{
			ACataclysmVoidlingCharacter* Voidling = Run.Staged[Each].Get();
			if (!Voidling || UCataclysmSkillEffects::IsDead(Voidling))
			{
				continue;
			}
			KeepAlive(Voidling);
			const FOne& One = Take.Cast[Each];
			ShowItsMovement(Run, *Voidling, One, Seconds - One.After, Run.Done[Each]);
			if ((One.Does == EDoes::RunsPast || One.Does == EDoes::RunsAtThePlayer) && Seconds >= One.After)
			{
				const FVector Goal = One.Does == EDoes::RunsPast ? Run.Middle + FVector(One.RunsTo, 0.0) : Run.Player->GetActorLocation();
				Voidling->AddMovementInput((Goal - Voidling->GetActorLocation()).GetSafeNormal2D());
			}
			if (One.Does == EDoes::RunsAndSwings && Seconds > 0.6f)
			{
				const FVector Way = Run.Middle + FVector(One.RunsTo, 0.0) - Voidling->GetActorLocation();
				if (Way.Size2D() > 40.0)
				{
					Voidling->AddMovementInput(Way.GetSafeNormal2D());
				}
				else if (!Voidling->IsPlayingAOneShot())
				{
					Voidling->AttackTarget(nullptr);
				}
			}
		}
		if (Take.GameCameraCm <= 0.0f && Run.Camera.IsValid())
		{
			FVector At = Run.Middle + FVector(0.0, 0.0, 60.0);
			if (Take.bFollows && Run.Staged.Num() > 0 && Run.Staged[0].IsValid())
			{
				At = Run.Staged[0]->GetActorLocation();
			}
			const FVector Eye = At + Take.EyeFrom;
			Run.Camera->SetActorLocationAndRotation(Eye, (At - Eye).Rotation());
		}
	}

	float Median(TArray<float> Of)
	{
		Of.Sort();
		return Of.Num() > 0 ? Of[Of.Num() / 2] : 0.0f;
	}

	/** The asset with only the parts of three bones, for a creature so small that more are not needed. */
	UPhysicsAsset* WithFewParts(UPhysicsAsset* From)
	{
		UPhysicsAsset* Few = DuplicateObject<UPhysicsAsset>(From, GetTransientPackage());
		const TArray<FName> Kept = {TEXT("pelvis"), TEXT("spine_02"), TEXT("spine_03"), TEXT("head")};
		int32 Left = 0;
		for (int32 Index = Few->SkeletalBodySetups.Num() - 1; Index >= 0; --Index)
		{
			const bool bKept = Few->SkeletalBodySetups[Index] && Kept.Contains(Few->SkeletalBodySetups[Index]->BoneName) && Left < 3;
			Left += bKept ? 1 : 0;
			if (!bKept)
			{
				Few->SkeletalBodySetups.RemoveAt(Index);
			}
		}
		Few->ConstraintSetup.Reset();
		Few->CollisionDisableTable.Reset();
		Few->UpdateBodySetupIndexMap();
		Few->UpdateBoundsBodiesArray();
		return Few;
	}

	const TCHAR* const SetupNames[] = {TEXT("today"), TEXT("own"), TEXT("own_few_parts")};

	bool Measure(FRun& Run)
	{
		if (Run.Frame == 0)
		{
			TakeAway(Run);
			PutPlayer(Run, FVector2D::ZeroVector, true);
			int32 Parts = 0;
			for (int32 Each = 0; Each < MeasuredVoidlings; ++Each)
			{
				const double Turn = UE_DOUBLE_TWO_PI * Each / MeasuredVoidlings;
				const FOne One{Run.Setup == 0 ? Today : Each, FVector2D(FMath::Cos(Turn), FMath::Sin(Turn)) * (Each % 2 ? 260.0 : 380.0),
							   static_cast<float>(FMath::RadiansToDegrees(Turn) + 180.0), EDoes::Fights};
				ACataclysmVoidlingCharacter* Voidling = Make(Run, One);
				if (!Voidling)
				{
					return false;
				}
				USkeletalMeshComponent* Mesh = Voidling->GetMesh();
				if (Run.Setup == 2)
				{
					if (!Run.FewParts.IsValid() && Mesh->GetPhysicsAsset())
					{
						Run.FewParts.Reset(WithFewParts(Mesh->GetPhysicsAsset()));
					}
					Mesh->SetPhysicsAsset(Run.FewParts.Get(), /*bForceReInit=*/true);
				}
				Parts = Mesh->Bodies.Num();
			}
			UE_LOG(LogCataclysm, Display, TEXT("BODY COST SETUP: %s, %d Voidlings, %d physics parts each"),
				   SetupNames[Run.Setup], MeasuredVoidlings, Parts);
			Run.Whole.Reset();
			Run.Game.Reset();
			Run.Render.Reset();
			Run.Graphics.Reset();
		}
		KeepAlive(Run.Player.Get());
		for (const TWeakObjectPtr<ACataclysmVoidlingCharacter>& Voidling : Run.Staged)
		{
			KeepAlive(Voidling.Get());
		}
		if (++Run.Frame > FramesBeforeMeasuring)
		{
			Run.Whole.Add(static_cast<float>(FApp::GetDeltaTime() * 1000.0));
			// WHAT `stat unit` SHOWS, before it is smoothed. `OnTheVoidsFloor` switches it on: it is filled only while drawn.
			if (const FStatUnitData* Times = GEngine->GameViewport ? GEngine->GameViewport->GetStatUnitData() : nullptr)
			{
				Run.Game.Add(Times->RawGameThreadTime);
				Run.Render.Add(Times->RawRenderThreadTime);
				Run.Graphics.Add(Times->RawGPUFrameTime[0]);
			}
		}
		if (Run.Frame < FramesBeforeMeasuring + MeasuredFrames)
		{
			return true;
		}
		UE_LOG(LogCataclysm, Display,
			   TEXT("BODY COST: round %d, %s: median frame %.3f ms, game thread %.3f, render thread %.3f, graphics card %.3f"),
			   Run.Round + 1, SetupNames[Run.Setup], Median(Run.Whole), Median(Run.Game), Median(Run.Render),
			   Median(Run.Graphics));
		Run.Frame = 0;
		if (++Run.Setup == UE_ARRAY_COUNT(SetupNames))
		{
			Run.Setup = 0;
			if (++Run.Round == MeasuredRounds)
			{
				Quit(true, TEXT("measured"));
				return false;
			}
		}
		return true;
	}

	bool ReadThings(FRun& Run)
	{
		FString All;
		FParse::Value(FCommandLine::Get(), TEXT("-Things="), All, /*bShouldStopOnSeparator=*/false);
		TArray<FString> Each;
		All.ParseIntoArray(Each, TEXT(";"));
		for (const FString& One : Each)
		{
			FString Asset;
			FString Place;
			TArray<FString> Numbers;
			if (!One.Split(TEXT("@"), &Asset, &Place) || Place.ParseIntoArray(Numbers, TEXT(",")) != 4)
			{
				Quit(false, FString::Printf(TEXT("a thing is <asset>@<x>,<y>,<yaw>,<scale>, and this is not: %s"), *One));
				return false;
			}
			FThing Thing;
			Thing.Mesh = LoadObject<UStaticMesh>(nullptr, *Asset);
			Thing.At = FVector2D(FCString::Atof(*Numbers[0]), FCString::Atof(*Numbers[1]));
			Thing.Yaw = FCString::Atof(*Numbers[2]);
			Thing.Scale = FCString::Atof(*Numbers[3]);
			if (!Thing.Mesh)
			{
				Quit(false, FString::Printf(TEXT("there is no static mesh %s"), *Asset));
				return false;
			}
			Thing.Mesh->AddToRoot();
			UE_LOG(LogCataclysm, Display, TEXT("BODY FILM THING: %s, %d triangles, %s cm"), *Thing.Mesh->GetName(),
				   Thing.Mesh->GetNumTriangles(0), *Thing.Mesh->GetBoundingBox().GetSize().ToCompactString());
			Run.Things.Add(Thing);
		}
		return true;
	}

	/** False while the floor of the Void is not there yet. */
	bool OnTheVoidsFloor(FRun& Run, UWorld& World, ACataclysmDungeonGameMode& GameMode, ACataclysmPlayerCharacter& Player)
	{
		if (!Run.bAskedForTheVoid)
		{
			Run.bAskedForTheVoid = true;
			ACataclysmPlayerState* State = Player.GetPlayerState<ACataclysmPlayerState>();
			FString Refused;
			if (!State
				|| !State->ChooseAtCreation(UCataclysmWeaponSkills::LoadGeneratedTable(), UCataclysmItemModifiers::LoadBaseTable(),
											TEXT("Dagger"), TEXT("Demonic"), Refused)
				|| !Player.ApplyCreationChoice())
			{
				UE_LOG(LogCataclysm, Warning, TEXT("BODY FILM: the player holds nothing: %s"), *Refused);
			}
			// THE ROOM OF THE VOID'S BOSS: the one floor of the Void with its own dark stone, and one without the dungeon rule
			// that Voidlings cling to the player and are gone. The boss itself is taken out by `ClearTheScene`.
			GEngine->Exec(&World, TEXT("Cataclysm.PracticeBoss Void 1"));
			ACataclysmVoidlingCharacter::bNoneClings = true;
			if (Run.bMeasure)
			{
				GEngine->Exec(&World, TEXT("stat unit"));
			}
			return false;
		}
		if (!GameMode.CurrentFloor || GameMode.CurrentFloor->GetPlan().Layout != ECataclysmFloorLayout::CataclysmNexusRoom)
		{
			return false;
		}
		return ++Run.FloorFrames > FramesPerSecond;
	}

	bool Tick(float)
	{
		FRun& Run = *GRun;
		if (!Run.bReady)
		{
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				UWorld* World = Context.WorldType == EWorldType::Game ? Context.World() : nullptr;
				ACataclysmDungeonGameMode* GameMode = World ? World->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
				const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
				ACataclysmPlayerCharacter* Player =
					Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
				if (GameMode && Player && World->HasBegunPlay() && GameMode->CurrentFloor && GameMode->CurrentFloor->IsBuilt()
					&& OnTheVoidsFloor(Run, *World, *GameMode, *Player))
				{
					Run.World = World;
					Run.Player = Player;
					Run.Middle = OpenGround(*GameMode->CurrentFloor);
					Run.bReady = true;
					return ReadThings(Run);
				}
			}
			if (FPlatformTime::Seconds() - Run.StartedAt > MostSecondsToAFloor)
			{
				Quit(false, TEXT("no floor of the Void with a player on it appeared; start it on /Game/Maps/L_Dungeon"));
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
		if (Run.bMeasure)
		{
			// THE FIRST ROUND WAITS FOR THE SHADERS with the Voidlings standing there, so that it asks for them.
			if (Run.Frame == FramesBeforeMeasuring && ShadersLeft())
			{
				return true;
			}
			return Measure(Run);
		}

		// EVERY TAKE IS PLAYED ONCE UNSEEN, so that its shaders are asked for, and nothing is filmed while one compiles.
		if (Run.bFilming && Run.Take == 0 && Run.Frame == 0)
		{
			Run.QuietFrames = ShadersLeft() ? 0 : Run.QuietFrames + 1;
			if (Run.QuietFrames < FramesPerSecond)
			{
				return true;
			}
		}
		const FTake& Take = Run.Takes[Run.Take];
		if (Run.Frame == 0 && !Stage(Run, Take))
		{
			return false;
		}
		// THE GAME'S CAMERA GLIDES TO A NEW DISTANCE, so the take's clock starts after a second.
		const int32 Frame = Run.Frame - FramesPerSecond;
		const int32 Last = FMath::RoundToInt((Run.bFilming ? Take.Seconds : 1.0f) * FramesPerSecond);
		Do(Run, Take, static_cast<float>(Frame) / FramesPerSecond);
		if (Run.bFilming && Frame >= 0 && Frame % FramesPerPicture == 0)
		{
			FScreenshotRequest::RequestScreenshot(
				Run.Folder / Take.Name / FString::Printf(TEXT("%04d.png"), Frame / FramesPerPicture), /*bInShowUI=*/false,
				/*bAddFilenameSuffix=*/false);
		}
		if (++Run.Frame - FramesPerSecond < Last)
		{
			return true;
		}
		Run.Frame = 0;
		if (++Run.Take < Run.Takes.Num())
		{
			return true;
		}
		Run.Take = 0;
		if (!Run.bFilming)
		{
			Run.bFilming = true;
			return true;
		}
		Quit(true, FString::Printf(TEXT("%d takes"), Run.Takes.Num()));
		return false;
	}

	/** After the engine is up and before the first level loads. */
	void Prepare()
	{
		GRun = MakeUnique<FRun>();
		GRun->StartedAt = FPlatformTime::Seconds();
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmBodyFilm="), GRun->Folder);
		GRun->bMeasure = FParse::Param(FCommandLine::Get(), TEXT("Measure"));
		// A FOLDER OF ITS OWN, because the game saves this run as play does, and those files must not join the player's.
		FString UserFolder;
		if (!FParse::Value(FCommandLine::Get(), TEXT("-UserDir="), UserFolder) || UserFolder.IsEmpty())
		{
			Quit(false, TEXT("it needs -UserDir= naming a folder of its own; tools/body_film.py passes it"));
			return;
		}
		FString Wanted;
		FParse::Value(FCommandLine::Get(), TEXT("-Takes="), Wanted, /*bShouldStopOnSeparator=*/false);
		TArray<FString> Names;
		Wanted.ParseIntoArray(Names, TEXT(","));
		GRun->Takes = Takes().FilterByPredicate([&Names](const FTake& Take) { return Names.Num() == 0 || Names.Contains(Take.Name); });
		if (GRun->Takes.Num() == 0)
		{
			Quit(false, FString::Printf(TEXT("no take is named in %s"), *Wanted));
			return;
		}
		Set(TEXT("Cataclysm.PlayerLevel"), TEXT("100"));
		if (GRun->bMeasure)
		{
			Set(TEXT("r.VSync"), TEXT("0"));
			Set(TEXT("t.MaxFPS"), TEXT("0"));
		}
		else
		{
			FApp::SetFixedDeltaTime(1.0 / FramesPerSecond);
			FApp::SetUseFixedTimeStep(true);
		}
		FTSTicker::GetCoreTicker().AddTicker(TEXT("CataclysmBodyFilm"), 0.0f, &Tick);
	}

	const FDelayedAutoRegisterHelper Register(
		EDelayedRegisterRunPhase::PreObjectSystemReady,
		[]
		{
			FString Folder;
			if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmBodyFilm="), Folder))
			{
				FCoreDelegates::GetOnPostEngineInit().AddStatic(&Prepare);
			}
		});
}

#endif // !UE_BUILD_SHIPPING
