// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Cataclysm.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmOpenDungeon.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Parse.h"
#include "Player/CataclysmEmpireTree.h"
#include "Player/CataclysmPlayerController.h"
#include "Save/CataclysmSaveRecords.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * PICTURES OF THE OWNER'S NEW PASSIVES OF 2027-01-01 out of the game itself: the stairs and the marked prey on the Tab map
 * from the first second, Double Time's line, Clean Sweep's marks and its item, an enemy that gets up again by Endless
 * Ranks, a floor that Lords of the Deep ends with a boss, and The High Roller's line. `tools/new_passives_film.py` starts
 * it. It needs `-CataclysmNewPassives=<folder>` and a `-UserDir=` of its own, because the game saves this run as it saves
 * any. `-CataclysmNewPassivesPlace=field` takes them on War's battlefield, which is open and light, in place of Death's
 * village, which is dark. THE PLAYER HOLDS THE NODES' FIGURES and not their points: no tree of anybody's is touched.
 */
namespace CataclysmNewPassivesFilm
{
	constexpr int32 FramesPerSecond = 30;
	constexpr double MostSecondsToAFloor = 900.0;
	/** One picture in this many frames while an enemy lies, gets up and stands. */
	constexpr int32 RiseEvery = 3;

	FString Folder;
	FString Place;
	double StartedAt = 0.0;
	bool bOpened = false;
	int32 Frame = 0;
	int32 Pictures = 0;
	FString Missing;

	void Quit(bool bDone, const FString& Why)
	{
		if (bDone)
		{
			UE_LOG(LogCataclysm, Display, TEXT("NEW PASSIVES FILM: done. %s"), *Why);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("NEW PASSIVES FILM FAILED: %s"), *Why);
		}
		FPlatformMisc::RequestExitWithStatus(/*bForce=*/false, bDone ? 0 : 1);
	}

	void Take(const TCHAR* Name)
	{
		++Pictures;
		FScreenshotRequest::RequestScreenshot(Folder / FString::Printf(TEXT("%s.png"), Name), /*bInShowUI=*/true,
											  /*bAddFilenameSuffix=*/false);
	}

	/** What a player holding the nodes has, with the chances this moment of the film is about at one. */
	FCataclysmEmpireTreePlayerBonuses Held(bool bRises, bool bFloorBoss)
	{
		FCataclysmEmpireTreePlayerBonuses Bonuses;
		Bonuses.bStairsShown = true;
		Bonuses.MarkedPreyItems = 2;
		Bonuses.CleanSweepShare = 0.80f;
		Bonuses.LootQuantityPerQuickFloor = 0.10f;
		Bonuses.QuickFloorCap = 1.0f;
		Bonuses.bBossDropsGambled = true;
		Bonuses.RisesAgainPerActiveType = bRises ? 1.0f : 0.0f;
		Bonuses.RisesAgainCap = 1.0f;
		Bonuses.FloorBossChance = bFloorBoss ? 1.0f : 0.0f;
		return Bonuses;
	}

	/** MORE HEALTH THAN ANY ONE BLOW TAKES, and always full: with its own 510 the floor's boss killed the figure on 2027-01-01, the
	 * walk ended, and the film waited for its last picture until it was stopped. */
	void KeepAlive(AActor* Who)
	{
		if (UAbilitySystemComponent* const Its = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Who))
		{
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1.0e7f);
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
										 Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
		}
	}

	/** The player's blow, which kills: none of its modifiers, whose second lives are not what is filmed. */
	void Kill(ACataclysmPlayerCharacter* Player, ACataclysmEnemyCharacter* Victim)
	{
		Victim->ModifierRows.Reset();
		FCataclysmHitDelivery Certain;
		Certain.bCannotBeEvaded = true;
		UCataclysmSkillEffects::ApplyHit(Player, Victim, 1.0e7f, FGameplayTagContainer(), Certain);
	}

	/** The floor's living enemies, the nearest to the player first. */
	TArray<ACataclysmEnemyCharacter*> Living(const ACataclysmDungeonGameMode& Mode, const ACataclysmPlayerCharacter& Player)
	{
		TArray<ACataclysmEnemyCharacter*> Out;
		for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
		{
			if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy))
			{
				Out.Add(Enemy.Get());
			}
		}
		Out.Sort([&Player](const ACataclysmEnemyCharacter& A, const ACataclysmEnemyCharacter& B)
				 { return A.GetSquaredDistanceTo(&Player) < B.GetSquaredDistanceTo(&Player); });
		return Out;
	}

	void ShowTheMap(ACataclysmPlayerController& Controller, bool bShown)
	{
		if (Controller.IsFloorMapShown() != bShown)
		{
			Controller.ToggleFloorMap();
		}
	}

	void Want(bool bIs, const TCHAR* What)
	{
		if (!bIs)
		{
			Missing += FString::Printf(TEXT(" %s;"), What);
		}
	}

	/** One enemy of the floor put four metres from the player, up the picture, for its death to be seen. */
	ACataclysmEnemyCharacter* BringOne(ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player)
	{
		for (ACataclysmEnemyCharacter* Enemy : Living(Mode, Player))
		{
			if (Enemy->RarityStep <= 1 && Enemy->PaysForItsDeath())
			{
				FVector At = Player.GetActorLocation() + FVector(250.0, 250.0, 0.0);
				At.Z = Enemy->GetActorLocation().Z;
				Enemy->SetActorLocation(At, /*bSweep=*/false);
				return Enemy;
			}
		}
		return nullptr;
	}

	/** One frame of the film on the floor. Answers whether there is another. */
	bool Step(ACataclysmDungeonGameMode& Mode, ACataclysmPlayerController& Controller, ACataclysmPlayerCharacter& Player)
	{
		constexpr int32 S = FramesPerSecond;
		constexpr int32 RiseFrom = 12 * S;
		constexpr int32 RiseTo = 17 * S;
		static TWeakObjectPtr<ACataclysmEnemyCharacter> Waiting;
		KeepAlive(&Player);
		const int32 Now = Frame++;
		if (Now == 2 * S)
		{
			ShowTheMap(Controller, true);
		}
		else if (Now == 3 * S)
		{
			Want(Mode.MarkedPreyNow() != nullptr, TEXT("no marked prey on the first floor"));
			Take(TEXT("1_stairs_and_marked_prey"));
		}
		else if (Now == 4 * S)
		{
			Want(Mode.GoDownOneFloor(&Player), TEXT("the second floor was not reached"));
			Want(Mode.QuickFloorsSoFar() == 1, TEXT("Double Time did not count the floor"));
		}
		else if (Now == 5 * S)
		{
			Take(TEXT("2_double_time"));
		}
		else if (Now == 9 * S)
		{
			// NINE IN TEN DEAD, the farthest first, so that those left are near the player and on the map.
			const TArray<ACataclysmEnemyCharacter*> All = Living(Mode, Player);
			const int32 Stay = FMath::Max(3, All.Num() / 10);
			for (int32 Index = All.Num() - 1; Index >= Stay; --Index)
			{
				Kill(&Player, All[Index]);
			}
		}
		else if (Now == 10 * S)
		{
			Take(TEXT("3_clean_sweep_the_rest"));
		}
		else if (Now == RiseFrom)
		{
			ShowTheMap(Controller, false);
			Mode.SetEmpireTreePlayerBonusesForTests(Held(/*bRises=*/true, false));
			Waiting = BringOne(Mode, Player);
			Want(Waiting.IsValid(), TEXT("nobody to rise again"));
		}
		else if (Now == RiseFrom + 6 && Waiting.IsValid())
		{
			Kill(&Player, Waiting.Get());
			Want(Mode.WaitingToRise() == 1, TEXT("the dead enemy is not about to rise"));
			Mode.SetEmpireTreePlayerBonusesForTests(Held(false, false));
		}
		else if (Now > RiseFrom + 6 && Now <= RiseTo && Now % RiseEvery == 0)
		{
			Take(*FString::Printf(TEXT("4_rises_%03d"), Now - RiseFrom - 6));
		}
		else if (Now == RiseTo + 1)
		{
			Want(Mode.WaitingToRise() == 0, TEXT("the enemy has not risen"));
			for (ACataclysmEnemyCharacter* Enemy : Living(Mode, Player))
			{
				Kill(&Player, Enemy);
			}
		}
		else if (Now == RiseTo + S)
		{
			Want(Mode.FloorRuleStateNow().bCleanSweepPaid, TEXT("Clean Sweep did not pay"));
			Take(TEXT("5_clean_sweep_item"));
		}
		else if (Now == RiseTo + 5 * S)
		{
			Mode.SetEmpireTreePlayerBonusesForTests(Held(false, /*bFloorBoss=*/true));
			Want(Mode.GoDownOneFloor(&Player), TEXT("the third floor was not reached"));
			Want(Mode.FloorBossNow() != nullptr, TEXT("Lords of the Deep put no boss on the floor"));
			ShowTheMap(Controller, true);
		}
		else if (Now == RiseTo + 10 * S)
		{
			Take(TEXT("6_lords_of_the_deep"));
			if (ACataclysmEnemyCharacter* const Boss = Mode.FloorBossNow())
			{
				ShowTheMap(Controller, false);
				Player.SetActorLocation(Boss->GetActorLocation() - FVector(500.0, 0.0, 0.0));
			}
		}
		else if (Now == RiseTo + 11 * S)
		{
			Take(TEXT("7_the_boss"));
		}
		else if (Now == RiseTo + 11 * S + 2)
		{
			if (ACataclysmEnemyCharacter* const Boss = Mode.FloorBossNow())
			{
				Kill(&Player, Boss);
			}
		}
		else if (Now == RiseTo + 12 * S)
		{
			Take(TEXT("8_the_high_roller"));
		}
		else if (Now > RiseTo + 13 * S)
		{
			Quit(Missing.IsEmpty(), Missing.IsEmpty() ? FString::Printf(TEXT("%d pictures."), Pictures) : TEXT("Missing:") + Missing);
			return false;
		}
		return true;
	}

	bool Tick(float)
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			UWorld* const World = Context.WorldType == EWorldType::Game ? Context.World() : nullptr;
			ACataclysmDungeonGameMode* const Mode = World ? World->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
			ACataclysmPlayerController* const Controller =
				World ? Cast<ACataclysmPlayerController>(World->GetFirstPlayerController()) : nullptr;
			ACataclysmPlayerCharacter* const Player =
				Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
			if (!Mode || !Player || !World->HasBegunPlay() || !Mode->CurrentFloor || !Mode->CurrentFloor->IsBuilt())
			{
				continue;
			}
			if (!bOpened)
			{
				bOpened = true;
				Mode->SetEmpireTreePlayerBonusesForTests(Held(false, false));
				// A PLACE, because the command passes over a Horde for one, whose arenas mark no prey.
				const FString Said = FCataclysmOpenDungeon::OpenAPlace(
					World, Place == TEXT("field") ? ECataclysmDungeonPlace::WarField : ECataclysmDungeonPlace::DeathVillage,
					{TEXT("1"), TEXT("547"), TEXT("yes")});
				UE_LOG(LogCataclysm, Display, TEXT("NEW PASSIVES FILM: %s"), *Said);
				if (Mode->EmpireDungeonId == INDEX_NONE)
				{
					Quit(false, TEXT("no dungeon was entered"));
					return false;
				}
				return true;
			}
#if WITH_EDITOR
			if (Frame < 2 * FramesPerSecond && GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
			{
				return true;
			}
#endif
			return Step(*Mode, *Controller, *Player);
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
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmNewPassivesPlace="), Place);
		FApp::SetFixedDeltaTime(1.0 / FramesPerSecond);
		FApp::SetUseFixedTimeStep(true);
		FTSTicker::GetCoreTicker().AddTicker(TEXT("CataclysmNewPassivesFilm"), 0.0f, &Tick);
	}

	const FDelayedAutoRegisterHelper Register(
		EDelayedRegisterRunPhase::PreObjectSystemReady,
		[]
		{
			if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmNewPassives="), Folder))
			{
				FCoreDelegates::GetOnPostEngineInit().AddStatic(&Prepare);
			}
		});
}

#endif // !UE_BUILD_SHIPPING
