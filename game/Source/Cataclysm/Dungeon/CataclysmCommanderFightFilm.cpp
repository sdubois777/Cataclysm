// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Blueprint/UserWidget.h"
#include "Cataclysm.h"
#include "Character/CataclysmEnemyModifiers.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmSiegeCommanderCharacter.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmOpenDungeon.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * `Cataclysm.CommanderFilm <folder> <scene+scene...>`: DEVELOPMENT ONLY. Opens the Siege Commander's field, lets him give one order after another by his own
 * brain and saves thirty pictures of each second as `<folder>/<scene>/0000.png`; then the game quits. `C:/sc1_shots/turn_commander.sh` joined them in 2027-01.
 *
 * `fight` is a whole fight of a minute: he may do everything, the player walks out of what is marked, and HIS HEALTH FALLS BY THE CLOCK, for nobody fights here.
 * `cost` saves no picture and logs what the frame costs: first his two squads alone, then all his orders beside them.
 * IT THROWS AWAY THE RUN IN PROGRESS, so start the game with a `-UserDir` of its own.
 */
namespace CataclysmCommanderFightFilmFile
{
	using FCommander = ACataclysmSiegeCommanderCharacter;

	constexpr int32 FramesASecond = 60;
	constexpr int32 FramesAPicture = 2;
	constexpr float FightSeconds = 62.0f;

	struct FScene
	{
		const TCHAR* Name;
		int32 Only;
		float Seconds;
		/** Where the player stands, from him down the field and to the right. */
		double DownCm;
		double RightCm;
		bool bHalfHealth = false;
	};

	const TCHAR* const AmongHisMen = TEXT("among");

	const FScene Scenes[] = {
		// WITHIN 6 M HE IS SEEN WHOLE: the camera shows the floor 9.2 m ahead, but his head 3 m less. At 9 m the first film showed his feet.
		{AmongHisMen, FCommander::NoOrder, 2.0f, 520.0, 0.0},
		{TEXT("signal"), FCommander::SignalShotAbility, 5.5f, 560.0, 0.0},
		{TEXT("forward"), FCommander::ForwardAbility, 9.0f, 640.0, 0.0},
		{TEXT("pistol"), FCommander::PistolAbility, 5.5f, 580.0, 150.0},
		{TEXT("kick"), FCommander::KickAbility, 4.5f, 200.0, 0.0},
		{TEXT("weapon"), FCommander::GreatWeaponAbility, 13.0f, 600.0, 0.0, true},
		{TEXT("fight"), FCommander::AnyOrder, FightSeconds, 1400.0, 0.0},
		{TEXT("cost"), FCommander::AnyOrder, 40.0f, 1100.0, 0.0},
	};

	struct FRun
	{
		TWeakObjectPtr<UWorld> World;
		FString Folder;
		TArray<FScene> Scenes;
		int32 Scene = 0;
		int32 Frame = 0;
		int32 Waited = 0;
		int32 QuietFrames = 0;
		TArray<float> Game[2];
		TArray<float> Card[2];
	};
	TUniquePtr<FRun> GRun;

	void Quit(bool bDone, const FString& Why)
	{
		if (bDone)
		{
			UE_LOG(LogCataclysm, Display, TEXT("COMMANDER FILM: DONE, %s"), *Why);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("COMMANDER FILM: %s"), *Why);
		}
		FPlatformMisc::RequestExit(false);
	}

	void Hold(AActor& Who, float Share)
	{
		if (UAbilitySystemComponent* const Its = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(&Who))
		{
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Share * Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
		}
	}

	/** MORE HEALTH THAN ANY ONE BLOW TAKES, and always full: with its own 510 one arrow killed the figure on 2027-01-01 and the film ended after two scenes. */
	void KeepAlive(AActor& Who)
	{
		if (UAbilitySystemComponent* const Its = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(&Who))
		{
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1.0e7f);
			Hold(Who, 1.0f);
		}
	}

	void HideTheInterface(UWorld& World)
	{
		for (TObjectIterator<UUserWidget> Widget; Widget; ++Widget)
		{
			if (Widget->GetWorld() == &World && Widget->IsInViewport())
			{
				Widget->RemoveFromParent();
			}
		}
		const APlayerController* const Controller = World.GetFirstPlayerController();
		if (AHUD* const Painted = Controller ? Controller->GetHUD() : nullptr)
		{
			Painted->bShowHUD = false;
		}
	}

	/** Which way he walks now: out of a shell's circle, out of the strip that is struck next, round the line of shields, or to his distance from the Commander. */
	FVector2D Way(const FCommander& Boss, const FVector2D& Here)
	{
		const FCataclysmCommanderGround Ground = Boss.Ground();
		const int32 Strip = Ground.StripOf(Here);
		if (!Boss.StripsToStrike().IsEmpty())
		{
			const FCommander::FStripToStrike& Next = Boss.StripsToStrike()[0];
			if (Strip == Next.Strip)
			{
				// INTO THE ONE THAT WAS STRUCK LAST, or the one next to it.
				int32 To = Strip == 1 ? (Here.Y > Ground.MiddleOf(1) ? 2 : 0) : 1;
				const int32 Turn = Next.Turn;
				if (Turn > 0 && Boss.LastOrderOfStrips.IsValidIndex(Turn - 1))
				{
					To = Boss.LastOrderOfStrips[Turn - 1];
				}
				return FVector2D(0.0, To > Strip ? 1.0 : -1.0);
			}
		}
		for (const FCommander::FShell& Shell : Boss.ShellsToLand())
		{
			if (FVector2D::Distance(Shell.At, Here) < FCataclysmCommanderOrders::ShellRadiusCm + 60.0)
			{
				return FVector2D(0.0, Here.Y >= Ground.MiddleOf(1) ? -1.0 : 1.0);
			}
		}
		if (const FCommander::FLine& Line = Boss.LineNow(); Line.bIsOut && Strip == Line.Strip && Line.X > Here.X - 100.0)
		{
			return FVector2D(0.0, Strip == 0 || (Strip == 1 && Here.Y > Ground.MiddleOf(1)) ? 1.0 : -1.0);
		}
		const FVector2D To = FVector2D(Boss.GetActorLocation()) - Here;
		return To.Size() > 900.0 ? To.GetSafeNormal() : FVector2D::ZeroVector;
	}

	float Middling(TArray<float>& Of)
	{
		Of.Sort();
		return Of.IsEmpty() ? -1.0f : Of[Of.Num() / 2];
	}

	bool Stage(FRun& Run, FCommander& Boss, ACharacter& Player)
	{
		const FScene& Scene = Run.Scenes[Run.Scene];
		const FCataclysmCommanderGround Ground = Boss.Ground();
		const double Z = Player.GetActorLocation().Z;
		const FVector His(Ground.High.X - 500.0, Ground.MiddleOf(1), Boss.GetActorLocation().Z);
		Boss.SetActorLocation(His, false, nullptr, ETeleportType::TeleportPhysics);
		Player.SetActorLocation(FVector(His.X - Scene.DownCm, His.Y + Scene.RightCm, Z), false, nullptr, ETeleportType::TeleportPhysics);
		Player.SetActorRotation(FRotator::ZeroRotator);
		Boss.OnlyOrder = Scene.Only;
		Boss.FightSeconds = 100.0f;
		if (Scene.bHalfHealth)
		{
			Hold(Boss, 0.49f);
		}
		if (FCString::Strcmp(Scene.Name, AmongHisMen) == 0)
		{
			// HE MUST BE FOUND IN ONE LOOK: his squads close round him, six in a row, and a gap where he stands.
			int32 Soldier = 0;
			for (TActorIterator<ACataclysmEnemyCharacter> It(Boss.GetWorld()); It; ++It)
			{
				if (*It != &Boss && UCataclysmTargeting::IsHostileTo(*It, &Player))
				{
					It->SetActorLocation(FVector(His.X + 240.0 - 240.0 * (Soldier / 6), His.Y + 230.0 * (Soldier % 6 - 2.5), It->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
					++Soldier;
				}
			}
		}
		UE_LOG(LogCataclysm, Display, TEXT("COMMANDER FILM: %s begins"), Scene.Name);
		return true;
	}

	void Measure(FRun& Run, FCommander& Boss, UWorld& World, float Seconds)
	{
		if (!GEngine->GameViewport->IsStatEnabled(TEXT("Unit")))
		{
			GEngine->Exec(&World, TEXT("stat unit"));
		}
		const bool bAll = Seconds > 14.0f;
		Boss.OnlyOrder = bAll ? FCommander::AnyOrder : FCommander::NoOrder;
		Hold(Boss, bAll ? 0.45f : 1.0f);
		const bool bCounts = (Seconds > 4.0f && !bAll) || Seconds > 18.0f;
		if (const FStatUnitData* const Now = GEngine->GameViewport->GetStatUnitData(); Now && bCounts)
		{
			Run.Game[bAll].Add(Now->RawGameThreadTime);
			Run.Card[bAll].Add(Now->RawGPUFrameTime[0]);
		}
	}

	bool Tick(float)
	{
		FRun& Run = *GRun;
		UWorld* const World = Run.World.Get();
		ACharacter* const Player = World && World->GetFirstPlayerController() ? World->GetFirstPlayerController()->GetCharacter() : nullptr;
		FCommander* Boss = nullptr;
		if (World)
		{
			for (TActorIterator<FCommander> It(World); It; ++It)
			{
				Boss = *It;
			}
		}
		if (!Player || !Boss)
		{
			if (Run.Frame > 0 || ++Run.Waited > 60 * 600)
			{
				Quit(Run.Frame > 0 && FCString::Strcmp(Run.Scenes[Run.Scene].Name, TEXT("fight")) == 0, TEXT("the Commander or the player is gone"));
				return false;
			}
			return true;
		}
		HideTheInterface(*World);
		KeepAlive(*Player);
		// NOBODY CALLS AN ARENA HERE: on 2027-01-01 one of his soldiers drew War's 1 On 1, and its ring stood round the figure in every picture.
		for (TActorIterator<ACataclysmEnemyCharacter> It(World); It; ++It)
		{
			It->ModifierRows.Remove(FName(UCataclysmEnemyModifiers::OneOnOneRow));
		}
#if WITH_EDITOR
		const bool bShadersLeft = GShaderCompilingManager && GShaderCompilingManager->GetNumRemainingJobs() > 0;
#else
		const bool bShadersLeft = false;
#endif
		if (Run.Scene == 0 && Run.Frame == 0)
		{
			Boss->OnlyOrder = FCommander::NoOrder;
			Run.QuietFrames = bShadersLeft || IsAsyncLoading() ? 0 : Run.QuietFrames + 1;
			if (Run.QuietFrames < 180)
			{
				return true;
			}
		}
		const FScene& Scene = Run.Scenes[Run.Scene];
		const bool bFight = FCString::Strcmp(Scene.Name, TEXT("fight")) == 0;
		const bool bCost = FCString::Strcmp(Scene.Name, TEXT("cost")) == 0;
		if (Run.Frame == 0 && !Stage(Run, *Boss, *Player))
		{
			return false;
		}
		const float Seconds = static_cast<float>(Run.Frame) / FramesASecond;
		if (bFight)
		{
			Hold(*Boss, FMath::Max(1.0f - Seconds / (FightSeconds - 3.0f), 0.002f));
			const FVector2D Walk = Way(*Boss, FVector2D(Player->GetActorLocation()));
			Player->AddMovementInput(FVector(Walk, 0.0), 1.0f);
			if (Seconds > FightSeconds - 3.0f && !Boss->IsActorBeingDestroyed() && Run.Frame == FMath::RoundToInt((FightSeconds - 3.0f) * FramesASecond) + 1)
			{
				Boss->HandleDeath();
			}
		}
		else if (!Scene.bHalfHealth && !bCost)
		{
			Hold(*Boss, 1.0f);
		}
		if (!bFight)
		{
			Boss->SecondsToNextSquad = 1000.0f;
		}
		if (bCost)
		{
			Measure(Run, *Boss, *World, Seconds);
		}
		else if (Run.Frame % FramesAPicture == 0)
		{
			FScreenshotRequest::RequestScreenshot(Run.Folder / Scene.Name / FString::Printf(TEXT("%04d.png"), Run.Frame / FramesAPicture), /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
		}
		if (++Run.Frame < FMath::RoundToInt(Scene.Seconds * FramesASecond))
		{
			return true;
		}
		if (bCost)
		{
			for (int32 All = 0; All < 2; ++All)
			{
				UE_LOG(LogCataclysm, Display, TEXT("COMMANDER FILM COST: %s: %.2f ms of the game thread, %.2f ms of the graphics card, %d frames"),
					   All ? TEXT("all his orders") : TEXT("two squads"), Middling(Run.Game[All]), Middling(Run.Card[All]), Run.Game[All].Num());
			}
		}
		Run.Frame = 0;
		Boss->OnlyOrder = FCommander::NoOrder;
		if (++Run.Scene < Run.Scenes.Num())
		{
			return true;
		}
		Quit(true, FString::Printf(TEXT("%d scenes"), Run.Scenes.Num()));
		return false;
	}

	void Begin(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		TArray<FString> Names;
		if (!World || GRun || Args.Num() != 2 || Args[1].ParseIntoArray(Names, TEXT("+")) == 0)
		{
			Ar.Log(TEXT("Cataclysm.CommanderFilm <folder> <among+signal+forward+pistol+kick+weapon+fight+cost>. Nothing was started."));
			return;
		}
		GRun = MakeUnique<FRun>();
		GRun->World = World;
		GRun->Folder = Args[0];
		for (const FString& Name : Names)
		{
			for (const FScene& One : Scenes)
			{
				if (Name == One.Name)
				{
					GRun->Scenes.Add(One);
				}
			}
		}
		if (GRun->Scenes.Num() != Names.Num())
		{
			Quit(false, FString::Printf(TEXT("%s names a scene there is not"), *Args[1]));
			return;
		}
		// WHAT IS NOT LOADED AHEAD IS MISSING HERE AS IT IS IN PLAY: `Cataclysm.LoadLooksAhead` keeps its 1.
		for (const auto& [Name, Value] : {TPair<const TCHAR*, const TCHAR*>(TEXT("t.MaxFPS"), TEXT("0")),
										  TPair<const TCHAR*, const TCHAR*>(TEXT("r.VSync"), TEXT("0"))})
		{
			if (IConsoleVariable* const Variable = IConsoleManager::Get().FindConsoleVariable(Name))
			{
				Variable->Set(Value, ECVF_SetByConsole);
			}
		}
		UE_LOG(LogCataclysm, Display, TEXT("COMMANDER FILM: %s"), *FCataclysmOpenDungeon::OpenTheSiegeCommander(World, {TEXT("5"), TEXT("41"), TEXT("yes")}));
		FApp::SetFixedDeltaTime(1.0 / FramesASecond);
		FApp::SetUseFixedTimeStep(true);
		FTSTicker::GetCoreTicker().AddTicker(TEXT("CataclysmCommanderFilm"), 0.0f, &Tick);
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice Command(
		TEXT("Cataclysm.CommanderFilm"),
		TEXT("Films the Siege Commander's orders, one scene after another, and quits: Cataclysm.CommanderFilm <folder> <scene+scene...>. IT THROWS AWAY THE RUN IN PROGRESS."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&Begin));
}

#endif // !UE_BUILD_SHIPPING
