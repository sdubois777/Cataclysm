// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Blueprint/UserWidget.h"
#include "Cataclysm.h"
#include "Character/CataclysmAbominationCharacter.h"
#include "Character/CataclysmAbominationFilmsPlace.h"
#include "Character/CataclysmAbominationLooks.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGraveGatekeeperCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmUnburiedCharacter.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Parse.h"
#include "NiagaraComponent.h"
#include "Player/CataclysmGameInstance.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * `-CataclysmAbominationFilm=<folder> -CataclysmAbominationFilmOf=<which>`: DEVELOPMENT ONLY. Films Death's boss in its own places, from
 * the game's own camera: `lair` and `graveyard` each of its attacks in turn, `lair_fight` and `graveyard_fight` the whole fight. One
 * start of the game films one of the four. `tools/abomination_film.py` starts it and joins the pictures.
 *
 * ITS OWN BRAIN FIGHTS IT. A scene only orders the one attack it is for (`BeginOrderedAttack`), or the thing that begins by itself when it
 * is due; what it does after that is its own. The player's health is held up, and the boss's at what the scene says. In the whole fight it
 * runs out over the scene, and the player stands at the boss for six seconds and walks away from it for eight, in turn.
 *
 * EVERY EFFECT IS DRAWN ONCE BEFORE THE FIRST SCENE, because the editor makes a shader when it is first seen.
 */
namespace CataclysmAbominationFilm
{
	using FLair = ACataclysmAbominationCharacter;
	using FGrave = ACataclysmGraveGatekeeperCharacter;
	using FLooks = FCataclysmAbominationLooks;
	using Vital = UCataclysmVitalAttributeSet;

	constexpr int32 FramesPerSecond = 60;
	constexpr int32 FramesAPicture = 2;
	constexpr int32 SettleFrames = 180;
	constexpr int32 QuietFrames = 30;
	constexpr double MostSecondsForShaders = 600.0;
	constexpr double MostSecondsToAFloor = 900.0;
	constexpr int32 Seed = 547;
	constexpr float OrderedAt = 0.5f;
	constexpr float BossHealth = 1000000.0f;

	struct FStage
	{
		UWorld& World;
		ACataclysmDungeonGameMode& Mode;
		ACataclysmPlayerCharacter& Player;
		ACataclysmAbominationBodyCharacter& Boss;
		ACataclysmEnemyController& Brain;
		/** Where it stood when the film began. */
		FVector Home;
	};

	struct FScene
	{
		const TCHAR* Name;
		float Seconds;
		/** Where the player stands, from the boss, to the right in the picture and up. */
		FVector2D PlayerAt;
		/** What is left of its health, all through the scene. */
		float Health;
		TFunction<void(FStage&)> Order;
		/** Ordered again after this long. */
		float AgainAfter = 0.0f;
		/** Its health runs out over the scene, and the player walks. */
		bool bFight = false;
	};

	struct FFilm
	{
		FString Folder;
		FString Of;
		double StartedAt = 0.0;
		TArray<FScene> Scenes;
		/** Below nought while the effects are drawn once. */
		int32 Scene = -1;
		int32 Frame = 0;
		int32 Quiet = 0;
		int32 Waited = 0;
		int32 Pictures = 0;
		bool bWindsUp = false;
		bool bEntered = false;
		bool bDead = false;
		TWeakObjectPtr<ACataclysmAbominationBodyCharacter> Boss;
		FVector Home = FVector::ZeroVector;
	};
	FFilm Film;

	void Say(const FString& What)
	{
		UE_LOG(LogCataclysm, Display, TEXT("ABOMINATION FILM: %s"), *What);
	}

	bool Quit(bool bDone, const FString& Why)
	{
		if (bDone)
		{
			UE_LOG(LogCataclysm, Display, TEXT("ABOMINATION FILM: done. %s"), *Why);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("ABOMINATION FILM FAILED: %s"), *Why);
		}
		FPlatformMisc::RequestExitWithStatus(/*bForce=*/false, bDone ? 0 : 1);
		return false;
	}

	void Set(const TCHAR* Name, const FString& Value)
	{
		if (IConsoleVariable* const Variable = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Variable->Set(*Value, ECVF_SetByConsole);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("ABOMINATION FILM: there is no console variable %s"), Name);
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

	bool IsTheGraveyard() { return Film.Of.StartsWith(TEXT("graveyard")); }

	/** Its brain begins this one now, whatever its clocks say. */
	TFunction<void(FStage&)> Attack(int32 Ability)
	{
		return [Ability](FStage& On)
		{
			if (!On.Brain.BeginOrderedAttack(Ability, &On.Player))
			{
				UE_LOG(LogCataclysm, Error, TEXT("ABOMINATION FILM: attack %d did not begin"), Ability);
			}
		};
	}

	/** Five of the dead, round it on the player's side. */
	void RaiseTheDead(FStage& On)
	{
		for (int32 Index = 0; Index < 5; ++Index)
		{
			const double Angle = FMath::DegreesToRadians(90.0 + 40.0 * (Index - 2));
			On.Mode.RaiseACommon(ECataclysmDungeonCreature::Unburied,
								 On.Boss.GetActorLocation() + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * (650.0 + 60.0 * (Index % 2)));
		}
	}

	TArray<FScene> ScenesOf(const FString& Of)
	{
		const auto Nothing = [](FStage&) {};
		if (Of == TEXT("lair"))
		{
			return {
				// BOTH ARMS, ONE AFTER THE OTHER.
				{TEXT("sweep"), 7.0f, {300.0, 0.0}, 1.0f, Attack(FLair::SweepAbility), 3.0f},
				{TEXT("fall"), 5.5f, {480.0, -150.0}, 1.0f, Attack(FLair::FallAbility)},
				{TEXT("feed"), 9.0f, {450.0, -450.0}, 0.9f,
				 [](FStage& On)
				 {
					 RaiseTheDead(On);
					 if (FLair* const Lair = Cast<FLair>(&On.Boss); !Lair || !Lair->BeginToFeed())
					 {
						 UE_LOG(LogCataclysm, Error, TEXT("ABOMINATION FILM: it did not begin to feed"));
					 }
				 }},
				{TEXT("rises"), 4.0f, {600.0, 0.0}, 0.48f, Nothing},
				{TEXT("throw"), 5.0f, {900.0, 0.0}, 0.48f, Attack(FLair::ThrowAbility)},
				{TEXT("sweep_upright"), 7.0f, {300.0, 0.0}, 0.48f, Attack(FLair::SweepAbility), 3.0f},
				{TEXT("fall_upright"), 5.5f, {480.0, -150.0}, 0.48f, Attack(FLair::FallAbility)},
				{TEXT("dies"), 4.5f, {600.0, 0.0}, 0.0f, Nothing},
			};
		}
		if (Of == TEXT("graveyard"))
		{
			return {
				{TEXT("sweep"), 7.0f, {350.0, 0.0}, 0.95f, Attack(FGrave::DreadCleaveAbility), 3.0f},
				{TEXT("grasp"), 7.0f, {1000.0, 0.0}, 0.95f, Attack(FGrave::GraveGraspAbility)},
				{TEXT("throw"), 6.0f, {900.0, 0.0}, 0.95f, Attack(FGrave::SoulfallAbility)},
				{TEXT("siphon"), 8.0f, {600.0, 0.0}, 0.95f, Attack(FGrave::GraveSoulSiphonAbility)},
				{TEXT("harvest_missed"), 10.0f, {1000.0, -500.0}, 0.95f, Attack(FGrave::SoulHarvestAbility)},
				{TEXT("harvest_hits"), 8.0f, {500.0, 0.0}, 0.95f, Attack(FGrave::SoulHarvestAbility)},
				{TEXT("second_phase"), 5.0f, {700.0, 0.0}, 0.69f, Nothing},
				{TEXT("third_phase"), 5.0f, {700.0, 0.0}, 0.34f, Nothing},
				{TEXT("reaping"), 14.0f, {900.0, -900.0}, 0.34f, Attack(FGrave::GraveReapingAbility)},
				{TEXT("dies"), 4.5f, {700.0, 0.0}, 0.0f, Nothing},
			};
		}
		if (Of == TEXT("lair_fight"))
		{
			return {{TEXT("lair_fight"), 62.0f, {500.0, 0.0}, 1.0f, RaiseTheDead, 20.0f, true}};
		}
		if (Of == TEXT("graveyard_fight"))
		{
			return {{TEXT("graveyard_fight"), 95.0f, {700.0, 0.0}, 1.0f, Nothing, 0.0f, true}};
		}
		return {};
	}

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
			Mode.WakeTheCataclysmBoss(TEXT("the film began"));
		}
		return true;
	}

	/** A wave's creatures arrive one after another, so its boss may stand there a moment after the floor. */
	bool FindTheBoss(const ACataclysmDungeonGameMode& Mode)
	{
		for (const TObjectPtr<ACataclysmEnemyCharacter>& One : Mode.FloorEnemies)
		{
			if (ACataclysmAbominationBodyCharacter* const Boss = Cast<ACataclysmAbominationBodyCharacter>(One.Get()); Boss && !Film.Boss.IsValid())
			{
				Film.Boss = Boss;
				Film.Home = Boss->GetActorLocation();
				// IN THE LAIR IT IS PUT IN A CORNER BEHIND TWO WALLS, and every scene begins where its home is: the middle of the widest
				// open floor instead, it and the player. The graveyard's home is its bier, in the middle of the yard, and stays.
				int32 CellsToAWall = INDEX_NONE;
				if (FVector Middle; !IsTheGraveyard() && Mode.CurrentFloor && CataclysmAbominationFilmsPlace(*Mode.CurrentFloor, Middle, CellsToAWall))
				{
					Film.Home = FVector(Middle.X, Middle.Y, Film.Home.Z);
					Say(FString::Printf(TEXT("its scenes begin in the middle of the widest open floor, %d cells from the nearest wall or pillar."), CellsToAWall));
				}
			}
		}
		return Film.Boss.IsValid();
	}

	void Hold(ACataclysmCharacterBase& One, float Most, float Share)
	{
		if (UAbilitySystemComponent* const Its = One.GetAbilitySystemComponent())
		{
			Its->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), Most);
			Its->SetNumericAttributeBase(Vital::GetHealthAttribute(), Most * Share);
		}
	}

	void Put(ACharacter& One, const FVector& Where, const FVector& Facing)
	{
		One.TeleportTo(FVector(Where.X, Where.Y, One.GetActorLocation().Z), FRotator(0.0, Facing.Rotation().Yaw, 0.0), /*bIsATest=*/false, /*bNoCheck=*/true);
		One.GetCharacterMovement()->StopMovementImmediately();
	}

	/** The picture looks up along X, so what lies to its right lies along Y. */
	FVector InTheWorld(const FVector2D& At) { return FVector(At.Y, At.X, 0.0); }

	/** Each of its effects once, between it and the player. */
	void DrawThemOnce(FStage& On)
	{
		const FVector Feet = ACataclysmEnemyController::FloorUnder(&On.Boss, On.Home);
		const FVector Beside = Feet + InTheWorld({400.0, 0.0});
		FLooks::DragAcross(On.Boss, Feet, 90.0, 400.0f, /*bFromTheLeft=*/false);
		FLooks::DragAcross(On.Boss, Feet, 90.0, 400.0f, /*bFromTheLeft=*/true);
		FLooks::FallOn(On.Boss, Beside, 90.0, 550.0f, /*bCrushes=*/false);
		FLooks::FallOn(On.Boss, Beside, 90.0, 800.0f, /*bCrushes=*/true);
		FLooks::DrawIn(On.Boss, On.Player);
		FLooks::TearOut(On.Boss, On.Home + FVector(0.0, 0.0, 200.0));
		FLooks::BurstAt(On.Boss, Beside, 250.0f);
		FLooks::PutTheArmIn(On.Boss, Beside);
		FLooks::HandsBreakOut(On.Boss, Feet, Beside, 150.0f, 0.5f);
		FLooks::HoldTheLegs(On.Boss, On.Player);
		FLooks::BeatTheGround(On.Boss, Beside, 90.0, 0);
		FLooks::ShedEarth(On.Boss);
		FLooks::Roar(On.Boss);
		FLooks::BreakDown(On.Boss);
		for (const TCHAR* const Path : {FLooks::Thread, FLooks::Pulls, FLooks::Runs, FLooks::Flies})
		{
			TWeakObjectPtr<UNiagaraComponent> One = FLooks::Begin(On.Boss, Path, Beside + FVector(0.0, 0.0, 60.0));
			if (One.IsValid())
			{
				One->SetAutoDestroy(true);
			}
			FLooks::LetGo(One);
		}
	}

	/** One frame of the scene. Answers whether the film goes on. */
	bool Step(FStage& On)
	{
		if (Film.Scene < 0)
		{
			Hold(On.Boss, BossHealth, 1.0f);
			if (Film.Frame == 0)
			{
				Put(On.Player, On.Home + InTheWorld({700.0, 0.0}), InTheWorld({-1.0, 0.0}));
				DrawThemOnce(On);
			}
			Film.Quiet = ShadersLeft() ? 0 : Film.Quiet + 1;
			++Film.Frame;
			if (Film.Frame > SettleFrames && (Film.Quiet > QuietFrames || FPlatformTime::Seconds() - Film.StartedAt > MostSecondsForShaders))
			{
				Say(FString::Printf(TEXT("it %s its own body, and is as high as %.0f cm."), On.Boss.WearsItsOwnBody() ? TEXT("wears") : TEXT("DOES NOT WEAR"),
									FCataclysmAbominationMoves::HeightCm * On.Boss.GetItsSize()));
				Film.Scene = 0;
				Film.Frame = 0;
			}
			return true;
		}

		const FScene& Scene = Film.Scenes[Film.Scene];
		const float Now = static_cast<float>(Film.Frame) / FramesPerSecond;
		const int32 Picture = Film.Frame / FramesAPicture;
		if (Film.Frame == 0)
		{
			// IN A LAIR NOBODY IS LEFT OF THE SCENE BEFORE: it would feed on them in the middle of this one.
			for (TActorIterator<ACataclysmEnemyCharacter> It(&On.World); It && !IsTheGraveyard(); ++It)
			{
				if (*It != &On.Boss)
				{
					It->Destroy();
				}
			}
			Put(On.Boss, On.Home, InTheWorld(Scene.PlayerAt));
			Put(On.Player, On.Home + InTheWorld(Scene.PlayerAt), -InTheWorld(Scene.PlayerAt));
			Film.bWindsUp = false;
			Say(FString::Printf(TEXT("SCENE %s"), Scene.Name));
		}
		// THE LAST FIVE SECONDS OF A WHOLE FIGHT ARE ITS DEATH.
		const float Share = Scene.bFight ? FMath::Max(1.0f - Now / (Scene.Seconds - 5.0f), 0.0f) : Scene.Health;
		const bool bDiesNow = !Film.bDead && Share <= 0.0f && Now >= OrderedAt;
		if (!Film.bDead)
		{
			Hold(On.Boss, BossHealth, FMath::Max(Share, bDiesNow ? 0.0f : 0.01f));
		}
		if (bDiesNow)
		{
			Film.bDead = true;
			On.Boss.HandleDeath();
			Say(FString::Printf(TEXT("BLOW %s %d"), Scene.Name, Picture));
		}
		// WHAT COMES WHEN IT IS DUE COMES ONLY IN THE WHOLE FIGHT.
		if (FGrave* const Grave = Cast<FGrave>(&On.Boss); Grave && !Scene.bFight)
		{
			Grave->PutOffTheHarvestUntil(static_cast<float>(On.World.GetTimeSeconds()) + 100.0f);
		}
		const int32 First = FMath::RoundToInt(OrderedAt * FramesPerSecond);
		const int32 Again = FMath::RoundToInt(Scene.AgainAfter * FramesPerSecond);
		if (!Film.bDead && (Film.Frame == First || (Again > 0 && Film.Frame > First && (Film.Frame - First) % Again == 0)))
		{
			Scene.Order(On);
		}
		if (Scene.bFight && !Film.bDead)
		{
			const FVector Away = (On.Player.GetActorLocation() - On.Boss.GetActorLocation()).GetSafeNormal2D();
			const double Apart = FVector::Dist2D(On.Player.GetActorLocation(), On.Boss.GetActorLocation());
			const bool bNear = FMath::Fmod(Now, 14.0f) < 6.0f;
			if (bNear ? Apart > 350.0 : Apart < 1000.0)
			{
				// NOT STRAIGHT AWAY, so that a wall does not stop them for good.
				On.Player.AddMovementInput(bNear ? -Away : (Away + 0.6 * FVector::CrossProduct(FVector::UpVector, Away)).GetSafeNormal2D());
			}
		}
		// WHERE A BLOW LANDED, for the sheets.
		const bool bWindsUp = On.Brain.WindingUpAbility != INDEX_NONE;
		if (Film.bWindsUp && !bWindsUp && !Film.bDead)
		{
			Say(FString::Printf(TEXT("BLOW %s %d"), Scene.Name, Picture));
		}
		Film.bWindsUp = bWindsUp;
		if (Film.Frame % FramesAPicture == 0)
		{
			FScreenshotRequest::RequestScreenshot(Film.Folder / Scene.Name / FString::Printf(TEXT("%04d.png"), Picture), /*bInShowUI=*/false,
												  /*bAddFilenameSuffix=*/false);
			++Film.Pictures;
		}
		if (++Film.Frame >= FMath::RoundToInt(Scene.Seconds * FramesPerSecond))
		{
			Film.Frame = 0;
			++Film.Scene;
		}
		return true;
	}

	bool Tick(float)
	{
		if (Film.Scene >= Film.Scenes.Num())
		{
			return Quit(true, FString::Printf(TEXT("%d scenes, %d pictures."), Film.Scenes.Num(), Film.Pictures));
		}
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
				if (!Enter(*World, *Mode))
				{
					return Quit(false, TEXT("Death's lair or its graveyard could not be entered"));
				}
				return true;
			}
			if (Film.Home.IsZero() && !FindTheBoss(*Mode))
			{
				return ++Film.Waited < SettleFrames || Quit(false, TEXT("Death's boss did not come"));
			}
			Hold(*Player, 10.0f * BossHealth, 1.0f);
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
			ACataclysmAbominationBodyCharacter* const Boss = Film.Boss.Get();
			ACataclysmEnemyController* const Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
			if (!Boss || !Brain)
			{
				// ITS BODY IS GONE BEFORE THE LAST SCENE IS OVER: the film ends with it.
				return Film.bDead ? Quit(true, FString::Printf(TEXT("%d scenes, %d pictures; its body went before the last was over."), Film.Scenes.Num(), Film.Pictures))
								  : Quit(false, TEXT("the boss is gone"));
			}
			FStage On{*World, *Mode, *Player, *Boss, *Brain, Film.Home};
			return Step(On);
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
			Quit(false, TEXT("it needs -UserDir= naming a folder of its own; tools/abomination_film.py passes it"));
			return;
		}
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmAbominationFilmOf="), Film.Of);
		Film.Scenes = ScenesOf(Film.Of);
		if (Film.Scenes.IsEmpty())
		{
			Quit(false, FString::Printf(TEXT("-CataclysmAbominationFilmOf=%s is none of lair, lair_fight, graveyard, graveyard_fight"), *Film.Of));
			return;
		}
		// THE BOSS AND NOTHING ELSE ON A FLOOR.
		Set(TEXT("Cataclysm.DungeonEnemyScale"), TEXT("0"));
		FApp::SetFixedDeltaTime(1.0 / FramesPerSecond);
		FApp::SetUseFixedTimeStep(true);
		FTSTicker::GetCoreTicker().AddTicker(TEXT("CataclysmAbominationFilm"), 0.0f, &Tick);
	}

	const FDelayedAutoRegisterHelper Register(
		EDelayedRegisterRunPhase::PreObjectSystemReady,
		[]
		{
			if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmAbominationFilm="), Film.Folder))
			{
				FCoreDelegates::GetOnPostEngineInit().AddStatic(&Prepare);
			}
		});
}

#endif // !UE_BUILD_SHIPPING
