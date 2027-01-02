// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Cataclysm.h"
#include "Character/CataclysmAbominationBody.h"
#include "Character/CataclysmAbominationFilmsPlace.h"
#include "Character/CataclysmAbominationMoves.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/Parse.h"
#include "Player/CataclysmGameInstance.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "TimerManager.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * `-CataclysmAbominationBodyFilm=<folder> -CataclysmAbominationBodyFilmOf=<which>`: DEVELOPMENT ONLY. Shows the BODY of Death's boss
 * and each of its movements BY NAME, from the game's own camera at the fight's distance, with the player beside it. IT STANDS IN THE
 * MIDDLE OF THE WIDEST OPEN FLOOR of the place, and NOTHING ELSE IS ALIVE OR SEEN THERE: no fight goes on round it (in the first
 * films it stood in a corner behind two walls, with its own Fall's warning under it and the Risen before it, 2027-01-01). `tools/abomination_body_film.py` starts it and joins the pictures. `CataclysmAbominationFilm.cpp` films the fights; this one
 * is for judging the body and a clip by itself, which a fight shows only when its brain chooses it.
 *
 *   lair, graveyard   every movement of the table once (a loop twice), each in a folder of its name. A movement that goes
 *                     somewhere crosses the picture at the speed the table gives it, so a foot that slides is seen.
 *   stills            upright and creeping, each from the game's camera, from the front and near its head; and three from behind,
 *                     because the player sees its back half the time.
 *   cost              no picture: what a frame costs with twelve of the dead round it, with the boss drawn and moving and without.
 *
 * ITS BRAIN IS STOPPED for the first three, AS SOON AS IT IS FOUND, so that no attack of its own begins: its timers are taken away, its
 * body's own step is switched off and nothing turns it to the player, and the clip is played on its mesh as it stands there with its
 * bells and its light. In `cost` it fights by its own brain.
 * HOW THE PLACE IS ENTERED is `CataclysmAbominationFilm.cpp`'s way, repeated here because that file keeps it to itself.
 * It has no automated test: it is a camera, and its films are its check.
 */
namespace CataclysmAbominationBodyFilm
{
	using FBody = ACataclysmAbominationBodyCharacter;
	using FMoves = FCataclysmAbominationMoves;
	using FMove = FCataclysmAbominationMove;
	using Vital = UCataclysmVitalAttributeSet;

	constexpr int32 FramesPerSecond = 60;
	constexpr int32 FramesAPicture = 2;
	constexpr int32 SettleFrames = 180;
	constexpr int32 QuietFrames = 30;
	constexpr double MostSecondsForShaders = 600.0;
	constexpr double MostSecondsToAFloor = 900.0;
	constexpr int32 Seed = 547;
	constexpr float Health = 1000000.0f;
	/** How long a movement that is played once is watched after its end, and a loop at least. */
	constexpr float AfterSeconds = 0.5f;
	constexpr float LoopAtLeastSeconds = 3.0f;
	/** A still is taken so long after its camera was set. */
	constexpr int32 StillFrames = 90;
	constexpr int32 TheDead = 12;
	constexpr int32 CostTurns = 8;
	constexpr int32 CostFrames = 300;
	constexpr int32 CostFramesLeftOut = 120;

	struct FStill
	{
		const TCHAR* Name;
		const FMove* Move;
		/** The camera from the boss, before it and up, and what it looks at in front of the boss and up, in cm at its first size; no camera of its own when the width is nought. */
		FVector2D Eye;
		FVector2D LooksAt;
		float Degrees;
		/** It looks up the picture, away from the game's camera. A camera of its own is put behind it by a negative first number. */
		bool bTurnedAway = false;
	};

	struct FFilm
	{
		FString Folder;
		FString Of;
		double StartedAt = 0.0;
		int32 Scene = -1;
		int32 Frame = 0;
		int32 Quiet = 0;
		int32 Waited = 0;
		int32 Pictures = 0;
		bool bEntered = false;
		/** The boss was found and its place chosen. Not read off `Home`: the middle of a floor can be the world's own middle. */
		bool bPlaced = false;
		TWeakObjectPtr<FBody> Boss;
		TWeakObjectPtr<ACameraActor> Eye;
		FVector Home = FVector::ZeroVector;
		double Ms[2][2] = {{0.0, 0.0}, {0.0, 0.0}};
		int32 Counted[2] = {0, 0};
	};
	FFilm Film;

	const TArray<FStill>& Stills()
	{
		static const TArray<FStill> All = {
			{TEXT("up_far"), &FMoves::UpStand, FVector2D::ZeroVector, FVector2D::ZeroVector, 0.0f},
			{TEXT("up_front"), &FMoves::UpStand, {1100.0, 300.0}, {0.0, 270.0}, 40.0f},
			{TEXT("up_near"), &FMoves::UpStand, {800.0, 400.0}, {0.0, 410.0}, 28.0f},
			{TEXT("creep_far"), &FMoves::CreepStand, FVector2D::ZeroVector, FVector2D::ZeroVector, 0.0f},
			{TEXT("creep_front"), &FMoves::CreepStand, {1100.0, 300.0}, {0.0, 150.0}, 40.0f},
			{TEXT("creep_near"), &FMoves::CreepStand, {800.0, 260.0}, {90.0, 190.0}, 28.0f},
			// FROM BEHIND, which is how the player sees it half the time.
			{TEXT("up_far_behind"), &FMoves::UpStand, FVector2D::ZeroVector, FVector2D::ZeroVector, 0.0f, true},
			{TEXT("up_behind"), &FMoves::UpStand, {-1100.0, 300.0}, {0.0, 270.0}, 40.0f},
			{TEXT("creep_far_behind"), &FMoves::CreepStand, FVector2D::ZeroVector, FVector2D::ZeroVector, 0.0f, true},
		};
		return All;
	}

	void Say(const FString& What)
	{
		UE_LOG(LogCataclysm, Display, TEXT("ABOMINATION BODY FILM: %s"), *What);
	}

	bool Quit(bool bDone, const FString& Why)
	{
		if (bDone)
		{
			UE_LOG(LogCataclysm, Display, TEXT("ABOMINATION BODY FILM: done. %s"), *Why);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("ABOMINATION BODY FILM FAILED: %s"), *Why);
		}
		FPlatformMisc::RequestExitWithStatus(/*bForce=*/false, bDone ? 0 : 1);
		return false;
	}

	bool ShadersLeft()
	{
#if WITH_EDITOR
		return GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#else
		return false;
#endif
	}

	bool IsTheGraveyard() { return Film.Of == TEXT("graveyard"); }

	/** The picture looks up along X, so what lies to its right lies along Y. */
	FVector InTheWorld(const FVector2D& At) { return FVector(At.Y, At.X, 0.0); }

	/** Walks into a lair's last floor, or into Death's arena. */
	bool Enter(UWorld& World, ACataclysmDungeonGameMode& Mode)
	{
		UCataclysmGameInstance* const Instance = Cast<UCataclysmGameInstance>(World.GetGameInstance());
		UCataclysmEmpireRun* const Run = Instance ? Instance->BeginEmpireRunFacing(Seed, {ECataclysmType::Death}, /*DifficultyTier=*/1) : nullptr;
		FCataclysmDungeon* const Dungeon = Run ? Run->Dungeons.FindByPredicate([](const FCataclysmDungeon& One)
		{
			return One.SubType != ECataclysmDungeonSubType::CowLevel;
		}) : nullptr;
		if (!Dungeon)
		{
			return false;
		}
		const bool bArena = IsTheGraveyard();
		Dungeon->Floors = bArena ? 40 : 2;
		Dungeon->Type = bArena ? ECataclysmDungeonType::Cataclysm : ECataclysmDungeonType::Quest;
		Dungeon->Cataclysm = ECataclysmType::Death;
		Dungeon->SubType = bArena ? ECataclysmDungeonSubType::Elite : ECataclysmDungeonSubType::Horde;
		Dungeon->CitiesFallenBefore = bArena ? 0 : 3; // Three bells.
		if (bArena)
		{
			Dungeon->Arenas = {ECataclysmType::Death};
		}
		Dungeon->Modifiers.Reset();
		Dungeon->ModifierScore = 0.0f;
		const int32 Id = Dungeon->DungeonId;
		const int32 LastWave = Dungeon->HordeWaves(); // it comes with the last one, and a floor holds more than one
		if (!Mode.EnterEmpireDungeon(Id) || (!bArena && !Mode.GoToFloor(LastWave)))
		{
			return false;
		}
		if (bArena)
		{
			Mode.WakeTheCataclysmBoss(TEXT("the body's film began"));
		}
		return true;
	}

	bool FindTheBoss(const ACataclysmDungeonGameMode& Mode)
	{
		for (const TObjectPtr<ACataclysmEnemyCharacter>& One : Mode.FloorEnemies)
		{
			if (FBody* const Boss = Cast<FBody>(One.Get()); Boss && !Film.Boss.IsValid())
			{
				Film.Boss = Boss;
				Film.Home = Boss->GetActorLocation();
			}
		}
		return Film.Boss.IsValid();
	}

	/** Everything else that lives there is neither seen nor felt and does nothing more: the Risen, the headstones, a wave. Each tick, for what comes later. */
	void PutAwayTheOthers(UWorld& World, const ACataclysmDungeonGameMode& Mode, const FBody& Boss)
	{
		for (const TObjectPtr<ACataclysmEnemyCharacter>& One : Mode.FloorEnemies)
		{
			if (One && One.Get() != &Boss && !One->IsHidden())
			{
				One->SetActorHiddenInGame(true);
				One->SetActorEnableCollision(false);
				One->SetActorTickEnabled(false);
				World.GetTimerManager().ClearAllTimersForObject(One.Get());
				if (AController* const Brain = One->GetController())
				{
					World.GetTimerManager().ClearAllTimersForObject(Brain);
					Brain->StopMovement();
					Brain->SetActorTickEnabled(false);
				}
			}
		}
	}

	void Hold(ACataclysmCharacterBase& One, float Most)
	{
		if (UAbilitySystemComponent* const Its = One.GetAbilitySystemComponent())
		{
			Its->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), Most);
			Its->SetNumericAttributeBase(Vital::GetHealthAttribute(), Most);
		}
	}

	void Put(ACharacter& One, const FVector& Where, const FVector& Facing)
	{
		One.TeleportTo(FVector(Where.X, Where.Y, One.GetActorLocation().Z), FRotator(0.0, Facing.Rotation().Yaw, 0.0), /*bIsATest=*/false, /*bNoCheck=*/true);
		One.GetCharacterMovement()->StopMovementImmediately();
	}

	/** Its brain thinks no more and its body's own step chooses no movement: what is played on its mesh stays. */
	void StopItsBrain(UWorld& World, FBody& Boss)
	{
		if (AController* const Brain = Boss.GetController())
		{
			// AN ATTACK IT BEGAN BEFORE THE FILM FOUND IT warns no longer: the first run left a red half circle under every picture of Creep_Stand.
			if (ACataclysmEnemyController* const Its = Cast<ACataclysmEnemyController>(Brain))
			{
				Its->CancelWindUp();
			}
			World.GetTimerManager().ClearAllTimersForObject(Brain);
			Brain->StopMovement();
			// NOTHING TURNS IT TO THE PLAYER: its brain's own step keeps its eyes on whom it fights, and turned it out of every still.
			Brain->SetActorTickEnabled(false);
		}
		World.GetTimerManager().ClearAllTimersForObject(&Boss);
		Boss.SetActorTickEnabled(false);
		Boss.bUseControllerRotationYaw = false;
		Boss.GetCharacterMovement()->bOrientRotationToMovement = false;
		Boss.GetCharacterMovement()->bUseControllerDesiredRotation = false;
	}

	/** The clip of that name on its mesh, from its beginning. Answers whether it is there. */
	bool Play(FBody& Boss, const FMove& Move)
	{
		// THE MESH KEEPS WHAT IT PLAYS, so nothing here has to hold it.
		UAnimSequence* const Clip = LoadObject<UAnimSequence>(nullptr, *FMoves::ClipPath(Move));
		if (!Clip)
		{
			return false;
		}
		// THROUGH THE ONE HELPER, which begins a clip that already plays from its start again; nothing of a blow before lies over it.
		UCataclysmCreatureAnimInstance::StopOneShots(Boss.GetMesh(), 0.0f);
		UCataclysmCreatureAnimInstance::StopJolt(Boss.GetMesh());
		return UCataclysmCreatureAnimInstance::PlayLoop(Boss.GetMesh(), Clip, Move.bLoops);
	}

	void Picture(const FString& Name)
	{
		FScreenshotRequest::RequestScreenshot(Film.Folder / Name, /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
		++Film.Pictures;
	}

	float SecondsOf(const FMove& Move)
	{
		// ONE THAT GOES SOMEWHERE is played twice and no more: the run crosses 14 m in that time.
		const float Times = Move.GoesCm > 0.0f ? 2.0f : FMath::CeilToFloat(FMath::Max(2.0f, LoopAtLeastSeconds / Move.Seconds));
		return Move.bLoops ? Move.Seconds * Times : Move.Seconds + AfterSeconds;
	}

	/** One frame of a movement by its name. Answers whether the film goes on. */
	bool StepAMovement(ACataclysmPlayerCharacter& Player, FBody& Boss)
	{
		const TConstArrayView<const FMove*> All = FMoves::All();
		if (Film.Scene >= All.Num())
		{
			return Quit(true, FString::Printf(TEXT("%d movements, %d pictures."), All.Num(), Film.Pictures));
		}
		const FMove& Move = *All[Film.Scene];
		const float Seconds = SecondsOf(Move);
		const float Now = static_cast<float>(Film.Frame) / FramesPerSecond;
		const int32 Picture = Film.Frame / FramesAPicture;
		// ONE THAT GOES SOMEWHERE crosses the picture from the left, behind the player; the others look at the player.
		const bool bGoes = Move.GoesCm > 0.0f;
		const FVector2D PlayerAt = bGoes ? FVector2D(0.0, -420.0) : FVector2D(420.0, -260.0);
		const FVector Facing = bGoes ? InTheWorld({1.0, 0.0}) : InTheWorld(PlayerAt).GetSafeNormal();
		const double Way = bGoes ? Move.GoesCm * Boss.GetItsSize() / Move.Seconds * (Now - Seconds / 2.0f) : 0.0;
		Put(Boss, Film.Home + Facing * Way, Facing);
		if (Film.Frame == 0)
		{
			Put(Player, Film.Home + InTheWorld(PlayerAt), -InTheWorld(PlayerAt));
			Player.BeginAFightsCamera(&Boss, Boss.FightCameraDistanceCm(), /*bAtOnce=*/true);
			if (!Play(Boss, Move))
			{
				return Quit(false, FString::Printf(TEXT("the movement %s is not in the game's files"), Move.Name));
			}
			Say(FString::Printf(TEXT("SCENE %s %.2f s, %s, goes %.0f cm"), Move.Name, Seconds, Move.bLoops ? TEXT("loops") : TEXT("once"), Move.GoesCm));
		}
		if (Move.BlowSeconds > 0.0f && Film.Frame == FMath::RoundToInt(Move.BlowSeconds * FramesPerSecond))
		{
			Say(FString::Printf(TEXT("BLOW %s %d"), Move.Name, Picture));
		}
		if (Film.Frame % FramesAPicture == 0)
		{
			CataclysmAbominationBodyFilm::Picture(FString(Move.Name) / FString::Printf(TEXT("%04d.png"), Picture));
		}
		if (++Film.Frame >= FMath::RoundToInt(Seconds * FramesPerSecond))
		{
			Film.Frame = 0;
			++Film.Scene;
		}
		return true;
	}

	/** One frame of a still. */
	bool StepAStill(UWorld& World, APlayerController& Controller, ACataclysmPlayerCharacter& Player, FBody& Boss)
	{
		if (Film.Scene >= Stills().Num())
		{
			return Quit(true, FString::Printf(TEXT("%d stills."), Film.Pictures));
		}
		const FStill& Still = Stills()[Film.Scene];
		// IT LOOKS DOWN THE PICTURE, at the game's camera; or up it, and shows its back.
		const FVector Facing(Still.bTurnedAway ? 1.0 : -1.0, 0.0, 0.0);
		if (Film.Frame == 0)
		{
			Put(Boss, Film.Home, Facing);
			Put(Player, Film.Home + InTheWorld({420.0, -260.0}), FVector(1.0, 0.0, 0.0));
			Player.BeginAFightsCamera(&Boss, Boss.FightCameraDistanceCm(), /*bAtOnce=*/true);
			if (!Play(Boss, *Still.Move))
			{
				return Quit(false, FString::Printf(TEXT("the movement %s is not in the game's files"), Still.Move->Name));
			}
			if (Still.Degrees > 0.0f)
			{
				if (!Film.Eye.IsValid())
				{
					Film.Eye = World.SpawnActor<ACameraActor>();
					if (!Film.Eye.IsValid())
					{
						return Quit(false, TEXT("no camera could be made"));
					}
					Film.Eye->GetCameraComponent()->SetConstraintAspectRatio(false);
				}
				const double Size = Boss.GetItsSize();
				const FVector Feet = ACataclysmEnemyController::FloorUnder(&Boss, Film.Home);
				const FVector From = Feet + Facing * Still.Eye.X * Size + FVector(0.0, 0.0, Still.Eye.Y * Size);
				const FVector To = Feet + Facing * Still.LooksAt.X * Size + FVector(0.0, 0.0, Still.LooksAt.Y * Size);
				Film.Eye->SetActorLocationAndRotation(From, (To - From).Rotation());
				Film.Eye->GetCameraComponent()->SetFieldOfView(Still.Degrees);
				Controller.SetViewTarget(Film.Eye.Get());
			}
			else
			{
				Controller.SetViewTarget(&Player);
			}
		}
		if (++Film.Frame >= StillFrames)
		{
			Picture(FString::Printf(TEXT("stills/%s.png"), Still.Name));
			Say(FString::Printf(TEXT("STILL %s"), Still.Name));
			Film.Frame = 0;
			++Film.Scene;
		}
		return true;
	}

	/** One frame of the cost: turns of `CostFrames`, the boss drawn and moving in the even ones and neither in the odd ones. */
	bool StepTheCost(UWorld& World, ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, FBody& Boss)
	{
		const int32 Turn = Film.Frame / CostFrames;
		const int32 Without = Turn % 2;
		const auto ShowUnit = [&World](bool bShown)
		{
			if (GEngine->GameViewport && GEngine->GameViewport->IsStatEnabled(TEXT("Unit")) != bShown)
			{
				GEngine->Exec(&World, TEXT("stat unit"));
			}
		};
		if (Turn >= CostTurns)
		{
			ShowUnit(false);
			double Each[2][2];
			for (int32 On = 0; On < 2; ++On)
			{
				for (int32 What = 0; What < 2; ++What)
				{
					Each[On][What] = Film.Ms[On][What] / FMath::Max(1, Film.Counted[On]);
				}
			}
			Say(FString::Printf(TEXT("COST among %d of the dead, at %d triangles near: with the boss graphics %.2f ms, game thread %.2f ms; without it %.2f ms, %.2f ms; "
									 "the boss costs %.2f ms of graphics and %.2f ms of the game thread, over %d and %d frames"),
								TheDead, Boss.GetMesh()->GetSkeletalMeshAsset() ? static_cast<int32>(Boss.GetMesh()->GetSkeletalMeshAsset()->GetResourceForRendering()->LODRenderData[0].GetTotalFaces()) : 0,
								Each[0][0], Each[0][1], Each[1][0], Each[1][1], Each[0][0] - Each[1][0], Each[0][1] - Each[1][1], Film.Counted[0], Film.Counted[1]));
			return Quit(true, TEXT("the cost is measured."));
		}
		ShowUnit(true);
		Hold(Boss, Health);
		if (Film.Frame == 0)
		{
			Put(Player, Film.Home + InTheWorld({600.0, 0.0}), InTheWorld({-1.0, 0.0}));
			for (int32 Index = 0; Index < TheDead; ++Index)
			{
				const double Angle = FMath::DegreesToRadians(360.0 * Index / TheDead);
				Mode.RaiseACommon(ECataclysmDungeonCreature::Unburied, Film.Home + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * (700.0 + 80.0 * (Index % 2)));
			}
			Say(FString::Printf(TEXT("it %s its own body."), Boss.WearsItsOwnBody() ? TEXT("wears") : TEXT("DOES NOT WEAR")));
		}
		if (Film.Frame % CostFrames == 0)
		{
			Boss.SetActorHiddenInGame(Without == 1);
			Boss.GetMesh()->SetComponentTickEnabled(Without == 0);
		}
		else if (Film.Frame % CostFrames >= CostFramesLeftOut)
		{
			// THE FIGURES OF `stat unit`, which the engine keeps only while that is shown.
			if (const FStatUnitData* const Times = GEngine->GameViewport ? GEngine->GameViewport->GetStatUnitData() : nullptr)
			{
				Film.Ms[Without][0] += Times->RawGPUFrameTime[0];
				Film.Ms[Without][1] += Times->RawGameThreadTime;
				++Film.Counted[Without];
			}
		}
		++Film.Frame;
		return true;
	}

	bool Tick(float)
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			UWorld* const World = Context.WorldType == EWorldType::Game ? Context.World() : nullptr;
			ACataclysmDungeonGameMode* const Mode = World ? World->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
			APlayerController* const Controller = World ? World->GetFirstPlayerController() : nullptr;
			ACataclysmPlayerCharacter* const Player = Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
			if (!Mode || !Player || !World->HasBegunPlay() || !Mode->CurrentFloor || !Mode->CurrentFloor->IsBuilt())
			{
				continue;
			}
			if (!Film.bEntered)
			{
				Film.bEntered = true;
				return Enter(*World, *Mode) || Quit(false, TEXT("Death's lair or its graveyard could not be entered"));
			}
			const bool bCost = Film.Of == TEXT("cost");
			if (!Film.bPlaced)
			{
				if (!FindTheBoss(*Mode))
				{
					return ++Film.Waited < SettleFrames || Quit(false, TEXT("Death's boss did not come"));
				}
				Film.bPlaced = true;
				if (!bCost)
				{
					// BEFORE IT CAN BEGIN AN ATTACK, and to where the camera is free on all sides.
					StopItsBrain(*World, *Film.Boss);
					int32 CellsToAWall = 0;
					if (!CataclysmAbominationFilmsPlace(*Mode->CurrentFloor, Film.Home, CellsToAWall))
					{
						return Quit(false, TEXT("the floor has no open cell"));
					}
					Say(FString::Printf(TEXT("it stands in the middle of the widest open floor, %d cells (%.0f cm) from the nearest wall or pillar."), CellsToAWall,
										CellsToAWall * FCataclysmFloorGenerator::CellSizeCm));
				}
			}
			if (!bCost && Film.Boss.IsValid())
			{
				PutAwayTheOthers(*World, *Mode, *Film.Boss);
			}
			// WHAT THE GAME SAID LAST IS IN ITS FILE, whatever ends it: the first films ended with no line to say why.
			if (GLog && GFrameCounter % 60 == 0)
			{
				GLog->Flush();
			}
			Hold(*Player, 10.0f * Health);
			for (TObjectIterator<UUserWidget> Widget; Widget; ++Widget)
			{
				if (Widget->GetWorld() == World && Widget->IsInViewport())
				{
					Widget->RemoveFromParent();
				}
			}
			if (AHUD* const Painted = Controller->GetHUD())
			{
				Painted->bShowHUD = false;
			}
			FBody* const Boss = Film.Boss.Get();
			if (!Boss)
			{
				return Quit(false, TEXT("the boss is gone"));
			}
			if (Film.Scene < 0)
			{
				// UNTIL ITS SHADERS ARE MADE it stands before the player, so that the first picture has them.
				Hold(*Boss, Health);
				if (Film.Frame == 0)
				{
					Put(*Boss, Film.Home, InTheWorld({1.0, 0.0}));
					Put(*Player, Film.Home + InTheWorld({700.0, 0.0}), InTheWorld({-1.0, 0.0}));
				}
				Film.Quiet = ShadersLeft() ? 0 : Film.Quiet + 1;
				if (++Film.Frame > SettleFrames && (Film.Quiet > QuietFrames || FPlatformTime::Seconds() - Film.StartedAt > MostSecondsForShaders))
				{
					if (!Boss->WearsItsOwnBody())
					{
						return Quit(false, TEXT("it DOES NOT WEAR its own body: its files are not in the game's"));
					}
					Say(FString::Printf(TEXT("it wears its own body at the size %.2f, %d levels; the fight's camera is %.0f cm away."), Boss->GetItsSize(),
										Boss->GetMesh()->GetSkeletalMeshAsset() ? Boss->GetMesh()->GetSkeletalMeshAsset()->GetLODNum() : 0, Boss->FightCameraDistanceCm()));
					Film.Scene = 0;
					Film.Frame = 0;
				}
				return true;
			}
			if (bCost)
			{
				return StepTheCost(*World, *Mode, *Player, *Boss);
			}
			return Film.Of == TEXT("stills") ? StepAStill(*World, *Controller, *Player, *Boss) : StepAMovement(*Player, *Boss);
		}
		return FPlatformTime::Seconds() - Film.StartedAt < MostSecondsToAFloor
			|| Quit(false, TEXT("no dungeon floor with a player on it appeared; start it on /Game/Maps/L_Dungeon"));
	}

	void Prepare()
	{
		Film.StartedAt = FPlatformTime::Seconds();
		FString UserFolder;
		if (!FParse::Value(FCommandLine::Get(), TEXT("-UserDir="), UserFolder) || UserFolder.IsEmpty())
		{
			Quit(false, TEXT("it needs -UserDir= naming a folder of its own; tools/abomination_body_film.py passes it"));
			return;
		}
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmAbominationBodyFilmOf="), Film.Of);
		if (!TArray<FString>{TEXT("lair"), TEXT("graveyard"), TEXT("stills"), TEXT("cost")}.Contains(Film.Of))
		{
			Quit(false, FString::Printf(TEXT("-CataclysmAbominationBodyFilmOf=%s is none of lair, graveyard, stills, cost"), *Film.Of));
			return;
		}
		// THE BOSS AND NOTHING ELSE ON A FLOOR.
		if (IConsoleVariable* const Scale = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.DungeonEnemyScale")))
		{
			Scale->Set(TEXT("0"), ECVF_SetByConsole);
		}
		// THE COST IS MEASURED BY THE REAL CLOCK; a film's clock goes a sixtieth of a second a frame however long a picture takes.
		if (Film.Of != TEXT("cost"))
		{
			FApp::SetFixedDeltaTime(1.0 / FramesPerSecond);
			FApp::SetUseFixedTimeStep(true);
		}
		FTSTicker::GetCoreTicker().AddTicker(TEXT("CataclysmAbominationBodyFilm"), 0.0f, &Tick);
	}

	const FDelayedAutoRegisterHelper Register(
		EDelayedRegisterRunPhase::PreObjectSystemReady,
		[]
		{
			if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmAbominationBodyFilm="), Film.Folder))
			{
				FCoreDelegates::GetOnPostEngineInit().AddStatic(&Prepare);
			}
		});
}

#endif // !UE_BUILD_SHIPPING
