// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmPlayerCharacter.h"
#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmForgeLayout.h"
#include "Interface/CataclysmForgeWidget.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmGems.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmForgeCraft.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSavePartition.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmTestRun.h"

/**
 * DISMANTLING BY RARITY (2026-12-18): on the Dismantle tab, under the carried pieces, an "All rarities" box and one box
 * per rarity, none ticked when the game starts and kept on the game instance until it closes; and a button,
 * "Dismantle checked rarities (N)", that dismantles every carried piece of the rarities ticked that the single dismantle
 * takes. Its first press destroys nothing and fills the foot with what will go, what it gives and what it teaches; the
 * confirm, "Dismantle N pieces", does it, by the single dismantle, one piece at a time in bag order. Any box changed,
 * Cancel, a tab or a piece chosen clears the press waiting. Screens are made with `NewObject`, so these read what the
 * screen computes, not its bound widgets; a box's change goes through the handler the boxes call.
 */
namespace CataclysmDismantleByRarityTest
{
	const TCHAR* const AffixRows[] = {TEXT("Stat_Flat_armor"), TEXT("Stat_Flat_maximum_health"), TEXT("Stat_Flat_block_chance"),
									  TEXT("Stat_Increased_maximum_health")};

	struct FByRarityScene
	{
		UWorld* World = nullptr;
		UCataclysmGameInstance* Instance = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		ACataclysmPlayerState* State = nullptr;
		UCataclysmEmpireRun* Run = nullptr;

		bool IsUsable() const
		{
			return World && Instance && Character && State && Character->GetInventory() && Character->GetEquipment()
				&& Run && Run->Clock;
		}
		UCataclysmInventoryComponent* Bag() const { return Character->GetInventory(); }
	};

	/**
	 * A helm with `Affixes` affixes, `Stat_Flat_armor` at tier 2 first, then the others in `AffixRows`' order, and
	 * `Enchantments` pairs of increased health with no armor: Everyday to Masterful by its affixes, Legendary with one
	 * pair. Raised to +2 from +0, so it refunds two stones.
	 */
	FCataclysmItem ByRarityHelm(int32 Affixes, int32 Enchantments = 0)
	{
		FCataclysmItem Out;
		Out.Base = FName(TEXT("Head_Helm"));
		Out.GearLevel = 2;
		Out.GearLevelAtDrop = 0;
		Out.TierAtDrop = 1;
		for (int32 Index = 0; Index < Affixes && Index < static_cast<int32>(UE_ARRAY_COUNT(AffixRows)); ++Index)
		{
			FCataclysmRolledAffix& Rolled = Out.Affixes.AddDefaulted_GetRef();
			Rolled.Affix = FName(AffixRows[Index]);
			Rolled.Tier = 2;
			Rolled.Roll = 0.5f;
		}
		for (int32 Index = 0; Index < Enchantments; ++Index)
		{
			FCataclysmRolledEnchantment Pair;
			Pair.Positive = FName(TEXT("Positive_Gain_10_30_increased_health"));
			Pair.Negative = FName(TEXT("Negative_You_have_no_armor"));
			Out.Enchantments.Add(Pair);
		}
		Out.EnchantmentCount = Enchantments;
		return Out;
	}

	FCataclysmItem ByRarityLegendary() { return ByRarityHelm(4, 1); }
	FCataclysmItem ByRarityMasterful() { return ByRarityHelm(4); }
	FCataclysmItem ByRaritySuperb() { return ByRarityHelm(3); }
	FCataclysmItem ByRarityQuality() { return ByRarityHelm(2); }

	bool ByRarityTables(FAutomationTestBase& Test)
	{
		return Test.TestTrue(TEXT("set-up: the generated base, affix, gear rarity, material tier, crafting material, gem and "
								  "enchantment tables"),
							 UCataclysmItemModifiers::LoadBaseTable() && UCataclysmDropRoll::LoadAffixTable()
								 && UCataclysmDropRoll::LoadGearRarityTable() && UCataclysmDropRoll::LoadMaterialTierTable()
								 && UCataclysmDropRoll::LoadCraftingMaterialTable() && UCataclysmGems::LoadGeneratedTable()
								 && UCataclysmDropRoll::LoadPositiveEnchantmentTable());
	}

	/** A world with this project's game instance, a possessed solo self-found player, a run, and an empty bag. */
	FByRarityScene MakeByRarityScene()
	{
		FByRarityScene Out;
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
			FCataclysmCharacterPartition Partition;
			Partition.Lethality = ECataclysmLethality::Standard;
			Partition.Population = ECataclysmPopulation::Offline;
			// SOLO SELF-FOUND, so what a dismantle teaches is the character's own and no account record is written.
			Partition.bSoloSelfFound = true;
			Out.State->SetIdentity(TEXT("ByRarity"), Partition);
			Out.State->SetOwnGold(1000000);
		}
		Out.Run = NewObject<UCataclysmEmpireRun>(Out.Instance);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten; // Issue #2928: the Cataclysms this run faces are named.
		Out.Run->Begin(/* InSeed */ 1219, ECataclysmSurgeMode::Static, /* LethalityRung */ 0);
		Out.Instance->EmpireRun = Out.Run;
		if (Out.Character && Out.Character->GetInventory() && Out.Character->GetEquipment())
		{
			Out.Character->GetInventory()->RemoveEverything();
			Out.Character->GetEquipment()->RestoreWornGear({});
		}
		return Out;
	}

	/** The screen, on the Dismantle tab. */
	UCataclysmForgeWidget* MakeByRarityScreen(const FByRarityScene& Scene)
	{
		UCataclysmForgeWidget* Screen = NewObject<UCataclysmForgeWidget>();
		if (Screen)
		{
			Screen->SetWorldContextForTests(Scene.World);
			Screen->RefreshDisplay();
			Screen->SelectTabForTests(ECataclysmCraftTab::Dismantle);
		}
		return Screen;
	}

	/** The box for `Rarity`, as the handler numbers them: "All rarities" is 0. */
	int32 BoxOf(ECataclysmRarity Rarity) { return 1 + static_cast<int32>(Rarity); }

	/** How many pieces the bag carries. */
	int32 CarriedCount(const UCataclysmInventoryComponent& Bag)
	{
		int32 Count = 0;
		for (int32 Cell = 0; Cell < Bag.GetSlots().Num(); ++Cell)
		{
			Count += Bag.ItemAt(Cell) != nullptr ? 1 : 0;
		}
		return Count;
	}

	/** The scene's world destroyed when a test ends; a scene that could not be built fails the set-up. */
	bool ByRaritySceneIsUsable(FAutomationTestBase& Test, const FByRarityScene& Scene)
	{
		if (Test.TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
		{
			return true;
		}
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
}

// --------------------------------------------------------------------------------------------------------------------
// R1. The first press destroys nothing, and the foot names each ticked rarity's pieces and the total.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDismantleByRarityFirstPressTest,
	"Cataclysm.DismantleByRarity.TheFirstPressDestroysNothingAndNamesEachTickedRaritysCount",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two Legendary, three Masterful and one Superb helm, and one Quality helm, with Legendary, Masterful and Superb ticked:
 * the button reads "(6)"; its first press leaves all seven pieces in the bag, waits on the confirm, which reads
 * "Dismantle 6 pieces", and the foot's first line reads "2 Legendary, 3 Masterful, 1 Superb; 6 pieces in all". The
 * confirm then takes the six and leaves the Quality helm, and says "Dismantled 6 pieces.". Prints "FIRST PRESS".
 */
bool FCataclysmDismantleByRarityFirstPressTest::RunTest(const FString&)
{
	using namespace CataclysmDismantleByRarityTest;
	if (!ByRarityTables(*this))
	{
		return false;
	}
	FByRarityScene Scene = MakeByRarityScene();
	if (!ByRaritySceneIsUsable(*this, Scene))
	{
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	Scene.Bag()->AddItem(ByRarityLegendary());
	Scene.Bag()->AddItem(ByRarityMasterful());
	Scene.Bag()->AddItem(ByRaritySuperb());
	Scene.Bag()->AddItem(ByRarityMasterful());
	Scene.Bag()->AddItem(ByRarityQuality());
	Scene.Bag()->AddItem(ByRarityLegendary());
	Scene.Bag()->AddItem(ByRarityMasterful());
	UCataclysmForgeWidget* Screen = MakeByRarityScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->ChangeRarityBoxForTests(BoxOf(ECataclysmRarity::Legendary), true);
	Screen->ChangeRarityBoxForTests(BoxOf(ECataclysmRarity::Masterful), true);
	Screen->ChangeRarityBoxForTests(BoxOf(ECataclysmRarity::Superb), true);
	TestEqual(TEXT("the button counts the six"), Screen->DismantleCheckedText(), FString(TEXT("Dismantle checked rarities (6)")));
	TestTrue(TEXT("and can be pressed"), Screen->DismantleCheckedRefusalText().IsEmpty());

	Screen->ClickDismantleCheckedForTests();
	const TArray<FCataclysmForgePreviewRow> Preview = Screen->Preview();
	AddInfo(FString::Printf(TEXT("FIRST PRESS: confirm '%s'; %s"), *Screen->ConfirmText(),
							*FString::JoinBy(Preview, TEXT(" | "), [](const FCataclysmForgePreviewRow& Row)
											 { return Row.Key + TEXT(": ") + Row.Value; })));
	TestEqual(TEXT("**the first press destroys nothing**"), CarriedCount(*Scene.Bag()), 7);
	TestTrue(TEXT("it waits on the confirm"), Screen->IsConfirmWaiting());
	TestEqual(TEXT("which names how many pieces go"), Screen->ConfirmText(), FString(TEXT("Dismantle 6 pieces")));
	TestEqual(TEXT("the foot has three lines"), Preview.Num(), 3);
	if (Preview.Num() == 3)
	{
		TestEqual(TEXT("each ticked rarity by name with its count, and the total"), Preview[0].Value,
				  FString(TEXT("2 Legendary, 3 Masterful, 1 Superb; 6 pieces in all")));
		TestTrue(TEXT("then what they give"), Preview[1].Value.StartsWith(TEXT("0 gems returned, 12 stones refunded, about ")));
		TestTrue(TEXT("then what they teach"), Preview[2].Value.StartsWith(TEXT("raises ")));
	}

	Screen->ConfirmForTests();
	TestEqual(TEXT("the confirm takes the six"), CarriedCount(*Scene.Bag()), 1);
	TestTrue(TEXT("and says so"), Screen->MessageText().StartsWith(TEXT("Dismantled 6 pieces. They gave ")));
	TestFalse(TEXT("nothing waits after it"), Screen->IsConfirmWaiting());
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// R2. Only the ticked rarities' pieces go.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDismantleByRarityOnlyTickedTest,
	"Cataclysm.DismantleByRarity.OnlyTheTickedRaritiesPiecesGo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * One helm of each of Quality, Superb, Masterful and Legendary, with Masterful alone ticked: the button reads "(1)", the
 * first press waits, and the confirm empties the Masterful helm's cell and no other. Prints "ONLY TICKED".
 */
bool FCataclysmDismantleByRarityOnlyTickedTest::RunTest(const FString&)
{
	using namespace CataclysmDismantleByRarityTest;
	if (!ByRarityTables(*this))
	{
		return false;
	}
	FByRarityScene Scene = MakeByRarityScene();
	if (!ByRaritySceneIsUsable(*this, Scene))
	{
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const int32 QualityCell = Scene.Bag()->AddItem(ByRarityQuality());
	const int32 SuperbCell = Scene.Bag()->AddItem(ByRaritySuperb());
	const int32 MasterfulCell = Scene.Bag()->AddItem(ByRarityMasterful());
	const int32 LegendaryCell = Scene.Bag()->AddItem(ByRarityLegendary());
	UCataclysmForgeWidget* Screen = MakeByRarityScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->ChangeRarityBoxForTests(BoxOf(ECataclysmRarity::Masterful), true);
	TestEqual(TEXT("the button counts the Masterful helm alone"), Screen->DismantleCheckedText(),
			  FString(TEXT("Dismantle checked rarities (1)")));
	Screen->ClickDismantleCheckedForTests();
	TestTrue(TEXT("the first press waits on the confirm"), Screen->IsConfirmWaiting());
	TestEqual(TEXT("and has taken nothing"), CarriedCount(*Scene.Bag()), 4);
	Screen->ConfirmForTests();
	AddInfo(FString::Printf(TEXT("ONLY TICKED: %s"), *Screen->MessageText()));
	TestNull(TEXT("**the Masterful helm is gone**"), Scene.Bag()->ItemAt(MasterfulCell));
	TestNotNull(TEXT("**the Quality helm stays**"), Scene.Bag()->ItemAt(QualityCell));
	TestNotNull(TEXT("**the Superb helm stays**"), Scene.Bag()->ItemAt(SuperbCell));
	TestNotNull(TEXT("**the Legendary helm stays**"), Scene.Bag()->ItemAt(LegendaryCell));
	TestTrue(TEXT("and the message says one went"), Screen->MessageText().StartsWith(TEXT("Dismantled 1 piece.")));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// R3. A worn piece and the weapon made at creation stay.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDismantleByRarityKeepsTest,
	"Cataclysm.DismantleByRarity.WornPiecesAndTheCreationWeaponStay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Legendary helm worn, a carried weapon made at creation and a carried Legendary helm, with every rarity ticked: the
 * button counts the carried helm alone, and the confirm takes it and leaves the worn helm on and the creation weapon in
 * its cell. Prints "KEEPS".
 */
bool FCataclysmDismantleByRarityKeepsTest::RunTest(const FString&)
{
	using namespace CataclysmDismantleByRarityTest;
	if (!ByRarityTables(*this))
	{
		return false;
	}
	FByRarityScene Scene = MakeByRarityScene();
	if (!ByRaritySceneIsUsable(*this, Scene))
	{
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	Scene.Character->GetEquipment()->RestoreWornGear(
		{TPair<ECataclysmGearSlot, FCataclysmItem>(ECataclysmGearSlot::Head, ByRarityLegendary())});
	FCataclysmItem Creation = ByRarityHelm(1);
	Creation.Base = FName(TEXT("Weapon_Sword"));
	Creation.bMadeAtCreation = true;
	const int32 CreationCell = Scene.Bag()->AddItem(Creation);
	const int32 HelmCell = Scene.Bag()->AddItem(ByRarityLegendary());
	if (!TestNotNull(TEXT("set-up: the helm is worn"), Scene.Character->GetEquipment()->EquippedAt(ECataclysmGearSlot::Head)))
	{
		return false;
	}
	UCataclysmForgeWidget* Screen = MakeByRarityScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->ChangeRarityBoxForTests(0, true);
	TestEqual(TEXT("**the button counts the carried helm alone**"), Screen->DismantleCheckedText(),
			  FString(TEXT("Dismantle checked rarities (1)")));
	Screen->ClickDismantleCheckedForTests();
	Screen->ConfirmForTests();
	AddInfo(FString::Printf(TEXT("KEEPS: %s"), *Screen->MessageText()));
	TestNull(TEXT("the carried helm is gone"), Scene.Bag()->ItemAt(HelmCell));
	TestNotNull(TEXT("**the worn helm is still worn**"), Scene.Character->GetEquipment()->EquippedAt(ECataclysmGearSlot::Head));
	TestNotNull(TEXT("**the weapon made at creation is still carried**"), Scene.Bag()->ItemAt(CreationCell));
	TestTrue(TEXT("and nothing stopped"), Screen->MessageText().StartsWith(TEXT("Dismantled 1 piece.")));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// R4. The boxes' rule: "All rarities" both ways, the last box, and none ticked when the game starts.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDismantleByRarityBoxRuleTest,
	"Cataclysm.DismantleByRarity.AllRaritiesTicksEveryBoxAndShowsTickedExactlyWhenEveryRarityIs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * From plain sets: "All rarities" shows ticked for every rarity and for no fewer. On a screen: nothing is ticked at the
 * start; ticking "All rarities" ticks every rarity; unticking one clears "All rarities" and leaves the others; ticking it
 * again ticks "All rarities"; unticking "All rarities" unticks every rarity; ticking each rarity in turn ticks "All
 * rarities" with the last and not before; and a second screen on the same game finds the boxes as they were left.
 * Prints "BOXES".
 */
bool FCataclysmDismantleByRarityBoxRuleTest::RunTest(const FString&)
{
	using namespace CataclysmDismantleByRarityTest;
	const uint8 All = UCataclysmForgeLayout::AllRaritiesTicked();
	TestTrue(TEXT("every rarity ticked shows All rarities"), UCataclysmForgeLayout::AreAllRaritiesTickedIn(All));
	TestFalse(TEXT("one fewer does not"), UCataclysmForgeLayout::AreAllRaritiesTickedIn(
											  UCataclysmForgeLayout::WithRarityTicked(All, ECataclysmRarity::Cataclysmic, false)));
	TestFalse(TEXT("none does not"), UCataclysmForgeLayout::AreAllRaritiesTickedIn(0));
	TestEqual(TEXT("All rarities ticked is every rarity"), static_cast<int32>(UCataclysmForgeLayout::WithAllRaritiesTicked(true)),
			  static_cast<int32>(All));
	TestEqual(TEXT("and unticked is none"), static_cast<int32>(UCataclysmForgeLayout::WithAllRaritiesTicked(false)), 0);

	FByRarityScene Scene = MakeByRarityScene();
	if (!ByRaritySceneIsUsable(*this, Scene))
	{
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	UCataclysmForgeWidget* Screen = MakeByRarityScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	TestEqual(TEXT("**nothing is ticked when the game starts**"), static_cast<int32>(Screen->TickedRarities()), 0);

	Screen->ChangeRarityBoxForTests(0, true);
	TestEqual(TEXT("**All rarities ticks every rarity**"), static_cast<int32>(Screen->TickedRarities()),
			  static_cast<int32>(All));
	Screen->ChangeRarityBoxForTests(BoxOf(ECataclysmRarity::Superb), false);
	TestFalse(TEXT("**unticking one clears All rarities**"),
			  UCataclysmForgeLayout::AreAllRaritiesTickedIn(Screen->TickedRarities()));
	TestFalse(TEXT("and unticks it"), UCataclysmForgeLayout::IsRarityTickedIn(Screen->TickedRarities(), ECataclysmRarity::Superb));
	TestTrue(TEXT("and leaves the others"),
			 UCataclysmForgeLayout::IsRarityTickedIn(Screen->TickedRarities(), ECataclysmRarity::Masterful));
	Screen->ChangeRarityBoxForTests(BoxOf(ECataclysmRarity::Superb), true);
	TestTrue(TEXT("**ticking it again ticks All rarities**"),
			 UCataclysmForgeLayout::AreAllRaritiesTickedIn(Screen->TickedRarities()));
	Screen->ChangeRarityBoxForTests(0, false);
	TestEqual(TEXT("**unticking All rarities unticks every rarity**"), static_cast<int32>(Screen->TickedRarities()), 0);

	FString Steps;
	for (int32 Index = 0; Index < FCataclysmForgeDismantleBatch::Rarities; ++Index)
	{
		Screen->ChangeRarityBoxForTests(BoxOf(static_cast<ECataclysmRarity>(Index)), true);
		const bool bAll = UCataclysmForgeLayout::AreAllRaritiesTickedIn(Screen->TickedRarities());
		Steps += bAll ? TEXT("A") : TEXT("-");
		TestTrue(FString::Printf(TEXT("after ticking rarity %d of %d, All rarities shows ticked only at the last"), Index + 1,
								 FCataclysmForgeDismantleBatch::Rarities),
				 bAll == (Index == FCataclysmForgeDismantleBatch::Rarities - 1));
	}
	AddInfo(FString::Printf(TEXT("BOXES: ticking each in turn, All rarities: %s"), *Steps));

	UCataclysmForgeWidget* Again = MakeByRarityScreen(Scene);
	if (TestNotNull(TEXT("set-up: a second screen"), Again))
	{
		TestEqual(TEXT("**the game instance keeps the boxes for the next opening**"), static_cast<int32>(Again->TickedRarities()),
				  static_cast<int32>(All));
	}
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// R5. Nothing ticked: N is 0 and the button is refused with a reason; a ticked rarity with no piece, the same.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDismantleByRarityNothingTickedTest,
	"Cataclysm.DismantleByRarity.WithNothingTickedTheButtonCountsNoneAndSaysWhy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two Masterful helms carried. With nothing ticked: "(0)", a reason, and a press that destroys nothing, waits on
 * nothing and says the reason. With Cataclysmic alone ticked: "(0)" and the other reason. Prints "NOTHING TICKED".
 */
bool FCataclysmDismantleByRarityNothingTickedTest::RunTest(const FString&)
{
	using namespace CataclysmDismantleByRarityTest;
	if (!ByRarityTables(*this))
	{
		return false;
	}
	FByRarityScene Scene = MakeByRarityScene();
	if (!ByRaritySceneIsUsable(*this, Scene))
	{
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	Scene.Bag()->AddItem(ByRarityMasterful());
	Scene.Bag()->AddItem(ByRarityMasterful());
	UCataclysmForgeWidget* Screen = MakeByRarityScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	const FString NoneTicked = Screen->DismantleCheckedRefusalText();
	TestEqual(TEXT("**nothing ticked counts none**"), Screen->DismantleCheckedText(),
			  FString(TEXT("Dismantle checked rarities (0)")));
	TestEqual(TEXT("**and the button is greyed with its reason**"), NoneTicked,
			  FString(TEXT("Tick a rarity to dismantle every carried piece of it.")));
	Screen->ClickDismantleCheckedForTests();
	TestFalse(TEXT("a press waits on nothing"), Screen->IsConfirmWaiting());
	TestEqual(TEXT("destroys nothing"), CarriedCount(*Scene.Bag()), 2);
	TestEqual(TEXT("and says why"), Screen->MessageText(), NoneTicked);

	Screen->ChangeRarityBoxForTests(BoxOf(ECataclysmRarity::Cataclysmic), true);
	AddInfo(FString::Printf(TEXT("NOTHING TICKED: '%s'; Cataclysmic alone: '%s', '%s'"), *NoneTicked,
							*Screen->DismantleCheckedText(), *Screen->DismantleCheckedRefusalText()));
	TestEqual(TEXT("**a ticked rarity with no piece counts none**"), Screen->DismantleCheckedText(),
			  FString(TEXT("Dismantle checked rarities (0)")));
	TestEqual(TEXT("and says so"), Screen->DismantleCheckedRefusalText(),
			  FString(TEXT("No carried piece of a ticked rarity can be dismantled.")));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// R6. A box changed, Cancel, a tab and a piece chosen each clear the press waiting.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDismantleByRarityClearsTest,
	"Cataclysm.DismantleByRarity.ABoxChangedCancelATabOrAPieceClearsTheConfirm",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two Masterful helms and a Superb one, Masterful ticked. After each first press, the press waits; then a box changed,
 * Cancel, the Forge tab, and a piece chosen each leave nothing waiting and the confirm's words no longer the batch's;
 * and nothing was dismantled at any point. Prints "CLEARS".
 */
bool FCataclysmDismantleByRarityClearsTest::RunTest(const FString&)
{
	using namespace CataclysmDismantleByRarityTest;
	if (!ByRarityTables(*this))
	{
		return false;
	}
	FByRarityScene Scene = MakeByRarityScene();
	if (!ByRaritySceneIsUsable(*this, Scene))
	{
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	Scene.Bag()->AddItem(ByRarityMasterful());
	const int32 SuperbCell = Scene.Bag()->AddItem(ByRaritySuperb());
	Scene.Bag()->AddItem(ByRarityMasterful());
	UCataclysmForgeWidget* Screen = MakeByRarityScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->ChangeRarityBoxForTests(BoxOf(ECataclysmRarity::Masterful), true);
	const FString Waiting = UCataclysmForgeLayout::DismantleCheckedConfirmText(2);

	const auto PressAndClear = [this, Screen, &Waiting](const TCHAR* What, TFunctionRef<void()> Clear)
	{
		Screen->ClickDismantleCheckedForTests();
		TestTrue(FString::Printf(TEXT("before %s, the press waits"), What), Screen->IsConfirmWaiting());
		TestEqual(FString::Printf(TEXT("before %s, the confirm names the batch"), What), Screen->ConfirmText(), Waiting);
		Clear();
		TestFalse(FString::Printf(TEXT("**%s clears the press waiting**"), What), Screen->IsConfirmWaiting());
		TestNotEqual(FString::Printf(TEXT("and the confirm's words after %s"), What), Screen->ConfirmText(), Waiting);
	};
	PressAndClear(TEXT("a box changed"),
				  [Screen]() { Screen->ChangeRarityBoxForTests(BoxOf(ECataclysmRarity::Legendary), true); });
	PressAndClear(TEXT("Cancel"), [Screen]() { Screen->CancelForTests(); });
	PressAndClear(TEXT("another tab"), [Screen]()
				  {
					  Screen->SelectTabForTests(ECataclysmCraftTab::Forge);
					  Screen->SelectTabForTests(ECataclysmCraftTab::Dismantle);
				  });
	PressAndClear(TEXT("a piece chosen"), [Screen, SuperbCell]()
				  { Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(SuperbCell))); });
	AddInfo(FString::Printf(TEXT("CLEARS: confirm now '%s'; %d carried"), *Screen->ConfirmText(), CarriedCount(*Scene.Bag())));
	TestEqual(TEXT("**nothing was dismantled**"), CarriedCount(*Scene.Bag()), 3);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// R7. What the foot says it gives and teaches is what dismantling the pieces one by one in bag order gives and teaches.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDismantleByRarityYieldTest,
	"Cataclysm.DismantleByRarity.TheYieldAndTeachingEqualOneByOneDismantlesInBagOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Masterful and a Superb helm, both with flat armor at tier 2, and two Legendary helms with the same enchantment, all
 * raised to +2 from +0, every rarity ticked. The first press's batch and foot are read; Cancel; then each piece is
 * dismantled by the single dismantle in bag order, and what each did is added up. The counts, the chances summed, the
 * affixes raised and new and the enchantments taught are the batch's, and the foot's three lines are those words. Flat
 * armor is raised by every piece, once from nothing; the enchantment is learned once. Prints "YIELD".
 */
bool FCataclysmDismantleByRarityYieldTest::RunTest(const FString&)
{
	using namespace CataclysmDismantleByRarityTest;
	if (!ByRarityTables(*this))
	{
		return false;
	}
	FByRarityScene Scene = MakeByRarityScene();
	if (!ByRaritySceneIsUsable(*this, Scene))
	{
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	TArray<int32> Cells = {Scene.Bag()->AddItem(ByRarityMasterful()), Scene.Bag()->AddItem(ByRaritySuperb()),
						   Scene.Bag()->AddItem(ByRarityLegendary()), Scene.Bag()->AddItem(ByRarityLegendary())};
	Cells.Sort();
	UCataclysmForgeWidget* Screen = MakeByRarityScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->ChangeRarityBoxForTests(0, true);
	Screen->ClickDismantleCheckedForTests();
	const FCataclysmForgeDismantleBatch Batch = Screen->DismantleBatchShown();
	const TArray<FCataclysmForgePreviewRow> Preview = Screen->Preview();
	TestEqual(TEXT("the batch takes the four"), Batch.Num(), 4);
	TestTrue(TEXT("in bag order"), Batch.CarriedSlots == Cells);
	Screen->CancelForTests();
	TestEqual(TEXT("set-up: nothing went yet"), CarriedCount(*Scene.Bag()), 4);

	// ONE BY ONE, BY THE SINGLE DISMANTLE, IN BAG ORDER.
	FCataclysmForgeDismantleBatch OneByOne;
	int32 ArmorRaised = 0;
	for (const int32 Cell : Cells)
	{
		FCataclysmForgeDismantle Done;
		FString Said;
		if (!TestEqual(FString::Printf(TEXT("the single dismantle of cell %d is done"), Cell),
					   static_cast<int32>(UCataclysmForgeCraft::Dismantle(Scene.World, FCataclysmForgeTarget::Carried(Cell), Done, Said)),
					   static_cast<int32>(ECataclysmForgeResult::Done)))
		{
			AddError(Said);
			return false;
		}
		OneByOne.CarriedSlots.Add(Cell);
		++OneByOne.CountByRarity[static_cast<int32>(Done.Rarity)];
		OneByOne.Gems += Done.Gems.Num();
		OneByOne.RefundStones += Done.RefundStones.Num();
		OneByOne.FragmentsExpected += Done.FragmentsExpected;
		OneByOne.StonesExpected += Done.StonesExpected;
		OneByOne.DustExpected += Done.DustExpected;
		for (const FCataclysmAffixTaught& Taught : Done.Teaches)
		{
			++OneByOne.AffixesRaised;
			OneByOne.AffixesNew += Taught.FromTier < 1 ? 1 : 0;
			ArmorRaised += Taught.Affix == FName(TEXT("Stat_Flat_armor")) ? 1 : 0;
		}
		OneByOne.EnchantmentsTaught += Done.TeachesEnchantments.Num();
	}
	AddInfo(FString::Printf(TEXT("YIELD: batch '%s' / '%s'; one by one '%s' / '%s'; flat armor raised %d times"),
							*UCataclysmForgeLayout::DismantleCheckedYieldWords(Batch),
							*UCataclysmForgeLayout::DismantleCheckedTeachWords(Batch),
							*UCataclysmForgeLayout::DismantleCheckedYieldWords(OneByOne),
							*UCataclysmForgeLayout::DismantleCheckedTeachWords(OneByOne), ArmorRaised));
	TestEqual(TEXT("CONTROL: flat armor is raised by all four pieces"), ArmorRaised, 4);
	TestEqual(TEXT("CONTROL: the enchantment is learned once"), OneByOne.EnchantmentsTaught, 1);
	TestEqual(TEXT("the gems"), Batch.Gems, OneByOne.Gems);
	TestEqual(TEXT("the stones refunded"), Batch.RefundStones, OneByOne.RefundStones);
	TestEqual(TEXT("the fragments' chances"), Batch.FragmentsExpected, OneByOne.FragmentsExpected);
	TestEqual(TEXT("the upgrade stones' chances"), Batch.StonesExpected, OneByOne.StonesExpected);
	TestEqual(TEXT("the Dust's chances"), Batch.DustExpected, OneByOne.DustExpected);
	TestEqual(TEXT("**the affixes raised, the same affix twice counted twice**"), Batch.AffixesRaised, OneByOne.AffixesRaised);
	TestEqual(TEXT("**of them new**"), Batch.AffixesNew, OneByOne.AffixesNew);
	TestEqual(TEXT("**the enchantments taught**"), Batch.EnchantmentsTaught, OneByOne.EnchantmentsTaught);
	const TArray<FCataclysmForgePreviewRow> Expected = UCataclysmForgeLayout::DismantleCheckedPreviewFor(OneByOne);
	TestEqual(TEXT("the foot has the three lines"), Preview.Num(), Expected.Num());
	for (int32 Index = 0; Index < Preview.Num() && Index < Expected.Num(); ++Index)
	{
		TestEqual(FString::Printf(TEXT("**the foot's line %d is the one-by-one figures'**"), Index + 1), Preview[Index].Value,
				  Expected[Index].Value);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
