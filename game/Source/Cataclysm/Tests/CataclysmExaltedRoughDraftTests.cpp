// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmForgeLayout.h"
#include "Interface/CataclysmItemTooltip.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmMerchant.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmEmpireTree.h"
#include "Player/CataclysmForgeCraft.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Tests/CataclysmSaveFixtures.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/Package.h"

/**
 * EXALTED ITEMS AND ROUGH DRAFT'S AFFIX IN A SLOT OF ITS OWN. Empire tree slices 6 and 7, 2026-12-17: the owner's texts of
 * Flawless Production ("+1% chance per point for a crafted item to become Exalted(all rolls to +50 of their max
 * values)"), Residue Mastery ("Every 500 total CR on your equipment grants a permanent +0.5% Exalted chance (Cap 20%)")
 * and Rough Draft ("+2% chance per point for a crafted item to roll one additional affix. (This is a 5th affix and
 * cannot be modified)"), and the coordinating session's rulings of the same day:
 *   - an Exalted affix is worth its tier's maximum times 1.5, a fixed figure ("50% above max", the owner's choice);
 *   - Exalted is one flag on the item, and Reroll and Perfect are refused on an Exalted piece with words saying why;
 *   - Residue Mastery reads the residue worn as the craft begins;
 *   - any crafted piece can gain the Rough Draft affix, in its own slot, however many of the four are filled;
 *   - its tier is the best a drop can roll for the run;
 *   - Imprint accepts a piece with it as it accepts one with four, and the merchant pays 100 a tier for it.
 *
 * WRITTEN BEFORE A BUILD.
 */
namespace CataclysmExaltedRoughDraftTest
{
	/** The three nodes' ids in `docs/Empire_Development_Tree_Final.json`, and their full points. */
	const FName FlawlessProduction(TEXT("basic_0000005g"));	// 25 points
	const FName ResidueMastery(TEXT("basic_arts_t4g"));		// 10
	const FName RoughDraft(TEXT("basic_arts_t1d"));			// 8

	/** Rows of `game/Data/Affixes.csv` a helm can carry, each of its own stat group. */
	const TCHAR* const FlatArmor = TEXT("Stat_Flat_armor");					// prefix
	const TCHAR* const MaximumHealth = TEXT("Stat_Flat_maximum_health");	// prefix
	const TCHAR* const Retaliation = TEXT("Stat_Flat_retaliation");			// suffix
	const TCHAR* const Agility = TEXT("Stat_Increased_agility");			// suffix
	const TCHAR* const EnergyShield = TEXT("Stat_Flat_maximum_energy_shield");	// prefix, the Rough Draft affix here

	constexpr int32 TestMask = 2741;
	constexpr int32 TestDay = 5;

	FCataclysmRolledAffix Affix(const TCHAR* Row, int32 Tier, float Roll)
	{
		FCataclysmRolledAffix Out;
		Out.Affix = FName(Row);
		Out.Tier = Tier;
		Out.Roll = Roll;
		return Out;
	}

	/** A helm at `Level` carrying 100 residue and these affixes, with the kill count that picks its draws. */
	FCataclysmItem Helm(int32 Kills, TArray<FCataclysmRolledAffix> Affixes, int32 Level = 2)
	{
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Head_Helm"));
		Item.GearLevel = Level;
		Item.Residue = 100.0f;
		Item.Kills = Kills;
		Item.Affixes = MoveTemp(Affixes);
		return Item;
	}

	/** A Masterful helm: four affixes of four stat groups, no enchantment. */
	FCataclysmItem FourAffixHelm(int32 Level = 2)
	{
		return Helm(3, {Affix(FlatArmor, 3, 0.4f), Affix(MaximumHealth, 3, 0.4f), Affix(Retaliation, 3, 0.4f),
						Affix(Agility, 3, 0.4f)},
					Level);
	}

	const FCataclysmAffixRow* RowOf(const UDataTable* AffixTable, const TCHAR* Row)
	{
		return AffixTable != nullptr ? AffixTable->FindRow<FCataclysmAffixRow>(FName(Row), TEXT("ExaltedTest"), false)
									 : nullptr;
	}

	/** The sum of the modifiers the item gives `Stat`; 0 when it gives none. */
	float SumOn(const FCataclysmItem& Item, FName Stat, const UDataTable* BaseTable, const UDataTable* AffixTable)
	{
		const TMap<FName, TArray<FCataclysmStatModifier>> Modifiers =
			UCataclysmItemModifiers::ModifiersFor(Item, BaseTable, AffixTable);
		float Sum = 0.0f;
		if (const TArray<FCataclysmStatModifier>* Found = Modifiers.Find(Stat))
		{
			for (const FCataclysmStatModifier& Each : *Found)
			{
				Sum += Each.Value;
			}
		}
		return Sum;
	}

	int32 RarityNumberOf(const FCataclysmItem& Item)
	{
		ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
		return UCataclysmItemModifiers::RarityOfItem(Item, Rarity) ? static_cast<int32>(Rarity) : -1;
	}
}

#define CATACLYSM_EXALTED_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// --------------------------------------------------------------------------------------------------------------------
// E1. An Exalted affix is its tier's maximum times 1.5, rounded once with a half going up, whatever its roll.
// --------------------------------------------------------------------------------------------------------------------
/**
 * Flat armor at tier 5 (50 to 59 at +0): rolled 0 it is 50 and rolled 1 it is 59; Exalted it is 89 (59 x 1.5 is 88.5,
 * the half going up) at either roll. Two-handed its maximum is 118 and Exalted 177; at +10 its maximum is 148 (59 x 2.5
 * is 147.5) and Exalted 222. A hybrid's half (Flat armor at hybrid tier 7, read at tier 5) is 89 Exalted. On a +0 helm
 * the stat sum gives 89 armor Exalted and the roll's 53 when not. Prints "EXALTED VALUE".
 */
CATACLYSM_EXALTED_TEST(FCataclysmExaltedValueTest,
	"Cataclysm.ExaltedRoughDraft.AnExaltedAffixIsItsTiersMaximumTimesOneAndAHalfWhateverItsRoll")
{
	using namespace CataclysmExaltedRoughDraftTest;
	const UDataTable* AffixTable = UCataclysmDropRoll::LoadAffixTable();
	const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
	const FCataclysmAffixRow* Armor = RowOf(AffixTable, FlatArmor);
	if (!TestTrue(TEXT("set-up: the affix and base tables, and Flat armor"), AffixTable && BaseTable && Armor))
	{
		return false;
	}
	int32 Low = 0;
	int32 High = 0;
	UCataclysmItemValues::AffixRangeAt(*Armor, 5, 0, false, Low, High);
	const float AtNought = UCataclysmItemValues::AffixValue(*Armor, 5, 0.0f, 0, false);
	const float AtOne = UCataclysmItemValues::AffixValue(*Armor, 5, 1.0f, 0, false);
	const float ExaltedAtNought = UCataclysmItemValues::AffixValue(*Armor, 5, 0.0f, 0, false, true);
	const float ExaltedAtOne = UCataclysmItemValues::AffixValue(*Armor, 5, 1.0f, 0, false, true);
	const float TwoHanded = UCataclysmItemValues::AffixValue(*Armor, 5, 0.3f, 0, true, true);
	const float AtTen = UCataclysmItemValues::AffixValue(*Armor, 5, 0.3f, 10, false, true);
	const float HybridHalf = UCataclysmItemValues::HybridHalfValue(*Armor, 7, 0.3f, 0, false, true);

	const FCataclysmItem Plain = Helm(3, {Affix(FlatArmor, 5, 0.3f)}, 0);
	FCataclysmItem Exalted = Plain;
	Exalted.bExalted = true;
	const FName ArmorStat(*Armor->Stat);
	const float PlainSum = SumOn(Plain, ArmorStat, BaseTable, AffixTable);
	const float ExaltedSum = SumOn(Exalted, ArmorStat, BaseTable, AffixTable);
	// THE HELM BASE GIVES ARMOR OF ITS OWN, with no affix on it, so the affix's share is the sum less the bare helm's.
	// The first run of this test expected the whole sum to be the affix and read 169 and 133: 80 of each is the base.
	FCataclysmItem BareExalted = Helm(3, {}, 0);
	BareExalted.bExalted = true;
	const float BareSum = SumOn(Helm(3, {}, 0), ArmorStat, BaseTable, AffixTable);
	const float BareExaltedSum = SumOn(BareExalted, ArmorStat, BaseTable, AffixTable);
	AddInfo(FString::Printf(TEXT("EXALTED VALUE: Flat armor tier 5 is %d to %d; rolled 0 %.0f, rolled 1 %.0f; Exalted "
								 "%.0f and %.0f; two-handed %.0f; +10 %.0f; a hybrid's half %.0f; the helm's sum %.0f, "
								 "Exalted %.0f; the bare helm %.0f, Exalted %.0f"),
							Low, High, AtNought, AtOne, ExaltedAtNought, ExaltedAtOne, TwoHanded, AtTen, HybridHalf,
							PlainSum, ExaltedSum, BareSum, BareExaltedSum));

	TestTrue(TEXT("set-up: the tier 5 range is 50 to 59"), Low == 50 && High == 59);
	TestEqual(TEXT("CONTROL: rolled 0, the floor"), AtNought, 50.0f);
	TestEqual(TEXT("CONTROL: rolled 1, the maximum"), AtOne, 59.0f);
	TestEqual(TEXT("**Exalted: 59 x 1.5 = 88.5, a half going up, 89**"), ExaltedAtNought, 89.0f);
	TestEqual(TEXT("**the roll does not move it**"), ExaltedAtOne, 89.0f);
	TestEqual(TEXT("**two-handed: 118 x 1.5 = 177**"), TwoHanded, 177.0f);
	TestEqual(TEXT("**at +10: 148 x 1.5 = 222**"), AtTen, 222.0f);
	TestEqual(TEXT("**a hybrid's half, read at tier 5: 89**"), HybridHalf, 89.0f);
	TestTrue(TEXT("set-up: the bare helm gives armor of its own"), BareSum > 0.0f);
	TestEqual(TEXT("CONTROL: Exalted does not touch the base's own armor"), BareExaltedSum, BareSum);
	TestEqual(TEXT("**the stat sum reads it: 89 armor above the bare helm**"), ExaltedSum - BareSum, 89.0f);
	TestEqual(TEXT("CONTROL: not Exalted, the roll's 53 above the bare helm"), PlainSum - BareSum, 53.0f);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// E2. The tree gives Flawless Production, Residue Mastery and Rough Draft their figures.
// --------------------------------------------------------------------------------------------------------------------
/**
 * Through the generated tables, at full points: Flawless Production 1% a point, 0.25; Residue Mastery 0.5% a point for
 * each 500 residue worn, 0.05 a step, its own cap 0.20; Rough Draft 2% a point, 0.16. Residue Mastery's share: 499
 * residue 0, 500 0.05, 1,999 0.15, 2,000 0.20, 100,000 still 0.20; at one point 500 gives 0.005 and 50,000 the cap.
 * CONTROL: none held gives nought, whatever the residue. Prints "EXALTED TREE".
 */
CATACLYSM_EXALTED_TEST(FCataclysmExaltedTreeTest,
	"Cataclysm.ExaltedRoughDraft.TheTreeGivesFlawlessProductionResidueMasteryAndRoughDraftTheirFigures")
{
	using namespace CataclysmExaltedRoughDraftTest;
	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	const UDataTable* Effects = UCataclysmEmpireTree::LoadEffectTable();
	if (!TestTrue(TEXT("set-up: the node and effect tables"), Nodes && Effects))
	{
		return false;
	}
	auto With = [&](TArray<TPair<FName, int32>> Held)
	{
		FCataclysmPassiveAllocation Tree;
		for (const TPair<FName, int32>& Node : Held)
		{
			Tree.Add(Node.Key, Node.Value);
		}
		return UCataclysmEmpireTree::PlayerBonusesFor(Nodes, Effects, Tree);
	};
	const FCataclysmEmpireTreePlayerBonuses All = With({{FlawlessProduction, 25}, {ResidueMastery, 10}, {RoughDraft, 8}});
	const FCataclysmEmpireTreePlayerBonuses One = With({{ResidueMastery, 1}});
	const FCataclysmEmpireTreePlayerBonuses None = With({});
	auto Share = [](const FCataclysmEmpireTreePlayerBonuses& Bonuses, float Residue)
	{
		return UCataclysmEmpireTree::ExaltedChanceFromResidueFor(Bonuses, Residue);
	};
	AddInfo(FString::Printf(TEXT("EXALTED TREE: all held: exalted %.3f, a step %.3f, cap %.2f, added %.3f; residue 499 "
								 "%.3f, 500 %.3f, 1999 %.3f, 2000 %.3f, 100000 %.3f; one point: 500 %.4f, 50000 %.3f; none "
								 "held: %.2f %.2f %.2f %.3f"),
							All.ExaltedChance, All.ExaltedChancePerResidueStep, All.ExaltedResidueCap,
							All.AffixAddedChance, Share(All, 499.0f), Share(All, 500.0f), Share(All, 1999.0f),
							Share(All, 2000.0f), Share(All, 100000.0f), Share(One, 500.0f), Share(One, 50000.0f),
							None.ExaltedChance, None.ExaltedChancePerResidueStep, None.AffixAddedChance,
							Share(None, 100000.0f)));

	TestEqual(TEXT("**Flawless Production: 1% a point, 25%**"), All.ExaltedChance, 0.25f, 0.0001f);
	TestEqual(TEXT("**Residue Mastery: 0.5% a point a step, 5% at 10 points**"), All.ExaltedChancePerResidueStep, 0.05f,
			  0.0001f);
	TestEqual(TEXT("**its own cap, 20%**"), All.ExaltedResidueCap, 0.20f, 0.0001f);
	TestEqual(TEXT("**Rough Draft: 2% a point, 16%**"), All.AffixAddedChance, 0.16f, 0.0001f);
	TestEqual(TEXT("**499 residue: no whole step**"), Share(All, 499.0f), 0.0f);
	TestEqual(TEXT("**500: one step**"), Share(All, 500.0f), 0.05f, 0.0001f);
	TestEqual(TEXT("1,999: three steps"), Share(All, 1999.0f), 0.15f, 0.0001f);
	TestEqual(TEXT("**2,000: four steps, the cap**"), Share(All, 2000.0f), 0.20f, 0.0001f);
	TestEqual(TEXT("**100,000: held at the cap**"), Share(All, 100000.0f), 0.20f, 0.0001f);
	TestEqual(TEXT("one point: 500 gives 0.5%"), Share(One, 500.0f), 0.005f, 0.00001f);
	TestEqual(TEXT("one point: 50,000 reaches the cap"), Share(One, 50000.0f), 0.20f, 0.0001f);
	TestTrue(TEXT("CONTROL: none held gives nothing"),
			 None.ExaltedChance == 0.0f && None.ExaltedChancePerResidueStep == 0.0f && None.AffixAddedChance == 0.0f
				 && Share(None, 100000.0f) == 0.0f);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// E3. A craft's Exalted draw makes a piece Exalted; Quality Materials leaves an Exalted piece alone.
// --------------------------------------------------------------------------------------------------------------------
/**
 * At 100% a helm becomes Exalted and the words say so; an Exalted helm stays Exalted and the draw does nothing. At 25%,
 * over 2,000 days of one item, it lands on 20% to 30% of them. Quality Materials at 100% on an Exalted helm makes no roll
 * its best, and on the same helm not Exalted it does. CONTROL: at 0% nothing is Exalted. Prints "EXALTED DRAW".
 */
CATACLYSM_EXALTED_TEST(FCataclysmExaltedDrawTest,
	"Cataclysm.ExaltedRoughDraft.ACraftsExaltedDrawMakesAPieceExaltedAndQualityMaterialsLeavesAnExaltedPieceAlone")
{
	using namespace CataclysmExaltedRoughDraftTest;
	const UDataTable* AffixTable = UCataclysmDropRoll::LoadAffixTable();
	const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestTrue(TEXT("set-up: the affix and base tables"), AffixTable && BaseTable))
	{
		return false;
	}
	auto Apply = [&](const FCataclysmItem& Before, const FCataclysmForgeAffixNodes& With, FCataclysmItem& OutChanged,
					 int32 Day = TestDay)
	{
		OutChanged = Before;
		return UCataclysmForge::AffixNodesOn(OutChanged, Before, With, TestMask, Day, AffixTable, BaseTable, 1);
	};
	FCataclysmForgeAffixNodes Always;
	Always.ExaltedChance = 1.0f;
	const FCataclysmItem Plain = Helm(3, {Affix(FlatArmor, 3, 0.4f)});
	FCataclysmItem Made;
	const FCataclysmForgeAffixNodesDone MadeDone = Apply(Plain, Always, Made);
	const FString Words = UCataclysmForge::AffixNodesDoneText(MadeDone, AffixTable);
	FCataclysmItem AlreadyBefore = Plain;
	AlreadyBefore.bExalted = true;
	FCataclysmItem Already;
	const FCataclysmForgeAffixNodesDone AlreadyDone = Apply(AlreadyBefore, Always, Already);
	FCataclysmItem Never;
	const FCataclysmForgeAffixNodesDone NeverDone = Apply(Plain, FCataclysmForgeAffixNodes(), Never);

	FCataclysmForgeAffixNodes Quarter;
	Quarter.ExaltedChance = 0.25f;
	int32 Landed = 0;
	constexpr int32 Days = 2000;
	for (int32 Day = 1; Day <= Days; ++Day)
	{
		FCataclysmItem Changed;
		Landed += Apply(Plain, Quarter, Changed, Day).bExalted ? 1 : 0;
	}

	FCataclysmForgeAffixNodes Materials;
	Materials.RollMaxedChance = 1.0f;
	FCataclysmItem ExaltedMaterials;
	const FCataclysmForgeAffixNodesDone ExaltedMaterialsDone = Apply(AlreadyBefore, Materials, ExaltedMaterials);
	FCataclysmItem PlainMaterials;
	const FCataclysmForgeAffixNodesDone PlainMaterialsDone = Apply(Plain, Materials, PlainMaterials);
	AddInfo(FString::Printf(TEXT("EXALTED DRAW: at 100%%: %s, \"%s\"; already Exalted: drew %s, still %s; at 25%%: %d of "
								 "%d days; Quality Materials on an Exalted helm: made best %d, roll %.2f; not Exalted: "
								 "made best %d, roll %.2f; at 0%%: %s"),
							Made.bExalted ? TEXT("Exalted") : TEXT("not"), *Words,
							AlreadyDone.bExalted ? TEXT("yes") : TEXT("no"), Already.bExalted ? TEXT("yes") : TEXT("no"),
							Landed, Days, ExaltedMaterialsDone.Maxed, ExaltedMaterials.Affixes[0].Roll,
							PlainMaterialsDone.Maxed, PlainMaterials.Affixes[0].Roll,
							Never.bExalted ? TEXT("Exalted") : TEXT("not")));

	TestTrue(TEXT("**at 100% the helm becomes Exalted**"), Made.bExalted && MadeDone.bExalted);
	TestEqual(TEXT("**and the words say so**"), Words,
			  FString(TEXT("made the piece Exalted, every affix 50% above its maximum")));
	TestTrue(TEXT("an Exalted helm stays Exalted and the draw does nothing"), Already.bExalted && !AlreadyDone.Any());
	TestTrue(TEXT("**at 25%, a quarter of the days within five points**"), Landed >= 400 && Landed <= 600);
	TestTrue(TEXT("**Quality Materials leaves an Exalted helm's roll alone**"),
			 ExaltedMaterialsDone.Maxed == INDEX_NONE && ExaltedMaterials.Affixes[0].Roll == 0.4f);
	TestTrue(TEXT("CONTROL: and makes the same helm's roll its best when it is not Exalted"),
			 PlainMaterialsDone.Maxed == 0 && PlainMaterials.Affixes[0].Roll == 1.0f);
	TestTrue(TEXT("CONTROL: at 0% nothing is Exalted"), !Never.bExalted && !NeverDone.Any());
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// E4. Reroll and Perfect are refused on an Exalted piece with words that say why; Raise Tier is not.
// --------------------------------------------------------------------------------------------------------------------
/**
 * On an Exalted helm with Flat armor at tier 3, rolled 0.4, holding the materials and the gold: a reroll is refused with
 * "An Exalted piece shows every affix at 50% above its maximum; rerolling it would change nothing.", a perfecting with
 * the same words saying "perfecting", and Raise Tier is possible. CONTROL: on the same helm not Exalted all three are
 * possible. Prints "EXALTED CRAFTS".
 */
CATACLYSM_EXALTED_TEST(FCataclysmExaltedCraftsTest,
	"Cataclysm.ExaltedRoughDraft.RerollAndPerfectAreRefusedOnAnExaltedPieceAndRaiseTierIsNot")
{
	using namespace CataclysmExaltedRoughDraftTest;
	const FCataclysmItem Plain = Helm(3, {Affix(FlatArmor, 3, 0.4f)});
	FCataclysmItem Exalted = Plain;
	Exalted.bExalted = true;
	auto Work = [](const FCataclysmItem& Item, ECataclysmForgeAffixCraft Craft)
	{
		return UCataclysmForge::AffixWorkOf(Item, Craft, 0, /*MaterialHeld*/ 5, /*DifficultyTier*/ 1,
											/*GoldHeld*/ 1000000);
	};
	const FCataclysmForgeAffixWork Reroll = Work(Exalted, ECataclysmForgeAffixCraft::RerollValue);
	const FCataclysmForgeAffixWork Perfect = Work(Exalted, ECataclysmForgeAffixCraft::PerfectRoll);
	const FCataclysmForgeAffixWork Raise = Work(Exalted, ECataclysmForgeAffixCraft::UpgradeTier);
	const FCataclysmForgeAffixWork PlainReroll = Work(Plain, ECataclysmForgeAffixCraft::RerollValue);
	const FCataclysmForgeAffixWork PlainPerfect = Work(Plain, ECataclysmForgeAffixCraft::PerfectRoll);
	const FCataclysmForgeAffixWork PlainRaise = Work(Plain, ECataclysmForgeAffixCraft::UpgradeTier);
	AddInfo(FString::Printf(TEXT("EXALTED CRAFTS: reroll \"%s\"; perfect \"%s\"; raise %s \"%s\"; not Exalted: %s %s %s "
								 "\"%s\" \"%s\" \"%s\""),
							*Reroll.Refusal, *Perfect.Refusal, Raise.bPossible ? TEXT("possible") : TEXT("refused"),
							*Raise.Refusal, PlainReroll.bPossible ? TEXT("yes") : TEXT("no"),
							PlainPerfect.bPossible ? TEXT("yes") : TEXT("no"), PlainRaise.bPossible ? TEXT("yes") : TEXT("no"),
							*PlainReroll.Refusal, *PlainPerfect.Refusal, *PlainRaise.Refusal));

	TestFalse(TEXT("**a reroll is refused**"), Reroll.bPossible);
	TestEqual(TEXT("**with words that say why**"), Reroll.Refusal,
			  FString(TEXT("An Exalted piece shows every affix at 50% above its maximum; rerolling it would change "
						   "nothing.")));
	TestFalse(TEXT("**a perfecting is refused**"), Perfect.bPossible);
	TestEqual(TEXT("with its own words"), Perfect.Refusal,
			  FString(TEXT("An Exalted piece shows every affix at 50% above its maximum; perfecting it would change "
						   "nothing.")));
	TestTrue(TEXT("**Raise Tier is still possible**"), Raise.bPossible);
	TestTrue(TEXT("CONTROL: not Exalted, all three are possible"),
			 PlainReroll.bPossible && PlainPerfect.bPossible && PlainRaise.bPossible);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// E5. No craft can change the Rough Draft affix.
// --------------------------------------------------------------------------------------------------------------------
/**
 * A Masterful helm (Flat armor, Flat maximum health, Flat retaliation, Increased agility) with Flat maximum energy shield
 * at tier 2, rolled 0.3, as its Rough Draft affix. The screen's per-affix rows and shift rows name only the four; an
 * affix craft on place 5 is refused ("That piece has no affix 5."); Apprentice Smith and Quality Materials at 100% on a
 * piece whose four are at tier 7 and their best change nothing, the fifth included; the chosen-affix list does not offer
 * the fifth's stat group again. Prints "ROUGH DRAFT UNCHANGED".
 */
CATACLYSM_EXALTED_TEST(FCataclysmRoughDraftUnchangedTest,
	"Cataclysm.ExaltedRoughDraft.NoCraftCanChangeTheRoughDraftAffix")
{
	using namespace CataclysmExaltedRoughDraftTest;
	const UDataTable* AffixTable = UCataclysmDropRoll::LoadAffixTable();
	const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestTrue(TEXT("set-up: the affix and base tables"), AffixTable && BaseTable))
	{
		return false;
	}
	const FCataclysmRolledAffix Fifth = Affix(EnergyShield, 2, 0.3f);
	FCataclysmItem Piece = FourAffixHelm();
	Piece.RoughDraftAffix = Fifth;

	bool bActionsNameOnlyTheFour = true;
	for (const FCataclysmForgeAffixAction& Action : UCataclysmForgeLayout::AffixActionsFor(Piece))
	{
		bActionsNameOnlyTheFour &= Action.Affix >= 0 && Action.Affix < 4;
	}
	for (const FCataclysmForgeAffixChangeAction& Action : UCataclysmForgeLayout::ShiftActionsFor(Piece))
	{
		bActionsNameOnlyTheFour &= Action.Affix >= 0 && Action.Affix < 4;
	}
	const FCataclysmForgeAffixWork OnTheFifth =
		UCataclysmForge::AffixWorkOf(Piece, ECataclysmForgeAffixCraft::UpgradeTier, 4, 5, 1, 1000000);

	FCataclysmItem Top = Helm(3, {Affix(FlatArmor, 7, 1.0f), Affix(MaximumHealth, 7, 1.0f), Affix(Retaliation, 7, 1.0f),
								  Affix(Agility, 7, 1.0f)});
	Top.RoughDraftAffix = Fifth;
	FCataclysmForgeAffixNodes Both;
	Both.TierRaisedChance = 1.0f;
	Both.RollMaxedChance = 1.0f;
	FCataclysmItem TopAfter = Top;
	const FCataclysmForgeAffixNodesDone TopDone =
		UCataclysmForge::AffixNodesOn(TopAfter, Top, Both, TestMask, TestDay, AffixTable, BaseTable, 1);

	FCataclysmItem Open = Helm(3, {Affix(FlatArmor, 3, 0.4f)});
	Open.RoughDraftAffix = Fifth;
	const TArray<FName> Addable = UCataclysmForge::AddableAffixesFor(Open, AffixTable, BaseTable);
	FCataclysmItem OpenWithout = Open;
	OpenWithout.RoughDraftAffix = FCataclysmRolledAffix();
	const TArray<FName> AddableWithout = UCataclysmForge::AddableAffixesFor(OpenWithout, AffixTable, BaseTable);
	AddInfo(FString::Printf(TEXT("ROUGH DRAFT UNCHANGED: rows name only the four: %s; a craft on place 5: \"%s\"; Smith and "
								 "Materials: raised %d, made best %d, the fifth tier %d roll %.2f; the fifth's row offered "
								 "with it held: %s, without it: %s"),
							bActionsNameOnlyTheFour ? TEXT("yes") : TEXT("no"), *OnTheFifth.Refusal, TopDone.Raised,
							TopDone.Maxed, TopAfter.RoughDraftAffix.Tier, TopAfter.RoughDraftAffix.Roll,
							Addable.Contains(Fifth.Affix) ? TEXT("yes") : TEXT("no"),
							AddableWithout.Contains(Fifth.Affix) ? TEXT("yes") : TEXT("no")));

	TestTrue(TEXT("**the screen's rows name only the four**"), bActionsNameOnlyTheFour);
	TestFalse(TEXT("**an affix craft on place 5 is refused**"), OnTheFifth.bPossible);
	TestEqual(TEXT("as a place the piece does not have"), OnTheFifth.Refusal, FString(TEXT("That piece has no affix 5.")));
	TestTrue(TEXT("**Apprentice Smith and Quality Materials find nothing to change**"),
			 TopDone.Raised == INDEX_NONE && TopDone.Maxed == INDEX_NONE);
	TestTrue(TEXT("**the Rough Draft affix keeps its tier and roll**"),
			 TopAfter.RoughDraftAffix.Affix == Fifth.Affix && TopAfter.RoughDraftAffix.Tier == 2
				 && TopAfter.RoughDraftAffix.Roll == 0.3f);
	TestFalse(TEXT("**the chosen-affix list does not offer its group again**"), Addable.Contains(Fifth.Affix));
	TestTrue(TEXT("CONTROL: without it the list offers that row"), AddableWithout.Contains(Fifth.Affix));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// E6. The Rough Draft affix counts for the stats, the merchant, dismantling and Imprint, and leaves the rarity alone.
// --------------------------------------------------------------------------------------------------------------------
/**
 * A +10 Masterful helm with Flat maximum energy shield at tier 2 in its Rough Draft slot: its stat sum carries the
 * shield at the affix's value, and the same helm without it carries none; the merchant pays 200 more (100 a tier, the
 * owner's ruling); a dismantle teaches it to tier 2, after the four; it stays Masterful and keeps a name; Imprint takes
 * it as it takes the same helm without it ("Imprint does the same thing with a 5 affix item as it does with 4", the
 * owner). Prints "ROUGH DRAFT COUNTS".
 */
CATACLYSM_EXALTED_TEST(FCataclysmRoughDraftCountsTest,
	"Cataclysm.ExaltedRoughDraft.TheRoughDraftAffixCountsForStatsPriceTeachingAndImprint")
{
	using namespace CataclysmExaltedRoughDraftTest;
	const UDataTable* AffixTable = UCataclysmDropRoll::LoadAffixTable();
	const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
	const UDataTable* RarityTable = UCataclysmDropRoll::LoadGearRarityTable();
	const FCataclysmAffixRow* Shield = RowOf(AffixTable, EnergyShield);
	if (!TestTrue(TEXT("set-up: the tables and the shield row"), AffixTable && BaseTable && RarityTable && Shield))
	{
		return false;
	}
	const FCataclysmItem Without = FourAffixHelm(10);
	FCataclysmItem With = Without;
	With.RoughDraftAffix = Affix(EnergyShield, 2, 0.3f);
	const FName ShieldStat(*Shield->Stat);
	const float Expected = UCataclysmItemValues::AffixValue(*Shield, 2, 0.3f, 10, false);
	const float WithStat = SumOn(With, ShieldStat, BaseTable, AffixTable);
	const float WithoutStat = SumOn(Without, ShieldStat, BaseTable, AffixTable);
	const int64 WithPrice = UCataclysmMerchant::SellValueOf(With);
	const int64 WithoutPrice = UCataclysmMerchant::SellValueOf(Without);
	const TArray<FCataclysmAffixTaught> Taught = UCataclysmForge::TaughtByDismantling(With, {});
	const FCataclysmForgeEnchantmentWork Imprint = UCataclysmForge::ImprintOf(With, 5, RarityTable, 1, 1000000000);
	const FCataclysmForgeEnchantmentWork ImprintWithout =
		UCataclysmForge::ImprintOf(Without, 5, RarityTable, 1, 1000000000);
	const FString Name = UCataclysmForge::NameOf(With, BaseTable, AffixTable);
	AddInfo(FString::Printf(TEXT("ROUGH DRAFT COUNTS: shield %.0f (its value %.0f), without %.0f; price %lld, without "
								 "%lld; taught %d, the last %s to %d; rarity %d, without %d; name \"%s\"; Imprint %s \"%s\", "
								 "without %s \"%s\""),
							WithStat, Expected, WithoutStat, WithPrice, WithoutPrice, Taught.Num(),
							Taught.Num() > 0 ? *Taught.Last().Affix.ToString() : TEXT("-"),
							Taught.Num() > 0 ? Taught.Last().ToTier : 0, RarityNumberOf(With), RarityNumberOf(Without),
							*Name, Imprint.bPossible ? TEXT("possible") : TEXT("refused"), *Imprint.Refusal,
							ImprintWithout.bPossible ? TEXT("possible") : TEXT("refused"), *ImprintWithout.Refusal));

	TestTrue(TEXT("set-up: the shield has a value above nought"), Expected > 0.0f);
	TestEqual(TEXT("**the stat sum carries it at its value**"), WithStat, Expected);
	TestEqual(TEXT("CONTROL: without it, no shield"), WithoutStat, 0.0f);
	TestEqual(TEXT("**the merchant pays 100 a tier for it: 200 more**"), WithPrice - WithoutPrice, static_cast<int64>(200));
	TestEqual(TEXT("**a dismantle teaches all five**"), Taught.Num(), 5);
	TestTrue(TEXT("**the Rough Draft affix last, to its tier**"),
			 Taught.Num() == 5 && Taught.Last().Affix == With.RoughDraftAffix.Affix && Taught.Last().ToTier == 2);
	TestEqual(TEXT("**the rarity is the four's: Masterful**"), RarityNumberOf(With),
			  static_cast<int32>(ECataclysmRarity::Masterful));
	TestEqual(TEXT("as without it"), RarityNumberOf(With), RarityNumberOf(Without));
	TestFalse(TEXT("**it keeps a name**"), Name.IsEmpty());
	TestTrue(TEXT("**Imprint takes it**"), Imprint.bPossible);
	TestTrue(TEXT("CONTROL: as it takes the same helm without it"), ImprintWithout.bPossible);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// E7. The tool tip and the forge card say "Exalted" and show the Rough Draft affix as one no craft can change.
// --------------------------------------------------------------------------------------------------------------------
/**
 * An Exalted +2 helm with Flat armor at tier 5 and Flat maximum energy shield at tier 2 in its Rough Draft slot. The
 * tool tip: "Exalted: every affix 50% above its maximum" straight under the name; the armor line carries the Exalted
 * value; "Affixes (1 of 4)" still counts the four; "Rough Draft affix (no craft can change it)" and then the shield's
 * line. The forge card: "Exalted" in the line under the name, the armor's note "tier 5, Exalted", and the heading.
 * CONTROL: the same helm, not Exalted and with no Rough Draft affix, says none of it, and its armor's note is
 * "tier 5, roll 30%". Prints "EXALTED WORDS".
 */
CATACLYSM_EXALTED_TEST(FCataclysmExaltedWordsTest,
	"Cataclysm.ExaltedRoughDraft.TheToolTipAndTheForgeCardSayExaltedAndShowTheRoughDraftAffix")
{
	using namespace CataclysmExaltedRoughDraftTest;
	const UDataTable* AffixTable = UCataclysmDropRoll::LoadAffixTable();
	const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
	const FCataclysmAffixRow* Armor = RowOf(AffixTable, FlatArmor);
	if (!TestTrue(TEXT("set-up: the tables and Flat armor"), AffixTable && BaseTable && Armor))
	{
		return false;
	}
	const FCataclysmItem Plain = Helm(3, {Affix(FlatArmor, 5, 0.3f)});
	FCataclysmItem Marked = Plain;
	Marked.bExalted = true;
	Marked.RoughDraftAffix = Affix(EnergyShield, 2, 0.3f);
	auto LinesOf = [&](const FCataclysmItem& Item)
	{
		FCataclysmCarriedSlot Slot;
		Slot.Item = Item;
		return UCataclysmItemTooltip::LinesFor(Slot, BaseTable, AffixTable, nullptr, nullptr, nullptr);
	};
	const TArray<FString> Lines = LinesOf(Marked);
	const TArray<FString> PlainLines = LinesOf(Plain);
	const FString ExaltedArmor = FString::FromInt(
		static_cast<int32>(UCataclysmItemValues::AffixValue(*Armor, 5, 0.3f, Marked.GearLevel, false, true)));
	const FString ArmorLine = UCataclysmItemTooltip::AffixLine(Marked.Affixes[0], Marked, BaseTable, AffixTable);
	const FString ShieldLine = UCataclysmItemTooltip::AffixLine(Marked.RoughDraftAffix, Marked, BaseTable, AffixTable);
	const int32 ExaltedAt = Lines.IndexOfByKey(UCataclysmItemTooltip::ExaltedLine());
	const int32 HeadingAt = Lines.IndexOfByKey(UCataclysmItemTooltip::RoughDraftHeading());

	const FCataclysmCraftCard Card = UCataclysmForgeLayout::CardFor(Marked, 0, nullptr, nullptr);
	const FCataclysmCraftCard PlainCard = UCataclysmForgeLayout::CardFor(Plain, 0, nullptr, nullptr);
	auto CardHas = [](const FCataclysmCraftCard& Of, const FString& Left, const FString& Right)
	{
		return Of.Lines.ContainsByPredicate([&](const FCataclysmCraftLine& Line)
		{
			return Line.Left.Contains(Left) && (Right.IsEmpty() || Line.Right == Right);
		});
	};
	AddInfo(FString::Printf(TEXT("EXALTED WORDS: tool tip \"%s\"; card sub \"%s\"; plain tool tip \"%s\""),
							*FString::Join(Lines, TEXT(" | ")), *Card.Sub, *FString::Join(PlainLines, TEXT(" | "))));

	TestEqual(TEXT("**\"Exalted\" straight under the name**"), ExaltedAt, 1);
	TestEqual(TEXT("in these words"), UCataclysmItemTooltip::ExaltedLine(),
			  FString(TEXT("Exalted: every affix 50% above its maximum")));
	TestTrue(TEXT("**the armor line carries the Exalted value**"),
			 ArmorLine.Contains(ExaltedArmor) && Lines.Contains(ArmorLine));
	TestTrue(TEXT("the heading still counts the four"), Lines.Contains(TEXT("Affixes (1 of 4)")));
	TestTrue(TEXT("**the Rough Draft heading, then the shield's line**"),
			 HeadingAt != INDEX_NONE && Lines.IsValidIndex(HeadingAt + 1) && Lines[HeadingAt + 1] == ShieldLine);
	TestEqual(TEXT("in these words"), UCataclysmItemTooltip::RoughDraftHeading(),
			  FString(TEXT("Rough Draft affix (no craft can change it)")));
	TestTrue(TEXT("**the card's line under the name says Exalted**"), Card.Sub.Contains(TEXT("Exalted")));
	TestTrue(TEXT("**the armor's note says Exalted in place of the roll**"),
			 CardHas(Card, FString(), TEXT("tier 5, Exalted")));
	TestTrue(TEXT("**the card has the Rough Draft heading**"),
			 CardHas(Card, UCataclysmItemTooltip::RoughDraftHeading(), FString()));
	TestTrue(TEXT("CONTROL: the plain helm's tool tip says neither"),
			 !PlainLines.Contains(UCataclysmItemTooltip::ExaltedLine())
				 && !PlainLines.Contains(UCataclysmItemTooltip::RoughDraftHeading()));
	TestTrue(TEXT("CONTROL: and its card neither, its note the roll's"),
			 !PlainCard.Sub.Contains(TEXT("Exalted"))
				 && !CardHas(PlainCard, UCataclysmItemTooltip::RoughDraftHeading(), FString())
				 && CardHas(PlainCard, FString(), TEXT("tier 5, roll 30%")));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// E8. Both fields are saved, and a file written before them loads with neither.
// --------------------------------------------------------------------------------------------------------------------
/**
 * The committed `Character_v19.json` carries an Exalted greatsword, the first piece worn, whose Rough Draft affix is Flat
 * critical strike chance at tier 3, rolled 0.25; it loads with both. The same file with the two fields taken out of
 * every item, as a file written before this slice, still loads, and the greatsword is not Exalted and has no Rough Draft
 * affix: no version is raised. Prints "EXALTED SAVE".
 */
CATACLYSM_EXALTED_TEST(FCataclysmExaltedSaveTest,
	"Cataclysm.ExaltedRoughDraft.BothFieldsAreSavedAndAnOlderFileWithoutThemLoadsWithNeither")
{
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Character_v19.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}
	auto FirstWornOf = [](const UCataclysmSaveRecord* Record) -> const FCataclysmItem*
	{
		const UCataclysmCharacterSave* Character = Cast<UCataclysmCharacterSave>(Record);
		return Character != nullptr && Character->WornGear.Num() > 0 ? &Character->WornGear[0].Item : nullptr;
	};
	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	const FCataclysmItem* Committed = FirstWornOf(FCataclysmSaveStorage::FromJson(
		Text, UCataclysmCharacterSave::StaticClass(), GetTransientPackage(), Result, Message));

	// THE OLDER SHAPE: on every item, from the comma that ends the field before bExalted through to the closing brace of
	// RoughDraftAffix, which holds no brace of its own, so the JSON stays valid.
	FString Older = Text;
	int32 Taken = 0;
	for (int32 At = Older.Find(TEXT("\"bExalted\": ")); At != INDEX_NONE; At = Older.Find(TEXT("\"bExalted\": ")))
	{
		int32 Comma = At - 1;
		while (Comma > 0 && Older[Comma] != TCHAR(','))
		{
			--Comma;
		}
		const int32 Rough =
			Older.Find(TEXT("\"RoughDraftAffix\": {"), ESearchCase::CaseSensitive, ESearchDir::FromStart, At);
		const int32 Close = Rough == INDEX_NONE ? INDEX_NONE : Older.Find(TEXT("}"), ESearchCase::CaseSensitive,
																		   ESearchDir::FromStart, Rough + 20);
		if (!TestTrue(TEXT("set-up: each bExalted is followed by its RoughDraftAffix"), Comma > 0 && Close != INDEX_NONE))
		{
			return false;
		}
		Older = Older.Left(Comma) + Older.Mid(Close + 1);
		++Taken;
	}
	if (!TestTrue(TEXT("set-up: the fields were on the file's items, and are gone"),
				  Taken > 0 && !Older.Contains(TEXT("bExalted")) && !Older.Contains(TEXT("RoughDraftAffix"))))
	{
		return false;
	}
	const FCataclysmItem* Loaded = FirstWornOf(FCataclysmSaveStorage::FromJson(
		Older, UCataclysmCharacterSave::StaticClass(), GetTransientPackage(), Result, Message));
	AddInfo(FString::Printf(TEXT("EXALTED SAVE: as committed: %s, Exalted %s, Rough Draft %s tier %d roll %.2f; without "
								 "the fields on its %d items: %s, Exalted %s, Rough Draft %s"),
							Committed ? TEXT("loads") : *Message, Committed && Committed->bExalted ? TEXT("yes") : TEXT("no"),
							Committed ? *Committed->RoughDraftAffix.Affix.ToString() : TEXT("-"),
							Committed ? Committed->RoughDraftAffix.Tier : 0,
							Committed ? Committed->RoughDraftAffix.Roll : -1.0f, Taken, Loaded ? TEXT("loads") : *Message,
							Loaded && Loaded->bExalted ? TEXT("yes") : TEXT("no"),
							Loaded ? *Loaded->RoughDraftAffix.Affix.ToString() : TEXT("-")));

	TestTrue(TEXT("**as committed: the greatsword is Exalted**"), Committed != nullptr && Committed->bExalted);
	TestTrue(TEXT("**and its Rough Draft affix is Flat critical strike chance at tier 3, rolled 0.25**"),
			 Committed != nullptr && Committed->RoughDraftAffix.Affix == FName(TEXT("Stat_Flat_critical_strike_chance"))
				 && Committed->RoughDraftAffix.Tier == 3 && Committed->RoughDraftAffix.Roll == 0.25f);
	TestNotNull(TEXT("**without the fields the file still loads**"), Loaded);
	TestTrue(TEXT("**with neither: not Exalted, no Rough Draft affix**"),
			 Loaded != nullptr && !Loaded->bExalted && !Loaded->HasRoughDraftAffix());
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// E9. In a world: the forge reads Flawless Production and the residue worn, and its question says the chance.
// --------------------------------------------------------------------------------------------------------------------
/**
 * A solo character holding Flawless Production at 25 and Residue Mastery at 10. Wearing nothing, the chance a craft makes
 * the piece Exalted is 25%; wearing a helm of 1,000 residue it is 35% (two steps of 500 at 5% each), and the words at
 * the end of a priced question say " The empire tree's affix nodes: a 35% chance the piece becomes Exalted." CONTROL:
 * with no node held it is nought and there are no words. Prints "EXALTED IN A WORLD".
 */
CATACLYSM_EXALTED_TEST(FCataclysmExaltedWorldTest,
	"Cataclysm.ExaltedRoughDraft.TheForgeReadsFlawlessProductionAndTheResidueWornAndSaysTheChance")
{
	using namespace CataclysmExaltedRoughDraftTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	UCataclysmGameInstance* Instance = NewObject<UCataclysmGameInstance>();
	World->SetGameInstance(Instance);
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	ACataclysmPlayerCharacter* Character =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestTrue(TEXT("set-up: a player"), State && Controller && Character && Character->GetEquipment()))
	{
		return false;
	}
	Controller->SetPlayerState(State);
	Controller->Possess(Character);
	FCataclysmCharacterPartition Partition;
	Partition.Lethality = ECataclysmLethality::Standard;
	Partition.Population = ECataclysmPopulation::Offline;
	Partition.bSoloSelfFound = true;
	State->SetIdentity(TEXT("Artisan"), Partition);
	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>(Instance);
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(/* InSeed */ 2741, ECataclysmSurgeMode::Static, /* LethalityRung */ 0);
	Instance->EmpireRun = Run;
	Character->GetEquipment()->RestoreWornGear({});

	auto Hold = [&](TArray<TPair<FName, int32>> Nodes)
	{
		FCataclysmPassiveAllocation& Tree = State->EditOwnEmpireTree();
		Tree = FCataclysmPassiveAllocation();
		for (const TPair<FName, int32>& Node : Nodes)
		{
			Tree.Add(Node.Key, Node.Value);
		}
	};
	Hold({{FlawlessProduction, 25}, {ResidueMastery, 10}});
	const float Bare = UCataclysmForgeCraft::AffixNodesFor(World).ExaltedChance;
	FCataclysmItem Worn = Helm(3, {Affix(FlatArmor, 3, 0.4f)});
	Worn.Residue = 1000.0f;
	Character->GetEquipment()->RestoreWornGear(
		{TPair<ECataclysmGearSlot, FCataclysmItem>(ECataclysmGearSlot::Head, Worn)});
	const float WornResidue = Character->GetEquipment()->WornResidue();
	const float Wearing = UCataclysmForgeCraft::AffixNodesFor(World).ExaltedChance;
	const FString Words = UCataclysmForgeCraft::AffixNodesTextFor(World, /*bDrawsARoll*/ false);
	Hold({});
	const float NoneHeld = UCataclysmForgeCraft::AffixNodesFor(World).ExaltedChance;
	const FString NoWords = UCataclysmForgeCraft::AffixNodesTextFor(World, false);
	AddInfo(FString::Printf(TEXT("EXALTED IN A WORLD: wearing nothing %.3f; wearing %.0f residue %.3f, \"%s\"; none held "
								 "%.3f \"%s\""),
							Bare, WornResidue, Wearing, *Words, NoneHeld, *NoWords));

	TestEqual(TEXT("set-up: the helm worn carries 1,000 residue"), WornResidue, 1000.0f);
	TestEqual(TEXT("**wearing nothing: Flawless Production's 25%**"), Bare, 0.25f, 0.0001f);
	TestEqual(TEXT("**wearing 1,000 residue: 25% and two steps of 5%, 35%**"), Wearing, 0.35f, 0.0001f);
	TestEqual(TEXT("**the question says it**"), Words,
			  FString(TEXT(" The empire tree's affix nodes: a 35% chance the piece becomes Exalted.")));
	TestTrue(TEXT("CONTROL: none held, nought and no words"), NoneHeld == 0.0f && NoWords.IsEmpty());
	return true;
}

#undef CATACLYSM_EXALTED_TEST

#endif // WITH_AUTOMATION_TESTS
