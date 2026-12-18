// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Cataclysm.h"
// Real-time steps, which run while a full screen pauses the game.
#include "Containers/Ticker.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmMerchantLayout.h"
#include "Interface/CataclysmMerchantWidget.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmMerchant.h"
#include "Misc/OutputDevice.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "TimerManager.h"
#include "UnrealClient.h"

/**
 * `Cataclysm.MerchantShots <seconds>`: DEVELOPMENT ONLY, never in a shipped build. Crafting slice 5: so the merchant's
 * three tabs can be photographed at 1920 by 1080 and compared with the approved mocks, as `Cataclysm.ForgeShots` does
 * for the forge. That many seconds after the command, it puts three pieces in the player's bag -- a helm, the mocks'
 * ring and boots -- and the mocks' 48,250 gold, writes three sales into the buy back list (`RememberSale`, so a walk
 * under way cannot refuse them), and opens the merchant's screen. Then, two seconds apart, it shows Sell with the ring
 * chosen, Buy with a two-handed weapon chosen where the stock has one, and Buy back with the newest sale chosen,
 * capturing each a second after it is shown. Each capture writes a "MERCHANT SHOT n" line saying the tab, the pieces
 * listed, the piece chosen, the confirm's words and the preview's rows. THE STEPS RUN ON THE REAL-TIME TICKER, for the
 * reason `Cataclysm.ForgeShots` records: a full screen pauses the game and a world timer does not run while it is
 * paused. It has no automated test: it is a camera, and its captures are its check. A NAMED NAMESPACE: unity build.
 */
namespace CataclysmMerchantShots
{
	void Show(TWeakObjectPtr<UWorld> WeakWorld, int32 TabIndex);
	void Capture(TWeakObjectPtr<UWorld> WeakWorld, int32 Number);

	UCataclysmMerchantWidget* ScreenIn(UWorld* World)
	{
		ACataclysmPlayerController* Controller =
			World ? Cast<ACataclysmPlayerController>(World->GetFirstPlayerController()) : nullptr;
		return Controller ? Controller->GetMerchantScreen() : nullptr;
	}

	FCataclysmItem PieceOf(const TCHAR* Base, int32 GearLevel, TArray<TPair<const TCHAR*, int32>> Affixes)
	{
		FCataclysmItem Item;
		Item.Base = FName(Base);
		Item.GearLevel = GearLevel;
		for (const TPair<const TCHAR*, int32>& Each : Affixes)
		{
			FCataclysmRolledAffix Affix;
			Affix.Affix = FName(Each.Key);
			Affix.Tier = Each.Value;
			Affix.Roll = 0.5f;
			Item.Affixes.Add(Affix);
		}
		return Item;
	}

	/** The mocks' ring: three affixes at tiers 2, 3 and 2 and one enchantment, +0, which sells for 1,200 gold. */
	FCataclysmItem Ring()
	{
		FCataclysmItem Item = PieceOf(TEXT("Ring_Band"), 0,
									  {{TEXT("Stat_Flat_maximum_health"), 2}, {TEXT("Resistance_Single_resistance"), 3},
									   {TEXT("Stat_Increased_attack_speed"), 2}});
		FCataclysmRolledEnchantment Enchantment;
		Enchantment.Positive = FName(TEXT("Positive_You_have_10_maximum_resists"));
		Item.Enchantments.Add(Enchantment);
		Item.EnchantmentCount = 1;
		return Item;
	}

	void Open(TWeakObjectPtr<UWorld> WeakWorld)
	{
		UWorld* World = WeakWorld.Get();
		ACataclysmPlayerController* Controller =
			World ? Cast<ACataclysmPlayerController>(World->GetFirstPlayerController()) : nullptr;
		ACataclysmPlayerCharacter* Character = Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
		UCataclysmInventoryComponent* Bag = Character ? Character->GetInventory() : nullptr;
		ACataclysmPlayerState* State = Character ? Character->GetPlayerState<ACataclysmPlayerState>() : nullptr;
		if (!Bag || !State)
		{
			UE_LOG(LogCataclysm, Log, TEXT("MERCHANT SHOTS: no player character with a bag and a state, so nothing was opened"));
			return;
		}
		const FCataclysmItem Helm = PieceOf(TEXT("Head_Helm"), 0, {{TEXT("Stat_Flat_armor"), 2}});
		const FCataclysmItem Boots = PieceOf(TEXT("Boots_Treads"), 0, {{TEXT("Stat_Flat_evasion"), 1}});
		Bag->AddItem(Helm);
		Bag->AddItem(Ring());
		Bag->AddItem(Boots);
		bool bIntoTheCharacter = false;
		UCataclysmGameInstance::AddGoldFor(World, 48250, bIntoTheCharacter);
		// THREE SALES, the ring the newest, so Buy back reads "3 OF 12" with the ring first.
		UCataclysmMerchant::RememberSale(*State, Boots, UCataclysmMerchant::SellValueOf(Boots));
		UCataclysmMerchant::RememberSale(*State, Helm, UCataclysmMerchant::SellValueOf(Helm));
		UCataclysmMerchant::RememberSale(*State, Ring(), UCataclysmMerchant::SellValueOf(Ring()));
		UE_LOG(LogCataclysm, Log, TEXT("MERCHANT SHOTS: refusal now '%s'"),
			   *UCataclysmMerchant::RefusalNow(World));

		if (ScreenIn(World) == nullptr || !ScreenIn(World)->IsInViewport())
		{
			Controller->ToggleMerchant();
		}
		if (!ScreenIn(World))
		{
			UE_LOG(LogCataclysm, Log, TEXT("MERCHANT SHOTS: the merchant's screen did not open"));
			return;
		}
		const int32 Count = UCataclysmMerchantLayout::Tabs().Num();
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FTSTicker::GetCoreTicker().AddTicker(
				FTickerDelegate::CreateLambda([WeakWorld, Index](float)
				{
					Show(WeakWorld, Index);
					return false;
				}),
				1.0f + 2.0f * Index);
			FTSTicker::GetCoreTicker().AddTicker(
				FTickerDelegate::CreateLambda([WeakWorld, Index](float)
				{
					Capture(WeakWorld, Index + 1);
					return false;
				}),
				2.0f + 2.0f * Index);
		}
	}

	void Show(TWeakObjectPtr<UWorld> WeakWorld, int32 TabIndex)
	{
		UCataclysmMerchantWidget* Screen = ScreenIn(WeakWorld.Get());
		const TArray<ECataclysmMerchantTab> Tabs = UCataclysmMerchantLayout::Tabs();
		if (!Screen || !Tabs.IsValidIndex(TabIndex))
		{
			return;
		}
		const ECataclysmMerchantTab Tab = Tabs[TabIndex];
		Screen->Press(TEXT("Tab:") + UCataclysmMerchantLayout::TabName(Tab).Replace(TEXT(" "), TEXT("")));
		int32 Choose = 0;
		const TArray<FCataclysmForgeEntry>& Entries = Screen->Entries();
		for (int32 Index = 0; Index < Entries.Num(); ++Index)
		{
			// THE RING ON SELL, AS THE MOCK CHOOSES IT; A TWO-HANDED WEAPON ON BUY WHERE THE STOCK HAS ONE.
			const bool bWanted = Tab == ECataclysmMerchantTab::Sell ? Entries[Index].Where.StartsWith(TEXT("Ring"))
				: Tab == ECataclysmMerchantTab::Buy					 ? Entries[Index].Where.StartsWith(TEXT("Two-handed"))
																	 : false;
			if (bWanted)
			{
				Choose = Index;
				break;
			}
		}
		Screen->Press(FString::Printf(TEXT("Piece:%d"), Choose));
	}

	void Capture(TWeakObjectPtr<UWorld> WeakWorld, int32 Number)
	{
		UCataclysmMerchantWidget* Screen = ScreenIn(WeakWorld.Get());
		if (!Screen)
		{
			return;
		}
		FScreenshotRequest::RequestScreenshot(/*bInShowUI=*/true);
		UE_LOG(LogCataclysm, Log,
			   TEXT("MERCHANT SHOT %d: tab %s, heading '%s', %d pieces, chosen %d; confirm '%s'; %d preview rows; "
					"message '%s'"),
			   Number, *UCataclysmMerchantLayout::TabName(Screen->Tab()), *Screen->ListHeadingText(),
			   Screen->Entries().Num(), Screen->ChosenIndex(), *Screen->ConfirmText(), Screen->Preview().Num(),
			   *Screen->MessageText());
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmMerchantShotsCommand(
	TEXT("Cataclysm.MerchantShots"),
	TEXT("DEVELOPMENT ONLY. That many seconds later, put three pieces in the bag and three sales in buy back, open the "
		 "merchant's screen, then show and capture each of its tabs two seconds apart: Cataclysm.MerchantShots 8. Each "
		 "capture logs a MERCHANT SHOT line."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			const float Start = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 0.0f;
			if (!World || Start <= 0.0f)
			{
				Ar.Logf(TEXT("Cataclysm.MerchantShots takes seconds above nought. Nothing was set."));
				return;
			}
			const TWeakObjectPtr<UWorld> WeakWorld(World);
			FTimerHandle Opening;
			World->GetTimerManager().SetTimer(
				Opening, FTimerDelegate::CreateStatic(&CataclysmMerchantShots::Open, WeakWorld), Start, false);
			Ar.Logf(TEXT("Merchant shots: the screen opens at %.1f s; %d capture(s) follow it in real seconds."), Start,
					UCataclysmMerchantLayout::Tabs().Num());
		}));

#endif // !UE_BUILD_SHIPPING
