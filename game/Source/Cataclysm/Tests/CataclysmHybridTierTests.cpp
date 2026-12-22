// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmForgeLayout.h"
#include "Interface/CataclysmForgeWidget.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmMerchant.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmForgeCraft.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * A HYBRID AFFIX STARTS AT TIER 3 WHEREVER ONE IS MADE OR READ. Issue #2915, ruled by the coordinating session on
 * 2026-12-21.
 *
 * Until then only a drop kept the rule. The forge added a hybrid at tier 1 for the price of any affix, a shift of an affix
 * below tier 3 could draw one and kept the lower tier, and a Rough Draft's was at tier 2 on a tier 1 run; its value was
 * read at tier 3 all the same, so the raises from 1 to 2 and from 2 to 3 took a crystal, gold and days and changed nothing.
 *
 * The scene is `CataclysmForgeAffixChangeTests.cpp`'s, copied into this file's namespace because the module is built in
 * unity files.
 */
namespace CataclysmHybridTierTest
{
	/** Hybrids a helm can take, by the two affixes in each; the helm below holds neither half of the first two. */
	const FName ManaAndShield(TEXT("Hybrid_Mana_and_energy_shield"));
	const FName HealthAndShield(TEXT("Hybrid_Health_and_energy_shield"));
	const FName HealthAndArmor(TEXT("Hybrid_Health_and_armor"));

	const FName FlatEvasion(TEXT("Stat_Flat_evasion"));
	const FName Retaliation(TEXT("Stat_Flat_retaliation"));

	constexpr int64 Plenty = 1000000;

	FCataclysmRolledAffix MakeAffix(FName Row, int32 Tier, float Roll)
	{
		FCataclysmRolledAffix Out;
		Out.Affix = Row;
		Out.Tier = Tier;
		Out.Roll = Roll;
		return Out;
	}

	/** A +3 helm with flat evasion at this tier and flat armor at tier 4: Quality, two affixes, both prefixes. */
	FCataclysmItem Helm(int32 EvasionTier, float Residue)
	{
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Head_Helm"));
		Item.GearLevel = 3;
		Item.Affixes = {MakeAffix(FlatEvasion, EvasionTier, 0.5f), MakeAffix(FName(TEXT("Stat_Flat_armor")), 4, 0.25f)};
		Item.Residue = Residue;
		return Item;
	}

	/** Whether an affix row is a hybrid's. */
	bool IsHybrid(const UDataTable* Affixes, FName Affix)
	{
		const FCataclysmAffixRow* Row = Affixes->FindRow<FCataclysmAffixRow>(Affix, TEXT("CataclysmHybridTierTest"), false);
		return Row != nullptr && Row->AffixKind == TEXT("Hybrid");
	}

	struct FHybridScene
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

	/** A world with this project's game instance, a possessed player with a million gold of its own, and a run. */
	FHybridScene MakeScene()
	{
		FHybridScene Out;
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
			// SOLO SELF-FOUND, WITH GOLD OF ITS OWN, so the craft can pay and no account record is written.
			Partition.bSoloSelfFound = true;
			Out.State->SetIdentity(TEXT("Hybridist"), Partition);
			Out.State->SetOwnGold(Plenty);
		}
		Out.Run = NewObject<UCataclysmEmpireRun>(Out.Instance);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Out.Run->Begin(/* InSeed */ 2915, ECataclysmSurgeMode::Static, /* LethalityRung */ 0);
		Out.Instance->EmpireRun = Out.Run;
		if (Out.Character && Out.Character->GetInventory() && Out.Character->GetEquipment())
		{
			Out.Character->GetInventory()->RemoveEverything();
			Out.Character->GetEquipment()->RestoreWornGear({});
		}
		return Out;
	}

	/** A stored helm: a hybrid at this tier, flat evasion at tier 1, and a hybrid at this tier as its Rough Draft affix. */
	FCataclysmItem Stored(int32 HybridTier)
	{
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Head_Helm"));
		Item.GearLevel = 3;
		Item.Affixes = {MakeAffix(ManaAndShield, HybridTier, 0.5f), MakeAffix(FlatEvasion, 1, 0.25f)};
		Item.RoughDraftAffix = MakeAffix(HealthAndArmor, HybridTier, 0.75f);
		return Item;
	}

	/** Its three tiers in that order, "3 1 3"; what is missing in words. */
	FString TiersOf(const FCataclysmItem& Item)
	{
		return Item.Affixes.Num() == 2 && Item.HasRoughDraftAffix()
			? FString::Printf(TEXT("%d %d %d"), Item.Affixes[0].Tier, Item.Affixes[1].Tier, Item.RoughDraftAffix.Tier)
			: FString::Printf(TEXT("%d affixes"), Item.Affixes.Num());
	}

	/** Write a record out and read it back through the save door. Null, with the test failed, when either step fails. */
	template <typename TRecord>
	const TRecord* WrittenAndRead(FAutomationTestBase& Test, TRecord* Written)
	{
		Written->SchemaVersion = Written->CurrentSchemaVersion();
		FString Json;
		FString Error;
		if (!Test.TestTrue(TEXT("set-up: the record writes out"), FCataclysmSaveStorage::ToJson(Written, Json, Error)))
		{
			Test.AddError(Error);
			return nullptr;
		}
		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
		FString Message;
		const TRecord* Read =
			Cast<TRecord>(FCataclysmSaveStorage::FromJson(Json, TRecord::StaticClass(), nullptr, Result, Message));
		Test.TestNotNull(FString::Printf(TEXT("set-up: the record reads back. %s"), *Message), Read);
		return Read;
	}
}

// --------------------------------------------------------------------------------------------------------------------
// H1. The price of an added hybrid: the addition and the two raises, whatever residue the piece has; and what it sells for.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHybridTierPriceTest,
	"Cataclysm.HybridTier.AddingAHybridMakesItTier3ForTheAdditionAndBothRaises",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * On a helm with 0 residue and again with 40: the hybrid's residue, days and gold are those of adding a plain affix and
 * raising it from 1 to 2 and from 2 to 3 on a piece with that residue. At 0 that is 35 residue, 6 forge days and 750 gold,
 * with one Schematic Fragments and two Potency Crystals, and the piece sells for 300 more. CONTROL: a plain affix is added
 * at tier 1 for 5 residue, 1 day, 250 gold and no crystal, however many are held. Prints "HYBRID ADDED".
 */
bool FCataclysmHybridTierPriceTest::RunTest(const FString&)
{
	using namespace CataclysmHybridTierTest;
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("set-up: the affix table"), Affixes) || !TestNotNull(TEXT("set-up: the base table"), Bases))
	{
		return false;
	}
	const auto Add = [&](const FCataclysmItem& Item, FName Affix, int32 Known, int32 Crystals, int64 Gold)
	{
		return UCataclysmForge::DeterministicAffixOf(Item, Affix, /*Seed=*/1, Affixes, Bases, /*FragmentsHeld=*/1,
													 /*DifficultyTier=*/1, Gold, Known, FCataclysmForgePricing(),
													 FCataclysmForgeRolls(), Crystals);
	};
	for (const float Residue : {0.0f, 40.0f})
	{
		const FCataclysmItem Item = Helm(2, Residue);
		const FCataclysmForgeAffixChange Hybrid = Add(Item, ManaAndShield, 3, 2, Plenty);
		const FCataclysmForgeAffixChange Plain = Add(Item, Retaliation, 1, 2, Plenty);

		// THE THREE STEPS ONE BY ONE, each read on a piece with this residue: the addition, then the raises of it.
		float StepResidue = Plain.ResidueAfter - Plain.ResidueBefore;
		int32 StepDays = Plain.Days;
		int64 StepGold = Plain.Gold;
		for (const int32 Tier : {1, 2})
		{
			FCataclysmItem Added = Item;
			Added.Affixes.Add(MakeAffix(Retaliation, Tier, 0.5f));
			const FCataclysmForgeAffixWork Raise =
				UCataclysmForge::AffixWorkOf(Added, ECataclysmForgeAffixCraft::UpgradeTier, 2, 1, 1, Plenty);
			TestTrue(FString::Printf(TEXT("set-up: tier %d can be raised"), Tier), Raise.bPossible);
			StepResidue += Raise.ResidueAfter - Raise.ResidueBefore;
			StepDays += Raise.Days;
			StepGold += Raise.Gold;
		}
		AddInfo(FString::Printf(TEXT("HYBRID ADDED at %.0f residue: tier %d, %.0f residue, %d forge days (%d of the run), %lld "
									 "gold, %d Potency Crystals; the three steps: %.0f residue, %d days, %lld gold; refusal '%s'"),
								Residue, Hybrid.Tier, Hybrid.ResidueAfter - Hybrid.ResidueBefore, Hybrid.Days,
								UCataclysmForge::RunDaysFor(Hybrid.Days), Hybrid.Gold, Hybrid.PotencyCrystals, StepResidue,
								StepDays, StepGold, *Hybrid.Refusal));
		TestTrue(TEXT("**the hybrid can be added**"), Hybrid.bPossible);
		TestEqual(TEXT("**at tier 3**"), Hybrid.Tier, 3);
		TestEqual(TEXT("with two Potency Crystals beside the fragments"), Hybrid.PotencyCrystals, 2);
		TestEqual(TEXT("**its residue is the three steps'**"), Hybrid.ResidueAfter - Hybrid.ResidueBefore, StepResidue, 0.001f);
		TestEqual(TEXT("**its days are the three steps'**"), Hybrid.Days, StepDays);
		TestEqual(TEXT("**its gold is the three steps'**"), Hybrid.Gold, StepGold);
		TestTrue(TEXT("CONTROL: a plain affix is added at tier 1, with no crystal"),
				 Plain.bPossible && Plain.Tier == 1 && Plain.PotencyCrystals == 0);
	}

	// THE FIGURES THEMSELVES, at no residue.
	const FCataclysmItem Clean = Helm(2, 0.0f);
	const FCataclysmForgeAffixChange Hybrid = Add(Clean, ManaAndShield, 3, 2, Plenty);
	TestEqual(TEXT("35 residue"), Hybrid.ResidueAfter, 35.0f, 0.001f);
	TestEqual(TEXT("6 forge days"), Hybrid.Days, 6);
	TestEqual(TEXT("750 gold"), Hybrid.Gold, static_cast<int64>(750));
	TestTrue(TEXT("Schematic Fragments"), Hybrid.Material == FName(UCataclysmForge::SchematicFragmentsRow));
	const TArray<FCataclysmForgeMaterialTake> Crystals = UCataclysmForge::CrystalsOf(Hybrid);
	TestTrue(TEXT("and two Potency Crystals to take"),
			 Crystals.Num() == 1 && Crystals[0].Material == FName(UCataclysmForge::PotencyCrystalRow) && Crystals[0].Count == 2);
	TestEqual(TEXT("the first press's question names both"), UCataclysmForge::AffixChangeQuestion(Hybrid, Affixes),
			  FString(TEXT("Press again to add Mana and energy shield at tier 3 as affix 3, making the piece Superb: Schematic "
						   "Fragments and 2 Potency Crystals, 750 gold, residue 0 to 35, 1 day of the run; its roll is drawn in "
						   "the tier.")));
	const FCataclysmForgeAffixChange Plain = Add(Clean, Retaliation, 7, 9, Plenty);
	TestTrue(TEXT("CONTROL: a plain affix learned to tier 7, with nine crystals held: tier 1, 5 residue, 1 day, 250 gold"),
			 Plain.bPossible && Plain.Tier == 1 && Plain.ResidueAfter == 5.0f && Plain.Days == 1 && Plain.Gold == 250
				 && UCataclysmForge::CrystalsOf(Plain).IsEmpty());

	// THE REFUSALS.
	TestEqual(TEXT("one crystal"), Add(Clean, ManaAndShield, 3, 1, Plenty).Refusal,
			  FString(TEXT("Mana and energy shield starts at tier 3, so adding it takes 2 Potency Crystals; 1 held.")));
	TestEqual(TEXT("too little gold"), Add(Clean, ManaAndShield, 3, 2, 749).Refusal,
			  FString(TEXT("Adding an affix takes 750 gold; 749 gold held.")));
	TestEqual(TEXT("not learned"), Add(Clean, ManaAndShield, 0, 2, Plenty).Refusal,
			  FString(TEXT("You have not learned Mana and energy shield. Dismantling a piece that has it teaches it.")));

	// WHAT IT SELLS FOR: 100 a tier, so 300 more for 750 spent.
	FCataclysmItem After = Clean;
	After.Affixes.Add(MakeAffix(ManaAndShield, Hybrid.Tier, Hybrid.Roll));
	TestEqual(TEXT("the piece sells for 300 more, less than the 750 spent"),
			  UCataclysmMerchant::SellValueOf(After) - UCataclysmMerchant::SellValueOf(Clean), static_cast<int64>(300));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// H2. The craft on a carried helm through the screen: the row names both materials, and the confirm takes them.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHybridTierScreenTest,
	"Cataclysm.HybridTier.TheForgeNamesAndTakesTheFragmentsAndTheTwoCrystals",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A helm with no residue, one Schematic Fragments and three Potency Crystals carried, the hybrid learned to tier 3. Chosen
 * from the list, the add row says tier 3 and both materials with what is held; the confirm adds it at tier 3 and leaves one
 * crystal, no fragments, 35 residue, 750 gold paid and one day passed. CONTROL: with one crystal held the row is refused
 * and says why, and nothing is taken. Prints "HYBRID ROW".
 */
bool FCataclysmHybridTierScreenTest::RunTest(const FString&)
{
	using namespace CataclysmHybridTierTest;
	FHybridScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FName Fragments(UCataclysmForge::SchematicFragmentsRow);
	const FName Crystal(UCataclysmForge::PotencyCrystalRow);
	const int32 Cell = Scene.Bag()->AddItem(Helm(2, 0.0f));
	Scene.Bag()->AddMaterial(Fragments, 1);
	Scene.Bag()->AddMaterial(Crystal, 1);
	Scene.State->SetOwnLearnedAffixTiers({{ManaAndShield, 3}});

	UCataclysmForgeWidget* Screen = NewObject<UCataclysmForgeWidget>();
	if (!TestNotNull(TEXT("set-up: the screen was made"), Screen))
	{
		return false;
	}
	Screen->SetWorldContextForTests(Scene.World);
	Screen->RefreshDisplay();
	const auto AddRow = [Screen]() -> const FCataclysmCraftRow*
	{
		return Screen->RowsShown().FindByPredicate([](const FCataclysmCraftRow& Row)
												   { return Row.ButtonName == UCataclysmForgeLayout::AddAffixButtonName(); });
	};
	const auto Choose = [&]()
	{
		Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));
		if (!Screen->IsAddAffixListOpen())
		{
			Screen->ClickAddAffixRowForTests();
		}
		Screen->ClickActionForTests(UCataclysmForgeLayout::AddAffixChoiceButtonNameFor(ManaAndShield));
	};

	// WITH ONE CRYSTAL it is refused, and nothing is taken.
	Choose();
	const FCataclysmCraftRow* Refused = AddRow();
	AddInfo(FString::Printf(TEXT("HYBRID ROW with one crystal: '%s'; refusal '%s'; message '%s'"),
							Refused ? *Refused->Label : TEXT("no row"), Refused ? *Refused->Cost.Refusal : TEXT(""),
							*Screen->MessageText()));
	TestTrue(TEXT("CONTROL: one crystal: the row cannot be done and says why"),
			 Refused && !Refused->Cost.bPossible
				 && Refused->Cost.Refusal.Contains(TEXT("adding it takes 2 Potency Crystals; 1 held")));
	Screen->ConfirmForTests();
	TestTrue(TEXT("CONTROL: and a confirm takes nothing"),
			 Scene.Bag()->ItemAt(Cell) && Scene.Bag()->ItemAt(Cell)->Affixes.Num() == 2
				 && Scene.Bag()->CountOfMaterial(Fragments) == 1 && Scene.Bag()->CountOfMaterial(Crystal) == 1);

	// WITH THREE it is done, and one is left.
	Scene.Bag()->AddMaterial(Crystal, 2);
	Screen->RefreshDisplay();
	Choose();
	const FCataclysmCraftRow* Row = AddRow();
	if (!TestNotNull(TEXT("the add row is shown"), Row))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("HYBRID ROW: '%s'; materials '%s'; cost '%s'; message '%s'"), *Row->Label,
							*UCataclysmForgeLayout::RowMaterialText(Row->Cost).Replace(TEXT("\n"), TEXT(" / ")),
							*UCataclysmForgeLayout::CostWords(Row->Cost), *Screen->MessageText()));
	TestEqual(TEXT("**the row names the hybrid and tier 3**"), Row->Label,
			  FString(TEXT("Add a learned affix: Mana and energy shield (adds at tier 3)\u2026")));
	TestEqual(TEXT("**its material column names both, each on its line, with what is held**"),
			  UCataclysmForgeLayout::RowMaterialText(Row->Cost),
			  FString(TEXT("Schematic Fragments (1)\n2 x Potency Crystal (3)")));
	TestTrue(TEXT("it can be done"), Row->Cost.bPossible);
	TestTrue(TEXT("the first press asks, naming both"),
			 Screen->IsConfirmWaiting()
				 && Screen->MessageText().Contains(TEXT("at tier 3 as affix 3, making the piece Superb: Schematic Fragments and 2 "
														"Potency Crystals, 750 gold")));

	const int32 DayBefore = Scene.Run->Day();
	const int64 GoldBefore = Scene.State->GetOwnGold();
	Screen->ConfirmForTests();
	const FCataclysmItem* After = Scene.Bag()->ItemAt(Cell);
	if (!TestNotNull(TEXT("the helm is still in its cell"), After))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("HYBRID ROW: after the confirm %d affixes, the last %s at tier %d; residue %.0f; %d fragments, "
								 "%d crystals; %lld gold, days %d; '%s'"),
							After->Affixes.Num(), *After->Affixes.Last().Affix.ToString(), After->Affixes.Last().Tier,
							After->Residue, Scene.Bag()->CountOfMaterial(Fragments), Scene.Bag()->CountOfMaterial(Crystal),
							GoldBefore - Scene.State->GetOwnGold(), Scene.Run->Day() - DayBefore, *Screen->MessageText()));
	TestTrue(TEXT("**the hybrid is on the helm at tier 3**"),
			 After->Affixes.Num() == 3 && After->Affixes[2].Affix == ManaAndShield && After->Affixes[2].Tier == 3);
	TestEqual(TEXT("**the fragments are used**"), Scene.Bag()->CountOfMaterial(Fragments), 0);
	TestEqual(TEXT("**and two of the three crystals**"), Scene.Bag()->CountOfMaterial(Crystal), 1);
	TestEqual(TEXT("35 residue"), After->Residue, 35.0f, 0.001f);
	TestEqual(TEXT("750 gold was paid"), GoldBefore - Scene.State->GetOwnGold(), static_cast<int64>(750));
	TestEqual(TEXT("one day of the run passed"), Scene.Run->Day(), DayBefore + 1);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// H2b. What the add row costs before an affix is chosen.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHybridTierUnchosenRowTest,
	"Cataclysm.HybridTier.BeforeOneIsChosenTheAddRowCostsAPlainAffixWhereOneIsLearned",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The helm, one Schematic Fragments and no Potency Crystal carried; a hybrid and a plain affix learned, the hybrid earlier
 * in the table. Nothing is chosen: the add row can be done, for the fragments and 250 gold. While the row read the first of
 * all, it was refused for missing crystals. CONTROL: with the hybrid alone learned, the row is refused and names them.
 * Prints "ADD ROW, NOTHING CHOSEN".
 */
bool FCataclysmHybridTierUnchosenRowTest::RunTest(const FString&)
{
	using namespace CataclysmHybridTierTest;
	FHybridScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FName Agility(TEXT("Stat_Increased_agility"));
	const FCataclysmItem Piece = Helm(2, 0.0f);
	const int32 Cell = Scene.Bag()->AddItem(Piece);
	Scene.Bag()->AddMaterial(FName(UCataclysmForge::SchematicFragmentsRow), 1);
	Scene.State->SetOwnLearnedAffixTiers({{HealthAndShield, 3}, {Agility, 1}});
	const TArray<FName> Learned = UCataclysmForgeCraft::LearnedAddableAffixesFor(Scene.World, Piece);
	if (!TestTrue(TEXT("set-up: the helm can take both, the hybrid first"),
				  Learned.Num() == 2 && Learned[0] == HealthAndShield && Learned[1] == Agility))
	{
		return false;
	}

	UCataclysmForgeWidget* Screen = NewObject<UCataclysmForgeWidget>();
	if (!TestNotNull(TEXT("set-up: the screen was made"), Screen))
	{
		return false;
	}
	Screen->SetWorldContextForTests(Scene.World);
	Screen->RefreshDisplay();
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));
	const auto AddRow = [this, Screen](const TCHAR* When) -> const FCataclysmCraftRow*
	{
		const FCataclysmCraftRow* Row = Screen->RowsShown().FindByPredicate(
			[](const FCataclysmCraftRow& Each) { return Each.ButtonName == UCataclysmForgeLayout::AddAffixButtonName(); });
		if (TestNotNull(FString::Printf(TEXT("the add row is shown, %s"), When), Row))
		{
			AddInfo(FString::Printf(TEXT("ADD ROW, NOTHING CHOSEN, %s: '%s'; materials '%s'; %lld gold; refusal '%s'"), When,
									*Row->Label, *UCataclysmForgeLayout::RowMaterialText(Row->Cost).Replace(TEXT("\n"), TEXT(" / ")),
									Row->Cost.Gold, *Row->Cost.Refusal));
			TestTrue(FString::Printf(TEXT("and names no affix, %s"), When),
					 Row->Label.StartsWith(TEXT("Add a learned affix (adds at tier 1, a hybrid at tier 3)")));
		}
		return Row;
	};

	const FCataclysmCraftRow* Row = AddRow(TEXT("both learned"));
	if (!Row)
	{
		return false;
	}
	TestTrue(TEXT("**BEFORE ONE IS CHOSEN THE ROW CAN BE DONE**"), Row->Cost.bPossible);
	TestEqual(TEXT("**for a plain affix's 250 gold**"), Row->Cost.Gold, static_cast<int64>(250));
	TestEqual(TEXT("and its fragments, with no crystal"), UCataclysmForgeLayout::RowMaterialText(Row->Cost),
			  FString(TEXT("Schematic Fragments (1)")));

	Scene.State->SetOwnLearnedAffixTiers({{HealthAndShield, 3}});
	Screen->RefreshDisplay();
	const FCataclysmCraftRow* Alone = AddRow(TEXT("the hybrid alone learned"));
	TestTrue(TEXT("CONTROL: with the hybrid alone learned the row is refused for its crystals"),
			 Alone && !Alone->Cost.bPossible
				 && Alone->Cost.Refusal.Contains(TEXT("adding it takes 2 Potency Crystals; 0 held")));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// H3. A saved hybrid below tier 3 is read as tier 3, wherever a record keeps one, and one raise then takes it to tier 4.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHybridTierSavedTest,
	"Cataclysm.HybridTier.ASavedHybridBelowTier3IsReadAsTier3WhereverARecordKeepsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A character record with a hybrid at tier 1 or 2 carried, worn, stocked by the merchant and sold to it, each piece's Rough
 * Draft affix a hybrid at the same tier; hybrids learned to tiers 1 and 2; and an account record with one in its stash and
 * one learned. Read back, every one is at tier 3. CONTROL: flat evasion stays at tier 1, learned and rolled, and a hybrid
 * at tier 5 in the private stash, or learned to 6, stays. The read piece's hybrid is then raised from 3 to 4 for a raise's
 * price from tier 3. Prints "HYBRIDS READ".
 */
bool FCataclysmHybridTierSavedTest::RunTest(const FString&)
{
	using namespace CataclysmHybridTierTest;
	UCataclysmCharacterSave* Written = NewObject<UCataclysmCharacterSave>();
	FCataclysmCarriedSlot Carried;
	Carried.Item = Stored(1);
	Written->CarriedSlots = {Carried};
	FCataclysmWornItem Worn;
	Worn.Slot = ECataclysmGearSlot::Head;
	Worn.Item = Stored(2);
	Written->WornGear = {Worn};
	FCataclysmMerchantStockPiece Stocked;
	Stocked.Item = Stored(1);
	Written->MerchantStock = {Stocked};
	FCataclysmMerchantSale Sold;
	Sold.Item = Stored(2);
	Written->MerchantBuyBack = {Sold};
	FCataclysmCarriedSlot Kept;
	Kept.Item = Stored(5);
	Written->PrivateStash = {Kept};
	Written->LearnedAffixTiers = {{ManaAndShield, 1}, {HealthAndArmor, 2}, {HealthAndShield, 6}, {FlatEvasion, 1}};

	UCataclysmAccountSave* AccountWritten = NewObject<UCataclysmAccountSave>();
	AccountWritten->Stash = {Carried};
	AccountWritten->LearnedAffixTiers = {{ManaAndShield, 2}, {FlatEvasion, 2}};

	const UCataclysmCharacterSave* Read = WrittenAndRead(*this, Written);
	const UCataclysmAccountSave* Account = WrittenAndRead(*this, AccountWritten);
	if (!Read || !Account
		|| !TestTrue(TEXT("set-up: every piece is read back"),
					 Read->CarriedSlots.Num() == 1 && Read->WornGear.Num() == 1 && Read->MerchantStock.Num() == 1
						 && Read->MerchantBuyBack.Num() == 1 && Read->PrivateStash.Num() == 1 && Account->Stash.Num() == 1))
	{
		return false;
	}
	const FString AsRead = FString::Printf(
		TEXT("carried %s, worn %s, stocked %s, sold %s, private stash %s, account stash %s"), *TiersOf(Read->CarriedSlots[0].Item),
		*TiersOf(Read->WornGear[0].Item), *TiersOf(Read->MerchantStock[0].Item), *TiersOf(Read->MerchantBuyBack[0].Item),
		*TiersOf(Read->PrivateStash[0].Item), *TiersOf(Account->Stash[0].Item));
	AddInfo(FString::Printf(TEXT("HYBRIDS READ (a hybrid, flat evasion, a Rough Draft hybrid): %s"), *AsRead));
	TestEqual(TEXT("**every hybrid stored at 1 or 2 is at 3; flat evasion stays at 1, and a hybrid at 5 at 5**"), AsRead,
			  FString(TEXT("carried 3 1 3, worn 3 1 3, stocked 3 1 3, sold 3 1 3, private stash 5 1 5, account stash 3 1 3")));

	const auto Learned = [](const TMap<FName, int32>& Tiers, FName Affix) { return Tiers.FindRef(Affix); };
	TestEqual(TEXT("**a hybrid learned to tier 1 is learned to 3**"), Learned(Read->LearnedAffixTiers, ManaAndShield), 3);
	TestEqual(TEXT("**and one learned to tier 2**"), Learned(Read->LearnedAffixTiers, HealthAndArmor), 3);
	TestEqual(TEXT("**and on the account**"), Learned(Account->LearnedAffixTiers, ManaAndShield), 3);
	TestEqual(TEXT("CONTROL: one learned to tier 6 stays"), Learned(Read->LearnedAffixTiers, HealthAndShield), 6);
	TestTrue(TEXT("CONTROL: a plain affix's learned tier stays"),
			 Learned(Read->LearnedAffixTiers, FlatEvasion) == 1 && Learned(Account->LearnedAffixTiers, FlatEvasion) == 2);

	// ONE RAISE NOW CHANGES IT: from 3 to 4, 30 residue and 4 forge days.
	const FCataclysmForgeAffixWork Raise = UCataclysmForge::AffixWorkOf(
		Read->CarriedSlots[0].Item, ECataclysmForgeAffixCraft::UpgradeTier, 0, 1, 1, Plenty);
	TestTrue(TEXT("**the read piece's hybrid is raised from tier 3 to tier 4**"),
			 Raise.bPossible && Raise.FromTier == 3 && Raise.ToTier == 4);
	TestEqual(TEXT("for 30 residue"), Raise.ResidueAfter - Raise.ResidueBefore, 30.0f, 0.001f);
	TestEqual(TEXT("and 4 forge days"), Raise.Days, 4);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// H4. A shift keeps the tier, so below tier 3 it never draws a hybrid, and from tier 3 it may.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHybridTierShiftTest,
	"Cataclysm.HybridTier.AShiftBelowTier3NeverDrawsAHybridAndFromTier3ItMay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The helm's flat evasion shifted with 400 seeds at tiers 1, 2, 3 and 7. At 1 and 2 no draw is a hybrid, and more than five
 * different affixes are drawn; at 3 and 7 some draws are hybrids. The tier is kept in every draw. Prints "HYBRID SHIFTS".
 */
bool FCataclysmHybridTierShiftTest::RunTest(const FString&)
{
	using namespace CataclysmHybridTierTest;
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("set-up: the affix table"), Affixes) || !TestNotNull(TEXT("set-up: the base table"), Bases))
	{
		return false;
	}
	for (const int32 Tier : {1, 2, 3, 7})
	{
		const FCataclysmItem Item = Helm(Tier, 0.0f);
		int32 Hybrids = 0;
		int32 Wrong = 0;
		TSet<FName> Drawn;
		for (int32 Seed = 1; Seed <= 400; ++Seed)
		{
			const FCataclysmForgeAffixChange Shift = UCataclysmForge::AffixShiftOf(Item, 0, Seed, Affixes, Bases, 1, 1, Plenty);
			Hybrids += IsHybrid(Affixes, Shift.ToRow) ? 1 : 0;
			Wrong += Shift.bPossible && Shift.Tier == Tier ? 0 : 1;
			Drawn.Add(Shift.ToRow);
		}
		AddInfo(FString::Printf(TEXT("HYBRID SHIFTS: from tier %d, %d of 400 draws were hybrids, %d different affixes"), Tier,
								Hybrids, Drawn.Num()));
		TestEqual(FString::Printf(TEXT("from tier %d every shift is possible and keeps the tier"), Tier), Wrong, 0);
		TestTrue(FString::Printf(TEXT("from tier %d more than five different affixes are drawn"), Tier), Drawn.Num() > 5);
		if (Tier < UCataclysmItemValues::LowestHybridTier)
		{
			TestEqual(FString::Printf(TEXT("**from tier %d no draw is a hybrid**"), Tier), Hybrids, 0);
		}
		else
		{
			TestTrue(FString::Printf(TEXT("CONTROL: from tier %d some draws are hybrids"), Tier), Hybrids > 0);
		}
	}
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// H5. A Rough Draft hybrid is at tier 3 on a run whose drops stop at tier 2.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHybridTierRoughDraftTest,
	"Cataclysm.HybridTier.ARoughDraftHybridIsTier3WhereEveryOtherIsTheDropsBest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The empire tree's Rough Draft at 100% on a helm, over 400 days of a run at difficulty tier 1, whose drops carry tier 2 at
 * best: every hybrid it gives is at tier 3 and every other affix at tier 2. Prints "HYBRID ROUGH DRAFT".
 */
bool FCataclysmHybridTierRoughDraftTest::RunTest(const FString&)
{
	using namespace CataclysmHybridTierTest;
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("set-up: the affix table"), Affixes) || !TestNotNull(TEXT("set-up: the base table"), Bases))
	{
		return false;
	}
	FCataclysmForgeAffixNodes Nodes;
	Nodes.AddedChance = 1.0f;
	const FCataclysmItem Before = Helm(2, 0.0f);
	int32 Hybrids = 0;
	int32 Others = 0;
	int32 HybridsAtThree = 0;
	int32 OthersAtTwo = 0;
	for (int32 Day = 1; Day <= 400; ++Day)
	{
		FCataclysmItem Changed = Before;
		UCataclysmForge::AffixNodesOn(Changed, Before, Nodes, /*WalkSeedMask=*/2915, Day, Affixes, Bases, /*DifficultyTier=*/1);
		if (!Changed.HasRoughDraftAffix())
		{
			continue;
		}
		const bool bHybrid = IsHybrid(Affixes, Changed.RoughDraftAffix.Affix);
		Hybrids += bHybrid ? 1 : 0;
		Others += bHybrid ? 0 : 1;
		HybridsAtThree += bHybrid && Changed.RoughDraftAffix.Tier == 3 ? 1 : 0;
		OthersAtTwo += !bHybrid && Changed.RoughDraftAffix.Tier == 2 ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("HYBRID ROUGH DRAFT: of 400 days %d gave a hybrid, %d of them at tier 3, and %d another affix, "
								 "%d of them at tier 2"),
							Hybrids, HybridsAtThree, Others, OthersAtTwo));
	TestEqual(TEXT("set-up: a tier 1 run's drops stop at tier 2"), UCataclysmDropRoll::MaxAffixTierOnADrop(1), 2);
	TestTrue(TEXT("set-up: some days gave a hybrid and some another affix"), Hybrids > 0 && Others > 0);
	TestEqual(TEXT("**every hybrid is at tier 3**"), HybridsAtThree, Hybrids);
	TestEqual(TEXT("CONTROL: every other affix is at tier 2"), OthersAtTwo, Others);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
