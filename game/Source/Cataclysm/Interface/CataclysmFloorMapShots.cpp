// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmFloorMapShots.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystemGlobals.h"
#include "Cataclysm.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmFloorMap.h"
#include "Interface/CataclysmHUD.h"
#include "Interface/CataclysmHudScale.h"
#include "Player/CataclysmGameUserSettings.h"
#include "Interface/CataclysmSkillBar.h"
#include "Player/CataclysmPlayerController.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace
{
	/** The timers the last command set. Named for this file: a unity build joins `.cpp` files into one unit. */
	TArray<FTimerHandle> GCataclysmFloorMapShotTimers;

	/** One capture: the screen with the heads-up display, and the log line saying what the map decided. */
	void CataclysmFloorMapShotNow(TWeakObjectPtr<UWorld> WeakWorld, int32 Number)
	{
		UWorld* World = WeakWorld.Get();
		if (!World)
		{
			return;
		}
		FScreenshotRequest::RequestScreenshot(/*bInShowUI=*/true);

		const ACataclysmDungeonGameMode* Mode = World->GetAuthGameMode<ACataclysmDungeonGameMode>();
		const ACataclysmPlayerController* Controller =
			Cast<ACataclysmPlayerController>(World->GetFirstPlayerController());

		// AND THE HEADS-UP DISPLAY'S SCALE AS DRAWN DURING PLAY, with the saved Interface size it came from, and whether
		// the health bar's words and their outline lie inside the bar: the heads-up display scaling's second slice.
		const ACataclysmHUD* Hud = Controller ? Cast<ACataclysmHUD>(Controller->GetHUD()) : nullptr;
		if (Hud)
		{
			int32 SizeX = 0;
			int32 SizeY = 0;
			Controller->GetViewportSize(SizeX, SizeY);
			const UCataclysmGameUserSettings* Settings = UCataclysmGameUserSettings::Get();
			const FBox2D& Bar = Hud->HealthBarDrawn();
			FString Words;
			bool bInside = Bar.bIsValid && !Hud->HealthTextDrawn().IsEmpty();
			for (const FCataclysmPlacedText& Piece : Hud->HealthTextDrawn())
			{
				const double Spread = ACataclysmHUD::OutlineSpreadFor(Piece.Scale * ACataclysmHUD::TextScale);
				const FBox2D Drawn(Piece.Box().Min - FVector2D(Spread, Spread), Piece.Box().Max + FVector2D(Spread, Spread));
				bInside = bInside && Drawn.Min.X >= Bar.Min.X - 0.01 && Drawn.Min.Y >= Bar.Min.Y - 0.01
					&& Drawn.Max.X <= Bar.Max.X + 0.01 && Drawn.Max.Y <= Bar.Max.Y + 0.01;
				Words += FString::Printf(TEXT(" \"%s\" at %.3f, %.1f px tall, outline %.0f px;"), *Piece.Text, Piece.Scale,
										 Piece.Size.Y, Spread);
			}
			UE_LOG(LogCataclysm, Log,
				   TEXT("HUD IN PLAY %d: viewport %dx%d, saved Interface size %d%%, scale drawn %.4f (the rule says %.4f); "
						"health bar %.1f px tall;%s inside the bar %s"),
				   Number, SizeX, SizeY, Settings ? Settings->GetInterfaceSizePercent() : -1, Hud->HudScaleDrawn(),
				   UCataclysmHudScale::For(static_cast<float>(SizeX), static_cast<float>(SizeY)), Bar.GetSize().Y, *Words,
				   bInside ? TEXT("yes") : TEXT("NO"));
		}
		const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
		if (!Mode || !Mode->CurrentFloor || !Mode->CurrentFloor->IsBuilt() || !Pawn)
		{
			UE_LOG(LogCataclysm, Log, TEXT("FLOOR MAP SHOT %d: taken; no dungeon floor or no player, so no reading"),
				   Number);
			return;
		}
		const FVector2D PlayerCell = Mode->CurrentFloor->CellPositionOfWorld(Pawn->GetActorLocation());
		const FCataclysmFloorMapStairs Stairs = UCataclysmFloorMap::StairsToMark(*Mode);
		const FCataclysmFloorMapObjectives Objectives = UCataclysmFloorMap::ObjectivesToMark(*Mode, PlayerCell);
		UE_LOG(LogCataclysm, Log,
			   TEXT("FLOOR MAP SHOT %d: floor clock %.1f s, map shown %s, stairs shown %s (%s), marks %d, arrow %s, %d left"),
			   Number, Mode->SecondsOnThisFloor(), Controller->IsFloorMapShown() ? TEXT("yes") : TEXT("NO"),
			   Stairs.bShown ? TEXT("yes") : TEXT("no"), Stairs.bSealed ? TEXT("sealed") : TEXT("open"),
			   Objectives.Marks.Num(), Objectives.bArrow ? TEXT("yes") : TEXT("no"), Objectives.StillNeeded);
	}
}

bool CataclysmFloorMapShots::SecondsFrom(const TArray<FString>& Args, TArray<float>& OutSeconds, FString& OutRefused)
{
	OutSeconds.Reset();
	OutRefused.Reset();
	if (Args.IsEmpty())
	{
		OutRefused = TEXT("(nothing)");
		return false;
	}
	for (const FString& Piece : Args)
	{
		const float Seconds = FCString::Atof(*Piece);
		if (!Piece.IsNumeric() || !(Seconds > 0.0f))
		{
			OutSeconds.Reset();
			OutRefused = Piece;
			return false;
		}
		OutSeconds.Add(Seconds);
	}
	return true;
}

int32 CataclysmFloorMapShots::TakeShotsAfter(UWorld* World, const TArray<float>& Seconds, FOutputDevice& Ar)
{
	GCataclysmFloorMapShotTimers.Reset();
	ACataclysmPlayerController* Controller =
		Cast<ACataclysmPlayerController>(World ? World->GetFirstPlayerController() : nullptr);
	if (!Controller)
	{
		Ar.Log(TEXT("There is no Cataclysm player controller, so there is no floor map to photograph."));
		return 0;
	}
	if (!Controller->IsFloorMapShown())
	{
		Controller->ToggleFloorMap();
	}
	const TWeakObjectPtr<UWorld> WeakWorld(World);
	for (int32 Index = 0; Index < Seconds.Num(); ++Index)
	{
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(
			Handle, FTimerDelegate::CreateStatic(&CataclysmFloorMapShotNow, WeakWorld, Index + 1), Seconds[Index],
			/*bLoop=*/false);
		GCataclysmFloorMapShotTimers.Add(Handle);
	}
	Ar.Logf(TEXT("The floor map is shown; %d capture(s) set."), GCataclysmFloorMapShotTimers.Num());
	return GCataclysmFloorMapShotTimers.Num();
}

const TArray<FTimerHandle>& CataclysmFloorMapShots::LastTimersForTests()
{
	return GCataclysmFloorMapShotTimers;
}

namespace
{
	/** The first player's ability system, or null. Named for this file: a unity build joins `.cpp` files into one unit. */
	UCataclysmAbilitySystemComponent* CataclysmSkillBarShotsAbilities(UWorld* World)
	{
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		return Cast<UCataclysmAbilitySystemComponent>(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Controller ? Controller->GetPawn() : nullptr));
	}

	/** Presses, or releases, every slot the skill bar draws a box for, as the keys do. */
	void CataclysmSkillBarShotsPress(TWeakObjectPtr<UWorld> WeakWorld, bool bDown)
	{
		UCataclysmAbilitySystemComponent* Abilities = CataclysmSkillBarShotsAbilities(WeakWorld.Get());
		if (!Abilities)
		{
			UE_LOG(LogCataclysm, Log, TEXT("SKILL BAR SHOTS: no player ability system, so nothing was pressed"));
			return;
		}
		for (const ECataclysmAbilitySlot Slot : UCataclysmSkillBar::SlotsShown())
		{
			if (bDown)
			{
				Abilities->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(Slot));
			}
			else
			{
				Abilities->AbilityInputTagReleased(CataclysmAbilitySlots::Tag(Slot));
			}
		}
		UE_LOG(LogCataclysm, Log, TEXT("SKILL BAR SHOTS: every skill box's slot %s"), bDown ? TEXT("pressed") : TEXT("released"));
	}
}

/**
 * `Cataclysm.SkillBarShots [map] <seconds> [<seconds> ...]`: DEVELOPMENT ONLY. One second after the command, presses
 * every slot the skill bar shows, as its key would, and releases them a tenth of a second later, so the boxes show
 * their cooldown seconds; then captures the screen with the heads-up display at each time given. With `map`, the Tab
 * floor map is opened first. Written 2026-12-16 so the skill bar can be photographed with numbers showing, with nobody
 * at the keyboard. It has no automated test: it is a camera, and the captures it takes are its check.
 */
static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmSkillBarShotsCommand(
	TEXT("Cataclysm.SkillBarShots"),
	TEXT("DEVELOPMENT ONLY. Press every skill box's slot one second later, then capture the screen with the heads-up "
		 "display at each time given: Cataclysm.SkillBarShots 3, or Cataclysm.SkillBarShots map 3 with the floor map open."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			TArray<FString> Times = Args;
			const bool bMap = Times.Num() > 0 && Times[0].Equals(TEXT("map"), ESearchCase::IgnoreCase);
			if (bMap)
			{
				Times.RemoveAt(0);
			}
			TArray<float> Seconds;
			FString Refused;
			if (!World || !CataclysmFloorMapShots::SecondsFrom(Times, Seconds, Refused))
			{
				Ar.Logf(TEXT("Cataclysm.SkillBarShots takes seconds above nought; \"%s\" is not one. Nothing was set."),
						*Refused);
				return;
			}
			ACataclysmPlayerController* Controller = Cast<ACataclysmPlayerController>(World->GetFirstPlayerController());
			if (bMap && Controller && !Controller->IsFloorMapShown())
			{
				Controller->ToggleFloorMap();
			}
			const TWeakObjectPtr<UWorld> WeakWorld(World);
			FTimerHandle Press;
			World->GetTimerManager().SetTimer(Press, FTimerDelegate::CreateStatic(&CataclysmSkillBarShotsPress, WeakWorld, true),
											  1.0f, false);
			FTimerHandle Release;
			World->GetTimerManager().SetTimer(
				Release, FTimerDelegate::CreateStatic(&CataclysmSkillBarShotsPress, WeakWorld, false), 1.1f, false);
			for (int32 Index = 0; Index < Seconds.Num(); ++Index)
			{
				FTimerHandle Shot;
				World->GetTimerManager().SetTimer(
					Shot, FTimerDelegate::CreateStatic(&CataclysmFloorMapShotNow, WeakWorld, Index + 1), Seconds[Index],
					false);
			}
			Ar.Logf(TEXT("Skill bar shots: map %s; slots pressed at 1 s; %d capture(s) set."),
					bMap ? TEXT("opened") : TEXT("left closed"), Seconds.Num());
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmFloorMapShotsCommand(
	TEXT("Cataclysm.FloorMapShots"),
	TEXT("DEVELOPMENT ONLY. Open the floor map and capture the screen with the heads-up display that many seconds of game "
		 "time later, once for each number: Cataclysm.FloorMapShots 6, or Cataclysm.FloorMapShots 290 306. Each capture "
		 "goes to Saved/Screenshots and logs a FLOOR MAP SHOT line."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			TArray<float> Seconds;
			FString Refused;
			if (!CataclysmFloorMapShots::SecondsFrom(Args, Seconds, Refused))
			{
				Ar.Logf(TEXT("Cataclysm.FloorMapShots takes seconds above nought; \"%s\" is not one. Nothing was set."),
						*Refused);
				return;
			}
			CataclysmFloorMapShots::TakeShotsAfter(World, Seconds, Ar);
		}));

#endif // !UE_BUILD_SHIPPING
