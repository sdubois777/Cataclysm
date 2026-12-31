// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Blueprint/UserWidget.h"
#include "Cataclysm.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Containers/Ticker.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmInventoryWidget.h"
#include "Interface/CataclysmItemPictures.h"
#include "Interface/CataclysmMerchantWidget.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Misc/OutputDevice.h"
#include "Player/CataclysmPlayerController.h"
#include "TimerManager.h"
#include "UnrealClient.h"

/**
 * `Cataclysm.ItemPictureShots <seconds>`: DEVELOPMENT ONLY. That many seconds later the picture of every weapon with a model of its own
 * and of every ring, necklace and relic is asked for, and when all are there some are worn, the others and a helm lie in the bag, and two
 * pictures are taken: the inventory, then the merchant's Sell list. ONE THAT IS NOT THERE AFTER 30 SECONDS is an error that names it.
 * A camera, as `Cataclysm.MerchantShots` is: its pictures are its check. The rarities go round so that every frame's colour is seen.
 */
namespace CataclysmItemPictureShots
{
	void After(float Seconds, TFunction<void()> Step)
	{
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Step](float)
		{
			Step();
			return false;
		}), Seconds);
	}

	void Capture(const TCHAR* What, int32 Pieces)
	{
		FScreenshotRequest::RequestScreenshot(/*bInShowUI=*/true);
		UE_LOG(LogCataclysm, Log, TEXT("ITEM PICTURE SHOT: %s, %d pieces with a picture"), What, Pieces);
	}

	/** The slot in words of a base that is a ring, a necklace or a relic, else empty. All of them have a picture since 2026-12-31. */
	FString SmallSlotOf(const FName& Base)
	{
		const UDataTable* const Bases = UCataclysmItemModifiers::LoadBaseTable();
		const FCataclysmItemBaseRow* const Row = Bases ? Bases->FindRow<FCataclysmItemBaseRow>(Base, TEXT("item picture shots"), /*bWarnIfRowMissing=*/false) : nullptr;
		return Row && (Row->Slot == TEXT("Ring") || Row->Slot == TEXT("Necklace") || Row->Slot == TEXT("Relic")) ? Row->Slot : FString();
	}

	/** Every base that must have a picture: a weapon with a model of its own, and every ring, necklace and relic. */
	TArray<FName> WithAPicture()
	{
		TArray<FName> All;
		if (const UDataTable* const Weapons = UCataclysmWeaponMeshes::LoadTable())
		{
			All = Weapons->GetRowNames().FilterByPredicate([Weapons](const FName& Base) { return UCataclysmWeaponMeshes::HasAModelOfItsOwn(Weapons, Base); });
		}
		if (const UDataTable* const Bases = UCataclysmItemModifiers::LoadBaseTable())
		{
			All.Append(Bases->GetRowNames().FilterByPredicate([](const FName& Base) { return !SmallSlotOf(Base).IsEmpty(); }));
		}
		return All;
	}

	void Open(TWeakObjectPtr<UWorld> WeakWorld)
	{
		UWorld* const World = WeakWorld.Get();
		ACataclysmPlayerController* const Controller = World ? Cast<ACataclysmPlayerController>(World->GetFirstPlayerController()) : nullptr;
		ACataclysmPlayerCharacter* const Character = Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
		UCataclysmInventoryComponent* const Bag = Character ? Character->GetInventory() : nullptr;
		UCataclysmEquipmentComponent* const Worn = Character ? Character->FindComponentByClass<UCataclysmEquipmentComponent>() : nullptr;
		if (!Bag || !Worn)
		{
			UE_LOG(LogCataclysm, Log, TEXT("ITEM PICTURE SHOTS: no player character with a bag, so nothing was opened"));
			FPlatformMisc::RequestExit(false);
			return;
		}
		// THE LONGEST NAME OF ALL, at the rarity whose name is longest, FIRST: whether it fits beside its picture on a line.
		FCataclysmItem Longest;
		Longest.Base = FName(TEXT("Weapon_Greatsword_Executioners_Sword"));
		Longest.GearLevel = 3;
		Longest.EnchantmentCount = UCataclysmItemValues::EnchantmentSlotsPerPiece;
		Bag->AddItem(Longest);
		int32 Pieces = 0;
		TSet<FString> SlotsWorn;
		for (const FName& Base : WithAPicture())
		{
			FCataclysmItem Item;
			Item.Base = Base;
			Item.GearLevel = 3;
			Item.EnchantmentCount = Pieces % 4;
			// WORN: the first weapon, every ring, the first necklace and the first relic, so that the worn slots show pictures too.
			const FString Small = SmallSlotOf(Base);
			const bool bFirstOfItsSlot = !Small.IsEmpty() && !SlotsWorn.Contains(Small);
			SlotsWorn.Add(Small);
			if (Pieces++ == 0 || Small == TEXT("Ring") || bFirstOfItsSlot)
			{
				FCataclysmItem Off, AlsoOff;
				ECataclysmGearSlot Slot = ECataclysmGearSlot::Count;
				Worn->Equip(Item, Off, AlsoOff, Slot);
				continue;
			}
			Bag->AddItem(Item);
		}
		FCataclysmItem Helm;
		Helm.Base = FName(TEXT("Head_Helm"));
		Bag->AddItem(Helm);

		UCataclysmInventoryWidget* const Screen = CreateWidget<UCataclysmInventoryWidget>(Controller, UCataclysmInventoryWidget::StaticClass());
		if (!Screen)
		{
			UE_LOG(LogCataclysm, Log, TEXT("ITEM PICTURE SHOTS: the inventory did not open"));
			FPlatformMisc::RequestExit(false);
			return;
		}
		Screen->AddToViewport();
		After(2.0f, [Pieces] { Capture(TEXT("the inventory"), Pieces); });
		After(3.5f, [WeakScreen = TWeakObjectPtr<UCataclysmInventoryWidget>(Screen), WeakController = TWeakObjectPtr<ACataclysmPlayerController>(Controller)]
		{
			if (WeakScreen.IsValid())
			{
				WeakScreen->RemoveFromParent();
			}
			if (WeakController.IsValid())
			{
				WeakController->ToggleMerchant();
				if (UCataclysmMerchantWidget* const Merchant = WeakController->GetMerchantScreen())
				{
					Merchant->Press(TEXT("Tab:Sell"));
				}
			}
		});
		After(6.0f, [Pieces] { Capture(TEXT("the merchant's list"), Pieces); });
		After(7.5f, [] { UE_LOG(LogCataclysm, Log, TEXT("ITEM PICTURE SHOTS: DONE")); FPlatformMisc::RequestExit(false); });
	}

	/** Asks for every picture, which starts its load, until all are there: a drawn game never waits for one (`FCataclysmReadyAssets`). */
	void WaitForThem(TWeakObjectPtr<UWorld> WeakWorld)
	{
		constexpr double LongestWaitSeconds = 30.0;
		const TArray<FName> Wanted = WithAPicture();
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakWorld, Wanted, Began = FPlatformTime::Seconds()](float)
		{
			TArray<FString> Missing;
			for (const FName& Base : Wanted)
			{
				if (!FCataclysmItemPictures::PictureFor(Base))
				{
					Missing.Add(Base.ToString());
				}
			}
			if (Missing.IsEmpty() && !Wanted.IsEmpty())
			{
				UE_LOG(LogCataclysm, Log, TEXT("ITEM PICTURE SHOTS: all %d pictures are there after %.1f seconds"), Wanted.Num(), FPlatformTime::Seconds() - Began);
				Open(WeakWorld);
				return false;
			}
			if (FPlatformTime::Seconds() - Began < LongestWaitSeconds && !Wanted.IsEmpty())
			{
				return true;
			}
			UE_LOG(LogCataclysm, Error, TEXT("ITEM PICTURE SHOTS: FAILED, %d of %d pictures are not there after %.0f seconds: %s"), Missing.Num(), Wanted.Num(),
				   LongestWaitSeconds, *FString::Join(Missing, TEXT(", ")));
			FPlatformMisc::RequestExit(false);
			return false;
		}), 0.25f);
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmItemPictureShotsCommand(
	TEXT("Cataclysm.ItemPictureShots"),
	TEXT("DEVELOPMENT ONLY. That many seconds later, put one of every piece that has a picture in the bag, take a picture of the "
		 "inventory and one of the merchant's Sell list, and quit: Cataclysm.ItemPictureShots 8."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			const float Start = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 0.0f;
			if (!World || Start <= 0.0f)
			{
				Ar.Logf(TEXT("Cataclysm.ItemPictureShots takes seconds above nought. Nothing was set."));
				return;
			}
			FTimerHandle Opening;
			World->GetTimerManager().SetTimer(
				Opening, FTimerDelegate::CreateStatic(&CataclysmItemPictureShots::WaitForThem, TWeakObjectPtr<UWorld>(World)), Start, false);
		}));

#endif // !UE_BUILD_SHIPPING
