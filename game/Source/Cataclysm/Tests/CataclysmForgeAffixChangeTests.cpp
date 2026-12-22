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
#include "Misc/ScopeExit.h"
#include "Player/CataclysmForgeCraft.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmGameMode.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "DayClock/CataclysmDayClock.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmTestRun.h"

/**
 * THE FORGE'S DETERMINISTIC AFFIX AND AFFIX SHIFTING. Issue #47, slice F2, ruled by the coordinating session on
 * 2026-11-22.
 *
 * The Crafting sheet's rows: Deterministic Affix, Schematic Fragments, 5 residue, one base day, Base Gold 250; Affix
 * Shifting, a Crystal of Instability, 15 residue, 1 base day, Base Gold 250. An addition takes the affix chosen, at tier 1
 * (a hybrid's, at tier 3, is `CataclysmHybridTierTests.cpp`'s), needs a free slot of the four and promotes the piece one
 * rarity; a shift draws another affix from the same position's pool and keeps the tier and roll. Both draws come from the item, the
 * run's mask and the day. The scene is `CataclysmForgeAffixesTests.cpp`'s, copied into this file's namespace because
 * the module is built in unity files. The fixed figures were computed with the Python copy in
 * `tools/tests/test_the_forge_adds_and_shifts_affixes.py`.
 */
namespace CataclysmForgeAffixChangeTest
{
	const FName Fragments(UCataclysmForge::SchematicFragmentsRow);
	const FName Crystal(UCataclysmForge::CrystalOfInstabilityRow);
	// FLAT RETALIATION, A SUFFIX THE HEAD CAN TAKE. Flat block chance until issue #2883 narrowed that to belts and
	// shoulders; the seeded roll it is drawn with does not depend on which affix is added.
	const FName Retaliation(TEXT("Stat_Flat_retaliation"));
	const FName FlatArmor(TEXT("Stat_Flat_armor"));
	const FName FlatEvasion(TEXT("Stat_Flat_evasion"));
	const FName TwoResistances(TEXT("Resistance_Two_resistances"));

	FCataclysmRolledAffix MakeAffix(const TCHAR* Row, int32 Tier, float Roll, const TArray<FName>& Types = {})
	{
		FCataclysmRolledAffix Out;
		Out.Affix = FName(Row);
		Out.Tier = Tier;
		Out.Roll = Roll;
		Out.DamageTypes = Types;
		return Out;
	}

	/** THE FIXED HELM: gear level 3, flat evasion at tier 2 rolled 0.5 and flat armor at tier 4 rolled 0.25; Quality. */
	FCataclysmItem Helm(float Residue = 40.0f)
	{
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Head_Helm"));
		Item.GearLevel = 3;
		Item.Affixes = {MakeAffix(TEXT("Stat_Flat_evasion"), 2, 0.5f), MakeAffix(TEXT("Stat_Flat_armor"), 4, 0.25f)};
		Item.Residue = Residue;
		return Item;
	}

	/** The fixed helm with a single resistance to War in place of its flat armor. */
	FCataclysmItem ResistantHelm()
	{
		FCataclysmItem Item = Helm();
		Item.Affixes[1] = MakeAffix(TEXT("Resistance_Single_resistance"), 1, 0.5f, {FName(TEXT("War"))});
		return Item;
	}

	struct FAffixChangeScene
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
		UCataclysmEquipmentComponent* Worn() const { return Character->GetEquipment(); }
	};

	/** A world with this project's game instance, a possessed player with a million gold of its own, and a run. */
	FAffixChangeScene MakeScene()
	{
		FAffixChangeScene Out;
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
			// SOLO SELF-FOUND, WITH GOLD OF ITS OWN, so every craft can pay (#2830) and no account record is written.
			Partition.bSoloSelfFound = true;
			Out.State->SetIdentity(TEXT("Changer"), Partition);
			Out.State->SetOwnGold(1000000);
		}
		Out.Run = NewObject<UCataclysmEmpireRun>(Out.Instance);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Out.Run->Begin(/* InSeed */ 2847, ECataclysmSurgeMode::Static, /* LethalityRung */ 0);
		Out.Instance->EmpireRun = Out.Run;
		if (Out.Character && Out.Character->GetInventory() && Out.Character->GetEquipment())
		{
			Out.Character->GetInventory()->RemoveEverything();
			Out.Character->GetEquipment()->RestoreWornGear({});
		}
		return Out;
	}

	ECataclysmGearSlot Wear(const FAffixChangeScene& Scene, const FCataclysmItem& Item)
	{
		FCataclysmItem First;
		FCataclysmItem Second;
		ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
		Scene.Worn()->Equip(Item, First, Second, Went);
		return Went;
	}

	FString Labels(const TArray<FCataclysmForgeAffixChangeAction>& Actions)
	{
		TArray<FString> Out;
		for (const FCataclysmForgeAffixChangeAction& Action : Actions)
		{
			Out.Add(Action.Label);
		}
		return FString::Join(Out, TEXT(" | "));
	}
}

// --------------------------------------------------------------------------------------------------------------------
// FC1. Adding an affix: the rule's figures, its question and refusals, and the craft on a carried helm.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeAffixChangeAddTest,
	"Cataclysm.ForgeAffixChange.AddingAnAffixTakesSchematicFragmentsFiveResidueADayATierAndPromotesThePiece",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeAffixChangeAddTest::RunTest(const FString&)
{
	using namespace CataclysmForgeAffixChangeTest;
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("set-up: the affix table"), Affixes) || !TestNotNull(TEXT("set-up: the base table"), Bases))
	{
		return false;
	}
	const FCataclysmItem Item = Helm();

	const FCataclysmForgeAffixChange Plan =
		UCataclysmForge::DeterministicAffixOf(Item, Retaliation, 1655429928, Affixes, Bases, 1, 1, 1000000, /*KnownTier=*/1);
	TestTrue(TEXT("flat retaliation, learned, can be added to the helm"), Plan.bPossible);
	TestEqual(TEXT("at tier 1, always (crafting slice 3, issue #2919)"), Plan.Tier, 1);
	TestEqual(TEXT("as affix 3"), Plan.Affix, 2);
	TestEqual(TEXT("with Schematic Fragments"), Plan.Material, Fragments);
	TestEqual(TEXT("5 residue a tier: 40 becomes 45"), Plan.ResidueAfter, 45.0f, 0.001f);
	TestEqual(TEXT("a day a tier: 1"), Plan.Days, 1);
	TestEqual(TEXT("250 gold flat, at 40 residue 450"), Plan.Gold, static_cast<int64>(450));
	TestTrue(TEXT("the helm was Quality and becomes Superb"),
			 Plan.bHadRarity && Plan.FromRarity == ECataclysmRarity::Quality && Plan.ToRarity == ECataclysmRarity::Superb);
	TestEqual(TEXT("the first press's question"), UCataclysmForge::AffixChangeQuestion(Plan, Affixes),
			  FString(TEXT("Press again to add Flat retaliation at tier 1 as affix 3, making the piece Superb: Schematic "
						   "Fragments, 450 gold, residue 40 to 45, 1 day of the run; its roll is drawn in the tier.")));
	TestEqual(TEXT("learned to tier 7, it is still added at tier 1"),
			  UCataclysmForge::DeterministicAffixOf(Item, Retaliation, 1, Affixes, Bases, 1, 1, 1000000, /*KnownTier=*/7).Tier,
			  1);

	// `Known` is the tier learned for the affix (crafting slice 3, issue #2919); the refusals below learned it to tier 3.
	const auto Refusal = [&](const FCataclysmItem& On, FName Row, int32 Known, int32 Held, int64 Gold)
	{
		return UCataclysmForge::DeterministicAffixOf(On, Row, 1, Affixes, Bases, Held, 1, Gold, Known).Refusal;
	};
	TestEqual(TEXT("not learned"), Refusal(Item, Retaliation, 0, 1, 1000000),
			  FString(TEXT("You have not learned Flat retaliation. Dismantling a piece that has it teaches it.")));
	TestEqual(TEXT("a stat group the helm holds"), Refusal(Item, FlatArmor, 3, 1, 1000000),
			  FString(TEXT("Flat armor cannot be added to that piece.")));
	TestEqual(TEXT("an affix no helm can roll"), Refusal(Item, FName(TEXT("Stat_Flat_damage")), 3, 1, 1000000),
			  FString(TEXT("Flat damage cannot be added to that piece.")));
	FCataclysmItem Full = Helm();
	Full.Affixes.Add(MakeAffix(TEXT("Stat_Flat_maximum_health"), 1, 0.5f));
	Full.Affixes.Add(MakeAffix(TEXT("Stat_Flat_retaliation"), 1, 0.5f));
	TestEqual(TEXT("a Masterful piece's four affixes"), Refusal(Full, Retaliation, 3, 1, 1000000),
			  FString(TEXT("That piece holds four affixes.")));
	// AN ENCHANTMENT HAS A SLOT OF ITS OWN since the owner's ruling of 2026-12-09, so a Legendary made before it, three
	// affixes and its enchantment, takes a fourth affix and stays Legendary (option D1 (b)). Until then it was refused.
	FCataclysmItem Enchanted = Helm();
	Enchanted.Affixes.Add(MakeAffix(TEXT("Stat_Flat_maximum_health"), 1, 0.5f));
	Enchanted.EnchantmentCount = 1;
	const FCataclysmForgeAffixChange OnEnchanted =
		UCataclysmForge::DeterministicAffixOf(Enchanted, Retaliation, 1, Affixes, Bases, 1, 1, 1000000, /*KnownTier=*/1);
	TestTrue(TEXT("a Legendary of three affixes takes a fourth"), OnEnchanted.bPossible);
	TestTrue(TEXT("and stays Legendary"), OnEnchanted.bHadRarity && OnEnchanted.FromRarity == ECataclysmRarity::Legendary
											  && OnEnchanted.ToRarity == ECataclysmRarity::Legendary);
	Enchanted.Affixes.Add(MakeAffix(TEXT("Stat_Flat_retaliation"), 1, 0.5f));
	TestEqual(TEXT("and with four affixes it takes no fifth"), Refusal(Enchanted, FlatEvasion, 3, 1, 1000000),
			  FString(TEXT("That piece holds four affixes.")));
	TestEqual(TEXT("no Schematic Fragments"), Refusal(Item, Retaliation, 3, 0, 1000000),
			  FString(TEXT("Adding an affix takes Schematic Fragments; 0 held.")));
	TestEqual(TEXT("too little gold"), Refusal(Item, Retaliation, 3, 1, 100),
			  FString(TEXT("Adding an affix takes 450 gold; 100 gold held.")));
	TestEqual(TEXT("no piece"), Refusal(FCataclysmItem(), Retaliation, 3, 1, 1000000),
			  FString(TEXT("There is nothing there to craft.")));

	FAffixChangeScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const int32 Cell = Scene.Bag()->AddItem(Item);
	Scene.Bag()->AddMaterial(Fragments, 1);
	Scene.State->SetOwnLearnedAffixTiers({{Retaliation, 1}}); // Learned, which the craft needs (#2919).
	const FCataclysmItem Before = *Scene.Bag()->ItemAt(Cell);
	const int32 DayBefore = Scene.Run->Day();
	const int64 GoldBefore = Scene.State->GetOwnGold();
	const float Expected = UCataclysmForge::DeterministicAffixOf(
		Before, Retaliation,
		UCataclysmForge::AffixCraftSeed(Before, UCataclysmForge::DeterministicAffixSalt, 2, Scene.Run->WalkSeedMask, DayBefore),
		Affixes, Bases, 1, 1, 1000000, /*KnownTier=*/1).Roll;

	FCataclysmForgeAffixChange Done;
	FString Message;
	const ECataclysmForgeResult Result = UCataclysmForgeCraft::AddAffix(
		Scene.World, FCataclysmForgeTarget::Carried(Cell), Retaliation, false, Done, Message);
	const FCataclysmItem* After = Scene.Bag()->ItemAt(Cell);
	TestEqual(TEXT("the affix is added"), static_cast<int32>(Result), static_cast<int32>(ECataclysmForgeResult::Done));
	if (!TestNotNull(TEXT("the helm is still in its cell"), After) || !TestEqual(TEXT("with 3 affixes"), After->Affixes.Num(), 3))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("ADDED: %s tier %d roll %.6f (expected %.6f), residue %.0f, day %d to %d, gold %lld"),
							*After->Affixes[2].Affix.ToString(), After->Affixes[2].Tier, After->Affixes[2].Roll, Expected,
							After->Residue, DayBefore, Scene.Run->Day(), GoldBefore - Scene.State->GetOwnGold()));
	TestTrue(TEXT("affix 3 is flat retaliation at tier 1"), After->Affixes[2].Affix == Retaliation && After->Affixes[2].Tier == 1);
	TestEqual(TEXT("its roll is the one drawn for this item, run and day"), After->Affixes[2].Roll, Expected, 0.000001f);
	TestTrue(TEXT("affixes 1 and 2 are untouched"),
			 After->Affixes[0].Affix == FlatEvasion && After->Affixes[0].Roll == 0.5f && After->Affixes[1].Affix == FlatArmor
				 && After->Affixes[1].Tier == 4);
	ECataclysmRarity Now = ECataclysmRarity::Everyday;
	TestTrue(TEXT("the helm is Superb"), UCataclysmItemModifiers::RarityOfItem(*After, Now) && Now == ECataclysmRarity::Superb);
	TestEqual(TEXT("residue 40 becomes 45"), After->Residue, 45.0f, 0.001f);
	TestEqual(TEXT("the Schematic Fragments are used"), Scene.Bag()->CountOfMaterial(Fragments), 0);
	TestEqual(TEXT("one day passed"), Scene.Run->Day(), DayBefore + 1);
	TestEqual(TEXT("450 gold was paid"), GoldBefore - Scene.State->GetOwnGold(), static_cast<int64>(450));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// FC2. An addition's draw: the affixes a helm can take, the roll, and a resistance's damage types among those the piece
// does not hold. Every figure computed in Python.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeAffixChangeDrawTest,
	"Cataclysm.ForgeAffixChange.AnAddedAffixsRollAndResistanceTypesAreDrawnFromTheItemTheRunAndTheDay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeAffixChangeDrawTest::RunTest(const FString&)
{
	using namespace CataclysmForgeAffixChangeTest;
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("set-up: the affix table"), Affixes) || !TestNotNull(TEXT("set-up: the base table"), Bases))
	{
		return false;
	}
	constexpr int32 Mask = 12345;
	constexpr int32 Day = 7;
	const FCataclysmItem Item = Helm();
	const FCataclysmItem Resistant = ResistantHelm();

	const TArray<FName> Addable = UCataclysmForge::AddableAffixesFor(Item, Affixes, Bases);
	AddInfo(FString::Printf(TEXT("ADDABLE: %d for the helm, first %s, last %s; %d with a War resistance"), Addable.Num(),
							Addable.IsEmpty() ? TEXT("none") : *Addable[0].ToString(),
							Addable.IsEmpty() ? TEXT("none") : *Addable.Last().ToString(),
							UCataclysmForge::AddableAffixesFor(Resistant, Affixes, Bases).Num()));
	// 26 SINCE STEP 2 OF THE MINION GEAR WORK (2026-12-19), whose minion all resistances suffix rolls on the head; minion
	// life leech does not. 25 since the minion life regeneration and damage taken reduction rows came to the head. 23 since
	// issue #2883, which narrowed fourteen affixes to fewer kinds of piece; four of them left the head. 27 before.
	TestEqual(TEXT("the helm can take 26 affixes, as computed"), Addable.Num(), 26);
	TestFalse(TEXT("never flat armor, which it holds"), Addable.Contains(FlatArmor));
	TestFalse(TEXT("nor a hybrid with flat armor"), Addable.Contains(FName(TEXT("Hybrid_Health_and_armor"))));
	TestTrue(TEXT("first flat maximum health"), Addable.Num() > 0 && Addable[0] == FName(TEXT("Stat_Flat_maximum_health")));
	TestTrue(TEXT("last the minion all resistances, the table's last row that rolls on the head"),
			 Addable.Num() > 0 && Addable.Last() == FName(TEXT("Stat_Flat_minion_all_resistances")));
	TestEqual(TEXT("with a War resistance in place of flat armor, 27"),
			  UCataclysmForge::AddableAffixesFor(Resistant, Affixes, Bases).Num(), 27);

	const int32 Seed = UCataclysmForge::AffixCraftSeed(Item, UCataclysmForge::DeterministicAffixSalt, 2, Mask, Day);
	TestEqual(TEXT("the addition's seed on day 7 of mask 12345"), Seed, 1655429928);
	const FCataclysmForgeAffixChange Block =
		UCataclysmForge::DeterministicAffixOf(Item, Retaliation, Seed, Affixes, Bases, 1, 1, 1000000, /*KnownTier=*/1);
	TestEqual(TEXT("flat retaliation draws 0.209570"), Block.Roll, 0.209570050239563f, 0.000001f);
	TestTrue(TEXT("and no damage types"), Block.ToDamageTypes.IsEmpty());
	TestEqual(TEXT("again the same"),
			  UCataclysmForge::DeterministicAffixOf(Item, Retaliation, Seed, Affixes, Bases, 1, 1, 1000000, /*KnownTier=*/1).Roll,
			  Block.Roll, 0.0f);

	const int32 ResistantSeed =
		UCataclysmForge::AffixCraftSeed(Resistant, UCataclysmForge::DeterministicAffixSalt, 2, Mask, Day);
	TestEqual(TEXT("the War helm's seed"), ResistantSeed, 2086854589);
	const FCataclysmForgeAffixChange Two =
		UCataclysmForge::DeterministicAffixOf(Resistant, TwoResistances, ResistantSeed, Affixes, Bases, 1, 1, 1000000, /*KnownTier=*/1);
	AddInfo(FString::Printf(TEXT("TWO RESISTANCES: %s, roll %.6f"),
							*FString::JoinBy(Two.ToDamageTypes, TEXT("+"), [](const FName& Type) { return Type.ToString(); }),
							Two.Roll));
	TestTrue(TEXT("two resistances draw Famine and Celestial"),
			 Two.ToDamageTypes.Num() == 2 && Two.ToDamageTypes[0] == FName(TEXT("Famine"))
				 && Two.ToDamageTypes[1] == FName(TEXT("Celestial")));
	TestEqual(TEXT("then the roll 0.220961"), Two.Roll, 0.2209608554840088f, 0.000001f);

	// NEVER A TYPE THE PIECE HOLDS, over many days.
	bool bEverWar = false;
	for (int32 Each = 1; Each <= 300; ++Each)
	{
		const FCataclysmForgeAffixChange Drawn = UCataclysmForge::DeterministicAffixOf(
			Resistant, TwoResistances,
			UCataclysmForge::AffixCraftSeed(Resistant, UCataclysmForge::DeterministicAffixSalt, 2, Mask, Each), Affixes,
			Bases, 1, 1, 1000000, /*KnownTier=*/1);
		bEverWar |= Drawn.ToDamageTypes.Contains(FName(TEXT("War"))) || Drawn.ToDamageTypes.Num() != 2;
	}
	TestFalse(TEXT("over days 1 to 300 two resistances never cover War, which the helm holds, and always cover two"), bEverWar);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// FC3. Shifting an affix: the rule's figures, question and refusals, what it may draw, and the craft on a carried helm.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeAffixChangeShiftTest,
	"Cataclysm.ForgeAffixChange.ShiftingAnAffixTakesACrystalOfInstabilityFifteenResidueADayAndKeepsItsTierAndRoll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeAffixChangeShiftTest::RunTest(const FString&)
{
	using namespace CataclysmForgeAffixChangeTest;
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("set-up: the affix table"), Affixes) || !TestNotNull(TEXT("set-up: the base table"), Bases))
	{
		return false;
	}
	const FCataclysmItem Item = Helm();
	const int32 Seed = UCataclysmForge::AffixCraftSeed(Item, UCataclysmForge::ShiftedAffixSalt, 0, 12345, 7);

	const FCataclysmForgeAffixChange Plan = UCataclysmForge::AffixShiftOf(Item, 0, Seed, Affixes, Bases, 1, 1, 1000000);
	TestTrue(TEXT("affix 1 can be shifted"), Plan.bPossible);
	TestEqual(TEXT("with a Crystal of Instability"), Plan.Material, Crystal);
	TestEqual(TEXT("residue 40 becomes 55"), Plan.ResidueAfter, 55.0f, 0.001f);
	TestEqual(TEXT("one day below 100 residue"), Plan.Days, 1);
	TestEqual(TEXT("250 gold, at 40 residue 450"), Plan.Gold, static_cast<int64>(450));
	TestTrue(TEXT("tier 2 and roll 0.5 are kept"), Plan.Tier == 2 && Plan.Roll == 0.5f);
	TestTrue(TEXT("the rarity is kept"), Plan.FromRarity == Plan.ToRarity);
	TestEqual(TEXT("the first press's question"), UCataclysmForge::AffixChangeQuestion(Plan, Affixes),
			  FString(TEXT("Press again to shift affix 1, Flat evasion, to another stat, keeping tier 2 and its roll: one "
						   "Crystal of Instability, 450 gold, residue 40 to 55, 1 day of the run; the new stat is drawn, never "
						   "a hybrid: those start at tier 3.")));
	TestTrue(TEXT("the same seed draws the same"),
			 UCataclysmForge::AffixShiftOf(Item, 0, Seed, Affixes, Bases, 1, 1, 1000000).ToRow == Plan.ToRow);
	TestEqual(TEXT("no Crystal of Instability"), UCataclysmForge::AffixShiftOf(Item, 0, Seed, Affixes, Bases, 0, 1, 1000000).Refusal,
			  FString(TEXT("Shifting an affix takes a Crystal of Instability; 0 held.")));
	TestEqual(TEXT("no such affix"), UCataclysmForge::AffixShiftOf(Item, 4, Seed, Affixes, Bases, 1, 1, 1000000).Refusal,
			  FString(TEXT("That piece has no affix 5.")));
	FCataclysmItem Unknown = Helm();
	Unknown.Base = FName(TEXT("No_Such_Base"));
	TestEqual(TEXT("a base not found"), UCataclysmForge::AffixShiftOf(Unknown, 0, Seed, Affixes, Bases, 1, 1, 1000000).Refusal,
			  FString(TEXT("What that piece is cannot be found.")));

	// WHAT A SHIFT MAY DRAW, over 200 days: a prefix a helm can roll, never flat evasion itself, never flat armor or any
	// group the helm holds, and more than a few different ones.
	TSet<FString> Held;
	UCataclysmForge::HeldGroupsOf(Item, Affixes, Held);
	TSet<FName> Seen;
	bool bEverWrong = false;
	for (int32 Each = 1; Each <= 200; ++Each)
	{
		const FCataclysmForgeAffixChange Drawn = UCataclysmForge::AffixShiftOf(
			Item, 0, UCataclysmForge::AffixCraftSeed(Item, UCataclysmForge::ShiftedAffixSalt, 0, 12345, Each), Affixes,
			Bases, 1, 1, 1000000);
		const FCataclysmAffixRow* Row = Affixes->FindRow<FCataclysmAffixRow>(Drawn.ToRow, TEXT("FC3"), false);
		TSet<FString> Groups;
		if (Row != nullptr)
		{
			UCataclysmDropRoll::GroupsOf(Affixes, *Row, Drawn.ToDamageTypes, Groups);
		}
		bEverWrong |= !Drawn.bPossible || Row == nullptr || !Row->Position.Equals(TEXT("prefix"), ESearchCase::IgnoreCase)
			|| Drawn.ToRow == FlatEvasion || Groups.Intersect(Held).Num() > 0;
		Seen.Add(Drawn.ToRow);
	}
	AddInfo(FString::Printf(TEXT("SHIFT DRAWS: %d different affixes over 200 days; day 7 drew %s"), Seen.Num(),
							*Plan.ToRow.ToString()));
	TestFalse(TEXT("every draw is a helm prefix of no group the helm holds, never flat evasion itself"), bEverWrong);
	TestTrue(TEXT("and more than five different ones are drawn"), Seen.Num() > 5);

	FAffixChangeScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const int32 Cell = Scene.Bag()->AddItem(Item);
	Scene.Bag()->AddMaterial(Crystal, 1);
	const FCataclysmItem Before = *Scene.Bag()->ItemAt(Cell);
	const int32 DayBefore = Scene.Run->Day();
	const int64 GoldBefore = Scene.State->GetOwnGold();
	const FName Expected = UCataclysmForge::AffixShiftOf(
		Before, 0, UCataclysmForge::AffixCraftSeed(Before, UCataclysmForge::ShiftedAffixSalt, 0, Scene.Run->WalkSeedMask, DayBefore),
		Affixes, Bases, 1, 1, 1000000).ToRow;
	FCataclysmForgeAffixChange Done;
	FString Message;
	const ECataclysmForgeResult Result =
		UCataclysmForgeCraft::ShiftAffix(Scene.World, FCataclysmForgeTarget::Carried(Cell), 0, false, Done, Message);
	const FCataclysmItem* After = Scene.Bag()->ItemAt(Cell);
	TestEqual(TEXT("the shift is done"), static_cast<int32>(Result), static_cast<int32>(ECataclysmForgeResult::Done));
	if (!TestNotNull(TEXT("the helm is still in its cell"), After) || !TestEqual(TEXT("with 2 affixes"), After->Affixes.Num(), 2))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("SHIFTED: %s to %s, tier %d, roll %.6f, residue %.0f, day %d to %d"),
							*FlatEvasion.ToString(), *After->Affixes[0].Affix.ToString(), After->Affixes[0].Tier,
							After->Affixes[0].Roll, After->Residue, DayBefore, Scene.Run->Day()));
	TestTrue(TEXT("affix 1 is the affix drawn for this item, run and day"), After->Affixes[0].Affix == Expected);
	TestTrue(TEXT("not flat evasion"), After->Affixes[0].Affix != FlatEvasion);
	TestTrue(TEXT("its tier 2 and roll 0.5 kept"), After->Affixes[0].Tier == 2 && After->Affixes[0].Roll == 0.5f);
	TestTrue(TEXT("affix 2 is untouched"), After->Affixes[1].Affix == FlatArmor && After->Affixes[1].Roll == 0.25f);
	TestEqual(TEXT("residue 40 becomes 55"), After->Residue, 55.0f, 0.001f);
	TestEqual(TEXT("the crystal is used"), Scene.Bag()->CountOfMaterial(Crystal), 0);
	TestEqual(TEXT("a day passed"), Scene.Run->Day(), DayBefore + 1);
	TestEqual(TEXT("450 gold was paid"), GoldBefore - Scene.State->GetOwnGold(), static_cast<int64>(450));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// FC4. The screen: a shift for each affix, the add row opening the list of what the piece's slot can take, an affix
// chosen from it and added at tier 1 by the confirm, no add row on a piece holding four affixes, and the reason when
// nothing learned fits. Its tier chooser went with crafting slice 3 (issue #2919), and its name with it:
// "...ChoosesAnAffixAndTierToAdd" until then; its Previous and Next steps with the forge's mock comparison of
// 2026-12-18, which made the add row one row that opens a list (`CataclysmForgeMockMatchTests.cpp` tests the list).
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeAffixChangeScreenTest,
	"Cataclysm.ForgeAffixChange.TheScreenShiftsEachAffixAndChoosesALearnedAffixToAdd",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeAffixChangeScreenTest::RunTest(const FString&)
{
	using namespace CataclysmForgeAffixChangeTest;
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	FCataclysmItem Full = Helm();
	Full.Affixes.Add(MakeAffix(TEXT("Stat_Flat_maximum_health"), 1, 0.5f));
	Full.Affixes.Add(MakeAffix(TEXT("Stat_Flat_retaliation"), 1, 0.5f));
	const TArray<FName> FullAddable = UCataclysmForge::AddableAffixesFor(Full, Affixes, Bases);
	TestEqual(TEXT("a full piece: a shift for each of its four, no chooser"),
			  Labels(UCataclysmForgeLayout::ShiftActionsFor(Full))
				  + Labels(UCataclysmForgeLayout::AddAffixActionsFor(Full, FullAddable, 0, Affixes)),
			  FString::Printf(TEXT("Shift: %s | Shift: %s | Shift: %s | Shift: %s"),
							  *UCataclysmForgeLayout::AffixWordsFor(Full, 0), *UCataclysmForgeLayout::AffixWordsFor(Full, 1),
							  *UCataclysmForgeLayout::AffixWordsFor(Full, 2), *UCataclysmForgeLayout::AffixWordsFor(Full, 3)));
	TestEqual(TEXT("and the detail says why"), UCataclysmForgeLayout::AddAffixDetailFor(Full, FullAddable, 0, Affixes),
			  FString(TEXT("No affix can be added: that piece holds four affixes.")));

	FAffixChangeScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const int32 Cell = Scene.Bag()->AddItem(Helm());
	Scene.Bag()->AddMaterial(Fragments, 1);
	// THE HELM'S TWO SHIFTS, each naming its affix in the card's words (crafting screen slice 2b).
	const FString Shifts = FString::Printf(TEXT("Shift: %s | Shift: %s"), *UCataclysmForgeLayout::AffixWordsFor(Helm(), 0),
										   *UCataclysmForgeLayout::AffixWordsFor(Helm(), 1));
	UCataclysmForgeWidget* Screen = NewObject<UCataclysmForgeWidget>();
	if (!TestNotNull(TEXT("set-up: the screen was made"), Screen))
	{
		return false;
	}
	Screen->SetWorldContextForTests(Scene.World);
	Screen->RefreshDisplay();
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));
	AddInfo(FString::Printf(TEXT("NOTHING LEARNED: %s; detail: %s"), *Labels(Screen->AffixChangeActionsShown()),
							*Screen->DetailText()));
	const FString AddRow = UCataclysmForgeLayout::AddAffixRowLabel(FString(), 1);
	TestEqual(TEXT("CONTROL: nothing learned, the helm's shifts and the add row"), Labels(Screen->AffixChangeActionsShown()),
			  Shifts + TEXT(" | ") + AddRow);
	TestTrue(TEXT("and the detail says why"),
			 Screen->DetailText().Contains(
				 TEXT("No affix you have learned fits that piece. Dismantling a piece teaches the affixes on it.")));
	Screen->ClickAddAffixRowForTests();
	TestFalse(TEXT("its press opens no list"), Screen->IsAddAffixListOpen());
	TestEqual(TEXT("and says why"), Screen->MessageText(), UCataclysmForgeLayout::AddAffixNothingLearnedText());

	// THREE OF THE HELM'S 23 LEARNED, two at tiers above 1, which change nothing: each is added at tier 1 (#2919).
	Scene.State->SetOwnLearnedAffixTiers({{FName(TEXT("Stat_Flat_maximum_health")), 1},
										  {FName(TEXT("Stat_Increased_maximum_health")), 4},
										  {FName(TEXT("Stat_Flat_energy_shield_regeneration")), 7}});
	Screen->RefreshDisplay();
	AddInfo(FString::Printf(TEXT("CHANGE BUTTONS: %s; detail: %s"), *Labels(Screen->AffixChangeActionsShown()),
							*Screen->DetailText()));
	TestEqual(TEXT("the helm's shifts and its one add row, naming no affix yet"), Labels(Screen->AffixChangeActionsShown()),
			  Shifts + TEXT(" | ") + AddRow);
	TestFalse(TEXT("the detail no longer names an affix to add"), Screen->DetailText().Contains(TEXT("Affix to add")));

	Screen->ClickAddAffixRowForTests();
	TestTrue(TEXT("the add row's press opens the list"), Screen->IsAddAffixListOpen());
	int32 Choosable = 0;
	for (const FCataclysmAddAffixChoice& Each : Screen->AddAffixChoicesShown())
	{
		Choosable += Each.bChoosable ? 1 : 0;
	}
	TestEqual(TEXT("the three learned are choosable in it"), Choosable, 3);
	TestFalse(TEXT("and nothing waits on the confirm"), Screen->IsConfirmWaiting());

	const FName Regeneration(TEXT("Stat_Flat_energy_shield_regeneration"));
	Screen->ClickActionForTests(UCataclysmForgeLayout::AddAffixChoiceButtonNameFor(Regeneration));
	TestFalse(TEXT("choosing closes the list"), Screen->IsAddAffixListOpen());
	TestEqual(TEXT("the add row names it"), Labels(Screen->AffixChangeActionsShown()),
			  Shifts + TEXT(" | ") + UCataclysmForgeLayout::AddAffixRowLabel(TEXT("Flat energy shield regeneration"), 1));
	TestTrue(TEXT("and the choice is its first press, which asks"),
			 Screen->MessageText().StartsWith(TEXT("Press again to add Flat energy shield regeneration at tier 1 as affix 3")));
	TestEqual(TEXT("and changes nothing"), Scene.Bag()->ItemAt(Cell)->Affixes.Num(), 2);
	Screen->ConfirmForTests();
	AddInfo(FString::Printf(TEXT("SCREEN ADDED: %s"), *Screen->MessageText()));
	const FCataclysmItem* After = Scene.Bag()->ItemAt(Cell);
	TestTrue(TEXT("the second press adds it"),
			 After != nullptr && After->Affixes.Num() == 3
				 && After->Affixes[2].Affix == FName(TEXT("Stat_Flat_energy_shield_regeneration"))
				 && After->Affixes[2].Tier == 1);
	TestTrue(TEXT("and says so"), Screen->MessageText().StartsWith(
									  TEXT("Added Flat energy shield regeneration at tier 1 as affix 3; the piece is Superb now.")));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// FC5. A worn piece: an addition that stays below the Consumption Threshold is done at once; a shift that would cross
// it asks, changes nothing, and marks the character only when confirmed.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeAffixChangeThresholdTest,
	"Cataclysm.ForgeAffixChange.AWornAffixChangeThatWouldCrossTheThresholdAsksAndMarksOnlyWhenConfirmed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeAffixChangeThresholdTest::RunTest(const FString&)
{
	using namespace CataclysmForgeAffixChangeTest;
	FAffixChangeScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const float Threshold =
		UCataclysmEquipmentComponent::ConsumptionThresholdFor(ACataclysmGameMode::DifficultyTierIn(Scene.World));
	// A HELM WORN 10 BELOW THE THRESHOLD: a tier 1 addition's 5 stays below it, then a shift's 15 crosses it.
	const ECataclysmGearSlot Head = Wear(Scene, Helm(Threshold - 10.0f - Scene.Worn()->WornResidue()));
	if (!TestTrue(TEXT("set-up: the helm is worn"), Scene.Worn()->EquippedAt(Head) != nullptr))
	{
		return false;
	}
	Scene.Bag()->AddMaterial(Fragments, 1);
	Scene.Bag()->AddMaterial(Crystal, 1);
	Scene.State->SetOwnLearnedAffixTiers({{Retaliation, 1}}); // Learned, which the addition needs (#2919).

	FCataclysmForgeAffixChange Done;
	FString Message;
	const ECataclysmForgeResult Below = UCataclysmForgeCraft::AddAffix(Scene.World, FCataclysmForgeTarget::Worn(Head),
																	   Retaliation, false, Done, Message);
	TestEqual(TEXT("CONTROL: a tier 1 addition that stays below is done at once"), static_cast<int32>(Below),
			  static_cast<int32>(ECataclysmForgeResult::Done));
	TestFalse(TEXT("CONTROL: and does not mark the character"), Scene.State->IsMarkedByConsumption());

	const int32 DayBefore = Scene.Run->Day();
	const FName RowBefore = Scene.Worn()->EquippedAt(Head)->Affixes[0].Affix;
	const ECataclysmForgeResult Asked =
		UCataclysmForgeCraft::ShiftAffix(Scene.World, FCataclysmForgeTarget::Worn(Head), 0, false, Done, Message);
	TestEqual(TEXT("shifting affix 1 asks first"), static_cast<int32>(Asked),
			  static_cast<int32>(ECataclysmForgeResult::AsksAboutTheThreshold));
	TestTrue(TEXT("saying what the craft is and naming the threshold"),
			 Message.StartsWith(TEXT("Shifting an affix of ")) && Message.Contains(TEXT("Consumption Threshold")));
	TestTrue(TEXT("asking changes nothing: affix 1 is as it was"), Scene.Worn()->EquippedAt(Head)->Affixes[0].Affix == RowBefore);
	TestEqual(TEXT("nor the crystal"), Scene.Bag()->CountOfMaterial(Crystal), 1);
	TestEqual(TEXT("nor the day"), Scene.Run->Day(), DayBefore);
	TestFalse(TEXT("nor marks the character"), Scene.State->IsMarkedByConsumption());

	const ECataclysmForgeResult Confirmed =
		UCataclysmForgeCraft::ShiftAffix(Scene.World, FCataclysmForgeTarget::Worn(Head), 0, true, Done, Message);
	AddInfo(FString::Printf(TEXT("CHANGE THRESHOLD: %.0f; worn %.0f after; confirmed %d, marked %s"), Threshold,
							Scene.Worn()->WornResidue(), static_cast<int32>(Confirmed),
							Scene.State->IsMarkedByConsumption() ? TEXT("yes") : TEXT("no")));
	TestEqual(TEXT("confirmed, it is done"), static_cast<int32>(Confirmed), static_cast<int32>(ECataclysmForgeResult::Done));
	TestTrue(TEXT("affix 1 is another affix"), Scene.Worn()->EquippedAt(Head)->Affixes[0].Affix != RowBefore);
	TestTrue(TEXT("the Worn Residue is past the threshold"), Scene.Worn()->WornResidue() >= Threshold);
	TestTrue(TEXT("the character is marked"), Scene.State->IsMarkedByConsumption());
	TestTrue(TEXT("and the build its double wears is held"), Scene.State->HoldsConsumptionBuild());
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// FC6. A Legendary made before 4+4 loads, keeps its rarity, and the forge offers it a free affix place.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeAffixChangeOldLegendaryTest,
	"Cataclysm.ForgeAffixChange.ALegendaryMadeBeforeFourPlusFourLoadsKeepsItsRarityAndIsOfferedAFourthAffix",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE OWNER'S SAVES ARE KEPT AND NO SAVE VERSION MOVES (option D1 (b), ruled 2026-12-09). Until 4+4 a Legendary held
 * three affixes and one enchantment between four slots. A character record carrying such a helm is written to JSON and
 * read back as a load reads it: the helm comes back with its three affixes and its enchantment, it is still a Legendary
 * because from the first enchantment the enchantment count decides, and the forge offers it a fourth affix -- the plan
 * possible and the piece still Legendary after it, the screen's chooser shown with its add button, and the detail naming
 * the affix rather than refusing. Prints "OLD LEGENDARY".
 */
bool FCataclysmForgeAffixChangeOldLegendaryTest::RunTest(const FString&)
{
	using namespace CataclysmForgeAffixChangeTest;
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("set-up: the affix table loads"), Affixes) || !TestNotNull(TEXT("and the base table"), Bases))
	{
		return false;
	}

	FCataclysmItem Old = Helm();
	Old.Affixes.Add(MakeAffix(TEXT("Stat_Flat_maximum_health"), 1, 0.5f));
	FCataclysmRolledEnchantment Pair;
	Pair.Positive = FName(TEXT("Positive_Gain_10_30_increased_health"));
	Pair.Negative = FName(TEXT("Negative_You_have_no_armor"));
	Pair.PositiveRoll = 0.5f;
	Pair.NegativeRoll = 0.5f;
	Old.Enchantments = {Pair};
	Old.EnchantmentCount = 1;

	UCataclysmCharacterSave* Written = NewObject<UCataclysmCharacterSave>();
	Written->SchemaVersion = UCataclysmCharacterSave::SchemaVersionNow;
	Written->CharacterId = FGuid(0x0D1A4E5B, 0x7F4D2E9A, 0x3C6F81D2, 0x4E7B0344);
	Written->CharacterName = TEXT("Old Legendary");
	FCataclysmCarriedSlot Slot;
	Slot.Item = Old;
	Written->CarriedSlots.Add(Slot);
	FString Json;
	FString Error;
	if (!TestTrue(TEXT("set-up: the record converts to JSON"), FCataclysmSaveStorage::ToJson(Written, Json, Error)))
	{
		AddError(Error);
		return false;
	}
	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	const UCataclysmCharacterSave* Read = Cast<UCataclysmCharacterSave>(FCataclysmSaveStorage::FromJson(
		Json, UCataclysmCharacterSave::StaticClass(), GetTransientPackage(), Result, Message));
	if (!TestNotNull(TEXT("the record loads"), Read) || !TestEqual(TEXT("with its one slot"), Read->CarriedSlots.Num(), 1))
	{
		AddError(FString::Printf(TEXT("%s -- %s"), FCataclysmSaveStorage::Describe(Result), *Message));
		return false;
	}
	const FCataclysmItem& Loaded = Read->CarriedSlots[0].Item;
	TestEqual(TEXT("three affixes came back"), Loaded.Affixes.Num(), 3);
	TestTrue(TEXT("and the enchantment, its count agreeing"),
			 Loaded.EnchantmentCount == 1 && Loaded.Enchantments.Num() == 1
				 && Loaded.Enchantments[0].Positive == Pair.Positive && Loaded.Enchantments[0].Negative == Pair.Negative);

	ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
	TestTrue(TEXT("it keeps its rarity: a Legendary"),
			 UCataclysmItemModifiers::RarityOfItem(Loaded, Rarity) && Rarity == ECataclysmRarity::Legendary);

	const FCataclysmForgeAffixChange Plan =
		UCataclysmForge::DeterministicAffixOf(Loaded, Retaliation, 1, Affixes, Bases, 1, 1, 1000000, /*KnownTier=*/1);
	TestTrue(FString::Printf(TEXT("the forge can add its fourth affix ('%s')"), *Plan.Refusal), Plan.bPossible);
	TestEqual(TEXT("as affix 4"), Plan.Affix, 3);
	TestTrue(TEXT("and it stays Legendary"), Plan.ToRarity == ECataclysmRarity::Legendary);

	const TArray<FName> Addable = UCataclysmForge::AddableAffixesFor(Loaded, Affixes, Bases);
	const int32 Chosen = Addable.IndexOfByKey(Retaliation);
	TestTrue(TEXT("flat retaliation is among what it can take"), Chosen != INDEX_NONE);
	const TArray<FCataclysmForgeAffixChangeAction> Offered =
		UCataclysmForgeLayout::AddAffixActionsFor(Loaded, Addable, FMath::Max(Chosen, 0), Affixes);
	TestTrue(TEXT("the screen shows the chooser with its add button"),
			 Offered.ContainsByPredicate([](const FCataclysmForgeAffixChangeAction& Each)
				 { return Each.ButtonName == UCataclysmForgeLayout::AddAffixButtonName(); }));
	const FString Detail = UCataclysmForgeLayout::AddAffixDetailFor(Loaded, Addable, FMath::Max(Chosen, 0), Affixes);
	TestFalse(TEXT("and the detail does not refuse it"), Detail.StartsWith(TEXT("No affix can be added")));
	AddInfo(FString::Printf(TEXT("OLD LEGENDARY: %d affixes, %d enchantment, rarity %d; add plan %s to rarity %d; %d "
								 "screen actions; detail '%s'"),
							Loaded.Affixes.Num(), Loaded.EnchantmentCount, static_cast<int32>(Rarity),
							Plan.bPossible ? TEXT("possible") : TEXT("refused"), static_cast<int32>(Plan.ToRarity),
							Offered.Num(), *Detail));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
