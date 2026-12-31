// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmForgeLayout.h"
#include "Interface/CataclysmMerchantLayout.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmMerchant.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmEmpireTree.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * "You gain no gold": a character whose `gold_gain` is removed earns nothing, and is still refunded in full. Drawbacks
 * slice 2 (D1-8), 2026-12-18, the coordinating session's rulings: (a) a pile is taken, pays nothing and repays no debt;
 * (b) a sale goes through for nothing, the Sell tab says "0 gold (you gain no gold)", and the piece is bought back for
 * what it paid, 0.
 *
 * THE ROW IS NOT IN THE WORKBOOK YET (ruling c: its asker map and slot family come with the row), so each test puts
 * the stat line the row will give on the player state's ability system by hand: `gold_gain` with one Removed modifier.
 * Every test runs a CONTROL without the line, on a balance of each kind: a Solo Self-Found character's own gold and an
 * account's.
 *
 * THE DAY'S INCOME is checked at `UCataclysmGameInstance::EarnGoldFor`, which the day's hook calls: the hook passes the
 * game instance as its world context, and a game instance a test makes has none (see
 * `Cataclysm.EmpireTreeBailout.TheFeeIsFiftyAHundredOrAHundredAndFiftyThousandAndNoneForThePillar`). That the hook
 * and the other earnings call it is read from the source by `tools/tests/test_gold_gain_reaches_every_earning.py`.
 *
 * `Cataclysm.GoldGain.` IS A NEW GROUP and selects these and nothing else.
 */
namespace CataclysmGoldGainTest
{
	/** A world with a possessed player of one balance kind, a run with no walk under way, and an empty bag. */
	struct FEarnerScene
	{
		UWorld* World = nullptr;
		UCataclysmGameInstance* Instance = nullptr;
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmEmpireRun* Run = nullptr;
		FCataclysmCharacterPartition Partition;

		bool IsUsable() const
		{
			return World && Instance && State && Character && Character->GetInventory() && Run
				&& (Partition.bSoloSelfFound || Instance->AccountFor(Partition) != nullptr);
		}
		UCataclysmInventoryComponent* Bag() const { return Character->GetInventory(); }
		void Destroy() const
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}
	};

	/** The scene, holding `Gold` in the balance of its kind. */
	FEarnerScene MakeScene(bool bSoloSelfFound, int64 Gold)
	{
		FEarnerScene Out;
		Out.Partition.Lethality = ECataclysmLethality::Standard;
		Out.Partition.Population = ECataclysmPopulation::Offline;
		Out.Partition.bSoloSelfFound = bSoloSelfFound;
		Out.World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Out.World)
		{
			return Out;
		}
		Out.Instance = NewObject<UCataclysmGameInstance>();
		Out.World->SetGameInstance(Out.Instance);
		Out.State = Out.World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = Out.World->SpawnActor<APlayerController>();
		Out.Character = Out.World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (Out.State && Controller && Out.Character)
		{
			Controller->SetPlayerState(Out.State);
			Controller->Possess(Out.Character);
			Out.State->SetIdentity(TEXT("Goldless"), Out.Partition);
			Out.State->SetOwnGold(bSoloSelfFound ? Gold : 0);
		}
		Out.Run = NewObject<UCataclysmEmpireRun>(Out.Instance);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Out.Run->Begin(/* InSeed */ 5, ECataclysmSurgeMode::Static, /* LethalityRung */ 0);
		Out.Instance->EmpireRun = Out.Run;
		if (Out.Character && Out.Character->GetInventory())
		{
			Out.Character->GetInventory()->RemoveEverything();
		}
		if (!bSoloSelfFound)
		{
			if (UCataclysmAccountSave* Account = Out.Instance->AccountFor(Out.Partition))
			{
				Account->Gold = Gold;
				Account->GoldOwed = 0;
			}
		}
		return Out;
	}

	/** Puts the line "You gain no gold" gives on the scene's player state: `gold_gain`, one Removed modifier. With
	 *  `Bucket` Increased and `Value` -50, half the gold instead. */
	void Wear(const FEarnerScene& Scene, ECataclysmStatBucket Bucket = ECataclysmStatBucket::Removed,
			  float Value = 0.0f)
	{
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(Scene.State->GetAbilitySystemComponent());
		check(System);
		FCataclysmStatModifier Row;
		Row.Bucket = Bucket;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = Value;
		TMap<FName, FCataclysmStatInputs> Lines;
		Lines.FindOrAdd(FName(ACataclysmPlayerState::GoldGainStat)).Modifiers.Add(Row);
		System->SetStatInputs(MoveTemp(Lines));
	}

	/** The balance the scene's character holds, read where every screen reads it, or -1 for none. */
	int64 Held(const FEarnerScene& Scene)
	{
		int64 Gold = 0;
		return UCataclysmGameInstance::GoldHeldBy(Scene.World, Gold) ? Gold : -1;
	}

	/** A piece worth 500 to sell: one tier 5 affix, +0. */
	FCataclysmItem FiveHundredPiece()
	{
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Gloves_Handwraps"));
		FCataclysmRolledAffix Rolled;
		Rolled.Affix = FName(TEXT("Affix_0"));
		Rolled.Tier = 5;
		Item.Affixes.Add(Rolled);
		return Item;
	}

	const TCHAR* KindName(bool bSoloSelfFound)
	{
		return bSoloSelfFound ? TEXT("Solo Self-Found") : TEXT("account");
	}
}

/**
 * Ruling (a): a pile of 37 is taken off the floor, counts as picked up this walk, and pays nothing, on each balance.
 * A Solo Self-Found character owing 100 still owes 100, since nothing was gained to repay it with. CONTROL: without the
 * line the same pile pays 37 into an account, and into a Solo Self-Found balance owing 100 repays 37 of the debt.
 * Prints "GOLD GAIN PILE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGoldGainPileTest,
	"Cataclysm.GoldGain.APileIsTakenAndPaysNothingAndRepaysNoDebt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGoldGainPileTest::RunTest(const FString&)
{
	using namespace CataclysmGoldGainTest;
	FString Printed;
	for (const bool bSolo : { true, false })
	{
		for (const bool bWorn : { true, false })
		{
			FEarnerScene Scene = MakeScene(bSolo, 1000);
			ON_SCOPE_EXIT { Scene.Destroy(); };
			if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
			{
				return false;
			}
			if (bSolo)
			{
				Scene.State->SetOwnGoldOwed(100, 10);
			}
			if (bWorn)
			{
				Wear(Scene);
			}
			ACataclysmDroppedItem* Pile = UCataclysmDropSpawner::PutOnTheFloor(
				Scene.World, FVector(100.0f, 0.0f, 0.0f), FCataclysmItem(), NAME_None, 0, 37);
			if (!TestNotNull(TEXT("set-up: a pile of 37"), Pile))
			{
				return false;
			}
			const int64 Taken = UCataclysmDropPickup::BankGold(Scene.World, { Pile });
			const int64 After = Held(Scene);
			const int64 Owed = bSolo ? Scene.State->GetOwnGoldOwed() : 0;
			const bool bGone = !IsValid(Pile);
			const int64 Walk = Scene.Instance->GoldPickedUpThisWalk;
			Printed += FString::Printf(TEXT("[%s %s: taken %lld, held %lld, owed %lld, gone %d, walk %lld] "),
									   KindName(bSolo), bWorn ? TEXT("worn") : TEXT("control"), Taken, After, Owed,
									   bGone ? 1 : 0, Walk);

			const FString Kind = FString::Printf(TEXT("%s, %s: "), KindName(bSolo), bWorn ? TEXT("worn") : TEXT("CONTROL"));
			TestTrue(Kind + TEXT("the pile is off the floor"), bGone);
			TestEqual(Kind + TEXT("37 taken"), Taken, static_cast<int64>(37));
			TestEqual(Kind + TEXT("and counted as picked up this walk"), Walk, static_cast<int64>(37));
			if (bWorn)
			{
				TestEqual(Kind + TEXT("**the balance is unchanged**"), After, static_cast<int64>(1000));
				TestEqual(Kind + TEXT("**and the debt too**"), Owed, bSolo ? static_cast<int64>(100) : 0);
			}
			else if (bSolo)
			{
				TestEqual(Kind + TEXT("the 37 repays the debt"), Owed, static_cast<int64>(63));
				TestEqual(Kind + TEXT("so the balance is unchanged"), After, static_cast<int64>(1000));
			}
			else
			{
				TestEqual(Kind + TEXT("the 37 is paid"), After, static_cast<int64>(1037));
			}
		}
	}
	AddInfo(TEXT("GOLD GAIN PILE: ") + Printed);
	return true;
}

/**
 * Ruling (b): a piece worth 500 sells, leaves the bag and goes on the buy back list at the price paid, 0, and buying it
 * back costs 0 and puts it back in the bag; the balance never moves. CONTROL: without the line it sells for 500 and is
 * on the list at 500. Prints "GOLD GAIN SALE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGoldGainSaleTest,
	"Cataclysm.GoldGain.ASaleGoesThroughForNothingAndIsBoughtBackForNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGoldGainSaleTest::RunTest(const FString&)
{
	using namespace CataclysmGoldGainTest;
	FString Printed;
	for (const bool bSolo : { true, false })
	{
		for (const bool bWorn : { true, false })
		{
			FEarnerScene Scene = MakeScene(bSolo, 1000);
			ON_SCOPE_EXIT { Scene.Destroy(); };
			if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
			{
				return false;
			}
			if (bWorn)
			{
				Wear(Scene);
			}
			const int32 Cell = Scene.Bag()->AddItem(FiveHundredPiece());
			int64 Gold = -1;
			FString Message;
			const bool bSold = UCataclysmMerchant::Sell(Scene.World, Cell, Gold, Message);
			const int64 AfterSale = Held(Scene);
			const int32 CarriedAfterSale = Scene.Bag()->NumItems();
			const TArray<FCataclysmMerchantSale>& Sales = Scene.State->GetMerchantBuyBack();
			const int64 Listed = Sales.Num() > 0 ? Sales[0].Price : -1;
			int64 BackGold = -1;
			FString BackMessage;
			const bool bBack = bWorn && UCataclysmMerchant::BuyBack(Scene.World, 0, BackGold, BackMessage);
			const int64 AfterBack = Held(Scene);
			const int32 CarriedAfterBack = Scene.Bag()->NumItems();
			Printed += FString::Printf(TEXT("[%s %s: sold %d for %lld '%s', held %lld, listed %lld; back %d for %lld '%s', "
											"held %lld, carried %d -> %d] "),
									   KindName(bSolo), bWorn ? TEXT("worn") : TEXT("control"), bSold ? 1 : 0, Gold,
									   *Message, AfterSale, Listed, bBack ? 1 : 0, BackGold, *BackMessage, AfterBack,
									   CarriedAfterSale, CarriedAfterBack);

			const FString Kind = FString::Printf(TEXT("%s, %s: "), KindName(bSolo), bWorn ? TEXT("worn") : TEXT("CONTROL"));
			TestTrue(Kind + TEXT("**the sale goes through**"), bSold);
			if (bWorn)
			{
				TestEqual(Kind + TEXT("**for nothing**"), Gold, static_cast<int64>(0));
				TestEqual(Kind + TEXT("the balance is unchanged"), AfterSale, static_cast<int64>(1000));
				TestEqual(Kind + TEXT("**on the buy back list at 0**"), Listed, static_cast<int64>(0));
				TestTrue(Kind + TEXT("**bought back**"), bBack);
				TestEqual(Kind + TEXT("for nothing"), BackGold, static_cast<int64>(0));
				TestEqual(Kind + TEXT("the balance is still unchanged"), AfterBack, static_cast<int64>(1000));
				TestEqual(Kind + TEXT("and the piece is in the bag again"), CarriedAfterBack, CarriedAfterSale + 1);
			}
			else
			{
				TestEqual(Kind + TEXT("for 500"), Gold, static_cast<int64>(500));
				TestEqual(Kind + TEXT("into the balance"), AfterSale, static_cast<int64>(1500));
				TestEqual(Kind + TEXT("on the list at 500"), Listed, static_cast<int64>(500));
			}
		}
	}
	AddInfo(TEXT("GOLD GAIN SALE: ") + Printed);
	return true;
}

/**
 * The day's income and a clear's pay are earnings: 615 through `EarnGoldFor`, which the day's hook calls, settles and
 * pays 0; a clear's pay of 300 + 200 through `ACataclysmDungeonGameMode::PayTheTreesClearGold` pays nothing. CONTROL:
 * without the line, 615 and 500 are paid. Prints "GOLD GAIN INCOME".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGoldGainIncomeTest,
	"Cataclysm.GoldGain.TheDaysIncomeAndAClearsPayPayNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGoldGainIncomeTest::RunTest(const FString&)
{
	using namespace CataclysmGoldGainTest;
	FString Printed;
	for (const bool bSolo : { true, false })
	{
		for (const bool bWorn : { true, false })
		{
			FEarnerScene Scene = MakeScene(bSolo, 1000);
			ON_SCOPE_EXIT { Scene.Destroy(); };
			ACataclysmDungeonGameMode* Mode =
				Scene.World != nullptr ? Scene.World->SpawnActor<ACataclysmDungeonGameMode>() : nullptr;
			if (!TestTrue(TEXT("set-up: the scene and a game mode"), Scene.IsUsable() && Mode != nullptr))
			{
				return false;
			}
			if (bWorn)
			{
				Wear(Scene);
			}
			bool bIntoTheCharacter = false;
			int64 Paid = -1;
			const bool bSettled = UCataclysmGameInstance::EarnGoldFor(Scene.World, 615, bIntoTheCharacter, Paid);
			const int64 AfterIncome = Held(Scene);
			FCataclysmEmpireTreeClearPay Pay;
			Pay.Salvage = 300;
			Pay.Cleanup = 200;
			Mode->PayTheTreesClearGold(Pay);
			const int64 AfterClear = Held(Scene);
			Printed += FString::Printf(TEXT("[%s %s: settled %d, paid %lld, held %lld, after the clear %lld] "),
									   KindName(bSolo), bWorn ? TEXT("worn") : TEXT("control"), bSettled ? 1 : 0, Paid,
									   AfterIncome, AfterClear);

			const FString Kind = FString::Printf(TEXT("%s, %s: "), KindName(bSolo), bWorn ? TEXT("worn") : TEXT("CONTROL"));
			TestTrue(Kind + TEXT("the income is settled"), bSettled);
			TestEqual(Kind + TEXT("**the income pays**"), Paid, bWorn ? static_cast<int64>(0) : 615);
			TestEqual(Kind + TEXT("the balance after it"), AfterIncome, bWorn ? static_cast<int64>(1000) : 1615);
			TestEqual(Kind + TEXT("**the balance after the clear's pay**"), AfterClear,
					  bWorn ? static_cast<int64>(1000) : 2115);
		}
	}
	AddInfo(TEXT("GOLD GAIN INCOME: ") + Printed);
	return true;
}

/**
 * A share between none and all is rounded down: with `gold_gain` 50% increased-less, an earning of 37 pays 18, and
 * one of 1 pays 0 and is still settled. Prints "GOLD GAIN HALF".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGoldGainHalfTest,
	"Cataclysm.GoldGain.AHalfShareIsRoundedDown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGoldGainHalfTest::RunTest(const FString&)
{
	using namespace CataclysmGoldGainTest;
	FEarnerScene Scene = MakeScene(/*bSoloSelfFound*/ true, 1000);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	Wear(Scene, ECataclysmStatBucket::Increased, -50.0f);
	bool bIntoTheCharacter = false;
	int64 PaidOf37 = -1;
	int64 PaidOf1 = -1;
	const bool bSettled37 = UCataclysmGameInstance::EarnGoldFor(Scene.World, 37, bIntoTheCharacter, PaidOf37);
	const bool bSettled1 = UCataclysmGameInstance::EarnGoldFor(Scene.World, 1, bIntoTheCharacter, PaidOf1);
	const int64 After = Held(Scene);
	AddInfo(FString::Printf(TEXT("GOLD GAIN HALF: 37 settled %d paid %lld; 1 settled %d paid %lld; held %lld"),
							bSettled37 ? 1 : 0, PaidOf37, bSettled1 ? 1 : 0, PaidOf1, After));
	TestTrue(TEXT("37 is settled"), bSettled37);
	TestEqual(TEXT("**37 at half pays 18**"), PaidOf37, static_cast<int64>(18));
	TestTrue(TEXT("1 is settled"), bSettled1);
	TestEqual(TEXT("**1 at half pays 0**"), PaidOf1, static_cast<int64>(0));
	TestEqual(TEXT("the balance gained 18"), After, static_cast<int64>(1018));
	return true;
}

/**
 * A refund gives back gold already paid and is never reduced: `AddGoldFor`, the door the merchant's undo, the forge's,
 * a city upgrade's and a bribe's refunds go through, pays 250 in full with the line worn, on each balance. Prints
 * "GOLD GAIN REFUND".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGoldGainRefundTest,
	"Cataclysm.GoldGain.ARefundIsPaidInFull",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGoldGainRefundTest::RunTest(const FString&)
{
	using namespace CataclysmGoldGainTest;
	FString Printed;
	for (const bool bSolo : { true, false })
	{
		FEarnerScene Scene = MakeScene(bSolo, 1000);
		ON_SCOPE_EXIT { Scene.Destroy(); };
		if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
		{
			return false;
		}
		Wear(Scene);
		bool bIntoTheCharacter = false;
		const bool bPaid = UCataclysmGameInstance::AddGoldFor(Scene.World, 250, bIntoTheCharacter);
		const int64 After = Held(Scene);
		Printed += FString::Printf(TEXT("[%s: paid %d, held %lld] "), KindName(bSolo), bPaid ? 1 : 0, After);
		const FString Kind = FString::Printf(TEXT("%s: "), KindName(bSolo));
		TestTrue(Kind + TEXT("the refund is paid"), bPaid);
		TestEqual(Kind + TEXT("**in full**"), After, static_cast<int64>(1250));
	}
	AddInfo(TEXT("GOLD GAIN REFUND: ") + Printed);
	return true;
}

/**
 * Ruling (b)'s words: with the line worn the Sell tab's price, its column's last line and its button say "0 gold (you
 * gain no gold)", and `UCataclysmMerchant::SalePayOf` is 0. CONTROL: without it the price and the button read
 * "500 gold", there is no extra line, and `SalePayOf` is 500. Prints "GOLD GAIN WORDS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGoldGainWordsTest,
	"Cataclysm.GoldGain.TheSellTabSaysYouGainNoGold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGoldGainWordsTest::RunTest(const FString&)
{
	using namespace CataclysmGoldGainTest;
	using FLayout = UCataclysmMerchantLayout;
	FEarnerScene Scene = MakeScene(/*bSoloSelfFound*/ true, 1000);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	const FCataclysmItem Piece = FiveHundredPiece();
	const int64 ControlPay = UCataclysmMerchant::SalePayOf(Scene.World, Piece);
	const FString ControlPrice = FLayout::SellEntryFor(Piece, 0, ControlPay).Price;
	const FString ControlButton = FLayout::ConfirmText(ECataclysmMerchantTab::Sell, ControlPay);
	const TArray<FCataclysmCraftLine> ControlLines = FLayout::SellLinesFor(Piece, ControlPay);
	Wear(Scene);
	const int64 Pay = UCataclysmMerchant::SalePayOf(Scene.World, Piece);
	const FString Price = FLayout::SellEntryFor(Piece, 0, Pay).Price;
	const FString Button = FLayout::ConfirmText(ECataclysmMerchantTab::Sell, Pay);
	const TArray<FCataclysmCraftLine> Lines = FLayout::SellLinesFor(Piece, Pay);
	const FString Last = Lines.Num() > 0 ? Lines.Last().Left + TEXT(" | ") + Lines.Last().Right : FString();
	AddInfo(FString::Printf(TEXT("GOLD GAIN WORDS: control %lld '%s' '%s' %d lines; worn %lld '%s' '%s' %d lines, the "
								 "last '%s'"),
							ControlPay, *ControlPrice, *ControlButton, ControlLines.Num(), Pay, *Price, *Button,
							Lines.Num(), *Last));

	TestEqual(TEXT("CONTROL: the sale pays 500"), ControlPay, static_cast<int64>(500));
	TestEqual(TEXT("CONTROL: priced 500 gold"), ControlPrice, FString(TEXT("500 gold")));
	TestEqual(TEXT("CONTROL: the button"), ControlButton, FString(TEXT("Shift + click: Sell for 500 gold")));
	TestEqual(TEXT("**worn: the sale pays 0**"), Pay, static_cast<int64>(0));
	TestEqual(TEXT("**the price says so**"), Price, FString(TEXT("0 gold (you gain no gold)")));
	TestEqual(TEXT("**the button says so**"), Button, FString(TEXT("Shift + click: Sell for 0 gold (you gain no gold)")));
	TestEqual(TEXT("**one line more than the control's**"), Lines.Num(), ControlLines.Num() + 1);
	TestEqual(TEXT("**and it says what the sale pays**"), Last, FString(TEXT("The sale pays | 0 gold (you gain no gold)")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
