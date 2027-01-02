// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Cataclysm.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "Interface/CataclysmInventoryScreen.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "TimerManager.h"
#include "UnrealClient.h"

/**
 * `Cataclysm.InventoryShots <seconds>`: DEVELOPMENT ONLY. That many seconds later the player wears a full set and carries thirty pieces of
 * every size and rarity, the inventory is opened with its key, and the mouse is put where each picture needs it and pressed: a camera, and
 * its captures are its check. The pictures, in this order:
 *   1. the screen as it opens; 2. the same after the sort button; 3. a helm lifted, over free cells (green); 4. over one other piece (white);
 *   5. over two (red); 6. the cursor over a piece, for its tool tip; 7. a bag so full that three pieces stand beside it.
 * AND WHAT IT COSTS: the mean time of a frame over four seconds with the screen shut and the game paused, and the same with it open.
 */
namespace CataclysmInventoryShots
{
	using FScreen = UCataclysmInventoryScreen;

	/** One run at a time. */
	TWeakObjectPtr<ACataclysmPlayerController> Player;

	void After(float Seconds, TFunction<void()> Step)
	{
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Step](float)
		{
			if (Player.IsValid())
			{
				Step();
			}
			return false;
		}), Seconds);
	}

	UCataclysmInventoryComponent* Bag()
	{
		const ACataclysmPlayerCharacter* const Character = Player.IsValid() ? Cast<ACataclysmPlayerCharacter>(Player->GetPawn()) : nullptr;
		return Character ? Character->GetInventory() : nullptr;
	}

	/** A piece of the `Rarity`th rarity: up to four affixes, and from the fifth on up to four enchantments. */
	FCataclysmItem PieceOf(const TCHAR* Base, int32 Rarity)
	{
		static const TCHAR* const Affixes[] = {TEXT("Stat_Flat_armor"), TEXT("Stat_Flat_evasion"), TEXT("Stat_Flat_maximum_health"),
											   TEXT("Resistance_Single_resistance")};
		FCataclysmItem Item;
		Item.Base = FName(Base);
		Item.GearLevel = 3;
		for (int32 Index = 0; Index < FMath::Min(Rarity, 3); ++Index)
		{
			FCataclysmRolledAffix& Affix = Item.Affixes.AddDefaulted_GetRef();
			Affix.Affix = FName(Affixes[Index]);
			Affix.Tier = 3;
			Affix.Roll = 0.5f;
		}
		Item.EnchantmentCount = FMath::Max(Rarity - 3, 0);
		return Item;
	}

	/** Puts the mouse at a point of the panel, in the panel's own pixels. */
	void PointAt(const FVector2D& OnThePanel)
	{
		int32 Wide = 0, High = 0;
		Player->GetViewportSize(Wide, High);
		const FVector2D View(Wide, High);
		const FVector2D At = View * 0.5 + (OnThePanel - FVector2D(FScreen::PanelWidthPx, FScreen::PanelHeightPx) * 0.5) * UWidgetLayoutLibrary::GetViewportScale(Player.Get());
		Player->SetMouseLocation(FMath::RoundToInt32(At.X), FMath::RoundToInt32(At.Y));
	}

	/** The middle of a cell of the bag. */
	FVector2D CellAt(double Column, double Row)
	{
		return FVector2D(FScreen::BagLeftPx, FScreen::BagTopPx) + FVector2D(Column + 0.5, Row + 0.5) * FScreen::CellPx;
	}

	void Capture(int32 Number, const TCHAR* What)
	{
		const UCataclysmInventoryComponent* const Carried = Bag();
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("InventoryShot_%d"), Number), /*bInShowUI=*/true, /*bAddFilenameSuffix=*/false);
		UE_LOG(LogCataclysm, Log, TEXT("INVENTORY SHOT %d: %s; %d pieces, %d cells, %d beside the bag, holding %d"), Number, What,
			   Carried ? Carried->NumItems() : 0, Carried ? Carried->NumCellsUsed() : 0, Carried ? Carried->NumBeside() : 0,
			   Carried ? Carried->HeldSlot() : INDEX_NONE);
	}

	/** Says the mean time of a frame over the next `Seconds`, and the slowest. */
	void Measure(const TCHAR* What, double Seconds)
	{
		struct FFrames
		{
			double Began = FPlatformTime::Seconds();
			double Last = Began;
			double Slowest = 0.0;
			int32 Count = 0;
		};
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([What, Seconds, Frames = MakeShared<FFrames>()](float)
		{
			const double At = FPlatformTime::Seconds();
			++Frames->Count;
			Frames->Slowest = FMath::Max(Frames->Slowest, At - Frames->Last);
			Frames->Last = At;
			if (At - Frames->Began < Seconds)
			{
				return true;
			}
			UE_LOG(LogCataclysm, Log, TEXT("INVENTORY SHOTS: %s, %.3f ms a frame over %d frames, the slowest %.3f ms"), What,
				   (At - Frames->Began) * 1000.0 / Frames->Count, Frames->Count, Frames->Slowest * 1000.0);
			return false;
		}));
	}

	/** Presses on the first helm where it lies, wherever the sort has put it: lifts it, or puts it down there again. */
	void PressOnTheHelm()
	{
		const FCataclysmCarriedSlot* const Helm = Bag()->GetSlots().FindByPredicate([](const FCataclysmCarriedSlot& Slot)
		{
			return Slot.Item.Base == FName(TEXT("Head_Helm"));
		});
		if (Helm)
		{
			PointAt(CellAt(Helm->Column + 0.5, Helm->Row + 0.5));
			Player->PressOnTheInventoryScreen();
		}
	}

	void Open(TWeakObjectPtr<UWorld> WeakWorld)
	{
		UWorld* const World = WeakWorld.Get();
		Player = World ? Cast<ACataclysmPlayerController>(World->GetFirstPlayerController()) : nullptr;
		ACataclysmPlayerCharacter* const Character = Player.IsValid() ? Cast<ACataclysmPlayerCharacter>(Player->GetPawn()) : nullptr;
		if (!Bag() || !Character->GetEquipment())
		{
			UE_LOG(LogCataclysm, Error, TEXT("INVENTORY SHOTS: FAILED, no player character with a bag"));
			FPlatformMisc::RequestExit(false);
			return;
		}
		// AS IN PLAY, where every character has a look and the screen copies the body that wears it. One started from a command line has
		// none: until 2026-12-31 these pictures showed the stage's own figure in linen beside a full set of armour.
		if (ACataclysmPlayerState* const State = Character->GetPlayerState<ACataclysmPlayerState>(); State && !State->HasLook())
		{
			State->SetLook(FCataclysmCharacterLook());
		}
		const TCHAR* const Worn[] = {TEXT("Head_Helm"), TEXT("Shoulders_Pauldrons"), TEXT("Chest_Cuirass"), TEXT("Gloves_Gauntlets"), TEXT("Pants_Greaves"),
			TEXT("Boots_Sabatons"), TEXT("Belt_Cinch"), TEXT("Necklace_Amulet"), TEXT("Relic_Idol"), TEXT("Ring_Band"), TEXT("Ring_Signet"), TEXT("Ring_Halo"),
			TEXT("Ring_Coil"), TEXT("Weapon_Sword_Falchion")};
		const TCHAR* const Carried[] = {TEXT("Ring_Circle"), TEXT("Weapon_Greatsword"), TEXT("Head_Helm"), TEXT("Weapon_Dagger_Kris"), TEXT("Weapon_Greataxe"),
			TEXT("Relic_Codex"), TEXT("Weapon_Staff_Crosier"), TEXT("Chest_Cuirass"), TEXT("Weapon_Sword"), TEXT("Weapon_Shield"), TEXT("Gloves_Gauntlets"),
			TEXT("Weapon_Spear"), TEXT("Belt_Cinch"), TEXT("Weapon_Wand"), TEXT("Boots_Sabatons"), TEXT("Weapon_Crossbow"), TEXT("Necklace_Torc"),
			TEXT("Weapon_Greatsword_Flamberge"), TEXT("Pants_Greaves"), TEXT("Relic_Fetish"), TEXT("Weapon_Whip"), TEXT("Weapon_Sword_Rune_Sword"),
			TEXT("Shoulders_Pauldrons"), TEXT("Ring_Signet"), TEXT("Weapon_Fist"), TEXT("Weapon_Two_Handed_Crossbow"), TEXT("Necklace_Pendant"), TEXT("Weapon_Axe")};
		// `-CataclysmShotsWorn=4`: EVERY WORN PIECE OF ONE RARITY (1 Everyday, 2 Quality, 3 Superb, 4 Masterful), for looking at one step of quality
		// on the whole figure. The bag stays as it is.
		int32 AllWorn = INDEX_NONE;
		FParse::Value(FCommandLine::Get(), TEXT("CataclysmShotsWorn="), AllWorn);
		int32 Rarity = 0;
		for (const TCHAR* const Base : Worn)
		{
			FCataclysmItem Off, AlsoOff;
			ECataclysmGearSlot Slot = ECataclysmGearSlot::Count;
			const int32 InTurn = Rarity++ % 8;
			Character->GetEquipment()->Equip(PieceOf(Base, AllWorn != INDEX_NONE ? AllWorn : InTurn), Off, AlsoOff, Slot);
		}
		Bag()->RemoveEverything();
		for (const TCHAR* const Base : Carried)
		{
			Bag()->AddItem(PieceOf(Base, Rarity++ % 8));
		}
		bool bIntoTheCharacter = false;
		UCataclysmGameInstance::AddGoldFor(World, 12340, bIntoTheCharacter);

		// A FIRST OPENING STARTS THE LOADS, which nobody waits for; what is measured and pictured comes after them.
		Player->PressAScreenToggleKey(EKeys::I);
		// SHUT AND PAUSED: the open screen pauses the game in a dungeon, and a running game would cost more by itself.
		After(12.0f, [] { Player->PressAScreenToggleKey(EKeys::I); Player->HoldUntilFirstInput(); });
		After(13.0f, [] { Measure(TEXT("the screen shut"), 4.0); });
		After(18.0f, [] { Player->ReleaseTheHold(); Player->PressAScreenToggleKey(EKeys::I); PointAt(FVector2D(20.0, 760.0)); });
		After(20.0f, [] { Measure(TEXT("the screen open"), 4.0); });
		After(25.0f, [] { Capture(1, TEXT("as it opens")); });
		After(26.0f, []
		{
			PointAt(FVector2D(FScreen::SortLeftPx + 20.0, FScreen::SortTopPx + 12.0));
			Player->PressOnTheInventoryScreen();
			PointAt(FVector2D(20.0, 760.0));
		});
		After(28.0f, [] { Capture(2, TEXT("sorted")); });
		After(29.0f, []
		{
			PressOnTheHelm();
			PointAt(CellAt(17.5, 8.5));
		});
		// THE MOUSE MOVES HALF A SECOND AFTER A PICTURE: the picture is taken at the end of the frame, and showed the next place.
		After(30.0f, [] { Capture(3, TEXT("a helm over free cells")); });
		After(30.5f, [] { PointAt(CellAt(1.0, 2.0)); });
		After(31.0f, [] { PointAt(CellAt(0.5, 2.0)); });
		After(32.0f, [] { Capture(4, TEXT("a helm over one other piece")); });
		After(32.5f, [] { PointAt(CellAt(1.5, 2.0)); });
		After(33.5f, [] { Capture(5, TEXT("a helm over two pieces")); });
		After(34.0f, []
		{
			PointAt(CellAt(17.5, 8.5));
			Player->PressOnTheInventoryScreen();
			PointAt(CellAt(0.5, 2.0));
		});
		After(37.0f, [] { Capture(6, TEXT("the cursor over a piece")); });
		After(38.0f, []
		{
			// AS AN OLD BAG OF 48 SLOTS COMES IN: pieces without a place, more than there is room for.
			TArray<FCataclysmCarriedSlot> Old = Bag()->GetSlots();
			for (int32 More = 0; More < 13; ++More)
			{
				FCataclysmCarriedSlot& Slot = Old.AddDefaulted_GetRef();
				Slot.Item = PieceOf(More % 2 ? TEXT("Weapon_Greatsword_Claymore") : TEXT("Chest_Cuirass"), More % 8);
				Slot.Quantity = 1;
			}
			for (FCataclysmCarriedSlot& Slot : Old)
			{
				Slot.Column = Slot.Row = INDEX_NONE;
			}
			Bag()->RestoreSlots(Old);
			PointAt(FVector2D(20.0, 760.0));
		});
		After(40.0f, [] { Capture(7, TEXT("more than there is room for")); });
		// THE BAG FULL, a piece lifted and put down again: what the whole panel costs at once.
		After(42.0f, [] { Measure(TEXT("the bag full, one piece lifted and put down"), 4.0); });
		After(43.0f, [] { PressOnTheHelm(); });
		After(44.0f, [] { PressOnTheHelm(); });
		After(48.0f, [] { UE_LOG(LogCataclysm, Log, TEXT("INVENTORY SHOTS: DONE")); FPlatformMisc::RequestExit(false); });
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmInventoryShotsCommand(
	TEXT("Cataclysm.InventoryShots"),
	TEXT("DEVELOPMENT ONLY. That many seconds later, fill the bag, take seven pictures of the inventory in use, say what it costs a frame, and "
		 "quit: Cataclysm.InventoryShots 15."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			const float Start = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 0.0f;
			if (!World || Start <= 0.0f)
			{
				Ar.Logf(TEXT("Cataclysm.InventoryShots takes seconds above nought. Nothing was set."));
				return;
			}
			FTimerHandle Opening;
			World->GetTimerManager().SetTimer(
				Opening, FTimerDelegate::CreateStatic(&CataclysmInventoryShots::Open, TWeakObjectPtr<UWorld>(World)), Start, false);
		}));

#endif // !UE_BUILD_SHIPPING
