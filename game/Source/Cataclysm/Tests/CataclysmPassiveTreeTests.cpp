// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmPassivePoints.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
// For the map from a stat name to the attribute it drives. Issue #954.
#include "Character/CataclysmPlayerClassStats.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
// For the stat Cast from Ward's row carries. Issue #1515.
#include "AbilitySystem/CataclysmGameplayAbility.h"
// For the swing time Thirst for Pain shortens. Issue #962.
#include "AbilitySystem/CataclysmBasicAttack.h"
// For resolving a real hit against a real character, and the two damage-taken
// stat names. Issue #1026.
#include "AbilitySystem/CataclysmDamageCalculation.h"
// For the bucket and the condition a modifier carries, which many of the tests
// below read off an authored row.
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmContagion.h"
// For putting health back the way the game itself does, rather than reading the
// rate off a gameplay attribute a scaled bonus never reaches. Issue #1038.
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmChorus.h"
#include "AbilitySystem/CataclysmFollowThrough.h"
#include "AbilitySystem/CataclysmSecondSelf.h"
#include "AbilitySystem/CataclysmShoulderThrough.h"
// For the conversion window The Breaking Point lengthens. Issue #1025.
#include "AbilitySystem/CataclysmDamageConversion.h"
// For the debuffs the five new nodes read. Issue #962.
#include "AbilitySystem/CataclysmDebuffs.h"
// For the three Fervour rate stat names and the function that reads one back
// through the stat pipeline. Issue #978.
#include "AbilitySystem/CataclysmFervour.h"
// For putting a real bleed on a real character. Issue #962.
#include "AbilitySystem/CataclysmSkillEffects.h"
// For `StatusTagFor`, which names a Cripple or a Weaken as a skill does.
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
// For asking the game's own reader how far a character's retaliation reaches
// and whether it leeches. Issues #1047 and #1048.
#include "AbilitySystem/CataclysmRetaliation.h"
// For the nova a character at very low health releases. Issue #1050.
#include "AbilitySystem/CataclysmNova.h"
// For planting a weapon that grants class points. Ruled 2026-10-09 (J5a).
#include "AbilitySystem/CataclysmPlantedWeapon.h"
// For the flag saying a character's skills cost no health. Issue #1051.
#include "AbilitySystem/CataclysmSkillTemplate.h"
// For Summon Imp and the two stats Press-Ganged and Rekindled are read by.
// Issue #1515.
#include "AbilitySystem/CataclysmSkillTemplates.h"
// For the weapon skill table, which says which damage types a weapon type can
// carry and so which creation choices are legal. Issue #1055.
#include "AbilitySystem/CataclysmWeaponSkills.h"
// For how long a lasting harmful effect on the character runs. Issue #1033.
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
// For an enemy with no defences, to land a real character's attack on.
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
// For a minion dying beside its summoner, which Fed by the Fallen must not
// count, and the ability system that kills it. Issue #1515.
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Interface/CataclysmPassiveTreeLayout.h"
#include "Interface/CataclysmChoiceButton.h"
#include "Interface/CataclysmPassiveTreeWidget.h"
// For the loaded benefit table, which the two real class point rows are
// checked against before a test wears them.
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmEquipmentComponent.h"
// For counting what is in the bag when a second two-handed weapon is handed
// back. Ruled 2026-10-10 (J3).
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
// For the item base table, which says which weapon types a character may begin
// holding. Issue #1055.
#include "Items/CataclysmItem.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestWorld.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagsManager.h"
// For the console variable that says which class a character is. Issue #980.
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
// For capturing what a console command printed. Issue #962.
#include "Misc/StringOutputDevice.h"

#include <limits>

/**
 * Passive points: earning them, spending them, and the rules that bound them.
 *
 * WHAT THESE GUARD. Issue #50 and `docs/Cataclysm_GDD_v2.md` section XII. The
 * design has said 230 passive points since the document was written, every class
 * tree file carries `pointBudget: 230`, and until this nothing anywhere counted,
 * stored or spent one.
 *
 * THE ONE THAT MATTERS MOST IS THE ARITHMETIC ONE.
 * `TheThreeAwardsAddUpToTheStatedBudget` recomputes 150 from levelling and 80
 * from the eight bosses and checks they make exactly the 230 the trees are
 * designed against. If any of the three award rules is ever retuned, that is the
 * test that notices the budget no longer adds up -- and the budget is what every
 * tree's shape was chosen for.
 *
 * WHAT A SPENT POINT IS WORTH IS COVERED FOR THE NODES THAT HAVE A NUMBER, and
 * for no others. `game/Data/PassiveEffects.csv` gives a stat, a bucket and a
 * value per point for 78 of the 441 nodes, in 130 rows; the remaining 363 say
 * what they do in a sentence written for a player and carry no number anywhere a
 * machine can read. Issues #936 and #939.
 *
 * THIS PARAGRAPH SAID "26 OF THE 293" AND BOTH HALVES WERE WRONG BY 2026-09-07.
 * The 26 went stale on its own as authoring continued after it was written. The
 * 293 went stale when issue #950 added the Ravager and Ritualist trees, 74 nodes
 * each. The numerator did not move with them, because neither tree has an
 * authored effect row yet; that is issue #1463. So the share that does something
 * fell without anything regressing, which is the reading this paragraph exists
 * to give.
 *
 * SEVEN OF THE 130 ROWS NAME A REQUIRED TAG, and whether each tag reaches a real
 * character is a separate question. `ATagScopedNodeGrantsNothingYet` and issue
 * #943 record one that does not. THAT WAS THE ONLY TAGGED ROW WHEN #943 WAS
 * WRITTEN AND THERE ARE SEVEN NOW, so the other six have not been checked here
 * and this comment does not claim they have. This sentence previously read "Of
 * the 26, the one that names a required tag reaches nobody", which was stale in
 * the count and in the "the one".
 *
 * WHAT IS DELIBERATELY NOT COVERED. Anything a person can see: the automation
 * command passes `-nullrhi`, so `WBP_PassiveTree` cannot be loaded and no widget
 * draws. The screen's logic is reached by constructing
 * `UCataclysmPassiveTreeWidget` with no Blueprint at all, which is why every
 * bound pointer in it is checked before it is used.
 */

namespace CataclysmPassiveTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	/**
	 * A small tree this test controls, in the shape the real ones have.
	 *
	 * BUILT RATHER THAN LOADED, so a case can be set up that the real trees do
	 * not contain -- a capstone with no options, a node with two ways in -- and
	 * so that re-authoring a tree in the separate editing tool cannot silently
	 * change what these tests mean. The real trees are exercised instead by
	 * `tools/tests/test_class_passive_trees.py`, which checks them against the
	 * design document, and by the tests at the bottom of this file that read the
	 * generated tables.
	 *
	 * IT IS TWO TREES, `Ravager` AND `Bulwark`, and that is what makes the
	 * reachability tests possible: one is Demonic and one is War, so a character
	 * carrying one damage type can reach exactly one of them.
	 */
	UDataTable* MakeNodeTable(FAutomationTestBase& Test)
	{
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = FCataclysmPassiveNodeRow::StaticStruct();

		const TArray<FString> Problems = Table->CreateTableFromCSVString(TEXT(
			"Name,Tree,NodeId,Kind,NodeName,Description,MaxPoints,Threshold,PositionX,PositionY,Option1Name,Option1Description,Option2Name,Option2Description,Option3Name,Option3Description\r\n"
			// The root: no edge leads to it, which is how a tree is started.
			"Ravager_root,Ravager,root,basic,Wrath,Unlocks Wrath.,1,0,0,0,,,,,,\r\n"
			"Ravager_mid,Ravager,mid,basic,Cruelty,+2% per point.,5,0,0,100,,,,,,\r\n"
			// A keystone whose edge asks for its parent in full.
			"Ravager_stone,Ravager,stone,keystone,Butchery,Changes a rule.,1,0,0,200,,,,,,\r\n"
			// Two ways in: either satisfied edge opens it.
			"Ravager_joined,Ravager,joined,basic,Confluence,+1% per point.,3,0,100,100,,,,,,\r\n"
			"Ravager_side,Ravager,side,basic,Sidepath,+1% per point.,2,0,-100,100,,,,,,\r\n"
			// A node whose bonus depends on the character's health. Issue #959.
			//
			// PLACED ON A CORNER THE TREE ALREADY OCCUPIES, at (-100, 200),
			// because `ATreesExtentIsTheRectangleItsNodesOccupy` measures the
			// rectangle these nodes fill and a node outside it would change what
			// that test is about. Adding one anywhere new fails it, which is the
			// test doing its job.
			"Ravager_low,Ravager,low,basic,Cornered,While at or below 20% health.,8,0,-100,200,,,,,,\r\n"
			// A capstone with three options, opening at four points spent.
			"Ravager_cap,Ravager,cap,capstone,First Vow,Choose one.,1,4,300,0,Iron,Take iron.,Blood,Take blood.,Ash,Take ash.\r\n"
			// A capstone with none, as the Saboteur tree's four were until their
			// options were written on 2026-11-25. #935.
			"Ravager_empty,Ravager,empty,capstone,Silent Vow,Choose one of three.,1,4,300,100,,,,,,\r\n"
			// A second tree, of a different damage type.
			"Bulwark_root,Bulwark,root,basic,Resolve,Unlocks Resolve.,1,0,0,0,,,,,,\r\n"));

		for (const FString& Problem : Problems)
		{
			Test.AddError(Problem);
		}
		return Problems.Num() == 0 ? Table : nullptr;
	}

	UDataTable* MakeEdgeTable(FAutomationTestBase& Test)
	{
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = FCataclysmPassiveEdgeRow::StaticStruct();

		const TArray<FString> Problems = Table->CreateTableFromCSVString(TEXT(
			"Name,Tree,Source,Target,RequiredPoints\r\n"
			"Ravager_e1,Ravager,Ravager_root,Ravager_mid,1\r\n"
			// FULL INVESTMENT IN THE PARENT, which is the keystone rule. Cruelty
			// holds five, so five is what the keystone's edge asks for.
			"Ravager_e2,Ravager,Ravager_mid,Ravager_stone,5\r\n"
			"Ravager_e3,Ravager,Ravager_root,Ravager_side,1\r\n"
			// Two edges into one node, asking different amounts.
			"Ravager_e4,Ravager,Ravager_mid,Ravager_joined,4\r\n"
			"Ravager_e5,Ravager,Ravager_side,Ravager_joined,2\r\n"));

		for (const FString& Problem : Problems)
		{
			Test.AddError(Problem);
		}
		return Problems.Num() == 0 ? Table : nullptr;
	}

	/** Spend into a node the given number of times, reporting the first refusal. */
	bool SpendMany(FAutomationTestBase& Test, const UDataTable* NodeTable,
				   const UDataTable* EdgeTable,
				   FCataclysmPassiveAllocation& Allocation, const TCHAR* Node,
				   int32 Times, int32 PointsAvailable)
	{
		for (int32 Each = 0; Each < Times; ++Each)
		{
			FString Reason;
			if (!UCataclysmPassiveTree::Spend(NodeTable, EdgeTable, Allocation,
											  FName(Node), PointsAvailable,
											  Reason))
			{
				Test.AddError(FString::Printf(
					TEXT("point %d of %d into %s was refused: %s"), Each + 1,
					Times, Node, *Reason));
				return false;
			}
		}
		return true;
	}

	/** A possessed player character in this world, or null. */
	ACataclysmPlayerCharacter* SpawnPossessedPlayer(UWorld* World)
	{
		ACataclysmPlayerState* PlayerState =
			World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		ACataclysmPlayerCharacter* Character =
			World->SpawnActor<ACataclysmPlayerCharacter>(
				FVector::ZeroVector, FRotator::ZeroRotator);

		if (!PlayerState || !Controller || !Character)
		{
			return nullptr;
		}

		Controller->SetPlayerState(PlayerState);
		Controller->Possess(Character);
		return Character;
	}

	/**
	 * Sets `Cataclysm.PlayerClass` and puts it back when it goes out of scope.
	 *
	 * WHY A TEST NEEDS THIS. `UCataclysmEquipmentComponent::RefreshAttributes`
	 * reads the class from that console variable, and which class a character is
	 * decides which base every stat stands on. A node granting an increase on a
	 * stat that only one class line names -- `retaliation` is the Masochist's
	 * alone -- multiplies zero on any other class. Issue #980.
	 *
	 * PUT BACK IN THE DESTRUCTOR, because the variable is global to the process
	 * and the automation tests share one. A test that left it set would change
	 * whichever test ran next, which is the shape of defect issue #888 records.
	 *
	 * The same helper `CataclysmCharacterLevelTests.cpp` has for the level, one
	 * variable across.
	 */
	struct FScopedPlayerClass
	{
		explicit FScopedPlayerClass(const TCHAR* ClassName)
		{
			Variable = IConsoleManager::Get().FindConsoleVariable(
				TEXT("Cataclysm.PlayerClass"));
			if (Variable)
			{
				Previous = Variable->GetString();
				Variable->Set(ClassName, ECVF_SetByConsole);
			}
		}

		~FScopedPlayerClass()
		{
			if (Variable)
			{
				Variable->Set(*Previous, ECVF_SetByConsole);
			}
		}

		bool IsUsable() const { return Variable != nullptr; }

		IConsoleVariable* Variable = nullptr;
		FString Previous;
	};
}

// ---------------------------------------------------------------------------
// How many points a character has
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveBudgetAddsUpTest,
	"Cataclysm.Passives.TheThreeAwardsAddUpToTheStatedBudget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveBudgetAddsUpTest::RunTest(const FString&)
{
	// THE DESIGN'S OWN ARITHMETIC, RECOMPUTED. Section XII gives three award
	// rules and states a budget of 230 elsewhere, and the two are only equal
	// because the numbers happen to work out. Every class tree file carries
	// `pointBudget: 230` and every tree's shape was chosen against it, so a
	// retune of any of the three rules that stops them adding up matters.
	TestEqual(TEXT("levelling to 100 gives 150"),
			  UCataclysmPassivePoints::FromLevel(100), 150);
	TestEqual(TEXT("the eight unique bosses give 80"),
			  UCataclysmPassivePoints::FromBossKills(
				  UCataclysmPassivePoints::UniqueBosses), 80);
	TestEqual(TEXT("and together they are exactly the stated budget"),
			  UCataclysmPassivePoints::Available(
				  100, UCataclysmPassivePoints::UniqueBosses),
			  UCataclysmPassivePoints::Budget);

	// THE BOSSES ARE REQUIRED, WHICH THE PROJECT OWNER CONFIRMED ON 2026-08-25.
	// A character that reaches level 100 without fighting one tops out at 150
	// and never reaches the budget the trees are designed against.
	TestEqual(TEXT("a character that fights no boss tops out at 150"),
			  UCataclysmPassivePoints::Available(100, 0), 150);
	TestTrue(TEXT("which is short of the budget"),
			 UCataclysmPassivePoints::Available(100, 0)
				 < UCataclysmPassivePoints::Budget);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassivePerLevelTest,
	"Cataclysm.Passives.OnePointALevelAndFiveMoreEveryTenth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassivePerLevelTest::RunTest(const FString&)
{
	// A LEVEL 1 CHARACTER HAS ONE POINT, not zero. The design says "per level"
	// and the first level is a level.
	TestEqual(TEXT("level 1"), UCataclysmPassivePoints::FromLevel(1), 1);

	// THE TENTH LEVEL IS WHERE THE FIRST BONUS LANDS, so nine and ten differ by
	// six rather than by one. Getting that boundary wrong by one level costs ten
	// points over a whole climb and nothing else would report it.
	TestEqual(TEXT("level 9, before the first bonus"),
			  UCataclysmPassivePoints::FromLevel(9), 9);
	TestEqual(TEXT("level 10, with the first bonus"),
			  UCataclysmPassivePoints::FromLevel(10), 15);
	TestEqual(TEXT("level 11 adds only its own point"),
			  UCataclysmPassivePoints::FromLevel(11), 16);
	TestEqual(TEXT("level 20, with two bonuses"),
			  UCataclysmPassivePoints::FromLevel(20), 30);

	// CLAMPED RATHER THAN REFUSED, because the level can come from a console
	// variable somebody typed at.
	TestEqual(TEXT("level 0 is treated as level 1"),
			  UCataclysmPassivePoints::FromLevel(0),
			  UCataclysmPassivePoints::FromLevel(1));
	TestEqual(TEXT("above the maximum is treated as the maximum"),
			  UCataclysmPassivePoints::FromLevel(500),
			  UCataclysmPassivePoints::FromLevel(100));

	// AND A BOSS COUNT CANNOT EXCEED THE EIGHT THERE ARE, so a record edited by
	// hand cannot hand a character more than the budget.
	TestEqual(TEXT("more boss kills than there are bosses is clamped"),
			  UCataclysmPassivePoints::FromBossKills(99), 80);
	TestEqual(TEXT("and a negative count is nothing"),
			  UCataclysmPassivePoints::FromBossKills(-4), 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveFirstBossOnlyTest,
	"Cataclysm.Passives.ABossPaysOnlyTheFirstTimeItIsBeaten",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveFirstBossOnlyTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	if (!TestNotNull(TEXT("a player state was spawned"), State))
	{
		return false;
	}

	const int32 Before = State->PassivePointsAvailable();

	TestTrue(TEXT("the first defeat counts"),
			 State->RecordCataclysmBossDefeat(FName(TEXT("Demonic"))));
	TestEqual(TEXT("and is worth ten points"),
			  State->PassivePointsAvailable(), Before + 10);

	// THE WHOLE REASON THE BOSSES ARE STORED BY NAME. A count could be raised
	// eight times by beating one boss eight times, which would be 80 points from
	// one fight.
	TestFalse(TEXT("beating the same boss again counts for nothing"),
			  State->RecordCataclysmBossDefeat(FName(TEXT("Demonic"))));
	TestEqual(TEXT("and grants nothing"), State->PassivePointsAvailable(),
			  Before + 10);

	TestTrue(TEXT("a different boss does count"),
			 State->RecordCataclysmBossDefeat(FName(TEXT("War"))));
	TestEqual(TEXT("and is worth another ten"),
			  State->PassivePointsAvailable(), Before + 20);

	return true;
}

// ---------------------------------------------------------------------------
// Class points granted by worn gear, and points spent above the points earned.
// Ruled 2026-10-09.
//
// WHAT THESE GUARD. A worn row can grant class points on the stat
// `class_points_granted`. Points spent with them stay spent when the gear comes
// off, and the excess adds nothing: the tree is accumulated from a copy of the
// allocation with the excess left out, LAST NODE FIRST TOUCHED first. Nothing is
// taken out of the character's own allocation.
//
// THE TESTS ON A REAL CHARACTER WEAR THE TWO REAL ROWS, since 2026-10-10: "Gain
// 5-10 class points" and "Gain 3-8 additional class points". Each is found in
// the loaded effect table by its stat and its two figures, and checked to be a
// row of the loaded benefit table, so no row name is typed here. An item is
// made that carries the enchantment at a chosen roll and is put on through the
// equipment component's own equip, which announces the change; the player
// character's listener then runs the refresh, as it does in play. Until that
// day these tests added made-up modifiers through a seam in the equipment
// component, which is deleted.
//
// A REAL ROW IS ALWAYS WORTH A WHOLE NUMBER, so rounding down cannot be shown
// through a real refresh. Both rows state whole figures, and
// `UCataclysmItemValues::EnchantmentValue` gives a row only values at the
// precision its two figures are written to: 5, 6, 7, 8, 9 or 10, each owning a
// sixth of the roll. So a worn row is 7 where these tests once said 7.9, and 3
// where they said 3.9, and every figure counted from them is as it was. ROUNDING
// DOWN, AND THE ROWS THE GAME DOES NOT COUNT, are shown on the reader itself,
// `UCataclysmPassivePoints::GrantedByWornRows`, with modifiers made by hand.
// The generator refuses every such row, so none can be worn.
//
// ONE ACTOR IN EACH WORLD BUT ONE, so nothing else here depends on where
// anything stands. The test that plants a weapon says where it stands.
//
// A STAT LINE IS READ AS THE MODIFIERS THE PASSIVE TREE PUT ON ONE STAT, summed,
// and never as the stat's finished value: a spawned player has a class line and
// attributes of its own, and those are not this change's.
//
// NO TEST OF THE REDUCTION HANDS OVER AN ALLOCATION ABOVE THE LEVEL. Ruled
// 2026-10-10. `ACataclysmPlayerState::SetPassiveAllocation` counts every point
// it is handed as paid for: it records the points the level and the bosses do
// not pay for, and those are added to the points earned. An excess made by
// handing over a large allocation is therefore never reduced. Every excess in
// these tests is made the way play makes it: the points the level and bosses
// pay for are handed over, the granting gear goes on, the points it grants are
// spent through `SpendPassivePoint` or `ChoosePassiveOption`, and the gear
// comes off. ONE TEST hands an allocation over above the level on purpose,
// and it is the test of that record.
// ---------------------------------------------------------------------------

namespace CataclysmClassPointsFromGearTest
{
	/** Four nodes of the real Masochist tree. The root opens the next two, and
	 *  Pain Tolerance at six points opens the fourth. */
	const FName Root(TEXT("Masochist_basic_spine_000"));
	const FName PainTolerance(TEXT("Masochist_basic_spine_001"));
	const FName WillingFlesh(TEXT("Masochist_basic_spine_002"));
	const FName Resonance(TEXT("Masochist_basic_spine_003"));

	/** One modifier MADE BY HAND, as a worn row granting this many class points
	 *  would make it: flat, with no condition, no scale and no tag. Handed only
	 *  to `GrantedByWornRows` directly; no character wears it. */
	FCataclysmStatModifier GrantingRow(float Value)
	{
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Flat;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = Value;
		return Row;
	}

	/** Worn modifiers holding these rows on `class_points_granted` and nothing else. */
	TMap<FName, TArray<FCataclysmStatModifier>> WornRows(
		const TArray<FCataclysmStatModifier>& Rows)
	{
		TMap<FName, TArray<FCataclysmStatModifier>> Worn;
		if (Rows.Num() > 0)
		{
			Worn.Add(FName(UCataclysmPassivePoints::GrantedByGearStat), Rows);
		}
		return Worn;
	}

	/** One of the two real rows that grant class points, as the loaded tables
	 *  hold it: the enchantment it belongs to and the two figures it states. */
	struct FRealGrantingRow
	{
		FName Enchantment;
		float Low = 0.0f;
		float High = 0.0f;

		bool IsFound() const { return !Enchantment.IsNone(); }
	};

	/**
	 * The row of the loaded effect table on `class_points_granted` that states
	 * these two figures, whose enchantment is a row of the loaded benefit
	 * table. Not found, with no name, when either table lacks it.
	 *
	 * FOUND BY WHAT THE ROW SAYS AND NOT BY A TYPED NAME, so a renamed row is
	 * still found and a row that is gone is reported as gone.
	 */
	FRealGrantingRow RealRowStating(float Low, float High)
	{
		FRealGrantingRow Found;
		const UDataTable* Effects = UCataclysmItemModifiers::LoadEnchantmentEffectTable();
		const UDataTable* Benefits = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
		if (!Effects || !Benefits)
		{
			return Found;
		}
		for (const TPair<FName, uint8*>& Each : Effects->GetRowMap())
		{
			const FCataclysmEnchantmentEffectRow* Effect =
				reinterpret_cast<const FCataclysmEnchantmentEffectRow*>(Each.Value);
			if (Effect && Effect->Stat == UCataclysmPassivePoints::GrantedByGearStat
				&& FMath::IsNearlyEqual(Effect->ValueLow, Low)
				&& FMath::IsNearlyEqual(Effect->ValueHigh, High)
				&& Benefits->FindRow<FCataclysmEnchantmentRow>(
					   FName(*Effect->Enchantment), TEXT("RealRowStating"),
					   /*bWarnIfMissing=*/false))
			{
				Found.Enchantment = FName(*Effect->Enchantment);
				Found.Low = Low;
				Found.High = High;
				return Found;
			}
		}
		return Found;
	}

	/**
	 * The roll at which a real row is worth this whole number of points: the
	 * middle of that number's share of the roll.
	 *
	 * THE ARITHMETIC IS `UCataclysmItemValues::EnchantmentValue`'s. A row from 5
	 * to 10 has six values and each owns a sixth of the roll, so 7 owns the
	 * rolls from 2/6 up to 3/6 and its middle is 2.5/6.
	 */
	float RollWorth(const FRealGrantingRow& Row, int32 Points)
	{
		return (static_cast<float>(Points) - Row.Low + 0.5f)
			/ (Row.High - Row.Low + 1.0f);
	}

	/** An item of this base carrying that real row as its one benefit, rolled
	 *  to be worth this many points, with no drawback. */
	FCataclysmItem ItemGranting(const TCHAR* Base, const FRealGrantingRow& Row,
								int32 Points)
	{
		FCataclysmItem Item;
		Item.Base = FName(Base);

		FCataclysmRolledEnchantment Rolled;
		Rolled.Positive = Row.Enchantment;
		Rolled.PositiveRoll = RollWorth(Row, Points);
		Item.Enchantments.Add(Rolled);
		Item.EnchantmentCount = 1;
		return Item;
	}

	/**
	 * The two real rows, each checked: found in both tables, and worth the
	 * whole numbers these tests use at the rolls `RollWorth` gives. False means
	 * the set-up did not hold and the test should stop.
	 */
	bool FindTheTwoRealRows(FAutomationTestBase& Test, FRealGrantingRow& OutFiveToTen,
							FRealGrantingRow& OutThreeToEight)
	{
		OutFiveToTen = RealRowStating(5.0f, 10.0f);
		OutThreeToEight = RealRowStating(3.0f, 8.0f);
		if (!Test.TestTrue(TEXT("set-up: the loaded tables hold a row granting 5 "
								"to 10 class points"), OutFiveToTen.IsFound())
			|| !Test.TestTrue(TEXT("set-up: and a row granting 3 to 8"),
							  OutThreeToEight.IsFound()))
		{
			Test.AddError(TEXT("If the rows are in game/Data/EnchantmentEffects.csv, "
							   "DT_EnchantmentEffects is older than they are: run  "
							   "python tools/run_editor_python.py "
							   "tools/generate_datatable_assets.py"));
			return false;
		}

		const auto Worth = [](const FRealGrantingRow& Row, int32 Points)
		{
			return UCataclysmItemValues::EnchantmentValue(
				Row.Low, Row.High, RollWorth(Row, Points));
		};
		return Test.TestTrue(TEXT("set-up: they are two different enchantments"),
							 OutFiveToTen.Enchantment != OutThreeToEight.Enchantment)
			&& Test.TestEqual(TEXT("set-up: the 5 to 10 row can be rolled to 7"),
							  Worth(OutFiveToTen, 7), 7.0f, 0.001f)
			&& Test.TestEqual(TEXT("set-up: and to 9"), Worth(OutFiveToTen, 9), 9.0f,
							  0.001f)
			&& Test.TestEqual(TEXT("set-up: the 3 to 8 row can be rolled to 3"),
							  Worth(OutThreeToEight, 3), 3.0f, 0.001f);
	}

	/** A possessed Demonic player and the parts of it these tests read. */
	struct FGearedPlayer
	{
		ACataclysmPlayerCharacter* Character = nullptr;
		ACataclysmPlayerState* State = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;

		bool IsComplete() const
		{
			return Character && State && Equipment && AbilitySystem;
		}

		/**
		 * Put an item on in one slot, through the equipment component's own
		 * equip. That announces a change of gear and the player character's
		 * listener runs the refresh; nothing here refreshes by hand.
		 */
		void PutOn(const FCataclysmItem& Item, ECataclysmGearSlot Slot) const
		{
			FCataclysmItem Removed;
			FCataclysmItem AlsoRemoved;
			Equipment->EquipInto(Item, Slot, Removed, AlsoRemoved);
		}

		/** Take off what is in one slot, the same way. */
		void TakeOff(ECataclysmGearSlot Slot) const
		{
			FCataclysmItem Removed;
			Equipment->Unequip(Slot, Removed);
		}

		/** The values of the modifiers the passive tree put on one stat, summed.
		 *  Nought for a stat the stat line does not hold. */
		float FromTheTreeOn(const TCHAR* Stat) const
		{
			const FCataclysmStatInputs* Inputs =
				AbilitySystem->GetStatInputs(FName(Stat));
			float Sum = 0.0f;
			if (Inputs)
			{
				for (const FCataclysmStatModifier& Modifier : Inputs->Modifiers)
				{
					if (Modifier.Source == ECataclysmModifierSource::PassiveKeystone)
					{
						Sum += Modifier.Value;
					}
				}
			}
			return Sum;
		}
	};

	/** That player at this level, Demonic so the Masochist tree is reachable,
	 *  wearing nothing, refreshed once. */
	FGearedPlayer SpawnAtLevel(UWorld* World, int32 Level)
	{
		FGearedPlayer Made;
		Made.Character = CataclysmPassiveTest::SpawnPossessedPlayer(World);
		if (!Made.Character)
		{
			return Made;
		}
		Made.State = Made.Character->GetPlayerState<ACataclysmPlayerState>();
		Made.Equipment = Made.Character->GetEquipment();
		Made.AbilitySystem = Made.State
			? Made.State->GetCataclysmAbilitySystemComponent() : nullptr;
		if (Made.IsComplete())
		{
			Made.State->SetCreationChoice(FName(TEXT("Greataxe")),
										  FName(TEXT("Demonic")));
			Made.State->SetLevelAndExperience(Level, 0);
			Made.Equipment->RefreshAttributes(Made.AbilitySystem);
		}
		return Made;
	}

	/** What one real node grants per point on one stat, or -1 when the effect
	 *  table has no such row. */
	float PerPointOn(FName Node, const TCHAR* Stat)
	{
		for (const FCataclysmPassiveEffectRow* Effect :
			 UCataclysmPassiveTree::EffectsFor(
				 UCataclysmPassiveTree::LoadEffectTable(), Node))
		{
			if (Effect && Effect->Stat == Stat && Effect->Condition.IsEmpty()
				&& Effect->Scale.IsEmpty() && Effect->MinPoints == 0)
			{
				return Effect->ValuePerPoint;
			}
		}
		return -1.0f;
	}

	/**
	 * What a row with no condition and no point threshold records a point, WHATEVER ITS SCALE.
	 *
	 * FOR WILLING FLESH SINCE THE DEMONIC TREE REWORK (2026-11-24). Its row was a flat "+2% increased Health
	 * Regeneration per point" and is now "+1% per point for every 10% of your maximum health missing": the same stat,
	 * no condition, a scale. These tests read the stat line through `FromTheTreeOn`, which sums each passive
	 * modifier's recorded `Value`, and `UCataclysmPassiveTree` records a row as its value a point times the points
	 * spent whatever its scale (the scale is applied when the stat is evaluated). So what they check -- which points
	 * are on the stat line and which are not -- is unchanged by the scale, and Willing Flesh keeps its place: it is one
	 * of only two nodes the root opens, which is why these tests use it. `PerPointOn` above still refuses a scale, for
	 * Pain Tolerance and every other caller. Found by window tb-w1, where all four failed at this set-up.
	 */
	float PerPointRecordedOn(FName Node, const TCHAR* Stat)
	{
		for (const FCataclysmPassiveEffectRow* Effect :
			 UCataclysmPassiveTree::EffectsFor(
				 UCataclysmPassiveTree::LoadEffectTable(), Node))
		{
			if (Effect && Effect->Stat == Stat && Effect->Condition.IsEmpty() && Effect->MinPoints == 0)
			{
				return Effect->ValuePerPoint;
			}
		}
		return -1.0f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmClassPointsExcessFromTheEndTest,
	"Cataclysm.Passives.ClassPointsFromGear.TheExcessIsTakenFromTheLastNodeFirstTouched",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `UCataclysmPassiveTree::ReducedToPointsEarned`, with no world and no table.
 *
 * Three nodes touched in the order A, B, C and holding 3, 5 and 2. A's third
 * point is spent LAST, after C's, and A is still the first entry: the order is
 * the order of first points. An excess is taken from C, then from B, then from
 * A; no excess returns the same entries; an excess of everything returns none.
 * A capstone at the end gives up its point and its option in the copy, and the
 * allocation handed in keeps both.
 */
bool FCataclysmClassPointsExcessFromTheEndTest::RunTest(const FString&)
{
	const FName A(TEXT("Test_a"));
	const FName B(TEXT("Test_b"));
	const FName C(TEXT("Test_c"));

	FCataclysmPassiveAllocation Spent;
	Spent.Add(A, 2);
	Spent.Add(B, 5);
	Spent.Add(C, 2);
	// THE LAST POINT SPENT GOES INTO THE FIRST NODE TOUCHED.
	Spent.Add(A, 1);

	if (!TestEqual(TEXT("set-up: three entries"), Spent.Nodes.Num(), 3)
		|| !TestEqual(TEXT("set-up: ten points spent"), Spent.Total(), 10)
		|| !TestEqual(TEXT("set-up: A is the first entry though its third point "
						   "was the last point spent"), Spent.Nodes[0].Node, A)
		|| !TestEqual(TEXT("set-up: A holds 3"), Spent.Nodes[0].Points, 3)
		|| !TestEqual(TEXT("set-up: C is the last entry"), Spent.Nodes[2].Node, C))
	{
		return false;
	}

	using FTree = UCataclysmPassiveTree;

	// NO EXCESS: THE SAME ENTRIES IN THE SAME ORDER.
	for (const int32 Earned : {10, 11, 230})
	{
		const FCataclysmPassiveAllocation Same =
			FTree::ReducedToPointsEarned(Spent, Earned);
		TestEqual(*FString::Printf(TEXT("earned %d: three entries"), Earned),
				  Same.Nodes.Num(), 3);
		TestEqual(*FString::Printf(TEXT("earned %d: A keeps 3"), Earned),
				  Same.PointsIn(A), 3);
		TestEqual(*FString::Printf(TEXT("earned %d: B keeps 5"), Earned),
				  Same.PointsIn(B), 5);
		TestEqual(*FString::Printf(TEXT("earned %d: C keeps 2"), Earned),
				  Same.PointsIn(C), 2);
	}

	// AN EXCESS OF ONE COMES OUT OF C, the last node first touched, and not out
	// of A, which holds the last point spent.
	const FCataclysmPassiveAllocation OneOff = FTree::ReducedToPointsEarned(Spent, 9);
	TestEqual(TEXT("earned 9: the total is 9"), OneOff.Total(), 9);
	TestEqual(TEXT("earned 9: C gives up one"), OneOff.PointsIn(C), 1);
	TestEqual(TEXT("earned 9: B keeps 5"), OneOff.PointsIn(B), 5);
	TestEqual(TEXT("earned 9: A keeps 3, though its third point was spent last"),
			  OneOff.PointsIn(A), 3);

	// AN EXCESS LARGER THAN C REACHES INTO B, and C has no entry in the copy.
	const FCataclysmPassiveAllocation ThreeOff =
		FTree::ReducedToPointsEarned(Spent, 7);
	TestEqual(TEXT("earned 7: the total is 7"), ThreeOff.Total(), 7);
	TestEqual(TEXT("earned 7: two entries are left"), ThreeOff.Nodes.Num(), 2);
	TestEqual(TEXT("earned 7: C holds nothing"), ThreeOff.PointsIn(C), 0);
	TestEqual(TEXT("earned 7: B gives up one"), ThreeOff.PointsIn(B), 4);
	TestEqual(TEXT("earned 7: A keeps 3"), ThreeOff.PointsIn(A), 3);

	// AN EXCESS OF EVERYTHING RETURNS NOTHING, and a figure below nought is read
	// as nought.
	TestEqual(TEXT("earned 0: no entry is left"),
			  FTree::ReducedToPointsEarned(Spent, 0).Nodes.Num(), 0);
	TestEqual(TEXT("earned -5: no entry is left"),
			  FTree::ReducedToPointsEarned(Spent, -5).Nodes.Num(), 0);

	// AND THE ALLOCATION HANDED IN IS AS IT WAS AFTER ALL OF THAT.
	TestEqual(TEXT("the allocation handed in still holds ten points"),
			  Spent.Total(), 10);
	TestEqual(TEXT("in three entries"), Spent.Nodes.Num(), 3);

	// A CAPSTONE AT THE END. Its entry holds a point and the option chosen.
	const FName Capstone(TEXT("Test_capstone"));
	FCataclysmPassiveAllocation WithCapstone;
	WithCapstone.Add(A, 4);
	WithCapstone.SetChosenOption(Capstone, 2);
	WithCapstone.Add(Capstone, 1);
	if (!TestEqual(TEXT("set-up: the capstone is the last entry"),
				   WithCapstone.Nodes.Last().Node, Capstone)
		|| !TestEqual(TEXT("set-up: it holds its point"),
					  WithCapstone.PointsIn(Capstone), 1)
		|| !TestEqual(TEXT("set-up: and option 2"),
					  WithCapstone.ChosenOptionIn(Capstone), 2))
	{
		return false;
	}

	const FCataclysmPassiveAllocation NoCapstone =
		FTree::ReducedToPointsEarned(WithCapstone, 4);
	TestEqual(TEXT("in the copy the capstone holds no point"),
			  NoCapstone.PointsIn(Capstone), 0);
	TestEqual(TEXT("and no option, so the copy grants nothing for it"),
			  NoCapstone.ChosenOptionIn(Capstone), 0);
	TestEqual(TEXT("and has no entry at all"), NoCapstone.Nodes.Num(), 1);
	TestEqual(TEXT("the node before it keeps its 4"), NoCapstone.PointsIn(A), 4);
	TestEqual(TEXT("the real allocation still holds the capstone's point"),
			  WithCapstone.PointsIn(Capstone), 1);
	TestEqual(TEXT("and its choice of option 2"),
			  WithCapstone.ChosenOptionIn(Capstone), 2);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmClassPointsRowsRoundDownTest,
	"Cataclysm.Passives.ClassPointsFromGear.EachWornRowIsRoundedDownByItselfAndAddedToThePointsEarned",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * ON THE READER, WITH MODIFIERS MADE BY HAND: rows of 7.9 and 3.9 grant 10, not
 * the 11 their sum rounds down to, and a row the game cannot count grants
 * nothing beside a row of 5. No such row can be worn: a real row is always a
 * whole number, and the generator refuses every shape the game does not count.
 *
 * ON A REAL CHARACTER WEARING THE TWO REAL ROWS: a ring carrying "Gain 5-10
 * class points" rolled to 7 makes it 7 more points earned; a second ring
 * carrying "Gain 3-8 additional class points" rolled to 3 makes it 10 more; a
 * third ring carrying the first row again, rolled to 9, makes it 12 more,
 * because the same benefit on two pieces counts once at the higher roll. The
 * figure is what the last refresh read, it is nought again when the rings come
 * off, and a player state whose pawn is gone reads nought.
 */
bool FCataclysmClassPointsRowsRoundDownTest::RunTest(const FString&)
{
	using namespace CataclysmClassPointsFromGearTest;

	UWorld* World = CataclysmPassiveTest::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FGearedPlayer Player = SpawnAtLevel(World, 10);
	FRealGrantingRow FiveToTen;
	FRealGrantingRow ThreeToEight;
	if (!TestTrue(TEXT("set-up: a possessed player with its parts"),
				  Player.IsComplete())
		|| !FindTheTwoRealRows(*this, FiveToTen, ThreeToEight))
	{
		return false;
	}

	const int32 Before = Player.State->PassivePointsAvailable();
	if (!TestEqual(TEXT("set-up: a level 10 character with no boss kill and no "
						"gear has earned the level's 15"),
				   Before, UCataclysmPassivePoints::FromLevel(10))
		|| !TestEqual(TEXT("set-up: and reads no point from gear"),
					  Player.State->PassivePointsFromGear(), 0))
	{
		return false;
	}

	// THE READER BY ITSELF FIRST, on modifiers made by hand and with no
	// character. This is where rounding down is shown.
	TestEqual(TEXT("worn rows of 7.9 and 3.9 grant 10"),
			  UCataclysmPassivePoints::GrantedByWornRows(
				  WornRows({GrantingRow(7.9f), GrantingRow(3.9f)})), 10);
	TestEqual(TEXT("and no worn row grants none"),
			  UCataclysmPassivePoints::GrantedByWornRows(WornRows({})), 0);

	// ROWS THE GAME CANNOT COUNT, each beside a row of 5 that it can, so a
	// reading of 5 says the other row was seen and left out. On the reader
	// too: the generator refuses each of these, so none can be worn.
	FCataclysmStatModifier Increased = GrantingRow(9.0f);
	Increased.Bucket = ECataclysmStatBucket::Increased;
	FCataclysmStatModifier Conditioned = GrantingRow(9.0f);
	Conditioned.Condition = ECataclysmStatCondition::HealthBelowPercent;
	Conditioned.ConditionValue = 50.0f;
	FCataclysmStatModifier Scaled = GrantingRow(9.0f);
	Scaled.Scale = ECataclysmStatScale::PerClassPointSpent;
	Scaled.ScaleStep = 10.0f;
	const FCataclysmStatModifier BelowOne = GrantingRow(0.9f);
	const FCataclysmStatModifier BelowNought = GrantingRow(-4.0f);
	for (const FCataclysmStatModifier& Uncounted :
		 {Increased, Conditioned, Scaled, BelowOne, BelowNought})
	{
		TestEqual(TEXT("a row that is not flat, or is conditioned, or is "
					   "scaled, or is below 1, grants nothing beside a row of 5"),
				  UCataclysmPassivePoints::GrantedByWornRows(
					  WornRows({GrantingRow(5.0f), Uncounted})), 5);
	}

	// THE REAL ROWS, WORN. A ring carrying the 5 to 10 row, rolled to 7.
	Player.PutOn(ItemGranting(TEXT("Ring_Band"), FiveToTen, 7),
				 ECataclysmGearSlot::Ring1);
	if (!TestFalse(TEXT("set-up: the first ring is on"),
				   Player.Equipment->SlotIsEmpty(ECataclysmGearSlot::Ring1)))
	{
		return false;
	}
	TestEqual(TEXT("the 5 to 10 row at 7: 7 points from gear"),
			  Player.State->PassivePointsFromGear(), 7);
	TestEqual(TEXT("the 5 to 10 row at 7: 7 more points earned"),
			  Player.State->PassivePointsAvailable(), Before + 7);
	TestEqual(TEXT("and nothing is spent, so every point earned is unspent"),
			  Player.State->PassivePointsUnspent(), Before + 7);

	// AND A SECOND RING CARRYING THE OTHER ROW, rolled to 3. Two different
	// enchantments, so both count.
	Player.PutOn(ItemGranting(TEXT("Ring_Band"), ThreeToEight, 3),
				 ECataclysmGearSlot::Ring2);
	TestEqual(TEXT("with the 3 to 8 row at 3 beside it: 10 more points earned"),
			  Player.State->PassivePointsAvailable(), Before + 10);

	// AND A THIRD RING CARRYING THE FIRST ROW AGAIN, rolled to 9. The same
	// benefit on two pieces counts once, at the higher roll: 9 and 3, not 7
	// and 9 and 3.
	Player.PutOn(ItemGranting(TEXT("Ring_Band"), FiveToTen, 9),
				 ECataclysmGearSlot::Ring3);
	TestEqual(TEXT("the 5 to 10 row on two rings, at 7 and at 9, counts once at "
				   "9: 12 more points earned, not 19"),
			  Player.State->PassivePointsAvailable(), Before + 12);
	Player.TakeOff(ECataclysmGearSlot::Ring3);
	Player.TakeOff(ECataclysmGearSlot::Ring2);
	if (!TestEqual(TEXT("set-up: with the second and third rings off it is 7 "
						"more again"),
				   Player.State->PassivePointsAvailable(), Before + 7))
	{
		return false;
	}

	// THE FIGURE IS WHAT THE LAST REFRESH READ. Switching the ring's slot off
	// announces nothing and refreshes nothing, so the figure stays; the next
	// refresh reads the slot as empty.
	Player.Equipment->SetDisabledSlot(ECataclysmGearSlot::Ring1);
	TestEqual(TEXT("before the refresh the figure is still the last refresh's"),
			  Player.State->PassivePointsFromGear(), 7);
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("and after it the ring in the switched-off slot grants nothing"),
			  Player.State->PassivePointsAvailable(), Before);
	Player.Equipment->SetDisabledSlot(ECataclysmGearSlot::Count);

	// AND THE RING TAKEN OFF GRANTS NOTHING.
	Player.TakeOff(ECataclysmGearSlot::Ring1);
	TestEqual(TEXT("with every ring off, the points earned are the level's"),
			  Player.State->PassivePointsAvailable(), Before);

	// A PLAYER STATE WITH NO PAWN READS NOUGHT, one that never had a pawn and
	// one whose pawn was wearing a granting row when it was destroyed.
	ACataclysmPlayerState* Alone = World->SpawnActor<ACataclysmPlayerState>();
	if (TestNotNull(TEXT("a player state with no pawn"), Alone))
	{
		TestEqual(TEXT("a player state that never had a pawn reads no point "
					   "from gear"), Alone->PassivePointsFromGear(), 0);
	}

	Player.PutOn(ItemGranting(TEXT("Ring_Band"), FiveToTen, 7),
				 ECataclysmGearSlot::Ring1);
	if (!TestEqual(TEXT("set-up: the pawn wears the 5 to 10 row at 7 again"),
				   Player.State->PassivePointsAvailable(), Before + 7))
	{
		return false;
	}
	Player.Character->Destroy();
	TestNull(TEXT("the player state holds no pawn once its pawn is destroyed"),
			 Player.State->GetPawn());
	TestEqual(TEXT("and reads no point from the gear that pawn wore"),
			  Player.State->PassivePointsAvailable(), Before);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmClassPointsGearComesOffTest,
	"Cataclysm.Passives.ClassPointsFromGear.PointsSpentWithGearStaySpentAndAddNothingWhileItIsOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Through the real refresh, on a real level 10 character with the real tables.
 *
 * It spends its 15 points in three Masochist nodes. A ring carrying the real
 * row "Gain 5-10 class points", rolled to 7, grants 7 more and it spends 6 of
 * them in Willing Flesh, the last node first touched, through
 * `SpendPassivePoint`. The ring comes off: all 21 points are still spent,
 * Willing Flesh's increase to health regeneration is off the stat line, Pain
 * Tolerance's increase to maximum health is still on it, and the scale
 * `class_points_spent` still reads 21. A ring carrying the other real row,
 * "Gain 3-8 additional class points", rolled to 3, puts three of the six back.
 * The first ring goes back on and all six count again with no other act.
 *
 * THE ROWS ARE 7 AND 3 WHERE THIS TEST ONCE WORE MADE-UP ROWS OF 7.9 AND 3.9. A
 * real row is always a whole number, so every figure below is as it was: 22
 * earned with the first ring, 18 with the second.
 */
bool FCataclysmClassPointsGearComesOffTest::RunTest(const FString&)
{
	using namespace CataclysmClassPointsFromGearTest;

	UWorld* World = CataclysmPassiveTest::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FGearedPlayer Player = SpawnAtLevel(World, 10);
	FRealGrantingRow FiveToTen;
	FRealGrantingRow ThreeToEight;
	if (!TestTrue(TEXT("set-up: a possessed player with its parts"),
				  Player.IsComplete())
		|| !FindTheTwoRealRows(*this, FiveToTen, ThreeToEight))
	{
		return false;
	}
	const FCataclysmItem RingOfSeven = ItemGranting(TEXT("Ring_Band"), FiveToTen, 7);
	const FCataclysmItem RingOfThree =
		ItemGranting(TEXT("Ring_Band"), ThreeToEight, 3);

	// WHAT THE TWO NODES ARE AUTHORED AS, read from the table the game loads.
	const float HealthPerPoint = PerPointOn(PainTolerance, TEXT("max_health"));
	const float RegenPerPoint = PerPointRecordedOn(WillingFlesh, TEXT("health_regen"));
	if (!TestTrue(TEXT("set-up: Pain Tolerance has an unconditioned row on "
					   "max_health worth something a point"), HealthPerPoint > 0.0f)
		|| !TestTrue(TEXT("set-up: Willing Flesh has a row with no condition on "
						  "health_regen worth something a point"),
					 RegenPerPoint > 0.0f))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	if (!TestEqual(TEXT("set-up: a level 10 character has earned 15"),
				   Player.State->PassivePointsAvailable(), 15)
		|| !TestTrue(TEXT("set-up: and reaches the Masochist tree"),
					 Player.State->ReachableTrees().Contains(TEXT("Masochist"))))
	{
		return false;
	}

	// THE LEVEL'S 15 POINTS: the root, Pain Tolerance in full, and two in the
	// node Pain Tolerance opens.
	FCataclysmPassiveAllocation Levels;
	Levels.Add(Root, 1);
	Levels.Add(PainTolerance, 12);
	Levels.Add(Resonance, 2);
	Player.State->SetPassiveAllocation(Levels, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);

	if (!TestEqual(TEXT("set-up: 15 points are spent"),
				   Player.State->GetPassiveAllocation().Total(), 15)
		|| !TestEqual(TEXT("set-up: none is unspent"),
					  Player.State->PassivePointsUnspent(), 0)
		|| !TestEqual(TEXT("set-up: Pain Tolerance's 12 points are on the stat "
						   "line as its increase to maximum health"),
					  Player.FromTheTreeOn(TEXT("max_health")),
					  12.0f * HealthPerPoint, 0.001f)
		|| !TestEqual(TEXT("set-up: and the tree puts nothing on health "
						   "regeneration yet"),
					  Player.FromTheTreeOn(TEXT("health_regen")), 0.0f, 0.001f))
	{
		return false;
	}

	FString Reason;
	TestFalse(TEXT("with every point spent, Willing Flesh is refused"),
			  Player.State->SpendPassivePoint(WillingFlesh, Reason));
	TestEqual(TEXT("in the words for a character with nothing left"), Reason,
			  FString(TEXT("No passive points left. 15 earned and all of them "
						   "spent.")));

	// THE GEAR GOES ON AND ITS POINTS ARE SPENT, one at a time, as a player does.
	Player.PutOn(RingOfSeven, ECataclysmGearSlot::Ring1);
	if (!TestFalse(TEXT("set-up: the ring is on"),
				   Player.Equipment->SlotIsEmpty(ECataclysmGearSlot::Ring1))
		|| !TestEqual(TEXT("set-up: the 5 to 10 row at 7 makes it 22 earned"),
					  Player.State->PassivePointsAvailable(), 22))
	{
		return false;
	}
	for (int32 Point = 1; Point <= 6; ++Point)
	{
		Reason.Empty();
		if (!TestTrue(*FString::Printf(TEXT("point %d of 6 goes into Willing "
											"Flesh"), Point),
					  Player.State->SpendPassivePoint(WillingFlesh, Reason)))
		{
			AddError(Reason);
			return false;
		}
	}

	const FCataclysmPassiveAllocation& Held = Player.State->GetPassiveAllocation();
	if (!TestEqual(TEXT("set-up: 21 points are spent"), Held.Total(), 21)
		|| !TestEqual(TEXT("set-up: Willing Flesh is the last node first touched"),
					  Held.Nodes.Last().Node, WillingFlesh)
		|| !TestEqual(TEXT("set-up: and holds 6"), Held.Nodes.Last().Points, 6))
	{
		return false;
	}
	TestEqual(TEXT("with the gear on, Willing Flesh's 6 points are on the stat "
				   "line as its increase to health regeneration"),
			  Player.FromTheTreeOn(TEXT("health_regen")), 6.0f * RegenPerPoint,
			  0.001f);
	TestEqual(TEXT("and no point adds nothing"),
			  Player.State->PassivePointsAddingNothing(), 0);

	// THE GEAR COMES OFF.
	Player.TakeOff(ECataclysmGearSlot::Ring1);
	TestEqual(TEXT("gear off: 15 are earned again"),
			  Player.State->PassivePointsAvailable(), 15);
	TestEqual(TEXT("gear off: all 21 points are still spent"),
			  Player.State->GetPassiveAllocation().Total(), 21);
	TestEqual(TEXT("gear off: Willing Flesh still holds its 6 on the character"),
			  Player.State->GetPassiveAllocation().PointsIn(WillingFlesh), 6);
	TestEqual(TEXT("gear off: 6 spent points add nothing"),
			  Player.State->PassivePointsAddingNothing(), 6);
	TestEqual(TEXT("gear off: and none is unspent, not minus 6"),
			  Player.State->PassivePointsUnspent(), 0);
	TestEqual(TEXT("gear off: the stat line holds nothing of what Willing "
				   "Flesh, the last node first touched, gave"),
			  Player.FromTheTreeOn(TEXT("health_regen")), 0.0f, 0.001f);
	TestEqual(TEXT("gear off: Pain Tolerance, touched earlier, is still on the "
				   "stat line in full"),
			  Player.FromTheTreeOn(TEXT("max_health")), 12.0f * HealthPerPoint,
			  0.001f);
	TestEqual(TEXT("gear off: class_points_spent still counts every point, the "
				   "6 that add nothing included"),
			  Player.AbilitySystem->CurrentConditions().ClassPointsSpent, 21);

	// SPENDING IS REFUSED WHILE MORE IS SPENT THAN EARNED, in a sentence that
	// says why. Resonance holds 2 of 12 and is open, so nothing else refuses it.
	Reason.Empty();
	TestFalse(TEXT("gear off: a point into Cataclysmic Resonance is refused"),
			  Player.State->SpendPassivePoint(Resonance, Reason));
	TestEqual(TEXT("gear off: and the refusal says how many are spent and "
				   "earned, and why"), Reason,
			  FString(TEXT("No passive points left. 21 are spent and 15 are "
						   "earned, so 6 spent points add nothing: gear that "
						   "granted points is no longer worn. Nothing can be "
						   "spent until that gear is worn again or 7 more are "
						   "earned.")));
	TestEqual(TEXT("gear off: the refused point was not spent"),
			  Player.State->GetPassiveAllocation().Total(), 21);

	// A SMALLER ROW PUTS BACK AS MANY POINTS AS IT GRANTS: the other real row
	// at 3, so 18 are earned and three of Willing Flesh's six count.
	Player.PutOn(RingOfThree, ECataclysmGearSlot::Ring1);
	TestEqual(TEXT("the 3 to 8 row at 3: 3 of Willing Flesh's 6 points are on the "
				   "stat line"),
			  Player.FromTheTreeOn(TEXT("health_regen")), 3.0f * RegenPerPoint,
			  0.001f);
	TestEqual(TEXT("the 3 to 8 row at 3: 3 spent points add nothing"),
			  Player.State->PassivePointsAddingNothing(), 3);

	// THE FIRST ROW GOES BACK ON, AND NOTHING ELSE IS DONE.
	Player.PutOn(RingOfSeven, ECataclysmGearSlot::Ring1);
	TestEqual(TEXT("gear back on: all 6 of Willing Flesh's points are on the "
				   "stat line again"),
			  Player.FromTheTreeOn(TEXT("health_regen")), 6.0f * RegenPerPoint,
			  0.001f);
	TestEqual(TEXT("gear back on: Pain Tolerance is as it was"),
			  Player.FromTheTreeOn(TEXT("max_health")), 12.0f * HealthPerPoint,
			  0.001f);
	TestEqual(TEXT("gear back on: no point adds nothing"),
			  Player.State->PassivePointsAddingNothing(), 0);
	TestEqual(TEXT("gear back on: 21 are spent, as they were throughout"),
			  Player.State->GetPassiveAllocation().Total(), 21);

	// AND SPENDING IS ALLOWED AGAIN, for the one point of the seven not spent.
	Reason.Empty();
	if (!TestTrue(TEXT("gear back on: the 22nd point goes into Cataclysmic "
					   "Resonance"),
				  Player.State->SpendPassivePoint(Resonance, Reason)))
	{
		AddError(Reason);
	}
	TestEqual(TEXT("gear back on: which makes 22 spent"),
			  Player.State->GetPassiveAllocation().Total(), 22);

	return true;
}

namespace CataclysmClassPointsFromGearTest
{
	/**
	 * On a level 10 character that already wears gear granting 7 class points,
	 * so that 22 are earned: 21 points spent, as play spends them.
	 *
	 * THE LEVEL'S 15 ARE HANDED OVER in three nodes, which the level pays for,
	 * so `SetPassiveAllocation` records nothing. THE GEAR'S ARE SPENT THROUGH
	 * `SpendPassivePoint`, 6 of the 7, one at a time, in Willing Flesh, which
	 * becomes the last node first touched. Ruled 2026-10-10: an excess must be
	 * made this way, because a handed allocation counts as paid for.
	 *
	 * Every step is checked; false means the set-up did not hold and the test
	 * should stop.
	 */
	bool SpendTheLevelsPointsAndSixOfTheGears(FAutomationTestBase& Test,
											  const FGearedPlayer& Player)
	{
		if (!Test.TestEqual(TEXT("set-up: 22 are earned, the level's 15 and the "
								 "gear's 7"),
							Player.State->PassivePointsAvailable(), 22))
		{
			return false;
		}

		FCataclysmPassiveAllocation Levels;
		Levels.Add(Root, 1);
		Levels.Add(PainTolerance, 12);
		Levels.Add(Resonance, 2);
		Player.State->SetPassiveAllocation(Levels, TArray<FName>());
		if (!Test.TestEqual(TEXT("set-up: the level pays for all 15 points handed "
								 "over, so none is recorded as handed above it"),
							Player.State->PassivePointsAnAllocationWasHandedWith(), 0)
			|| !Test.TestEqual(TEXT("set-up: 22 are still earned"),
							   Player.State->PassivePointsAvailable(), 22))
		{
			return false;
		}

		for (int32 Point = 1; Point <= 6; ++Point)
		{
			FString Reason;
			if (!Test.TestTrue(*FString::Printf(TEXT("set-up: point %d of 6 goes "
													 "into Willing Flesh"), Point),
							   Player.State->SpendPassivePoint(WillingFlesh, Reason)))
			{
				Test.AddError(Reason);
				return false;
			}
		}

		const FCataclysmPassiveAllocation& Held = Player.State->GetPassiveAllocation();
		return Test.TestEqual(TEXT("set-up: 21 points are spent"), Held.Total(), 21)
			&& Test.TestEqual(TEXT("set-up: Willing Flesh is the last node first "
								   "touched"), Held.Nodes.Last().Node, WillingFlesh)
			&& Test.TestEqual(TEXT("set-up: and holds 6"), Held.Nodes.Last().Points, 6)
			&& Test.TestEqual(TEXT("set-up: no point adds nothing"),
							  Player.State->PassivePointsAddingNothing(), 0);
	}

	/**
	 * This many points in basic nodes of the real Ravager tree, each node taken
	 * to its own maximum in the order the node table holds them. Basic nodes
	 * only: no keystone and no capstone. False when the tree's basic nodes do
	 * not hold that many.
	 *
	 * WHAT IT IS FOR. `Ravager_capstone_200` opens at 200 points spent in its
	 * tree, and the test below takes it through `ChoosePassiveOption`, which
	 * asks that.
	 */
	bool FillRavagerBasicNodes(const UDataTable* NodeTable, int32 Points,
							   FCataclysmPassiveAllocation& Out)
	{
		if (!NodeTable)
		{
			return false;
		}
		int32 Placed = 0;
		for (const TPair<FName, uint8*>& Pair : NodeTable->GetRowMap())
		{
			if (Placed >= Points)
			{
				break;
			}
			const FCataclysmPassiveNodeRow* Row =
				reinterpret_cast<const FCataclysmPassiveNodeRow*>(Pair.Value);
			if (!Row || Row->Tree != TEXT("Ravager") || Row->Kind != TEXT("basic")
				|| Row->MaxPoints <= 0)
			{
				continue;
			}
			const int32 Take = FMath::Min(Row->MaxPoints, Points - Placed);
			Out.Add(Pair.Key, Take);
			Placed += Take;
		}
		return Placed == Points;
	}

	/**
	 * A level 10 character holding, in the first weapon slot, a Greatsword that
	 * CARRIES the real row "Gain 5-10 class points" rolled to 7, and 21 points
	 * spent: the level's 15 handed over in three nodes, and 6 of the weapon's 7
	 * spent in Willing Flesh, the last node first touched, through
	 * `SpendPassivePoint` with the weapon held. Every step is checked; false
	 * means the set-up did not hold and the test should stop.
	 *
	 * THE ROW IS ON THE WEAPON, so whatever the game does with that item it does
	 * with the row. The row carries no slot tag, so the drop rules allow it on a
	 * weapon as on any other item (`UCataclysmDropRoll::EnchantmentSuitsSlot`).
	 *
	 * @param OutRegenPerPoint  what Willing Flesh grants per point on health_regen
	 */
	bool HoldAGrantingGreatswordWithItsPointsSpent(FAutomationTestBase& Test,
												   const FGearedPlayer& Player,
												   float& OutRegenPerPoint)
	{
		OutRegenPerPoint = PerPointRecordedOn(WillingFlesh, TEXT("health_regen"));
		if (!Test.TestTrue(TEXT("set-up: Willing Flesh has a row with no condition "
								"on health_regen worth something a point"),
						   OutRegenPerPoint > 0.0f))
		{
			return false;
		}

		FRealGrantingRow FiveToTen;
		FRealGrantingRow ThreeToEight;
		if (!FindTheTwoRealRows(Test, FiveToTen, ThreeToEight))
		{
			return false;
		}

		FCataclysmItem Greatsword =
			ItemGranting(TEXT("Weapon_Greatsword"), FiveToTen, 7);
		Greatsword.GearLevel = 10;
		Player.PutOn(Greatsword, ECataclysmGearSlot::Weapon1);
		const FCataclysmItem* Held =
			Player.Equipment->EquippedAt(ECataclysmGearSlot::Weapon1);
		if (!Test.TestTrue(TEXT("set-up: the Greatsword is in the first weapon slot"),
						   Held && Held->Base == Greatsword.Base)
			|| !Test.TestEqual(TEXT("set-up: the weapon's 5 to 10 row at 7 makes it "
									"22 earned"),
							   Player.State->PassivePointsAvailable(), 22))
		{
			return false;
		}

		return SpendTheLevelsPointsAndSixOfTheGears(Test, Player)
			&& Test.TestEqual(TEXT("set-up: Willing Flesh's 6 points are on the "
								   "stat line"),
							  Player.FromTheTreeOn(TEXT("health_regen")),
							  6.0f * OutRegenPerPoint, 0.001f);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmClassPointsPlantedWeaponTest,
	"Cataclysm.Passives.ClassPointsFromGear.AWeaponPlantedInTheGroundStillGrantsItsClassPoints",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Ruled 2026-10-09 (J5a). A character whose weapon grants class points, with
 * those points spent, plants the weapon in the ground. The weapon's attack
 * damage is left out, as it is for every planted weapon, and its class points
 * are not: no point adds nothing and the stat line keeps what the last node
 * first touched gave. The same holds at a refresh while it stands and after it
 * is destroyed.
 *
 * STANDING: the character at the origin, the weapon planted 3 m along X.
 */
bool FCataclysmClassPointsPlantedWeaponTest::RunTest(const FString&)
{
	using namespace CataclysmClassPointsFromGearTest;

	UWorld* World = CataclysmPassiveTest::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FGearedPlayer Player = SpawnAtLevel(World, 10);
	float RegenPerPoint = 0.0f;
	if (!TestTrue(TEXT("set-up: a possessed player with its parts"),
				  Player.IsComplete())
		|| !HoldAGrantingGreatswordWithItsPointsSpent(*this, Player, RegenPerPoint))
	{
		return false;
	}

	const FGameplayAttribute Damage =
		UCataclysmCombatAttributeSet::GetAttackDamageAttribute();
	const float Armed = Player.AbilitySystem->GetNumericAttribute(Damage);

	// PLANTED. Nothing here refreshes the stats by hand: the weapon going into
	// the ground does.
	ACataclysmPlantedWeapon* Sword = ACataclysmPlantedWeapon::Plant(
		Player.Character, FVector(300.0f, 0.0f, 0.0f), TEXT("Greatsword"), nullptr,
		0.0f);
	if (!TestNotNull(TEXT("set-up: the weapon stands in the ground"), Sword)
		|| !TestTrue(TEXT("set-up: and the character fights unarmed"),
					 ACataclysmPlantedWeapon::LeavesUnarmed(Player.Character))
		|| !TestTrue(TEXT("set-up: the planted weapon's attack damage is left "
						  "out, so the stat line is one made without the weapon"),
					 Player.AbilitySystem->GetNumericAttribute(Damage) < Armed))
	{
		return false;
	}

	TestEqual(TEXT("planted: the weapon still grants its 7 class points"),
			  Player.State->PassivePointsFromGear(), 7);
	TestEqual(TEXT("planted: 22 are earned, as before"),
			  Player.State->PassivePointsAvailable(), 22);
	TestEqual(TEXT("planted: no point adds nothing"),
			  Player.State->PassivePointsAddingNothing(), 0);
	TestEqual(TEXT("planted: the stat line keeps what Willing Flesh, the last "
				   "node first touched, gave"),
			  Player.FromTheTreeOn(TEXT("health_regen")), 6.0f * RegenPerPoint,
			  0.001f);

	// ANY OTHER REFRESH WHILE IT STANDS FINDS THE SAME.
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("a refresh while it stands: no point adds nothing"),
			  Player.State->PassivePointsAddingNothing(), 0);
	TestTrue(TEXT("a refresh while it stands: the weapon's attack damage is "
				  "still left out"),
			 Player.AbilitySystem->GetNumericAttribute(Damage) < Armed);

	Sword->Destroy();
	TestEqual(TEXT("out of the ground: 22 are earned"),
			  Player.State->PassivePointsAvailable(), 22);
	TestEqual(TEXT("out of the ground: the weapon's attack damage is back"),
			  Player.AbilitySystem->GetNumericAttribute(Damage), Armed, 0.05f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmClassPointsSlotSwitchedOffTest,
	"Cataclysm.Passives.ClassPointsFromGear.ASlotAFloorRuleSwitchedOffGrantsNoClassPoints",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Ruled 2026-10-09 (J5b): as built. The same character and weapon as the test
 * above. The slot the weapon is in is switched off, as `Famine_Scarcity` does
 * when a floor begins: the weapon grants no class point, 6 spent points add
 * nothing, and what the last node first touched gave is off the stat line. THE
 * CONTROL is a different slot switched off, which changes nothing. Switching
 * no slot off puts everything back.
 */
bool FCataclysmClassPointsSlotSwitchedOffTest::RunTest(const FString&)
{
	using namespace CataclysmClassPointsFromGearTest;

	UWorld* World = CataclysmPassiveTest::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FGearedPlayer Player = SpawnAtLevel(World, 10);
	float RegenPerPoint = 0.0f;
	if (!TestTrue(TEXT("set-up: a possessed player with its parts"),
				  Player.IsComplete())
		|| !HoldAGrantingGreatswordWithItsPointsSpent(*this, Player, RegenPerPoint))
	{
		return false;
	}

	// THE CONTROL FIRST: ANOTHER SLOT OFF.
	Player.Equipment->SetDisabledSlot(ECataclysmGearSlot::Boots);
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("the boots slot off: the weapon still grants its points"),
			  Player.State->PassivePointsAvailable(), 22);
	TestEqual(TEXT("the boots slot off: no point adds nothing"),
			  Player.State->PassivePointsAddingNothing(), 0);

	Player.Equipment->SetDisabledSlot(ECataclysmGearSlot::Weapon1);
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("the weapon's slot off: it grants no class point"),
			  Player.State->PassivePointsFromGear(), 0);
	TestEqual(TEXT("the weapon's slot off: 15 are earned"),
			  Player.State->PassivePointsAvailable(), 15);
	TestEqual(TEXT("the weapon's slot off: all 21 points are still spent"),
			  Player.State->GetPassiveAllocation().Total(), 21);
	TestEqual(TEXT("the weapon's slot off: 6 spent points add nothing"),
			  Player.State->PassivePointsAddingNothing(), 6);
	TestEqual(TEXT("the weapon's slot off: the stat line holds nothing of what "
				   "Willing Flesh gave"),
			  Player.FromTheTreeOn(TEXT("health_regen")), 0.0f, 0.001f);

	Player.Equipment->SetDisabledSlot(ECataclysmGearSlot::Count);
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("no slot off: no point adds nothing"),
			  Player.State->PassivePointsAddingNothing(), 0);
	TestEqual(TEXT("no slot off: Willing Flesh's 6 points are on the stat line "
				   "again"),
			  Player.FromTheTreeOn(TEXT("health_regen")), 6.0f * RegenPerPoint,
			  0.001f);

	return true;
}

namespace CataclysmClassPointsFromGearTest
{
	/**
	 * The largest number any ability this character holds was granted under.
	 *
	 * WHAT IT COUNTS. The engine numbers every granted ability from one counter
	 * that only rises (`FGameplayAbilitySpecHandle::GenerateNewHandle`), and a
	 * handle's text ends with that number. So the difference between two readings of this,
	 * with nothing else granting in between, is how many abilities were granted
	 * between them. The number of abilities HELD cannot count that: filling the
	 * ability slots takes every one back before it grants again, so the number
	 * held is the same after one fill as after two.
	 */
	int32 HighestGrantNumber(const UCataclysmAbilitySystemComponent* AbilitySystem)
	{
		int32 Highest = 0;
		for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
		{
			if (Spec.Handle.IsValid())
			{
				// THE NUMBER AFTER THE LAST '-'. Up to Unreal 5.8 `ToString` printed the bare number; from 5.9 it
				// prints "valid-<server id>-<number>" (FGloballyUniqueHandleBase), which parsed whole is 0, so every
				// reading was 0 and the count of grants was 0 (the 5.9 trial's whole run, 2026-12-17). The number is
				// the counter itself, with the server id in a field of its own. Read from the text because
				// `GetHandleValue` is protected in 5.9; with no '-' the whole text is the number, as in 5.8.
				const FString Text = Spec.Handle.ToString();
				int32 LastDash = INDEX_NONE;
				const FString Number = Text.FindLastChar(TEXT('-'), LastDash) ? Text.RightChop(LastDash + 1) : Text;
				Highest = FMath::Max(Highest, static_cast<int32>(FCString::Atoi64(*Number)));
			}
		}
		return Highest;
	}

	/**
	 * The abilities the weapon slots granted, by handle: one filling of the ability slots. Issue #3215: since a change
	 * of gear that changes no skill grants nothing, one filling is counted here rather than measured by such a change.
	 */
	TSet<FGameplayAbilitySpecHandle> SlotSkillsGranted(const UCataclysmAbilitySystemComponent* AbilitySystem)
	{
		TSet<FGameplayAbilitySpecHandle> Out;
		for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
		{
			const UObject* Source = Spec.SourceObject.Get();
			if (Spec.Handle.IsValid() && Source && Source->IsA<UCataclysmWeaponSlotsComponent>())
			{
				Out.Add(Spec.Handle);
			}
		}
		return Out;
	}

	/** The base of what is worn in one slot, or none. */
	FName BaseIn(const UCataclysmEquipmentComponent* Equipment, ECataclysmGearSlot Slot)
	{
		const FCataclysmItem* Item = Equipment->EquippedAt(Slot);
		return Item ? Item->Base : FName(NAME_None);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmClassPointsSecondWeaponHandedBackTest,
	"Cataclysm.Passives.ClassPointsFromGear.TakingOffGearThatPaidForBothHandsFullHandsTheSecondWeaponBackInThatChange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Ruled 2026-10-10 (J3). A level 100 character that has defeated five bosses
 * has earned 200 points and has 201 spent: 200 in basic nodes of the real
 * Ravager tree, and the last in the real capstone `Ravager_capstone_200` with
 * its second option, Both Hands Full. The 201st point counts only because the
 * boots it wears carry the real row "Gain 5-10 class points", rolled to 7. It
 * holds a Greatsword and a Greataxe.
 *
 * THE 200 ARE HANDED OVER AND THE CAPSTONE IS TAKEN AS A PLAYER TAKES IT. Ruled
 * 2026-10-10. The level and the five bosses, handed in the same call, pay for
 * all 200, so `SetPassiveAllocation` records nothing. The capstone's point is
 * spent through `ChoosePassiveOption` with the boots on, which is why the
 * character is level 100: that function refuses the capstone below 200 points
 * spent in its tree. This test once handed over 16 points at level 10, one
 * above the level; a handed allocation now counts as paid for, and the boots
 * coming off would have changed nothing.
 *
 * THE CONTROL COMES FIRST: with the boots on, putting a ring on hands nothing
 * back. Then the boots come off, by one call. When that call returns, the
 * Greataxe is in the bag, the Greatsword is still held, and the stat line no
 * longer holds the option. AS MANY ABILITIES WERE GRANTED IN THAT CHANGE AS IN A
 * CHANGE OF GEAR THAT HANDS NOTHING BACK, which is the boots going on again
 * with the same one weapon held: the ability slots were filled once.
 *
 * THE BAG CASE ONLY. The floor case is `Cataclysm.BothHandsFull.
 * LosingTheOptionReturnsTheSecondToTheBagOrTheFloor`'s.
 */
bool FCataclysmClassPointsSecondWeaponHandedBackTest::RunTest(const FString&)
{
	using namespace CataclysmClassPointsFromGearTest;

	UWorld* World = CataclysmPassiveTest::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FGearedPlayer Player = SpawnAtLevel(World, 100);
	UCataclysmInventoryComponent* Bag =
		Player.Character ? Player.Character->GetInventory() : nullptr;
	FRealGrantingRow FiveToTen;
	FRealGrantingRow ThreeToEight;
	if (!TestTrue(TEXT("set-up: a possessed player with its parts"),
				  Player.IsComplete())
		|| !TestNotNull(TEXT("set-up: and a bag"), Bag)
		|| !FindTheTwoRealRows(*this, FiveToTen, ThreeToEight))
	{
		return false;
	}

	const FName Greatsword(TEXT("Weapon_Greatsword"));
	const FName Greataxe(TEXT("Weapon_Greataxe"));
	const FName Capstone(TEXT("Ravager_capstone_200"));
	const auto Of = [](const TCHAR* Base)
	{
		FCataclysmItem Item;
		Item.Base = FName(Base);
		return Item;
	};
	FCataclysmItem Removed;
	FCataclysmItem AlsoRemoved;

	// THE GREATSWORD FIRST, over whatever weapon the character started with, so
	// the character is never without a weapon. Without the option a two-handed
	// weapon takes both hands. Then the boots that carry the real row.
	Player.Equipment->EquipInto(Of(*Greatsword.ToString()), ECataclysmGearSlot::Weapon1,
								Removed, AlsoRemoved);
	Player.Equipment->EquipInto(ItemGranting(TEXT("Boots_Sabatons"), FiveToTen, 7),
								ECataclysmGearSlot::Boots, Removed, AlsoRemoved);
	if (!TestFalse(TEXT("set-up: the boots are on"),
				   Player.Equipment->SlotIsEmpty(ECataclysmGearSlot::Boots))
		|| !TestEqual(TEXT("set-up: their 5 to 10 row at 7 makes it 157 earned, the "
						   "level's 150 and the boots' 7"),
					  Player.State->PassivePointsAvailable(), 157))
	{
		return false;
	}

	// TWO HUNDRED POINTS IN THE RAVAGER TREE, HANDED OVER WITH FIVE BOSSES. A
	// level 100 character with five first boss kills has earned 200, so the
	// level and the bosses pay for every point handed over and nothing is
	// recorded as handed above them.
	FCataclysmPassiveAllocation Paid;
	if (!TestTrue(TEXT("set-up: the Ravager tree's basic nodes hold 200 points"),
				  FillRavagerBasicNodes(UCataclysmPassiveTree::LoadNodeTable(), 200,
										Paid)))
	{
		AddError(TEXT("If the node table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}
	TArray<FName> FiveBosses;
	for (int32 Boss = 1; Boss <= 5; ++Boss)
	{
		FiveBosses.Add(FName(*FString::Printf(TEXT("Test_boss_%d"), Boss)));
	}
	Player.State->SetPassiveAllocation(Paid, FiveBosses);
	if (!TestEqual(TEXT("set-up: 200 points are spent"),
				   Player.State->GetPassiveAllocation().Total(), 200)
		|| !TestEqual(TEXT("set-up: the level and the five bosses pay for all of "
						   "them, so none is recorded as handed above them"),
					  Player.State->PassivePointsAnAllocationWasHandedWith(), 0)
		|| !TestEqual(TEXT("set-up: 207 are earned, 200 and the boots' 7"),
					  Player.State->PassivePointsAvailable(), 207)
		|| !TestFalse(TEXT("set-up: before the capstone is taken the stat line "
						   "does not hold Both Hands Full"),
					  Player.Equipment->MayHoldTwoTwoHanded()))
	{
		return false;
	}

	// THE 201ST POINT, THE CAPSTONE'S, SPENT AS A PLAYER SPENDS IT: the option
	// is chosen and the point goes in with it, with the boots on.
	FString Refusal;
	if (!TestTrue(TEXT("set-up: Both Hands Full is chosen and the capstone taken"),
				  Player.State->ChoosePassiveOption(Capstone, 2, Refusal)))
	{
		AddError(Refusal);
		return false;
	}
	if (!TestEqual(TEXT("set-up: 201 points are spent"),
				   Player.State->GetPassiveAllocation().Total(), 201)
		|| !TestEqual(TEXT("set-up: the capstone holds option 2"),
					  Player.State->GetPassiveAllocation().ChosenOptionIn(Capstone), 2)
		|| !TestEqual(TEXT("set-up: the capstone is the last node first touched"),
					  Player.State->GetPassiveAllocation().Nodes.Last().Node, Capstone)
		|| !TestEqual(TEXT("set-up: no point adds nothing"),
					  Player.State->PassivePointsAddingNothing(), 0)
		|| !TestTrue(TEXT("set-up: the stat line holds Both Hands Full"),
					 Player.Equipment->MayHoldTwoTwoHanded()))
	{
		return false;
	}

	// AND THE GREATAXE IN THE OTHER HAND, which the option allows.
	Player.Equipment->EquipInto(Of(*Greataxe.ToString()), ECataclysmGearSlot::Weapon2,
								Removed, AlsoRemoved);
	if (!TestEqual(TEXT("set-up: the Greatsword is in the first hand"),
				   BaseIn(Player.Equipment, ECataclysmGearSlot::Weapon1), Greatsword)
		|| !TestEqual(TEXT("set-up: the Greataxe is in the second hand"),
					  BaseIn(Player.Equipment, ECataclysmGearSlot::Weapon2), Greataxe))
	{
		return false;
	}

	// THE CONTROL: THE OPTION IS KEPT, AND ANOTHER CHANGE OF GEAR HANDS NOTHING
	// BACK. A ring goes on.
	const int32 CarriedBeforeTheRing = Bag->NumItems();
	Player.Equipment->EquipInto(Of(TEXT("Ring_Band")), ECataclysmGearSlot::Ring1,
								Removed, AlsoRemoved);
	if (!TestFalse(TEXT("control set-up: the ring is on"),
				   Player.Equipment->SlotIsEmpty(ECataclysmGearSlot::Ring1)))
	{
		return false;
	}
	TestEqual(TEXT("control: with the boots on, the Greataxe is still in the "
				   "second hand after the ring goes on"),
			  BaseIn(Player.Equipment, ECataclysmGearSlot::Weapon2), Greataxe);
	TestEqual(TEXT("control: and nothing went to the bag"), Bag->NumItems(),
			  CarriedBeforeTheRing);
	TestTrue(TEXT("control: and the stat line still holds the option"),
			 Player.Equipment->MayHoldTwoTwoHanded());

	// THE BOOTS COME OFF, BY ONE CALL. Everything below is read as that call
	// left it.
	const int32 CarriedBefore = Bag->NumItems();
	const int32 GrantsBefore = HighestGrantNumber(Player.AbilitySystem);
	FCataclysmItem Boots;
	if (!TestTrue(TEXT("the boots come off"),
				  Player.Equipment->Unequip(ECataclysmGearSlot::Boots, Boots)))
	{
		return false;
	}
	const int32 GrantsAfterHandBack = HighestGrantNumber(Player.AbilitySystem);

	TestEqual(TEXT("boots off: 200 are earned"),
			  Player.State->PassivePointsAvailable(), 200);
	TestEqual(TEXT("boots off: all 201 points are still spent"),
			  Player.State->GetPassiveAllocation().Total(), 201);
	TestEqual(TEXT("boots off: the capstone's point adds nothing"),
			  Player.State->PassivePointsAddingNothing(), 1);
	TestEqual(TEXT("boots off: and the capstone keeps its choice"),
			  Player.State->GetPassiveAllocation().ChosenOptionIn(Capstone), 2);
	TestFalse(TEXT("boots off: the stat line no longer holds the option"),
			  Player.Equipment->MayHoldTwoTwoHanded());
	TestTrue(TEXT("boots off: the second hand is empty, in that same change"),
			 Player.Equipment->SlotIsEmpty(ECataclysmGearSlot::Weapon2));
	TestEqual(TEXT("boots off: the Greatsword is still in the first hand"),
			  BaseIn(Player.Equipment, ECataclysmGearSlot::Weapon1), Greatsword);
	TestEqual(TEXT("boots off: the bag holds one more item, the Greataxe"),
			  Bag->NumItems(), CarriedBefore + 1);

	// ONE FILLING OF THE ABILITY SLOTS: the skills the weapon slots hold now, after the change that handed the weapon
	// back. Until issue #3215 this was measured by the boots going on again below, which then took every skill back and
	// granted it again; that change now changes no skill and grants nothing, which the end of this test checks.
	const TSet<FGameplayAbilitySpecHandle> SlotSkillsAfterHandBack = SlotSkillsGranted(Player.AbilitySystem);
	const int32 GrantedWithHandBack = GrantsAfterHandBack - GrantsBefore;
	const int32 GrantedByOneFilling = SlotSkillsAfterHandBack.Num();

	// THE BOOTS GO ON AGAIN: A CHANGE OF GEAR THAT HANDS NOTHING BACK, with the
	// same one weapon held.
	Player.Equipment->EquipInto(Boots, ECataclysmGearSlot::Boots, Removed, AlsoRemoved);
	const TSet<FGameplayAbilitySpecHandle> SlotSkillsAfterPlainChange = SlotSkillsGranted(Player.AbilitySystem);

	if (TestTrue(TEXT("set-up of the count: a change of gear with a weapon held "
					  "grants abilities, so there is something to count"),
				 GrantedByOneFilling > 0))
	{
		TestEqual(TEXT("the change that handed the weapon back granted as many "
					   "abilities as one filling of the ability slots, not two"),
				  GrantedWithHandBack, GrantedByOneFilling);
	}

	TestTrue(TEXT("boots on again: the same weapon is held, so every slot skill is still granted under the same handle "
				  "(issue #3215)"),
			 SlotSkillsAfterPlainChange.Num() == SlotSkillsAfterHandBack.Num()
				 && SlotSkillsAfterPlainChange.Includes(SlotSkillsAfterHandBack));
	TestTrue(TEXT("boots on again: the point counts and the option is back"),
			 Player.Equipment->MayHoldTwoTwoHanded());
	TestTrue(TEXT("boots on again: the second hand stays empty; nothing puts "
				  "the weapon back"),
			 Player.Equipment->SlotIsEmpty(ECataclysmGearSlot::Weapon2));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmClassPointsSpendingRefusedTest,
	"Cataclysm.Passives.ClassPointsFromGear.SpendingIsRefusedWhileMoreIsSpentThanEarned",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `UCataclysmPassiveTree::Spend` on the small tree this file builds. Eight
 * points are spent. With 6 earned a ninth is refused in the sentence that says
 * why, and nothing is spent; with 8 earned it is refused in the sentence that
 * was there before; with 9 earned it is taken. The node asked for is open and
 * not full, so the points are the only thing that can refuse it.
 */
bool FCataclysmClassPointsSpendingRefusedTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	const UDataTable* Nodes = MakeNodeTable(*this);
	const UDataTable* Edges = MakeEdgeTable(*this);
	if (!Nodes || !Edges)
	{
		return false;
	}

	// The root, Cruelty in full, and two of Confluence's three.
	FCataclysmPassiveAllocation Spent;
	Spent.Add(FName(TEXT("Ravager_root")), 1);
	Spent.Add(FName(TEXT("Ravager_mid")), 5);
	Spent.Add(FName(TEXT("Ravager_joined")), 2);
	const FName Joined(TEXT("Ravager_joined"));

	if (!TestEqual(TEXT("set-up: eight points are spent"), Spent.Total(), 8)
		|| !TestEqual(TEXT("set-up: with points to spare, Confluence takes "
						   "another, so nothing but the points can refuse it"),
					  UCataclysmPassiveTree::RefusalForSpending(
						  Nodes, Edges, Spent, Joined, 100), FString()))
	{
		return false;
	}

	FString Reason;
	TestFalse(TEXT("8 spent and 6 earned: a ninth point is refused"),
			  UCataclysmPassiveTree::Spend(Nodes, Edges, Spent, Joined, 6, Reason));
	TestEqual(TEXT("in the sentence that says why"), Reason,
			  FString(TEXT("No passive points left. 8 are spent and 6 are "
						   "earned, so 2 spent points add nothing: gear that "
						   "granted points is no longer worn. Nothing can be "
						   "spent until that gear is worn again or 3 more are "
						   "earned.")));
	TestEqual(TEXT("and nothing was spent"), Spent.Total(), 8);

	Reason.Empty();
	TestFalse(TEXT("8 spent and 7 earned: refused"),
			  UCataclysmPassiveTree::Spend(Nodes, Edges, Spent, Joined, 7, Reason));
	TestEqual(TEXT("and one point is written as one point"), Reason,
			  FString(TEXT("No passive points left. 8 are spent and 7 are "
						   "earned, so 1 spent point adds nothing: gear that "
						   "granted points is no longer worn. Nothing can be "
						   "spent until that gear is worn again or 2 more are "
						   "earned.")));

	// THE CONTROL: SPENT EQUAL TO EARNED IS THE REFUSAL THAT WAS ALREADY THERE.
	Reason.Empty();
	TestFalse(TEXT("8 spent and 8 earned: refused"),
			  UCataclysmPassiveTree::Spend(Nodes, Edges, Spent, Joined, 8, Reason));
	TestEqual(TEXT("in the sentence for a character with nothing left"), Reason,
			  FString(TEXT("No passive points left. 8 earned and all of them "
						   "spent.")));

	// AND WITH THE POINT EARNED AGAIN IT IS TAKEN.
	Reason.Empty();
	if (!TestTrue(TEXT("8 spent and 9 earned: the ninth point is taken"),
				  UCataclysmPassiveTree::Spend(Nodes, Edges, Spent, Joined, 9,
											   Reason)))
	{
		AddError(Reason);
	}
	TestEqual(TEXT("which makes nine spent"), Spent.Total(), 9);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmClassPointsScreenSaysTest,
	"Cataclysm.Passives.ClassPointsFromGear.TheScreenSaysWhichPointsAddNothingAndWhy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * What the tree screen says, from the functions it calls: how many points add
 * nothing in total and in each node, the points line, a node's line, and on a
 * real character the line the widget prints and the label and tool tip it puts
 * on a node.
 *
 * WHAT IS NOT SEEN. That any of it is drawn: a headless test has no Widget
 * Blueprint. The widget's button is one this test made, described by the
 * function the screen's own panels run (`DescribeButtonForTests`).
 */
bool FCataclysmClassPointsScreenSaysTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmClassPointsFromGearTest;
	using FTree = UCataclysmPassiveTree;

	const UDataTable* Nodes = MakeNodeTable(*this);
	const UDataTable* Edges = MakeEdgeTable(*this);
	if (!Nodes || !Edges)
	{
		return false;
	}

	const FName TreeRoot(TEXT("Ravager_root"));
	const FName Mid(TEXT("Ravager_mid"));
	const FName Side(TEXT("Ravager_side"));

	FCataclysmPassiveAllocation Spent;
	Spent.Add(TreeRoot, 1);
	Spent.Add(Mid, 5);
	Spent.Add(Side, 2);
	if (!TestEqual(TEXT("set-up: eight points in three nodes"), Spent.Total(), 8)
		|| !TestEqual(TEXT("set-up: Sidepath is the last node first touched"),
					  Spent.Nodes.Last().Node, Side))
	{
		return false;
	}

	// THE COUNTS, IN TOTAL AND FOR EACH NODE.
	TestEqual(TEXT("8 earned: no point adds nothing"),
			  FTree::PointsAddingNothing(Spent, 8), 0);
	TestEqual(TEXT("8 earned: none in Sidepath"),
			  FTree::PointsAddingNothingIn(Spent, 8, Side), 0);
	TestEqual(TEXT("5 earned: 3 points add nothing"),
			  FTree::PointsAddingNothing(Spent, 5), 3);
	TestEqual(TEXT("5 earned: both of Sidepath's"),
			  FTree::PointsAddingNothingIn(Spent, 5, Side), 2);
	TestEqual(TEXT("5 earned: one of Cruelty's five"),
			  FTree::PointsAddingNothingIn(Spent, 5, Mid), 1);
	TestEqual(TEXT("5 earned: none of the root's"),
			  FTree::PointsAddingNothingIn(Spent, 5, TreeRoot), 0);
	TestEqual(TEXT("5 earned: none in a node with no entry"),
			  FTree::PointsAddingNothingIn(Spent, 5, FName(TEXT("Ravager_low"))), 0);
	TestEqual(TEXT("5 earned: the three nodes' counts are the total"),
			  FTree::PointsAddingNothingIn(Spent, 5, TreeRoot)
				  + FTree::PointsAddingNothingIn(Spent, 5, Mid)
				  + FTree::PointsAddingNothingIn(Spent, 5, Side),
			  FTree::PointsAddingNothing(Spent, 5));

	// THE POINTS LINE.
	TestEqual(TEXT("10 earned: the line is the one it always was"),
			  FTree::DescribePoints(Spent, 10),
			  FString(TEXT("Passive points    2 unspent of 10 earned    the "
						   "budget is 230")));
	TestEqual(TEXT("8 earned: nothing unspent and nothing more said"),
			  FTree::DescribePoints(Spent, 8),
			  FString(TEXT("Passive points    0 unspent of 8 earned    the "
						   "budget is 230")));
	TestEqual(TEXT("5 earned: the line says 3 points add nothing, and why"),
			  FTree::DescribePoints(Spent, 5),
			  FString(TEXT("Passive points    0 unspent of 5 earned    the "
						   "budget is 230    3 spent points add nothing: gear "
						   "that granted points is no longer worn")));
	TestEqual(TEXT("7 earned: one point is written as one point"),
			  FTree::DescribePoints(Spent, 7),
			  FString(TEXT("Passive points    0 unspent of 7 earned    the "
						   "budget is 230    1 spent point adds nothing: gear "
						   "that granted points is no longer worn")));

	// A NODE'S LINE. The count that adds nothing comes straight after the
	// node's own count. The refusal that follows it on the line says "add
	// nothing" for the whole character, so these look for "of these add".
	TestTrue(TEXT("5 earned: Sidepath's line says both of its points add nothing"),
			 FTree::DescribeNode(Nodes, Edges, Spent, Side, 5)
				 .StartsWith(TEXT("Sidepath    2 / 2    2 of these add nothing")));
	TestTrue(TEXT("5 earned: Cruelty's line says one of its five adds nothing"),
			 FTree::DescribeNode(Nodes, Edges, Spent, Mid, 5)
				 .StartsWith(TEXT("Cruelty    5 / 5    1 of these adds nothing")));
	TestFalse(TEXT("5 earned: the root's line marks none of its points"),
			  FTree::DescribeNode(Nodes, Edges, Spent, TreeRoot, 5)
				  .Contains(TEXT("of these add")));
	TestFalse(TEXT("8 earned: Sidepath's line marks none of its points"),
			  FTree::DescribeNode(Nodes, Edges, Spent, Side, 8)
				  .Contains(TEXT("of these add")));

	// AND THE WIDGET, ON A REAL CHARACTER. A level 10 character has earned 15.
	// Its 15 are handed over, a ring carrying the real row "Gain 5-10 class
	// points" rolled to 7 grants 7 more, 6 of them are spent in Willing Flesh
	// through `SpendPassivePoint`, and the ring comes off: it has 6 more spent
	// than earned, made the way play makes them. Ruled 2026-10-10. This test
	// once handed over all 21 with no gear; a handed allocation now counts as
	// paid for, and the screen would have said nothing.
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FGearedPlayer Player = SpawnAtLevel(World, 10);
	APlayerController* Controller = Player.Character
		? Cast<APlayerController>(Player.Character->GetController()) : nullptr;
	if (!TestTrue(TEXT("set-up: a possessed player with its parts"),
				  Player.IsComplete())
		|| !TestNotNull(TEXT("set-up: and its controller"), Controller))
	{
		return false;
	}

	FRealGrantingRow FiveToTen;
	FRealGrantingRow ThreeToEight;
	if (!FindTheTwoRealRows(*this, FiveToTen, ThreeToEight))
	{
		return false;
	}
	Player.PutOn(ItemGranting(TEXT("Ring_Band"), FiveToTen, 7),
				 ECataclysmGearSlot::Ring1);
	if (!SpendTheLevelsPointsAndSixOfTheGears(*this, Player))
	{
		return false;
	}
	Player.TakeOff(ECataclysmGearSlot::Ring1);
	if (!TestEqual(TEXT("set-up: 15 earned"),
				   Player.State->PassivePointsAvailable(), 15)
		|| !TestEqual(TEXT("set-up: 21 spent"),
					  Player.State->GetPassiveAllocation().Total(), 21))
	{
		return false;
	}

	// `NewObject` WITH THE CONTROLLER, as `TheScreenSpendsThroughTheCharacterAndNotIntoItself`
	// makes it and for its reason.
	UCataclysmPassiveTreeWidget* Screen =
		NewObject<UCataclysmPassiveTreeWidget>(Controller);
	if (!TestNotNull(TEXT("set-up: the screen was created"), Screen))
	{
		return false;
	}
	Screen->SetPlayerStateForTests(Player.State);

	TestEqual(TEXT("the screen's points line says 6 points add nothing, and why"),
			  Screen->PointsText().ToString(),
			  FString(TEXT("Passive points    0 unspent of 15 earned    the "
						   "budget is 230    6 spent points add nothing: gear "
						   "that granted points is no longer worn")));

	UCataclysmChoiceButton* Marked = NewObject<UCataclysmChoiceButton>();
	Screen->DescribeButtonForTests(*Marked, WillingFlesh, false);
	TestEqual(TEXT("the node that gives up its points says so in its tool tip"),
			  Marked->GetToolTipText().ToString(),
			  FString(TEXT("6 of the points in this node add nothing. More "
						   "points are spent than earned, because gear that "
						   "granted points is no longer worn. The points stay "
						   "spent and count again when that gear is worn.")));
	TestTrue(TEXT("and is still drawn as a node that holds points"),
			 Marked->IsChosen());

	UCataclysmChoiceButton* Unmarked = NewObject<UCataclysmChoiceButton>();
	Screen->DescribeButtonForTests(*Unmarked, PainTolerance, false);
	TestTrue(TEXT("a node touched earlier, which gives up nothing, has no tool tip"),
			 Unmarked->GetToolTipText().IsEmpty());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmClassPointsHandedAllocationTest,
	"Cataclysm.Passives.ClassPointsFromGear.AnAllocationHandedOverAboveTheLevelIsPaidForAndPointsSpentAfterItAreStillReduced",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Ruled 2026-10-10. Through the real refresh, on a real level 5 character,
 * which has earned 5 points.
 *
 * HANDED OVER ABOVE THE LEVEL. `SetPassiveAllocation` is handed 15 points in
 * three Masochist nodes. The 10 the level does not pay for are recorded, 15 are
 * earned, no point adds nothing, and all 12 of Pain Tolerance's points are on
 * the stat line. Without the record the excess of 10 would come out of the end
 * of the allocation and leave Pain Tolerance 4.
 *
 * THE RULE STILL ACTS ON POINTS SPENT AFTERWARDS. A ring carrying the real row
 * "Gain 5-10 class points", rolled to 7, grants 7 more, and 6 are spent in
 * Willing Flesh through `SpendPassivePoint`. The ring comes off: 15 are earned
 * and 21 spent, the 6 add nothing, Willing Flesh is off the stat line, and the
 * 15 handed over are all still on it.
 *
 * THE RECORD DESCRIBES ONE HAND-OVER. A second replaces it and is not added to
 * it; bosses handed in the same call pay for points as the level does; and a
 * respec sets it to nought.
 */
bool FCataclysmClassPointsHandedAllocationTest::RunTest(const FString&)
{
	using namespace CataclysmClassPointsFromGearTest;

	UWorld* World = CataclysmPassiveTest::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FGearedPlayer Player = SpawnAtLevel(World, 5);
	FRealGrantingRow FiveToTen;
	FRealGrantingRow ThreeToEight;
	if (!TestTrue(TEXT("set-up: a possessed player with its parts"),
				  Player.IsComplete())
		|| !FindTheTwoRealRows(*this, FiveToTen, ThreeToEight))
	{
		return false;
	}
	const FCataclysmItem RingOfSeven = ItemGranting(TEXT("Ring_Band"), FiveToTen, 7);

	const float HealthPerPoint = PerPointOn(PainTolerance, TEXT("max_health"));
	const float RegenPerPoint = PerPointRecordedOn(WillingFlesh, TEXT("health_regen"));
	if (!TestTrue(TEXT("set-up: Pain Tolerance has an unconditioned row on "
					   "max_health worth something a point"), HealthPerPoint > 0.0f)
		|| !TestTrue(TEXT("set-up: Willing Flesh has a row with no condition on "
						  "health_regen worth something a point"),
					 RegenPerPoint > 0.0f))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	if (!TestEqual(TEXT("set-up: a level 5 character has earned 5"),
				   Player.State->PassivePointsAvailable(), 5)
		|| !TestEqual(TEXT("set-up: and no allocation has been handed to it"),
					  Player.State->PassivePointsAnAllocationWasHandedWith(), 0)
		|| !TestTrue(TEXT("set-up: and reaches the Masochist tree"),
					 Player.State->ReachableTrees().Contains(TEXT("Masochist"))))
	{
		return false;
	}

	// FIFTEEN POINTS HANDED TO A CHARACTER THAT HAS EARNED FIVE.
	FCataclysmPassiveAllocation Handed;
	Handed.Add(Root, 1);
	Handed.Add(PainTolerance, 12);
	Handed.Add(Resonance, 2);
	Player.State->SetPassiveAllocation(Handed, TArray<FName>());

	TestEqual(TEXT("handed over: the 10 points the level does not pay for are "
				   "recorded"),
			  Player.State->PassivePointsAnAllocationWasHandedWith(), 10);
	TestEqual(TEXT("handed over: 15 are earned, the level's 5 and those 10"),
			  Player.State->PassivePointsAvailable(), 15);
	TestEqual(TEXT("handed over: 15 are spent"),
			  Player.State->GetPassiveAllocation().Total(), 15);
	TestEqual(TEXT("handed over: no point adds nothing"),
			  Player.State->PassivePointsAddingNothing(), 0);
	TestEqual(TEXT("handed over: none is unspent"),
			  Player.State->PassivePointsUnspent(), 0);
	TestEqual(TEXT("handed over: all 12 of Pain Tolerance's points are on the "
				   "stat line, not the 4 the level's 5 points would leave it"),
			  Player.FromTheTreeOn(TEXT("max_health")), 12.0f * HealthPerPoint,
			  0.001f);

	FString Reason;
	TestFalse(TEXT("handed over: with nothing unspent, Willing Flesh is refused"),
			  Player.State->SpendPassivePoint(WillingFlesh, Reason));
	TestEqual(TEXT("handed over: in the words for a character with nothing left"),
			  Reason,
			  FString(TEXT("No passive points left. 15 earned and all of them "
						   "spent.")));

	// THE GEAR GOES ON AND ITS POINTS ARE SPENT, one at a time, as a player does.
	Player.PutOn(RingOfSeven, ECataclysmGearSlot::Ring1);
	if (!TestFalse(TEXT("set-up: the ring is on"),
				   Player.Equipment->SlotIsEmpty(ECataclysmGearSlot::Ring1))
		|| !TestEqual(TEXT("set-up: the 5 to 10 row at 7 makes it 22 earned"),
					  Player.State->PassivePointsAvailable(), 22))
	{
		return false;
	}
	TestEqual(TEXT("gear on: the record of the hand-over is still 10"),
			  Player.State->PassivePointsAnAllocationWasHandedWith(), 10);
	for (int32 Point = 1; Point <= 6; ++Point)
	{
		Reason.Empty();
		if (!TestTrue(*FString::Printf(TEXT("set-up: point %d of 6 goes into "
											"Willing Flesh"), Point),
					  Player.State->SpendPassivePoint(WillingFlesh, Reason)))
		{
			AddError(Reason);
			return false;
		}
	}
	if (!TestEqual(TEXT("set-up: 21 points are spent"),
				   Player.State->GetPassiveAllocation().Total(), 21)
		|| !TestEqual(TEXT("set-up: Willing Flesh is the last node first touched"),
					  Player.State->GetPassiveAllocation().Nodes.Last().Node,
					  WillingFlesh))
	{
		return false;
	}
	TestEqual(TEXT("gear on: no point adds nothing"),
			  Player.State->PassivePointsAddingNothing(), 0);
	TestEqual(TEXT("gear on: Willing Flesh's 6 points are on the stat line"),
			  Player.FromTheTreeOn(TEXT("health_regen")), 6.0f * RegenPerPoint,
			  0.001f);

	// THE GEAR COMES OFF, AND THE RULE ACTS AS IT DOES ON ANY OTHER CHARACTER.
	Player.TakeOff(ECataclysmGearSlot::Ring1);
	TestEqual(TEXT("gear off: 15 are earned, the level's 5 and the 10 recorded"),
			  Player.State->PassivePointsAvailable(), 15);
	TestEqual(TEXT("gear off: all 21 points are still spent"),
			  Player.State->GetPassiveAllocation().Total(), 21);
	TestEqual(TEXT("gear off: the 6 points spent with the gear add nothing"),
			  Player.State->PassivePointsAddingNothing(), 6);
	TestEqual(TEXT("gear off: the stat line holds nothing of what Willing Flesh "
				   "gave"),
			  Player.FromTheTreeOn(TEXT("health_regen")), 0.0f, 0.001f);
	TestEqual(TEXT("gear off: the 12 points of Pain Tolerance that were handed "
				   "over are still on the stat line in full"),
			  Player.FromTheTreeOn(TEXT("max_health")), 12.0f * HealthPerPoint,
			  0.001f);
	Reason.Empty();
	TestFalse(TEXT("gear off: a point into Cataclysmic Resonance is refused"),
			  Player.State->SpendPassivePoint(Resonance, Reason));
	TestEqual(TEXT("gear off: and the refusal counts the 10 recorded points as "
				   "earned"), Reason,
			  FString(TEXT("No passive points left. 21 are spent and 15 are "
						   "earned, so 6 spent points add nothing: gear that "
						   "granted points is no longer worn. Nothing can be "
						   "spent until that gear is worn again or 7 more are "
						   "earned.")));

	// A SECOND HAND-OVER REPLACES THE RECORD. Thirteen points at level 5 is 8
	// above the level: not the first hand-over's 10, and not the two added.
	FCataclysmPassiveAllocation Smaller;
	Smaller.Add(Root, 1);
	Smaller.Add(PainTolerance, 12);
	Player.State->SetPassiveAllocation(Smaller, TArray<FName>());
	TestEqual(TEXT("a second hand-over: the record is that allocation's 8"),
			  Player.State->PassivePointsAnAllocationWasHandedWith(), 8);
	TestEqual(TEXT("a second hand-over: 13 are earned"),
			  Player.State->PassivePointsAvailable(), 13);
	TestEqual(TEXT("a second hand-over: no point adds nothing"),
			  Player.State->PassivePointsAddingNothing(), 0);

	// BOSSES HANDED IN THE SAME CALL PAY FOR POINTS AS THE LEVEL DOES. Level 5
	// and one first boss kill is 15 earned, which pays for all 13.
	TArray<FName> OneBoss;
	OneBoss.Add(FName(TEXT("Test_boss")));
	Player.State->SetPassiveAllocation(Smaller, OneBoss);
	TestEqual(TEXT("handed over with one boss: the level and the boss pay for "
				   "all 13, so nothing is recorded"),
			  Player.State->PassivePointsAnAllocationWasHandedWith(), 0);
	TestEqual(TEXT("handed over with one boss: 15 are earned"),
			  Player.State->PassivePointsAvailable(), 15);
	TestEqual(TEXT("handed over with one boss: 2 are unspent"),
			  Player.State->PassivePointsUnspent(), 2);

	// AND A RESPEC SETS THE RECORD TO NOUGHT. The first allocation again, with
	// no boss, so the record is 10 before the respec.
	Player.State->SetPassiveAllocation(Handed, TArray<FName>());
	if (!TestEqual(TEXT("set-up: handed over again, the record is 10"),
				   Player.State->PassivePointsAnAllocationWasHandedWith(), 10))
	{
		return false;
	}
	Player.State->ResetPassivePoints();
	TestEqual(TEXT("respec: nothing is spent"),
			  Player.State->GetPassiveAllocation().Total(), 0);
	TestEqual(TEXT("respec: the record is nought"),
			  Player.State->PassivePointsAnAllocationWasHandedWith(), 0);
	TestEqual(TEXT("respec: the level's 5 are earned, and no more"),
			  Player.State->PassivePointsAvailable(), 5);
	TestEqual(TEXT("respec: and all 5 are unspent"),
			  Player.State->PassivePointsUnspent(), 5);

	return true;
}

// ---------------------------------------------------------------------------
// Where a point may go
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveEdgesGateNodesTest,
	"Cataclysm.Passives.ANodeIsShutUntilSomethingLeadingToItIsInvestedIn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveEdgesGateNodesTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	UDataTable* NodeTable = MakeNodeTable(*this);
	UDataTable* EdgeTable = MakeEdgeTable(*this);
	if (!NodeTable || !EdgeTable)
	{
		return false;
	}

	FCataclysmPassiveAllocation Allocation;
	constexpr int32 Plenty = 100;

	// THE ROOT HAS NO EDGE LEADING TO IT AND IS THEREFORE OPEN. Each of the four
	// real trees has exactly one such node and it is the one that unlocks the
	// class resource.
	TestTrue(TEXT("the root is open with nothing spent"),
			 UCataclysmPassiveTree::RefusalForSpending(
				 NodeTable, EdgeTable, Allocation, FName(TEXT("Ravager_root")),
				 Plenty).IsEmpty());

	TestFalse(TEXT("but the node past it is shut"),
			  UCataclysmPassiveTree::RefusalForSpending(
				  NodeTable, EdgeTable, Allocation, FName(TEXT("Ravager_mid")),
				  Plenty).IsEmpty());

	if (!SpendMany(*this, NodeTable, EdgeTable, Allocation,
				   TEXT("Ravager_root"), 1, Plenty))
	{
		return false;
	}

	TestTrue(TEXT("and open once the root holds its one point"),
			 UCataclysmPassiveTree::RefusalForSpending(
				 NodeTable, EdgeTable, Allocation, FName(TEXT("Ravager_mid")),
				 Plenty).IsEmpty());

	// A NODE IS FULL AT ITS OWN MAXIMUM AND NOT ONE MORE.
	if (!SpendMany(*this, NodeTable, EdgeTable, Allocation, TEXT("Ravager_mid"),
				   5, Plenty))
	{
		return false;
	}
	const FString Full = UCataclysmPassiveTree::RefusalForSpending(
		NodeTable, EdgeTable, Allocation, FName(TEXT("Ravager_mid")), Plenty);
	TestFalse(TEXT("a sixth point into a five-point node is refused"),
			  Full.IsEmpty());
	TestTrue(TEXT("and the refusal says it is full"), Full.Contains(TEXT("full")));

	// A KEYSTONE NEEDS ITS PARENT IN FULL, which is a rule the design states
	// separately and which the edge's own RequiredPoints already carries.
	TestTrue(TEXT("the keystone opens once its parent is full"),
			 UCataclysmPassiveTree::RefusalForSpending(
				 NodeTable, EdgeTable, Allocation, FName(TEXT("Ravager_stone")),
				 Plenty).IsEmpty());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveEitherRouteOpensANodeTest,
	"Cataclysm.Passives.ANodeWithTwoWaysInOpensWhenEitherIsSatisfied",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveEitherRouteOpensANodeTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	UDataTable* NodeTable = MakeNodeTable(*this);
	UDataTable* EdgeTable = MakeEdgeTable(*this);
	if (!NodeTable || !EdgeTable)
	{
		return false;
	}

	// FIVE NODES ACROSS THE FOUR REAL TREES HAVE TWO INCOMING EDGES. Two edges
	// into one node are two routes to it rather than two requirements; reading
	// it as "all" would make those five need both parents, which nothing in the
	// design asks for and which can make a node unreachable.
	FCataclysmPassiveAllocation Allocation;
	constexpr int32 Plenty = 100;

	if (!SpendMany(*this, NodeTable, EdgeTable, Allocation,
				   TEXT("Ravager_root"), 1, Plenty))
	{
		return false;
	}

	TestFalse(TEXT("neither route is satisfied yet"),
			  UCataclysmPassiveTree::EdgesAllow(NodeTable, EdgeTable, Allocation,
												FName(TEXT("Ravager_joined"))));

	// THE CHEAPER ROUTE ALONE. Sidepath asks two, where the other route asks
	// four, so this satisfies one edge and leaves the other short.
	if (!SpendMany(*this, NodeTable, EdgeTable, Allocation,
				   TEXT("Ravager_side"), 2, Plenty))
	{
		return false;
	}

	TestTrue(TEXT("one satisfied route is enough"),
			 UCataclysmPassiveTree::EdgesAllow(NodeTable, EdgeTable, Allocation,
											   FName(TEXT("Ravager_joined"))));
	TestEqual(TEXT("and the other route is genuinely still short"),
			  Allocation.PointsIn(FName(TEXT("Ravager_mid"))), 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveCapstoneTest,
	"Cataclysm.Passives.ACapstoneOpensOnPointsSpentInItsOwnTreeAndIsAChoice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveCapstoneTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	UDataTable* NodeTable = MakeNodeTable(*this);
	UDataTable* EdgeTable = MakeEdgeTable(*this);
	if (!NodeTable || !EdgeTable)
	{
		return false;
	}

	FCataclysmPassiveAllocation Allocation;
	constexpr int32 Plenty = 100;
	const FName Capstone(TEXT("Ravager_cap"));

	FString Reason;
	TestFalse(TEXT("the capstone is shut below its threshold"),
			  UCataclysmPassiveTree::ChooseOption(NodeTable, Allocation,
												  Capstone, 1, Reason));
	TestTrue(TEXT("and the reason names the threshold"),
			 Reason.Contains(TEXT("4 points")));

	// FOUR POINTS SPENT IN THE TREE, BY ANY ROUTE. A capstone tier is reached by
	// a total rather than along a path, which is why capstones have no edges.
	if (!SpendMany(*this, NodeTable, EdgeTable, Allocation,
				   TEXT("Ravager_root"), 1, Plenty)
		|| !SpendMany(*this, NodeTable, EdgeTable, Allocation,
					  TEXT("Ravager_mid"), 3, Plenty))
	{
		return false;
	}
	TestEqual(TEXT("four points are in the tree"),
			  UCataclysmPassiveTree::SpentInTree(NodeTable, Allocation,
												 TEXT("Ravager")), 4);

	// THE POINT CANNOT GO IN BEFORE THE CHOICE IS MADE, because a capstone is a
	// choice rather than a bonus and spending first would leave nothing to
	// decide.
	const FString Undecided = UCataclysmPassiveTree::RefusalForSpending(
		NodeTable, EdgeTable, Allocation, Capstone, Plenty);
	TestFalse(TEXT("the capstone will not take a point undecided"),
			  Undecided.IsEmpty());
	TestTrue(TEXT("and asks for a choice"), Undecided.Contains(TEXT("Choose")));

	TestTrue(TEXT("an option can be taken at the threshold"),
			 UCataclysmPassiveTree::ChooseOption(NodeTable, Allocation, Capstone,
												 2, Reason));
	TestEqual(TEXT("and is remembered"), Allocation.ChosenOptionIn(Capstone), 2);

	// THE CHOICE IS PERMANENT AND EVERY CAPSTONE'S DESCRIPTION SAYS SO. Changing
	// it is what the Trainer's respec is for, which returns the whole tree.
	TestFalse(TEXT("it cannot be changed afterwards"),
			  UCataclysmPassiveTree::ChooseOption(NodeTable, Allocation,
												  Capstone, 3, Reason));
	TestTrue(TEXT("and the reason says it is permanent"),
			 Reason.Contains(TEXT("permanent")));

	TestTrue(TEXT("and now the point goes in"),
			 UCataclysmPassiveTree::Spend(NodeTable, EdgeTable, Allocation,
										  Capstone, Plenty, Reason));

	// A CAPSTONE WITH NO OPTIONS CANNOT BE TAKEN, which is what all four of the
	// Saboteur tree's capstones were until 2026-11-25. Issue #935.
	const FName Empty(TEXT("Ravager_empty"));
	TestFalse(TEXT("a capstone offering nothing takes no option"),
			  UCataclysmPassiveTree::ChooseOption(NodeTable, Allocation, Empty,
												  1, Reason));
	TestTrue(TEXT("and says so, naming the issue"),
			 Reason.Contains(TEXT("#935")));
	TestFalse(TEXT("nor a point"),
			  UCataclysmPassiveTree::Spend(NodeTable, EdgeTable, Allocation,
										   Empty, Plenty, Reason));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveBudgetIsEnforcedTest,
	"Cataclysm.Passives.NothingCanBeSpentThatWasNotEarned",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveBudgetIsEnforcedTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	UDataTable* NodeTable = MakeNodeTable(*this);
	UDataTable* EdgeTable = MakeEdgeTable(*this);
	if (!NodeTable || !EdgeTable)
	{
		return false;
	}

	FCataclysmPassiveAllocation Allocation;

	// EXACTLY TWO POINTS TO SPEND.
	if (!SpendMany(*this, NodeTable, EdgeTable, Allocation,
				   TEXT("Ravager_root"), 1, 2)
		|| !SpendMany(*this, NodeTable, EdgeTable, Allocation,
					  TEXT("Ravager_mid"), 1, 2))
	{
		return false;
	}

	const FString Refusal = UCataclysmPassiveTree::RefusalForSpending(
		NodeTable, EdgeTable, Allocation, FName(TEXT("Ravager_mid")), 2);
	TestFalse(TEXT("a third point is refused"), Refusal.IsEmpty());
	TestTrue(TEXT("and the refusal says there are none left"),
			 Refusal.Contains(TEXT("No passive points left")));
	TestEqual(TEXT("and nothing was spent"), Allocation.Total(), 2);

	// A RESPEC RETURNS EVERYTHING, INCLUDING THE CAPSTONE CHOICES. A respec that
	// gave the points back but left the four decisions made would not be one.
	Allocation.Clear();
	TestEqual(TEXT("a reset returns every point"), Allocation.Total(), 0);
	TestEqual(TEXT("and forgets every node"), Allocation.Nodes.Num(), 0);

	return true;
}

// ---------------------------------------------------------------------------
// Which trees a character can reach
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveReachabilityTest,
	"Cataclysm.Passives.OnlyTheTreesTheCarriedDamageTypeUnlocksCanBeSpentIn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveReachabilityTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	// A DAMAGE TYPE UNLOCKS ITS THREE CLASSES AND A TREE IS NAMED AFTER ITS
	// CLASS. `UCataclysmCharacterCreation::ClassesFor` is the one list of which
	// classes belong to which damage type and this asks it, so the two cannot
	// disagree.
	const TArray<FName> Demonic = {FName(TEXT("Demonic"))};
	const TArray<FName> War = {FName(TEXT("War"))};

	TestTrue(TEXT("a Demonic character reaches the Ravager tree"),
			 UCataclysmPassiveTree::TreeIsReachable(TEXT("Ravager"), Demonic));
	TestTrue(TEXT("and the Masochist tree"),
			 UCataclysmPassiveTree::TreeIsReachable(TEXT("Masochist"), Demonic));
	TestFalse(TEXT("but not the Bulwark tree, which is War"),
			  UCataclysmPassiveTree::TreeIsReachable(TEXT("Bulwark"), Demonic));

	TestTrue(TEXT("a War character reaches Bulwark"),
			 UCataclysmPassiveTree::TreeIsReachable(TEXT("Bulwark"), War));
	TestFalse(TEXT("and not Masochist"),
			  UCataclysmPassiveTree::TreeIsReachable(TEXT("Masochist"), War));

	// CARRYING BOTH REACHES BOTH, which is what multiclassing is: a weapon with
	// several damage types unlocks all their trees, out of one shared pool.
	const TArray<FName> Both = {FName(TEXT("Demonic")), FName(TEXT("War"))};
	TestTrue(TEXT("carrying both reaches Masochist"),
			 UCataclysmPassiveTree::TreeIsReachable(TEXT("Masochist"), Both));
	TestTrue(TEXT("and Bulwark"),
			 UCataclysmPassiveTree::TreeIsReachable(TEXT("Bulwark"), Both));

	// AND `TreeIsActive` IS THE SAME QUESTION, which is the project owner's
	// decision of 2026-08-25 written where the effects will be applied: points
	// stay spent and stop applying when the weapon that unlocked them comes off.
	TestFalse(TEXT("a tree the weapon no longer reaches is not active"),
			  UCataclysmPassiveTree::TreeIsActive(TEXT("Masochist"), War));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassivePointsStayWhenTheWeaponChangesTest,
	"Cataclysm.Passives.PointsStaySpentWhenTheWeaponThatUnlockedTheTreeComesOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassivePointsStayWhenTheWeaponChangesTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	if (!TestNotNull(TEXT("a player state was spawned"), State))
	{
		return false;
	}

	// A DEMONIC CHARACTER, which is what one that has chosen nothing is.
	TestEqual(TEXT("the character is Demonic"), State->GetChosenDamageType(),
			  FName(TEXT("Demonic")));

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(FName(TEXT("Masochist_basic_spine_000")), 1);
	State->SetPassiveAllocation(Allocation, {});
	TestEqual(TEXT("one point is in the Masochist tree"),
			  State->GetPassiveAllocation().Total(), 1);

	// THE WEAPON CHANGES TO A WAR ONE.
	State->SetCreationChoice(FName(TEXT("Sword")), FName(TEXT("War")));

	// THE POINT IS STILL SPENT. This is the project owner's decision of
	// 2026-08-25: taking off the weapon that unlocked a tree does not refund the
	// points. The alternative -- refunding, as Path of Exile 1 does when a
	// cluster jewel is unsocketed -- would make a weapon swap an unlimited free
	// respec, and this design already sells one at the Trainer for days.
	TestEqual(TEXT("the point is still spent"),
			  State->GetPassiveAllocation().Total(), 1);
	TestEqual(TEXT("and still in the same node"),
			  State->GetPassiveAllocation().PointsIn(
				  FName(TEXT("Masochist_basic_spine_000"))), 1);

	// AND THE TREE IS NO LONGER REACHABLE, so nothing further can go into it.
	TestFalse(TEXT("the Masochist tree is no longer reachable"),
			  State->ReachableTrees().Contains(TEXT("Masochist")));

	FString Reason;
	TestFalse(TEXT("so a further point into it is refused"),
			  State->SpendPassivePoint(FName(TEXT("Masochist_basic_spine_000")),
									   Reason));
	TestTrue(TEXT("and the reason names the weapon"),
			 Reason.Contains(TEXT("weapon")));

	return true;
}

// ---------------------------------------------------------------------------
// The real tables, and the one real entry point
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveRealTablesLoadTest,
	"Cataclysm.Passives.TheGeneratedTablesHoldEveryTreeTheDesignHas",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveRealTablesLoadTest::RunTest(const FString&)
{
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* EdgeTable = UCataclysmPassiveTree::LoadEdgeTable();

	if (!TestNotNull(TEXT("the passive node table loads"), NodeTable)
		|| !TestNotNull(TEXT("the passive edge table loads"), EdgeTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	// SIX SINCE 2026-09-07, issue #950, which added the Ravager and the Ritualist.
	// It was four, and the test was named for the number until then. THE NAME NO
	// LONGER CARRIES THE COUNT, because it will rise again: issue #24 covers the
	// other eighteen trees, and a name that has to be rewritten every time a tree
	// lands is a name that will eventually disagree with the assertion under it.
	//
	// PINNED EXACTLY RATHER THAN AS A FLOOR. A tree that the generator silently
	// dropped would leave a class with nothing to spend a point in, and the
	// characters that start on it -- the Ravager is the class every new character
	// starts on -- would have no tree of their own. That is worth a deliberate
	// failure whenever the count moves.
	//
	// NINE SINCE 2026-11-24, when the three Death trees were added. The Soul
	// Collector's name holds a space, and the tree is named for the class as
	// `UCataclysmCharacterCreation::ClassesFor` spells it, space included.
	const TArray<FString> Trees = UCataclysmPassiveTree::TreeNames(NodeTable);
	TestEqual(TEXT("every class tree the design has"), Trees.Num(), 9);
	TestTrue(TEXT("Berserker"), Trees.Contains(TEXT("Berserker")));
	TestTrue(TEXT("Bulwark"), Trees.Contains(TEXT("Bulwark")));
	TestTrue(TEXT("Masochist"), Trees.Contains(TEXT("Masochist")));
	TestTrue(TEXT("Saboteur"), Trees.Contains(TEXT("Saboteur")));
	TestTrue(TEXT("Ravager"), Trees.Contains(TEXT("Ravager")));
	TestTrue(TEXT("Ritualist"), Trees.Contains(TEXT("Ritualist")));
	TestTrue(TEXT("Soul Collector"), Trees.Contains(TEXT("Soul Collector")));
	TestTrue(TEXT("Necromancer"), Trees.Contains(TEXT("Necromancer")));
	TestTrue(TEXT("Shadow"), Trees.Contains(TEXT("Shadow")));

	// EVERY TREE HOLDS FAR MORE THAN A CHARACTER CAN SPEND, which is the point
	// the design makes: "The per-character point budget is 230, meaning players
	// invest in roughly 53% of any tree -- specialization is required."
	for (const FString& Tree : Trees)
	{
		const TArray<FName> Nodes = UCataclysmPassiveTree::NodesIn(NodeTable, Tree);
		TestTrue(*FString::Printf(TEXT("%s has about seventy-four nodes"), *Tree),
				 Nodes.Num() >= 70 && Nodes.Num() <= 80);

		int32 Spendable = 0;
		for (const FName& Node : Nodes)
		{
			if (const FCataclysmPassiveNodeRow* Row =
					UCataclysmPassiveTree::FindNode(NodeTable, Node))
			{
				Spendable += Row->MaxPoints;
			}
		}
		TestTrue(*FString::Printf(
					 TEXT("%s holds %d points, more than the budget of %d"),
					 *Tree, Spendable, UCataclysmPassivePoints::Budget),
				 Spendable > UCataclysmPassivePoints::Budget);
	}

	// THE ONE NODE EACH TREE STARTS FROM. Every tree has exactly one node with
	// no incoming edge, and it is the one that unlocks the class resource. A
	// tree with none could never be started and nothing else would say so.
	FCataclysmPassiveAllocation Nothing;
	for (const FString& Tree : Trees)
	{
		int32 Open = 0;
		for (const FName& Node : UCataclysmPassiveTree::NodesIn(NodeTable, Tree))
		{
			const FCataclysmPassiveNodeRow* Row =
				UCataclysmPassiveTree::FindNode(NodeTable, Node);
			if (Row && Row->Kind != UCataclysmPassiveTree::CapstoneKind
				&& UCataclysmPassiveTree::EdgesAllow(NodeTable, EdgeTable,
													 Nothing, Node))
			{
				++Open;
			}
		}
		TestEqual(*FString::Printf(TEXT("%s can be started from exactly one node"),
								   *Tree), Open, 1);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveReachesTheSaveRecordTest,
	"Cataclysm.Passives.TheTreeAndTheBossKillsAreWrittenToTheSaveRecord",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveReachesTheSaveRecordTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	if (!TestNotNull(TEXT("with a player state"), State))
	{
		return false;
	}

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(FName(TEXT("Masochist_basic_spine_000")), 1);
	Allocation.SetChosenOption(FName(TEXT("Masochist_capstone_25")), 2);
	State->SetPassiveAllocation(Allocation, {});
	State->RecordCataclysmBossDefeat(FName(TEXT("Demonic")));

	UCataclysmCharacterSave* Record = NewObject<UCataclysmCharacterSave>();
	TestTrue(TEXT("the record was gathered"),
			 FCataclysmSaveGather::CharacterFrom(*Character, *Record));

	TestEqual(TEXT("the spent point is in the record"),
			  Record->PassiveAllocation.PointsIn(
				  FName(TEXT("Masochist_basic_spine_000"))), 1);
	TestEqual(TEXT("and the capstone choice with it"),
			  Record->PassiveAllocation.ChosenOptionIn(
				  FName(TEXT("Masochist_capstone_25"))), 2);
	TestEqual(TEXT("and the boss that was beaten"),
			  Record->DefeatedCataclysmBosses.Num(), 1);
	TestEqual(TEXT("by name"), Record->DefeatedCataclysmBosses[0],
			  FName(TEXT("Demonic")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveScreenSpendsThroughThePlayerStateTest,
	"Cataclysm.Passives.TheScreenSpendsThroughTheCharacterAndNotIntoItself",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveScreenSpendsThroughThePlayerStateTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	APlayerController* Controller = Cast<APlayerController>(
		Character->GetController());
	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	if (!Controller || !State)
	{
		return false;
	}

	// THE WIDGET WITH NO BLUEPRINT AT ALL, which is every widget in a headless
	// test. Nothing it draws exists; everything it decides does.
	//
	// `NewObject` RATHER THAN `CreateWidget`, AND THE ENGINE FORCES IT.
	// `CreateWidget` refuses a controller that is not a LOCAL player controller,
	// and a world built by `UWorld::CreateWorld` has no game instance and so can
	// have no local player. The player state is handed over directly instead,
	// which is what an owning player would have supplied.
	UCataclysmPassiveTreeWidget* Screen =
		NewObject<UCataclysmPassiveTreeWidget>(Controller);
	if (!TestNotNull(TEXT("the screen was created"), Screen))
	{
		return false;
	}
	Screen->SetPlayerStateForTests(State);

	TestTrue(TEXT("the Masochist tree can be looked at"),
			 Screen->ShowTree(TEXT("Masochist")));
	// THE PLAGUE LORD, A PESTILENCE CLASS WITH NO TREE. This named the
	// Necromancer until 2026-11-24, when the three Death trees were added.
	TestFalse(TEXT("a tree that does not exist cannot"),
			  Screen->ShowTree(TEXT("Plague Lord")));
	TestEqual(TEXT("so the Masochist tree is still the one shown"),
			  Screen->GetShownTree(), FString(TEXT("Masochist")));

	// A TREE THE CHARACTER CANNOT REACH IS NOT LISTED, AND SHOWING IT IS REFUSED, since 2026-11-28 (issue #2984: the
	// owner's rule lists only the trees of a worn weapon's damage type and those holding points). Until then a War tree
	// could be looked at by a Demonic character, and only spending in it was refused.
	TestFalse(TEXT("a War tree is not shown to a Demonic character"),
			  Screen->ShowTree(TEXT("Bulwark")));
	TestEqual(TEXT("so the Masochist tree is still the one shown"),
			  Screen->GetShownTree(), FString(TEXT("Masochist")));
	TestFalse(TEXT("and a War node is still not spent in"),
			  Screen->SpendInto(FName(TEXT("Bulwark_basic_trunk_000"))));
	TestEqual(TEXT("and nothing was spent"),
			  State->GetPassiveAllocation().Total(), 0);

	// THE POINT OF THE TEST. Spending on the screen has to reach the player
	// state, which is what the save record is written from and what survives
	// death. A screen that kept its own copy would look right and save nothing.
	Screen->ShowTree(TEXT("Masochist"));
	const FName Root(TEXT("Masochist_basic_spine_000"));
	if (!TestTrue(TEXT("the Masochist root takes a point"),
				  Screen->SpendInto(Root)))
	{
		AddError(Screen->RefusalText().ToString());
		return false;
	}

	TestEqual(TEXT("and the point is on the player state"),
			  State->GetPassiveAllocation().PointsIn(Root), 1);
	TestEqual(TEXT("which is where the unspent count comes from"),
			  State->PassivePointsUnspent(),
			  State->PassivePointsAvailable() - 1);

	return true;
}


// ---------------------------------------------------------------------------
// What a spent point is worth
// ---------------------------------------------------------------------------

namespace CataclysmPassiveEffectTest
{
	/**
	 * An effect table this test controls, keyed to the built node table.
	 *
	 * THE ROW NAME IS NOT THE NODE. Since issue #953 the node is the `Node`
	 * column and the row name is that node with `#1`, `#2` and so on after it,
	 * because a node may have several rows and a DataTable key may not repeat.
	 * `Ravager_side` below has two, which is what proves both apply.
	 */
	UDataTable* MakeEffectTable(FAutomationTestBase& Test)
	{
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = FCataclysmPassiveEffectRow::StaticStruct();

		const TArray<FString> Problems = Table->CreateTableFromCSVString(TEXT(
			"Name,Node,Stat,ValueKind,ValuePerPoint,RequiredTags,Condition,ConditionValue,Scale,ScaleStep,Option,ReachMetres,MinPoints,ScaleMaxSteps\r\n"
			// A plain increase on a node that holds five points, so the
			// multiplication by the points held is visible rather than assumed.
			"Ravager_mid#1,Ravager_mid,armor,increased,3.0,,,0,,0,0,-1,0,0\r\n"
			// A more multiplier, which is the other bucket a passive may use.
			"Ravager_side#1,Ravager_side,damage_reduction,more,1.5,,,0,,0,0,-1,0,0\r\n"
			// AND A SECOND STAT ON THAT SAME NODE. Issue #953. The Masochist's
			// starting node grants three Fervour rates at once and two other
			// nodes grant a health increase and an armour increase together, so
			// one row per node is a shape the design does not fit.
			"Ravager_side#2,Ravager_side,crit_multiplier,increased,7.0,,,0,,0,0,-1,0,0\r\n"
			// A scoped one, to prove the tag column reaches the modifier.
			"Ravager_root#1,Ravager_root,area_of_effect,increased,10.0,Type.Trap,,0,,0,0,-1,0,0\r\n"
			// AND ONE THAT DEPENDS ON THE CHARACTER'S HEALTH. Issue #959, and
			// it proves the two condition columns reach the modifier.
			"Ravager_low#1,Ravager_low,crit_chance,increased,3.0,,health_at_or_below,20,,0,0,-1,0,0\r\n"
			// AND ONE THAT DEPENDS ON A WINDOW AFTER AN EVENT. Issue #962. It is
			// a second row on the SAME node deliberately: a new node would change
			// the rectangle the tree occupies and move an unrelated layout test's
			// answer.
			"Ravager_low#2,Ravager_low,attack_speed,increased,2.0,,seconds_after_health_cost,2,,0,0,-1,0,0\r\n"
			// AND ONE WHOSE SIZE GROWS WITH A STATE rather than switching on and
			// off with it. Issue #968. A third row on the same node, for the same
			// reason the second one is.
			"Ravager_low#3,Ravager_low,max_health,increased,2.0,,,0,health_missing,5,0,-1,0,0\r\n"
			// AND ONE UNDER THE SECOND KIND OF TIMED WINDOW. Issue #975. The
			// two windows are separate names and separate enumerators, so
			// covering one says nothing at all about the other.
			"Ravager_low#4,Ravager_low,movement_speed,increased,1.0,,seconds_after_foreign_damage,5,,0,0,-1,0,0\r\n"
			// AND ONE THAT GROWS WITH WHAT THE CHARACTER OWES. Issue #994. A
			// SECOND scale, and telling it apart from the one above is the
			// point: health missing and health owed are different states of one
			// character, so a build that mapped either name onto either
			// enumerator would pass every check written before this row.
			"Ravager_low#5,Ravager_low,life_leech,increased,1.0,,,0,health_owed,5,0,-1,0,0\r\n"
			// AND THREE COUNTS OF STACKS, ONE PER KIND. Issues #1002, #1003 and
			// #1004. All three are here rather than one of them, because the
			// three names must not be interchangeable: each kind is granted by a
			// different event and lasts a different length of time, and a build
			// that mapped two of the names onto one enumerator would hand a node
			// somebody else's stacks with nothing reporting it. One row cannot
			// catch that; three can.
			"Ravager_low#6,Ravager_low,armor,increased,1.0,,,0,momentum_stacks,1,0,-1,0,0\r\n"
			"Ravager_low#7,Ravager_low,magic_find,increased,1.0,,,0,bloodlust_stacks,1,0,-1,0,0\r\n"
			"Ravager_low#8,Ravager_low,dot_damage,increased,1.0,,,0,carnage_stacks,1,0,-1,0,0\r\n"
			// AND A COUNT OF THE DEBUFFS THE CHARACTER IS UNDER. Issue #962. A
			// fourth count beside the three stacks, and its own row for the same
			// argument: a build that mapped this name onto a stack enumerator
			// would count something the character EARNED instead of something
			// being DONE to it, and every check above would still pass.
			"Ravager_low#9,Ravager_low,spell_damage,increased,1.0,,,0,debuffs_carried,1,0,-1,0,0\r\n"
			// AND A CONDITION THAT NAMES AN EFFECT RATHER THAN A THRESHOLD.
			// Issue #962. It is the only condition that reads no value, so it is
			// the only one where the value column could be carried across and
			// compared against with nothing reporting it.
			"Ravager_low#10,Ravager_low,evasion,increased,3.0,,while_bleeding,0,,0,0,-1,0,0\r\n"
			// AND A THRESHOLD THAT POINTS UPWARDS. Issue #1070. Ceaseless
			// Penance is the only node in the game asking whether health is
			// still HIGH, and the failure if the name goes unrecognised is the
			// worst of the three: the row is left UNCONDITIONAL, so the option
			// would hold a character's debuffs still at every health rather
			// than only above half.
			"Ravager_low#11,Ravager_low,block_chance,flat,1.0,,health_above,50,,0,0,-1,0,0\r\n"
			// AND ONE THAT COUNTS THE ENEMIES STANDING NEARBY. Issue #1597. The
			// only row here carrying a `ReachMetres`, and the only one that can
			// show the column travelling from a table row to a modifier. Every
			// other row carries -1, which is what a row that counts no enemies
			// carries, so a build that dropped the column on the way would leave
			// this one indistinguishable from all of them.
			"Ravager_low#12,Ravager_low,retaliation,increased,4.0,,enemies_in_reach_at_least,3,,0,0,4,0,0\r\n"
			// And one in the OTHER tree, which a Demonic character cannot reach.
			"Bulwark_root#1,Bulwark_root,armor,increased,50.0,,,0,,0,0,-1,0,0\r\n"
			// A CAPSTONE'S THREE OPTIONS, ONE ROW EACH. Issue #1029. Only the
			// option the player chose may apply, and a capstone with no choice
			// made yet grants none of the three.
			//
			// THREE RATHER THAN TWO, AND THE THIRD EARNS ITS PLACE. Two would
			// prove a chosen option applies and an unchosen one does not; only a
			// third says the skip is by option NUMBER rather than by "not the
			// first one". Each grants a different stat so the test can tell which
			// of the three arrived.
			"Ravager_cap#1,Ravager_cap,armor,increased,10.0,,,0,,0,1,-1,0,0\r\n"
			"Ravager_cap#2,Ravager_cap,evasion,increased,20.0,,,0,,0,2,-1,0,0\r\n"
			"Ravager_cap#3,Ravager_cap,magic_find,increased,30.0,,,0,,0,3,-1,0,0\r\n"));

		for (const FString& Problem : Problems)
		{
			Test.AddError(Problem);
		}
		return Problems.Num() == 0 ? Table : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveCapstoneOptionTest,
	"Cataclysm.Passives.OnlyTheCapstoneOptionTheCharacterChoseGrantsAnything",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A capstone offers three options and only the chosen one applies. Issue #1029.
 *
 * WHAT WAS MISSING AND WHY IT WAS INVISIBLE. The choice has been stored, offered
 * and printed since the tree screen was built -- `ChoosePassiveOption`,
 * `ChosenOptionIn`, the console command and the widget all existed. The effects
 * sheet had no way to say which option a row belonged to, so no capstone row
 * could be authored at all, and the four Masochist capstones granted nothing.
 *
 * THREE OPTIONS RATHER THAN TWO, AND THE THIRD EARNS ITS PLACE. Two would prove
 * that a chosen option applies and an unchosen one does not; only a third says
 * the skip is by option NUMBER rather than by "not the first one". Each of the
 * three fixture rows grants a different stat, so the answer says which arrived.
 *
 * AND THE NO-CHOICE CASE IS ASSERTED FIRST, because it is the one a build gets
 * wrong in the player's favour: a capstone with points in it and no choice made
 * must grant none of the three, not all of them and not the first.
 */
bool FCataclysmPassiveCapstoneOptionTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmPassiveEffectTest;

	UDataTable* NodeTable = MakeNodeTable(*this);
	UDataTable* EffectTable = MakeEffectTable(*this);
	if (!NodeTable || !EffectTable)
	{
		return false;
	}

	const TArray<FName> Demonic = {FName(TEXT("Demonic"))};
	const FName Capstone(TEXT("Ravager_cap"));

	// The three stats the three options grant, in order.
	const TArray<FName> PerOption = {
		FName(TEXT("armor")), FName(TEXT("evasion")), FName(TEXT("magic_find"))};

	const auto GrantedStats = [&](const FCataclysmPassiveAllocation& Allocation)
	{
		const TMap<FName, TArray<FCataclysmStatModifier>> Modifiers =
			UCataclysmPassiveTree::ModifiersFor(Allocation, NodeTable, EffectTable,
												Demonic);
		TArray<FName> Found;
		for (const FName& Stat : PerOption)
		{
			if (Modifiers.Contains(Stat))
			{
				Found.Add(Stat);
			}
		}
		return Found;
	};

	// A POINT IN THE CAPSTONE AND NO CHOICE MADE. The point is spent and the node
	// is held; nothing has been picked, so nothing is granted.
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Capstone, 1);
	TestEqual(TEXT("the point really is in the node"),
			  Allocation.PointsIn(Capstone), 1);
	TestEqual(TEXT("and no option has been chosen"),
			  Allocation.ChosenOptionIn(Capstone), 0);
	TestEqual(TEXT("so none of the three options grants anything"),
			  GrantedStats(Allocation).Num(), 0);

	// NOW EACH OPTION IN TURN, and each must grant its own stat and no other.
	for (int32 Option = 1; Option <= UCataclysmPassiveTree::CapstoneOptions;
		 ++Option)
	{
		Allocation.SetChosenOption(Capstone, Option);
		TestEqual(*FString::Printf(TEXT("option %d is recorded"), Option),
				  Allocation.ChosenOptionIn(Capstone), Option);

		const TArray<FName> Granted = GrantedStats(Allocation);
		if (!TestEqual(*FString::Printf(
				TEXT("option %d grants exactly one of the three stats"), Option),
				Granted.Num(), 1))
		{
			continue;
		}
		TestEqual(*FString::Printf(TEXT("and it is the one option %d names"),
								   Option),
				  Granted[0], PerOption[Option - 1]);
	}

	// AND A ROW WITH NO OPTION IS UNTOUCHED BY ANY OF THIS, which is every row in
	// the six trees except the capstones'. Without this the check could have been
	// written as "skip a row unless its option matches" and would have silenced
	// the whole sheet.
	Allocation.Add(FName(TEXT("Ravager_mid")), 4);
	const TMap<FName, TArray<FCataclysmStatModifier>> WithOrdinary =
		UCataclysmPassiveTree::ModifiersFor(Allocation, NodeTable, EffectTable,
											Demonic);
	const TArray<FCataclysmStatModifier>* Armour =
		WithOrdinary.Find(FName(TEXT("armor")));
	if (TestNotNull(TEXT("an ordinary node still grants its stat"), Armour))
	{
		// TWELVE FROM THE ORDINARY NODE AND THIRTY FROM THE CAPSTONE'S THIRD
		// OPTION, which is not armour, so armour holds one modifier and not two.
		TestEqual(TEXT("and only its own modifier, not the capstone's"),
				  Armour->Num(), 1);
		TestEqual(TEXT("worth three per point times four points"),
				  (*Armour)[0].Value, 12.0f);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveMinPointsTest,
	"Cataclysm.Passives.ARowWithMinPointsAppliesFromThatManyPointsAndOnlyOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A node sentence's "At 4 points: ..." clause, as a row with `MinPoints` 4.
 * Issue #1755, for Set Stance and Scarred Plate.
 *
 * THREE READINGS, AND EACH ONE CATCHES A DIFFERENT FAULT. At 3 points the row
 * grants nothing, which a threshold ignored gets wrong. At 4 it grants its value
 * once. At 8 it still grants its value once, which a threshold read as "from
 * here, per point" gets wrong: it would grant 40. The per-point row beside it
 * on the same node shows the points really are 3, 4 and 8.
 */
bool FCataclysmPassiveMinPointsTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	UDataTable* NodeTable = MakeNodeTable(*this);
	UDataTable* EffectTable = NewObject<UDataTable>();
	EffectTable->RowStruct = FCataclysmPassiveEffectRow::StaticStruct();
	const TArray<FString> Problems = EffectTable->CreateTableFromCSVString(TEXT(
		"Name,Node,Stat,ValueKind,ValuePerPoint,RequiredTags,Condition,ConditionValue,Scale,ScaleStep,Option,ReachMetres,MinPoints,ScaleMaxSteps\r\n"
		// Paid per point, from the first.
		"Ravager_low#1,Ravager_low,armor,increased,1.5,,,0,,0,0,-1,0,0\r\n"
		// "At 4 points: +5% increased Crowd Control Resistance."
		"Ravager_low#2,Ravager_low,crowd_control_resistance,increased,5.0,,,0,,0,0,-1,4,0\r\n"));
	for (const FString& Problem : Problems)
	{
		AddError(Problem);
	}
	if (!NodeTable || Problems.Num() > 0)
	{
		return false;
	}

	const TArray<FName> Demonic = {FName(TEXT("Demonic"))};
	const FName Node(TEXT("Ravager_low"));
	const auto At = [&](int32 Points)
	{
		FCataclysmPassiveAllocation Allocation;
		Allocation.Add(Node, Points);
		return UCataclysmPassiveTree::ModifiersFor(Allocation, NodeTable, EffectTable,
												   Demonic);
	};
	const auto ValueOf = [](const TMap<FName, TArray<FCataclysmStatModifier>>& Granted,
							const TCHAR* Stat)
	{
		const TArray<FCataclysmStatModifier>* Found = Granted.Find(FName(Stat));
		return Found && Found->Num() == 1 ? (*Found)[0].Value : -1.0f;
	};

	const TMap<FName, TArray<FCataclysmStatModifier>> Three = At(3);
	TestEqual(TEXT("at three points the per-point row grants 4.5"),
			  ValueOf(Three, TEXT("armor")), 4.5f, 0.001f);
	TestFalse(TEXT("and the row from four points grants nothing"),
			  Three.Contains(FName(TEXT("crowd_control_resistance"))));

	const TMap<FName, TArray<FCataclysmStatModifier>> Four = At(4);
	TestEqual(TEXT("at four points the per-point row grants 6"),
			  ValueOf(Four, TEXT("armor")), 6.0f, 0.001f);
	TestEqual(TEXT("and the row from four points grants its 5, once"),
			  ValueOf(Four, TEXT("crowd_control_resistance")), 5.0f, 0.001f);

	const TMap<FName, TArray<FCataclysmStatModifier>> Eight = At(8);
	TestEqual(TEXT("at eight points the per-point row grants 12"),
			  ValueOf(Eight, TEXT("armor")), 12.0f, 0.001f);
	TestEqual(TEXT("and the row from four points still grants 5, not 10 or 40"),
			  ValueOf(Eight, TEXT("crowd_control_resistance")), 5.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveEffectsBecomeModifiersTest,
	"Cataclysm.Passives.ASpentPointBecomesAStatModifierTimesThePointsHeld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveEffectsBecomeModifiersTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmPassiveEffectTest;

	UDataTable* NodeTable = MakeNodeTable(*this);
	UDataTable* EffectTable = MakeEffectTable(*this);
	if (!NodeTable || !EffectTable)
	{
		return false;
	}

	const TArray<FName> Demonic = {FName(TEXT("Demonic"))};

	// NOTHING SPENT GRANTS NOTHING, which is worth asserting rather than
	// assuming: an empty allocation and a missing table would look the same to
	// a caller that only checked the map was empty.
	FCataclysmPassiveAllocation Allocation;
	TestEqual(TEXT("an untouched character gets no modifiers"),
			  UCataclysmPassiveTree::ModifiersFor(Allocation, NodeTable,
												  EffectTable, Demonic).Num(),
			  0);

	// FOUR POINTS IN A NODE WORTH 3% EACH IS 12%, not 3%. Every authored value
	// is per point, which is what every description that has one says, so the
	// multiplication is the whole arithmetic and the easiest thing to leave out.
	Allocation.Add(FName(TEXT("Ravager_mid")), 4);

	const TMap<FName, TArray<FCataclysmStatModifier>> Modifiers =
		UCataclysmPassiveTree::ModifiersFor(Allocation, NodeTable, EffectTable,
											Demonic);

	const TArray<FCataclysmStatModifier>* Armour =
		Modifiers.Find(FName(TEXT("armor")));
	if (!TestNotNull(TEXT("armour got a modifier"), Armour)
		|| !TestEqual(TEXT("exactly one"), Armour->Num(), 1))
	{
		return false;
	}

	TestEqual(TEXT("worth three per point times four points"),
			  (*Armour)[0].Value, 12.0f);
	TestEqual(TEXT("in the increased bucket"),
			  static_cast<int32>((*Armour)[0].Bucket),
			  static_cast<int32>(ECataclysmStatBucket::Increased));
	TestTrue(TEXT("and it applies to everything, having no required tag"),
			 (*Armour)[0].RequiredTags.IsEmpty());

	// THE MORE BUCKET IS CARRIED ACROSS. Putting a multiplicative value into the
	// increased bucket adds it to a sum instead of multiplying, which is a
	// different number on any invested character and the same number on a fresh
	// one -- so it looks right exactly where somebody would check it.
	Allocation.Add(FName(TEXT("Ravager_side")), 2);
	const TMap<FName, TArray<FCataclysmStatModifier>> WithMore =
		UCataclysmPassiveTree::ModifiersFor(Allocation, NodeTable, EffectTable,
											Demonic);
	const TArray<FCataclysmStatModifier>* Reduction =
		WithMore.Find(FName(TEXT("damage_reduction")));
	if (!TestNotNull(TEXT("damage reduction got a modifier"), Reduction))
	{
		return false;
	}
	TestEqual(TEXT("in the more bucket"),
			  static_cast<int32>((*Reduction)[0].Bucket),
			  static_cast<int32>(ECataclysmStatBucket::More));
	TestEqual(TEXT("worth one and a half per point times two"),
			  (*Reduction)[0].Value, 3.0f);

	// A REQUIRED TAG REACHES THE MODIFIER. Without this the Saboteur's trap
	// area of effect would widen every skill in the game rather than its traps.
	Allocation.Add(FName(TEXT("Ravager_root")), 1);
	const TMap<FName, TArray<FCataclysmStatModifier>> WithTag =
		UCataclysmPassiveTree::ModifiersFor(Allocation, NodeTable, EffectTable,
											Demonic);
	const TArray<FCataclysmStatModifier>* Area =
		WithTag.Find(FName(TEXT("area_of_effect")));
	if (!TestNotNull(TEXT("area of effect got a modifier"), Area))
	{
		return false;
	}
	TestFalse(TEXT("and it is scoped rather than global"),
			  (*Area)[0].RequiredTags.IsEmpty());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveNodeWithTwoEffectsTest,
	"Cataclysm.Passives.ANodeGrantingTwoStatsGrantsBoth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveNodeWithTwoEffectsTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmPassiveEffectTest;

	UDataTable* NodeTable = MakeNodeTable(*this);
	UDataTable* EffectTable = MakeEffectTable(*this);
	if (!NodeTable || !EffectTable)
	{
		return false;
	}

	const TArray<FName> Demonic = {FName(TEXT("Demonic"))};

	// ISSUE #953. `Ravager_side` has two rows in the fixture table: 1.5 more
	// damage reduction and 7% increased critical strike multiplier. Before this
	// a node could have exactly one, because the DataTable's row name WAS the
	// node name, and the second row could not be written down at all.
	//
	// THE FAILURE THIS CATCHES IS SILENT. A lookup that answered with the first
	// row and stopped would grant half of what the node says and report nothing
	// at all -- the character would simply be weaker than the tree promises.
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(FName(TEXT("Ravager_side")), 2);

	const TMap<FName, TArray<FCataclysmStatModifier>> Modifiers =
		UCataclysmPassiveTree::ModifiersFor(Allocation, NodeTable, EffectTable,
											Demonic);

	const TArray<FCataclysmStatModifier>* Reduction =
		Modifiers.Find(FName(TEXT("damage_reduction")));
	const TArray<FCataclysmStatModifier>* Multiplier =
		Modifiers.Find(FName(TEXT("crit_multiplier")));

	if (!TestNotNull(TEXT("the node's first stat arrived"), Reduction)
		|| !TestNotNull(TEXT("and so did its second"), Multiplier))
	{
		return false;
	}

	// EACH IN ITS OWN BUCKET AND EACH TIMES THE POINTS HELD, which is what says
	// the second row went through the same path as the first rather than being
	// copied from it.
	TestEqual(TEXT("one and a half more damage reduction per point, twice"),
			  (*Reduction)[0].Value, 3.0f);
	TestEqual(TEXT("in the more bucket"),
			  static_cast<int32>((*Reduction)[0].Bucket),
			  static_cast<int32>(ECataclysmStatBucket::More));
	TestEqual(TEXT("seven percent increased critical multiplier per point, twice"),
			  (*Multiplier)[0].Value, 14.0f);
	TestEqual(TEXT("in the increased bucket"),
			  static_cast<int32>((*Multiplier)[0].Bucket),
			  static_cast<int32>(ECataclysmStatBucket::Increased));

	// AND THE COUNT SAYS TWO. A caller telling "nothing applied" from "nothing
	// was spent" reads this number, and a node with two rows added two things.
	TMap<FName, TArray<FCataclysmStatModifier>> Totals;
	TestEqual(TEXT("one node, two modifiers"),
			  UCataclysmPassiveTree::AccumulateInto(Totals, Allocation, NodeTable,
													EffectTable, Demonic),
			  2);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveConditionReachesTheModifierTest,
	"Cataclysm.Passives.ANodesConditionReachesTheModifierItGrants",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveConditionReachesTheModifierTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmPassiveEffectTest;

	UDataTable* NodeTable = MakeNodeTable(*this);
	UDataTable* EffectTable = MakeEffectTable(*this);
	if (!NodeTable || !EffectTable)
	{
		return false;
	}

	const TArray<FName> Demonic = {FName(TEXT("Demonic"))};

	// ISSUE #959. `Ravager_low` carries `health_at_or_below` with 20, which is
	// the shape the Masochist's Last Stand node uses. The two columns have to
	// survive the trip from the table into the modifier; a condition dropped on
	// the way is a bonus that applies all the time instead of some of the time,
	// silently and in the player's favour.
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(FName(TEXT("Ravager_low")), 8);

	const TMap<FName, TArray<FCataclysmStatModifier>> Modifiers =
		UCataclysmPassiveTree::ModifiersFor(Allocation, NodeTable, EffectTable,
											Demonic);

	const TArray<FCataclysmStatModifier>* Chance =
		Modifiers.Find(FName(TEXT("crit_chance")));
	if (!TestNotNull(TEXT("the node granted a critical strike chance"), Chance)
		|| !TestEqual(TEXT("exactly one"), Chance->Num(), 1))
	{
		return false;
	}

	TestEqual(TEXT("three per point times eight points"), (*Chance)[0].Value,
			  24.0f);
	TestEqual(TEXT("and it carries the health condition"),
			  static_cast<int32>((*Chance)[0].Condition),
			  static_cast<int32>(ECataclysmStatCondition::HealthAtOrBelowPercent));
	TestEqual(TEXT("at the threshold the table states"),
			  (*Chance)[0].ConditionValue, 20.0f);

	// AND THE SECOND KIND OF CONDITION MAKES THE SAME TRIP. Issue #962. The same
	// node carries `seconds_after_health_cost` with 2, which is the shape Blood
	// Rush uses. A name this build does not recognise is left unconditional
	// rather than refused, so without this the whole window would silently
	// become a bonus that holds all the time.
	const TArray<FCataclysmStatModifier>* Speed =
		Modifiers.Find(FName(TEXT("attack_speed")));
	if (TestNotNull(TEXT("the node also granted attack speed"), Speed)
		&& TestEqual(TEXT("exactly one of it"), Speed->Num(), 1))
	{
		TestEqual(TEXT("two per point times eight points"), (*Speed)[0].Value,
				  16.0f);
		TestEqual(TEXT("and it carries the window condition"),
				  static_cast<int32>((*Speed)[0].Condition),
				  static_cast<int32>(
					  ECataclysmStatCondition::WithinSecondsOfHealthCost));
		TestEqual(TEXT("for the number of seconds the table states"),
				  (*Speed)[0].ConditionValue, 2.0f);
	}

	// AND THE SECOND KIND OF WINDOW MAKES THE SAME TRIP. Issue #975. A
	// name left unrecognised is applied with NO condition at all -- a bonus
	// that holds all the time instead of for five seconds after one kind of
	// hit -- so each name needs its own check.
	const TArray<FCataclysmStatModifier>* Movement =
		Modifiers.Find(FName(TEXT("movement_speed")));
	if (TestNotNull(TEXT("the node also granted movement speed"), Movement)
		&& TestEqual(TEXT("exactly one of it"), Movement->Num(), 1))
	{
		TestEqual(TEXT("and it carries the foreign damage window"),
				  static_cast<int32>((*Movement)[0].Condition),
				  static_cast<int32>(
					  ECataclysmStatCondition::WithinSecondsOfForeignDamage));
		TestEqual(TEXT("for the number of seconds the table states"),
				  (*Movement)[0].ConditionValue, 5.0f);
	}

	// AND HOW FAR "NEAR" IS MAKES THE TRIP AS A COLUMN OF ITS OWN. Issue
	// #1597. The same node carries `enemies_in_reach_at_least` with a count of
	// 3 and a reach of 4, which is the shape `Unbreaking` uses: "You take 15%
	// less damage while three or more enemies are within 4 metres of you".
	//
	// THREE NUMBERS HAVE TO ARRIVE SEPARATELY -- the value, the count and the
	// radius -- and the radius is the one with nothing to fall back on. A
	// modifier whose reach was dropped on the way carries -1 and counts
	// NOBODY, so the node would grant nothing at all and no log line would
	// mention it.
	const TArray<FCataclysmStatModifier>* Retaliation =
		Modifiers.Find(FName(TEXT("retaliation")));
	if (TestNotNull(TEXT("the node also granted retaliation"), Retaliation)
		&& TestEqual(TEXT("exactly one of it"), Retaliation->Num(), 1))
	{
		TestEqual(TEXT("four per point times eight points"),
				  (*Retaliation)[0].Value, 32.0f);
		TestEqual(TEXT("and it carries the enemies-in-reach condition"),
				  static_cast<int32>((*Retaliation)[0].Condition),
				  static_cast<int32>(
					  ECataclysmStatCondition::EnemiesInReachAtLeast));
		TestEqual(TEXT("asking for the count the table states"),
				  (*Retaliation)[0].ConditionValue, 3.0f);
		TestEqual(TEXT("within the reach the table states"),
				  (*Retaliation)[0].ReachMetres, 4.0f);
	}

	// AND A ROW THAT COUNTS NO ENEMIES STILL CARRIES NO REACH, which is the
	// control on the four lines above. A build that stamped one row's radius
	// onto every modifier it made would pass every one of them and fail this.
	TestEqual(TEXT("a row that counts no enemies carries no reach"),
			  (*Chance)[0].ReachMetres, -1.0f);

	// AND A CONDITION THAT NAMES AN EFFECT MAKES THE TRIP TOO. Issue #962. The
	// same node carries `while_bleeding`, which is the shape Thirst for Pain
	// uses, and it is the only condition in the vocabulary that compares
	// nothing. Two things could go wrong quietly: the name could be left
	// unrecognised, which applies the bonus at ALL times rather than while
	// bleeding, and the value column could be carried across, which would make
	// the predicate compare against a number it is not supposed to have.
	const TArray<FCataclysmStatModifier>* Evasion =
		Modifiers.Find(FName(TEXT("evasion")));
	if (TestNotNull(TEXT("the node also granted evasion"), Evasion)
		&& TestEqual(TEXT("exactly one of it"), Evasion->Num(), 1))
	{
		TestEqual(TEXT("and it carries the bleeding condition"),
				  static_cast<int32>((*Evasion)[0].Condition),
				  static_cast<int32>(ECataclysmStatCondition::WhileBleeding));
		TestEqual(TEXT("carrying no value, because it compares nothing"),
				  (*Evasion)[0].ConditionValue, 0.0f);
		TestTrue(TEXT("and it is not left unconditional"),
				 (*Evasion)[0].Condition != ECataclysmStatCondition::Always);
	}

	// AND A THRESHOLD THAT POINTS UPWARDS MAKES THE TRIP. Issue #1070. The same
	// node carries `health_above` with 50, which is the shape Ceaseless Penance
	// uses and the only node in the game that asks whether health is still
	// high. An unrecognised name is left unconditional, which for that option
	// would hold a character's debuffs still at every health rather than above
	// half -- silently, and in the player's favour.
	const TArray<FCataclysmStatModifier>* Block =
		Modifiers.Find(FName(TEXT("block_chance")));
	if (TestNotNull(TEXT("the node also granted block chance"), Block)
		&& TestEqual(TEXT("exactly one of it"), Block->Num(), 1))
	{
		TestEqual(TEXT("and it carries the upward health condition"),
				  static_cast<int32>((*Block)[0].Condition),
				  static_cast<int32>(
					  ECataclysmStatCondition::HealthAbovePercent));
		TestEqual(TEXT("at the threshold the table states"),
				  (*Block)[0].ConditionValue, 50.0f);
		TestTrue(TEXT("and it is not left unconditional"),
				 (*Block)[0].Condition != ECataclysmStatCondition::Always);
	}

	// AND A ROW WITH NO CONDITION IS UNCONDITIONAL, which is every other row in
	// the fixture and every row in the game before this issue. Without this the
	// test above would pass just as well if every modifier came out conditional.
	Allocation.Add(FName(TEXT("Ravager_mid")), 1);
	const TMap<FName, TArray<FCataclysmStatModifier>> Both =
		UCataclysmPassiveTree::ModifiersFor(Allocation, NodeTable, EffectTable,
											Demonic);
	const TArray<FCataclysmStatModifier>* Armour =
		Both.Find(FName(TEXT("armor")));
	if (TestNotNull(TEXT("the unconditional node granted armour"), Armour))
	{
		TestEqual(TEXT("and it carries no condition"),
				  static_cast<int32>((*Armour)[0].Condition),
				  static_cast<int32>(ECataclysmStatCondition::Always));
	}

	return true;
}

// ---------------------------------------------------------------------------
// The one table of condition names, read by the passive tree. Issue #1581.
//
// A TABLE OF ONE ROW PER CASE, RATHER THAN MORE ROWS IN THE FIXTURE ABOVE. That
// fixture is read by a dozen tests which count modifiers and read values off
// named stats, so a row added to it for one case moves what another case
// measures. A table holding only the row under test cannot.
// ---------------------------------------------------------------------------

namespace CataclysmPassiveConditionTest
{
	/** One effect row on `Ravager_low`, the fixture node that holds 8 points. */
	UDataTable* MakeOneRow(FAutomationTestBase& Test, const TCHAR* Stat,
						   const TCHAR* Condition, const TCHAR* Value)
	{
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = FCataclysmPassiveEffectRow::StaticStruct();

		const TArray<FString> Problems = Table->CreateTableFromCSVString(
			FString::Printf(
				TEXT("Name,Node,Stat,ValueKind,ValuePerPoint,RequiredTags,")
				TEXT("Condition,ConditionValue,Scale,ScaleStep,Option,ReachMetres,MinPoints,ScaleMaxSteps\r\n")
				TEXT("Ravager_low#1,Ravager_low,%s,increased,3.0,,%s,%s,,0,0,-1,0,0\r\n"),
				Stat, Condition, Value));

		for (const FString& Problem : Problems)
		{
			Test.AddError(Problem);
		}
		return Problems.Num() == 0 ? Table : nullptr;
	}

	/**
	 * The ten predicates that compare nothing, written out here rather than
	 * asked of the function under test.
	 *
	 * DELIBERATELY A SECOND COPY OF THAT LIST. Asking
	 * `UCataclysmStatPipeline::ConditionTakesAValue` what to expect would make
	 * the test agree with the code by construction and pass whatever the code
	 * said. Writing the ten out means a change to either one has to be made
	 * in both places on purpose.
	 */
	bool ComparesNothing(const FString& Name)
	{
		return Name == TEXT("while_bleeding")
			// RULED 2026-10-07: under any damage over time. A state, as the
			// name above is, so no value.
			|| Name == TEXT("while_under_damage_over_time")
			// RULED 2026-10-08: a channelled skill of the character's own is
			// running. A state too, so no value. `channelling_for_under_seconds`
			// compares its seconds and is deliberately absent.
			|| Name == TEXT("while_channelling")
			|| Name == TEXT("class_resource_at_maximum")
			|| Name == TEXT("hit_is_melee_attack")
			|| Name == TEXT("hit_is_ranged_attack")
			|| Name == TEXT("hit_is_spell")
			|| Name == TEXT("opponent_is_boss")
			|| Name == TEXT("opponent_is_staggered")
			// ISSUE #45 AGAIN, AND THE MIRROR OF THE NAME ABOVE. One asks whether
			// whoever threw the blow is staggered and the other whether the
			// character being hit is, and they read separate fields on purpose.
			|| Name == TEXT("target_is_staggered")
			// ISSUE #1686. Whether the attacker is under crowd control, beside
			// the staggered pair; a state, so no value.
			|| Name == TEXT("opponent_is_crowd_controlled")
			// ISSUE #1686 AGAIN, ruled on #1697: a melee hit while moving. A
			// pair of states, so no value.
			|| Name == TEXT("melee_hit_while_moving")
			// ISSUE #1815, THE MISSING HALF OF THE BOSS PAIR AND ITS NEGATION.
			// `opponent_is_boss` above answers "a boss hit me"; these answer "I am
			// hitting a boss" and "I am not". Each names a state rather than a
			// threshold, so none of the three compares a value.
			|| Name == TEXT("target_is_boss")
			|| Name == TEXT("target_is_not_boss")
			// ISSUE #41'S SLICE 2. The other three movement conditions compare
			// a number, so they are deliberately absent.
			|| Name == TEXT("while_moving")
			|| Name == TEXT("while_stationary")
			// ISSUE #1515, THE THREE THAT READ AN AILMENT ON THE OTHER
			// CHARACTER. Each names its ailment, so there is no threshold for a
			// number to be. The third reads the other end of the blow, which
			// changes nothing about whether it compares a value.
			//
			// AND A FOURTH UNDER ISSUE #1642, for an enchantment rather than a
			// node: "enemies carrying a void splinter take increased damage from
			// you". It names its ailment like the three above and so compares
			// nothing either. `docs/DECISIONS.md` records why a fourth name was
			// taken rather than the parameterised column the rule points at.
			|| Name == TEXT("target_carries_void_splinter")
			// AND ONE NAMING THE SAME TWO AILMENTS FROM THE ATTACKER'S END.
			// Issue #1718, Spreading Hurt. It asks whether this character can
			// apply either at all rather than what the target carries, and it
			// compares no number for the same reason: it names its ailments.
			|| Name == TEXT("can_cripple_or_weaken")
			|| Name == TEXT("target_carries_cripple")
			|| Name == TEXT("target_carries_cripple_and_weaken")
			|| Name == TEXT("opponent_carries_weaken")
			// ISSUE #1515, THE SECOND POOL ASKED WHETHER IT IS FULL. "Full"
			// names the top of the bar rather than a number, the same as
			// `class_resource_at_maximum` above.
			|| Name == TEXT("energy_shield_at_maximum")
			// ISSUE #1981, THE SAME POOL ASKED A DIFFERENT QUESTION. "Active"
			// means held above zero rather than full, so it is not the name
			// above under another spelling: one asks whether the bar is full and
			// this asks whether any of it is left. Neither states a number.
			|| Name == TEXT("energy_shield_above_zero")
			// ISSUE #1815, THE FIRST HIT AGAINST EACH ENEMY. "First" names the
			// state of the target's record of who has struck it, not a number.
			|| Name == TEXT("target_not_yet_struck_by_you")
			|| Name == TEXT("target_not_yet_crit_by_you")
			// ISSUE #1815, THE COMBAT STATE. One meaning of "in combat" for the
			// whole game, so no row states a window of its own.
			|| Name == TEXT("in_combat")
			|| Name == TEXT("out_of_combat")
			// ISSUE #1815, THE TARGET'S DEBUFFS. Whether it carries any, and
			// whether one is a damage over time; neither is a number.
			|| Name == TEXT("target_carries_any_debuff")
			|| Name == TEXT("target_carries_a_dot")
			// ISSUE #1515, TWO HANDS. It names the weapon in hand rather than a
			// number, so it compares nothing.
			|| Name == TEXT("wielding_two_handed_weapon")
			|| Name == TEXT("target_in_your_zone")
			// THE DEATH TREES' SLICE C2, 2026-11-25: the character struck is in the asker's Siphon. It names a place,
			// so it compares nothing.
			|| Name == TEXT("target_in_your_siphon")
			// RULED 2026-10-17, THE NULL EMPEROR'S "YOUR ATTACKS": the hit an action row fires on is not a spell. It
			// names a kind of hit, so it compares nothing.
			|| Name == TEXT("hit_dealt_is_not_spell")
			// RULED 2026-10-17, THE NULL EMPEROR'S "A SILENCED ENEMY": the character struck is silenced. It names a
			// state, so it compares nothing.
			|| Name == TEXT("target_is_silenced")
			// RULED 2026-10-23 (#2235), "WHILE THE ENEMY IS MOVING": the character struck is moving. It names a
			// state, so it compares nothing.
			|| Name == TEXT("target_is_moving")
			// THE DEMONIC TREE REWORK OF 2026-11-24, "ENEMIES CARRYING YOUR CURSE": the character struck carries a
			// curse the asker laid. It names a state, so it compares nothing.
			|| Name == TEXT("target_carries_your_curse")
			// THE DEATH TREES' SLICE C4a (2026-11-25), DEATH'S PATIENCE'S "AN ENEMY THAT CARRIES YOUR POISON OR BLEED":
			// the character struck carries a Poison or a Bleed the asker applied. It names a state, so it compares
			// nothing.
			|| Name == TEXT("target_carries_your_poison_or_bleed")
			// THE DEATH TREES' SLICE C4c1 (2026-11-25), PASSED ON'S "YOUR HIT": the kill being acted on was made by a hit.
			// It names a state, so it compares nothing.
			|| Name == TEXT("killing_blow_was_a_hit")
			// THE SHADOW TREE'S SLICE S6 (2026-12-20), RELENTLESS'S "DIE FROM YOUR BLEED OR POISONS": the kill being
			// acted on was made by a tick of a Bleed or a Poison. It names a state, so it compares nothing.
			|| Name == TEXT("killing_blow_was_bleed_or_poison")
			// THE DEATH TREES' SLICE C4d1 (2026-11-25), REAPER'S EDGE'S "THOSE KILLS": the kill being paid for and acted
			// on was an execute. It names a state, so it compares nothing.
			|| Name == TEXT("kill_was_an_execute")
			// THE DEATH TREES' SLICE C6a (2026-11-25), BRIM'S "YOUR NEXT HIT IS A CRITICAL STRIKE": the character holds a
			// next-hit critical strike charge. It names a state, so it compares nothing.
			|| Name == TEXT("next_hit_is_critical")
			// THE DEATH TREES' SLICE C6b1 (2026-11-25): a hit from behind, a target at full health, and your Poison alone.
			// Each names a state, so each compares nothing.
			|| Name == TEXT("target_struck_from_behind")
			|| Name == TEXT("target_at_full_health")
			|| Name == TEXT("target_carries_your_poison")
			// AND HUNTING GROUND'S "no enemy within", the Death trees' slice C6b3: a state, its radius the reach.
			|| Name == TEXT("no_enemy_in_reach")
			// AND GRAVE COLD'S "enemies that have Necrosis", the Death trees' slice C6d1: a state of the target.
			|| Name == TEXT("target_carries_necrosis")
			// AND THE SHADOW'S DEATHMARK'S "It takes 30% more damage from you", the Death trees' slice C6e: a state.
			|| Name == TEXT("target_marked_by_you")
			// AND GUARD THE MASTER'S "enemies with threat against you", slice M3 of the minion threat build: a state.
			|| Name == TEXT("target_has_threat_against_you")
			// AND FIRST AMONG THE DEAD'S "your permanent minion with the most maximum health", the Death line's finishing
			// slice B (2026-11-26): a state of the minion asking.
			|| Name == TEXT("minion_has_your_most_maximum_health")
			// AND DEATH MADE FLESH'S "the Fervour you hold no longer adds to your damage", the Soul Collector keystone
			// rework (issue #2951): a state of the character.
			|| Name == TEXT("fervour_held_adds_damage")
			// THE BERSERKER'S STATES, 2026-11-25: "DUAL WIELD ONLY", "WHILE IN WRATH" AND "WHILE IN FRENZY". Each names
			// a state, so each compares nothing.
			|| Name == TEXT("dual_wielding")
			|| Name == TEXT("in_wrath")
			|| Name == TEXT("in_frenzy")
			// THE SABOTEUR'S DEVICE CONDITIONS, 2026-11-25: the two that name a state. `own_gadget_within_metres` and
			// `seconds_after_gadget_struck` compare their metres and seconds and are deliberately absent.
			|| Name == TEXT("target_not_yet_triggered_your_trap")
			|| Name == TEXT("no_room_for_a_trap")
			// THE WAR TREES' SLICE E1 (2026-11-27): an ailment the target carries, and whether a Shield is held.
			|| Name == TEXT("target_carries_bleed")
			|| Name == TEXT("holding_shield")
			|| Name == TEXT("not_holding_shield")
			|| Name == TEXT("attack_at_full_fervour")
			|| Name == TEXT("blow_was_critical")
			|| Name == TEXT("blow_was_not_critical")
			|| Name == TEXT("while_crowd_controlled")
			|| Name == TEXT("dual_wielding_outside_frenzy")
			|| Name == TEXT("hit_taken_was_unblocked")
			|| Name == TEXT("gadget_reprieved_below_full_health");
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveUnknownConditionTest,
	"Cataclysm.Passives.APassiveRowNamingAConditionThisBuildCannotJudgeGrantsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A condition name the build cannot judge grants nothing at all. Issue #1581.
 *
 * WHAT IT USED TO DO, AND WHY IT WAS THE WORST AVAILABLE ANSWER. The name was
 * logged and the modifier was then applied with NO condition, so a row nobody
 * could judge became a bonus that held all the time. That is silent, and it is
 * in the player's favour, which is the combination that survives playtesting.
 *
 * THE CONTROL IS ASSERTED FIRST AND IT IS NOT DECORATION. Without it this test
 * would pass just as well against a build that granted nothing for EVERY row,
 * which is the obvious way to break the fix.
 */
bool FCataclysmPassiveUnknownConditionTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmPassiveConditionTest;

	UDataTable* NodeTable = MakeNodeTable(*this);
	if (!NodeTable)
	{
		return false;
	}

	const TArray<FName> Demonic = {FName(TEXT("Demonic"))};
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(FName(TEXT("Ravager_low")), 8);

	// THE CONTROL. A name this build does know grants its modifier.
	UDataTable* Known = MakeOneRow(*this, TEXT("crit_chance"),
								   TEXT("health_at_or_below"), TEXT("20"));
	if (!Known)
	{
		return false;
	}

	TMap<FName, TArray<FCataclysmStatModifier>> FromKnown;
	TestEqual(TEXT("a row this build can judge adds one modifier"),
			  UCataclysmPassiveTree::AccumulateInto(FromKnown, Allocation,
													NodeTable, Known, Demonic),
			  1);
	TestTrue(TEXT("and it is the stat the row names"),
			 FromKnown.Contains(FName(TEXT("crit_chance"))));

	// AND THE ROW NOBODY CAN JUDGE. The name is written to be one nothing will
	// ever add: the point is that it is absent from the shared table.
	UDataTable* Unknown = MakeOneRow(*this, TEXT("crit_chance"),
									 TEXT("no_such_condition_exists"),
									 TEXT("20"));
	if (!Unknown)
	{
		return false;
	}

	TMap<FName, TArray<FCataclysmStatModifier>> FromUnknown;
	TestEqual(TEXT("a row naming a condition this build cannot judge adds "
				   "nothing"),
			  UCataclysmPassiveTree::AccumulateInto(FromUnknown, Allocation,
													NodeTable, Unknown,
													Demonic),
			  0);
	TestFalse(TEXT("and the stat it named was not granted"),
			  FromUnknown.Contains(FName(TEXT("crit_chance"))));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveSharedConditionTableTest,
	"Cataclysm.Passives.AConditionOnlyTheSharedTableKnewNowReachesAPassiveModifier",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `hit_is_spell` reaches a passive modifier. Issue #1581.
 *
 * THE NAME IS CHOSEN BECAUSE IT IS THE EXACT GAP. Issue #1578 added four names
 * to `CONDITIONS` in the generator and to the stat pipeline's table, and not to
 * the chain this function used to carry. Both tests that hold the names
 * together read the generator and the pipeline, so all of them passed while a
 * passive row naming one of the four would have been granted with no condition.
 *
 * AND IT CARRIES NO VALUE, which is the second half of the same row. This is
 * one of the ten predicates that compare nothing, so a build copying the value
 * across would hand it a threshold it has no meaning for.
 */
bool FCataclysmPassiveSharedConditionTableTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmPassiveConditionTest;

	UDataTable* NodeTable = MakeNodeTable(*this);
	// A VALUE IS WRITTEN INTO THE ROW ON PURPOSE. The generator refuses to write
	// one beside a predicate that compares nothing, so the only way to find out
	// whether this reader would copy it is to hand it one.
	UDataTable* EffectTable = MakeOneRow(*this, TEXT("spell_damage"),
										 TEXT("hit_is_spell"), TEXT("7"));
	if (!NodeTable || !EffectTable)
	{
		return false;
	}

	const TArray<FName> Demonic = {FName(TEXT("Demonic"))};
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(FName(TEXT("Ravager_low")), 8);

	const TMap<FName, TArray<FCataclysmStatModifier>> Modifiers =
		UCataclysmPassiveTree::ModifiersFor(Allocation, NodeTable, EffectTable,
											Demonic);

	const TArray<FCataclysmStatModifier>* Spell =
		Modifiers.Find(FName(TEXT("spell_damage")));
	if (!TestNotNull(TEXT("the node granted spell damage"), Spell)
		|| !TestEqual(TEXT("exactly one"), Spell->Num(), 1))
	{
		return false;
	}

	TestEqual(TEXT("three per point times eight points"), (*Spell)[0].Value,
			  24.0f);
	TestEqual(TEXT("and it carries the spell condition"),
			  static_cast<int32>((*Spell)[0].Condition),
			  static_cast<int32>(ECataclysmStatCondition::HitIsSpell));
	TestTrue(TEXT("and it is not left unconditional"),
			 (*Spell)[0].Condition != ECataclysmStatCondition::Always);
	TestEqual(TEXT("carrying no value, because it compares nothing"),
			  (*Spell)[0].ConditionValue, 0.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveDistanceConditionTest,
	"Cataclysm.Passives.ADistanceConditionReachesAPassiveModifierCarryingItsThreshold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `attacker_beyond_metres` reaches a modifier AND keeps its number.
 *
 * THE OPPOSITE ASSERTION FROM THE TEST ABOVE, and that is why it is its own
 * test. `hit_is_spell` must come out with NO value, because it compares nothing;
 * this one must come out carrying 6, because the whole predicate is a
 * comparison. A build that copied the value for every condition would pass the
 * first and a build that copied it for none would pass neither, so the pair
 * catches both mistakes.
 *
 * SIX METRES IS THE NODE'S OWN THRESHOLD. Standing Apart, the Ritualist's
 * 100-point capstone third option, reads "You take 25% less damage from enemies
 * more than 6 metres away from you", and `game/Data/PassiveEffects.csv` carries
 * exactly that row.
 */
bool FCataclysmPassiveDistanceConditionTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmPassiveConditionTest;

	UDataTable* NodeTable = MakeNodeTable(*this);
	UDataTable* EffectTable = MakeOneRow(*this, TEXT("damage_taken"),
										 TEXT("attacker_beyond_metres"), TEXT("6"));
	if (!NodeTable || !EffectTable)
	{
		return false;
	}

	const TArray<FName> Demonic = {FName(TEXT("Demonic"))};
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(FName(TEXT("Ravager_low")), 8);

	const TMap<FName, TArray<FCataclysmStatModifier>> Modifiers =
		UCataclysmPassiveTree::ModifiersFor(Allocation, NodeTable, EffectTable,
											Demonic);

	const TArray<FCataclysmStatModifier>* Taken =
		Modifiers.Find(FName(TEXT("damage_taken")));
	if (!TestNotNull(TEXT("the node granted damage taken"), Taken)
		|| !TestEqual(TEXT("exactly one"), Taken->Num(), 1))
	{
		return false;
	}

	TestEqual(TEXT("and it carries the distance condition"),
			  static_cast<int32>((*Taken)[0].Condition),
			  static_cast<int32>(ECataclysmStatCondition::OpponentBeyondMetres));
	TestTrue(TEXT("and it is not left unconditional"),
			 (*Taken)[0].Condition != ECataclysmStatCondition::Always);
	TestEqual(TEXT("carrying the threshold the row states, because it compares one"),
			  (*Taken)[0].ConditionValue, 6.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveEveryConditionNameTest,
	"Cataclysm.Passives.EveryConditionNameASheetMayWriteReachesAPassiveModifier",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Every name a data sheet may write reaches a passive modifier. Issue #1581.
 *
 * THE TEST THAT KEEPS THE LISTS FROM PARTING AGAIN, and it is the reason
 * `AllConditionNames` exists. Naming the conditions by hand here would pass for
 * ever after somebody adds a thirteenth, which is exactly how the passive tree
 * came to be four names behind without any test noticing.
 *
 * THE NAMES COME FROM THE ENGINE'S OWN TABLE, and `CONDITIONS` in
 * `tools/generate_datatables.py` is held equal to that table by
 * `tools/tests/test_stat_condition_names_match_the_engine.py`. So the two
 * together say every name the generator may write is one a passive row can
 * carry.
 *
 * AND THE VALUE RULE FOR EACH, which is the other half of reading a condition.
 * Every row here is handed a value of 7; the ten predicates that compare
 * nothing must come out with none, and the rest must carry it.
 */
bool FCataclysmPassiveEveryConditionNameTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmPassiveConditionTest;

	UDataTable* NodeTable = MakeNodeTable(*this);
	if (!NodeTable)
	{
		return false;
	}

	TArray<FString> Names;
	UCataclysmStatPipeline::AllConditionNames(Names);

	// WITHOUT THIS, AN EMPTY LIST WOULD MAKE THE LOOP BELOW ASSERT NOTHING and
	// the test would pass having checked no name at all.
	if (!TestTrue(TEXT("the shared table names at least twelve conditions"),
				  Names.Num() >= 12))
	{
		return false;
	}

	const TArray<FName> Demonic = {FName(TEXT("Demonic"))};
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(FName(TEXT("Ravager_low")), 8);

	for (const FString& Name : Names)
	{
		// THE NAME RESOLVES THROUGH THE SHARED READER AT ALL.
		ECataclysmStatCondition Resolved = ECataclysmStatCondition::Always;
		if (!TestTrue(*FString::Printf(TEXT("%s resolves through ConditionNamed"),
									   *Name),
					  UCataclysmStatPipeline::ConditionNamed(Name, Resolved)))
		{
			continue;
		}

		UDataTable* EffectTable = MakeOneRow(*this, TEXT("armor"), *Name,
											 TEXT("7"));
		if (!EffectTable)
		{
			return false;
		}

		const TMap<FName, TArray<FCataclysmStatModifier>> Modifiers =
			UCataclysmPassiveTree::ModifiersFor(Allocation, NodeTable,
												EffectTable, Demonic);

		const TArray<FCataclysmStatModifier>* Armour =
			Modifiers.Find(FName(TEXT("armor")));
		if (!TestNotNull(*FString::Printf(TEXT("%s granted its modifier"), *Name),
						 Armour)
			|| !TestEqual(*FString::Printf(TEXT("%s granted exactly one"), *Name),
						  Armour->Num(), 1))
		{
			continue;
		}

		TestEqual(*FString::Printf(TEXT("%s reached the modifier as itself"),
								   *Name),
				  static_cast<int32>((*Armour)[0].Condition),
				  static_cast<int32>(Resolved));
		TestTrue(*FString::Printf(TEXT("%s did not come out unconditional"),
								  *Name),
				 (*Armour)[0].Condition != ECataclysmStatCondition::Always);

		const float Expected = ComparesNothing(Name) ? 0.0f : 7.0f;
		TestEqual(*FString::Printf(TEXT("%s carries the value it should"), *Name),
				  (*Armour)[0].ConditionValue, Expected);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveScaleReachesTheModifierTest,
	"Cataclysm.Passives.ANodesScaleReachesTheModifierItGrants",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveScaleReachesTheModifierTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmPassiveEffectTest;

	UDataTable* NodeTable = MakeNodeTable(*this);
	UDataTable* EffectTable = MakeEffectTable(*this);
	if (!NodeTable || !EffectTable)
	{
		return false;
	}

	const TArray<FName> Demonic = {FName(TEXT("Demonic"))};

	// ISSUE #968. `Ravager_low` carries a third row with `health_missing` and a
	// step of 5, which is the shape Vicious Onslaught uses. The two scale
	// columns have to survive the trip from the table into the modifier.
	//
	// A SCALE DROPPED ON THE WAY IS WORSE THAN A CONDITION DROPPED ON THE WAY.
	// A lost condition grants a bonus more often than the design said; a lost
	// scale would grant its FULL value at every state, which for a node like
	// this is the bonus a character at death's door earns, handed to one at
	// full health.
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(FName(TEXT("Ravager_low")), 8);

	const TMap<FName, TArray<FCataclysmStatModifier>> Modifiers =
		UCataclysmPassiveTree::ModifiersFor(Allocation, NodeTable, EffectTable,
											Demonic);

	const TArray<FCataclysmStatModifier>* Health =
		Modifiers.Find(FName(TEXT("max_health")));
	if (!TestNotNull(TEXT("the node granted maximum health"), Health)
		|| !TestEqual(TEXT("exactly one of it"), Health->Num(), 1))
	{
		return false;
	}

	TestEqual(TEXT("two per point times eight points"), (*Health)[0].Value,
			  16.0f);
	TestEqual(TEXT("and it carries the missing-health scale"),
			  static_cast<int32>((*Health)[0].Scale),
			  static_cast<int32>(
				  ECataclysmStatScale::PerPercentOfMaximumHealthMissing));
	TestEqual(TEXT("in steps of the size the table states"),
			  (*Health)[0].ScaleStep, 5.0f);

	// AND A ROW WITH NO SCALE IS FIXED, which is every other row in the fixture
	// and every row in the game before this issue. Without this the checks above
	// would pass just as well if every modifier came out scaling.
	const TArray<FCataclysmStatModifier>* Chance =
		Modifiers.Find(FName(TEXT("crit_chance")));
	if (TestNotNull(TEXT("the unscaled row on the same node granted its stat"),
					Chance))
	{
		TestEqual(TEXT("and it carries no scale"),
				  static_cast<int32>((*Chance)[0].Scale),
				  static_cast<int32>(ECataclysmStatScale::Fixed));
		TestEqual(TEXT("and no step"), (*Chance)[0].ScaleStep, 0.0f);
	}

	// AND THE SECOND SCALE IS A DIFFERENT ENUMERATOR. Issue #994. `Ravager_low`
	// carries a fifth row with `health_owed`, and this is what would notice a
	// build that mapped both names onto one enumerator: every assertion above
	// would still pass, and Compound Interest would silently pay for being hurt
	// rather than for being in debt.
	const TArray<FCataclysmStatModifier>* Leech =
		Modifiers.Find(FName(TEXT("life_leech")));
	if (TestNotNull(TEXT("the owed-health row granted its stat"), Leech))
	{
		TestEqual(TEXT("one per point times eight points"), (*Leech)[0].Value,
				  8.0f);
		TestEqual(TEXT("and it carries the owed-health scale"),
				  static_cast<int32>((*Leech)[0].Scale),
				  static_cast<int32>(
					  ECataclysmStatScale::PerPercentOfMaximumHealthOwed));
		TestEqual(TEXT("in steps of the size the table states"),
				  (*Leech)[0].ScaleStep, 5.0f);
		TestTrue(TEXT("and it is not the missing-health scale"),
				 (*Leech)[0].Scale
					 != ECataclysmStatScale::PerPercentOfMaximumHealthMissing);
	}

	// AND THE THREE STACK NAMES REACH THREE DIFFERENT ENUMERATORS. Issues
	// #1002, #1003 and #1004. Checked together rather than one at a time,
	// because what would go wrong is two names landing on one enumerator, and no
	// single row can see that: a node would count somebody else's stacks, which
	// are granted by a different event and expire on a different clock, and the
	// arithmetic would run perfectly.
	const TPair<const TCHAR*, ECataclysmStatScale> Stacks[] = {
		{TEXT("armor"), ECataclysmStatScale::PerStackOfSanguineMomentum},
		{TEXT("magic_find"), ECataclysmStatScale::PerStackOfBloodlust},
		{TEXT("dot_damage"), ECataclysmStatScale::PerStackOfCarnage},
	};

	for (const TPair<const TCHAR*, ECataclysmStatScale>& Each : Stacks)
	{
		const TArray<FCataclysmStatModifier>* Found =
			Modifiers.Find(FName(Each.Key));
		if (!TestNotNull(FString::Printf(TEXT("the stack row granted '%s'"),
										 Each.Key), Found))
		{
			continue;
		}

		TestEqual(FString::Printf(TEXT("'%s' carries the scale its name asked "
									   "for"), Each.Key),
				  static_cast<int32>((*Found)[0].Scale),
				  static_cast<int32>(Each.Value));
		TestEqual(FString::Printf(TEXT("'%s' scales in single stacks"),
								  Each.Key),
				  (*Found)[0].ScaleStep, 1.0f);
	}

	// AND THE DEBUFF COUNT IS A FOURTH ENUMERATOR, NOT ONE OF THOSE THREE.
	// Issue #962. It is counted by the same arithmetic a stack is, which is
	// exactly why it needs its own check: a build that mapped `debuffs_carried`
	// onto a stack enumerator would produce a number, the node would grow with
	// something, and nothing would say it was growing with the wrong thing.
	const TArray<FCataclysmStatModifier>* SpellDamage =
		Modifiers.Find(FName(TEXT("spell_damage")));
	if (TestNotNull(TEXT("the debuff row granted spell damage"), SpellDamage)
		&& TestEqual(TEXT("exactly one of it"), SpellDamage->Num(), 1))
	{
		TestEqual(TEXT("and it carries the debuff scale"),
				  static_cast<int32>((*SpellDamage)[0].Scale),
				  static_cast<int32>(ECataclysmStatScale::PerDebuffCarried));
		TestEqual(TEXT("counting single debuffs"),
				  (*SpellDamage)[0].ScaleStep, 1.0f);
		TestTrue(TEXT("and it is none of the three stack scales"),
				 (*SpellDamage)[0].Scale
					 != ECataclysmStatScale::PerStackOfSanguineMomentum
				 && (*SpellDamage)[0].Scale
					 != ECataclysmStatScale::PerStackOfBloodlust
				 && (*SpellDamage)[0].Scale
					 != ECataclysmStatScale::PerStackOfCarnage);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveStatsHaveAttributesTest,
	"Cataclysm.Passives.EveryStatAPassiveNodeGrantsHasAnAttributeBehindIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveStatsHaveAttributesTest::RunTest(const FString&)
{
	// A STAT WITH NO ATTRIBUTE BEHIND IT IS DROPPED IN SILENCE.
	// `UCataclysmPlayerClassStats::ApplyTo` loops over `StatToAttribute` rather
	// than over the modifiers, so a passive node granting a stat missing from
	// that map applies nothing, reports nothing, and leaves the character
	// exactly as if the node had never been bought. That is how `attack_speed`
	// was worth nothing for some time -- issue #120 -- and it is the failure a
	// misspelt stat name in the workbook produces.
	//
	// THE WHOLE FILE RATHER THAN THE THREE STATS THAT PROMPTED IT. The generator
	// checks a stat name against the class stat lines, the attribute table, and
	// since issue #954 against any flat row in the effects sheet itself, which a
	// name misspelt the same way twice would pass. This is what does not.
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const TMap<FString, FGameplayAttribute>& Attributes =
		UCataclysmPlayerClassStats::StatToAttribute();

	// AND THE STATS THAT DELIBERATELY HAVE NO ATTRIBUTE. Issue #1733.
	//
	// THE REASON ABOVE STOPPED BEING TRUE WHEN #1724 MERGED, and this is where
	// it shows. `ApplyTo` no longer loops only over `StatToAttribute`: a third
	// pass loops over `StatsWithNoAttribute()` and RECORDS those stats without
	// writing any attribute, so a passive row naming one of them is not dropped.
	// Bespoke code reads them directly: the minion stats' increases in
	// `UCataclysmCommand::AttackIntervalScaleFor`,
	// `ACataclysmMinion::AttackTarget` and `ACataclysmMinion::Spawn`, and, since
	// issue #1791, whether `mana_on_hit` is removed in
	// `UCataclysmSkillTemplate::ApplyManaOnHit`.
	//
	// READ FROM THE ENGINE'S OWN LIST RATHER THAN RESTATED HERE, so this test
	// and the code it checks cannot disagree about which stats are exempt. Three
	// places needed these names and each had its own copy before #1733.
	//
	// AN EXEMPTION IS A PROMISE AND THIS TEST DOES NOT KEEP IT. All it does is
	// stop refusing them. That every name on that list is really read by code is
	// held by
	// `Cataclysm.StatExemption.EveryStatWithNoAttributeIsActuallyRead`,
	// which is the half issue #1025 was missing.
	const TArray<FString>& Exempt =
		UCataclysmPlayerClassStats::StatsWithNoAttribute();

	int32 Checked = 0;
	int32 Exempted = 0;
	for (const TPair<FName, uint8*>& Row : EffectTable->GetRowMap())
	{
		const auto* Effect =
			reinterpret_cast<const FCataclysmPassiveEffectRow*>(Row.Value);
		if (!Effect || Effect->Stat.IsEmpty())
		{
			continue;
		}

		++Checked;
		if (Exempt.Contains(Effect->Stat))
		{
			++Exempted;
			continue;
		}

		TestTrue(*FString::Printf(
					 TEXT("%s grants '%s', which has an attribute behind it"),
					 *Row.Key.ToString(), *Effect->Stat),
				 Attributes.Contains(Effect->Stat));
	}

	// AND SAY HOW MANY TOOK THE EXEMPTION, so a build where the exemption
	// swallowed everything is visible rather than silently green. A reader who
	// sees this climb without the list growing has found a misspelling that
	// happens to match an exempt name.
	AddInfo(FString::Printf(
		TEXT("%d passive rows checked, %d of them exempt from needing an "
			 "attribute"),
		Checked, Exempted));

	// Without this the loop above passes on an empty table, which is what a
	// stale or unbuilt asset looks like.
	TestTrue(TEXT("the effect table has rows at all"), Checked >= 24);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveDormantTreeGrantsNothingTest,
	"Cataclysm.Passives.ATreeNoEquippedWeaponReachesGrantsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveDormantTreeGrantsNothingTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmPassiveEffectTest;

	UDataTable* NodeTable = MakeNodeTable(*this);
	UDataTable* EffectTable = MakeEffectTable(*this);
	if (!NodeTable || !EffectTable)
	{
		return false;
	}

	// POINTS IN BOTH TREES. Bulwark is War and Ravager is Demonic, so a
	// character carrying one damage type reaches exactly one of them.
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(FName(TEXT("Ravager_mid")), 1);
	Allocation.Add(FName(TEXT("Bulwark_root")), 1);

	const TArray<FName> Demonic = {FName(TEXT("Demonic"))};
	const TMap<FName, TArray<FCataclysmStatModifier>> AsDemonic =
		UCataclysmPassiveTree::ModifiersFor(Allocation, NodeTable, EffectTable,
											Demonic);

	// THE PROJECT OWNER'S DECISION OF 2026-08-25, made arithmetic. The Bulwark
	// node is worth 50% armour and the Ravager one 3%; if the dormant tree were
	// counted the total would be 53.
	const TArray<FCataclysmStatModifier>* Armour =
		AsDemonic.Find(FName(TEXT("armor")));
	if (!TestNotNull(TEXT("armour got a modifier"), Armour)
		|| !TestEqual(TEXT("exactly one, from the reachable tree"),
					  Armour->Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("worth only what the reachable tree grants"),
			  (*Armour)[0].Value, 3.0f);

	// AND THE POINTS ARE STILL SPENT. Dormant is not refunded: the allocation is
	// untouched by any of this.
	TestEqual(TEXT("both points are still spent"), Allocation.Total(), 2);
	TestEqual(TEXT("including the one in the tree that grants nothing"),
			  Allocation.PointsIn(FName(TEXT("Bulwark_root"))), 1);

	// CARRYING BOTH DAMAGE TYPES TURNS BOTH TREES ON, which is what
	// multiclassing is.
	const TArray<FName> Both = {FName(TEXT("Demonic")), FName(TEXT("War"))};
	const TMap<FName, TArray<FCataclysmStatModifier>> AsBoth =
		UCataclysmPassiveTree::ModifiersFor(Allocation, NodeTable, EffectTable,
											Both);
	const TArray<FCataclysmStatModifier>* BothArmour =
		AsBoth.Find(FName(TEXT("armor")));
	if (!TestNotNull(TEXT("armour got modifiers"), BothArmour))
	{
		return false;
	}
	TestEqual(TEXT("now both trees contribute"), BothArmour->Num(), 2);

	// AND NO WEAPON AT ALL REACHES NOTHING.
	TestEqual(TEXT("a character carrying no damage type gets nothing"),
			  UCataclysmPassiveTree::ModifiersFor(Allocation, NodeTable,
												  EffectTable,
												  TArray<FName>()).Num(), 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveReachesTheCharactersArmourTest,
	"Cataclysm.Passives.ASpentPointChangesWhatARealCharactersArmourIsWorth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveReachesTheCharactersArmourTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	// THE REAL TABLES, because this is the end-to-end path: the point has to
	// reach an attribute on a real character through the real pipeline.
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable)
		|| !TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	// A DEMONIC NODE WORTH 2% ARMOUR PER POINT, on the Demonic tree the
	// character reaches by default: the Ravager's Hardened.
	//
	// IT WAS THE MASOCHIST'S IRON HIDE, 3% A POINT, UNTIL THE TREE REWORK THE
	// PROJECT OWNER APPROVED ON 2026-11-24 made that node Provoked, melee damage
	// after being hit, and left the Masochist tree no node granting armour alone.
	//
	// ASKED BY NODE AND NOT BY ROW NAME, which stopped being the same string on
	// issue #953 when a node gained the right to several effect rows.
	const FName Node(TEXT("Ravager_basic_a_stem1"));
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	if (!TestEqual(TEXT("that node has one authored effect"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and it is armour"), Effects[0]->Stat, FString(TEXT("armor")));

	const float Before = AbilitySystem->GetNumericAttribute(
		UCataclysmCombatAttributeSet::GetArmorAttribute());

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 6);
	State->SetPassiveAllocation(Allocation, TArray<FName>());

	// THE ONE REAL ENTRY POINT. Nothing calls the passive tree directly here:
	// refreshing the character's attributes is what a worn item change does, and
	// it is where the passive tree was joined in.
	Equipment->RefreshAttributes(AbilitySystem);

	const float After = AbilitySystem->GetNumericAttribute(
		UCataclysmCombatAttributeSet::GetArmorAttribute());

	// TWELVE PER CENT MORE ARMOUR, from six points worth two per cent each.
	// Asserted as a relationship rather than as a figure, because the base comes
	// from the class stat line at the character's level and pinning it here
	// would make this test fail whenever either is tuned.
	TestTrue(*FString::Printf(TEXT("armour rose from %.1f to %.1f"), Before, After),
			 After > Before);
	TestTrue(*FString::Printf(
				 TEXT("by about twelve per cent: %.1f against %.1f expected"),
				 After, Before * 1.12f),
			 FMath::IsNearlyEqual(After, Before * 1.12f, Before * 0.02f));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveGivesTheMasochistLifeLeechTest,
	"Cataclysm.Passives.ASpentPointGivesAMasochistLifeLeechItHasNoBaseFor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveGivesTheMasochistLifeLeechTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using Vital = UCataclysmVitalAttributeSet;

	// WHAT WENT WRONG. Issue #1105. `game/Data/ClassStats.csv` gives a base life
	// leech to one class, the Ravager. The Masochist has none, and neither does
	// the shared `Default` line it falls back to, so its base is zero. Both of
	// the tree's life leech nodes were `increased` rows, and the three-bucket
	// pipeline is `(base + flat) x (1 + increases) x more`, so 36% increased of
	// nothing is nothing. The project owner spent 14 points on them and reported
	// from play: "I should be getting life leech or something I thought, but it
	// seems like I have no healing."
	//
	// BRUTAL DETERMINATION IS NOW THE SOURCE, and Undying Hunger increases what it
	// supplies. It was a flat 0.4% a point; since the tree rework the project
	// owner approved on 2026-11-24 it was "+1% Life Leech for every 2 points",
	// five flat rows of 1 from 2, 4, 6, 8 and 10 points; since the "every point
	// pays" batch (2026-12-20) it is one flat row of 0.5% a point, so ten points
	// still give 5% and the first point gives 0.5%. This test is the end-to-end statement:
	// a point spent on a real character, through the real pipeline, reaching an
	// attribute that was zero and could not have been anything else.
	//
	// THE OTHER DIRECTION IS CHECKED IN PYTHON, by
	// `test_no_node_is_worth_nothing_to_its_own_class` in
	// `tools/tests/test_passive_effects_match_the_node_text.py`, which fails if
	// any node's every row increases a stat its own class has no base for.
	//
	// AND IT IS THE SAME FAULT AS ISSUE #980, THE OTHER WAY ROUND. That one was
	// a node increasing `retaliation`, which only the Masochist's class line
	// names, so it was worth nothing on any other class. `FScopedPlayerClass`
	// below exists because of it. This is a node increasing `life_leech`, which
	// only the RAVAGER's line names, on a node only a Masochist can reach.

	// AS A MASOCHIST AND NOT AS WHATEVER RAN LAST. The default class is the
	// Ravager, which HAS a base life leech of 2.98% at level 100, so this test
	// would measure the Ravager's base rather than the node and the assertion
	// that the character starts at zero would fail. The class also decides which
	// base every other stat stands on; `RefreshAttributes` reads it.
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class can be set"), AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_basic_spine_004"));
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	if (!TestEqual(TEXT("Brutal Determination grants one row, paid every point"),
				   Effects.Num(), 1))
	{
		return false;
	}
	for (const FCataclysmPassiveEffectRow* Effect : Effects)
	{
		TestEqual(TEXT("each is life leech"), Effect->Stat, FString(TEXT("life_leech")));

		// THE BUCKET IS THE WHOLE POINT OF THE FIX AND IS ASSERTED, rather than
		// left for the arithmetic below to imply. An `increased` row here would
		// be worth nothing, and this test would then be measuring the wrong
		// thing quietly.
		TestEqual(TEXT("supplying a base rather than increasing one"),
				  Effect->ValueKind, FString(TEXT("flat")));
		TestEqual(TEXT("0.5% a point"), Effect->ValuePerPoint, 0.5f, 0.001f);
		TestEqual(TEXT("from the first point"), Effect->MinPoints, 0);
	}

	const FGameplayAttribute Leech = Vital::GetLifeLeechAttribute();

	// NOTHING TO BEGIN WITH, WHICH IS THE CLASS LINE SPEAKING. Said out loud
	// because it is the fact the whole issue turns on: were this ever non-zero,
	// the assertion at the end would pass without the node doing anything.
	const float Before = AbilitySystem->GetNumericAttribute(Leech);
	TestEqual(TEXT("a Masochist starts with no life leech at all"), Before, 0.0f,
			  0.001f);

	// ONE POINT FIRST: the first point pays.
	FCataclysmPassiveAllocation Partway;
	Partway.Add(Node, 1);
	State->SetPassiveAllocation(Partway, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);
	TestEqual(TEXT("one point gives half a per cent"), AbilitySystem->GetNumericAttribute(Leech), 0.5f, 0.001f);

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 10);
	State->SetPassiveAllocation(Allocation, TArray<FName>());

	// THE ONE REAL ENTRY POINT, the same one the armour test above uses:
	// refreshing a character's attributes is what a worn item change does, and
	// it is where the passive tree was joined in.
	Equipment->RefreshAttributes(AbilitySystem);

	const float After = AbilitySystem->GetNumericAttribute(Leech);

	// FIVE PER CENT, FROM TEN POINTS: half of one a point. Pinned as a figure
	// rather than as a relationship, unlike the armour test above, and the
	// difference is the point: armour has a class base that tuning moves, and
	// this stat has none, so the whole of what is here came from the node.
	TestEqual(*FString::Printf(TEXT("ten points give five per cent: %.2f"), After),
			  After, 5.0f, 0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveFervourTradeKeystoneTest,
	"Cataclysm.Passives.AFervourKeystoneMultipliesItsOwnSourceAndLeavesTheOtherAlone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Flesh Craver and Blood Tithe, the two keystones that each multiply one of the
 * two ways Fervour is gained. Issue #978.
 *
 * THEY WERE TRADES UNTIL THE TREE REWORK THE PROJECT OWNER APPROVED ON
 * 2026-11-24, and this test was named for that: "AKeystoneMultipliesOneFervour
 * SourceAndDividesTheOther". Each gave 30% more of one source and 50% less of
 * the other. The owner's rule of that day makes keystones upgrades by default,
 * and both lost their "50% less" row: Flesh Craver is "You gain 30% more Fervour
 * from health lost to damage" and Blood Tithe "You gain 30% more Fervour from
 * health spent as an ability cost", one `more` row each.
 *
 * THE FIRST KEYSTONES IN THE PROJECT THAT GRANT ANYTHING. Every authored passive
 * effect before these two was on a basic node.
 * `UCataclysmPassiveTree::AccumulateInto` never looked at a node's kind, so
 * nothing had to change for them to work -- but nothing had proved it either.
 *
 * AND THE FIRST `more` MULTIPLIERS OUTSIDE THE BULWARK TREE. The two words are
 * what makes a keystone a keystone: `docs/DECISIONS.md` on 2026-08-14 records
 * "more" and "less" as "the multipliers that apply separately instead of joining
 * the additive bucket". An `increased` row would pass every other check in
 * `tools/tests/test_passive_effects_match_the_node_text.py` and be the wrong
 * arithmetic -- the difference only shows on a character that already has other
 * modifiers on the same stat, which is exactly the character nobody tests on.
 *
 * THE END-TO-END PATH AND NOT THE FIXTURE, for the reason
 * `ASpentPointChangesWhatARealCharactersArmourIsWorth` gives: a fixture proves
 * the table is read, and this has to prove the real rows reach a real
 * character's real Fervour rate.
 *
 * READ THROUGH `RateFor` AND NOT OFF THE ATTRIBUTE, because that is what the
 * game does. `UCataclysmFervour::Move` asks `RateFor` on every hit, and
 * `RateFor` runs the stat pipeline again rather than trusting the attribute.
 */
bool FCataclysmPassiveFervourTradeKeystoneTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	// THE TREE'S STARTING NODE IS WHAT THERE IS TO MULTIPLY. It grants a flat 1
	// to each of the three rates, and no class line names any of them, so a
	// character without it has a rate of zero and a multiplier on zero is zero.
	// Both keystones are worth nothing on their own and that is correct.
	const FName Start(TEXT("Masochist_basic_spine_000"));
	const FName FleshCraver(TEXT("Masochist_keystone_fc_kC"));
	const FName BloodTithe(TEXT("Masochist_keystone_bt_kC"));

	const FName FromDamage(UCataclysmFervour::FromDamageStat);
	const FName FromCost(UCataclysmFervour::FromCostStat);

	// WHAT THE TWO KEYSTONES ARE AUTHORED AS, checked before anything is spent.
	// A row silently rewritten from `more` to `increased` would still make both
	// rates move, so the assertions below would pass while the arithmetic was
	// wrong on any character carrying another modifier on the same stat.
	for (const FName& Node : {FleshCraver, BloodTithe})
	{
		const TArray<const FCataclysmPassiveEffectRow*> Effects =
			UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
		if (!TestEqual(*FString::Printf(TEXT("%s grants one stat, its own source"),
										*Node.ToString()),
					   Effects.Num(), 1))
		{
			return false;
		}
		for (const FCataclysmPassiveEffectRow* Effect : Effects)
		{
			TestEqual(*FString::Printf(TEXT("%s grants %s multiplicatively"),
									   *Node.ToString(), *Effect->Stat),
					  Effect->ValueKind, FString(TEXT("more")));
		}
	}

	// A helper that spends a fresh allocation and reads both rates back.
	const auto RatesAfterSpending =
		[&](const TArray<TPair<FName, int32>>& Nodes) -> TPair<float, float>
	{
		FCataclysmPassiveAllocation Allocation;
		for (const TPair<FName, int32>& Node : Nodes)
		{
			Allocation.Add(Node.Key, Node.Value);
		}
		State->SetPassiveAllocation(Allocation, TArray<FName>());

		// THE ONE REAL ENTRY POINT, the same one the armour test uses. Nothing
		// calls the passive tree directly.
		Equipment->RefreshAttributes(AbilitySystem);

		return TPair<float, float>(
			UCataclysmFervour::RateFor(AbilitySystem, FromDamage,
									   FGameplayTagContainer()),
			UCataclysmFervour::RateFor(AbilitySystem, FromCost,
									   FGameplayTagContainer()));
	};

	// THE STARTING NODE ALONE, WHICH IS THE FIGURE THE KEYSTONES CHANGE. Without
	// this the two assertions below could both hold on a character whose rates
	// were already 1.3 and 0.5 for some other reason.
	const TPair<float, float> Plain = RatesAfterSpending({{Start, 1}});
	TestEqual(TEXT("the starting node alone gives a rate of one from damage"),
			  Plain.Key, 1.0f, 0.001f);
	TestEqual(TEXT("and a rate of one from a health cost"), Plain.Value, 1.0f,
			  0.001f);

	// FLESH CRAVER: "You gain 30% more Fervour from health lost to damage."
	const TPair<float, float> Craver =
		RatesAfterSpending({{Start, 1}, {FleshCraver, 1}});
	TestEqual(TEXT("Flesh Craver multiplies the damage rate by 1.30"),
			  Craver.Key, 1.30f, 0.001f);
	TestEqual(TEXT("and leaves the cost rate at one"), Craver.Value, 1.0f, 0.001f);

	// AND IT MULTIPLIES RATHER THAN JOINING THE SUM, WHICH NEEDS A SECOND
	// MODIFIER ON THE SAME STAT BEFORE THE TWO CAN DIFFER AT ALL.
	//
	// THIS IS THE ONLY ASSERTION HERE THAT CAN SEE THE BUCKET. Everything above
	// gives the same figure whether the keystone lands in the `more` bucket or
	// the `increased` one, because one modifier times 1.30 and one modifier plus
	// 30% are the same number. `docs/DECISIONS.md` says exactly this about the
	// failure being invisible on the character nobody tests on, so the test has
	// to build the character it is visible on.
	//
	// Open Wounds is "+5% increased Fervour gained from health lost to damage
	// per point" since 2026-11-24 and holds eight points, so it is +40% in the
	// increases bracket:
	//
	//     as a multiplier   1 x 1.40 x 1.30       = 1.82
	//     as an increase    1 x (1 + 0.40 + 0.30) = 1.70
	const FName OpenWounds(TEXT("Masochist_basic_spine_006"));
	const TPair<float, float> Stacked =
		RatesAfterSpending({{Start, 1}, {OpenWounds, 8}, {FleshCraver, 1}});
	TestEqual(TEXT("the keystone multiplies the increases bracket rather than "
				   "joining it"),
			  Stacked.Key, 1.82f, 0.001f);

	// BLOOD TITHE IS THE MIRROR OF IT, and asserting both is what shows each
	// keystone's row reaches its own source and not whichever stat comes first.
	const TPair<float, float> Tithe =
		RatesAfterSpending({{Start, 1}, {BloodTithe, 1}});
	TestEqual(TEXT("Blood Tithe leaves the damage rate at one"), Tithe.Key, 1.0f,
			  0.001f);
	TestEqual(TEXT("and multiplies the cost rate by 1.30"), Tithe.Value, 1.30f,
			  0.001f);

	// AND THE MULTIPLIER REACHES THE FERVOUR ACTUALLY GAINED, not only the rate
	// the pipeline reports. `UCataclysmFervour::GainFromDamage` is what a hit
	// calls; a rate that moved while the gain did not would be a node that reads
	// as working and grants nothing.
	//
	// 100 OF 500 MAXIMUM HEALTH IS 20% OF THE CHARACTER, so at a rate of 1 that
	// is 20 Fervour, and at Blood Tithe's multiplied cost rate it is 26.
	AbilitySystem->SetNumericAttributeBase(
		UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 500.0f);
	AbilitySystem->SetNumericAttributeBase(
		UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 0.0f);
	AbilitySystem->SetNumericAttributeBase(
		UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(),
		100.0f);

	TestEqual(TEXT("under Blood Tithe a fifth of the character's health spent "
				   "as a cost grants 30% more than twenty"),
			  UCataclysmFervour::GainFromHealthCost(AbilitySystem, 100.0f),
			  26.0f, 0.001f);
	TestEqual(TEXT("and a fifth lost to damage still grants the whole twenty"),
			  UCataclysmFervour::GainFromDamage(AbilitySystem, 100.0f,
												FGameplayTagContainer()),
			  20.0f, 0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveReciprocityScalesWithFervourTest,
	"Cataclysm.Passives.ReciprocityGrowsWithTheFervourARealCharacterHolds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Reciprocity, the keystone whose bonus grows with the resource. Issue #980.
 *
 * "Your Retaliation damage is increased by 1% for each point of Fervour you
 * currently hold."
 *
 * THE REAL TABLE AND A REAL CHARACTER, for the reason
 * `ASpentPointChangesWhatARealCharactersArmourIsWorth` gives. A fixture proves
 * the columns are read; this has to prove the authored row reaches a character.
 *
 * READ THROUGH `StatForSkill` AND NOT OFF THE ATTRIBUTE, and that is not a
 * choice here. A modifier that scales with a state is never folded into a
 * gameplay attribute, so the attribute is the figure WITHOUT this node and stays
 * that way however much Fervour is held. Reading it would show nothing moving
 * and prove the opposite of what is wanted.
 */
bool FCataclysmPassiveReciprocityScalesWithFervourTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	// THE CHARACTER HAS TO BE A MASOCHIST, AND THAT IS NOT A TEST DETAIL. The
	// Masochist is the only line of `game/Data/ClassStats.csv` naming
	// `retaliation` at all, so every other class stands on a base of zero and an
	// increase multiplies nothing however well the rest of the chain works.
	//
	// FOUND BY THIS TEST FAILING. Written without it the character sat on the
	// starting class, its retaliation was 0.0, and the assertion that there was
	// something to grow is what said so.
	//
	// BEFORE THE CHARACTER IS SPAWNED, so nothing is ever built on the wrong
	// class line. `RefreshAttributes` would overwrite it later, but a test that
	// depends on an overwrite is a test that breaks when the order changes.
	//
	// THE CONSOLE VARIABLE RATHER THAN CALLING `ApplyTo` WITH THE NAME, so the
	// path stays the one a running game takes.
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_keystone_spine_003"));
	const FName Stat(TEXT("retaliation"));

	// WHAT THE ROW IS AUTHORED AS, checked before anything is spent. A scale
	// column silently emptied would leave a flat +1% that never grew, and every
	// figure below would still be a number.
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	if (!TestEqual(TEXT("Reciprocity grants one stat"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and it is retaliation"), Effects[0]->Stat,
			  FString(TEXT("retaliation")));
	TestEqual(TEXT("scaled by how much of the pool is held"), Effects[0]->Scale,
			  FString(TEXT("class_resource_held")));
	TestEqual(TEXT("one point at a time"), Effects[0]->ScaleStep, 1.0f);

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	const auto RetaliationHolding = [&](float Held) -> float
	{
		AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
			Held);
		return AbilitySystem->StatForSkill(
			Stat, FGameplayTagContainer(),
			AbilitySystem->GetNumericAttribute(
				UCataclysmCombatAttributeSet::GetRetaliationAttribute()));
	};

	// THE FIGURE WITH AN EMPTY BAR IS WHAT THE OTHER TWO ARE MEASURED AGAINST.
	// It is not pinned to a number: the base comes from the Masochist class stat
	// line at whatever level the character was created on, and pinning it would
	// make this fail whenever either is tuned.
	const float Empty = RetaliationHolding(0.0f);
	if (!TestTrue(*FString::Printf(
					  TEXT("the character has retaliation to grow (%.1f)"), Empty),
				  Empty > 0.0f))
	{
		return false;
	}

	TestEqual(TEXT("fifty Fervour held is half as much again"),
			  RetaliationHolding(50.0f), Empty * 1.50f, Empty * 0.001f);
	TestEqual(TEXT("and a full hundred doubles it"),
			  RetaliationHolding(100.0f), Empty * 2.0f, Empty * 0.001f);

	// AND THE GAMEPLAY ATTRIBUTE DOES NOT MOVE WITH IT, which is the whole
	// reason the blow sent back has to ask rather than read. This is not a
	// defect being tolerated; it is the rule that keeps a scaled bonus from
	// going stale, asserted so that folding it into the attribute one day would
	// be a deliberate change rather than an accident.
	const float AttributeAtFull = AbilitySystem->GetNumericAttribute(
		UCataclysmCombatAttributeSet::GetRetaliationAttribute());
	TestEqual(TEXT("the attribute is unchanged by a full bar"), AttributeAtFull,
			  Empty, Empty * 0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveScopedNodeGrantsNothingTest,
	"Cataclysm.Passives.ATagScopedNodeReachesOnlyTheSkillsItNames",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A passive node scoped by a tag reaches the skills it names, and no others.
 *
 * WHAT THIS REPLACED. Until issue #943 this test was named
 * `ATagScopedNodeGrantsNothingYet` and asserted the opposite: that a node naming
 * any required tag reached nothing at all. That was true and it was a defect.
 * `UCataclysmPlayerClassStats::ApplyTo` works every stat out with an empty tag
 * container -- correctly, because a character sheet has no skill in hand -- and
 * then threw the base and the modifier list away, so a skill had nothing left to
 * ask with and every scoped modifier in the game was lost.
 *
 * WHAT MAKES IT WORK NOW. `ApplyTo` keeps what each stat was worked out from, as
 * `FCataclysmStatInputs` on the ability system component, and
 * `UCataclysmAbilitySystemComponent::StatForSkill` runs the same pipeline over
 * them with the skill's own tags. The project owner chose that route on
 * 2026-08-25; it is what Path of Exile and Last Epoch both do.
 *
 * THE THREE ASSERTIONS ARE A SET AND EACH ONE RULES SOMETHING OUT:
 *
 *   the trap skill gets it       -- or the modifier is still being discarded
 *   the untagged skill does not  -- or scoping has been turned off altogether,
 *                                   which would widen every skill in the game
 *   the character sheet does not -- because a sheet has no skill in hand, and
 *                                   that rule did not change
 *
 * THE UNSCOPED NODE IS THE CONTROL AND IT IS NOT DECORATION. Without it this
 * test would pass just as happily if the Saboteur tree were unreachable, if the
 * allocation never arrived, or if `RefreshAttributes` did nothing.
 */
bool FCataclysmPassiveScopedNodeGrantsNothingTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	// WAR RATHER THAN THE DEFAULT DEMONIC, because both nodes below are in War
	// trees: `docs/Cataclysm_GDD_v2.md` gives War the Bulwark, Berserker and
	// Saboteur classes. A character carrying Demonic reaches neither, and the
	// test would then measure a dormant tree instead of a dropped modifier.
	State->SetCreationChoice(FName(TEXT("Greataxe")), FName(TEXT("War")));

	// THE ONLY SCOPED ROW IN game/Data/PassiveEffects.csv, and the only one this
	// gap can be shown with. It is worth 15% area of effect per point.
	const FName Scoped(TEXT("Saboteur_basic_trap_deep_001"));
	// AND AN UNSCOPED ONE IN THE OTHER WAR TREE, worth 3% armour per point.
	const FName Unscoped(TEXT("Bulwark_basic_trunk_001"));

	// READ OUT OF THE REAL TABLE RATHER THAN ASSUMED. Re-authoring the sheet is
	// how this test would quietly stop measuring anything: drop the tag from the
	// Saboteur row and the assertions below still pass while proving nothing.
	//
	// ASKED BY NODE AND NOT BY ROW NAME. They stopped being the same string on
	// issue #953, when a node gained the right to several effect rows.
	const TArray<const FCataclysmPassiveEffectRow*> ScopedRows =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Scoped);
	const TArray<const FCataclysmPassiveEffectRow*> UnscopedRows =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Unscoped);
	if (!TestEqual(TEXT("the scoped node has one authored effect"),
				   ScopedRows.Num(), 1)
		|| !TestEqual(TEXT("and so does the unscoped one"),
					  UnscopedRows.Num(), 1))
	{
		return false;
	}
	const FCataclysmPassiveEffectRow* ScopedRow = ScopedRows[0];
	const FCataclysmPassiveEffectRow* UnscopedRow = UnscopedRows[0];
	TestEqual(TEXT("the scoped one is area of effect"), ScopedRow->Stat,
			  FString(TEXT("area_of_effect")));
	TestFalse(TEXT("and it really is scoped"), ScopedRow->RequiredTags.IsEmpty());
	TestEqual(TEXT("the unscoped one is armour"), UnscopedRow->Stat,
			  FString(TEXT("armor")));
	TestTrue(TEXT("and it really is unscoped"),
			 UnscopedRow->RequiredTags.IsEmpty());

	const float AreaBefore = AbilitySystem->GetNumericAttribute(
		UCataclysmCombatAttributeSet::GetAreaOfEffectAttribute());
	const float ArmourBefore = AbilitySystem->GetNumericAttribute(
		UCataclysmCombatAttributeSet::GetArmorAttribute());

	// BOTH NODES FILLED, IN ONE ALLOCATION AND ONE REFRESH, so the two results
	// cannot differ because of anything but the tag.
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Scoped, 6);
	Allocation.Add(Unscoped, 8);
	State->SetPassiveAllocation(Allocation, TArray<FName>());

	Equipment->RefreshAttributes(AbilitySystem);

	const float AreaAfter = AbilitySystem->GetNumericAttribute(
		UCataclysmCombatAttributeSet::GetAreaOfEffectAttribute());
	const float ArmourAfter = AbilitySystem->GetNumericAttribute(
		UCataclysmCombatAttributeSet::GetArmorAttribute());

	// THE CONTROL. Eight points at 3% each is 24% more armour, so the tree is
	// reachable, the points arrived, and the refresh ran.
	TestTrue(*FString::Printf(TEXT("armour rose from %.1f to %.1f"),
							  ArmourBefore, ArmourAfter),
			 ArmourAfter > ArmourBefore);
	TestTrue(*FString::Printf(
				 TEXT("by about a quarter: %.1f against %.1f expected"),
				 ArmourAfter, ArmourBefore * 1.24f),
			 FMath::IsNearlyEqual(ArmourAfter, ArmourBefore * 1.24f,
								  ArmourBefore * 0.02f));

	// THE CHARACTER SHEET IS UNCHANGED, AND THAT IS CORRECT RATHER THAN THE BUG.
	// A sheet has no skill in hand, so a bonus that applies only to traps must
	// not be shown as though it applied to everything. Issue #943 changed where
	// the scoped bonus is applied, not this rule.
	TestEqual(*FString::Printf(
				  TEXT("the character sheet's area of effect is unchanged: "
					   "%.1f against %.1f"),
				  AreaAfter, AreaBefore),
			  AreaAfter, AreaBefore);

	// AND NOW THE POINT OF ALL OF IT. Six points at 15% each is 90% more area of
	// effect, for a skill that carries the tag the node names and for no other.
	FGameplayTagContainer TrapTags;
	TrapTags.AddTag(UGameplayTagsManager::Get().RequestGameplayTag(
		FName(TEXT("Type.Trap")), /*ErrorIfNotFound=*/false));
	if (!TestEqual(TEXT("the trap tag exists in the vocabulary"),
				   TrapTags.Num(), 1))
	{
		return false;
	}

	const float ForATrap = AbilitySystem->StatForSkill(
		FName(TEXT("area_of_effect")), TrapTags, AreaAfter);
	const float ForAnythingElse = AbilitySystem->StatForSkill(
		FName(TEXT("area_of_effect")), FGameplayTagContainer(), AreaAfter);

	TestTrue(*FString::Printf(
				 TEXT("a trap is widened by about ninety per cent: %.1f against "
					  "%.1f expected, from a sheet value of %.1f"),
				 ForATrap, AreaAfter * 1.90f, AreaAfter),
			 FMath::IsNearlyEqual(ForATrap, AreaAfter * 1.90f,
								  AreaAfter * 0.02f));

	// WITHOUT THIS THE TEST WOULD PASS IF SCOPING WERE TURNED OFF ALTOGETHER,
	// which would widen every skill in the game instead of the traps.
	TestEqual(*FString::Printf(
				  TEXT("and a skill carrying no tags is not widened: %.1f "
					   "against %.1f"),
				  ForAnythingElse, AreaAfter),
			  ForAnythingElse, AreaAfter);

	return true;
}


// ---------------------------------------------------------------------------
// Where the tree is drawn
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveExtentTest,
	"Cataclysm.Passives.ATreesExtentIsTheRectangleItsNodesOccupy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveExtentTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	UDataTable* NodeTable = MakeNodeTable(*this);
	if (!NodeTable)
	{
		return false;
	}

	// The built tree's Ravager nodes sit at (0,0), (0,100), (0,200), (100,100),
	// (-100,100), (300,0) and (300,100).
	const FCataclysmTreeExtent Extent =
		UCataclysmPassiveTreeLayout::ExtentOf(NodeTable, TEXT("Ravager"));

	TestTrue(TEXT("nodes were found"), Extent.bAny);
	TestEqual(TEXT("the leftmost node"), Extent.Least.X, -100.0);
	TestEqual(TEXT("the topmost"), Extent.Least.Y, 0.0);
	TestEqual(TEXT("the rightmost"), Extent.Most.X, 300.0);
	TestEqual(TEXT("the lowest"), Extent.Most.Y, 200.0);
	TestEqual(TEXT("so the centre is between them"), Extent.Centre(),
			  FVector2D(100.0, 100.0));
	TestEqual(TEXT("and the span is the difference"), Extent.Span(),
			  FVector2D(400.0, 200.0));

	// A TREE THAT IS NOT THERE HAS NO EXTENT, and `bAny` is how a caller tells
	// that from a tree whose nodes all sit on one point. Fitting a view to a
	// rectangle of nothing would divide by zero.
	const FCataclysmTreeExtent Missing =
		UCataclysmPassiveTreeLayout::ExtentOf(NodeTable, TEXT("Necromancer"));
	TestFalse(TEXT("a tree that does not exist has no extent"), Missing.bAny);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveZoomToFitTest,
	"Cataclysm.Passives.TheViewFitsTheWholeTreeInsideThePanel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveZoomToFitTest::RunTest(const FString&)
{
	FCataclysmTreeExtent Extent;
	Extent.bAny = true;
	Extent.Least = FVector2D(-500.0, -100.0);
	Extent.Most = FVector2D(500.0, 100.0);          // 1000 wide, 200 tall

	// A PANEL WITH ROOM FOR 800 BY 620 ONCE THE MARGIN IS TAKEN OFF BOTH SIDES.
	// The width allows 800/1000 = 0.8 and the height 620/200 = 3.1.
	const FVector2D Panel(800.0 + UCataclysmPassiveTreeLayout::FitMarginPx * 2.0,
						  620.0 + UCataclysmPassiveTreeLayout::FitMarginPx * 2.0);

	// THE SMALLER OF THE TWO, so the tree fits both ways rather than one. Taking
	// the larger would fit the height and run a fifth of the width off each
	// side, which is the mistake that looks right on a tall tree.
	TestEqual(TEXT("the width binds, not the height"),
			  UCataclysmPassiveTreeLayout::ZoomToFit(Extent, Panel), 0.8f);

	// AND THE ANSWER IS CLAMPED. A panel far larger than the tree would
	// otherwise fit it at a zoom of ten and draw one node across the screen.
	const FVector2D Huge(100000.0, 100000.0);
	TestEqual(TEXT("a very large panel is capped at the largest zoom"),
			  UCataclysmPassiveTreeLayout::ZoomToFit(Extent, Huge),
			  UCataclysmPassiveTreeLayout::LargestZoom);

	// A PANEL SMALLER THAN THE MARGIN LEAVES NEGATIVE ROOM, which would give a
	// negative zoom and mirror the whole tree.
	const FVector2D Tiny(10.0, 10.0);
	TestEqual(TEXT("a panel smaller than its own margin is capped at the "
				   "smallest zoom"),
			  UCataclysmPassiveTreeLayout::ZoomToFit(Extent, Tiny),
			  UCataclysmPassiveTreeLayout::SmallestZoom);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveScreenPositionTest,
	"Cataclysm.Passives.WhatIsFocusedSitsInTheMiddleOfThePanelAtAnyZoom",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveScreenPositionTest::RunTest(const FString&)
{
	const FVector2D Panel(1000.0, 600.0);
	const FVector2D Focus(200.0, -50.0);

	// THE POINT BEING LOOKED AT IS IN THE MIDDLE, WHATEVER THE ZOOM. That is
	// what makes zooming keep looking at the same thing rather than drifting
	// towards a corner, and it is the property the whole view rests on.
	for (const float Zoom : {0.25f, 1.0f, 2.5f})
	{
		TestEqual(*FString::Printf(TEXT("the focus is centred at zoom %.2f"), Zoom),
				  UCataclysmPassiveTreeLayout::ScreenPositionFor(Focus, Focus,
																 Zoom, Panel),
				  Panel * 0.5);
	}

	// A NODE 100 UNITS RIGHT OF THE FOCUS IS 100 PIXELS RIGHT AT A ZOOM OF ONE,
	// and 200 at a zoom of two.
	const FVector2D Right = Focus + FVector2D(100.0, 0.0);
	TestEqual(TEXT("at a zoom of one"),
			  UCataclysmPassiveTreeLayout::ScreenPositionFor(Right, Focus, 1.0f,
															 Panel),
			  Panel * 0.5 + FVector2D(100.0, 0.0));
	TestEqual(TEXT("and twice as far at a zoom of two"),
			  UCataclysmPassiveTreeLayout::ScreenPositionFor(Right, Focus, 2.0f,
															 Panel),
			  Panel * 0.5 + FVector2D(200.0, 0.0));

	// AND THE REVERSE ANSWERS THE SAME POINT. Turning a click into a place in
	// the tree is the same arithmetic backwards, so a mistake in either would
	// show up here rather than as a click that selected the wrong node.
	const FVector2D Somewhere(613.0, 77.0);
	const FVector2D ThereAndBack = UCataclysmPassiveTreeLayout::ScreenPositionFor(
		UCataclysmPassiveTreeLayout::TreePositionFor(Somewhere, Focus, 1.7f, Panel),
		Focus, 1.7f, Panel);
	TestTrue(*FString::Printf(TEXT("a point survives the round trip: %s against %s"),
							  *ThereAndBack.ToString(), *Somewhere.ToString()),
			 ThereAndBack.Equals(Somewhere, 0.01));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveEdgeGeometryTest,
	"Cataclysm.Passives.AnEdgeIsARectangleTurnedToPointAtItsFarEnd",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveEdgeGeometryTest::RunTest(const FString&)
{
	FVector2D At;
	FVector2D Size;
	float Angle = 0.0f;

	// STRAIGHT RIGHT IS NO ROTATION AT ALL, which is the case that tells a sign
	// mistake from a scale mistake.
	UCataclysmPassiveTreeLayout::EdgeGeometry(FVector2D(10.0, 20.0),
											  FVector2D(110.0, 20.0), 3.0f,
											  At, Size, Angle);
	TestEqual(TEXT("it starts at the near end"), At, FVector2D(10.0, 20.0));
	TestEqual(TEXT("it is as long as the gap"), Size.X, 100.0);
	TestEqual(TEXT("and as thick as asked"), Size.Y, 3.0);
	TestEqual(TEXT("and points right"), Angle, 0.0f);

	// STRAIGHT DOWN IS NINETY DEGREES, POSITIVE. Screen y grows downwards, so a
	// line to a node below turns clockwise. Getting this sign wrong mirrors
	// every edge about the horizontal and the tree looks plausible upside down,
	// which is why it is asserted rather than left to be noticed.
	UCataclysmPassiveTreeLayout::EdgeGeometry(FVector2D(0.0, 0.0),
											  FVector2D(0.0, 50.0), 3.0f,
											  At, Size, Angle);
	TestEqual(TEXT("a line to a node below is fifty long"), Size.X, 50.0);
	TestEqual(TEXT("and turns ninety degrees clockwise"), Angle, 90.0f);

	// AND A DIAGONAL IS THE HYPOTENUSE.
	UCataclysmPassiveTreeLayout::EdgeGeometry(FVector2D(0.0, 0.0),
											  FVector2D(30.0, 40.0), 3.0f,
											  At, Size, Angle);
	TestEqual(TEXT("three, four, five"), Size.X, 50.0);

	// TWO POINTS IN THE SAME PLACE HAVE NO DIRECTION AND MUST NOT BE AN ERROR.
	UCataclysmPassiveTreeLayout::EdgeGeometry(FVector2D(7.0, 7.0),
											  FVector2D(7.0, 7.0), 3.0f,
											  At, Size, Angle);
	TestEqual(TEXT("a zero-length edge is zero long"), Size.X, 0.0);
	TestEqual(TEXT("and points right rather than nowhere"), Angle, 0.0f);

	// A LINE IS NEVER THINNER THAN ONE PIXEL, however far the view is zoomed
	// out. At the smallest zoom the thickness asked for is 0.3, and a rectangle
	// less than a pixel tall is drawn as nothing at all.
	UCataclysmPassiveTreeLayout::EdgeGeometry(FVector2D(0.0, 0.0),
											  FVector2D(10.0, 0.0), 0.3f,
											  At, Size, Angle);
	TestEqual(TEXT("a very thin line is still one pixel"), Size.Y, 1.0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveZoomStepsTest,
	"Cataclysm.Passives.EveryWheelNotchChangesTheViewByTheSameProportion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveZoomStepsTest::RunTest(const FString&)
{
	// A FACTOR PER NOTCH RATHER THAN AN AMOUNT. Adding a fixed step makes one
	// notch nothing when zoomed out and an enormous jump when zoomed in.
	const float In = UCataclysmPassiveTreeLayout::ZoomAfterNotches(1.0f, 1.0f);
	TestTrue(TEXT("one notch in makes it larger"), In > 1.0f);

	const float Back = UCataclysmPassiveTreeLayout::ZoomAfterNotches(In, -1.0f);
	TestTrue(*FString::Printf(TEXT("and one notch back returns to where it was: "
								   "%.4f against 1.0"), Back),
			 FMath::IsNearlyEqual(Back, 1.0f, 0.0001f));

	// THE RANGE HOLDS AT BOTH ENDS whatever is asked for.
	TestEqual(TEXT("scrolling out forever stops at the smallest"),
			  UCataclysmPassiveTreeLayout::ZoomAfterNotches(1.0f, -1000.0f),
			  UCataclysmPassiveTreeLayout::SmallestZoom);
	TestEqual(TEXT("and scrolling in forever stops at the largest"),
			  UCataclysmPassiveTreeLayout::ZoomAfterNotches(1.0f, 1000.0f),
			  UCataclysmPassiveTreeLayout::LargestZoom);

	// NOT-A-NUMBER IS CLAMPED RATHER THAN PASSED THROUGH. Every comparison
	// against it is false, so FMath::Clamp on its own would hand it back and
	// every node would be placed nowhere at all.
	TestEqual(TEXT("a zoom that is not a number becomes the smallest"),
			  UCataclysmPassiveTreeLayout::ClampZoom(
				  std::numeric_limits<float>::quiet_NaN()),
			  UCataclysmPassiveTreeLayout::SmallestZoom);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveRealTreesFitTest,
	"Cataclysm.Passives.EveryRealTreeFitsAnOrdinaryPanelAtAReadableZoom",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPassiveRealTreesFitTest::RunTest(const FString&)
{
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the passive node table loads"), NodeTable))
	{
		return false;
	}

	// A PANEL ABOUT THE SIZE THE SCREEN ACTUALLY GETS, measured from a play
	// session at 2500 pixels wide.
	const FVector2D Panel(2400.0, 900.0);

	for (const FString& Tree : UCataclysmPassiveTree::TreeNames(NodeTable))
	{
		const FCataclysmTreeExtent Extent =
			UCataclysmPassiveTreeLayout::ExtentOf(NodeTable, Tree);
		TestTrue(*FString::Printf(TEXT("%s has an extent"), *Tree), Extent.bAny);

		const float Fit = UCataclysmPassiveTreeLayout::ZoomToFit(Extent, Panel);

		// NOT SQUEEZED TO THE FLOOR. If a real tree needed the smallest zoom to
		// fit, the whole thing would open as a field of dots and the fit would
		// be useless. Measured: the widest tree is 3,600 units and the panel
		// leaves 2,220, so the tightest fit is about 0.6.
		TestTrue(*FString::Printf(
					 TEXT("%s fits at a readable zoom of %.2f, not the floor"),
					 *Tree, Fit),
				 Fit > UCataclysmPassiveTreeLayout::SmallestZoom * 2.0f);

		// AND EVERY NODE REALLY IS INSIDE THE PANEL AT THAT ZOOM, which is the
		// thing "fit" means and the thing the arithmetic could get wrong.
		for (const FName& Node : UCataclysmPassiveTree::NodesIn(NodeTable, Tree))
		{
			const FCataclysmPassiveNodeRow* Row =
				UCataclysmPassiveTree::FindNode(NodeTable, Node);
			if (!Row)
			{
				continue;
			}

			const FVector2D At = UCataclysmPassiveTreeLayout::ScreenPositionFor(
				FVector2D(Row->PositionX, Row->PositionY), Extent.Centre(), Fit,
				Panel);

			TestTrue(*FString::Printf(TEXT("%s lands inside the panel at %s"),
									  *Node.ToString(), *At.ToString()),
					 At.X >= 0.0 && At.X <= Panel.X
						 && At.Y >= 0.0 && At.Y <= Panel.Y);
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveThirstForPainOnARealCharacterTest,
	"Cataclysm.Passives.ThirstForPainSpeedsUpARealCharactersSwingForEachStackOfBloodlust",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Thirst for Pain on a real character, holding real stacks of Bloodlust.
 *
 * "+1% increased Attack Speed per point for each stack of Bloodlust you have."
 *
 * IT READ "While you are Bleeding, +2% increased Attack Speed per point" UNTIL
 * THE TREE REWORK THE PROJECT OWNER APPROVED ON 2026-11-24, and this test was
 * `ThirstForPainSpeedsUpARealCharactersSwingWhileItBleeds`. The audit found the
 * Flesh Craver limb had no source of Bleeding, so the node now reads the stacks
 * Blood Offering, its parent, supplies: one for each hit taken, up to five.
 *
 * THE STACKS ARE GRANTED THE WAY A HIT TAKEN GRANTS THEM, through
 * `UCataclysmStacks::NoteDamageTaken`, and read where the game reads them:
 * `CurrentConditions` counts them, the pipeline scales the row by the count, and
 * `UCataclysmBasicAttack` asks for attack speed through `StatForSkill`.
 *
 * THE SWING TIME AND NOT THE STAT, because the swing time is what a player
 * experiences. A faster attack speed is a SHORTER gap between swings, so the
 * assertion runs the opposite way from the percentage and is worth stating in
 * those terms.
 */
bool FCataclysmPassiveThirstForPainOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_basic_fc_a2"));

	// WHAT THE ROW IS AUTHORED AS, checked before anything is spent. A scale
	// column silently emptied would leave a plain +8% attack speed, and the
	// "faster with stacks" assertion below would still find a bigger number -- it
	// would simply also be bigger with no stacks, which the first half catches.
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	if (!TestEqual(TEXT("Thirst for Pain grants one stat"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and it is attack speed"), Effects[0]->Stat,
			  FString(TEXT("attack_speed")));
	TestEqual(TEXT("for each stack of Bloodlust"),
			  Effects[0]->Scale, FString(TEXT("bloodlust_stacks")));
	TestTrue(TEXT("with no condition"), Effects[0]->Condition.IsEmpty());
	TestEqual(TEXT("one percent a point"), Effects[0]->ValuePerPoint, 1.0f);

	// EIGHT POINTS, WHICH IS THE NODE'S OWN MAXIMUM, so the figure below is what
	// a player who committed to it actually gets: 8% a stack.
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 8);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	const float Unhurt = UCataclysmBasicAttack::SecondsBetweenSwingsFor(
		AbilitySystem);
	if (!TestTrue(*FString::Printf(TEXT("the character swings at all (%.4fs)"),
								   Unhurt), Unhurt > 0.0f))
	{
		return false;
	}

	// NO STACK YET, SO NOTHING HAS CHANGED.
	TestEqual(TEXT("an unhurt character holds no Bloodlust"),
			  UCataclysmStacks::Held(AbilitySystem, ECataclysmStackKind::Bloodlust), 0);

	// THREE HITS TAKEN, THREE STACKS.
	for (int32 Hit = 0; Hit < 3; ++Hit)
	{
		UCataclysmStacks::NoteDamageTaken(AbilitySystem);
	}
	if (!TestEqual(TEXT("set-up: three hits taken are three stacks"),
				   UCataclysmStacks::Held(AbilitySystem, ECataclysmStackKind::Bloodlust), 3))
	{
		return false;
	}

	const float Stacked = UCataclysmBasicAttack::SecondsBetweenSwingsFor(
		AbilitySystem);

	// TWENTY-FOUR PERCENT INCREASED ATTACK SPEED IS A SHORTER GAP. The pipeline
	// sums increases, so the rate is multiplied by 1.24 and the gap is divided
	// by it.
	TestEqual(TEXT("eight points and three stacks make the character swing 24% faster"),
			  Stacked, Unhurt / 1.24f, Unhurt * 0.001f);
	TestTrue(TEXT("which is a strictly shorter gap between swings"),
			 Stacked < Unhurt);

	// AND IT GOES AWAY AGAIN WITH THE STACKS. Without this the test would pass
	// against a build that turned the bonus on permanently.
	AbilitySystem->ClearStacks(ECataclysmStackKind::Bloodlust);
	TestEqual(TEXT("and with the stacks gone the swing is back where it started"),
			  UCataclysmBasicAttack::SecondsBetweenSwingsFor(AbilitySystem),
			  Unhurt, Unhurt * 0.001f);

	// AND THE GAMEPLAY ATTRIBUTE NEVER MOVED, which is why the swing has to ask
	// rather than read. A scaled bonus is never folded into an attribute -- it
	// would be stale the moment a stack lapsed.
	TestEqual(TEXT("the attack speed attribute is untouched throughout"),
			  UCataclysmBasicAttack::SecondsBetweenSwings(
				  AbilitySystem->GetNumericAttribute(
					  UCataclysmCombatAttributeSet::GetAttackSpeedAttribute())),
			  Unhurt, Unhurt * 0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveFlagellantOnARealCharacterTest,
	"Cataclysm.Passives.FlagellantGrantsFervourForEachDebuffARealCharacterCarries",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Flagellant on a real character, under real debuffs. Issue #962.
 *
 * "Every debuff on you grants 5 Fervour per second for as long as it lasts."
 *
 * THE COUNTING HALF OF WHAT THE TEST ABOVE PROVES, and a separate test because
 * they are separate machinery: that one is a condition that switches a bonus on
 * and off, this is a scale that decides how large it is. A build could get
 * either right and the other wrong.
 *
 * FERVOUR PER SECOND RATHER THAN A DAMAGE STAT, chosen deliberately from the
 * four nodes that scale with the count. It is the only one of the four whose
 * effect a player can watch happen: the bar fills, at a rate that changes with
 * how many debuffs are on them.
 *
 * MEASURED THROUGH `GainPerSecondStep`, which is the function the game's own
 * clock calls. Reading the stat instead would prove the pipeline and skip the
 * part that turns it into Fervour actually arriving in the pool.
 */
bool FCataclysmPassiveFlagellantOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using Resource = UCataclysmClassResourceAttributeSet;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_keystone_fl_kC"));

	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	if (!TestEqual(TEXT("Flagellant grants one stat"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and it is Fervour a second"), Effects[0]->Stat,
			  FString(TEXT("fervour_per_second")));
	TestEqual(TEXT("counting the debuffs carried"), Effects[0]->Scale,
			  FString(TEXT("debuffs_carried")));
	TestEqual(TEXT("one debuff at a time"), Effects[0]->ScaleStep, 1.0f);
	TestEqual(TEXT("five a second each"), Effects[0]->ValuePerPoint, 5.0f);

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	// A BAR WITH ROOM IN IT, emptied before each measurement. A full bar gains
	// nothing however fast the rate is, which would read as a node doing
	// nothing.
	AbilitySystem->SetNumericAttributeBase(
		Resource::GetMaxClassResourceAttribute(), 100.0f);

	const auto GainedInOneSecond = [&]() -> float
	{
		AbilitySystem->SetNumericAttributeBase(
			Resource::GetClassResourceAttribute(), 0.0f);
		return UCataclysmFervour::GainPerSecondStep(AbilitySystem, 1.0f);
	};

	// CARRYING NOTHING GRANTS NOTHING, which is the half that catches a bonus
	// granted unconditionally. A Masochist standing untouched must not be
	// filling its bar off this node.
	TestEqual(TEXT("an untouched character carries no debuff"),
			  UCataclysmDebuffs::CountOn(AbilitySystem), 0);
	TestEqual(TEXT("and gains no Fervour from this node"), GainedInOneSecond(),
			  0.0f, 0.001f);

	const FGameplayTag Bleed = UCataclysmDebuffs::BleedTag();
	const FGameplayTag Stunned = UCataclysmSkillEffects::StunnedTag();
	const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
	if (!TestTrue(TEXT("the vocabulary has the three tags"),
				  Bleed.IsValid() && Stunned.IsValid() && Burn.IsValid()))
	{
		return false;
	}

	UCataclysmSkillEffects::ApplyTagForDuration(Character, Character, Bleed, 30.0f);
	TestEqual(TEXT("one debuff"),
			  UCataclysmDebuffs::CountOn(AbilitySystem), 1);
	TestEqual(TEXT("grants five Fervour a second"), GainedInOneSecond(), 5.0f,
			  0.001f);

	// A SECOND KIND, AND THE RATE GOES UP WITH IT. This is what says the bonus
	// really counts rather than switching on once.
	UCataclysmSkillEffects::ApplyTagForDuration(Character, Character, Stunned, 30.0f);
	TestEqual(TEXT("two debuffs"),
			  UCataclysmDebuffs::CountOn(AbilitySystem), 2);
	TestEqual(TEXT("grant ten a second"), GainedInOneSecond(), 10.0f, 0.001f);

	UCataclysmSkillEffects::ApplyTagForDuration(Character, Character, Burn, 30.0f);
	TestEqual(TEXT("three debuffs"),
			  UCataclysmDebuffs::CountOn(AbilitySystem), 3);
	TestEqual(TEXT("grant fifteen a second"), GainedInOneSecond(), 15.0f, 0.001f);

	// AND THE SAME KIND TWICE IS STILL ONE, WHICH IS WHAT "EVERY DEBUFF" MEANS
	// HERE. A second bleed refreshes the first rather than stacking, so the rate
	// must not move. Without this the node would pay a character for standing in
	// two burning patches as though it were under two separate ailments.
	UCataclysmSkillEffects::ApplyTagForDuration(Character, Character, Bleed, 30.0f);
	TestEqual(TEXT("a second bleed is still three debuffs"),
			  UCataclysmDebuffs::CountOn(AbilitySystem), 3);
	TestEqual(TEXT("and the rate has not moved"), GainedInOneSecond(), 15.0f,
			  0.001f);

	// AND IT FALLS AWAY AS THE DEBUFFS DO.
	UCataclysmSkillEffects::RemoveEffectsGranting(Character, Stunned);
	TestEqual(TEXT("two debuffs left"),
			  UCataclysmDebuffs::CountOn(AbilitySystem), 2);
	TestEqual(TEXT("granting ten a second again"), GainedInOneSecond(), 10.0f,
			  0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveSpendCommandTakesACountTest,
	"Cataclysm.Passives.TheSpendCommandPutsInAsManyPointsAsItIsAskedFor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Cataclysm.SpendPassivePoint <node> [count]`.
 *
 * WHY THE COUNT EXISTS. A node deep in a tree opens only once its whole chain is
 * filled, and the chains are long: Thirst for Pain sits behind ten nodes and
 * needs 31 points altogether. One point per command made checking that node by
 * hand 31 separate commands, which is enough friction that it went unchecked by
 * play. The project owner said so on 2026-08-26.
 *
 * THE FIRST TEST IN THIS PROJECT THAT DRIVES A CONSOLE COMMAND, and it is worth
 * saying why one is warranted here. The command's own loop is the new part: it
 * stops at the first refusal and keeps what it already spent. That logic exists
 * nowhere else, so nothing else can cover it, and the alternative was to ship a
 * change nothing checked.
 *
 * THE COMMAND IS FOUND BY NAME AND RUN, rather than the lambda being called. A
 * command registered under a name nobody types is a command that does nothing,
 * and the name is half of what this is for.
 */
bool FCataclysmPassiveSpendCommandTakesACountTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	IConsoleObject* Object = IConsoleManager::Get().FindConsoleObject(
		TEXT("Cataclysm.SpendPassivePoint"));
	IConsoleCommand* Command = Object ? Object->AsCommand() : nullptr;
	if (!TestNotNull(TEXT("the spend command is registered under its name"),
					 Command))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	if (!TestNotNull(TEXT("a player state"), State))
	{
		return false;
	}

	// ENOUGH POINTS THAT THE COUNT IS WHAT LIMITS THIS, not the purse. A test
	// that ran out would report the loop stopping for the wrong reason.
	State->SetLevelAndExperience(100, 0);
	const int32 Purse = State->PassivePointsUnspent();
	if (!TestTrue(*FString::Printf(TEXT("the character has points (%d)"), Purse),
				  Purse >= 20))
	{
		return false;
	}

	// THE ROOT OF THE MASOCHIST TREE, WHICH HOLDS EXACTLY ONE POINT. It is the
	// Fervour generator and the only way into the tree, so it has to be bought
	// before anything else can be. The node the count is measured on is the one
	// after it, which holds 12.
	//
	// FOUND BY THIS TEST FAILING. Written against the root as though it held 12,
	// the run said "Expected 12, but it was 1" and the command's own refusal
	// read "Fervour is full at 1 point". The command was right and the test was
	// wrong, which is worth recording: a node's maximum is authored data and not
	// something to assume.
	const FName Root(TEXT("Masochist_basic_spine_000"));
	const FName Deep(TEXT("Masochist_basic_spine_001"));

	const auto Run = [&](const TArray<FString>& Args) -> FString
	{
		FStringOutputDevice Output;
		Command->Execute(Args, World, Output);
		return FString(Output);
	};

	const auto PointsIn = [&](const FName Node) -> int32
	{
		return State->GetPassiveAllocation().PointsIn(Node);
	};

	// NO COUNT IS ONE POINT, which is every use of this command before today and
	// must keep working exactly as it did.
	Run({Root.ToString()});
	TestEqual(TEXT("no count puts in one point"), PointsIn(Root), 1);

	// AND A COUNT PUTS IN THAT MANY. The node after the root holds 12 and one
	// point spent in the tree is what opens it.
	Run({Deep.ToString(), TEXT("5")});
	TestEqual(TEXT("a count of five puts in five"), PointsIn(Deep), 5);

	// ASKING FOR MORE THAN THE NODE HOLDS FILLS IT AND SAYS SO. Seven are left,
	// so asking for fifty must put in seven rather than refusing outright, and
	// must say how many really went in rather than letting the number be
	// inferred.
	const FString TooMany = Run({Deep.ToString(), TEXT("50")});
	TestEqual(TEXT("asking for fifty fills the node to its maximum"),
			  PointsIn(Deep), 12);
	TestTrue(*FString::Printf(TEXT("and says how many went in: %s"), *TooMany),
			 TooMany.Contains(TEXT("Put in 7 of the 50")));

	// A FULL NODE REFUSES, and a count does not change that.
	const FString Full = Run({Deep.ToString(), TEXT("3")});
	TestEqual(TEXT("a full node takes no more"), PointsIn(Deep), 12);
	TestTrue(*FString::Printf(TEXT("and is refused: %s"), *Full),
			 Full.Contains(TEXT("Refused")));

	// A COUNT THAT IS NOT A NUMBER IS REFUSED RATHER THAN READ AS ZERO OR ONE.
	// `FCString::Atoi` answers zero for a word, and zero points is not what
	// anybody typing a word meant. Spending one instead would be worse: it would
	// look as though the command had understood.
	const FName Third(TEXT("Masochist_basic_spine_002"));
	const int32 BeforeWord = PointsIn(Third);
	const FString Word = Run({Third.ToString(), TEXT("banana")});
	TestEqual(TEXT("a word for a count spends nothing"), PointsIn(Third),
			  BeforeWord);
	TestTrue(*FString::Printf(TEXT("and is refused: %s"), *Word),
			 Word.Contains(TEXT("Refused")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveBreakingPointOnARealCharacterTest,
	"Cataclysm.Passives.TheBreakingPointConvertsForARealCharactersFullWindow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Breaking Point on a real character, hurt for real. Issue #1025.
 *
 * "Dropping below 50% health converts all damage you take into Bleeding over 5
 * seconds. The conversion lasts 3 seconds, and 0.5 seconds longer per point,
 * and cannot happen more than once every 10 seconds."
 *
 * THE SECOND SENTENCE READ "increased by 5% per point" UNTIL THE TREE REWORK THE
 * PROJECT OWNER APPROVED ON 2026-11-24, which made it 4.2 seconds at full points,
 * a decimal a player sees. It was then four flat rows of 1 second, from 2, 4, 6
 * and 8 points, and since the "every point pays" batch (2026-12-20) it is one
 * flat row of half a second a point, on the same 3 second base: 7 seconds at full
 * points either way, and the first point now lengthens it.
 *
 * WHAT IT CAUGHT, WHICH IS WHY IT IS WORTH THE SPAWN. The window resolved to
 * ZERO on every real character, so the node converted nothing at all, and
 * `NoteDamageConversionStarted` refuses a window of zero, so not one turn of the
 * conversion ever began. The base of 3 seconds was named by
 * `ENGINE_SUPPLIED_BASES` in `tools/generate_datatables.py`, which exempted the
 * stat from the check refusing an increase with no base under it, and nothing
 * anywhere put that base on a character.
 *
 * WHY NOTHING ELSE NOTICED. `CataclysmDamageConversionTests.cpp` writes the
 * window onto the attribute by hand in its `TakeTheNode` helper, so every test
 * there proves the conversion works GIVEN a window and none of them asks where a
 * window comes from. The same shape of gap #1024 was written for: every part
 * works and they are not joined up.
 *
 * THE BASE IS CHECKED BEFORE ANY POINT IS SPENT, and that half is the one that
 * fails against the old build. `ApplyTo` writes the attribute for every mapped
 * stat whether or not a modifier touches it, so an unspent character reading 3
 * seconds is what says the base reached a character at all.
 *
 * AND THE WHOLE CHAIN AFTER IT: eight points make it 7 seconds, dropping below
 * half health opens a window of exactly that length, and the character really is
 * converting. Reading the stat alone would prove the arithmetic and skip the part
 * that turns it into a window a player experiences.
 */
bool FCataclysmPassiveBreakingPointOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using Resource = UCataclysmClassResourceAttributeSet;
	using Vital = UCataclysmVitalAttributeSet;
	using Conversion = UCataclysmDamageConversion;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_basic_ll_b1"));

	// WHAT THE ROWS ARE AUTHORED AS, checked before anything is spent. The node
	// grants two stats and they answer different questions: a flag saying the
	// rule applies at all, and a duration saying how long one turn of it lasts.
	// A build that lost the duration rows would still switch the rule on, and the
	// window assertions below would then be measuring a base nobody lengthened.
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	// ONE WINDOW ROW OF HALF A SECOND A POINT since the "every point pays" batch
	// (2026-12-20), where there were four of a second each from 2, 4, 6 and 8.
	if (!TestEqual(TEXT("The Breaking Point grants its flag and one window row"),
				   Effects.Num(), 2))
	{
		return false;
	}

	int32 WindowRows = 0;
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		if (Row->Stat == FString(Conversion::WindowStat))
		{
			++WindowRows;
			TestEqual(TEXT("the window row is flat"), Row->ValueKind, FString(TEXT("flat")));
			TestEqual(TEXT("of half a second"), Row->ValuePerPoint, 0.5f);
			TestEqual(TEXT("paid from the first point"), Row->MinPoints, 0);
		}
	}
	TestEqual(TEXT("one of the two rows is the window's"), WindowRows, 1);

	const FGameplayAttribute WindowAttribute =
		Resource::GetDamageToBleedingWindowAttribute();

	// THE BASE, ON A CHARACTER THAT HAS SPENT NOTHING. This is the assertion the
	// old build failed: the stat had no base anywhere, so it resolved to zero and
	// the increase below multiplied nothing.
	Equipment->RefreshAttributes(AbilitySystem);
	TestEqual(TEXT("an unspent Masochist already has a three second window"),
			  AbilitySystem->GetNumericAttribute(WindowAttribute), 3.0f, 0.001f);

	// AND THE RULE IS STILL OFF, which is what makes that base harmless. The
	// window says how long a turn lasts; the flag beside it says whether a turn
	// may begin at all.
	TestEqual(TEXT("and the rule itself is off until a point is spent"),
			  AbilitySystem->GetNumericAttribute(
				  Resource::GetDamageToBleedingOnLowHealthAttribute()),
			  0.0f, 0.001f);

	// THREE POINTS FIRST: half a second for each.
	FCataclysmPassiveAllocation Partway;
	Partway.Add(Node, 3);
	State->SetPassiveAllocation(Partway, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);
	TestEqual(TEXT("three points make the window 4.5 seconds"),
			  AbilitySystem->GetNumericAttribute(WindowAttribute), 4.5f, 0.001f);

	// EIGHT POINTS, WHICH IS THE NODE'S OWN MAXIMUM, so the figure below is what
	// a player who committed to it actually gets: 3 seconds and half a second a
	// point, 7.
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 8);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	TestEqual(TEXT("eight points make the window 7 seconds"),
			  AbilitySystem->GetNumericAttribute(WindowAttribute), 7.0f, 0.001f);
	TestTrue(TEXT("and the rule is now on"),
			 AbilitySystem->GetNumericAttribute(
				 Resource::GetDamageToBleedingOnLowHealthAttribute()) > 0.0f);

	// NOW HURT IT, THROUGH THE FUNCTION THE GAME'S OWN HEALTH CHANGE CALLS.
	// Nothing is converting yet, because the character is at full health and has
	// not dropped anywhere.
	TestFalse(TEXT("a character at full health is not converting"),
			  AbilitySystem->IsConvertingDamageToBleeding());

	const float Maximum = AbilitySystem->GetNumericAttribute(
		Vital::GetMaxHealthAttribute());
	if (!TestTrue(TEXT("the character has some maximum health"), Maximum > 0.0f))
	{
		return false;
	}

	AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
										   Maximum * 0.4f);
	Conversion::NoteHealthChanged(Character);

	TestTrue(TEXT("dropping below half health starts the conversion"),
			 AbilitySystem->IsConvertingDamageToBleeding());

	// AND FOR THE LENGTH THE NODE PAID FOR, not for the base and not for nothing.
	// Without this the test would pass against a build that opened a window of
	// any length at all, including the three seconds an unspent character has.
	//
	// NARROWED TO A FLOAT ON PURPOSE. `GetTimeSeconds` answers a double and the
	// window is a float, so the subtraction is a double and `TestEqual` cannot
	// choose between its float and double overloads.
	const float Remaining = static_cast<float>(
		AbilitySystem->DamageConversionEndsAt() - World->GetTimeSeconds());
	TestEqual(TEXT("and it runs for the full 7 seconds"),
			  Remaining, 7.0f, 0.01f);

	return true;
}

// ---------------------------------------------------------------------------
// The three nodes that change how much damage the character takes. Issue #1026.
//
// ONE TEST EACH, AND EACH MEASURES A HIT RATHER THAN A STAT. The stat is what
// the pipeline produces; the damage a real hit deals is what a player feels, and
// only the second says the two are joined up. `UCataclysmDamageCalculation::Resolve`
// is the function the game itself calls when a blow lands.
//
// EACH SPENDS REAL POINTS THROUGH THE REAL ALLOCATION. Writing the attribute by
// hand would prove the arithmetic and skip everything between the workbook row
// and the character, which is the gap issues #1024 and #1025 were both about.
// ---------------------------------------------------------------------------

namespace CataclysmPassiveTest
{
	/** What a hit of this size actually takes off a real character's health. */
	static float DamageAHitDeals(
		const UCataclysmAbilitySystemComponent* AbilitySystem,
		float Raw, bool bIsDamageOverTime)
	{
		FCataclysmIncomingHit Hit;
		Hit.Damage = Raw;
		Hit.bIsDamageOverTime = bIsDamageOverTime;

		// BOTH ROLLS PINNED TO "DID NOT HAPPEN", so evasion and block cannot make
		// one call differ from the next. A player carries neither by default, but
		// pinning them says so rather than relying on it.
		return UCataclysmDamageCalculation::Resolve(
				   Hit, AbilitySystem, /*Tier=*/1,
				   /*EvasionRoll=*/100.0f, /*BlockRoll=*/100.0f).DealtToHealth;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveEchoesOfAgonyOnARealCharacterTest,
	"Cataclysm.Passives.EchoesOfAgonySoftensADamageOverTimeTickForARealCharacter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Echoes of Agony on a real character, bleeding for real. Issue #1026.
 *
 * "Damage taken from damage over time effects is reduced by 2% per point."
 * One per cent a point until the tree rework the project owner approved on
 * 2026-11-24.
 *
 * THE SECOND HALF IS THE ONE THAT CAN FAIL QUIETLY. A build reading the stat for
 * every hit rather than only for a damage over time one would soften the
 * character's whole life and nothing would report it -- the node would simply be
 * worth several times what a player reads. So a direct hit is measured as well,
 * and it has to be untouched.
 */
bool FCataclysmPassiveEchoesOfAgonyOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_basic_spine_005"));

	// WHAT THE ROW IS AUTHORED AS, checked before anything is spent. A value that
	// lost its minus sign would make the node worth the opposite of what a player
	// reads, and the assertion below would find a difference either way.
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	if (!TestEqual(TEXT("Echoes of Agony grants one stat"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and it is the damage over time one"), Effects[0]->Stat,
			  FString(UCataclysmDamageCalculation::DamageOverTimeTakenStat));
	TestEqual(TEXT("as an increase"), Effects[0]->ValueKind,
			  FString(TEXT("increased")));
	TestEqual(TEXT("of minus two a point"), Effects[0]->ValuePerPoint, -2.0f);

	// WHAT A HIT COSTS BEFORE ANY POINT IS SPENT. Measured rather than assumed,
	// because a Masochist carries class armour and the figure below is what is
	// left after every other layer.
	Equipment->RefreshAttributes(AbilitySystem);
	const float TickBefore = DamageAHitDeals(AbilitySystem, 400.0f, true);
	const float HitBefore = DamageAHitDeals(AbilitySystem, 400.0f, false);
	if (!TestTrue(TEXT("an unspent character takes damage at all"),
				  TickBefore > 0.0f && HitBefore > 0.0f))
	{
		return false;
	}

	// AND THE BLOW IS SMALLER THAN THE HEALTH IT LANDS ON, so what is measured is
	// the damage rather than the health left. `Resolve` finishes with
	// `DealtToHealth = Min(Damage, Health)`, and a blow larger than the character
	// reports the character. Asserted rather than assumed: the class line's
	// health is data and could move.
	const float Health = AbilitySystem->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetHealthAttribute());
	if (!TestTrue(*FString::Printf(
			TEXT("the hit (%.1f) is smaller than the health it lands on (%.1f)"),
			HitBefore, Health),
			HitBefore < Health))
	{
		return false;
	}

	// TEN POINTS, WHICH IS THE NODE'S OWN MAXIMUM, so the figure is what a player
	// who committed to it gets: a fifth less from anything spread over time.
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 10);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	TestEqual(TEXT("ten points take a fifth off a damage over time tick"),
			  DamageAHitDeals(AbilitySystem, 400.0f, true),
			  TickBefore * 0.80f, TickBefore * 0.001f);

	// AND A DIRECT HIT IS UNTOUCHED. Without this the test would pass against a
	// build that softened every blow the character ever took.
	TestEqual(TEXT("and a direct hit is exactly what it was"),
			  DamageAHitDeals(AbilitySystem, 400.0f, false),
			  HitBefore, HitBefore * 0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveCommunionOfPainOnARealCharacterTest,
	"Cataclysm.Passives.CommunionOfPainRaisesARealCharactersDamageFromAHundredFervour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Communion of Pain on a real character, at a real hundred Fervour. Issue #1026.
 *
 * "While you have 100 or more Fervour, you deal 20% more damage."
 *
 * IT WAS A TRADE UNTIL THE TREE REWORK THE PROJECT OWNER APPROVED ON 2026-11-24,
 * and this test was `CommunionOfPainCutsBothWaysForARealCharacterAtFullFervour`:
 * "While your Fervour is at maximum you deal 20% more damage and take 20% more
 * damage". The damage taken row is gone, and the condition moved from "at
 * maximum" to "100 or more", so the maximum-Fervour nodes no longer push the
 * bonus out of reach.
 *
 * SO THREE THINGS ARE MEASURED. The damage at 100 against 0; the damage taken,
 * which no longer moves; and the bonus holding at 100 on a bar whose maximum is
 * larger, which "at maximum" would have refused. And 99 holds nothing, the half
 * that catches a condition dropped on the way.
 */
bool FCataclysmPassiveCommunionOfPainOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using Resource = UCataclysmClassResourceAttributeSet;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_keystone_spine_001"));

	// TWO ROWS, AND BOTH CARRY THE CONDITION. "Damage" is two stats in this
	// project because a character deals attack damage and spell damage.
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	if (!TestEqual(TEXT("Communion of Pain grants two stats"),
				   Effects.Num(), 2))
	{
		return false;
	}
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		TestTrue(*FString::Printf(TEXT("%s is a damage stat"), *Row->Stat),
				 Row->Stat == TEXT("attack_damage") || Row->Stat == TEXT("spell_damage"));
		TestEqual(*FString::Printf(TEXT("%s multiplies"), *Row->Stat),
				  Row->ValueKind, FString(TEXT("more")));
		TestEqual(*FString::Printf(TEXT("%s is worth twenty"), *Row->Stat),
				  Row->ValuePerPoint, 20.0f);
		TestEqual(*FString::Printf(TEXT("%s applies from 100 Fervour"), *Row->Stat),
				  Row->Condition, FString(TEXT("class_resource_points_at_least")));
		TestEqual(*FString::Printf(TEXT("%s compares against 100"), *Row->Stat),
				  Row->ConditionValue, 100.0f);
	}

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	const FGameplayTagContainer NoSkill;
	const auto AttackDamage = [&]
	{
		return AbilitySystem->StatForSkill(
			FName(TEXT("attack_damage")),
			NoSkill,
			AbilitySystem->GetNumericAttribute(
				UCataclysmCombatAttributeSet::GetAttackDamageAttribute()));
	};

	// THE BAR IS EMPTY TO BEGIN WITH.
	AbilitySystem->SetNumericAttributeBase(Resource::GetClassResourceAttribute(),
										   0.0f);
	const float DamageEmpty = AttackDamage();
	const float TakenEmpty = DamageAHitDeals(AbilitySystem, 400.0f, false);
	if (!TestTrue(TEXT("the character swings for something and takes something"),
				  DamageEmpty > 0.0f && TakenEmpty > 0.0f))
	{
		return false;
	}

	// A HUNDRED FERVOUR, ON A BAR WHOSE MAXIMUM IS RAISED ABOVE IT, as Scar Tissue
	// raises it. "At maximum" would refuse this; "100 or more" does not.
	AbilitySystem->SetNumericAttributeBase(Resource::GetMaxClassResourceAttribute(),
										   140.0f);
	AbilitySystem->SetNumericAttributeBase(Resource::GetClassResourceAttribute(),
										   100.0f);

	TestEqual(TEXT("at 100 Fervour, on a bar that is not full, the character deals a fifth more"),
			  AttackDamage(), DamageEmpty * 1.20f, DamageEmpty * 0.001f);
	TestEqual(TEXT("and takes exactly what it took, since the keystone has no drawback now"),
			  DamageAHitDeals(AbilitySystem, 400.0f, false),
			  TakenEmpty, TakenEmpty * 0.001f);

	// AND ONE POINT SHORT OF A HUNDRED IS NOTHING AT ALL.
	AbilitySystem->SetNumericAttributeBase(Resource::GetClassResourceAttribute(),
										   99.0f);
	TestEqual(TEXT("at 99 Fervour the damage is back where it was"),
			  AttackDamage(), DamageEmpty, DamageEmpty * 0.001f);

	return true;
}

namespace CataclysmPassiveTest
{
	/**
	 * An enemy to land a real character's attack on, with nothing that mitigates.
	 *
	 * ITS DEFENCES ARE REMOVED AFTER IT HAS BEGUN PLAY, because an enemy applies
	 * its archetype's armour, resistance and energy shield then, and the test
	 * using it measures what the character sent rather than what the enemy
	 * stopped. `CataclysmConditionalDamageTests.cpp` strips the same things.
	 */
	ACataclysmEnemyCharacter* SpawnUndefendedEnemy(UWorld* World)
	{
		ACataclysmEnemyCharacter* Enemy =
			World->SpawnActor<ACataclysmEnemyCharacter>(
				FVector(500.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
		UAbilitySystemComponent* AbilitySystem =
			Enemy ? Enemy->GetAbilitySystemComponent() : nullptr;
		if (!AbilitySystem)
		{
			return nullptr;
		}

		using Combat = UCataclysmCombatAttributeSet;
		using Vital = UCataclysmVitalAttributeSet;
		AbilitySystem->SetNumericAttributeBase(Combat::GetArmorAttribute(), 0.0f);
		AbilitySystem->SetNumericAttributeBase(
			Combat::GetDamageReductionAttribute(), 0.0f);
		AbilitySystem->SetNumericAttributeBase(Combat::GetEvasionAttribute(), 0.0f);
		AbilitySystem->SetNumericAttributeBase(
			Combat::GetBlockChanceAttribute(), 0.0f);
		AbilitySystem->SetNumericAttributeBase(
			UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		AbilitySystem->SetNumericAttributeBase(
			Vital::GetMaxEnergyShieldAttribute(), 0.0f);
		AbilitySystem->SetNumericAttributeBase(
			Vital::GetEnergyShieldAttribute(), 0.0f);

		// DEEP ENOUGH THAT NO HIT HERE KILLS IT, so every hit is measured in full
		// rather than cut short at the health it has left.
		//
		// A FLOAT NEAR 1,000,000 STEPS IN UNITS OF 0.0625, so a blow measured as the
		// difference of two readings of this pool is quantised to that: an expected
		// figure that is not a multiple of 0.0625 (a -40% blow of 220.5 is 132.3, read
		// as 132.3125) misses a 0.01 tolerance however correct the engine is. Pick
		// figures that land on the grid, or use a smaller pool the way
		// CataclysmMinionGearTests.cpp does. Issue #1728.
		AbilitySystem->SetNumericAttributeBase(
			Vital::GetMaxHealthAttribute(), 1'000'000.0f);
		AbilitySystem->SetNumericAttributeBase(
			Vital::GetHealthAttribute(), 1'000'000.0f);
		return Enemy;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveCommunionOfPainAttackOnARealCharacterTest,
	"Cataclysm.Passives.CommunionOfPainsMoreDamageReachesARealCharactersAttack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Communion of Pain's "you deal 20% more damage", delivered by a real attack.
 *
 * `CommunionOfPainRaisesARealCharactersDamageFromAHundredFervour` above reads the
 * damage through `StatForSkill`, which runs the stat pipeline over every
 * modifier and so reports the fifth whether or not a hit ever carries it. A hit
 * worked out only the increases again, not the "more" multipliers, so that test
 * passed while an attack at full Fervour dealt exactly what one a point short of
 * full did. This one lands the attack.
 *
 * 99 FERVOUR IS THE COMPARISON, as in the test above, because it is the closest
 * state in which the condition does not hold. "While you have 100 or more
 * Fervour" since the tree rework the project owner approved on 2026-11-24; it
 * was "at maximum", and a Masochist's maximum with no node raising it is 100,
 * so the two readings this test takes did not move.
 */
bool FCataclysmPassiveCommunionOfPainAttackOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using Resource = UCataclysmClassResourceAttributeSet;

	// A CRITICAL STRIKE ON ONE OF THE TWO ATTACKS AND NOT THE OTHER would read as
	// the node being worth half again what it says.
	CataclysmTestWorld::SilenceCriticalStrikes();

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	// COMMUNION OF PAIN'S ONE POINT, through the real allocation and the real
	// effect table, so the rows the workbook authored are what is measured.
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(FName(TEXT("Masochist_keystone_spine_001")), 1);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	ACataclysmEnemyCharacter* Enemy = SpawnUndefendedEnemy(World);
	if (!TestNotNull(TEXT("an enemy to attack"), Enemy))
	{
		return false;
	}
	UAbilitySystemComponent* EnemySystem = Enemy->GetAbilitySystemComponent();
	const FGameplayAttribute Health =
		UCataclysmVitalAttributeSet::GetHealthAttribute();

	// ONE ATTACK AT THE CHARACTER'S FULL WEAPON DAMAGE, and what it took off.
	const auto AttackLands = [&]
	{
		const float Before = EnemySystem->GetNumericAttribute(Health);
		UCataclysmSkillEffects::ApplyHit(Character, Enemy,
										 /*DamagePercent=*/100.0f,
										 FGameplayTagContainer());
		return Before - EnemySystem->GetNumericAttribute(Health);
	};

	const float Maximum =
		AbilitySystem->GetNumericAttribute(Resource::GetMaxClassResourceAttribute());
	if (!TestTrue(TEXT("the class resource can hold a hundred"),
				  Maximum >= 100.0f))
	{
		return false;
	}

	AbilitySystem->SetNumericAttributeBase(Resource::GetClassResourceAttribute(),
										   99.0f);
	const float ShortOfFull = AttackLands();

	AbilitySystem->SetNumericAttributeBase(Resource::GetClassResourceAttribute(),
										   100.0f);
	const float AtFull = AttackLands();

	if (!TestTrue(FString::Printf(TEXT("both attacks landed (%.1f, %.1f)"),
								  ShortOfFull, AtFull),
				  ShortOfFull > 0.0f && AtFull > 0.0f))
	{
		return false;
	}

	TestEqual(FString::Printf(
		TEXT("at 100 Fervour the attack deals a fifth more, and dealt %.3f times"),
		AtFull / ShortOfFull),
		AtFull / ShortOfFull, 1.20f, 0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveTheEdgeOnARealCharacterTest,
	"Cataclysm.Passives.TheEdgeSoftensHitsAndHoldsFervourForARealCharacter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Edge on a real character, at real low health. Issue #1026.
 *
 * "While at or below 20% health you take 25% less damage and your Fervour does
 * not decrease."
 *
 * TWO CLAUSES AND TWO ROWS, and they are separate machinery: one is a multiplier
 * in the damage calculation, the other a flag `UCataclysmFervour::LossIsSuppressed`
 * reads. A build could get either right and the other wrong.
 *
 * THE FERVOUR CLAUSE IS ASKED WITH NO TAGS, and that is what makes it different
 * from the two keystones already using that flag. Sanguine Ledger requires
 * `Keyword.Regeneration` and Wounds That Feed requires `Keyword.Leech`, so each
 * covers one kind of healing; this row requires none, so it covers every kind.
 * The design says "does not decrease" without qualification, and out-of-combat
 * decay -- the other way Fervour could fall -- does not exist in this game yet.
 */
bool FCataclysmPassiveTheEdgeOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using Vital = UCataclysmVitalAttributeSet;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_keystone_ll_kA"));

	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	if (!TestEqual(TEXT("The Edge grants two stats"), Effects.Num(), 2))
	{
		return false;
	}
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		TestEqual(*FString::Printf(TEXT("%s applies below a fifth of health"),
								   *Row->Stat),
				  Row->Condition, FString(TEXT("health_at_or_below")));
		TestEqual(*FString::Printf(TEXT("%s at twenty percent"), *Row->Stat),
				  Row->ConditionValue, 20.0f);
	}

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	const float Maximum =
		AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute());
	if (!TestTrue(TEXT("the character has some maximum health"), Maximum > 0.0f))
	{
		return false;
	}

	// A SMALL HIT, AND THE SIZE IS THE WHOLE POINT. `Resolve` finishes with
	// `DealtToHealth = Min(Damage, Health)`, so a blow larger than what the
	// character has left reports the health rather than the damage. This test
	// measures a character at a tenth of its health, where a Masochist has about
	// 61 points, and a 400 hit resolved to 303 -- so the first version of it
	// compared 60.6 against 227 and failed for a reason that had nothing to do
	// with the node. The guards below are what stop that returning silently.
	constexpr float RawHit = 40.0f;

	// HEALTHY FIRST, so the figure below is compared against this same character
	// rather than against a number written here. Half health is well clear of
	// the threshold.
	AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
										   Maximum * 0.5f);
	const float Healthy = DamageAHitDeals(AbilitySystem, RawHit, false);
	if (!TestTrue(TEXT("a healthy character takes damage"), Healthy > 0.0f))
	{
		return false;
	}

	// AND THE HIT IS SMALL ENOUGH THAT THE CAP CANNOT BITE AT A TENTH OF HEALTH,
	// which is the lowest this test goes. Asserted rather than assumed, because
	// the class line's health is data and could move.
	if (!TestTrue(*FString::Printf(
			TEXT("the hit (%.1f) stays under a tenth of maximum health (%.1f), "
				 "so DealtToHealth is the damage and not the health left"),
			Healthy, Maximum * 0.1f),
			Healthy < Maximum * 0.1f))
	{
		return false;
	}

	// AND ITS FERVOUR STILL FALLS TO HEALING. Without this the test would pass
	// against a build that suppressed the loss for ever from the moment the node
	// was taken.
	const FGameplayTagContainer AnyHealing;
	TestFalse(TEXT("a healthy character's Fervour still falls to healing"),
			  UCataclysmFervour::LossIsSuppressed(AbilitySystem, AnyHealing));

	// NOW DOWN TO A TENTH, WHICH IS BELOW THE THRESHOLD.
	AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
										   Maximum * 0.1f);

	TestEqual(TEXT("below a fifth of health the hit is a quarter smaller"),
			  DamageAHitDeals(AbilitySystem, RawHit, false),
			  Healthy * 0.75f, Healthy * 0.001f);

	TestTrue(TEXT("and Fervour no longer falls to healing"),
			 UCataclysmFervour::LossIsSuppressed(AbilitySystem, AnyHealing));

	// EXACTLY ON THE THRESHOLD IS INSIDE IT. Every node in this tree is written
	// "at or below", and a character sitting precisely on a fifth gets the bonus.
	AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
										   Maximum * 0.2f);
	TestEqual(TEXT("and exactly a fifth is inside the threshold"),
			  DamageAHitDeals(AbilitySystem, RawHit, false),
			  Healthy * 0.75f, Healthy * 0.001f);

	// AND ONE POINT ABOVE THE THRESHOLD IS OUTSIDE IT. The pair says the
	// comparison is at-or-below rather than strictly-below, which is the
	// distinction every health threshold in this tree turns on.
	AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
										   Maximum * 0.2f + 1.0f);
	TestEqual(TEXT("and a point above it the hit is back to full size"),
			  DamageAHitDeals(AbilitySystem, RawHit, false),
			  Healthy, Healthy * 0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveMutilationMasteryOnARealCharacterTest,
	"Cataclysm.Passives.RavenousGrowsARealMasochistsMeleeDamageWithItsLifeLeech",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Ravenous on a real character. `Masochist_basic_fc_b2`, which was Mutilation
 * Mastery -- "Your melee critical strikes have a 5% chance per point to apply
 * Bleeding" -- until the tree rework the project owner approved on 2026-11-24,
 * and this test was `MutilationMasteryGivesARealMasochistFortyPercent`. The audit
 * measured that node at about 2% of hits bleeding, on a bleed that ticks only on
 * a moving target.
 *
 * "+1% increased melee damage per point for every 2% of Life Leech you have."
 * Eight points, scaled by `life_leech` in steps of 2, scoped to `Type.Melee`.
 *
 * THE LEECH IS REAL TOO: Brutal Determination at ten points, "+0.5% Life Leech
 * per point" since the "every point pays" batch (2026-12-20), gives this Masochist 5%, which is two whole steps of 2. So
 * eight points of Ravenous add 16 to the melee increases, and nothing to a hit
 * that is not melee.
 *
 * `bleed_on_crit_chance` STILL READS, for anything else that grants it, in
 * `CataclysmMeleeBleedTests.cpp`; no row of this tree grants it now.
 */
bool FCataclysmPassiveMutilationMasteryOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_basic_fc_b2"));
	const FName BrutalDetermination(TEXT("Masochist_basic_spine_004"));

	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	if (!TestEqual(TEXT("Ravenous grants one stat"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and it is attack damage"), Effects[0]->Stat, FString(TEXT("attack_damage")));
	TestEqual(TEXT("as an increase"), Effects[0]->ValueKind, FString(TEXT("increased")));
	TestEqual(TEXT("of one a point"), Effects[0]->ValuePerPoint, 1.0f);
	TestEqual(TEXT("for every"), Effects[0]->Scale, FString(TEXT("life_leech")));
	TestEqual(TEXT("2% of life leech"), Effects[0]->ScaleStep, 2.0f);
	TestEqual(TEXT("on melee alone"), Effects[0]->RequiredTags, FString(TEXT("Type.Melee")));

	const FGameplayTag Melee = FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Melee")),
																/*ErrorIfNotFound=*/false);
	if (!TestTrue(TEXT("the vocabulary has Type.Melee"), Melee.IsValid()))
	{
		return false;
	}
	FGameplayTagContainer MeleeHit;
	MeleeHit.AddTag(Melee);

	const auto IncreasesFor = [&](const FGameplayTagContainer& Tags)
	{
		FCataclysmStatBreakdown Breakdown;
		return AbilitySystem->StatBreakdownForSkill(FName(TEXT("attack_damage")), Tags, Breakdown)
			? Breakdown.SumOfIncreases : 0.0f;
	};

	// THE LEECH ALONE FIRST, which is what Ravenous is measured against.
	FCataclysmPassiveAllocation LeechOnly;
	LeechOnly.Add(BrutalDetermination, 10);
	State->SetPassiveAllocation(LeechOnly, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);
	if (!TestEqual(TEXT("set-up: ten points of Brutal Determination are 5% life leech"),
				   AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetLifeLeechAttribute()),
				   5.0f, 0.001f))
	{
		return false;
	}
	const float MeleeBefore = IncreasesFor(MeleeHit);
	const float OtherBefore = IncreasesFor(FGameplayTagContainer());

	FCataclysmPassiveAllocation Both;
	Both.Add(BrutalDetermination, 10);
	Both.Add(Node, 8);
	State->SetPassiveAllocation(Both, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	TestEqual(TEXT("eight points and two whole steps of 2% leech add 16 to the melee increases"),
			  IncreasesFor(MeleeHit) - MeleeBefore, 16.0f, 0.001f);
	TestEqual(TEXT("and nothing to a hit that is not melee"),
			  IncreasesFor(FGameplayTagContainer()) - OtherBefore, 0.0f, 0.001f);

	// AND WITH NO LEECH, NOTHING: the node is worth what the leech makes it.
	FCataclysmPassiveAllocation NoLeech;
	NoLeech.Add(Node, 8);
	State->SetPassiveAllocation(NoLeech, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);
	TestEqual(TEXT("with no life leech Ravenous adds nothing"),
			  IncreasesFor(MeleeHit), MeleeBefore, 0.001f);

	return true;
}

// ---------------------------------------------------------------------------
// The Third Vow's two authored options. Issue #1040.
//
// TWO OPTIONS OF ONE CAPSTONE, so each test also has to say the OTHER one
// granted nothing. That is what the `Option` column exists for, and a build
// ignoring it would apply all seven rows to whoever reached 100 points.
// ---------------------------------------------------------------------------

namespace CataclysmPassiveTest
{
	/**
	 * Spend enough points elsewhere in the Masochist tree to open a capstone.
	 *
	 * READ OFF THE NODE TABLE RATHER THAN A LIST WRITTEN HERE, so this keeps
	 * working when the tree is re-authored, and every node is filled to its own
	 * maximum because a node's maximum is authored data.
	 *
	 * @param Capstone   the node being opened, which is skipped while filling
	 * @param OutFilled  how many points were actually placed
	 * @return the capstone's own threshold, or 0 if it could not be read
	 */
	static int32 FillTreeToOpen(const UDataTable* NodeTable, const FName& Capstone,
								FCataclysmPassiveAllocation& Allocation,
								int32& OutFilled)
	{
		OutFilled = 0;
		if (!NodeTable)
		{
			return 0;
		}

		int32 Threshold = 0;
		for (const TPair<FName, uint8*>& Pair : NodeTable->GetRowMap())
		{
			if (Pair.Key == Capstone)
			{
				Threshold = reinterpret_cast<const FCataclysmPassiveNodeRow*>(
					Pair.Value)->Threshold;
			}
		}
		if (Threshold <= 0)
		{
			return 0;
		}

		for (const TPair<FName, uint8*>& Pair : NodeTable->GetRowMap())
		{
			if (OutFilled >= Threshold)
			{
				break;
			}
			const auto* Row =
				reinterpret_cast<const FCataclysmPassiveNodeRow*>(Pair.Value);
			if (Row->Tree != TEXT("Masochist") || Pair.Key == Capstone
				|| Row->MaxPoints <= 0)
			{
				continue;
			}
			const int32 Take = FMath::Min(Row->MaxPoints, Threshold - OutFilled);
			Allocation.Add(Pair.Key, Take);
			OutFilled += Take;
		}
		return Threshold;
	}

	/**
	 * The additive sum on one stat, in percentage points, right now.
	 *
	 * WHY EVERY CAPSTONE TEST BELOW NEEDS THIS. The increases bucket is a SUM:
	 * a row worth 4 does not multiply the result by 1.04, it adds 4 to whatever
	 * sum is already there, so the result is multiplied by
	 * (100 + S + 4) / (100 + S). Filling a tree to a capstone's threshold spends
	 * points in other nodes, several of which touch the same stats, so S is
	 * rarely zero and an assertion written as "times 1.04" is wrong by however
	 * much the rest of the tree contributed. That mistake was made three times
	 * while these tests were being written.
	 *
	 * ASKED WITH THE CHARACTER'S CURRENT STATE, so a scaled or conditional row
	 * counts exactly as it would when the game itself asks.
	 */
	static float IncreasesOn(const UCataclysmAbilitySystemComponent* AbilitySystem,
							 const TCHAR* Stat)
	{
		if (!AbilitySystem)
		{
			return 0.0f;
		}
		const FCataclysmStatInputs* Inputs =
			AbilitySystem->GetStatInputs(FName(Stat));
		if (!Inputs)
		{
			return 0.0f;
		}
		return UCataclysmStatPipeline::Evaluate(
			Inputs->Base, Inputs->Modifiers, FGameplayTagContainer(),
			AbilitySystem->CurrentConditions()).SumOfIncreases;
	}

	/**
	 * Every More multiplier on one stat, multiplied together, right now.
	 *
	 * A RATIO WHERE `IncreasesOn` ABOVE GIVES A SUM, and the difference decides
	 * how an assertion is written. More multipliers multiply, so a row worth 5
	 * per debuff carried by two debuffs contributes ONE factor of 1.10 -- not
	 * two of 1.05, because `StackedValue` multiplies the row's value by the
	 * count and hands over a single modifier. Whatever the rest of the tree
	 * contributes is a separate constant factor, so the ratio between a reading
	 * before a choice and after it isolates the option cleanly.
	 */
	static float MoreMultiplierOn(
		const UCataclysmAbilitySystemComponent* AbilitySystem, const TCHAR* Stat)
	{
		if (!AbilitySystem)
		{
			return 1.0f;
		}
		const FCataclysmStatInputs* Inputs =
			AbilitySystem->GetStatInputs(FName(Stat));
		if (!Inputs)
		{
			return 1.0f;
		}
		return UCataclysmStatPipeline::Evaluate(
			Inputs->Base, Inputs->Modifiers, FGameplayTagContainer(),
			AbilitySystem->CurrentConditions()).MoreMultiplier;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveDeficitOnARealCharacterTest,
	"Cataclysm.Passives.DeficitPaysForHealthMissingAndHealthOwedOnARealCharacter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Third Vow's first option on a real character. Issue #1040.
 *
 * "Your damage is increased by 1% for every 2% of your maximum health you are
 * missing or owe."
 *
 * BOTH HALVES OF "MISSING OR OWE", because they are two different states of one
 * character and two separate rows. A character that deferred a cost owes health
 * it is still standing on, so a build carrying only one of the two would pay a
 * player for being hurt and not for being in debt, or the reverse, and nothing
 * at run time would report it.
 *
 * MEASURED AS THE DIFFERENCE THE CHOICE MAKES, not as an absolute figure, and
 * that is forced by what opening a capstone costs. Reaching 100 points spends
 * points across the whole Masochist tree, and one of the nodes filled on the way
 * -- `Masochist_basic_fc_a0` -- ALSO scales with health missing. An absolute
 * reading at half health would include its bonus as well as this option's. So
 * every figure below is taken twice, once before the option is chosen and once
 * after, and only the difference is asserted.
 *
 * AND THE DIFFERENCE IS AN EXACT NUMBER RATHER THAN A DIRECTION, because the
 * increases bucket is a sum: adding 25 percentage points to it moves the final
 * damage by exactly the base times 0.25, whatever else is already in the sum.
 * The base is read from what the pipeline recorded for the stat.
 */
bool FCataclysmPassiveDeficitOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using Combat = UCataclysmCombatAttributeSet;
	using Resource = UCataclysmClassResourceAttributeSet;
	using Vital = UCataclysmVitalAttributeSet;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable)
		|| !TestNotNull(TEXT("the node table loads"), NodeTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_capstone_100"));

	// WHAT THE ROWS ARE AUTHORED AS, checked before anything is spent. Four
	// belong to this option: two stats, because "damage" is attack damage and
	// spell damage in this project, each under two scales.
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	TArray<const FCataclysmPassiveEffectRow*> Mine;
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		if (Row->Option == 1)
		{
			Mine.Add(Row);
		}
	}
	if (!TestEqual(TEXT("Deficit grants four rows"), Mine.Num(), 4))
	{
		return false;
	}

	int32 Missing = 0;
	int32 Owed = 0;
	for (const FCataclysmPassiveEffectRow* Row : Mine)
	{
		TestEqual(*FString::Printf(TEXT("%s joins the additive sum"), *Row->Stat),
				  Row->ValueKind, FString(TEXT("increased")));
		TestEqual(*FString::Printf(TEXT("%s is one percent a step"), *Row->Stat),
				  Row->ValuePerPoint, 1.0f);
		TestEqual(*FString::Printf(TEXT("%s steps every two percent"), *Row->Stat),
				  Row->ScaleStep, 2.0f);
		if (Row->Scale == FString(TEXT("health_missing")))
		{
			++Missing;
		}
		else if (Row->Scale == FString(TEXT("health_owed")))
		{
			++Owed;
		}
	}
	TestEqual(TEXT("two of them scale with health missing"), Missing, 2);
	TestEqual(TEXT("and two with health owed"), Owed, 2);

	// A HUNDRED POINTS IN THE TREE FIRST, BECAUSE THAT IS WHEN THIS CAPSTONE
	// OPENS. `ChoosePassiveOption` checks the threshold as well as the points in
	// the node, so a player cannot decide all four capstones at 25 points.
	FCataclysmPassiveAllocation Allocation;
	int32 Filled = 0;
	const int32 Threshold = FillTreeToOpen(NodeTable, Node, Allocation, Filled);
	if (!TestTrue(TEXT("the capstone states a threshold"), Threshold > 0)
		|| !TestEqual(*FString::Printf(
			   TEXT("the tree can hold the %d points it opens at"), Threshold),
			   Filled, Threshold))
	{
		return false;
	}
	Allocation.Add(Node, 1);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	const FGameplayTagContainer NoSkill;
	const auto AttackDamage = [&]
	{
		return AbilitySystem->StatForSkill(
			FName(TEXT("attack_damage")), NoSkill,
			AbilitySystem->GetNumericAttribute(
				Combat::GetAttackDamageAttribute()));
	};

	// THE SUM OF INCREASES, WHICH IS WHERE THIS OPTION'S ROWS LAND, and reading
	// it is what makes the assertions below exact figures rather than
	// directions.
	//
	// NOT THE BASE, AND THE FIRST VERSION OF THIS TEST TRIED THE BASE AND
	// FAILED. `attack_damage` has a base of ZERO on every character: a
	// character's attack damage comes from the weapon it holds, which
	// `UCataclysmEquipmentComponent::GatherModifiers` hands over as a FLAT
	// modifier, so the quantity the increases multiply is the base plus the
	// flats and not the base. Asserting "a quarter of the base" was therefore
	// asserting a quarter of nothing.
	//
	// THE SUM IS IN PERCENTAGE POINTS. 25 means the final figure is multiplied
	// by an extra 0.25 of whatever the increases multiply.
	const auto IncreasesOnAttackDamage = [&]() -> float
	{
		return IncreasesOn(AbilitySystem, TEXT("attack_damage"));
	};

	if (!TestNotNull(TEXT("the pipeline recorded what attack damage is built "
						  "from"),
					 AbilitySystem->GetStatInputs(FName(TEXT("attack_damage")))))
	{
		return false;
	}

	const float Maximum =
		AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute());
	if (!TestTrue(TEXT("the character has some maximum health"), Maximum > 0.0f))
	{
		return false;
	}

	// EVERY READING TAKEN TWICE, once with the capstone holding its point and no
	// choice made, and once after the choice. A capstone with no option chosen
	// grants nothing, which is what makes the first reading a clean baseline.
	//
	// AND A BASELINE IS NECESSARY RATHER THAN TIDY. Reaching the 100 points this
	// capstone opens at spends points across the whole tree, and one of the
	// nodes filled on the way -- `Masochist_basic_fc_a0` -- ALSO scales with
	// health missing. So the sum of increases at half health is already above
	// zero before this option grants anything, and an absolute figure here would
	// be measuring that node as well as this one.
	AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), Maximum);
	const float FullBefore = IncreasesOnAttackDamage();
	const float FullDamageBefore = AttackDamage();

	AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
										   Maximum * 0.5f);
	const float HalfBefore = IncreasesOnAttackDamage();
	const float HalfDamageBefore = AttackDamage();

	// AND THE DAMAGE OVER TIME THE OTHER OPTION WOULD SOFTEN, read before any
	// choice is made for the same reason: Echoes of Agony is filled on the way
	// to 100 points and already reduces it, so 100 is NOT the baseline.
	const float SofteningBefore = AbilitySystem->GetNumericAttribute(
		Combat::GetDamageOverTimeTakenAttribute());

	FString Refusal;
	if (!TestTrue(TEXT("the first option can be chosen"),
				  State->ChoosePassiveOption(Node, 1, Refusal)))
	{
		AddError(FString::Printf(TEXT("Refused: %s"), *Refusal));
		return false;
	}
	Equipment->RefreshAttributes(AbilitySystem);

	// HALF THE HEALTH BAR MISSING IS TWENTY-FIVE STEPS OF TWO PERCENT, so the
	// sum of increases grows by exactly 25 percentage points.
	const float HalfAfter = IncreasesOnAttackDamage();
	TestEqual(TEXT("at half health the option adds 25 percentage points of "
				   "increased damage"),
			  HalfAfter - HalfBefore, 25.0f, 0.01f);

	// AND IT REACHES THE NUMBER A SKILL ACTUALLY USES, which is the half that
	// says the row is not merely present in the pipeline's own bookkeeping. The
	// increases bucket multiplies whatever the base and the flat modifiers come
	// to, so a sum rising from S to S+25 multiplies the final figure by
	// (100 + S + 25) / (100 + S). Both sums are measured rather than assumed.
	TestEqual(TEXT("and the damage a skill would use rises by exactly that"),
			  AttackDamage(),
			  HalfDamageBefore * (100.0f + HalfAfter) / (100.0f + HalfBefore),
			  HalfDamageBefore * 0.001f);

	// AND AT FULL HEALTH IT IS WORTH NOTHING, which is the half that catches a
	// scale dropped on the way. Without it the option would be a flat bonus and
	// nothing at run time would say so.
	AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), Maximum);
	TestEqual(TEXT("and at full health, with nothing owed, it adds nothing"),
			  IncreasesOnAttackDamage(), FullBefore, 0.01f);
	TestEqual(TEXT("so the damage there is where it started"),
			  AttackDamage(), FullDamageBefore, FullDamageBefore * 0.001f);

	// NOW THE SECOND HALF OF THE SENTENCE, on a character at FULL health that
	// owes some. Owing is not the same state as being hurt: a deferred cost is
	// health the character is still standing on.
	//
	// 21% OWED, NOT A FIFTH EXACTLY, SO THE READING STAYS OFF A STEP BOUNDARY.
	// Ten whole steps of 2% either way. Owing exactly 20% read as 9 steps in window
	// tb-w1 (2026-11-25), once the Demonic tree rework had changed this
	// character's maximum health to 678.72: the owed share is worked out in
	// floats, came out a hair under 20, and the step count floors it with no
	// tolerance. That is the pipeline's, not this option's, and issue #2905
	// carries it; this test checks the sentence, so it reads it off the boundary.
	AbilitySystem->SetNumericAttributeBase(Resource::GetHealthOwedAttribute(),
										   Maximum * 0.21f);
	AddInfo(FString::Printf(TEXT("DEFICIT OWED: %.4f of a maximum %.4f, read as %.4f%% owed; the sum of increases "
								 "%.2f above full health's"),
							AbilitySystem->GetNumericAttribute(Resource::GetHealthOwedAttribute()), Maximum,
							AbilitySystem->CurrentConditions().HealthOwedPercent,
							IncreasesOnAttackDamage() - FullBefore));
	TestEqual(TEXT("owing 21% of the bar adds 10 points, at full health"),
			  IncreasesOnAttackDamage() - FullBefore, 10.0f, 0.01f);

	// AND THE TWO ADD UP RATHER THAN ONE REPLACING THE OTHER.
	AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
										   Maximum * 0.5f);
	TestEqual(TEXT("half missing and 21% owed together add 35"),
			  IncreasesOnAttackDamage() - HalfBefore, 35.0f, 0.01f);

	// AND THE OPTION THE PLAYER DID NOT PICK GRANTED NOTHING. Doctrine Made
	// Flesh is the third option of this same capstone and its own third row
	// softens damage over time; a build ignoring the `Option` column would have
	// applied it here too, taking this reading ten points lower.
	TestEqual(TEXT("the option that was not chosen granted nothing: damage over "
				   "time taken is where it was before the choice"),
			  AbilitySystem->GetNumericAttribute(
				  Combat::GetDamageOverTimeTakenAttribute()),
			  SofteningBefore, 0.01f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveDoctrineMadeFleshOnARealCharacterTest,
	"Cataclysm.Passives.DoctrineMadeFleshPaysPerDebuffAndSoftensThemOnARealCharacter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Third Vow's third option on a real character. Issue #1040.
 *
 * "Each debuff on you grants 3% more damage and reduces the damage that debuff
 * deals to you by 10%."
 *
 * 3% SINCE THE TREE REWORK THE PROJECT OWNER APPROVED ON 2026-11-24; it was 1%,
 * which the audit of that day found was worth almost nothing at a 100 point
 * gate.
 *
 * BOTH CLAUSES, AND THEY ARE SHAPED DIFFERENTLY ON PURPOSE. The first grows with
 * how many debuffs are carried; the second does NOT. "That debuff" is each
 * debuff's own damage, and every debuff is reduced by the same tenth, so a
 * character carrying four is not taking 40% less from each. A build that scaled
 * the second clause as well would be several times stronger than the sentence.
 *
 * THE FIRST CLAUSE MULTIPLIES AND THE SECOND ADDS, which is the reading the
 * words give. "3% more damage" is its own multiplier; "reduced by 10%" joins the
 * additive sum, which is what Echoes of Agony's identical wording does.
 */
bool FCataclysmPassiveDoctrineMadeFleshOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using Combat = UCataclysmCombatAttributeSet;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable)
		|| !TestNotNull(TEXT("the node table loads"), NodeTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_capstone_100"));

	// WHAT THE ROWS ARE AUTHORED AS, checked before anything is spent. Three
	// belong to this option, and the third is deliberately unlike the other two:
	// it carries NO scale, which is what makes the second clause a flat
	// reduction rather than one that grows with the debuff count.
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	TArray<const FCataclysmPassiveEffectRow*> Mine;
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		if (Row->Option == 3)
		{
			Mine.Add(Row);
		}
	}
	if (!TestEqual(TEXT("Doctrine Made Flesh grants three rows"), Mine.Num(), 3))
	{
		return false;
	}

	int32 PerDebuff = 0;
	const FCataclysmPassiveEffectRow* Softening = nullptr;
	for (const FCataclysmPassiveEffectRow* Row : Mine)
	{
		if (Row->Stat == FString(TEXT("damage_over_time_taken")))
		{
			Softening = Row;
			continue;
		}
		TestEqual(*FString::Printf(TEXT("%s is its own multiplier"), *Row->Stat),
				  Row->ValueKind, FString(TEXT("more")));
		TestEqual(*FString::Printf(TEXT("%s is three percent a debuff"), *Row->Stat),
				  Row->ValuePerPoint, 3.0f);
		TestEqual(*FString::Printf(TEXT("%s counts debuffs"), *Row->Stat),
				  Row->Scale, FString(TEXT("debuffs_carried")));
		++PerDebuff;
	}
	TestEqual(TEXT("two rows grow with the debuff count"), PerDebuff, 2);
	if (!TestNotNull(TEXT("and one softens what a debuff deals"), Softening))
	{
		return false;
	}
	TestEqual(TEXT("the softening joins the additive sum"), Softening->ValueKind,
			  FString(TEXT("increased")));
	TestEqual(TEXT("it takes ten percent away"), Softening->ValuePerPoint,
			  -10.0f);
	TestEqual(TEXT("and it does NOT grow with the debuff count"),
			  Softening->Scale, FString());

	FCataclysmPassiveAllocation Allocation;
	int32 Filled = 0;
	const int32 Threshold = FillTreeToOpen(NodeTable, Node, Allocation, Filled);
	if (!TestTrue(TEXT("the capstone states a threshold"), Threshold > 0)
		|| !TestEqual(*FString::Printf(
			   TEXT("the tree can hold the %d points it opens at"), Threshold),
			   Filled, Threshold))
	{
		return false;
	}
	Allocation.Add(Node, 1);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	const FGameplayTagContainer NoSkill;
	const auto AttackDamage = [&]
	{
		return AbilitySystem->StatForSkill(
			FName(TEXT("attack_damage")), NoSkill,
			AbilitySystem->GetNumericAttribute(
				Combat::GetAttackDamageAttribute()));
	};
	const FGameplayAttribute OverTimeTaken =
		Combat::GetDamageOverTimeTakenAttribute();

	// THE BASELINE IS NOT A HUNDRED, AND THE FIRST VERSION OF THIS TEST ASSUMED
	// IT WAS AND FAILED. Reaching the 100 points this capstone opens at spends
	// all ten points of Echoes of Agony, which is "Damage taken from damage over
	// time effects is reduced by 2% per point" since 2026-11-24 -- so this reading
	// is already 80 before the option grants anything. What this option adds is measured
	// against whatever the tree left here, not against a clean 100.
	//
	// IT IS STILL BELOW A HUNDRED, which is worth asserting: a reading at or
	// above normal would mean the tree was not filled and the comparison below
	// would be measuring nothing.
	const float SofteningBefore =
		AbilitySystem->GetNumericAttribute(OverTimeTaken);
	TestTrue(TEXT("filling the tree has already softened damage over time, so "
				  "this option is measured against that rather than against 100"),
			 SofteningBefore < UCataclysmDamageCalculation::NormalDamageTaken);

	const float NoDebuffs = AttackDamage();

	FString Refusal;
	if (!TestTrue(TEXT("the third option can be chosen"),
				  State->ChoosePassiveOption(Node, 3, Refusal)))
	{
		AddError(FString::Printf(TEXT("Refused: %s"), *Refusal));
		return false;
	}
	Equipment->RefreshAttributes(AbilitySystem);

	// THE SECOND CLAUSE IS READ OFF THE ATTRIBUTE, and that is correct here
	// where it would be wrong for the other two rows: this row carries no
	// condition and no scale, so it IS folded in. `UCataclysmDamageCalculation`
	// asks for the stat anyway, which is what lets a future conditional row work.
	//
	// TEN POINTS OFF WHATEVER THE TREE LEFT, not a tenth of it. The row is an
	// `increased` of -10, and the increases bucket is a SUM: the stat is 100 for
	// normal, so this takes the sum ten percentage points lower and the reading
	// falls by exactly ten. A tenth of the previous reading would be nine, which
	// is what a row written as a `more` would have given.
	TestEqual(TEXT("choosing it takes ten points off the damage over time that "
				   "reaches the character"),
			  SofteningBefore
				  - AbilitySystem->GetNumericAttribute(OverTimeTaken),
			  UCataclysmDamageCalculation::NormalDamageTaken * 0.10f, 0.01f);

	// AND WITH NO DEBUFF CARRIED, THE FIRST CLAUSE IS WORTH NOTHING. Without
	// this the option would be a flat multiplier on every Masochist that took
	// it, which is several times what the sentence says.
	TestEqual(TEXT("and with no debuff carried the damage is unchanged"),
			  AttackDamage(), NoDebuffs, NoDebuffs * 0.001f);

	// NOW MAKE IT CARRY DEBUFFS, THROUGH REAL GAMEPLAY EFFECTS. The count is a
	// read of the tags the ability system is already holding, so this is the
	// same route a real hit takes.
	const FGameplayTag Bleed = UCataclysmDebuffs::BleedTag();
	const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
	if (!TestTrue(TEXT("the vocabulary has Bleed and Burn"),
				  Bleed.IsValid() && Burn.IsValid()))
	{
		return false;
	}

	if (!TestTrue(TEXT("a bleed can be put on the character"),
				  UCataclysmSkillEffects::ApplyTagForDuration(
					  Character, Character, Bleed, 30.0f)))
	{
		return false;
	}
	TestEqual(TEXT("carrying one debuff is three percent more damage"),
			  AttackDamage(), NoDebuffs * 1.03f, NoDebuffs * 0.001f);

	if (!TestTrue(TEXT("a burn can be put on it as well"),
				  UCataclysmSkillEffects::ApplyTagForDuration(
					  Character, Character, Burn, 30.0f)))
	{
		return false;
	}
	TestEqual(TEXT("and carrying two debuffs is six percent, not three percent "
				   "twice over"),
			  AttackDamage(), NoDebuffs * 1.06f, NoDebuffs * 0.001f);

	// AND IT GOES AWAY AGAIN WHEN THE DEBUFFS DO. Without this the option would
	// pass against a build that turned the bonus on the first time the character
	// was ever hurt and left it there.
	UCataclysmSkillEffects::RemoveEffectsGranting(Character, Bleed);
	UCataclysmSkillEffects::RemoveEffectsGranting(Character, Burn);
	TestEqual(TEXT("carrying none again is back where it started"),
			  AttackDamage(), NoDebuffs, NoDebuffs * 0.001f);

	// AND THE SOFTENING IS STILL THERE, because it never depended on the count.
	TestEqual(TEXT("while the softening, which never counted debuffs, remains"),
			  SofteningBefore
				  - AbilitySystem->GetNumericAttribute(OverTimeTaken),
			  UCataclysmDamageCalculation::NormalDamageTaken * 0.10f, 0.01f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveStigmaticOnARealCharacterTest,
	"Cataclysm.Passives.StigmaticPaysPerDebuffInDamageAndInRealRegenerationOnARealCharacter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The First Vow's third option on a real character. Issues #1042 and #1038.
 *
 * "Each debuff on you grants 4% increased damage and 4% increased health
 * regeneration."
 *
 * THE HEALTH REGENERATION HALF IS MEASURED AS REGENERATION, NOT AS THE
 * ATTRIBUTE, and that is the whole point of this test rather than a refinement
 * of it. `UCataclysmPlayerClassStats::ApplyTo` resolves every stat with the
 * default `FCataclysmStatConditions`, which reads every count as zero, so a
 * bonus that scales with the debuff count is NEVER folded into the gameplay
 * attribute. Reading `HealthRegen` here would therefore pass against a build in
 * which this row does nothing at all -- which is exactly what the build before
 * issue #1038 was. What the character actually gets back is what
 * `UCataclysmRegeneration::ApplyStep` puts on the health bar, and that is what
 * is asserted.
 *
 * MEASURED AS THE DIFFERENCE THE DEBUFFS MAKE, because filling the tree to 25
 * points spends points elsewhere and some of those touch the same stats. Every
 * figure is taken with no debuff carried and again with debuffs, and only the
 * change is asserted.
 *
 * NO CROSS-CHECK AGAINST THE OTHER TWO OPTIONS, and that is worth saying rather
 * than leaving a reader to notice its absence. The First Vow's other two are
 * Water to Blood and Reprisal Wave; neither is authored, so there are no rows
 * belonging to another option that could wrongly apply here. The Third Vow's two
 * tests do have that cross-check, because both of its options exist.
 */
bool FCataclysmPassiveStigmaticOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using Combat = UCataclysmCombatAttributeSet;
	using Vital = UCataclysmVitalAttributeSet;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable)
		|| !TestNotNull(TEXT("the node table loads"), NodeTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_capstone_25"));

	// WHAT THE ROWS ARE AUTHORED AS, checked before anything is spent. Three,
	// and all three carry the same scale: two stats for "damage" and one for the
	// regeneration.
	//
	// THE OPTION IS FILTERED FOR BEFORE THEY ARE COUNTED, AND IT WAS NOT UNTIL
	// ISSUE #1047. This counted every row on the capstone and asserted three,
	// which was true only while Stigmatic was the ONLY authored option of The
	// First Vow. Authoring Reprisal Wave beside it made the count four and this
	// test failed, on a node it does not test and for a reason its own message
	// could not state. The neighbouring capstone tests all filter first; this
	// one did not, and the loop below asserting `Option == 3` on every row was
	// what hid it, because that assertion passes vacuously while nothing else is
	// authored and fails with an unhelpful message once something is.
	const TArray<const FCataclysmPassiveEffectRow*> Everything =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	TArray<const FCataclysmPassiveEffectRow*> Effects;
	for (const FCataclysmPassiveEffectRow* Row : Everything)
	{
		if (Row->Option == 3)
		{
			Effects.Add(Row);
		}
	}
	if (!TestEqual(TEXT("Stigmatic grants three rows"), Effects.Num(), 3))
	{
		return false;
	}
	bool bHasRegen = false;
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		TestEqual(*FString::Printf(TEXT("%s joins the additive sum"), *Row->Stat),
				  Row->ValueKind, FString(TEXT("increased")));
		TestEqual(*FString::Printf(TEXT("%s is four percent a debuff"), *Row->Stat),
				  Row->ValuePerPoint, 4.0f);
		TestEqual(*FString::Printf(TEXT("%s counts debuffs"), *Row->Stat),
				  Row->Scale, FString(TEXT("debuffs_carried")));
		if (Row->Stat == FString(UCataclysmRegeneration::HealthRegenStat))
		{
			bHasRegen = true;
		}
	}
	TestTrue(TEXT("and one of them is the health regeneration"), bHasRegen);

	FCataclysmPassiveAllocation Allocation;
	int32 Filled = 0;
	const int32 Threshold = FillTreeToOpen(NodeTable, Node, Allocation, Filled);
	if (!TestTrue(TEXT("the capstone states a threshold"), Threshold > 0)
		|| !TestEqual(*FString::Printf(
			   TEXT("the tree can hold the %d points it opens at"), Threshold),
			   Filled, Threshold))
	{
		return false;
	}
	Allocation.Add(Node, 1);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	FString Refusal;
	if (!TestTrue(TEXT("the third option can be chosen"),
				  State->ChoosePassiveOption(Node, 3, Refusal)))
	{
		AddError(FString::Printf(TEXT("Refused: %s"), *Refusal));
		return false;
	}
	Equipment->RefreshAttributes(AbilitySystem);

	const FGameplayTagContainer NoSkill;
	const auto AttackDamage = [&]
	{
		return AbilitySystem->StatForSkill(
			FName(TEXT("attack_damage")), NoSkill,
			AbilitySystem->GetNumericAttribute(
				Combat::GetAttackDamageAttribute()));
	};

	// WHAT ONE STEP OF REGENERATION REALLY PUTS BACK, which is the reading that
	// separates a working build from one where this row is dropped. The
	// character is hurt first, because a full health bar cannot go up and every
	// reading would be zero.
	//
	// TO 45% AND NOT TO HALF, SINCE THE TREE REWORK OF 2026-11-24. Willing Flesh,
	// filled on the way to 25 points, now grows with health missing in whole
	// steps of 10%, so a reading taken at exactly half health and one taken a
	// step of regeneration later fall either side of a step and differ. At 45%
	// the step and the readings around it all count five steps of 10% missing.
	const float Maximum =
		AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute());
	if (!TestTrue(TEXT("the character has some maximum health"), Maximum > 0.0f))
	{
		return false;
	}
	const auto OneStepOfRegeneration = [&]() -> float
	{
		AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
											   Maximum * 0.45f);
		const float Before =
			AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute());
		UCataclysmRegeneration::ApplyStep(
			Character, UCataclysmRegeneration::StepSeconds,
			/*SecondsSinceLastDamage=*/100.0f);
		return AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute())
			- Before;
	};

	const float DamageWithNone = AttackDamage();
	const float RegenWithNone = OneStepOfRegeneration();

	// AND THE ADDITIVE SUM ON EACH STAT, because a row worth 4 does not multiply
	// the result by 1.04. It adds 4 to whatever the rest of the tree already
	// put in the sum, so the result moves by (100 + S + 4) / (100 + S). Filling
	// this tree to 25 points leaves Willing Flesh's percentage points on the
	// health regeneration, and the first version of this test asserted a flat
	// 1.04 and failed by exactly that much.
	const float DamageIncreasesWithNone =
		IncreasesOn(AbilitySystem, TEXT("attack_damage"));
	const float RegenIncreasesWithNone =
		IncreasesOn(AbilitySystem, UCataclysmRegeneration::HealthRegenStat);

	// AND WHAT THE GAMEPLAY ATTRIBUTE HOLDS, kept so the reading taken after the
	// debuffs arrive can be compared against it. It must NOT move, and that is
	// the assertion saying why the regeneration above had to be measured rather
	// than read off this number.
	const float RegenAttributeWithNone = AbilitySystem->GetNumericAttribute(
		Vital::GetHealthRegenAttribute());
	if (!TestTrue(*FString::Printf(
			TEXT("the character regenerates something to begin with (%.4f a "
				 "step)"), RegenWithNone), RegenWithNone > 0.0f))
	{
		// A BASE RATE OF ZERO WOULD MAKE EVERY FIGURE BELOW ZERO, and the test
		// would pass while proving nothing.
		return false;
	}

	// ONE DEBUFF IS FOUR PERCENT, APPLIED THROUGH A REAL GAMEPLAY EFFECT. The
	// count is a read of the tags the ability system is already holding, so this
	// is the route a real hit takes.
	const FGameplayTag Bleed = UCataclysmDebuffs::BleedTag();
	const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
	if (!TestTrue(TEXT("the vocabulary has Bleed and Burn"),
				  Bleed.IsValid() && Burn.IsValid()))
	{
		return false;
	}

	if (!TestTrue(TEXT("a bleed can be put on the character"),
				  UCataclysmSkillEffects::ApplyTagForDuration(
					  Character, Character, Bleed, 30.0f)))
	{
		return false;
	}
	{
		const float Damage = IncreasesOn(AbilitySystem, TEXT("attack_damage"));
		const float Regen = IncreasesOn(
			AbilitySystem, UCataclysmRegeneration::HealthRegenStat);

		TestEqual(TEXT("one debuff adds four points of increased damage"),
				  Damage - DamageIncreasesWithNone, 4.0f, 0.01f);
		TestEqual(TEXT("and four points of increased health regeneration"),
				  Regen - RegenIncreasesWithNone, 4.0f, 0.01f);

		TestEqual(TEXT("the damage a skill would use rises by exactly that"),
				  AttackDamage(),
				  DamageWithNone * (100.0f + Damage)
					  / (100.0f + DamageIncreasesWithNone),
				  DamageWithNone * 0.001f);

		// AND THE HEALTH REALLY COMES BACK, which is the assertion the whole
		// test exists for. Issue #1038: before it, this row reached the
		// character's stat sheet and never reached its regeneration.
		TestEqual(TEXT("and that much more health really comes back"),
				  OneStepOfRegeneration(),
				  RegenWithNone * (100.0f + Regen)
					  / (100.0f + RegenIncreasesWithNone),
				  RegenWithNone * 0.001f);
	}

	// AND TWO DEBUFFS ARE EIGHT PERCENT, which is what says the bonus counts
	// them rather than merely noticing that one exists.
	if (!TestTrue(TEXT("a burn can be put on it as well"),
				  UCataclysmSkillEffects::ApplyTagForDuration(
					  Character, Character, Burn, 30.0f)))
	{
		return false;
	}
	{
		const float Damage = IncreasesOn(AbilitySystem, TEXT("attack_damage"));
		const float Regen = IncreasesOn(
			AbilitySystem, UCataclysmRegeneration::HealthRegenStat);

		TestEqual(TEXT("two debuffs add eight points of increased damage, so "
					   "the bonus counts them rather than noticing one exists"),
				  Damage - DamageIncreasesWithNone, 8.0f, 0.01f);
		TestEqual(TEXT("and eight points of increased health regeneration"),
				  Regen - RegenIncreasesWithNone, 8.0f, 0.01f);

		TestEqual(TEXT("the damage rises by exactly that"),
				  AttackDamage(),
				  DamageWithNone * (100.0f + Damage)
					  / (100.0f + DamageIncreasesWithNone),
				  DamageWithNone * 0.001f);
		TestEqual(TEXT("and so does the health that comes back"),
				  OneStepOfRegeneration(),
				  RegenWithNone * (100.0f + Regen)
					  / (100.0f + RegenIncreasesWithNone),
				  RegenWithNone * 0.001f);
	}

	// AND THE GAMEPLAY ATTRIBUTE NEVER MOVED THROUGHOUT, which is the assertion
	// that says why the regeneration had to be measured rather than read. A
	// scaled bonus is never folded into an attribute, so a build reading the
	// attribute where `ApplyStep` now asks would give the character its base rate
	// for ever and nothing would report it. Issue #1038.
	TestEqual(TEXT("while the health regeneration attribute is exactly where it "
				   "was with no debuff carried, which is why reading it would "
				   "have proved nothing"),
			  AbilitySystem->GetNumericAttribute(
				  Vital::GetHealthRegenAttribute()),
			  RegenAttributeWithNone, 0.001f);

	// AND IT ALL GOES AWAY WHEN THE DEBUFFS DO.
	UCataclysmSkillEffects::RemoveEffectsGranting(Character, Bleed);
	UCataclysmSkillEffects::RemoveEffectsGranting(Character, Burn);
	TestEqual(TEXT("carrying none again, the damage is back where it started"),
			  AttackDamage(), DamageWithNone, DamageWithNone * 0.001f);
	TestEqual(TEXT("and so is the health that comes back"),
			  OneStepOfRegeneration(), RegenWithNone, RegenWithNone * 0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveVesselUnbrokenOnARealCharacterTest,
	"Cataclysm.Passives.VesselUnbrokenSilencesDebuffsAndPaysForThemOnARealCharacter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Final Vow's third option on a real character. Issue #1039.
 *
 * "Debuffs on you deal no damage at all, and each one grants 5% more damage and
 * 5 Fervour per second."
 *
 * ALL THREE CLAUSES, AND THE FIRST IS WHY THE OPTION NEEDED NEW MACHINERY. "No
 * damage at all" cannot be a multiplier: `LessMultiplierFloor` clamps a Less
 * multiplier to -99 on purpose, and 99% less is not none. It is a flag, and
 * `UCataclysmDamageCalculation::Resolve` reads it at the damage over time step.
 *
 * THE DEBUFF MUST STILL BE CARRIED AFTERWARDS, and that is asserted rather than
 * assumed. The option's other two clauses count debuffs, so a build that removed
 * the effect instead of silencing its damage would make the option cancel its
 * own other two thirds -- and would still pass a test that only checked the
 * damage was gone.
 *
 * EVERY FIGURE IS MEASURED BEFORE AND AFTER THE CHOICE, at a fixed number of
 * debuffs. Filling the tree to 200 points spends points in Doctrine of Pain and
 * Flagellant, which multiply damage and grant Fervour for the same debuffs, so
 * an absolute reading would include theirs as well as this option's.
 */
bool FCataclysmPassiveVesselUnbrokenOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using Combat = UCataclysmCombatAttributeSet;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable)
		|| !TestNotNull(TEXT("the node table loads"), NodeTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_capstone_200"));

	// WHAT THE ROWS ARE AUTHORED AS, checked before anything is spent. Four, and
	// the flag is deliberately unlike the other three: it carries no scale,
	// because "no damage at all" does not grow with how many debuffs there are.
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	TArray<const FCataclysmPassiveEffectRow*> Mine;
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		if (Row->Option == 3)
		{
			Mine.Add(Row);
		}
	}
	if (!TestEqual(TEXT("Vessel Unbroken grants four rows"), Mine.Num(), 4))
	{
		return false;
	}

	const FCataclysmPassiveEffectRow* Silence = nullptr;
	int32 PerDebuff = 0;
	for (const FCataclysmPassiveEffectRow* Row : Mine)
	{
		if (Row->Stat
			== FString(UCataclysmDamageCalculation::DebuffDamageSuppressedStat))
		{
			Silence = Row;
			continue;
		}
		TestEqual(*FString::Printf(TEXT("%s counts debuffs"), *Row->Stat),
				  Row->Scale, FString(TEXT("debuffs_carried")));
		++PerDebuff;
	}
	TestEqual(TEXT("three rows grow with the debuff count"), PerDebuff, 3);
	if (!TestNotNull(TEXT("and one silences what a debuff deals"), Silence))
	{
		return false;
	}
	TestEqual(TEXT("the silence is a flat flag"), Silence->ValueKind,
			  FString(TEXT("flat")));
	TestEqual(TEXT("of one, meaning on"), Silence->ValuePerPoint, 1.0f);
	TestEqual(TEXT("and it does NOT grow with the debuff count, because "
				   "\"no damage at all\" is not a quantity"),
			  Silence->Scale, FString());

	FCataclysmPassiveAllocation Allocation;
	int32 Filled = 0;
	const int32 Threshold = FillTreeToOpen(NodeTable, Node, Allocation, Filled);
	if (!TestTrue(TEXT("the capstone states a threshold"), Threshold > 0)
		|| !TestEqual(*FString::Printf(
			   TEXT("the tree can hold the %d points it opens at"), Threshold),
			   Filled, Threshold))
	{
		return false;
	}
	Allocation.Add(Node, 1);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	// TWO DEBUFFS, PUT ON THROUGH REAL GAMEPLAY EFFECTS, and put on BEFORE the
	// choice so the two readings either side of it are taken in the same state.
	const FGameplayTag Bleed = UCataclysmDebuffs::BleedTag();
	const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
	if (!TestTrue(TEXT("the vocabulary has Bleed and Burn"),
				  Bleed.IsValid() && Burn.IsValid()))
	{
		return false;
	}
	if (!TestTrue(TEXT("a bleed can be put on the character"),
				  UCataclysmSkillEffects::ApplyTagForDuration(
					  Character, Character, Bleed, 30.0f))
		|| !TestTrue(TEXT("and a burn as well"),
					 UCataclysmSkillEffects::ApplyTagForDuration(
						 Character, Character, Burn, 30.0f)))
	{
		return false;
	}
	TestEqual(TEXT("the character carries two debuffs"),
			  UCataclysmDebuffs::CountOn(AbilitySystem), 2);

	// A SMALL BLOW, so the floor at remaining health can never be what is being
	// measured. `Resolve` ends with Min(Damage, Health), and a Masochist at
	// level 20 holds a few hundred health.
	constexpr float RawTick = 40.0f;

	const float OverTimeBefore =
		DamageAHitDeals(AbilitySystem, RawTick, /*bIsDamageOverTime=*/true);
	const float OrdinaryBefore =
		DamageAHitDeals(AbilitySystem, RawTick, /*bIsDamageOverTime=*/false);
	const float MoreBefore = MoreMultiplierOn(AbilitySystem,
											  TEXT("attack_damage"));
	const float FervourBefore = AbilitySystem->StatForSkill(
		FName(UCataclysmFervour::PerSecondStat), FGameplayTagContainer(), 0.0f);

	if (!TestTrue(*FString::Printf(
			TEXT("a damage over time tick hurts this character to begin with "
				 "(%.2f of %.0f)"), OverTimeBefore, RawTick),
			OverTimeBefore > 0.0f))
	{
		// WITHOUT THIS THE ZERO BELOW WOULD PROVE NOTHING, because a tick that
		// already dealt nothing would still deal nothing afterwards.
		return false;
	}

	FString Refusal;
	if (!TestTrue(TEXT("the third option can be chosen"),
				  State->ChoosePassiveOption(Node, 3, Refusal)))
	{
		AddError(FString::Printf(TEXT("Refused: %s"), *Refusal));
		return false;
	}
	Equipment->RefreshAttributes(AbilitySystem);

	// THE FIRST CLAUSE: NO DAMAGE AT ALL, not merely less of it.
	TestEqual(TEXT("a damage over time tick now deals nothing at all"),
			  DamageAHitDeals(AbilitySystem, RawTick,
							  /*bIsDamageOverTime=*/true),
			  0.0f, 0.001f);

	// AND AN ORDINARY BLOW IS UNTOUCHED, which is the half that catches a flag
	// read at the wrong step. A character immune to every hit is not what the
	// sentence says.
	TestEqual(TEXT("while an ordinary hit lands exactly as it did"),
			  DamageAHitDeals(AbilitySystem, RawTick,
							  /*bIsDamageOverTime=*/false),
			  OrdinaryBefore, FMath::Max(OrdinaryBefore * 0.001f, 0.001f));

	// AND THE DEBUFFS ARE STILL THERE. This is the assertion that says the
	// damage was silenced rather than the effect removed. Without it a build
	// that stripped the effects would pass everything above and quietly cancel
	// the option's other two clauses.
	TestEqual(TEXT("and the character still carries both debuffs, so the rest "
				   "of the option still has something to count"),
			  UCataclysmDebuffs::CountOn(AbilitySystem), 2);

	// THE SECOND CLAUSE: 5% MORE DAMAGE FOR EACH OF THE TWO, which is one More
	// multiplier of 1.10 rather than two of 1.05. `StackedValue` multiplies the
	// row's value by the count and hands over a single modifier.
	TestEqual(TEXT("two debuffs multiply damage by a further 1.10"),
			  MoreMultiplierOn(AbilitySystem, TEXT("attack_damage")),
			  MoreBefore * 1.10f, MoreBefore * 0.001f);

	// THE THIRD CLAUSE: 5 FERVOUR A SECOND FOR EACH OF THE TWO, on top of
	// whatever Flagellant already grants for the same two.
	TestEqual(TEXT("and grant ten Fervour a second between them"),
			  AbilitySystem->StatForSkill(
				  FName(UCataclysmFervour::PerSecondStat),
				  FGameplayTagContainer(), 0.0f),
			  FervourBefore + 10.0f, 0.01f);

	// AND ALL THREE FOLLOW THE DEBUFFS. Taking them away leaves the damage
	// multiplier and the Fervour where they started, and lets damage over time
	// hurt again -- which is what says the silence is the option's doing rather
	// than something that happened once and stuck.
	UCataclysmSkillEffects::RemoveEffectsGranting(Character, Bleed);
	UCataclysmSkillEffects::RemoveEffectsGranting(Character, Burn);
	TestEqual(TEXT("with no debuff carried the damage multiplier is back"),
			  MoreMultiplierOn(AbilitySystem, TEXT("attack_damage")),
			  MoreBefore, MoreBefore * 0.001f);
	TestEqual(TEXT("and so is the Fervour a second"),
			  AbilitySystem->StatForSkill(
				  FName(UCataclysmFervour::PerSecondStat),
				  FGameplayTagContainer(), 0.0f),
			  FervourBefore, 0.01f);

	// THE SILENCE, HOWEVER, STAYS. It never counted debuffs, so a character
	// holding this option takes nothing from damage over time whether or not it
	// is carrying any right now.
	TestEqual(TEXT("while damage over time still deals nothing, because the "
				   "silence never counted debuffs"),
			  DamageAHitDeals(AbilitySystem, RawTick,
							  /*bIsDamageOverTime=*/true),
			  0.0f, 0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveGluttonOnARealCharacterTest,
	"Cataclysm.Passives.GluttonMultipliesARealCharactersDamageForEveryTenFervourHeld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Third Vow's second option on a real character. Issue #1045.
 *
 * "You deal 1% more damage for every 10 Fervour you hold."
 *
 * A NEW OPTION UNDER AN OLD NAME, by the tree rework the project owner approved
 * on 2026-11-24. Glutton was "Your retaliation damage is increased by 1% for
 * every 1% of life leech you have", which the audit of that day measured at 5%
 * retaliation with the tree's leech, at a 100 point gate, and this test was
 * `GluttonGrowsRetaliationWithLifeLeechOnARealCharacter`. Column B of the vows
 * now scales with the class's core count, which the owner ruled is Fervour held.
 *
 * MEASURED AS A RATIO BEFORE AND AFTER THE CHOICE, AT EACH FERVOUR READING. The
 * filled tree carries its own Fervour-scaled damage (Gathered Pain) and its own
 * "more" at 100 Fervour (Communion of Pain), so an absolute figure would be
 * measuring them too. Each is the same before and after the choice, so the
 * ratio of the two multipliers isolates the option: 1.05 at 50 Fervour, 1.09 at
 * 99 -- whole steps of 10, rounded down -- and exactly 1 at none.
 */
bool FCataclysmPassiveGluttonOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using Combat = UCataclysmCombatAttributeSet;
	using Resource = UCataclysmClassResourceAttributeSet;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable)
		|| !TestNotNull(TEXT("the node table loads"), NodeTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_capstone_100"));

	// WHAT THE ROWS ARE AUTHORED AS, checked before anything is spent: two,
	// because "damage" is attack damage and spell damage, each a "more" of 1 for
	// every 10 Fervour held.
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	TArray<const FCataclysmPassiveEffectRow*> Mine;
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		if (Row->Option == 2)
		{
			Mine.Add(Row);
		}
	}
	if (!TestEqual(TEXT("Glutton grants two rows"), Mine.Num(), 2))
	{
		return false;
	}
	for (const FCataclysmPassiveEffectRow* Row : Mine)
	{
		TestTrue(*FString::Printf(TEXT("%s is a damage stat"), *Row->Stat),
				 Row->Stat == TEXT("attack_damage") || Row->Stat == TEXT("spell_damage"));
		TestEqual(*FString::Printf(TEXT("%s multiplies"), *Row->Stat), Row->ValueKind,
				  FString(TEXT("more")));
		TestEqual(*FString::Printf(TEXT("%s is one percent a step"), *Row->Stat),
				  Row->ValuePerPoint, 1.0f);
		TestEqual(*FString::Printf(TEXT("%s scales by the Fervour held"), *Row->Stat),
				  Row->Scale, FString(TEXT("class_resource_held")));
		TestEqual(*FString::Printf(TEXT("%s steps every 10"), *Row->Stat),
				  Row->ScaleStep, 10.0f);
	}

	FCataclysmPassiveAllocation Allocation;
	int32 Filled = 0;
	const int32 Threshold = FillTreeToOpen(NodeTable, Node, Allocation, Filled);
	if (!TestTrue(TEXT("the capstone states a threshold"), Threshold > 0)
		|| !TestEqual(*FString::Printf(
			   TEXT("the tree can hold the %d points it opens at"), Threshold),
			   Filled, Threshold))
	{
		return false;
	}
	Allocation.Add(Node, 1);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	// READ BEFORE THE CHOICE IS MADE, for the cross-check further down.
	const float SofteningBefore = AbilitySystem->GetNumericAttribute(
		Combat::GetDamageOverTimeTakenAttribute());

	const FGameplayAttribute Pool = Resource::GetClassResourceAttribute();
	const TArray<float> Holdings = {0.0f, 50.0f, 99.0f};
	TArray<float> Before;
	for (const float Held : Holdings)
	{
		AbilitySystem->SetNumericAttributeBase(Pool, Held);
		Before.Add(MoreMultiplierOn(AbilitySystem, TEXT("attack_damage")));
	}

	FString Refusal;
	if (!TestTrue(TEXT("the second option can be chosen"),
				  State->ChoosePassiveOption(Node, 2, Refusal)))
	{
		AddError(FString::Printf(TEXT("Refused: %s"), *Refusal));
		return false;
	}
	Equipment->RefreshAttributes(AbilitySystem);

	const TArray<float> Expected = {1.00f, 1.05f, 1.09f};
	for (int32 Index = 0; Index < Holdings.Num(); ++Index)
	{
		AbilitySystem->SetNumericAttributeBase(Pool, Holdings[Index]);
		const float After = MoreMultiplierOn(AbilitySystem, TEXT("attack_damage"));
		TestEqual(*FString::Printf(TEXT("at %.0f Fervour the option multiplies damage by %.2f"),
								   Holdings[Index], Expected[Index]),
				  Before[Index] > 0.0f ? After / Before[Index] : -1.0f, Expected[Index], 0.0001f);
	}

	// AND THE OPTION THE PLAYER DID NOT PICK GRANTED NOTHING. Doctrine Made
	// Flesh is the third option of this same capstone and softens damage over
	// time by a flat ten; a build ignoring the `Option` column would have
	// applied it here too, taking this reading ten points lower.
	TestEqual(TEXT("the third option was not chosen, so damage over time taken "
				   "is where the tree left it"),
			  AbilitySystem->GetNumericAttribute(
				  Combat::GetDamageOverTimeTakenAttribute()),
			  SofteningBefore, 0.01f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveReprisalWaveOnARealCharacterTest,
	"Cataclysm.Passives.ReprisalWaveWidensRetaliationOnARealCharacter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The First Vow's second option on a real character. Issue #1047.
 *
 * "Your retaliation damage strikes every enemy within 4 metres, not only the one
 * that hit you, and 1 metre further for every 25 Fervour you hold."
 *
 * THE LAST CLAUSE IS THE TREE REWORK THE PROJECT OWNER APPROVED ON 2026-11-24,
 * which gives column B of the vows a scaling with the Fervour held. It is a
 * second row, a flat 1 scaled by `class_resource_held` in steps of 25, and its
 * reach on enemies is `Cataclysm.ReprisalWave.*`.
 *
 * WHAT THIS CHECKS AND WHAT IT DOES NOT. It checks that the authored row reaches
 * a character built the way the game builds one, that it carries the four the
 * node's own sentence states, and that the game's own reader answers with it.
 * Whether the wave then strikes the right enemies is checked where there are
 * enemies to strike, in `Cataclysm.Retaliation.AWaveStrikesEveryEnemyWithinItsRadius`.
 *
 * THE READING BEFORE THE CHOICE IS THE CROSS-CHECK, and it is a real one here.
 * A build that ignored the `Option` column would apply every row of the node the
 * moment the point was spent, so the radius would already be 4 before any option
 * was picked. It is zero, which is what says the column is honoured.
 *
 * NO SUM TO READ, unlike the four capstone tests above it. Both rows are FLAT
 * modifiers on a stat nothing else in the tree touches, so the radius is exactly
 * what the rows grant and there is no bucket to subtract a baseline from.
 */
bool FCataclysmPassiveReprisalWaveOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using Combat = UCataclysmCombatAttributeSet;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable)
		|| !TestNotNull(TEXT("the node table loads"), NodeTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_capstone_25"));

	// WHAT THE ROWS ARE AUTHORED AS, checked before anything is spent. TWO rows,
	// both on the retaliation radius: the four metres, and one more for every 25
	// Fervour held.
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	TArray<const FCataclysmPassiveEffectRow*> Mine;
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		if (Row->Option == 2)
		{
			Mine.Add(Row);
		}
	}
	if (!TestEqual(TEXT("Reprisal Wave grants two rows"), Mine.Num(), 2))
	{
		return false;
	}
	const FCataclysmPassiveEffectRow* Four = nullptr;
	const FCataclysmPassiveEffectRow* Further = nullptr;
	for (const FCataclysmPassiveEffectRow* Row : Mine)
	{
		TestEqual(TEXT("each is the retaliation radius"), Row->Stat,
				  FString(UCataclysmRetaliation::RadiusMetresStat));
		TestEqual(TEXT("as a flat amount"), Row->ValueKind, FString(TEXT("flat")));
		if (Row->Scale.IsEmpty())
		{
			Four = Row;
		}
		else
		{
			Further = Row;
		}
	}
	if (!TestNotNull(TEXT("one row is plain"), Four)
		|| !TestNotNull(TEXT("and one is scaled"), Further))
	{
		return false;
	}

	// FOUR, WHICH IS THE NUMBER IN THE NODE'S OWN SENTENCE. The sheet carries
	// metres rather than the centimetres Unreal measures in, so that
	// `test_every_value_appears_in_the_nodes_own_description` can tie the two
	// together. The one conversion is in `UCataclysmRetaliation`.
	TestEqual(TEXT("of four metres"), Four->ValuePerPoint, 4.0f);
	TestEqual(TEXT("and one metre more"), Further->ValuePerPoint, 1.0f);
	TestEqual(TEXT("for every"), Further->Scale, FString(TEXT("class_resource_held")));
	TestEqual(TEXT("25 Fervour held"), Further->ScaleStep, 25.0f);

	FCataclysmPassiveAllocation Allocation;
	int32 Filled = 0;
	const int32 Threshold = FillTreeToOpen(NodeTable, Node, Allocation, Filled);
	if (!TestTrue(TEXT("the capstone states a threshold"), Threshold > 0)
		|| !TestEqual(*FString::Printf(
			   TEXT("the tree can hold the %d points it opens at"), Threshold),
			   Filled, Threshold))
	{
		return false;
	}
	Allocation.Add(Node, 1);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	// THE POINT IS SPENT AND NO OPTION IS CHOSEN, so nothing of the three has
	// been granted. See the note above: this is what says the `Option` column is
	// read at all.
	TestEqual(TEXT("with the point spent and no option chosen, retaliation "
				   "still reaches only whatever hit the character"),
			  UCataclysmRetaliation::RadiusMetresFor(AbilitySystem), 0.0f,
			  0.001f);

	FString Refusal;
	if (!TestTrue(TEXT("the second option can be chosen"),
				  State->ChoosePassiveOption(Node, 2, Refusal)))
	{
		AddError(FString::Printf(TEXT("Refused: %s"), *Refusal));
		return false;
	}
	Equipment->RefreshAttributes(AbilitySystem);

	// AND THE GAME'S OWN READER ANSWERS WITH THE FOUR, which is the half that
	// says the row is not merely sitting in the pipeline's bookkeeping. It asks
	// for the stat rather than reading the attribute, so this covers the route
	// the retaliation code really takes. On an empty pool the second row adds
	// nothing.
	const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
	AbilitySystem->SetNumericAttributeBase(Pool, 0.0f);
	TestEqual(TEXT("and now it reaches four metres on an empty pool"),
			  UCataclysmRetaliation::RadiusMetresFor(AbilitySystem), 4.0f,
			  0.001f);

	// AND A METRE FURTHER FOR EVERY 25 FERVOUR: 8 metres at 100.
	AbilitySystem->SetNumericAttributeBase(Pool, 100.0f);
	TestEqual(TEXT("and eight metres at 100 Fervour"),
			  UCataclysmRetaliation::RadiusMetresFor(AbilitySystem), 8.0f,
			  0.001f);

	// AND THE ATTRIBUTE HOLDS ONLY THE PLAIN ROW'S FOUR, because a scaled row is
	// never folded in: it would be stale the moment the pool moved. That is why
	// the reader has to ask rather than read.
	TestEqual(TEXT("and the attribute holds the four alone, the scaled row being asked for"),
			  AbilitySystem->GetNumericAttribute(
				  Combat::GetRetaliationRadiusMetresAttribute()),
			  4.0f, 0.001f);

	// AND THE OPTION THE PLAYER DID NOT PICK GRANTED NOTHING. Feeding Wound
	// belongs to a different capstone, so the flag it sets is the cleanest thing
	// to read here: it stays off.
	TestFalse(TEXT("and retaliation still does not leech"),
			  UCataclysmRetaliation::LeechesFor(AbilitySystem));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveFeedingWoundOnARealCharacterTest,
	"Cataclysm.Passives.FeedingWoundLetsRetaliationLeechOnARealCharacter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Second Vow's second option on a real character. Issue #1048.
 *
 * "Your life leech applies to your retaliation damage as well as to your
 * attacks, and your Life Leech is increased by 1% for every 2 Fervour you hold."
 *
 * THE SECOND CLAUSE IS THE TREE REWORK THE PROJECT OWNER APPROVED ON 2026-11-24,
 * which gives column B of the vows a scaling with the Fervour held: an
 * `increased` life leech row scaled by `class_resource_held` in steps of 2, so
 * +50% at a full 100.
 *
 * THE FIRST OPTION OF THAT CAPSTONE TO BE AUTHORED AT ALL, so this is what takes
 * `Masochist_capstone_50` out of the list of Masochist nodes that do nothing.
 *
 * A FLAG WITH NO NUMBER IN ITS SENTENCE, which is why `VALUE_IN_WORDS` in
 * `tools/tests/test_passive_effects_match_the_node_text.py` carries the words
 * that stand in for the 1. How much is leeched is not stated here because it is
 * stated elsewhere: it is whatever life leech the character already has.
 *
 * WHAT THIS CHECKS AND WHAT IT DOES NOT. It checks that the authored row reaches
 * a real character and that the game's own reader answers with it. What the flag
 * then does to a real payment is checked where there is something to retaliate
 * against, in
 * `Cataclysm.Retaliation.LifeLeechReachesItOnlyForACharacterThatBoughtThat`.
 */
bool FCataclysmPassiveFeedingWoundOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using Combat = UCataclysmCombatAttributeSet;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable)
		|| !TestNotNull(TEXT("the node table loads"), NodeTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_capstone_50"));

	// THE OPTION IS FILTERED FOR BEFORE THE ROWS ARE COUNTED, though only one of
	// this capstone's three options is authored today and the filter therefore
	// removes nothing. It is here because the Stigmatic test above did not have
	// it and broke the moment a second option of ITS capstone was authored, on a
	// node it does not test.
	const TArray<const FCataclysmPassiveEffectRow*> Everything =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	TArray<const FCataclysmPassiveEffectRow*> Effects;
	for (const FCataclysmPassiveEffectRow* Row : Everything)
	{
		if (Row->Option == 2)
		{
			Effects.Add(Row);
		}
	}
	if (!TestEqual(TEXT("Feeding Wound grants two rows"), Effects.Num(), 2))
	{
		return false;
	}
	const FCataclysmPassiveEffectRow* Flag = nullptr;
	const FCataclysmPassiveEffectRow* PerFervour = nullptr;
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		if (Row->Stat == FString(UCataclysmRetaliation::LeechesStat))
		{
			Flag = Row;
		}
		else if (Row->Stat == FString(TEXT("life_leech")))
		{
			PerFervour = Row;
		}
	}
	if (!TestNotNull(TEXT("one is the retaliation leech flag"), Flag)
		|| !TestNotNull(TEXT("and one is life leech"), PerFervour))
	{
		return false;
	}
	TestEqual(TEXT("the flag is a flat amount"), Flag->ValueKind, FString(TEXT("flat")));

	// ONE, MEANING ON. There is no magnitude to write: the first clause says
	// where the character's life leech now applies, not how much of it there is.
	TestEqual(TEXT("of one, which means on"), Flag->ValuePerPoint, 1.0f);

	TestEqual(TEXT("the second clause increases life leech"), PerFervour->ValueKind,
			  FString(TEXT("increased")));
	TestEqual(TEXT("by one percent a step"), PerFervour->ValuePerPoint, 1.0f);
	TestEqual(TEXT("for every"), PerFervour->Scale, FString(TEXT("class_resource_held")));
	TestEqual(TEXT("2 Fervour held"), PerFervour->ScaleStep, 2.0f);

	FCataclysmPassiveAllocation Allocation;
	int32 Filled = 0;
	const int32 Threshold = FillTreeToOpen(NodeTable, Node, Allocation, Filled);
	if (!TestTrue(TEXT("the capstone states a threshold"), Threshold > 0)
		|| !TestEqual(*FString::Printf(
			   TEXT("the tree can hold the %d points it opens at"), Threshold),
			   Filled, Threshold))
	{
		return false;
	}
	Allocation.Add(Node, 1);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	TestFalse(TEXT("with the point spent and no option chosen, retaliation does "
				   "not leech"),
			  UCataclysmRetaliation::LeechesFor(AbilitySystem));

	FString Refusal;
	if (!TestTrue(TEXT("the second option can be chosen"),
				  State->ChoosePassiveOption(Node, 2, Refusal)))
	{
		AddError(FString::Printf(TEXT("Refused: %s"), *Refusal));
		return false;
	}
	Equipment->RefreshAttributes(AbilitySystem);

	TestTrue(TEXT("and now it does"),
			 UCataclysmRetaliation::LeechesFor(AbilitySystem));
	TestEqual(TEXT("and the attribute holds the flag, the row carrying no "
				   "condition"),
			  AbilitySystem->GetNumericAttribute(
				  Combat::GetRetaliationLeechesAttribute()),
			  1.0f, 0.001f);

	// AND THE SECOND CLAUSE: 50 points of increased life leech at 100 Fervour, 25
	// at 50, none on an empty pool. Read as the additive sum, against the empty
	// pool, so whatever else the filled tree put on the stat is subtracted.
	const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
	AbilitySystem->SetNumericAttributeBase(Pool, 0.0f);
	const float Empty = IncreasesOn(AbilitySystem, TEXT("life_leech"));
	AbilitySystem->SetNumericAttributeBase(Pool, 50.0f);
	TestEqual(TEXT("50 Fervour held adds 25 points of increased life leech"),
			  IncreasesOn(AbilitySystem, TEXT("life_leech")) - Empty, 25.0f, 0.01f);
	AbilitySystem->SetNumericAttributeBase(Pool, 100.0f);
	TestEqual(TEXT("and 100 adds 50"),
			  IncreasesOn(AbilitySystem, TEXT("life_leech")) - Empty, 50.0f, 0.01f);

	// HOW MUCH LIFE LEECH THE CHARACTER HAS IS DELIBERATELY NOT ASSERTED HERE,
	// and an earlier draft of this test did assert it had some. That was wrong:
	// the Masochist's class line grants none, and filling the tree to fifty
	// points does not happen to spend a point on either of the two nodes that
	// increase it, so the figure is zero and the assertion failed. It was a
	// guess about what `FillTreeToOpen` spends rather than a statement about the
	// option, which is the same trap as reading a stat's baseline after filling
	// a tree and assuming it is the normal value.
	//
	// WHAT THE FLAG IS WORTH WITH REAL LEECH IS CHECKED WHERE THERE IS SOMETHING
	// TO RETALIATE AGAINST, in
	// `Cataclysm.Retaliation.LifeLeechReachesItOnlyForACharacterThatBoughtThat`,
	// which sets the leech itself and reads the payment.

	// AND THE OTHER CAPSTONE'S OPTION WAS NOT GRANTED WITH IT. Reaching fifty
	// points opens The First Vow as well, and Reprisal Wave is its second
	// option; choosing option two here must not choose option two there.
	TestEqual(TEXT("and retaliation still reaches only whatever hit the "
				   "character"),
			  UCataclysmRetaliation::RadiusMetresFor(AbilitySystem), 0.0f,
			  0.001f);

	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveUnstableAuraOnARealCharacterTest,
	"Cataclysm.Passives.UnstableAuraReleasesANovaOnARealCharacter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Unstable Aura on a real character. Issue #1050.
 *
 * "While you are at or below 50% health, you release a nova every 3 seconds
 * dealing 10% of your weapon damage per point to enemies within 6 metres."
 *
 * REWORKED BY THE PROJECT OWNER'S APPROVAL OF 2026-11-24. It read "While at or
 * below 10% health, you release a nova every 5 seconds dealing damage equal to
 * 1% of your missing health per point", and its row was
 * `nova_damage_of_missing_health`. The row is now `nova_damage_of_weapon_damage`,
 * a flat 10 a point under `health_at_or_below` 50.
 *
 * IT IS A BASIC NODE AND NOT A CAPSTONE, so there is no threshold to fill to and
 * no option to choose. Eight points are spent on it directly.
 *
 * WHAT IS READ IS WHAT ONE NOVA IS WORTH, not an entry in the pipeline's
 * bookkeeping. `UCataclysmNova::Step` is the function the per-character timer
 * really calls, and it asks for the stat, so this covers the route the game
 * itself takes. The interval and the reach are `Cataclysm.UnstableAura.*`.
 */
bool FCataclysmPassiveUnstableAuraOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using Vital = UCataclysmVitalAttributeSet;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_basic_ll_b2"));

	// WHAT THE ROW IS AUTHORED AS, checked before anything is spent. ONE row:
	// the per-point share is the only magnitude the sheet carries, because the
	// 3 seconds and the 6 metres are constants of the mechanic on
	// `UCataclysmNova`, the way The Breaking Point's are.
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	if (!TestEqual(TEXT("Unstable Aura grants one row"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and it is the weapon damage nova stat"), Effects[0]->Stat,
			  FString(UCataclysmNova::WeaponDamageStat));
	TestEqual(TEXT("as a flat amount"), Effects[0]->ValueKind,
			  FString(TEXT("flat")));
	TestEqual(TEXT("of ten per cent a point"), Effects[0]->ValuePerPoint, 10.0f);
	TestEqual(TEXT("only at or below half health"), Effects[0]->Condition,
			  FString(TEXT("health_at_or_below")));
	TestEqual(TEXT("which is fifty"), Effects[0]->ConditionValue, 50.0f);

	// EIGHT POINTS, WHICH IS THE WHOLE NODE.
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 8);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	const float MaxHealth =
		AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute());
	const float WeaponDamage = UCataclysmSkillEffects::WeaponDamageOf(AbilitySystem);
	if (!TestTrue(*FString::Printf(TEXT("the character has health (%.1f) and weapon damage (%.1f)"),
								   MaxHealth, WeaponDamage),
				  MaxHealth > 0.0f && WeaponDamage > 0.0f))
	{
		return false;
	}

	// ABOVE HALF HEALTH IT RELEASES NOTHING, asserted first so the reading below
	// is evidence of the node rather than of anything else on the step.
	AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
										   MaxHealth * 0.6f);
	TestEqual(TEXT("a character at three fifths of its health releases no nova"),
			  UCataclysmNova::Step(Character), 0.0f, 0.001f);

	// AND AT TWO FIFTHS IT DOES: eight points are 80% of its weapon damage.
	AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
										   MaxHealth * 0.4f);
	TestEqual(TEXT("and one at two fifths releases 80% of its weapon damage"),
			  UCataclysmNova::Step(Character), WeaponDamage * 0.8f,
			  WeaponDamage * 0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveTheLastDropOnARealCharacterTest,
	"Cataclysm.Passives.TheLastDropSuppressesCostsAndPaysPerCastOnARealCharacter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Final Vow's first option on a real character. Issue #1051.
 *
 * "While below 20% health your skills cost no health, and every skill you cast
 * grants 10 Fervour."
 *
 * BOTH CLAUSES ARE UNDER THE ONE CONDITION, which is a reading rather than
 * something the sentence settles outright. The Edge in the same tree has exactly
 * this shape -- "While at or below 20% health you take 25% less damage and your
 * Fervour does not decrease" -- and both of its clauses are under its condition.
 * `docs/DECISIONS.md` carries the reasoning.
 *
 * THE CONDITION IS THE FIRST STRICTLY-BELOW HEALTH THRESHOLD IN THE GAME. Every
 * other health threshold in all six trees is worded "at or below" and takes
 * `health_at_or_below`. The boundary itself is checked in
 * `Cataclysm.StatPipeline.BelowAndAtOrBelowDifferAtExactlyTheThreshold`; what
 * this test adds is that the row reaches a real character and that the game's
 * own readers answer with it.
 */
bool FCataclysmPassiveTheLastDropOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using Resource = UCataclysmClassResourceAttributeSet;
	using Vital = UCataclysmVitalAttributeSet;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable)
		|| !TestNotNull(TEXT("the node table loads"), NodeTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_capstone_200"));

	// WHAT THE ROWS ARE AUTHORED AS. Two, one per clause, and both carry the
	// same condition.
	const TArray<const FCataclysmPassiveEffectRow*> Everything =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	TArray<const FCataclysmPassiveEffectRow*> Mine;
	for (const FCataclysmPassiveEffectRow* Row : Everything)
	{
		if (Row->Option == 1)
		{
			Mine.Add(Row);
		}
	}
	if (!TestEqual(TEXT("The Last Drop grants two rows"), Mine.Num(), 2))
	{
		return false;
	}

	bool bHasSuppression = false;
	bool bHasFervour = false;
	for (const FCataclysmPassiveEffectRow* Row : Mine)
	{
		TestEqual(*FString::Printf(TEXT("%s is a flat amount"), *Row->Stat),
				  Row->ValueKind, FString(TEXT("flat")));
		TestEqual(*FString::Printf(TEXT("%s is strictly below a threshold"),
								   *Row->Stat),
				  Row->Condition, FString(TEXT("health_below")));
		TestEqual(*FString::Printf(TEXT("%s uses a fifth of health"), *Row->Stat),
				  Row->ConditionValue, 20.0f);

		if (Row->Stat == FString(UCataclysmSkillTemplate::HealthCostSuppressedStat))
		{
			bHasSuppression = true;
			TestEqual(TEXT("the flag is a one, meaning on"), Row->ValuePerPoint,
					  1.0f);
		}
		else if (Row->Stat == FString(UCataclysmFervour::PerCastStat))
		{
			bHasFervour = true;
			TestEqual(TEXT("and the cast grants ten"), Row->ValuePerPoint, 10.0f);
		}
	}
	TestTrue(TEXT("one row suppresses the health cost"), bHasSuppression);
	TestTrue(TEXT("and one grants Fervour per cast"), bHasFervour);

	FCataclysmPassiveAllocation Allocation;
	int32 Filled = 0;
	const int32 Threshold = FillTreeToOpen(NodeTable, Node, Allocation, Filled);
	if (!TestTrue(TEXT("the capstone states a threshold"), Threshold > 0)
		|| !TestEqual(*FString::Printf(
			   TEXT("the tree can hold the %d points it opens at"), Threshold),
			   Filled, Threshold))
	{
		return false;
	}
	Allocation.Add(Node, 1);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	const float MaxHealth =
		AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute());
	if (!TestTrue(*FString::Printf(TEXT("the character has health (%.1f)"),
								   MaxHealth), MaxHealth > 0.0f))
	{
		return false;
	}

	// HURT WELL BELOW THE THRESHOLD BEFORE THE CHOICE IS MADE, so that the
	// readings below differ because of the OPTION and not because of where
	// health is standing.
	AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
										   MaxHealth * 0.1f);

	TestFalse(TEXT("with the point spent and no option chosen, skills still "
				   "cost health"),
			  UCataclysmSkillTemplate::HealthCostIsSuppressed(AbilitySystem));
	TestEqual(TEXT("and a cast grants no Fervour"),
			  UCataclysmFervour::GainForCast(AbilitySystem), 0.0f, 0.001f);

	FString Refusal;
	if (!TestTrue(TEXT("the first option can be chosen"),
				  State->ChoosePassiveOption(Node, 1, Refusal)))
	{
		AddError(FString::Printf(TEXT("Refused: %s"), *Refusal));
		return false;
	}
	Equipment->RefreshAttributes(AbilitySystem);

	// AND NOW BOTH CLAUSES HOLD.
	TestTrue(TEXT("and now its skills cost no health"),
			 UCataclysmSkillTemplate::HealthCostIsSuppressed(AbilitySystem));

	// EMPTIED FIRST, because filling the tree to two hundred points spends
	// points in nodes that generate Fervour and the bar may already hold some.
	AbilitySystem->SetNumericAttributeBase(
		Resource::GetClassResourceAttribute(), 0.0f);
	TestEqual(TEXT("and a cast grants ten Fervour"),
			  UCataclysmFervour::GainForCast(AbilitySystem), 10.0f, 0.01f);

	// AND BOTH STOP AT THE THRESHOLD. Health back above a fifth and neither
	// clause applies, which is what says the condition is read at the moment of
	// the call rather than folded in once when the tree was applied.
	AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
										   MaxHealth * 0.5f);
	TestFalse(TEXT("at half health its skills cost health again"),
			  UCataclysmSkillTemplate::HealthCostIsSuppressed(AbilitySystem));
	TestEqual(TEXT("and a cast grants nothing there"),
			  UCataclysmFervour::GainForCast(AbilitySystem), 0.0f, 0.001f);

	// AND THE OPTIONS THE PLAYER DID NOT PICK GRANTED NOTHING. Vessel Unbroken
	// is the third option of this same capstone and suppresses damage over time;
	// a build ignoring the `Option` column would have set that flag here too.
	AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
										   MaxHealth * 0.1f);
	TestEqual(TEXT("and the third option was not chosen, so damage over time "
				   "still hurts"),
			  AbilitySystem->GetNumericAttribute(
				  UCataclysmCombatAttributeSet::GetDebuffDamageSuppressedAttribute()),
			  0.0f, 0.001f);

	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveSymphonyOfPainOnARealCharacterTest,
	"Cataclysm.Passives.SymphonyOfPainLengthensDebuffsAndSoftensThemOnARealCharacter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Symphony of Pain on a real character. Issue #1033.
 *
 * "Debuffs on you last 5% longer per point, and the damage they deal you is
 * reduced by 2% per point."
 *
 * 5% AND 2% SINCE THE TREE REWORK THE PROJECT OWNER APPROVED ON 2026-11-24; they
 * were 2% and 1%, and the second clause now names the damage, which is the
 * owner's reading of 2026-08-28 written into the sentence.
 *
 * WHAT "THEIR EFFECT" MEANS WAS A READING AND THE PROJECT OWNER SETTLED IT on
 * 2026-08-28: it means the DAMAGE a lasting harmful effect deals. Reading it as
 * everything such an effect does would shorten its duration and contradict the
 * first half of the same sentence. The owner accepted the consequence, which is
 * that a stun is a pure downside for this node: a character with all eight
 * points is stunned 40% longer and gets nothing back for it.
 *
 * IT WAS ON THE BLOCKED LIST UNTIL THAT ANSWER, and it needed a stat that did
 * not exist: how long a lasting harmful effect applied TO this character runs.
 * Vessel of Plagues below needs the same one.
 *
 * A BASIC NODE, so unlike the capstone tests above there is no threshold to fill
 * to and no option to choose. Eight points are spent on it directly.
 */
bool FCataclysmPassiveSymphonyOfPainOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using Combat = UCataclysmCombatAttributeSet;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_basic_fl_a2"));

	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	if (!TestEqual(TEXT("Symphony of Pain grants two rows"), Effects.Num(), 2))
	{
		return false;
	}

	bool bHasDuration = false;
	bool bHasSoftening = false;
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		TestEqual(*FString::Printf(TEXT("%s joins the additive sum"), *Row->Stat),
				  Row->ValueKind, FString(TEXT("increased")));
		TestTrue(*FString::Printf(TEXT("%s carries no condition"), *Row->Stat),
				 Row->Condition.IsEmpty());

		if (Row->Stat == FString(UCataclysmDebuffs::DurationStat))
		{
			bHasDuration = true;
			TestEqual(TEXT("five per cent longer a point"), Row->ValuePerPoint,
					  5.0f);
		}
		else if (Row->Stat
				 == FString(UCataclysmDamageCalculation::DamageOverTimeTakenStat))
		{
			bHasSoftening = true;
			TestEqual(TEXT("and two per cent less damage a point"),
					  Row->ValuePerPoint, -2.0f);
		}
	}
	TestTrue(TEXT("one row lengthens the effect"), bHasDuration);
	TestTrue(TEXT("and one softens its damage"), bHasSoftening);

	// READ BEFORE ANYTHING IS SPENT. Nothing else in the tree touches either
	// stat, so both start where the engine put them, but the readings are taken
	// rather than assumed: a bucket is a SUM and assuming a clean baseline has
	// cost three build cycles on this project before.
	const float LengthBefore = IncreasesOn(AbilitySystem,
										   UCataclysmDebuffs::DurationStat);
	const float SofteningBefore = IncreasesOn(
		AbilitySystem, UCataclysmDamageCalculation::DamageOverTimeTakenStat);

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 8);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	// EIGHT POINTS AT FIVE PER CENT IS FORTY POINTS OF INCREASE, and two per
	// cent a point the other way is sixteen off the damage.
	TestEqual(TEXT("eight points add forty points of increased duration"),
			  IncreasesOn(AbilitySystem, UCataclysmDebuffs::DurationStat)
				  - LengthBefore, 40.0f, 0.01f);
	TestEqual(TEXT("and take sixteen points off the damage over time taken"),
			  IncreasesOn(AbilitySystem,
						  UCataclysmDamageCalculation::DamageOverTimeTakenStat)
				  - SofteningBefore, -16.0f, 0.01f);

	// AND THE GAME'S OWN READER ANSWERS WITH IT, which is the half that says the
	// rows are not merely sitting in the pipeline's bookkeeping. Neither row
	// carries a condition, so both are folded into their attributes and a ten
	// second effect really runs for 14.
	TestEqual(TEXT("and a ten second effect on this character runs for 14"),
			  UCataclysmDebuffs::DurationOn(AbilitySystem, 10.0f), 14.0f, 0.01f);
	TestEqual(TEXT("and the attribute holds it, the row carrying no condition"),
			  AbilitySystem->GetNumericAttribute(
				  Combat::GetDebuffDurationTakenAttribute()),
			  140.0f, 0.01f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveVesselOfPlaguesOnARealCharacterTest,
	"Cataclysm.Passives.VesselOfPlaguesLengthensDebuffsAndCountsEachTwiceOnARealCharacter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Vessel of Plagues on a real character. Issue #1033.
 *
 * "Debuffs on you last 50% longer, and each debuff on you counts twice for
 * everything that counts the debuffs on you."
 *
 * REWORKED BY THE PROJECT OWNER'S APPROVAL OF 2026-11-24, and this test was
 * `VesselOfPlaguesLengthensDebuffsAndWorsensThemOnARealCharacter`. The second
 * half read "debuffs on you deal 50% more damage to you", a drawback, and the
 * owner's rule of that day makes keystones upgrades by default. The new half is
 * `debuffs_carried_count_twice`, a flat 1, read where the pipeline's count of
 * debuffs carried is built; `Cataclysm.VesselOfPlagues.*` measures what it does
 * to the nodes that count.
 *
 * THE FIRST HALF WAS REWORDED ON 2026-08-28 AND THIS IS WHY. It read "You can
 * carry twice as many unique debuffs", and nothing in the game limits how many
 * DIFFERENT harmful effects a character may carry. The project owner decided the
 * number is deliberately unlimited and chose the duration instead.
 */
bool FCataclysmPassiveVesselOfPlaguesOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using Combat = UCataclysmCombatAttributeSet;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_keystone_fl_kA"));

	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	if (!TestEqual(TEXT("Vessel of Plagues grants two rows"), Effects.Num(), 2))
	{
		return false;
	}

	bool bHasDuration = false;
	bool bHasCountTwice = false;
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		if (Row->Stat == FString(UCataclysmDebuffs::DurationStat))
		{
			bHasDuration = true;
			TestEqual(TEXT("the length is fifty"), Row->ValuePerPoint, 50.0f);
			TestEqual(TEXT("and joins the additive sum"), Row->ValueKind,
					  FString(TEXT("increased")));
		}
		else if (Row->Stat == FString(UCataclysmDebuffs::CountTwiceStat))
		{
			bHasCountTwice = true;
			TestEqual(TEXT("the switch is flat"), Row->ValueKind, FString(TEXT("flat")));
			TestEqual(TEXT("of one, meaning on"), Row->ValuePerPoint, 1.0f);
		}
	}
	TestTrue(TEXT("one row lengthens the effect"), bHasDuration);
	TestTrue(TEXT("and one counts each debuff twice"), bHasCountTwice);

	const float LengthBefore = IncreasesOn(AbilitySystem,
										   UCataclysmDebuffs::DurationStat);
	const float WorseningBefore = MoreMultiplierOn(
		AbilitySystem, UCataclysmDamageCalculation::DamageOverTimeTakenStat);

	// ONE DEBUFF CARRIED, so the count has something to double.
	if (!TestTrue(TEXT("set-up: a bleed is put on the character"),
				  UCataclysmSkillEffects::ApplyTagForDuration(
					  Character, Character, UCataclysmDebuffs::BleedTag(), 30.0f)))
	{
		return false;
	}
	TestEqual(TEXT("before the point the nodes count one"),
			  UCataclysmDebuffs::CountCarriedOn(AbilitySystem), 1);

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	TestEqual(TEXT("one point adds fifty points of increased duration"),
			  IncreasesOn(AbilitySystem, UCataclysmDebuffs::DurationStat)
				  - LengthBefore, 50.0f, 0.01f);

	// AND THE COUNT DOUBLES, while the plain count of distinct debuffs does not.
	TestEqual(TEXT("and the nodes count the one bleed twice"),
			  UCataclysmDebuffs::CountCarriedOn(AbilitySystem), 2);
	TestEqual(TEXT("while it is still one distinct debuff"),
			  UCataclysmDebuffs::CountOn(AbilitySystem), 1);

	// AND THE OLD DRAWBACK IS GONE: what a debuff deals to this character is not
	// multiplied.
	TestEqual(TEXT("and the damage debuffs deal is not worsened any more"),
			  MoreMultiplierOn(AbilitySystem,
							   UCataclysmDamageCalculation::DamageOverTimeTakenStat),
			  WorseningBefore, 0.001f);

	// AND THE GAME'S OWN READER ANSWERS WITH THE LENGTH, which is the half that
	// says the row is not merely present in the pipeline's bookkeeping.
	TestEqual(TEXT("and a ten second effect on this character runs for fifteen"),
			  UCataclysmDebuffs::DurationOn(AbilitySystem, 10.0f), 15.0f, 0.01f);
	TestEqual(TEXT("and the attribute holds it, the row carrying no condition"),
			  AbilitySystem->GetNumericAttribute(
				  Combat::GetDebuffDurationTakenAttribute()),
			  150.0f, 0.01f);

	return true;
}

// ---------------------------------------------------------------------------
// A spent point reaching the character with nothing else touched
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveSpendingRefreshesTheStatLineTest,
	"Cataclysm.Passives.SpendingAPointRaisesMaximumHealthWithNothingElseTouched",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Spending a passive point has to reach the character by itself. Issue #1054.
 *
 * WHAT WENT WRONG. The project owner put points into nodes reading "+1%
 * increased Maximum Health per point" and their health did not move at all. The
 * nodes were authored correctly and the pipeline resolved them correctly.
 * Nothing ever ran the pipeline again. `UCataclysmEquipmentComponent::
 * RefreshAttributes` is the only place a spent passive point becomes a gameplay
 * attribute, and neither the screen nor the console command called it, so a
 * point took effect only by accident -- the next time the player changed a worn
 * item, spent an attribute point, or gained a level.
 *
 * WHY EVERY EARLIER TEST MISSED IT, AND WHY THIS ONE MUST NOT CALL
 * `RefreshAttributes`. Every other test of the tree writes the allocation with
 * `SetPassiveAllocation` and then calls `RefreshAttributes` itself. That is
 * exactly the step the game was missing, so those tests proved the pipeline and
 * never the wiring into it. A single call to `RefreshAttributes` anywhere below
 * would put the defect straight back out of this test's reach.
 *
 * BOTH WAYS A POINT CAN BE SPENT, because they are two call sites sharing one
 * function. `ACataclysmPlayerState::SpendPassivePoint` is what the console
 * command `Cataclysm.SpendPassivePoint` calls and also what
 * `UCataclysmPassiveTreeWidget::SpendInto` calls. The first half below spends
 * through the player state and the second half through the screen, so a fix
 * placed in only one of the two callers fails one half or the other.
 *
 * ONE STAT FROM THE NODE SINCE 2026-11-24. Pain Tolerance granted maximum health
 * AND armour, and this test read both, so that a repair reaching only the stat
 * the owner happened to name would be caught here. The tree rework the project
 * owner approved that day dropped its armour half ("+1% increased Maximum Health
 * per point"), and no node a few points from the Masochist root grants two
 * plain stats now, so the second reading went with it.
 *
 * READ AS A SUM AND NOT AS A MULTIPLIER. The increases bucket adds: ten points
 * worth 1% each do not multiply maximum health by 1.10, they add 10 to whatever
 * sum is already on the stat, and the result is multiplied by
 * (100 + S + 10) / (100 + S). `IncreasesOn` is what reads S.
 */
bool FCataclysmPassiveSpendingRefreshesTheStatLineTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	// THE RAVAGER'S LINE, PINNED, since issue #932 (2026-11-27): with `Cataclysm.PlayerClass` empty, ten points in the
	// Masochist's tree would make the character a Masochist and move the base this test's figures stand on. The class
	// rule is `Cataclysm.ClassLine`'s; this test is about the tree reaching the stat line.
	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	using Vital = UCataclysmVitalAttributeSet;
	using Combat = UCataclysmCombatAttributeSet;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	APlayerController* Controller =
		Cast<APlayerController>(Character->GetController());
	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!Controller || !State || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	// THE REAL TABLES, because the whole point is the end-to-end path.
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	// THE ROOT AND THE NODE BEHIND IT. The root holds one point and opens Pain
	// Tolerance, which holds twelve.
	const FName Root(TEXT("Masochist_basic_spine_000"));
	const FName PainTolerance(TEXT("Masochist_basic_spine_001"));

	// WHAT THE SHEET SAYS THAT NODE IS WORTH, READ OUT OF THE REAL TABLE RATHER
	// THAN ASSUMED. Re-authoring Pain Tolerance is how this test would quietly
	// stop measuring anything: change its value per point and the arithmetic
	// below would be wrong while still passing.
	const TArray<const FCataclysmPassiveEffectRow*> Rows =
		UCataclysmPassiveTree::EffectsFor(EffectTable, PainTolerance);
	if (!TestEqual(TEXT("Pain Tolerance has one authored effect"), Rows.Num(), 1))
	{
		return false;
	}
	const float HealthPerPoint = Rows[0]->Stat == TEXT("max_health") ? Rows[0]->ValuePerPoint : 0.0f;
	TestEqual(TEXT("and it is an increase"), Rows[0]->ValueKind, FString(TEXT("increased")));
	if (!TestTrue(TEXT("it is maximum health"), HealthPerPoint > 0.0f))
	{
		return false;
	}

	const float HealthBefore =
		AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute());
	const float HealthSumBefore = IncreasesOn(AbilitySystem, TEXT("max_health"));

	// THE CHARACTER IS STANDING ON A REAL STAT LINE BEFORE ANYTHING IS SPENT.
	// `UCataclysmVitalAttributeSet`'s constructor writes a placeholder 100, and
	// a test that began from the placeholder would be measuring an unpossessed
	// character rather than the game.
	if (!TestTrue(*FString::Printf(
					  TEXT("maximum health is off the class line, not the "
						   "placeholder 100: %.1f"), HealthBefore),
				  HealthBefore > 100.0f))
	{
		return false;
	}

	// ---------------------------------------------------------------------
	// Spending through the player state, which is what the console command does
	// ---------------------------------------------------------------------

	FString Reason;
	if (!TestTrue(TEXT("the Masochist root takes a point"),
				  State->SpendPassivePoint(Root, Reason)))
	{
		AddError(Reason);
		return false;
	}

	const int32 Points = 10;
	for (int32 Each = 0; Each < Points; ++Each)
	{
		if (!State->SpendPassivePoint(PainTolerance, Reason))
		{
			AddError(FString::Printf(
				TEXT("point %d of %d into Pain Tolerance was refused: %s"),
				Each + 1, Points, *Reason));
			return false;
		}
	}
	TestEqual(TEXT("ten points are on the node"),
			  State->GetPassiveAllocation().PointsIn(PainTolerance), Points);

	// NOTHING ELSE IS TOUCHED FROM HERE ON. No equipment change, no attribute
	// point, no level, and above all no call to `RefreshAttributes`.

	const float HealthAfter =
		AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute());
	const float HealthSumAfter = IncreasesOn(AbilitySystem, TEXT("max_health"));

	// THE HEADLINE, IN THE OWNER'S OWN TERMS: the number on the screen went up.
	TestTrue(*FString::Printf(
				 TEXT("maximum health rose from %.1f to %.1f after ten points "
					  "into a node that says it raises it"),
				 HealthBefore, HealthAfter),
			 HealthAfter > HealthBefore);

	// AND BY THE AMOUNT THE SHEET STATES. Ten points at 1% each add 10 to the
	// sum of increases, whatever that sum already was.
	const float HealthExpectedSum = HealthSumBefore + HealthPerPoint * Points;
	TestEqual(TEXT("the sum of increases on maximum health grew by ten"),
			  HealthSumAfter, HealthExpectedSum, 0.01f);
	TestEqual(TEXT("and the attribute followed that sum"), HealthAfter,
			  HealthBefore * (100.0f + HealthExpectedSum)
				  / (100.0f + HealthSumBefore),
			  FMath::Max(HealthBefore * 0.001f, 0.01f));

	// THE CHARACTER IS NOT HEALED BY SPENDING, WHICH IS THE RULE ALREADY IN
	// FORCE FOR ATTRIBUTE POINTS. `Cataclysm.SpendAttributePoint`'s own comment
	// says putting a point into Vitality "raises maximum health without healing
	// anybody", and a passive point has to behave the same way. The pools are
	// filled when a character arrives in the world and never again.
	TestEqual(TEXT("current health stayed where it was rather than refilling"),
			  AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute()),
			  HealthBefore, FMath::Max(HealthBefore * 0.001f, 0.01f));

	// ---------------------------------------------------------------------
	// And again through the screen, which is the other caller
	// ---------------------------------------------------------------------

	// `NewObject` RATHER THAN `CreateWidget`, for the reason
	// `TheScreenSpendsThroughTheCharacterAndNotIntoItself` gives: a world built
	// by `UWorld::CreateWorld` has no local player, and `CreateWidget` refuses a
	// controller that is not one.
	UCataclysmPassiveTreeWidget* Screen =
		NewObject<UCataclysmPassiveTreeWidget>(Controller);
	if (!TestNotNull(TEXT("the screen was created"), Screen))
	{
		return false;
	}
	Screen->SetPlayerStateForTests(State);
	Screen->ShowTree(TEXT("Masochist"));

	if (!TestTrue(TEXT("the screen puts an eleventh point into Pain Tolerance"),
				  Screen->SpendInto(PainTolerance)))
	{
		AddError(Screen->RefusalText().ToString());
		return false;
	}

	const float HealthAfterScreen =
		AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute());
	const float HealthSumAfterScreen =
		IncreasesOn(AbilitySystem, TEXT("max_health"));

	TestTrue(*FString::Printf(
				 TEXT("maximum health rose again, from %.1f to %.1f, when the "
					  "point was spent on the screen"),
				 HealthAfter, HealthAfterScreen),
			 HealthAfterScreen > HealthAfter);
	TestEqual(TEXT("by one more point's worth"), HealthSumAfterScreen,
			  HealthExpectedSum + HealthPerPoint, 0.01f);

	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassivePossessionAppliesTheTreeTest,
	"Cataclysm.Passives.ACharacterArrivingInTheWorldGetsThePointsItHasAlreadySpent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The other half of issue #1054: points spent before the character exists.
 *
 * WHAT WENT WRONG. `ACataclysmPlayerCharacter::ApplyChosenClassStats` runs from
 * `PossessedBy` and gathered its own modifier map -- the class line and the worn
 * items -- without ever asking the passive tree. It was a second, older copy of
 * the gathering `UCataclysmEquipmentComponent::RefreshAttributes` does, and the
 * tree had only ever been joined into the newer one. A character loading a save
 * with 230 points already spent therefore stood up with none of them applied,
 * and stayed that way until it happened to change a worn item.
 *
 * TWO CHARACTERS IN ONE WORLD, WHICH IS WHAT MAKES THIS MEASURABLE. The figure
 * a character should have depends on its class line and its level, and pinning
 * either here would make this test fail whenever they are tuned. An identical
 * character with an empty tree is the baseline instead, so the only difference
 * between the two readings is the ten points.
 *
 * THE ALLOCATION ARRIVES BEFORE THE PAWN DOES, deliberately. That is the order a
 * save restore takes, and it is the order in which
 * `ACataclysmPlayerState::RefreshCharacterStats` can do nothing at all -- there
 * is no character to write to yet. Possession has to be what applies it.
 *
 * AND NOTHING CALLS `RefreshAttributes`, for the reason
 * `SpendingAPointRaisesMaximumHealthWithNothingElseTouched` gives: it is the
 * step the game was missing, so a test that supplies it proves nothing.
 */
bool FCataclysmPassivePossessionAppliesTheTreeTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	// THE RAVAGER'S LINE, PINNED, since issue #932 (2026-11-27): with `Cataclysm.PlayerClass` empty, ten points in the
	// Masochist's tree would make the character a Masochist and move the base this test's figures stand on. The class
	// rule is `Cataclysm.ClassLine`'s; this test is about the tree reaching the stat line.
	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	using Vital = UCataclysmVitalAttributeSet;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FName Root(TEXT("Masochist_basic_spine_000"));
	const FName PainTolerance(TEXT("Masochist_basic_spine_001"));
	const int32 Points = 10;

	// WHAT THE SHEET SAYS THE NODE IS WORTH, read rather than assumed, so
	// re-authoring Pain Tolerance cannot leave this test asserting an old figure.
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}
	float HealthPerPoint = 0.0f;
	for (const FCataclysmPassiveEffectRow* Row :
		 UCataclysmPassiveTree::EffectsFor(EffectTable, PainTolerance))
	{
		if (Row->Stat == TEXT("max_health"))
		{
			HealthPerPoint = Row->ValuePerPoint;
		}
	}
	if (!TestTrue(TEXT("Pain Tolerance grants maximum health"),
				  HealthPerPoint > 0.0f))
	{
		return false;
	}

	// ONE CHARACTER WITH AN EMPTY TREE AND ONE WITH TEN POINTS IN IT, built the
	// same way in the same world so nothing but the allocation differs.
	//
	// THE CURRENT HEALTH COMES BACK ALONGSIDE THE MAXIMUM, because the last
	// assertion needs the pair from the same character and finding it again
	// afterwards would mean identifying one character by its own reading.
	const auto Possess = [&](const FCataclysmPassiveAllocation* Allocation,
							 float& OutHealth) -> float
	{
		ACataclysmPlayerState* PlayerState =
			World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		ACataclysmPlayerCharacter* Character =
			World->SpawnActor<ACataclysmPlayerCharacter>(
				FVector::ZeroVector, FRotator::ZeroRotator);
		if (!PlayerState || !Controller || !Character)
		{
			AddError(TEXT("A character could not be built."));
			return 0.0f;
		}

		Controller->SetPlayerState(PlayerState);

		// BEFORE POSSESSION. There is no pawn to write to at this moment, so
		// nothing about the allocation can reach an attribute until the line
		// below runs.
		if (Allocation)
		{
			PlayerState->SetPassiveAllocation(*Allocation, TArray<FName>());
		}

		Controller->Possess(Character);

		const UCataclysmAbilitySystemComponent* AbilitySystem =
			PlayerState->GetCataclysmAbilitySystemComponent();
		if (!AbilitySystem)
		{
			return 0.0f;
		}
		OutHealth =
			AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute());
		return AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute());
	};

	float BareHealth = 0.0f;
	const float Bare = Possess(nullptr, BareHealth);

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Root, 1);
	Allocation.Add(PainTolerance, Points);
	float InvestedHealth = 0.0f;
	const float Invested = Possess(&Allocation, InvestedHealth);

	// THE BASELINE IS A REAL STAT LINE. A character still on the placeholder 100
	// its attribute set's constructor writes would make the comparison below
	// meaningless.
	if (!TestTrue(*FString::Printf(
					  TEXT("the bare character stands on its class line, not "
						   "the placeholder 100: %.1f"), Bare),
				  Bare > 100.0f))
	{
		return false;
	}

	TestTrue(*FString::Printf(
				 TEXT("the character that had already spent ten points stood up "
					  "with more health: %.1f against %.1f"),
				 Invested, Bare),
			 Invested > Bare);

	// AND BY EXACTLY WHAT THE SHEET STATES. Neither character has gear, spent
	// attribute points or anything else touching maximum health, so the sum of
	// increases on the bare one is zero and ten points at 1% each make the
	// difference a clean 10%.
	TestEqual(TEXT("and by the ten per cent the node promises"), Invested,
			  Bare * (100.0f + HealthPerPoint * Points) / 100.0f,
			  FMath::Max(Bare * 0.001f, 0.01f));

	// A CHARACTER ARRIVING IN THE WORLD STANDS UP FULL, which is the one case
	// where the pools are filled. This is the half of the change that could go
	// wrong in the other direction: filling the pools on every refresh instead
	// of only at possession would make swapping a helmet a free heal, and
	// `Cataclysm.Equipment` covers that side.
	//
	// AT THE RAISED MAXIMUM AND NOT THE UNRAISED ONE, which is what says the
	// tree was applied before the pools were filled rather than after. Health is
	// clamped to maximum health, so the order is load-bearing.
	TestEqual(TEXT("and it stands up at full health, on its raised maximum"),
			  InvestedHealth, Invested, FMath::Max(Invested * 0.001f, 0.01f));
	TestEqual(TEXT("as does the one with an empty tree, on its own"), BareHealth,
			  Bare, FMath::Max(Bare * 0.001f, 0.01f));

	return true;
}


// ---------------------------------------------------------------------------
// A changed damage type reaching the character with nothing else touched
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveDamageTypeChangeRefreshesTest,
	"Cataclysm.Passives.ChangingOnlyTheDamageTypeReRunsTheStatLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A changed damage type has to reach the character by itself. Issue #1055.
 *
 * WHAT WENT WRONG. A character's damage type decides which passive trees apply
 * to it at all: points in a tree no equipped weapon reaches stay spent and grant
 * nothing, which is the project owner's decision of 2026-08-25.
 * `UCataclysmEquipmentComponent::RefreshAttributes` enforces that by passing
 * `GetChosenDamageType()` to `UCataclysmPassiveTree::AccumulateInto`. Nothing
 * re-ran the stat line when the damage type changed, so a character that
 * reopened the creation screen and changed only its damage type kept the old
 * type's trees applied to its stats while the passive tree screen showed the new
 * type's -- the screen and the character disagreed until something else happened
 * to refresh.
 *
 * WHY CHANGING ONLY THE DAMAGE TYPE IS THE CASE THAT MATTERS. Changing the
 * weapon type hides the defect. `ACataclysmPlayerCharacter::ApplyCreationChoice`
 * puts the newly chosen weapon on, that broadcasts `EquipmentChanged`, and the
 * refresh then happens by accident. `ApplyCreationChoice` returns early when the
 * character already holds a weapon of the chosen type, and its own comment names
 * the case: "a choice that only changed the damage type". So the weapon type is
 * held at Greataxe throughout below and only the damage type moves.
 *
 * THIS TEST MUST NOT CALL `RefreshAttributes`, for the reason
 * `SpendingAPointRaisesMaximumHealthWithNothingElseTouched` gives for issue
 * #1054: that call is exactly the step the game was missing, so making it here
 * would put the defect back out of reach. Nothing below touches equipment, an
 * attribute point or a level either.
 *
 * BOTH WRITERS, BECAUSE THEY ARE TWO FUNCTIONS AND NOT ONE.
 * `ACataclysmPlayerState::ChooseAtCreation` is what the creation screen and the
 * `Cataclysm.ChooseAtCreation` console command call; `SetCreationChoice` is the
 * save-restore path, which takes a record without judging it. A repair placed in
 * only one of them fails one half or the other, so the first change below goes
 * through one and the change back through the other.
 *
 * GREATAXE CARRIES BOTH DEMONIC AND WAR, which is what makes the pair legal in
 * both directions -- the Demonic Greataxe rows and War's Annihilator are both in
 * `game/Data/WeaponSkills.csv`. Demonic reaches the Masochist tree and War does
 * not; War reaches Bulwark, Berserker and Saboteur.
 *
 * READ AS A SUM AND NOT AS A MULTIPLIER, for the reason `IncreasesOn` explains.
 * Ten points worth 1% each add 10 to whatever sum the stat already carries.
 */
bool FCataclysmPassiveDamageTypeChangeRefreshesTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using Vital = UCataclysmVitalAttributeSet;
	using Combat = UCataclysmCombatAttributeSet;

	// THE MASOCHIST CLASS LINE, BECAUSE THE TREE BEING SWITCHED OFF IS THE
	// MASOCHIST'S. Which class a character is decides which base every stat
	// stands on, and an increase on a stat whose base is zero multiplies
	// nothing. Issue #980.
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	// THE REAL TABLES, because the whole point is the end-to-end path.
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("the passive effect table loads"), EffectTable)
		|| !TestNotNull(TEXT("the weapon skill table loads"), Skills)
		|| !TestNotNull(TEXT("the item base table loads"), Bases))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	// WHAT THE SHEET SAYS PAIN TOLERANCE IS WORTH, READ OUT OF THE REAL TABLE.
	// The root holds one point and opens Pain Tolerance, which grants increased
	// maximum health. IT GRANTED INCREASED ARMOUR AS WELL, and this test read
	// both, until the tree rework the project owner approved on 2026-11-24
	// dropped that half.
	const FName Root(TEXT("Masochist_basic_spine_000"));
	const FName PainTolerance(TEXT("Masochist_basic_spine_001"));

	float HealthPerPoint = 0.0f;
	for (const FCataclysmPassiveEffectRow* Row :
		 UCataclysmPassiveTree::EffectsFor(EffectTable, PainTolerance))
	{
		if (Row->Stat == TEXT("max_health"))
		{
			HealthPerPoint = Row->ValuePerPoint;
		}
	}
	if (!TestTrue(TEXT("Pain Tolerance grants increased maximum health"),
				  HealthPerPoint > 0.0f))
	{
		return false;
	}

	// -------------------------------------------------------------------
	// Demonic, with points spent in a tree Demonic reaches
	// -------------------------------------------------------------------

	FString Reason;
	if (!TestTrue(TEXT("a Greataxe carrying Demonic is taken"),
				  State->ChooseAtCreation(Skills, Bases, FName(TEXT("Greataxe")),
										  FName(TEXT("Demonic")), Reason)))
	{
		AddError(Reason);
		return false;
	}

	const float HealthSumBare = IncreasesOn(AbilitySystem, TEXT("max_health"));
	const float HealthBare =
		AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute());

	// A REAL STAT LINE UNDERNEATH, NOT THE PLACEHOLDER.
	// `UCataclysmVitalAttributeSet`'s constructor writes 100, and a test that
	// began from the placeholder would be measuring an unpossessed character.
	if (!TestTrue(*FString::Printf(
					  TEXT("maximum health is off the class line, not the "
						   "placeholder 100: %.1f"), HealthBare),
				  HealthBare > 100.0f))
	{
		return false;
	}

	if (!TestTrue(TEXT("the Masochist root takes a point"),
				  State->SpendPassivePoint(Root, Reason)))
	{
		AddError(Reason);
		return false;
	}

	const int32 Points = 10;
	for (int32 Each = 0; Each < Points; ++Each)
	{
		if (!State->SpendPassivePoint(PainTolerance, Reason))
		{
			AddError(FString::Printf(
				TEXT("point %d of %d into Pain Tolerance was refused: %s"),
				Each + 1, Points, *Reason));
			return false;
		}
	}

	const float HealthSumSpent = IncreasesOn(AbilitySystem, TEXT("max_health"));
	const float HealthSpent =
		AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute());

	// THE POINTS ARE WORTH SOMETHING BEFORE THE DAMAGE TYPE MOVES. Without this
	// the assertions below would compare zero against zero and pass on nothing,
	// which is the shape of a check that cannot fail.
	TestEqual(TEXT("ten points raised the sum of increases on maximum health"),
			  HealthSumSpent, HealthSumBare + HealthPerPoint * Points, 0.01f);
	TestTrue(*FString::Printf(
				 TEXT("and maximum health rose with it, from %.1f to %.1f"),
				 HealthBare, HealthSpent),
			 HealthSpent > HealthBare);

	// -------------------------------------------------------------------
	// War, chosen through `ChooseAtCreation`, with the weapon type unchanged
	// -------------------------------------------------------------------

	if (!TestTrue(TEXT("the same Greataxe carrying War is taken"),
				  State->ChooseAtCreation(Skills, Bases, FName(TEXT("Greataxe")),
										  FName(TEXT("War")), Reason)))
	{
		AddError(Reason);
		return false;
	}
	TestEqual(TEXT("and the weapon type did not move"),
			  State->GetChosenWeaponType(), FName(TEXT("Greataxe")));

	// NOTHING ELSE IS TOUCHED FROM HERE. No equipment change, no attribute
	// point, no level, and above all no call to `RefreshAttributes`.

	const float HealthSumAsWar = IncreasesOn(AbilitySystem, TEXT("max_health"));
	const float HealthAsWar =
		AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute());

	// THE HEADLINE: a tree War cannot reach stops being worth anything, and the
	// character's own stats say so without anything else being touched.
	TestEqual(TEXT("the Masochist tree's increases came off maximum health"),
			  HealthSumAsWar, HealthSumBare, 0.01f);
	TestEqual(TEXT("so maximum health is back where it started"), HealthAsWar,
			  HealthBare, FMath::Max(HealthBare * 0.001f, 0.01f));

	// AND THE POINTS ARE STILL SPENT. Dormant is not refunded, which is the
	// other half of the 2026-08-25 decision.
	TestEqual(TEXT("the eleven points are still spent"),
			  State->GetPassiveAllocation().Total(), Points + 1);
	TestEqual(TEXT("including the ten in the tree that now grants nothing"),
			  State->GetPassiveAllocation().PointsIn(PainTolerance), Points);

	// -------------------------------------------------------------------
	// And back to Demonic through `SetCreationChoice`, the other writer
	// -------------------------------------------------------------------

	// A LOADED RECORD RATHER THAN A CHOICE, which is the save-restore path and a
	// separate function. A repair placed only in `ChooseAtCreation` fails here.
	State->SetCreationChoice(FName(TEXT("Greataxe")), FName(TEXT("Demonic")));

	const float HealthSumBack = IncreasesOn(AbilitySystem, TEXT("max_health"));
	const float HealthBack =
		AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute());

	TestEqual(TEXT("loading Demonic back puts the tree's increases back on"),
			  HealthSumBack, HealthSumSpent, 0.01f);
	TestEqual(TEXT("and maximum health with them"), HealthBack, HealthSpent,
			  FMath::Max(HealthSpent * 0.001f, 0.01f));

	return true;
}


// ---------------------------------------------------------------------------
// A capstone that has opened and is waiting to be decided
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveAwaitsAChoiceTest,
	"Cataclysm.Passives.ACapstoneThatHasOpenedAndIsUndecidedSaysSo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `UCataclysmPassiveTree::AwaitsAnOptionChoice`. Issue #1064.
 *
 * WHY THE QUESTION EXISTS AT ALL. A capstone at its threshold with no option
 * taken cannot take a point -- `RefusalForSpending` says so -- and until this
 * issue every place that decided what a player may do asked only that. The
 * passive tree screen therefore drew a capstone that had just opened exactly
 * like one whose tier had not been reached, and the console command that lists
 * what is open left it out. The project owner spent thirty points, crossed the
 * first capstone's threshold of twenty-five, and nothing told them a decision
 * was waiting.
 *
 * THE REAL TABLE, because the answer depends on authored thresholds and on
 * whether a capstone names any options, and both are data.
 */
bool FCataclysmPassiveAwaitsAChoiceTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Capstone(TEXT("Masochist_capstone_25"));
	const FName Ordinary(TEXT("Masochist_basic_spine_001"));

	FCataclysmPassiveAllocation Allocation;

	// NOTHING SPENT, SO THE TIER IS NOT REACHED.
	TestFalse(TEXT("a capstone below its threshold is not waiting on anything"),
		UCataclysmPassiveTree::AwaitsAnOptionChoice(NodeTable, Allocation,
													Capstone));

	int32 Filled = 0;
	const int32 Threshold =
		FillTreeToOpen(NodeTable, Capstone, Allocation, Filled);
	if (!TestTrue(TEXT("the first Masochist capstone states a threshold"),
				  Threshold > 0)
		|| !TestEqual(TEXT("and the tree was filled to it"), Filled, Threshold))
	{
		return false;
	}

	// THE STATE THE OWNER WAS IN. Twenty-five points spent in the tree, the
	// capstone open, and no decision made.
	TestTrue(TEXT("at its threshold it is waiting on a choice"),
		UCataclysmPassiveTree::AwaitsAnOptionChoice(NodeTable, Allocation,
													Capstone));

	// AND IT STILL CANNOT TAKE A POINT, which is the fact every earlier caller
	// asked about and is why the state was invisible. Both are true at once.
	TestFalse(TEXT("while still refusing a point"),
		UCataclysmPassiveTree::RefusalForSpending(
			NodeTable, UCataclysmPassiveTree::LoadEdgeTable(), Allocation,
			Capstone, /*PointsAvailable=*/230).IsEmpty());

	// ONCE DECIDED THERE IS NOTHING LEFT TO ASK. The choice is permanent.
	FString Reason;
	if (!TestTrue(TEXT("the first option can be taken"),
				  UCataclysmPassiveTree::ChooseOption(NodeTable, Allocation,
													  Capstone, 1, Reason)))
	{
		AddError(Reason);
		return false;
	}
	TestFalse(TEXT("a decided capstone is no longer waiting"),
		UCataclysmPassiveTree::AwaitsAnOptionChoice(NodeTable, Allocation,
													Capstone));

	// AN ORDINARY NODE IS NEVER WAITING ON A CHOICE, whatever is spent.
	TestFalse(TEXT("an ordinary node has no options to choose between"),
		UCataclysmPassiveTree::AwaitsAnOptionChoice(NodeTable, Allocation,
													Ordinary));

	// AND NEITHER IS A CAPSTONE THAT NAMES NO OPTIONS. Announcing a decision
	// nobody wrote would send a player looking for three names that do not
	// exist. UNTIL 2026-11-25 THIS READ THE SABOTEUR'S FIRST OATH, which named
	// none (issue #935); its options were written that day and no real capstone
	// names none now, so the hand-made table's `Ravager_empty` stands for one,
	// opened by four points spent in its tree, beside `Ravager_cap` (the
	// control, three options, opened by the same four).
	if (const UDataTable* Made = CataclysmPassiveTest::MakeNodeTable(*this))
	{
		FCataclysmPassiveAllocation Opened;
		Opened.Add(TEXT("Ravager_root"), 1);
		Opened.Add(TEXT("Ravager_mid"), 3);
		TestTrue(TEXT("control: an opened capstone with three options waits for a choice"),
			UCataclysmPassiveTree::AwaitsAnOptionChoice(Made, Opened, TEXT("Ravager_cap")));
		TestFalse(TEXT("a capstone offering no options announces nothing"),
			UCataclysmPassiveTree::AwaitsAnOptionChoice(Made, Opened, TEXT("Ravager_empty")));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveClickOffersTheOptionsTest,
	"Cataclysm.Passives.ClickingAnOpenedCapstoneOffersItsOptionsRatherThanRefusing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * What a click on the passive tree screen means. Issue #1064.
 *
 * WHAT WAS WRONG. `UCataclysmPassiveTreeWidget::HandleNodeClicked` called
 * `SpendInto` and nothing else, so clicking a capstone always tried to spend a
 * point -- which is refused until one of its three options is taken. Nothing on
 * the screen ever called `ChooseOption`, so **no capstone in any tree could be
 * taken from the screen at all**: sixteen nodes, four per tree.
 *
 * WHY NO TEST CAUGHT IT. `HandleNodeClicked` is private and bound to a button by
 * reflection, and no headless test can press a button -- the automation command
 * passes `-nullrhi` and no widget draws. The two existing screen tests call
 * `SpendInto` and `ChooseOption` directly, so neither goes near the decision
 * between them. The decision now lives in `TouchNode`, which is public for
 * exactly that reason, and `HandleNodeClicked` is one line that calls it.
 *
 * THIS TEST MUST NOT CALL `SpendInto` OR `ChooseOption` TO DO THE WORK. Those
 * are the two things the screen was already able to do; what was missing was
 * anything deciding between them. It reads them only to assert what the old
 * behaviour still is.
 */
bool FCataclysmPassiveClickOffersTheOptionsTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	APlayerController* Controller =
		Cast<APlayerController>(Character->GetController());
	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	if (!Controller || !State)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable))
	{
		return false;
	}

	const FName Capstone(TEXT("Masochist_capstone_25"));

	UCataclysmPassiveTreeWidget* Screen =
		NewObject<UCataclysmPassiveTreeWidget>(Controller);
	if (!TestNotNull(TEXT("the screen was created"), Screen))
	{
		return false;
	}
	Screen->SetPlayerStateForTests(State);
	Screen->ShowTree(TEXT("Masochist"));

	// BELOW THE THRESHOLD A CLICK STILL MEANS SPEND, and is refused because the
	// tier has not been reached. Asserted first, so everything below is evidence
	// of the capstone having opened rather than of capstones being special.
	TestFalse(TEXT("clicking a shut capstone spends nothing"),
			  Screen->TouchNode(Capstone));
	TestTrue(TEXT("and the refusal is about its threshold"),
			 Screen->RefusalText().ToString().Contains(TEXT("opens at")));
	TestTrue(TEXT("and no options are being offered"),
			 Screen->GetCapstoneAwaitingAChoice().IsNone());

	// NOW OPEN IT. Twenty-five points elsewhere in the tree, which is the state
	// the project owner reported from.
	FCataclysmPassiveAllocation Allocation;
	int32 Filled = 0;
	const int32 Threshold =
		FillTreeToOpen(NodeTable, Capstone, Allocation, Filled);
	if (!TestTrue(TEXT("the tree was filled to the capstone's threshold"),
				  Threshold > 0 && Filled == Threshold))
	{
		return false;
	}
	State->SetPassiveAllocation(Allocation, TArray<FName>());

	// THE ASSERTION THE WHOLE ISSUE IS ABOUT. A click now offers the choice
	// instead of refusing a spend.
	TestTrue(TEXT("clicking an opened capstone does something"),
			 Screen->TouchNode(Capstone));
	TestEqual(TEXT("and what it did was offer that capstone's options"),
			  Screen->GetCapstoneAwaitingAChoice(), Capstone);
	TestEqual(TEXT("and it spent no point on the way"),
			  State->GetPassiveAllocation().PointsIn(Capstone), 0);

	// A CLICK NEVER COMMITS A CHOICE, because the choice is permanent. Offering
	// them is all it may do.
	TestEqual(TEXT("and committed nothing"),
			  State->GetPassiveAllocation().ChosenOptionIn(Capstone), 0);

	// SPENDING DIRECTLY IS STILL REFUSED, which is the behaviour that was right
	// all along and must not have changed.
	TestFalse(TEXT("spending into it directly is still refused"),
			  Screen->SpendInto(Capstone));
	TestTrue(TEXT("and says a choice comes first"),
			 Screen->RefusalText().ToString().Contains(TEXT("options first")));

	// TAKE ONE, AND TAKING IT IS THE WHOLE ACT. Issue #1075 changed this, and
	// what it changed is worth stating: until 2026-08-28 choosing recorded the
	// decision and nothing else, and the player had to click the capstone a
	// SECOND time to put the point in. Nothing on the screen said so, the
	// capstone granted nothing in the meantime, and the project owner took Water
	// to Blood in play and still had a mana pool.
	if (!TestTrue(TEXT("the first option can be taken"),
				  Screen->ChooseOption(Capstone, 1)))
	{
		AddError(Screen->RefusalText().ToString());
		return false;
	}
	TestFalse(TEXT("nothing is waiting on a choice any more"),
			  UCataclysmPassiveTree::AwaitsAnOptionChoice(
				  NodeTable, State->GetPassiveAllocation(), Capstone));

	TestEqual(TEXT("and the capstone already holds its point"),
			  State->GetPassiveAllocation().PointsIn(Capstone), 1);

	// AND A SECOND CLICK IS REFUSED BECAUSE THERE IS NOTHING LEFT TO DO, which
	// is what a full node has always answered. The refusal names the node as
	// full rather than saying nothing, so a player who clicks again is told why.
	TestFalse(TEXT("clicking it again spends nothing further"),
			  Screen->TouchNode(Capstone));
	TestTrue(TEXT("and says the node is full"),
			 Screen->RefusalText().ToString().Contains(TEXT("full at")));
	TestEqual(TEXT("and it still holds exactly one point"),
			  State->GetPassiveAllocation().PointsIn(Capstone), 1);

	// AND A CLICK ON AN ORDINARY NODE LEAVES NOTHING WAITING, which is the way
	// out of the option list without deciding.
	Screen->TouchNode(FName(TEXT("Masochist_basic_spine_001")));
	TestTrue(TEXT("an ordinary node leaves nothing waiting on a choice"),
			 Screen->GetCapstoneAwaitingAChoice().IsNone());

	return true;
}

/**
 * The class tree screen with The First Vow opened, for the three tests below: a possessed character with twenty-five
 * points in the Masochist tree, as `ClickingAnOpenedCapstoneOffersItsOptionsRatherThanRefusing` builds it, and the screen
 * showing that tree. The owner, 2026-12-02: "yeah do the same with the class passive capstones as well".
 */
namespace CataclysmPassiveCapstoneScreenTest
{
	/** The Masochist tree's first capstone, at 25: 1 Water to Blood, 2 Reprisal Wave, 3 Stigmatic. */
	const FName FirstVow(TEXT("Masochist_capstone_25"));

	struct FOpenedVowScene
	{
		UWorld* World = nullptr;
		ACataclysmPlayerState* State = nullptr;
		UCataclysmPassiveTreeWidget* Screen = nullptr;
		int32 Spent = 0;

		bool IsUsable() const { return World && State && Screen && Spent > 0; }
	};

	/** Null fields when any step fails; the caller's set-up check says so. The caller destroys `World`. */
	FOpenedVowScene MakeOpenedVowScene()
	{
		using namespace CataclysmPassiveTest;

		FOpenedVowScene Out;
		Out.World = MakeWorldThatHasBegunPlay();
		if (!Out.World)
		{
			return Out;
		}
		ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(Out.World);
		APlayerController* Controller = Character ? Cast<APlayerController>(Character->GetController()) : nullptr;
		ACataclysmPlayerState* State = Character ? Character->GetPlayerState<ACataclysmPlayerState>() : nullptr;
		const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
		if (!Controller || !State || !NodeTable)
		{
			return Out;
		}

		FCataclysmPassiveAllocation Allocation;
		int32 Filled = 0;
		const int32 Threshold = FillTreeToOpen(NodeTable, FirstVow, Allocation, Filled);
		if (Threshold <= 0 || Filled != Threshold)
		{
			return Out;
		}
		State->SetPassiveAllocation(Allocation, TArray<FName>());

		UCataclysmPassiveTreeWidget* Screen = NewObject<UCataclysmPassiveTreeWidget>(Controller);
		if (!Screen)
		{
			return Out;
		}
		Screen->SetPlayerStateForTests(State);
		// LISTED, because it holds points (issue #2984).
		if (!Screen->ShowTree(TEXT("Masochist")))
		{
			return Out;
		}
		Out.State = State;
		Out.Screen = Screen;
		Out.Spent = Filled;
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveChosenOptionShownTest,
	"Cataclysm.Passives.ACapstonesTakenOptionIsNamedBesideItsMarkAndOnItsToolTip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A capstone's taken option is named under its mark, beside its name when it is hovered, and first on its tool tip, as
 * the empire tree's centre capstones are. The owner, 2026-12-02: "yeah do the same with the class passive capstones as
 * well". Taken through `ChooseOption`, not through the question, which `TakingACapstonesOptionAsksFirstAndNamesIt`
 * tests. "(not yet active)" follows only an option whose capstone holds no point, which this screen reaches only from an
 * allocation handed in, since taking the option spends the point (issue #1075). CONTROL: before the option is taken, on
 * a capstone with none taken, and on a node that is no capstone, nothing is named. Prints "CHOSEN".
 */
bool FCataclysmPassiveChosenOptionShownTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveCapstoneScreenTest;

	FOpenedVowScene Scene = MakeOpenedVowScene();
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
	};
	if (!TestTrue(TEXT("set-up: a character with The First Vow opened, and the screen on the Masochist tree"),
				  Scene.IsUsable()))
	{
		return false;
	}
	UCataclysmPassiveTreeWidget* Screen = Scene.Screen;
	const FName SecondVow(TEXT("Masochist_capstone_50"));
	const FName Ordinary(TEXT("Masochist_basic_spine_001"));

	const FString CaptionBefore = Screen->ChosenOptionCaptionFor(FirstVow);

	// AN OPTION RECORDED WITHOUT ITS POINT, handed in as a saved allocation could be.
	FCataclysmPassiveAllocation Unpaid = Scene.State->GetPassiveAllocation();
	FString UnpaidReason;
	const bool bRecorded = UCataclysmPassiveTree::ChooseOption(UCataclysmPassiveTree::LoadNodeTable(), Unpaid, FirstVow, 1,
															   UnpaidReason);
	const FCataclysmPassiveAllocation Opened = Scene.State->GetPassiveAllocation();
	Scene.State->SetPassiveAllocation(Unpaid, TArray<FName>());
	const FString CaptionUnpaid = Screen->ChosenOptionCaptionFor(FirstVow);
	Scene.State->SetPassiveAllocation(Opened, TArray<FName>());

	const bool bTaken = Screen->ChooseOption(FirstVow, 1);
	UCataclysmChoiceButton* Mark = NewObject<UCataclysmChoiceButton>();
	Screen->DescribeButtonForTests(*Mark, FirstVow, /*bIsTree=*/false);
	const FString Tip = Mark->GetToolTipText().ToString();
	const FString Caption = Screen->ChosenOptionCaptionFor(FirstVow);
	Screen->HoverNodeForTests(FirstVow);
	const FString Name = Screen->NodeNameCaptionText();

	AddInfo(FString::Printf(TEXT("CHOSEN: before \"%s\"; recorded without its point %s, \"%s\"; taken %s, %d point(s): "
								 "under the mark \"%s\", beside it \"%s\", tip \"%s\"; The Second Vow \"%s\", an ordinary "
								 "node \"%s\""),
							*CaptionBefore, bRecorded ? TEXT("yes") : TEXT("no"), *CaptionUnpaid,
							bTaken ? TEXT("yes") : TEXT("no"), Scene.State->GetPassiveAllocation().PointsIn(FirstVow),
							*Caption, *Name, *Tip, *Screen->ChosenOptionCaptionFor(SecondVow),
							*Screen->ChosenOptionCaptionFor(Ordinary)));

	TestTrue(TEXT("CONTROL: before the option is taken nothing is named"), CaptionBefore.IsEmpty());
	TestTrue(TEXT("set-up: an option can be recorded without its point"), bRecorded);
	TestEqual(TEXT("and is named not yet active"), CaptionUnpaid, FString(TEXT("Water to Blood (not yet active)")));
	if (!TestTrue(TEXT("set-up: Water to Blood is taken"), bTaken))
	{
		AddError(Screen->RefusalText().ToString());
		return false;
	}
	TestEqual(TEXT("set-up: with its point"), Scene.State->GetPassiveAllocation().PointsIn(FirstVow), 1);
	TestEqual(TEXT("**its name is under the capstone's mark**"), Caption, FString(TEXT("Water to Blood")));
	TestTrue(TEXT("**and beside the capstone's name when it is hovered**"), Name.EndsWith(TEXT(": Water to Blood")));
	TestTrue(TEXT("after the name and count"), Name.StartsWith(TEXT("The First Vow")));
	TestTrue(TEXT("**and first on its tool tip**"), Tip.StartsWith(TEXT("Chosen: Water to Blood.")));
	TestFalse(TEXT("which does not call it inactive"), Tip.Contains(TEXT("not yet active")));
	TestTrue(TEXT("CONTROL: a capstone with nothing taken names nothing"),
			 Screen->ChosenOptionCaptionFor(SecondVow).IsEmpty());
	TestTrue(TEXT("CONTROL: nor does a node that is no capstone"), Screen->ChosenOptionCaptionFor(Ordinary).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveAskBeforeTakingTest,
	"Cataclysm.Passives.TakingACapstonesOptionAsksFirstAndNamesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * On the class tree screen taking a capstone's option is the purchase -- the point goes in with it (issue #1075) -- so
 * the option's press asks first: "Buy The First Vow with Reprisal Wave?", the list holding Confirm, Cancel and Back,
 * nothing taken or spent. Cancel goes back to the three options with the line that offered them; Back from the question
 * goes back to the tree names, taking nothing; Confirm takes the option and its point and puts the tree names back. And
 * `ACataclysmPlayerState::RefusalForChoosingPassiveOption`, which the question is asked behind, agrees with the act:
 * empty and the option is taken, a sentence and the act is refused with that sentence. The owner, 2026-12-02: "yeah do
 * the same with the class passive capstones as well". Prints "ASK".
 */
bool FCataclysmPassiveAskBeforeTakingTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveCapstoneScreenTest;

	FOpenedVowScene Scene = MakeOpenedVowScene();
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
	};
	if (!TestTrue(TEXT("set-up: a character with The First Vow opened, and the screen on the Masochist tree"),
				  Scene.IsUsable()))
	{
		return false;
	}
	UCataclysmPassiveTreeWidget* Screen = Scene.Screen;
	ACataclysmPlayerState* State = Scene.State;
	const TArray<FName> QuestionList({ UCataclysmPassiveTreeLayout::ConfirmEntry(),
									   UCataclysmPassiveTreeLayout::CancelEntry(),
									   UCataclysmPassiveTreeLayout::BackEntry() });
	TArray<FName> Trees;
	for (const FString& Tree : Screen->ListedTrees())
	{
		Trees.Add(FName(*Tree));
	}

	// ASKED.
	const bool bOffered = Screen->TouchNode(FirstVow);
	const FString Ready = State->RefusalForChoosingPassiveOption(FirstVow, 2);
	const bool bAsked = Screen->PressListEntry(UCataclysmPassiveTreeWidget::OptionValue(2));
	const int32 Asking = Screen->GetOptionAwaitingConfirmation();
	const FString Question = Screen->RefusalText().ToString();
	const TArray<FName> ListWhileAsking = Screen->ListValues();
	const int32 ChosenWhileAsking = State->GetPassiveAllocation().ChosenOptionIn(FirstVow);
	const int32 PointsWhileAsking = State->GetPassiveAllocation().PointsIn(FirstVow);

	// CANCEL: back to the three options.
	const bool bCancelled = Screen->PressListEntry(UCataclysmPassiveTreeLayout::CancelEntry());
	const int32 AskingAfterCancel = Screen->GetOptionAwaitingConfirmation();
	const FName OfferedAfterCancel = Screen->GetCapstoneAwaitingAChoice();
	const FString SaidAfterCancel = Screen->RefusalText().ToString();
	const TArray<FName> ListAfterCancel = Screen->ListValues();

	// BACK FROM THE QUESTION: the tree names, nothing taken.
	Screen->PressListEntry(UCataclysmPassiveTreeWidget::OptionValue(3));
	const bool bBackFromQuestion = Screen->PressListEntry(UCataclysmPassiveTreeLayout::BackEntry());
	const FName OfferedAfterBack = Screen->GetCapstoneAwaitingAChoice();
	const int32 AskingAfterBack = Screen->GetOptionAwaitingConfirmation();
	const TArray<FName> ListAfterBack = Screen->ListValues();
	const int32 ChosenAfterBack = State->GetPassiveAllocation().ChosenOptionIn(FirstVow);

	// CONFIRM.
	Screen->TouchNode(FirstVow);
	Screen->PressListEntry(UCataclysmPassiveTreeWidget::OptionValue(1));
	const bool bConfirmed = Screen->PressListEntry(UCataclysmPassiveTreeLayout::ConfirmEntry());
	const FName OfferedAfterConfirm = Screen->GetCapstoneAwaitingAChoice();
	const FString SaidAfterConfirm = Screen->RefusalText().ToString();
	const TArray<FName> ListAfterConfirm = Screen->ListValues();
	const bool bConfirmWithNothingAsked = Screen->PressListEntry(UCataclysmPassiveTreeLayout::ConfirmEntry());

	// TAKEN: another option is refused, with the sentence the refusal function gives.
	const FString Permanent = State->RefusalForChoosingPassiveOption(FirstVow, 2);
	FString PermanentDirectly;
	const bool bSecondTaken = State->ChoosePassiveOption(FirstVow, 2, PermanentDirectly);

	AddInfo(FString::Printf(TEXT("ASK: offered %s; the refusal function \"%s\"; option 2 %s, asking %d, \"%s\", a list of "
								 "%d, option %d, %d point(s); Cancel %s, asking %d, offering %s, \"%s\", a list of %d; Back "
								 "from the question %s, offering %s, asking %d, a list of %d, option %d; Confirm %s, option "
								 "%d, %d point(s), offering %s, \"%s\", a list of %d; Confirm with nothing asked %s; then "
								 "\"%s\", option 2 directly %s, \"%s\""),
							bOffered ? TEXT("yes") : TEXT("no"), *Ready, bAsked ? TEXT("asked") : TEXT("did nothing"),
							Asking, *Question, ListWhileAsking.Num(), ChosenWhileAsking, PointsWhileAsking,
							bCancelled ? TEXT("yes") : TEXT("no"), AskingAfterCancel, *OfferedAfterCancel.ToString(),
							*SaidAfterCancel, ListAfterCancel.Num(), bBackFromQuestion ? TEXT("yes") : TEXT("no"),
							*OfferedAfterBack.ToString(), AskingAfterBack, ListAfterBack.Num(), ChosenAfterBack,
							bConfirmed ? TEXT("took it") : TEXT("refused"),
							State->GetPassiveAllocation().ChosenOptionIn(FirstVow),
							State->GetPassiveAllocation().PointsIn(FirstVow), *OfferedAfterConfirm.ToString(),
							*SaidAfterConfirm, ListAfterConfirm.Num(),
							bConfirmWithNothingAsked ? TEXT("did something") : TEXT("did nothing"), *Permanent,
							bSecondTaken ? TEXT("taken") : TEXT("refused"), *PermanentDirectly));

	TestTrue(TEXT("set-up: the capstone's click offers its options"), bOffered);
	TestTrue(TEXT("the refusal function says Reprisal Wave could be taken"), Ready.IsEmpty());
	TestTrue(TEXT("**an option's press asks**"), bAsked);
	TestEqual(TEXT("**about Reprisal Wave**"), Asking, 2);
	TestEqual(TEXT("**naming the capstone and the option**"), Question,
			  FString(TEXT("Buy The First Vow with Reprisal Wave?")));
	TestEqual(TEXT("**the list holds Confirm, Cancel and Back**"), ListWhileAsking, QuestionList);
	TestEqual(TEXT("**nothing is taken while asking**"), ChosenWhileAsking, 0);
	TestEqual(TEXT("**and no point spent**"), PointsWhileAsking, 0);

	TestTrue(TEXT("Cancel was answering a question"), bCancelled);
	TestEqual(TEXT("and asks nothing now"), AskingAfterCancel, 0);
	TestEqual(TEXT("the three options are offered again"), OfferedAfterCancel, FirstVow);
	TestTrue(TEXT("with the line that offered them"), SaidAfterCancel.StartsWith(TEXT("The First Vow has opened.")));
	TestTrue(TEXT("the list holds the options again"),
			 ListAfterCancel.Contains(UCataclysmPassiveTreeWidget::OptionValue(1))
				 && ListAfterCancel.Contains(UCataclysmPassiveTreeWidget::OptionValue(3)));

	TestTrue(TEXT("Back from the question leaves it"), bBackFromQuestion);
	TestTrue(TEXT("and the options"), OfferedAfterBack.IsNone());
	TestEqual(TEXT("asking nothing"), AskingAfterBack, 0);
	TestEqual(TEXT("the tree names come back"), ListAfterBack, Trees);
	TestEqual(TEXT("and nothing was taken"), ChosenAfterBack, 0);

	TestTrue(TEXT("Confirm takes the option"), bConfirmed);
	TestEqual(TEXT("Water to Blood"), State->GetPassiveAllocation().ChosenOptionIn(FirstVow), 1);
	TestEqual(TEXT("and its point"), State->GetPassiveAllocation().PointsIn(FirstVow), 1);
	TestEqual(TEXT("one point more than the tree held"), State->GetPassiveAllocation().Total(), Scene.Spent + 1);
	TestTrue(TEXT("the options leave the list"), OfferedAfterConfirm.IsNone());
	TestTrue(TEXT("the question is not left on screen"), SaidAfterConfirm.IsEmpty());
	TestEqual(TEXT("the tree names come back"), ListAfterConfirm, Trees);
	TestFalse(TEXT("CONTROL: Confirm with nothing asked does nothing"), bConfirmWithNothingAsked);

	TestFalse(TEXT("taken: the refusal function gives a sentence for another option"), Permanent.IsEmpty());
	TestFalse(TEXT("and the act is refused"), bSecondTaken);
	TestEqual(TEXT("with that sentence"), PermanentDirectly, Permanent);
	TestEqual(TEXT("and Water to Blood stands"), State->GetPassiveAllocation().ChosenOptionIn(FirstVow), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveBackTest,
	"Cataclysm.Passives.BackLeavesACapstonesOptionsForTheTreeListAndChangesNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Back is the way out of a capstone's options on the class tree screen: the list ends with it, and pressing it puts the
 * tree names back, taking and spending nothing; the tree shown stays, and the capstone still awaits its choice. The
 * owner, 2026-12-02: "Right now when you pick a capstone, it doesn't let you exit the capstone options and you have to
 * click a random passive node to get back to the screen with all of the class options so you can spec into another
 * tree". CONTROL: Back with no options shown does nothing. Prints "BACK".
 */
bool FCataclysmPassiveBackTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveCapstoneScreenTest;

	FOpenedVowScene Scene = MakeOpenedVowScene();
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
	};
	if (!TestTrue(TEXT("set-up: a character with The First Vow opened, and the screen on the Masochist tree"),
				  Scene.IsUsable()))
	{
		return false;
	}
	UCataclysmPassiveTreeWidget* Screen = Scene.Screen;
	ACataclysmPlayerState* State = Scene.State;
	TArray<FName> Trees;
	for (const FString& Tree : Screen->ListedTrees())
	{
		Trees.Add(FName(*Tree));
	}

	const bool bOffered = Screen->TouchNode(FirstVow);
	const TArray<FName> Offered = Screen->ListValues();
	const bool bBack = Screen->PressListEntry(UCataclysmPassiveTreeLayout::BackEntry());
	const TArray<FName> AfterBack = Screen->ListValues();
	const FName AwaitingAfterBack = Screen->GetCapstoneAwaitingAChoice();
	const FString SaidAfterBack = Screen->RefusalText().ToString();
	const bool bBackAgain = Screen->PressListEntry(UCataclysmPassiveTreeLayout::BackEntry());

	AddInfo(FString::Printf(TEXT("BACK: offered %s, a list of %d ending %s; Back %s, a list of %d, awaiting %s, \"%s\"; "
								 "%d point(s) in the capstone, option %d, %d in all, tree %s; Back again %s"),
							bOffered ? TEXT("yes") : TEXT("no"), Offered.Num(),
							Offered.Num() > 0 ? *Offered.Last().ToString() : TEXT("nothing"),
							bBack ? TEXT("left the options") : TEXT("did nothing"), AfterBack.Num(),
							*AwaitingAfterBack.ToString(), *SaidAfterBack,
							State->GetPassiveAllocation().PointsIn(FirstVow),
							State->GetPassiveAllocation().ChosenOptionIn(FirstVow), State->GetPassiveAllocation().Total(),
							*Screen->GetShownTree(), bBackAgain ? TEXT("did something") : TEXT("did nothing")));

	TestTrue(TEXT("set-up: the capstone's click offers its options"), bOffered);
	TestEqual(TEXT("**the options' list has four entries**"), Offered.Num(), UCataclysmPassiveTree::CapstoneOptions + 1);
	TestTrue(TEXT("**and ends with Back**"), Offered.Num() > 0 && Offered.Last() == UCataclysmPassiveTreeLayout::BackEntry());
	TestTrue(TEXT("**Back leaves the options**"), bBack);
	TestEqual(TEXT("**the tree names come back**"), AfterBack, Trees);
	TestTrue(TEXT("nothing is offered"), AwaitingAfterBack.IsNone());
	TestTrue(TEXT("and the offer's line goes"), SaidAfterBack.IsEmpty());
	TestEqual(TEXT("NOTHING SPENT in the capstone"), State->GetPassiveAllocation().PointsIn(FirstVow), 0);
	TestEqual(TEXT("nothing taken"), State->GetPassiveAllocation().ChosenOptionIn(FirstVow), 0);
	TestEqual(TEXT("the tree holds what it held"), State->GetPassiveAllocation().Total(), Scene.Spent);
	TestEqual(TEXT("and the Masochist tree is still shown"), Screen->GetShownTree(), FString(TEXT("Masochist")));
	TestTrue(TEXT("the capstone still awaits its choice"),
			 UCataclysmPassiveTree::AwaitsAnOptionChoice(UCataclysmPassiveTree::LoadNodeTable(),
														 State->GetPassiveAllocation(), FirstVow));
	TestFalse(TEXT("CONTROL: Back with no options shown does nothing"), bBackAgain);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveOptionValueTest,
	"Cataclysm.Passives.AnOptionButtonsValueCannotBeMistakenForATree",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The tree list carries two kinds of value while a capstone is being decided.
 * Issue #1064.
 *
 * ONE LIST AND ONE CLICK HANDLER CARRY BOTH, so the two have to be told apart
 * with certainty. A tree's value is its name out of the node table's `Tree`
 * column; an option's begins with a space, which no tree name can. Getting this
 * wrong in either direction is silent: a tree read as an option would commit a
 * permanent choice from a click meant to change which tree is shown.
 */
bool FCataclysmPassiveOptionValueTest::RunTest(const FString&)
{
	for (int32 Option = 1; Option <= UCataclysmPassiveTree::CapstoneOptions;
		 ++Option)
	{
		const FName Value = UCataclysmPassiveTreeWidget::OptionValue(Option);
		TestEqual(*FString::Printf(TEXT("option %d survives the round trip"),
								   Option),
				  UCataclysmPassiveTreeWidget::OptionFromValue(Value), Option);
	}

	// EVERY REAL TREE NAME READS AS NO OPTION AT ALL.
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (TestNotNull(TEXT("the node table loads"), NodeTable))
	{
		const TArray<FString> Trees = UCataclysmPassiveTree::TreeNames(NodeTable);
		TestTrue(TEXT("there are trees to check"), Trees.Num() > 0);
		for (const FString& Tree : Trees)
		{
			TestEqual(*FString::Printf(TEXT("%s is not an option"), *Tree),
					  UCataclysmPassiveTreeWidget::OptionFromValue(
						  FName(*Tree)), 0);
		}
	}

	TestEqual(TEXT("and neither is nothing at all"),
			  UCataclysmPassiveTreeWidget::OptionFromValue(NAME_None), 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveWaterToBloodTest,
	"Cataclysm.Passives.WaterToBloodTradesTheManaPoolForHealthOnARealCharacter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The first option of the Masochist's first capstone. Issue #1067.
 *
 * "You no longer have a mana pool. All maximum mana is converted into added
 * maximum health, and every ability costs health instead of mana."
 *
 * WHAT WAS WRONG. It had no row in `game/Data/PassiveEffects.csv` at all, so
 * taking it granted nothing: the project owner took it in play and still had a
 * mana pool and no added health. Issue #1066 measures how widespread that is --
 * 8 of 36 named capstone options granted something.
 *
 * THREE CLAUSES AND THREE ASSERTIONS. The mana maximum is gone, the health
 * maximum grew by exactly what the mana maximum was, and the character stands on
 * the converted figure rather than being clamped back to the old one.
 *
 * THE FOURTH CLAUSE -- that abilities cost health -- IS NOT HERE. It is a
 * property of an activation rather than of a stat line, and it needs a granted
 * ability to test;
 * `Cataclysm.Skills.WaterToBloodPaysASkillsCostOutOfHealth` covers it.
 *
 * MEASURED AGAINST THE SAME CHARACTER WITHOUT THE OPTION, because the figures
 * come from the class stat line at the character's level and pinning either here
 * would make this fail whenever the Masochist line is tuned.
 */
bool FCataclysmPassiveWaterToBloodTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using Vital = UCataclysmVitalAttributeSet;

	// THE MASOCHIST, BEFORE THE CHARACTER IS SPAWNED. Its class line is the only
	// one this option is reachable from, and a character built on another line
	// would have a different mana pool to convert.
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Capstone(TEXT("Masochist_capstone_25"));

	// THE ALLOCATION BOTH CHARACTERS SHARE: the tree filled to the capstone's
	// threshold, and one point in the capstone itself.
	FCataclysmPassiveAllocation Taken;
	int32 Filled = 0;
	if (!TestTrue(TEXT("the tree can be filled to the capstone's threshold"),
				  FillTreeToOpen(NodeTable, Capstone, Taken, Filled) > 0))
	{
		return false;
	}
	Taken.Add(Capstone, 1);

	FCataclysmPassiveAllocation Undecided = Taken;

	// AND THE ONE DIFFERENCE. The option is taken on one and not the other, so
	// nothing but the option can explain what changes.
	Taken.SetChosenOption(Capstone, 1);

	const auto Stand = [&](const FCataclysmPassiveAllocation& Allocation,
						   float& OutMaxHealth, float& OutMaxMana,
						   float& OutHealth, float& OutMana) -> bool
	{
		ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
		ACataclysmPlayerState* State =
			Character ? Character->GetPlayerState<ACataclysmPlayerState>()
					  : nullptr;
		UCataclysmEquipmentComponent* Equipment =
			Character ? Character->GetEquipment() : nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem =
			State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
		if (!State || !Equipment || !AbilitySystem)
		{
			AddError(TEXT("The spawned character is missing a component."));
			return false;
		}

		// THE ALLOCATION ARRIVES AND THE STAT LINE IS WRITTEN AGAIN, which is
		// what a character standing in the world does when a point is spent.
		// `SetPassiveAllocation` re-runs the pipeline itself since issue #1054.
		State->SetPassiveAllocation(Allocation, TArray<FName>());

		// AND THE POOLS ARE FILLED, because the conversion has to happen before
		// they are and this is the only path that fills them. A character
		// arriving in the world takes it; `LeaveAsTheyAre` is every other
		// caller.
		Equipment->RefreshAttributes(AbilitySystem,
									 ECataclysmPoolFill::FillToMaximum);

		OutMaxHealth =
			AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute());
		OutMaxMana =
			AbilitySystem->GetNumericAttribute(Vital::GetMaxManaAttribute());
		OutHealth =
			AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute());
		OutMana = AbilitySystem->GetNumericAttribute(Vital::GetManaAttribute());
		return true;
	};

	float BareMaxHealth = 0.0f, BareMaxMana = 0.0f;
	float BareHealth = 0.0f, BareMana = 0.0f;
	if (!Stand(Undecided, BareMaxHealth, BareMaxMana, BareHealth, BareMana))
	{
		return false;
	}

	// THE CHARACTER HAS A MANA POOL TO TRADE. Without this the test would pass
	// on a class line with no mana at all and prove nothing.
	if (!TestTrue(*FString::Printf(
					  TEXT("a Masochist with the option undecided has mana: %.1f"),
					  BareMaxMana),
				  BareMaxMana > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("and stands on a full mana pool"), BareMana, BareMaxMana,
			  FMath::Max(BareMaxMana * 0.001f, 0.01f));

	float MaxHealth = 0.0f, MaxMana = 0.0f, Health = 0.0f, Mana = 0.0f;
	if (!Stand(Taken, MaxHealth, MaxMana, Health, Mana))
	{
		return false;
	}

	// "YOU NO LONGER HAVE A MANA POOL."
	TestEqual(TEXT("the mana maximum is gone"), MaxMana, 0.0f, 0.01f);
	TestEqual(TEXT("and so is the mana that was in it"), Mana, 0.0f, 0.01f);

	// "ALL MAXIMUM MANA IS CONVERTED INTO ADDED MAXIMUM HEALTH."
	TestEqual(*FString::Printf(
				  TEXT("maximum health grew from %.1f to %.1f, which is the "
					   "%.1f mana that went away"),
				  BareMaxHealth, MaxHealth, BareMaxMana),
			  MaxHealth, BareMaxHealth + BareMaxMana,
			  FMath::Max(MaxHealth * 0.001f, 0.01f));

	// AND THE CHARACTER STANDS ON THE CONVERTED FIGURE. This is the assertion
	// that catches the ordering: `UCataclysmVitalAttributeSet` clamps current
	// health to maximum health, so a conversion done after the pools were filled
	// would leave the character on the old maximum with a larger one above it.
	TestEqual(TEXT("and it stands up full on the raised maximum"), Health,
			  MaxHealth, FMath::Max(MaxHealth * 0.001f, 0.01f));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveChoosingTakesTheCapstoneTest,
	"Cataclysm.Passives.ChoosingACapstoneOptionSpendsThePointThatTurnsItOn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Choosing a capstone option takes the capstone. Issue #1075.
 *
 * WHAT WENT WRONG IN PLAY. Taking a capstone was two separate acts: choose one
 * of its three options, then spend a point on the node. The screen led the
 * player through the first, went silent at the exact moment it would have said a
 * second was left, and the capstone granted nothing. The project owner took
 * Water to Blood on 2026-08-28, was told the option was picked, and still had a
 * mana pool and abilities that still cost mana. Their save record read
 * `{"Node": "Masochist_capstone_25", "Points": 0, "ChosenOption": 1}`.
 *
 * WHY THE OPTION ITSELF WAS FINE.
 * `UCataclysmPassiveTree::AccumulateInto` skips a node holding no points before
 * it ever reads the chosen option, so every row of that option was passed over.
 * `Cataclysm.Passives.WaterToBloodTradesTheManaPoolForHealthOnARealCharacter`
 * passes and always did -- it spends a point on the capstone as well as choosing
 * the option, which is the state a player could not reach from the screen.
 *
 * THE SAME CHARACTER AND THE SAME OPTION AS THAT TEST, ONE ACT SHORT. It reaches
 * the state the owner was really in and asks whether one click gets out of it.
 */
bool FCataclysmPassiveChoosingTakesTheCapstoneTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using Vital = UCataclysmVitalAttributeSet;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Capstone(TEXT("Masochist_capstone_25"));

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	ACataclysmPlayerState* State =
		Character ? Character->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	UCataclysmEquipmentComponent* Equipment =
		Character ? Character->GetEquipment() : nullptr;
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	// THE TREE FILLED TO THE CAPSTONE'S THRESHOLD AND NOT ONE POINT MORE, which
	// is exactly where the owner's character stood: the capstone had opened and
	// held nothing.
	FCataclysmPassiveAllocation Opened;
	int32 Filled = 0;
	const int32 Threshold = FillTreeToOpen(NodeTable, Capstone, Opened, Filled);
	if (!TestTrue(TEXT("the capstone states a threshold"), Threshold > 0)
		|| !TestEqual(TEXT("and the tree can be filled to it"), Filled,
					  Threshold))
	{
		return false;
	}
	State->SetPassiveAllocation(Opened, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem, ECataclysmPoolFill::FillToMaximum);

	TestEqual(TEXT("the capstone holds no point yet"),
			  State->GetPassiveAllocation().PointsIn(Capstone), 0);
	TestEqual(TEXT("and no option has been chosen"),
			  State->GetPassiveAllocation().ChosenOptionIn(Capstone), 0);

	// AND A MANA POOL TO TRADE. Without this the assertion below would hold on a
	// character that never had one and would prove nothing.
	const float BeforeMaxMana =
		AbilitySystem->GetNumericAttribute(Vital::GetMaxManaAttribute());
	if (!TestTrue(*FString::Printf(TEXT("the character has mana: %.1f"),
								   BeforeMaxMana),
				  BeforeMaxMana > 0.0f))
	{
		return false;
	}

	// ONE ACT, AND IT IS THE ONLY ONE THE PLAYER PERFORMS.
	FString Refusal;
	if (!TestTrue(TEXT("the first option can be chosen"),
				  State->ChoosePassiveOption(Capstone, 1, Refusal)))
	{
		AddError(FString::Printf(TEXT("Refused: %s"), *Refusal));
		return false;
	}

	// THE CHOICE IS RECORDED AND THE POINT IS IN. Both halves, because a build
	// that recorded the choice and skipped the point is exactly what was wrong.
	TestEqual(TEXT("the option is recorded"),
			  State->GetPassiveAllocation().ChosenOptionIn(Capstone), 1);
	TestEqual(TEXT("and the capstone now holds its point"),
			  State->GetPassiveAllocation().PointsIn(Capstone), 1);
	TestEqual(TEXT("and exactly one point was charged for it"),
			  State->GetPassiveAllocation().Total(), Threshold + 1);

	// AND THE OPTION REALLY REACHES THE CHARACTER, which is the assertion the
	// player would have made: Water to Blood takes the mana pool away.
	TestEqual(TEXT("the mana maximum is gone"),
			  AbilitySystem->GetNumericAttribute(Vital::GetMaxManaAttribute()),
			  0.0f, 0.01f);

	// AND CHOOSING THE SAME OPTION AGAIN IS NOT CHARGED A SECOND POINT, which is
	// what a player clicking the marked option does.
	if (!TestTrue(TEXT("the same option can be chosen again"),
				  State->ChoosePassiveOption(Capstone, 1, Refusal)))
	{
		AddError(FString::Printf(TEXT("Refused: %s"), *Refusal));
		return false;
	}
	TestEqual(TEXT("and the capstone still holds exactly one point"),
			  State->GetPassiveAllocation().PointsIn(Capstone), 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveChoosingWithNoPointsTest,
	"Cataclysm.Passives.ChoosingACapstoneOptionWithNoPointsLeftCommitsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The other half of issue #1075, and the reason both acts are applied to a copy.
 *
 * THE CHOICE IS PERMANENT. Every capstone's own description ends "The choice is
 * permanent", so a character that recorded a choice and then found it had no
 * point left would be committed for ever to an option it could not turn on, and
 * only a respec of the whole tree would get it back. The act has to be refused
 * whole.
 */
bool FCataclysmPassiveChoosingWithNoPointsTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable))
	{
		return false;
	}

	const FName Capstone(TEXT("Masochist_capstone_25"));

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	ACataclysmPlayerState* State =
		Character ? Character->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	if (!State)
	{
		AddError(TEXT("The spawned character has no player state."));
		return false;
	}

	// THE TREE FILLED TO THE THRESHOLD, AND THEN TO THE LAST POINT THE CHARACTER
	// HAS. The capstone has opened and there is nothing left to put in it.
	FCataclysmPassiveAllocation Spent;
	int32 Filled = 0;
	if (!TestTrue(TEXT("the capstone states a threshold"),
				  FillTreeToOpen(NodeTable, Capstone, Spent, Filled) > 0))
	{
		return false;
	}

	const int32 Available = State->PassivePointsAvailable();
	for (const TPair<FName, uint8*>& Pair : NodeTable->GetRowMap())
	{
		if (Spent.Total() >= Available)
		{
			break;
		}
		const auto* Row =
			reinterpret_cast<const FCataclysmPassiveNodeRow*>(Pair.Value);
		if (Row->Tree != TEXT("Masochist") || Pair.Key == Capstone)
		{
			continue;
		}
		const int32 Room = Row->MaxPoints - Spent.PointsIn(Pair.Key);
		const int32 Take = FMath::Min(Room, Available - Spent.Total());
		if (Take > 0)
		{
			Spent.Add(Pair.Key, Take);
		}
	}

	if (!TestEqual(TEXT("every point the character has is spent elsewhere"),
				   Spent.Total(), Available))
	{
		return false;
	}
	State->SetPassiveAllocation(Spent, TArray<FName>());

	// AND THE WHOLE ACT IS REFUSED.
	FString Refusal;
	TestFalse(TEXT("choosing an option with no points left is refused"),
			  State->ChoosePassiveOption(Capstone, 1, Refusal));
	TestTrue(TEXT("and the refusal says the points are gone"),
			 Refusal.Contains(TEXT("No passive points left")));

	// AND NOTHING WAS COMMITTED, WHICH IS THE POINT. A build that recorded the
	// choice before finding out it could not spend would leave this character
	// permanently committed to an option that grants nothing.
	TestEqual(TEXT("no option was recorded"),
			  State->GetPassiveAllocation().ChosenOptionIn(Capstone), 0);
	TestEqual(TEXT("and the capstone holds no point"),
			  State->GetPassiveAllocation().PointsIn(Capstone), 0);
	TestEqual(TEXT("and nothing else moved either"),
			  State->GetPassiveAllocation().Total(), Available);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveCapstoneOptionTextTest,
	"Cataclysm.Passives.ReadingACapstoneSaysWhatItsThreeOptionsDo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A capstone's three options describe themselves. Issue #1076.
 *
 * WHAT WAS WRONG. The passive tree screen showed a node's own `Description` and
 * nothing else. Every capstone's own description is "Unlocks at N points spent.
 * Choose one. The choice is permanent" -- it names no option and describes none
 * -- so the screen asked a player to make a permanent decision between three
 * things it never named. The project owner reported on 2026-08-28 that you have
 * to guess what they do.
 *
 * THE TEXT WAS ALREADY IN THE TABLE AND UNREAD. `Option1Description` and its two
 * siblings are on every capstone row and nothing in
 * `game/Source/Cataclysm/Interface/` read any of them.
 *
 * THE TABLE IS READ RATHER THAN A FIXTURE BUILT, because what is being checked
 * is that the real rows reach a reader. A fixture would pass against a table
 * whose option descriptions were all empty.
 */
bool FCataclysmPassiveCapstoneOptionTextTest::RunTest(const FString&)
{
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	// AN ORDINARY NODE IS UNCHANGED, and this comes first: a version that
	// appended options to everything would pass every check below it.
	const FName Ordinary(TEXT("Masochist_basic_spine_001"));
	const FCataclysmPassiveNodeRow* OrdinaryRow =
		UCataclysmPassiveTree::FindNode(NodeTable, Ordinary);
	if (!TestNotNull(TEXT("an ordinary Masochist node exists"), OrdinaryRow))
	{
		return false;
	}
	TestEqual(TEXT("an ordinary node reads exactly its own description"),
			  UCataclysmPassiveTree::FullDescriptionOf(NodeTable, Ordinary),
			  OrdinaryRow->Description);

	// AND A CAPSTONE CARRIES ALL THREE OPTIONS, name and text alike.
	const FName Capstone(TEXT("Masochist_capstone_25"));
	const FCataclysmPassiveNodeRow* CapstoneRow =
		UCataclysmPassiveTree::FindNode(NodeTable, Capstone);
	if (!TestNotNull(TEXT("the first Masochist capstone exists"), CapstoneRow))
	{
		return false;
	}

	const FString Full =
		UCataclysmPassiveTree::FullDescriptionOf(NodeTable, Capstone);

	TestTrue(TEXT("it still starts with the capstone's own description"),
			 Full.StartsWith(CapstoneRow->Description));

	const TArray<FString> Names =
		UCataclysmPassiveTree::OptionNamesOf(*CapstoneRow);
	const TArray<FString> Descriptions =
		UCataclysmPassiveTree::OptionDescriptionsOf(*CapstoneRow);

	for (int32 Index = 0; Index < Names.Num(); ++Index)
	{
		// THE ROWS THEMSELVES HAVE TO CARRY THE TEXT, which is the half that
		// catches a table regenerated without those columns. Without it every
		// assertion below would hold vacuously on empty strings.
		if (!TestTrue(*FString::Printf(
						  TEXT("option %d of the first Masochist capstone is "
							   "named"), Index + 1),
					  !Names[Index].IsEmpty())
			|| !TestTrue(*FString::Printf(
							 TEXT("and option %d says what it does"), Index + 1),
						 !Descriptions[Index].IsEmpty()))
		{
			continue;
		}

		TestTrue(*FString::Printf(TEXT("the text names %s"), *Names[Index]),
				 Full.Contains(Names[Index]));
		TestTrue(*FString::Printf(TEXT("and says what %s does"), *Names[Index]),
				 Full.Contains(Descriptions[Index]));
	}

	// AND A CAPSTONE WITH NO OPTIONS WRITTEN READS AS ITS OWN DESCRIPTION AND
	// NOTHING MORE: three empty headings would suggest there is something there
	// to read. UNTIL 2026-11-25 THIS READ THE SABOTEUR'S FIRST OATH, which named
	// none (issue #935); its options were written that day, so the hand-made
	// table's `Ravager_empty` stands for one.
	if (const UDataTable* Made = CataclysmPassiveTest::MakeNodeTable(*this))
	{
		const FName Nameless(TEXT("Ravager_empty"));
		const FCataclysmPassiveNodeRow* NamelessRow = UCataclysmPassiveTree::FindNode(Made, Nameless);
		if (TestNotNull(TEXT("the hand-made capstone naming no option exists"), NamelessRow))
		{
			TestEqual(TEXT("a capstone naming no option reads as its own "
						   "description alone"),
					  UCataclysmPassiveTree::FullDescriptionOf(Made, Nameless),
					  NamelessRow->Description);
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveShortCapstoneTextTest,
	"Cataclysm.Passives.ACapstoneReadsAsOneLineUntilItsOptionsAreOnOffer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The short form of a capstone's description. Issue #1078.
 *
 * WHY LENGTH IS A CORRECTNESS QUESTION ON THIS SCREEN. The tree is drawn on the
 * one child of the screen's vertical box with a Fill size rule, so the panel
 * gives up whatever height the labels below it take. Issue #1076 put seven lines
 * of option text in one of those labels and the tree lost half the screen; the
 * project owner could not click a capstone.
 *
 * SO THERE ARE TWO FORMS AND THE SCREEN PICKS BETWEEN THEM. The short one is
 * what a player reads while moving around the tree. The long one is shown only
 * while a capstone's three options are actually on offer, which is the moment
 * they are being read and the moment nobody is clicking nodes.
 */
bool FCataclysmPassiveShortCapstoneTextTest::RunTest(const FString&)
{
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable))
	{
		return false;
	}

	// AN ORDINARY NODE READS THE SAME IN BOTH FORMS, which comes first: a short
	// form that shortened everything would pass the checks below it.
	const FName Ordinary(TEXT("Masochist_basic_spine_001"));
	const FCataclysmPassiveNodeRow* OrdinaryRow =
		UCataclysmPassiveTree::FindNode(NodeTable, Ordinary);
	if (!TestNotNull(TEXT("an ordinary Masochist node exists"), OrdinaryRow))
	{
		return false;
	}
	TestEqual(TEXT("an ordinary node's short form is its own description"),
			  UCataclysmPassiveTree::ShortDescriptionOf(NodeTable, Ordinary),
			  OrdinaryRow->Description);

	const FName Capstone(TEXT("Masochist_capstone_25"));
	const FCataclysmPassiveNodeRow* CapstoneRow =
		UCataclysmPassiveTree::FindNode(NodeTable, Capstone);
	if (!TestNotNull(TEXT("the first Masochist capstone exists"), CapstoneRow))
	{
		return false;
	}

	const FString Short =
		UCataclysmPassiveTree::ShortDescriptionOf(NodeTable, Capstone);
	const FString Full =
		UCataclysmPassiveTree::FullDescriptionOf(NodeTable, Capstone);

	// IT IS ONE LINE. That is the whole property: no line break anywhere in it,
	// so it cannot take height off the tree however many options a capstone has.
	TestFalse(TEXT("the short form holds no line break"),
			  Short.Contains(TEXT("\n")));
	TestTrue(TEXT("and the long form does"), Full.Contains(TEXT("\n")));

	// AND IT STILL NAMES ALL THREE OPTIONS, which is what a player needs to know
	// exists before deciding to look.
	const TArray<FString> Names =
		UCataclysmPassiveTree::OptionNamesOf(*CapstoneRow);
	const TArray<FString> Descriptions =
		UCataclysmPassiveTree::OptionDescriptionsOf(*CapstoneRow);

	for (int32 Index = 0; Index < Names.Num(); ++Index)
	{
		if (!TestTrue(*FString::Printf(TEXT("option %d is named"), Index + 1),
					  !Names[Index].IsEmpty())
			|| !TestTrue(*FString::Printf(TEXT("and option %d is described"),
										  Index + 1),
						 !Descriptions[Index].IsEmpty()))
		{
			continue;
		}

		TestTrue(*FString::Printf(TEXT("the short form names %s"),
								  *Names[Index]),
				 Short.Contains(Names[Index]));

		// AND NOT WHAT IT DOES, which is the half that keeps it to one line.
		TestFalse(*FString::Printf(TEXT("and does not say what %s does"),
								   *Names[Index]),
				  Short.Contains(Descriptions[Index]));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveRefitOnResizeTest,
	"Cataclysm.Passives.TheTreeIsFittedAgainWhenItsPanelChangesSize",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The tree is fitted again when the panel it is drawn on changes size.
 * Issue #1078.
 *
 * WHAT WENT WRONG IN PLAY. `FitToTree` ran when a different tree was shown and
 * at no other time. The panel is the one child of the screen's vertical box with
 * a Fill size rule, so it gives up whatever height the labels below it take, and
 * it clips to its own bounds. A longer description made it shorter, the graph
 * kept the zoom it had been fitted at, and the part that no longer fitted was
 * not drawn -- so the project owner could see a capstone and could not click it.
 *
 * THE PANEL SIZE IS SUPPLIED RATHER THAN MEASURED. A headless test has no
 * geometry, so `CanvasSize` would answer the same guess every time and the panel
 * could never appear to change. `SetPanelSizeForTests` is what makes the one
 * thing worth checking checkable.
 */
bool FCataclysmPassiveRefitOnResizeTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	APlayerController* Controller =
		Character ? Cast<APlayerController>(Character->GetController()) : nullptr;
	ACataclysmPlayerState* State =
		Character ? Character->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	if (!Controller || !State)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	UCataclysmPassiveTreeWidget* Screen =
		NewObject<UCataclysmPassiveTreeWidget>(Controller);
	if (!TestNotNull(TEXT("the screen was created"), Screen))
	{
		return false;
	}
	Screen->SetPlayerStateForTests(State);

	// A TALL PANEL, AND A TREE FITTED TO IT.
	const FVector2D Tall(1600.0, 800.0);
	Screen->SetPanelSizeForTests(Tall);
	Screen->ShowTree(TEXT("Masochist"));

	const FGeometry Nothing;
	Screen->NativeTick(Nothing, 0.0f);

	const float FittedTall = Screen->CurrentZoom();
	if (!TestTrue(TEXT("the tree was fitted to something"), FittedTall > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("and it recorded the panel it was fitted against"),
			  Screen->FittedAgainstSize(), Tall);

	// A TICK WITH NOTHING CHANGED CHANGES NOTHING, which is the half that says
	// this is a comparison rather than a fit on every frame.
	Screen->NativeTick(Nothing, 0.0f);
	TestEqual(TEXT("a tick with the same panel leaves the zoom alone"),
			  Screen->CurrentZoom(), FittedTall, 0.0001f);

	// AND A PLAYER'S OWN ZOOM SURVIVES A TICK, which is what would be thrown
	// away by a build that simply refitted every frame. This is the sharpest
	// half of the test: everything else here would pass against that build.
	Screen->ZoomBy(2.0f);
	const float PlayersZoom = Screen->CurrentZoom();
	if (!TestTrue(TEXT("zooming in really changed the zoom"),
				  !FMath::IsNearlyEqual(PlayersZoom, FittedTall, 0.0001f)))
	{
		return false;
	}
	Screen->NativeTick(Nothing, 0.0f);
	TestEqual(TEXT("and a tick leaves the player's zoom alone"),
			  Screen->CurrentZoom(), PlayersZoom, 0.0001f);

	// AND A SHORTER PANEL IS FITTED AGAIN. Half the height, which is roughly
	// what seven lines of capstone option text took.
	const FVector2D Short(1600.0, 400.0);
	Screen->SetPanelSizeForTests(Short);
	Screen->NativeTick(Nothing, 0.0f);

	TestEqual(TEXT("the shorter panel was recorded"),
			  Screen->FittedAgainstSize(), Short);
	TestTrue(*FString::Printf(
				 TEXT("and the tree was scaled down to fit it: %.4f then %.4f"),
				 FittedTall, Screen->CurrentZoom()),
			 Screen->CurrentZoom() < FittedTall);

	// AND GROWING BACK RESTORES THE FIT, so this is not a one-way shrink.
	Screen->SetPanelSizeForTests(Tall);
	Screen->NativeTick(Nothing, 0.0f);
	TestEqual(TEXT("and the taller panel fits as it did at first"),
			  Screen->CurrentZoom(), FittedTall, 0.0001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFinalPactPerMinionTest,
	"Cataclysm.Passives.TheFinalPactsSecondOptionGrantsItsThreeRowsAndTheOthersOnlyTheirOwn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_capstone_200` option 2, and the fault no count can see.
 *
 * THE OPTION: "Each minion you have grants you 4% more damage and 4% increased
 * Maximum Energy Shield." Three rows -- "damage" unqualified is attack damage
 * and spell damage in this project, so the damage half is two rows.
 *
 * WHY THIS TEST EXISTS RATHER THAN THE ROW COUNTS. `AUTHORED_OPTIONS` in
 * `tools/tests/test_passive_effects_match_the_node_text.py` counts capstone
 * options that have at least one row. **Writing `Option=1` instead of `Option=2`
 * moves that count identically**: one option filled either way. The row count,
 * the node count and the sentence check are all blind to WHICH option, and these
 * rows carry no condition for the sentence check to compare. **A wrong option
 * number means the player who picks the second choice receives nothing while a
 * different choice pays out twice, and nothing else in the suite would say so.**
 *
 * IT DOES NOT TEST WHETHER THE MINION COUNT WORKS. That scale is exercised by
 * `Cataclysm.Fervour.MinionsHeldGenerateFervourEverySecond` and two setups in
 * `CataclysmCommandTests.cpp`, and re-proving a proven mechanism is the
 * expensive kind of redundancy.
 *
 * THE BUCKETS ARE THE SECOND JOB. The node's sentence says "more damage" and
 * "increased Maximum Energy Shield", which are different words for different
 * arithmetic: one multiplies and one joins the additive sum. **Swapping them
 * produces a plausible number rather than an error**, so the buckets are
 * asserted by name.
 */
bool FCataclysmFinalPactPerMinionTest::RunTest(const FString&)
{
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable)
		|| !TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const TArray<FName> Demonic = {FName(TEXT("Demonic"))};
	const FName Capstone(TEXT("Ritualist_capstone_200"));

	// A POINT IN THE CAPSTONE AND NO CHOICE MADE. The point is spent and
	// nothing has been picked, so nothing is granted. This is the baseline the
	// two assertions below are measured against.
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Capstone, 1);
	if (!TestEqual(TEXT("no option has been chosen"),
				   Allocation.ChosenOptionIn(Capstone), 0))
	{
		return false;
	}

	const auto ModifiersFor = [&](int32 Option)
	{
		FCataclysmPassiveAllocation Picked;
		Picked.Add(Capstone, 1);
		if (Option > 0)
		{
			Picked.SetChosenOption(Capstone, Option);
		}
		TMap<FName, TArray<FCataclysmStatModifier>> Totals;
		const int32 Added = UCataclysmPassiveTree::AccumulateInto(
			Totals, Picked, NodeTable, EffectTable, Demonic);
		return TPair<int32, TMap<FName, TArray<FCataclysmStatModifier>>>(
			Added, MoveTemp(Totals));
	};

	TestEqual(TEXT("with no option chosen the capstone grants nothing"),
			  ModifiersFor(0).Key, 0);

	// OPTION 2 GRANTS EXACTLY THREE MODIFIERS.
	const auto Second = ModifiersFor(2);
	if (!TestEqual(TEXT("option 2 grants three modifiers"), Second.Key, 3))
	{
		return false;
	}

	// AND THE OTHER TWO OPTIONS GRANT ONLY THEIR OWN ROW. This is the half that
	// catches a wrong option number: if these rows carried Option=1, option 1
	// would grant four and this assertion would fail where the count-based
	// checks would not. Options 1 and 3 granted nothing until 2026-09-25, when
	// A Second Self and Chorus gained one flag row each. Issue #1515.
	const auto GrantsOnly = [&](int32 Option, const TCHAR* OwnStat)
	{
		const auto Other = ModifiersFor(Option);
		TestEqual(*FString::Printf(TEXT("option %d grants one modifier, its own"),
								   Option),
				  Other.Key, 1);
		TestNotNull(*FString::Printf(TEXT("option %d's one modifier is %s"),
									 Option, OwnStat),
					Other.Value.Find(FName(OwnStat)));
		for (const TCHAR* Stat : {TEXT("attack_damage"), TEXT("spell_damage"),
								  TEXT("max_energy_shield")})
		{
			TestNull(*FString::Printf(TEXT("option %d grants none of option 2's %s"),
									  Option, Stat),
					 Other.Value.Find(FName(Stat)));
		}
	};
	GrantsOnly(1, TEXT("minion_held_longest_becomes_your_equal"));
	GrantsOnly(3, TEXT("minions_repeat_your_skills"));

	// THE THREE STATS, AND THE BUCKET EACH LANDS IN.
	const TMap<FName, TArray<FCataclysmStatModifier>>& Granted = Second.Value;
	const auto OneModifier = [&](const TCHAR* Stat)
		-> const FCataclysmStatModifier*
	{
		const TArray<FCataclysmStatModifier>* Rows = Granted.Find(FName(Stat));
		if (!TestNotNull(*FString::Printf(TEXT("%s is granted"), Stat), Rows)
			|| !TestEqual(*FString::Printf(TEXT("%s is granted once"), Stat),
						  Rows->Num(), 1))
		{
			return nullptr;
		}
		return &(*Rows)[0];
	};

	for (const TCHAR* Stat : {TEXT("attack_damage"), TEXT("spell_damage")})
	{
		if (const FCataclysmStatModifier* Row = OneModifier(Stat))
		{
			TestEqual(*FString::Printf(TEXT("%s is 4 per minion"), Stat),
					  Row->Value, 4.0f);
			TestEqual(*FString::Printf(TEXT("%s MULTIPLIES, because the node "
										   "says \"more damage\""), Stat),
					  static_cast<int32>(Row->Bucket),
					  static_cast<int32>(ECataclysmStatBucket::More));
			TestEqual(*FString::Printf(TEXT("%s scales per minion held"), Stat),
					  static_cast<int32>(Row->Scale),
					  static_cast<int32>(ECataclysmStatScale::PerMinionHeld));
		}
	}

	if (const FCataclysmStatModifier* Shield = OneModifier(TEXT("max_energy_shield")))
	{
		TestEqual(TEXT("the shield row is 4 per minion"), Shield->Value, 4.0f);
		TestEqual(TEXT("and JOINS THE ADDITIVE SUM, because the node says "
					   "\"increased Maximum Energy Shield\" and not \"more\""),
				  static_cast<int32>(Shield->Bucket),
				  static_cast<int32>(ECataclysmStatBucket::Increased));
		TestEqual(TEXT("and scales per minion held"),
				  static_cast<int32>(Shield->Scale),
				  static_cast<int32>(ECataclysmStatScale::PerMinionHeld));
	}

	return true;
}

// ---------------------------------------------------------------------------
// The four rows that make four nodes do something. Issue #1718.
//
// EVERY STAT AND CONDITION THESE FOUR NAME WAS BUILT BEFORE THE ROWS EXISTED,
// and until the rows landed all four nodes granted nothing at all. These tests
// are what say a row reaches a real character: the workbook, through
// `game/Data/PassiveEffects.csv`, the generated asset,
// `UCataclysmPlayerClassStats::StatToAttribute` and
// `UCataclysmPassiveTree::AccumulateInto`.
//
// THREE READ AN ATTRIBUTE AND THE FOURTH MUST NOT, which is the one thing to
// get right here. Dominion, Crowned and The Swarm are unconditioned flat rows,
// so they are folded into an attribute. Spreading Hurt carries
// `can_cripple_or_weaken`, and a CONDITIONAL ROW IS NEVER FOLDED INTO AN
// ATTRIBUTE -- it would be stale the moment the character's state moved -- so
// that one asks `UCataclysmAbilitySystemComponent::StatForSkill`. Reading the
// attribute there would read the base for ever and report a dead node working.
//
// THE FIRST TESTS IN THIS FILE TO SPAWN A REAL RITUALIST AND A REAL RAVAGER.
// Every earlier one is a Masochist because that tree was built first; nothing
// prevented the others and these are the changes that needed them.
//
// EACH ONE READS ZERO BEFORE SPENDING AND ZERO AGAIN AFTER GIVING THE POINTS
// BACK. The first says the node rather than a base somewhere is the source; the
// second would catch a build that granted the figure once and never recomputed
// it, which is what a respec finds.
// ---------------------------------------------------------------------------

namespace CataclysmFourRowTest
{
	/** Everything the four tests below need out of a freshly spawned player. */
	struct FRealCharacter
	{
		ACataclysmPlayerCharacter* Character = nullptr;
		ACataclysmPlayerState* State = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
		const UDataTable* EffectTable = nullptr;

		bool IsComplete() const
		{
			return Character && State && Equipment && AbilitySystem
				&& EffectTable;
		}
	};

	FRealCharacter Spawn(UWorld* World)
	{
		using namespace CataclysmPassiveTest;

		FRealCharacter Made;
		Made.Character = SpawnPossessedPlayer(World);
		if (!Made.Character)
		{
			return Made;
		}
		Made.State = Made.Character->GetPlayerState<ACataclysmPlayerState>();
		Made.Equipment = Made.Character->GetEquipment();
		Made.AbilitySystem = Made.State
			? Made.State->GetCataclysmAbilitySystemComponent() : nullptr;
		Made.EffectTable = UCataclysmPassiveTree::LoadEffectTable();
		return Made;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveDominionOnARealCharacterTest,
	"Cataclysm.Passives.DominionRaisesARealRitualistsPossessionThreshold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_keystone_a_kA` Dominion on a real character. Issue #1718.
 *
 * "A blow that leaves a target below 65% health can take it, rather than below
 * half."
 *
 * THE ROW HOLDS 15 AND NOT 65, AND THAT IS THE WHOLE SHAPE. Subjugate's own row
 * states `HealthThresholdPercent=50` and is the only place that figure is
 * written; this stat is ADDED to it. A stat holding 65 outright would state the
 * skill's number a second time and win, so re-tuning the skill row would
 * silently do nothing.
 */
bool FCataclysmPassiveDominionOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using Combat = UCataclysmCombatAttributeSet;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRitualist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ritualist with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ritualist_keystone_a_kA"));

	// WHAT THE ROW IS AUTHORED AS, CHECKED BEFORE ANYTHING IS SPENT. The stat
	// starts at zero, so an `increased` row would multiply nothing and grant
	// nothing, and the assertion below would read the same zero it started from
	// without saying why.
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	if (!TestEqual(TEXT("Dominion grants one stat"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and it is the bonus to the possession threshold"),
			  Effects[0]->Stat, FString(TEXT("possession_threshold_bonus")));
	TestEqual(TEXT("stated as a flat amount"), Effects[0]->ValueKind,
			  FString(TEXT("flat")));
	TestEqual(TEXT("of fifteen"), Effects[0]->ValuePerPoint, 15.0f);
	TestEqual(TEXT("and carrying no condition, which is what lets the "
				   "possession read the attribute directly"),
			  Effects[0]->Condition, FString());

	const FGameplayAttribute Bonus =
		Combat::GetPossessionThresholdBonusAttribute();

	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("an unspent Ritualist gets no bonus to the threshold"),
			  Player.AbilitySystem->GetNumericAttribute(Bonus), 0.0f, 0.001f);

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);

	TestEqual(TEXT("taking Dominion is worth fifteen points of threshold"),
			  Player.AbilitySystem->GetNumericAttribute(Bonus), 15.0f, 0.001f);

	// AND FIFTEEN ON TOP OF SUBJUGATE'S OWN FIFTY IS THE SIXTY-FIVE THE NODE
	// PROMISES. The fifty is written here rather than read from the skill row
	// because this test has no skill; `test_every_value_appears_in_the_nodes_own_description`
	// in tools/tests/ is what ties the workbook value to the skill's own figure,
	// and it fails if either moves.
	TestEqual(TEXT("which with Subjugate's own 50 is the 65% the node states"),
			  50.0f + Player.AbilitySystem->GetNumericAttribute(Bonus),
			  65.0f, 0.001f);

	Player.State->SetPassiveAllocation(FCataclysmPassiveAllocation(),
									   TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("and giving the point back takes it away again"),
			  Player.AbilitySystem->GetNumericAttribute(Bonus), 0.0f, 0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveHollowCrownShieldTest,
	"Cataclysm.Passives.HollowCrownRaisesARealRitualistsMaximumEnergyShieldPerMinion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_capstone_200` Hollow Crown on a real character. Issue #1973.
 *
 * "Each minion you have grants you 4% more damage and 4% increased Maximum
 * Energy Shield."
 *
 * THIS ROW GRANTED NOTHING AT ALL UNTIL THIS CHANGE, and its two siblings
 * always worked. All three scale by `minions_held`, and a scaled row is never
 * folded into its gameplay attribute -- it is worked out when something asks.
 * Attack damage and spell damage are asked for by their own per-skill lookups;
 * the maximum energy shield was read straight off the attribute by every reader
 * in the game, so the shield half of this capstone was absent in play and
 * nothing errored or warned.
 *
 * IT MEASURES BOTH HALVES, BECAUSE EITHER ALONE WOULD BE A HALF-FIX. The
 * maximum has to rise, and the shield has to be able to reach it: a bar drawn
 * longer than the clamp allows would look fixed and never fill. The clamp and
 * the bar both ask
 * `UCataclysmAbilitySystemComponent::MaximumEnergyShield`, which is the one
 * function that answers.
 *
 * THE MINIONS ARE REAL. The reading is how many things this character commands,
 * counted from the world, so the case summons four rather than writing a number
 * into a conditions struct that no character in the game would hold.
 */
bool FCataclysmPassiveHollowCrownShieldTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using Vital = UCataclysmVitalAttributeSet;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRitualist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ritualist with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ritualist_capstone_200"));

	// WHAT THE ROW IS AUTHORED AS, READ BEFORE ANYTHING IS SPENT, so a change to
	// the sheet fails here by name rather than as a figure that no longer moves.
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	const FCataclysmPassiveEffectRow* Shield = nullptr;
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		if (Row && Row->Stat == TEXT("max_energy_shield"))
		{
			Shield = Row;
		}
	}
	if (!TestNotNull(TEXT("Hollow Crown has a maximum energy shield row"), Shield))
	{
		return false;
	}
	TestEqual(TEXT("stated as an increase"), Shield->ValueKind,
			  FString(TEXT("increased")));
	TestEqual(TEXT("of four a point"), Shield->ValuePerPoint, 4.0f);
	TestEqual(TEXT("scaled by how many minions are held"), Shield->Scale,
			  FString(TEXT("minions_held")));

	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	const float Bare = Player.AbilitySystem->MaximumEnergyShield();

	// THE RITUALIST IS THE ONE CLASS WITH A SHIELD AT ALL, and every figure below
	// is a share of this one, so a zero here would make them all trivially equal.
	if (!TestTrue(FString::Printf(TEXT("an unspent Ritualist has a shield to "
									   "raise: %.2f"), Bare), Bare > 0.0f))
	{
		return false;
	}

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	Allocation.SetChosenOption(Node, 2);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);

	TestEqual(TEXT("taking the capstone with no minions out changes nothing"),
			  Player.AbilitySystem->MaximumEnergyShield(), Bare, 0.01f);

	for (int32 Summoned = 0; Summoned < 4; ++Summoned)
	{
		ACataclysmMinion::Spawn(
			Player.Character,
			FVector(200.0f * static_cast<float>(Summoned + 1), 0.0f, 0.0f),
			/*Lifetime=*/60.0f, /*bBurns=*/false, /*TypeName=*/TEXT("Imp"));
	}
	if (!TestEqual(TEXT("four minions are held"),
				   UCataclysmCommand::ThingsCommandedBy(Player.Character).Num(), 4))
	{
		return false;
	}

	// FOUR PER CENT EACH, SO SIXTEEN, and the figure is stated here rather than
	// read back from the row: a test that computes its expectation from the
	// thing it is testing passes whatever that thing does.
	const float Raised = Player.AbilitySystem->MaximumEnergyShield();
	TestEqual(FString::Printf(TEXT("and four minions raise the maximum by a "
								   "sixth: %.2f against %.2f"), Raised, Bare),
			  Raised, Bare * 1.16f, 0.01f);

	// AND THE SHIELD CAN REACH IT, which the maximum alone does not show. The
	// clamp in `UCataclysmVitalAttributeSet` asks the same function, so a write
	// far above the top lands exactly on it.
	Player.AbilitySystem->SetNumericAttributeBase(
		Vital::GetEnergyShieldAttribute(), Raised + 1000.0f);
	TestEqual(TEXT("and the shield fills to the raised maximum rather than the "
				   "attribute's"),
			  Player.AbilitySystem->GetNumericAttribute(
				  Vital::GetEnergyShieldAttribute()),
			  Raised, 0.01f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveCrownedOnARealCharacterTest,
	"Cataclysm.Passives.CrownedLowersARealRitualistsMinionReserve",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_keystone_a_kC` Crowned on a real character. Issue #1718.
 *
 * "Each minion reserves 5 less Fervour, never less than 1."
 *
 * THE ROW HOLDS A POSITIVE 5 AND THE READ SITE SUBTRACTS IT. It is not a bonus
 * of -5: `UCataclysmCombatAttributeSet::PreAttributeChange` floors every
 * attribute in that set at zero, so a negative would be stored as zero and the
 * keystone would do nothing at all. The stat names the SIZE of the reduction,
 * which is how the project's other five `_reduction` stats are already spelled.
 */
bool FCataclysmPassiveCrownedOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using Combat = UCataclysmCombatAttributeSet;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRitualist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ritualist with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ritualist_keystone_a_kC"));

	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	if (!TestEqual(TEXT("Crowned grants one stat"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and it is the reduction to what a minion reserves"),
			  Effects[0]->Stat, FString(TEXT("minion_reserve_reduction")));
	TestEqual(TEXT("stated as a flat amount"), Effects[0]->ValueKind,
			  FString(TEXT("flat")));

	// POSITIVE, AND THE SIGN IS THE ASSERTION. A row authored -5 would be
	// stored as zero by the attribute set's floor and this test would read zero
	// with the point spent, so checking the sign here says WHY rather than
	// leaving the reading below unexplained.
	TestEqual(TEXT("of five, positive, because the attribute cannot hold a "
				   "negative"),
			  Effects[0]->ValuePerPoint, 5.0f);
	TestTrue(TEXT("and it is above zero rather than a negative bonus"),
			 Effects[0]->ValuePerPoint > 0.0f);
	TestEqual(TEXT("and carrying no condition"),
			  Effects[0]->Condition, FString());

	const FGameplayAttribute Reduction =
		Combat::GetMinionReserveReductionAttribute();

	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("an unspent Ritualist takes nothing off the reserve"),
			  Player.AbilitySystem->GetNumericAttribute(Reduction), 0.0f,
			  0.001f);

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);

	TestEqual(TEXT("taking Crowned takes five Fervour off what a minion "
				   "reserves"),
			  Player.AbilitySystem->GetNumericAttribute(Reduction), 5.0f,
			  0.001f);

	// AND FIVE IS THE "5 LESS" THE NODE STATES, which takes Subjugate's own
	// thirty to twenty-five. The row holds the difference and never a reserve,
	// so this reads the attribute against the sentence's own figure.
	TestEqual(TEXT("which against Subjugate's own 30 leaves a thrall reserving "
				   "25"),
			  30.0f - Player.AbilitySystem->GetNumericAttribute(Reduction),
			  25.0f, 0.001f);

	Player.State->SetPassiveAllocation(FCataclysmPassiveAllocation(),
									   TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("and giving the point back puts the reserve back"),
			  Player.AbilitySystem->GetNumericAttribute(Reduction), 0.0f,
			  0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveSwarmOnARealCharacterTest,
	"Cataclysm.Passives.TheSwarmGivesARealRitualistAMinionWhereItsKillFell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_keystone_b_kA` The Swarm on a real character. Issue #1718, issue #2787's branch B, and the demonic tree
 * rework of 2026-11-24.
 *
 * "When you or one of your minions kills an enemy, a new minion is summoned where it fell, if your Fervour has room
 * for it."
 *
 * IT WAS "Your minions reserve 12% reduced Fervour", flat 12 on `minion_reserve_percent_less`, from issue #2787 until
 * the rework, which found it a far weaker copy of Crowned (two more imps in 150 Fervour, where Crowned fits fifteen
 * more) and the owner approved the change on 2026-11-24.
 *
 * THE ROW HOLDS 1, a flag, on `kill_summons_minion_where_it_fell`. Read where a kill is heard,
 * `UCataclysmSummonSkill::SummonAtAKillFor`: with the node, a kill of an enemy summons a minion where it fell; without
 * it, nothing. Which kills (a minion's too) and the Wand's kind are `Cataclysm.Swarm.`.
 */
bool FCataclysmPassiveSwarmOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRitualist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ritualist with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ritualist_keystone_b_kA"));

	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	if (!TestEqual(TEXT("The Swarm grants one stat"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and it is the flag that summons a minion at a kill"),
			  Effects[0]->Stat, FString(UCataclysmSummonSkill::KillSummonsMinionStat));
	TestEqual(TEXT("stated as a flat amount"), Effects[0]->ValueKind,
			  FString(TEXT("flat")));
	TestEqual(TEXT("of one"), Effects[0]->ValuePerPoint, 1.0f);
	TestEqual(TEXT("and carrying no condition"),
			  Effects[0]->Condition, FString());

	ACataclysmEnemyCharacter* Enemy =
		World->SpawnActor<ACataclysmEnemyCharacter>(FVector(500.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	Enemy->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
	const FVector Fell(500.0f, 300.0f, 0.0f);

	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestNull(TEXT("an unspent Ritualist's kill summons nothing"),
			 UCataclysmSummonSkill::SummonAtAKillFor(Player.Character, Enemy, Fell));

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	ACataclysmMinion* Summoned = UCataclysmSummonSkill::SummonAtAKillFor(Player.Character, Enemy, Fell);
	TestTrue(TEXT("taking The Swarm summons a minion where the kill fell"),
			 IsValid(Summoned) && FVector::Dist2D(Summoned->GetActorLocation(), Fell) < 1.0);

	Player.State->SetPassiveAllocation(FCataclysmPassiveAllocation(),
									   TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestNull(TEXT("and giving the point back summons nothing again"),
			 UCataclysmSummonSkill::SummonAtAKillFor(Player.Character, Enemy, Fell));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveSpreadingHurtOnARealCharacterTest,
	"Cataclysm.Passives.SpreadingHurtWidensARealRavagersAreaOnlyWhenItCanCrippleOrWeaken",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_basic_c_c0` Spreading Hurt on a real character. Issue #1718.
 *
 * "+4% increased Area of Effect per point for attacks that Cripple or Weaken."
 * Eight points, so 32% at most.
 *
 * THIS ONE CANNOT BE READ OFF AN ATTRIBUTE AND THE OTHER THREE CAN. Its row
 * carries `can_cripple_or_weaken`, and a conditional row is never folded into a
 * gameplay attribute -- it would be stale the moment the character's state
 * moved. So the attribute still reads the plain base with eight points spent,
 * and `StatForSkill` is what answers. A test written the other way would read
 * the base for ever and call a dead node working; issue #1038 is that failure.
 *
 * THE CONDITION IS ABOUT THE ATTACKER AND NOT THE TARGET, which is why it can
 * work on this row at all. An area of effect is decided when the skill goes off,
 * before anything has been hit, so a condition asking what the target carries
 * would be false every time here.
 *
 * A HUNDRED IS THE RAVAGER'S BASE AND IT COMES FROM THE SHARED CLASS LINE.
 * `area_of_effect` is stated only for the Ritualist, at 110, and every other
 * class inherits the `Default` line's 100. Without a base an `increased` row
 * would multiply zero and grant nothing, which is checked below before anything
 * is spent.
 */
bool FCataclysmPassiveSpreadingHurtOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using Combat = UCataclysmCombatAttributeSet;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ravager_basic_c_c0"));
	const FName Stat(TEXT("area_of_effect"));

	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	if (!TestEqual(TEXT("Spreading Hurt grants one stat"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and it is area of effect"), Effects[0]->Stat,
			  FString(TEXT("area_of_effect")));

	// `increased` AND NOT `flat`, WHICH IS THE OPPOSITE OF THE THREE ABOVE.
	// Area of effect has a base of 100, so a flat row would add four percentage
	// points to a hundred instead of four per cent of it.
	TestEqual(TEXT("stated as an increase, because the stat has a base of 100"),
			  Effects[0]->ValueKind, FString(TEXT("increased")));
	TestEqual(TEXT("of four a point"), Effects[0]->ValuePerPoint, 4.0f);
	TestEqual(TEXT("and it is conditioned on being able to Cripple or Weaken"),
			  Effects[0]->Condition, FString(TEXT("can_cripple_or_weaken")));

	const FGameplayAttribute Area = Combat::GetAreaOfEffectAttribute();

	// THE BASE, BEFORE ANYTHING IS SPENT. If this were zero the increase below
	// would multiply nothing and the node would be dead however the row is
	// written.
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("an unspent Ravager stands at the shared base of 100"),
			  Player.AbilitySystem->GetNumericAttribute(Area), 100.0f, 0.001f);

	// THE NODE'S OWN MAXIMUM, so 32% is what a player who committed to it gets.
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 8);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);

	// THE ATTRIBUTE DOES NOT MOVE, AND THAT IS THE POINT RATHER THAN A MISS.
	// A conditional row is never folded into an attribute, so anything reading
	// this one gets the plain base whatever the character has spent.
	TestEqual(TEXT("eight points do not move the attribute, because a "
				   "conditional row is never folded into one"),
			  Player.AbilitySystem->GetNumericAttribute(Area), 100.0f, 0.001f);

	// WITH NO CHANCE TO CRIPPLE OR WEAKEN, THE CONDITION IS FALSE AND THE ROW
	// GRANTS NOTHING. A Ravager that has bought neither ailment is the ordinary
	// case, and it is what says the condition is doing something.
	Player.AbilitySystem->SetNumericAttributeBase(
		Combat::GetCrippleChanceAttribute(), 0.0f);
	Player.AbilitySystem->SetNumericAttributeBase(
		Combat::GetWeakenChanceAttribute(), 0.0f);
	TestEqual(TEXT("with no chance to Cripple or Weaken the row grants "
				   "nothing"),
			  Player.AbilitySystem->StatForSkill(Stat, FGameplayTagContainer(),
												 100.0f),
			  100.0f, 0.001f);

	// AND WITH ONE, THE EIGHT POINTS ARE WORTH 32%.
	Player.AbilitySystem->SetNumericAttributeBase(
		Combat::GetCrippleChanceAttribute(), 25.0f);
	TestEqual(TEXT("a chance to Cripple makes eight points worth 32%"),
			  Player.AbilitySystem->StatForSkill(Stat, FGameplayTagContainer(),
												 100.0f),
			  132.0f, 0.001f);

	// WEAKEN ALONE DOES IT TOO, because the condition asks whether the
	// character can apply EITHER.
	Player.AbilitySystem->SetNumericAttributeBase(
		Combat::GetCrippleChanceAttribute(), 0.0f);
	Player.AbilitySystem->SetNumericAttributeBase(
		Combat::GetWeakenChanceAttribute(), 25.0f);
	TestEqual(TEXT("and a chance to Weaken alone does the same"),
			  Player.AbilitySystem->StatForSkill(Stat, FGameplayTagContainer(),
												 100.0f),
			  132.0f, 0.001f);

	// AND GIVING THE POINTS BACK TAKES THE INCREASE WITH THEM, with the chance
	// left in place so the reading changes for the points and nothing else.
	Player.State->SetPassiveAllocation(FCataclysmPassiveAllocation(),
									   TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	Player.AbilitySystem->SetNumericAttributeBase(
		Combat::GetWeakenChanceAttribute(), 25.0f);
	TestEqual(TEXT("and giving the points back takes the increase away"),
			  Player.AbilitySystem->StatForSkill(Stat, FGameplayTagContainer(),
												 100.0f),
			  100.0f, 0.001f);

	return true;
}

// ---------------------------------------------------------------------------
// THE EIGHT KEYSTONES OF 2026-09-14, ONE TEST EACH. Issue #1515.
//
// WHY THESE EXIST WHEN THE ROW COUNTS ARE ALREADY PINNED. A pinned count says
// the file has nine more rows than it did. It does not say a node grants the
// stat, and it cannot: the pins read the CSV, while the game reads the
// DataTable ASSET built from it. Every test below reads the ASSET, through
// `UCataclysmPassiveTree::EffectsFor`, and then spends a point and reads what
// the character actually has.
//
// SO ALL EIGHT FAIL BEFORE THE ASSET IS REBUILT, and that is the evidence this
// change rests on rather than a guard proof. A data row cannot be broken through
// `prove_cpp_guard`, which refuses a file it does not compile and is right to.
// What can be shown is the pair: eight failing against the old asset, eight
// passing against the new one, with nothing else changed.
//
// SEVEN NODES MOVE AN ATTRIBUTE AND ONE DOES NOT. Unstoppable's two rows carry
// a condition, and a conditioned row is never folded into a gameplay attribute,
// so its test reads through `StatForSkill` and puts a body next to the player
// rather than stating a count.
// ---------------------------------------------------------------------------

namespace CataclysmKeystoneRowTest
{
	using namespace CataclysmFourRowTest;

	/** Centimetres in a metre, so a case can place a body in metres. */
	constexpr float M = 100.0f;

	/** A hostile body, for the one node that counts who is standing near. */
	static ACataclysmEnemyCharacter* SpawnHostile(UWorld* World,
												  const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made =
			World->SpawnActor<ACataclysmEnemyCharacter>(Where,
														FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(
				UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(1'000'000.0f);
			Made->SetAttackDamage(0.0f);
		}
		return Made;
	}
}

// ---------------------------------------------------------------------------
// Every plain row in the three Demonic trees, on a real player. Issue #1755's
// closing count, ruled 2026-09-25.
// ---------------------------------------------------------------------------

namespace CataclysmPlainRowTest
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;

	/**
	 * The fewest plain rows each tree held when this was written, measured on
	 * development b1e1e4b6 with the rule `IsPlain` states: Masochist 59, Ravager
	 * 56, Ritualist 63. A row may be added; a filter that silently skipped rows
	 * would read fewer, and that is what the floor is for.
	 *
	 * THE RAVAGER'S FELL TO 51 ON 2026-10-02, ON PURPOSE. Issue #944 gave the six
	 * Ravager rows that say "on melee hit" -- Wearing Blows' two, Hobbling Blows,
	 * Blunting Blows, Hamstring and Take the Edge Off -- `Type.Melee`, and a row with
	 * a required tag is not plain by `IsPlain` below. Measured from the CSV with that
	 * rule: 57 plain Ravager rows on development 7428484a, 51 after. The six are
	 * checked instead by
	 * `Cataclysm.Passives.TheRavagersOnMeleeHitChancesRollOnAMeleeBlowAndNotOnASpell`.
	 */
	//
	// THE MASOCHIST'S FELL TO 35 ON 2026-11-24, ON PURPOSE. The tree rework the
	// project owner approved that day gave many of its plain rows a condition, a
	// scale or a Min Points ("for every 2 points"), each of which this test
	// skips by `IsPlain`. Counted from the reworked rows by the same rule: the
	// Masochist's plain rows are 35. Those rows are checked by their own tests.
	//
	// AND THE RAVAGER'S TO 43 AND THE RITUALIST'S TO 59, THE SAME DAY AND FOR THE
	// SAME REASON. Counted from the regenerated PassiveEffects.csv by `IsPlain`:
	// the Ravager's crowd, Fervour-held and condition rows (Plated, Thick Blood,
	// Slow to Fall, Braced, Reach, Onset, Hunter's Pace, Sustained Assault and
	// others) and the Ritualist's "At N points:" bonuses and per-minion pacts left
	// the plain set. No Ground Given's `removed` row joined it, which is why the
	// removal branch below exists.
	constexpr int32 FewestMasochist = 35;
	constexpr int32 FewestRavager = 43;
	constexpr int32 FewestRitualist = 59;

	/**
	 * A row with no condition, no scale, no required tag, no capstone option and
	 * no Min Points.
	 *
	 * NO MIN POINTS since #2127, which gave Scarred Plate's crowd control
	 * resistance row `MinPoints` 4: such a row pays its figure once from that many
	 * points rather than per point, so "figure times the points" is not what it
	 * does. It skips one Ravager row today, and the two rows with Min Points are
	 * covered by `Cataclysm.AtPointsRows.*`.
	 */
	bool IsPlain(const FCataclysmPassiveEffectRow& Row)
	{
		return Row.Condition.IsEmpty() && Row.Scale.IsEmpty()
			&& Row.RequiredTags.IsEmpty() && Row.Option == 0 && Row.MinPoints == 0;
	}

	/** A stat's recorded line, through the pipeline with no state in hand. */
	FCataclysmStatBreakdown LineOf(const FRealCharacter& Player, const FString& Stat)
	{
		const FCataclysmStatInputs* Inputs =
			Player.AbilitySystem->GetStatInputs(FName(*Stat));
		return Inputs
			? UCataclysmStatPipeline::Evaluate(Inputs->Base, Inputs->Modifiers,
											   FGameplayTagContainer(),
											   FCataclysmStatConditions())
			: FCataclysmStatBreakdown();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEveryPlainDemonicRowTest,
	"Cataclysm.PlainRows.EveryPlainDemonicRowReachesARealPlayerAtItsFigureTimesThePoints",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Every row in the Masochist, Ravager and Ritualist trees that carries no
 * condition, scale, required tag or capstone option -- a plain "+2% increased
 * Armor per point" -- spent in full on a real player of its tree.
 *
 * WHAT IT ASSERTS, AND IN WHICH BUCKET. The node's points are spent alone on a
 * real player, the equipment refreshes its attributes the way the game does,
 * and the stat's own recorded line is read through the pipeline. Against the
 * same player with nothing spent, it must have moved by the row's figure times
 * the points in the row's own bucket: the flat sum for `flat`, the sum of
 * increases for `increased`, the multiplier by (1 + figure / 100) for `more`.
 * So a row that is missing, misspelt, of the wrong figure or the wrong kind, or
 * that does not reach a real player at all, fails here, named.
 *
 * ITS SCOPE IS PRINTED AND FLOORED. The number of rows checked per tree is
 * logged, and must be at least the count measured when this was written.
 */
bool FCataclysmEveryPlainDemonicRowTest::RunTest(const FString&)
{
	using namespace CataclysmPlainRowTest;

	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable)
		|| !TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	// EACH TREE'S PLAIN ROWS, GROUPED BY NODE, so each node is spent once.
	TMap<FString, TMap<FName, TArray<const FCataclysmPassiveEffectRow*>>> ByTree;
	TMap<FName, int32> MaxPointsOf;
	for (const TPair<FName, uint8*>& Pair : EffectTable->GetRowMap())
	{
		const auto* Row = reinterpret_cast<const FCataclysmPassiveEffectRow*>(Pair.Value);
		if (!Row || !IsPlain(*Row))
		{
			continue;
		}
		const FName Node(*Row->Node);
		const FCataclysmPassiveNodeRow* NodeRow =
			NodeTable->FindRow<FCataclysmPassiveNodeRow>(Node, TEXT("plain rows"), false);
		if (!NodeRow)
		{
			AddError(FString::Printf(TEXT("%s names the node %s, which the node table "
										  "does not hold"),
									 *Pair.Key.ToString(), *Row->Node));
			continue;
		}
		if (NodeRow->Tree != TEXT("Masochist") && NodeRow->Tree != TEXT("Ravager")
			&& NodeRow->Tree != TEXT("Ritualist"))
		{
			continue;
		}
		ByTree.FindOrAdd(NodeRow->Tree).FindOrAdd(Node).Add(Row);
		MaxPointsOf.Add(Node, NodeRow->MaxPoints);
	}

	const TMap<FString, int32> Fewest = {{TEXT("Masochist"), FewestMasochist},
										 {TEXT("Ravager"), FewestRavager},
										 {TEXT("Ritualist"), FewestRitualist}};

	for (const TPair<FString, int32>& Tree : Fewest)
	{
		FScopedPlayerClass AsClass(*Tree.Key);
		if (!TestTrue(*FString::Printf(TEXT("the %s class console variable exists"),
									   *Tree.Key),
					  AsClass.IsUsable()))
		{
			continue;
		}
		UWorld* World = MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FRealCharacter Player = Spawn(World);
		if (!TestTrue(*FString::Printf(TEXT("a possessed %s"), *Tree.Key),
					  Player.IsComplete()))
		{
			continue;
		}

		const auto Take = [&Player](const FCataclysmPassiveAllocation& Allocation)
		{
			Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
			Player.Equipment->RefreshAttributes(Player.AbilitySystem);
		};

		int32 Checked = 0;
		const TMap<FName, TArray<const FCataclysmPassiveEffectRow*>>* Nodes =
			ByTree.Find(Tree.Key);
		if (Nodes)
		{
			for (const TPair<FName, TArray<const FCataclysmPassiveEffectRow*>>& Node : *Nodes)
			{
				const int32 Points = MaxPointsOf.FindRef(Node.Key);
				Take(FCataclysmPassiveAllocation());
				TMap<FString, FCataclysmStatBreakdown> Before;
				for (const FCataclysmPassiveEffectRow* Row : Node.Value)
				{
					Before.Add(Row->Stat, LineOf(Player, Row->Stat));
				}

				FCataclysmPassiveAllocation Spent;
				Spent.Add(Node.Key, Points);
				Take(Spent);

				for (const FCataclysmPassiveEffectRow* Row : Node.Value)
				{
					++Checked;
					const FCataclysmStatBreakdown& Was = Before.FindChecked(Row->Stat);
					const FCataclysmStatBreakdown Now = LineOf(Player, Row->Stat);
					const float Figure = Row->ValuePerPoint * Points;
					const FString Named = FString::Printf(
						TEXT("%s (%s %s %g a point, %d points)"), *Node.Key.ToString(),
						*Row->Stat, *Row->ValueKind, Row->ValuePerPoint, Points);

					if (Row->ValueKind.Equals(TEXT("flat"), ESearchCase::IgnoreCase))
					{
						TestEqual(*FString::Printf(TEXT("%s adds %g flat"), *Named, Figure),
								  Now.Flat - Was.Flat, Figure, 0.001f);
					}
					else if (Row->ValueKind.Equals(TEXT("more"), ESearchCase::IgnoreCase))
					{
						TestEqual(*FString::Printf(TEXT("%s multiplies by %g"), *Named,
												   1.0f + Figure / 100.0f),
								  Was.MoreMultiplier > 0.0f
									  ? Now.MoreMultiplier / Was.MoreMultiplier
									  : -1.0f,
								  1.0f + Figure / 100.0f, 0.0001f);
					}
					// A REMOVAL TAKES THE STAT TO NOTHING, WHATEVER THE POINTS. Issue
					// #1791. Its figure is not read, so "figure times the points" is
					// not what it does: the line counts one more removal and reads
					// nought. The first plain one is No Ground Given's, since the
					// Demonic tree rework of 2026-11-24.
					else if (Row->ValueKind.Equals(TEXT("removed"), ESearchCase::IgnoreCase))
					{
						TestTrue(*FString::Printf(TEXT("%s counts one more removal"), *Named),
								 Now.RemovedCount > Was.RemovedCount);
						TestEqual(*FString::Printf(TEXT("%s takes the stat to nothing"), *Named),
								  Now.Final, 0.0f, 0.0001f);
					}
					else
					{
						TestEqual(*FString::Printf(TEXT("%s adds %g to the increases"),
												   *Named, Figure),
								  Now.SumOfIncreases - Was.SumOfIncreases, Figure, 0.001f);
					}
				}
			}
		}

		AddInfo(FString::Printf(TEXT("%s: %d plain rows checked, at least %d expected"),
								*Tree.Key, Checked, Tree.Value));
		TestTrue(*FString::Printf(TEXT("the %s tree checked at least %d plain rows: %d"),
								  *Tree.Key, Tree.Value, Checked),
				 Checked >= Tree.Value);
	}
	return true;
}

// --- the three energy-shield keystones -------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveWardedOnARealCharacterTest,
	"Cataclysm.Passives.WardedLetsARealRitualistsShieldTakeWhatWouldBypassIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ritualist_keystone_c_kA` Warded: "Your Energy Shield absorbs damage that
 *  would bypass it." (the owner's choice of 2026-11-26). A flag, so the row
 *  holds 1. */
bool FCataclysmPassiveWardedOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmKeystoneRowTest;
	using Combat = UCataclysmCombatAttributeSet;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRitualist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ritualist with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ritualist_keystone_c_kA"));
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	if (!TestEqual(TEXT("Warded grants one stat"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and it is whether the shield absorbs damage that would bypass it (the owner, 2026-11-26)"),
			  Effects[0]->Stat,
			  FString(UCataclysmDamageCalculation::ShieldAbsorbsWhatBypassesItStat));
	TestEqual(TEXT("stated as a flat flag"), Effects[0]->ValueKind,
			  FString(TEXT("flat")));
	TestEqual(TEXT("of one, because a flag is on or off"),
			  Effects[0]->ValuePerPoint, 1.0f);
	TestEqual(TEXT("and carrying no condition"), Effects[0]->Condition,
			  FString());

	const FGameplayAttribute Flag =
		Combat::GetShieldAbsorbsWhatBypassesItAttribute();
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("an unspent Ritualist's shield lets past what would bypass it"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 0.0f, 0.001f);

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("taking Warded turns the flag on"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 1.0f, 0.001f);

	Player.State->SetPassiveAllocation(FCataclysmPassiveAllocation(),
									   TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("and giving the point back turns it off"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveAblativeOnARealCharacterTest,
	"Cataclysm.Passives.AblativeRechargesARealRitualistsShieldWhileDamaged",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ritualist_keystone_c_kB` Ablative: "Your Energy Shield recharges while you
 *  are taking damage, at half its usual rate." The half is in the code; the row
 *  is the flag that turns the rule on. */
bool FCataclysmPassiveAblativeOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmKeystoneRowTest;
	using Combat = UCataclysmCombatAttributeSet;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRitualist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ritualist with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ritualist_keystone_c_kB"));
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	if (!TestEqual(TEXT("Ablative grants one stat"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and it is whether the shield recharges while damaged"),
			  Effects[0]->Stat,
			  FString(UCataclysmRegeneration::ShieldRechargesWhileDamagedStat));
	TestEqual(TEXT("stated as a flat flag"), Effects[0]->ValueKind,
			  FString(TEXT("flat")));
	TestEqual(TEXT("of one"), Effects[0]->ValuePerPoint, 1.0f);
	TestEqual(TEXT("and carrying no condition"), Effects[0]->Condition,
			  FString());

	const FGameplayAttribute Flag =
		Combat::GetShieldRechargesWhileDamagedAttribute();
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("an unspent Ritualist's shield waits out the delay"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 0.0f, 0.001f);

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("taking Ablative turns the flag on"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 1.0f, 0.001f);

	Player.State->SetPassiveAllocation(FCataclysmPassiveAllocation(),
									   TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("and giving the point back turns it off"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveLongGameOnARealCharacterTest,
	"Cataclysm.Passives.TheLongGameFeedsARealRitualistsShieldFromMana",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ritualist_keystone_d_kA` The Long Game: "Your Mana Regeneration also
 *  restores your Energy Shield, at half its rate." */
bool FCataclysmPassiveLongGameOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmKeystoneRowTest;
	using Combat = UCataclysmCombatAttributeSet;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRitualist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ritualist with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ritualist_keystone_d_kA"));
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	if (!TestEqual(TEXT("The Long Game grants one stat"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and it is whether mana regeneration feeds the shield"),
			  Effects[0]->Stat,
			  FString(UCataclysmRegeneration::ManaRegenRestoresShieldStat));
	TestEqual(TEXT("stated as a flat flag"), Effects[0]->ValueKind,
			  FString(TEXT("flat")));
	TestEqual(TEXT("of one"), Effects[0]->ValuePerPoint, 1.0f);
	TestEqual(TEXT("and carrying no condition"), Effects[0]->Condition,
			  FString());

	const FGameplayAttribute Flag = Combat::GetManaRegenRestoresShieldAttribute();
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("an unspent Ritualist's mana regeneration feeds mana"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 0.0f, 0.001f);

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("taking The Long Game turns the flag on"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 1.0f, 0.001f);

	Player.State->SetPassiveAllocation(FCataclysmPassiveAllocation(),
									   TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("and giving the point back turns it off"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 0.0f, 0.001f);
	return true;
}

// --- the two Ravager keystones that forbid a defence -----------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveIronhideOnARealCharacterTest,
	"Cataclysm.Passives.IronhideKeepsARealRavagersArmourFromBeingIgnored",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ravager_keystone_spine_001` Ironhide: "Your Armor cannot be ignored, and
 *  Overwhelm takes only half as much from it."
 *
 *  TWO ROWS SINCE THE RAVAGER TREE REWORK OF 2026-11-24, one per clause, so the
 *  penetration row is found by its stat rather than by its place. The second,
 *  `armor_overwhelm_halved`, is asserted here as authored and measured by
 *  `Cataclysm.IronhideOverwhelm.`. */
bool FCataclysmPassiveIronhideOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmKeystoneRowTest;
	using Combat = UCataclysmCombatAttributeSet;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ravager_keystone_spine_001"));
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	if (!TestEqual(TEXT("Ironhide grants two stats, one per clause"), Effects.Num(), 2))
	{
		return false;
	}
	const FCataclysmPassiveEffectRow* const* PenetrationFound = Effects.FindByPredicate(
		[](const FCataclysmPassiveEffectRow* Row)
		{
			return Row->Stat == FString(UCataclysmDamageCalculation::ArmorPenetrationSuppressedStat);
		});
	const FCataclysmPassiveEffectRow* const* OverwhelmFound = Effects.FindByPredicate(
		[](const FCataclysmPassiveEffectRow* Row)
		{
			return Row->Stat == FString(UCataclysmDamageCalculation::ArmorOverwhelmHalvedStat);
		});
	if (!TestNotNull(TEXT("one of them is whether armour penetration is refused"), PenetrationFound)
		|| !TestNotNull(TEXT("and the other whether Overwhelm is halved on armour"), OverwhelmFound))
	{
		return false;
	}
	const FCataclysmPassiveEffectRow* Penetration = *PenetrationFound;
	TestEqual(TEXT("stated as a flat flag"), Penetration->ValueKind,
			  FString(TEXT("flat")));
	TestEqual(TEXT("of one"), Penetration->ValuePerPoint, 1.0f);
	TestEqual(TEXT("and carrying no condition"), Penetration->Condition,
			  FString());
	TestEqual(TEXT("the Overwhelm row is a flat flag of one too"), (*OverwhelmFound)->ValueKind,
			  FString(TEXT("flat")));
	TestEqual(TEXT("of one"), (*OverwhelmFound)->ValuePerPoint, 1.0f);

	const FGameplayAttribute Flag =
		Combat::GetArmorPenetrationSuppressedAttribute();
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("an unspent Ravager's armour can be ignored like anyone's"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 0.0f, 0.001f);

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("taking Ironhide turns the flag on"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 1.0f, 0.001f);

	Player.State->SetPassiveAllocation(FCataclysmPassiveAllocation(),
									   TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("and giving the point back turns it off"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveEverySwingOnARealCharacterTest,
	"Cataclysm.Passives.EverySwingLandsStopsARealRavagersMeleeBeingEvaded",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ravager_keystone_spine_002` Every Swing Lands, first clause: "Your melee
 *  attacks cannot be evaded." The arc is not built and this says nothing of it. */
bool FCataclysmPassiveEverySwingOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmKeystoneRowTest;
	using Combat = UCataclysmCombatAttributeSet;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ravager_keystone_spine_002"));
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	// TWO ROWS SINCE THE ARC WAS BUILT, one per clause, so the evasion row is
	// found by its stat rather than by its place. Issue #1515.
	if (!TestEqual(TEXT("Every Swing Lands grants two stats"), Effects.Num(), 2))
	{
		return false;
	}
	const FCataclysmPassiveEffectRow* const* Found = Effects.FindByPredicate(
		[](const FCataclysmPassiveEffectRow* Row)
		{
			return Row->Stat == FString(UCataclysmDamageCalculation::MeleeEvasionSuppressedStat);
		});
	if (!TestNotNull(TEXT("one of them is whether melee evasion is refused"), Found))
	{
		return false;
	}
	const FCataclysmPassiveEffectRow* Evasion = *Found;
	TestEqual(TEXT("stated as a flat flag"), Evasion->ValueKind,
			  FString(TEXT("flat")));
	TestEqual(TEXT("of one"), Evasion->ValuePerPoint, 1.0f);
	TestEqual(TEXT("and carrying no condition"), Evasion->Condition,
			  FString());

	const FGameplayAttribute Flag = Combat::GetMeleeEvasionSuppressedAttribute();
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("an unspent Ravager's melee can be evaded like anyone's"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 0.0f, 0.001f);

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("taking Every Swing Lands turns the flag on"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 1.0f, 0.001f);

	Player.State->SetPassiveAllocation(FCataclysmPassiveAllocation(),
									   TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("and giving the point back turns it off"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 0.0f, 0.001f);
	return true;
}

// --- the three that move a crowd control or movement stat ------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveNothingMovesYouOnARealCharacterTest,
	"Cataclysm.Passives.NothingMovesYouHalvesCrowdControlOnARealRavager",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ravager_keystone_a_kB` Nothing Moves You, first clause: "Crowd control
 *  effects on you last half as long." Fifty is that half, by the arithmetic
 *  `AfterCrowdControlResistance` already uses.
 *
 *  THE NODE HAS TWO ROWS NOW, one per clause, so this looks its row up BY
 *  STAT NAME rather than taking the first. The second clause -- a stun ending
 *  when the character kills the enemy that applied it -- is
 *  `Ravager_keystone_a_kB#2` and is checked by
 *  `NothingMovesYouGrantsTheEndOnApplierDeathFlagOnARealRavager`.
 *
 *  THIS SAID THE SECOND CLAUSE "IS NOT BUILT" AND ASSERTED ONE ROW. Both were
 *  true when written and both stopped being true in the change that built it;
 *  the whole-suite run is what said so, with 'Expected ... to be 1, but it was
 *  2'. A positional Effects[0] would have gone on passing silently against
 *  whichever row the table happened to return first. */
bool FCataclysmPassiveNothingMovesYouOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmKeystoneRowTest;
	using Combat = UCataclysmCombatAttributeSet;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ravager_keystone_a_kB"));
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	// FOUR ROWS SINCE THE RAVAGER TREE REWORK OF 2026-11-24: the two clauses
	// below, and the third sentence's two, "While you have 50 or more Fervour,
	// no crowd control can be applied to you" -- crowd control resistance 100
	// and the movement speed flag under `class_resource_points_at_least` 50,
	// Unstoppable's shape. A real Ravager here holds no Fervour, so the third
	// sentence is not in force and every figure below is the first clause's.
	if (!TestEqual(TEXT("Nothing Moves You grants four rows, two clauses and the "
						"third sentence's two"),
				   Effects.Num(), 4))
	{
		return false;
	}

	// BY STAT NAME AND CONDITION, NOT BY POSITION. The table's order is not
	// something this test may rely on, and two rows name crowd control
	// resistance now: the unconditioned fifty is the halving.
	const FCataclysmPassiveEffectRow* Halving = nullptr;
	const FCataclysmPassiveEffectRow* Immunity = nullptr;
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		if (Row && Row->Stat ==
				FString(UCataclysmSkillEffects::CrowdControlResistanceStat))
		{
			(Row->Condition.IsEmpty() ? Halving : Immunity) = Row;
		}
	}
	if (TestNotNull(TEXT("the third sentence's resistance row is there"), Immunity))
	{
		TestEqual(TEXT("a whole hundred"), Immunity->ValuePerPoint, 100.0f);
		TestEqual(TEXT("while 50 or more Fervour is held"), Immunity->Condition,
				  FString(TEXT("class_resource_points_at_least")));
		TestEqual(TEXT("fifty of it"), Immunity->ConditionValue, 50.0f);
	}
	if (!TestNotNull(TEXT("one of them is crowd control resistance"), Halving))
	{
		return false;
	}
	TestEqual(TEXT("stated as a flat amount, because the stat has no base"),
			  Halving->ValueKind, FString(TEXT("flat")));
	TestEqual(TEXT("of fifty, which is what 'half as long' means"),
			  Halving->ValuePerPoint, 50.0f);
	TestEqual(TEXT("and carrying no condition"), Halving->Condition,
			  FString());

	const FGameplayAttribute Resistance =
		Combat::GetCrowdControlResistanceAttribute();
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	const float Before =
		Player.AbilitySystem->GetNumericAttribute(Resistance);

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("taking Nothing Moves You adds fifty resistance"),
			  Player.AbilitySystem->GetNumericAttribute(Resistance),
			  Before + 50.0f, 0.001f);

	// AND FIFTY IS HALF **OF WHAT IS LEFT**, THROUGH THE FUNCTION THAT SCALES
	// THE EFFECT rather than by arithmetic repeated here.
	//
	// THE CLASS LINE ALREADY GRANTS SOME AND THE FIRST VERSION OF THIS TEST
	// ASSUMED IT DID NOT. game/Data/ClassStats.csv gives a Ravager
	// crowd_control_resistance 5 plus 0.15 a level, so a real one carries
	// 7.85 before a point is spent and a three second stun is already 2.76.
	// The node's promise is fifty MORE, so the reading has to be worked from
	// what the character had rather than from zero.
	if (!TestTrue(TEXT("a Ravager carries some resistance from its class line, "
					   "which is why nothing below is written as an absolute"),
				  Before > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("which shortens a three second stun by fifty points more "
				   "than the class line alone"),
			  UCataclysmSkillEffects::AfterCrowdControlResistance(
				  Player.Character, 3.0f),
			  3.0f * (1.0f - (Before + 50.0f) / 100.0f), 0.01f);

	Player.State->SetPassiveAllocation(FCataclysmPassiveAllocation(),
									   TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("and giving the point back leaves only what the class line "
				   "grants"),
			  UCataclysmSkillEffects::AfterCrowdControlResistance(
				  Player.Character, 3.0f),
			  3.0f * (1.0f - Before / 100.0f), 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveRelentlessOnARealCharacterTest,
	"Cataclysm.Passives.RelentlessStopsARealRavagersSpeedBeingReduced",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ravager_keystone_d_kA` Relentless: "Your Movement Speed and Attack Speed
 *  cannot be reduced by any effect, and you gain 1% increased Attack Speed for
 *  every 2% increased Movement Speed you have."
 *
 *  THREE ROWS SINCE THE RAVAGER TREE REWORK OF 2026-11-24, found by stat: the
 *  movement flag this test turns on and off, the attack speed flag, and the
 *  attack speed scaled by `increased_movement_speed`. The last two are measured
 *  by `Cataclysm.Relentless.`. */
bool FCataclysmPassiveRelentlessOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmKeystoneRowTest;
	using Combat = UCataclysmCombatAttributeSet;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ravager_keystone_d_kA"));
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	if (!TestEqual(TEXT("Relentless grants three rows"), Effects.Num(), 3))
	{
		return false;
	}
	const auto RowFor = [&Effects](const TCHAR* Stat) -> const FCataclysmPassiveEffectRow*
	{
		const FCataclysmPassiveEffectRow* const* Found = Effects.FindByPredicate(
			[Stat](const FCataclysmPassiveEffectRow* Row) { return Row->Stat == FString(Stat); });
		return Found ? *Found : nullptr;
	};
	const FCataclysmPassiveEffectRow* Movement =
		RowFor(ACataclysmPlayerCharacter::MovementSpeedReductionSuppressedStat);
	const FCataclysmPassiveEffectRow* AttackFlag =
		RowFor(UCataclysmBasicAttack::AttackSpeedReductionSuppressedStat);
	const FCataclysmPassiveEffectRow* PerMovement = RowFor(TEXT("attack_speed"));
	if (!TestNotNull(TEXT("one is whether a movement speed reduction is refused"), Movement)
		|| !TestNotNull(TEXT("one whether an attack speed reduction is"), AttackFlag)
		|| !TestNotNull(TEXT("and one is attack speed"), PerMovement))
	{
		return false;
	}
	TestEqual(TEXT("stated as a flat flag"), Movement->ValueKind,
			  FString(TEXT("flat")));
	TestEqual(TEXT("of one"), Movement->ValuePerPoint, 1.0f);
	TestEqual(TEXT("and carrying no condition, unlike Unstoppable's"),
			  Movement->Condition, FString());
	TestEqual(TEXT("the attack speed flag is a flat one too"), AttackFlag->ValuePerPoint, 1.0f);
	TestEqual(TEXT("and the attack speed row is 1% increased"), PerMovement->ValueKind,
			  FString(TEXT("increased")));
	TestEqual(TEXT("of one"), PerMovement->ValuePerPoint, 1.0f);
	TestEqual(TEXT("for every 2% increased movement speed"), PerMovement->Scale,
			  FString(TEXT("increased_movement_speed")));
	TestEqual(TEXT("a step of two"), PerMovement->ScaleStep, 2.0f);

	const FGameplayAttribute Flag =
		Combat::GetMovementSpeedReductionSuppressedAttribute();
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("an unspent Ravager can be slowed like anyone"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 0.0f, 0.001f);

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("taking Relentless turns the flag on"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 1.0f, 0.001f);

	Player.State->SetPassiveAllocation(FCataclysmPassiveAllocation(),
									   TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("and giving the point back turns it off"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 0.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// Three Ritualist spell damage rows, each shown through its real row.
// Issue #1755.
//
// ATTENDANT AND UNBROKEN FOCUS HAD ROWS AND NO TEST; Cold Reading was tested
// only with its modifier built by hand (`CataclysmEnergyShieldFullTests.cpp`).
// Each of these spends real points on a real Ritualist, sets up the state the
// row asks about the way the game does, and reads through `SpellDamageOf`,
// which every spell's hit asks.
// ---------------------------------------------------------------------------

namespace CataclysmRitualistRowTest
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;

	constexpr float M = 100.0f;

	/** Points in one node, or none when `Points` is zero. */
	void Take(FRealCharacter& Player, const TCHAR* Node, int32 Points)
	{
		FCataclysmPassiveAllocation Allocation;
		if (Points > 0)
		{
			Allocation.Add(FName(Node), Points);
		}
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	}

	/** Spell damage as a spell's hit asks for it, with no target in hand. */
	float Spell(const FRealCharacter& Player)
	{
		return UCataclysmSkillEffects::SpellDamageOf(
			Player.AbilitySystem, FGameplayTagContainer());
	}

	/** The unconditioned, unscaled increases spell damage carries, in percent. */
	float PlainIncreases(const FRealCharacter& Player)
	{
		float Sum = 0.0f;
		if (const FCataclysmStatInputs* Inputs =
				Player.AbilitySystem->GetStatInputs(FName(TEXT("spell_damage"))))
		{
			for (const FCataclysmStatModifier& Modifier : Inputs->Modifiers)
			{
				if (Modifier.Bucket == ECataclysmStatBucket::Increased
					&& Modifier.Condition == ECataclysmStatCondition::Always
					&& Modifier.Scale == ECataclysmStatScale::Fixed)
				{
					Sum += Modifier.Value;
				}
			}
		}
		return Sum;
	}

	/** What `Extra` percent more increased spell damage makes of a reading. */
	float Ratio(float Others, float Extra)
	{
		return (1.0f + (Others + Extra) / 100.0f) / (1.0f + Others / 100.0f);
	}

	bool Ready(FAutomationTestBase& Test, const FRealCharacter& Player)
	{
		if (!Test.TestTrue(TEXT("a possessed Ritualist with an effect table"),
						   Player.IsComplete()))
		{
			Test.AddError(TEXT("If the effect table is what is missing, run  python "
							   "tools/run_editor_python.py "
							   "tools/generate_datatable_assets.py"));
			return false;
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveAttendantOnARealCharacterTest,
	"Cataclysm.RitualistRows.AttendantRaisesARealRitualistsSpellDamageForEachMinion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ritualist_basic_spine_010` Attendant: "+1% increased Spell Damage per point
 *  for each minion you have." Six points, 6% a minion. One minion against three
 *  is what separates "for each" from "while you have one". */
bool FCataclysmPassiveAttendantOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmRitualistRowTest;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRitualist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!Ready(*this, Player))
	{
		return false;
	}

	Take(Player, TEXT("Ritualist_basic_spine_010"), 6);
	const float None = Spell(Player);
	if (!TestTrue(TEXT("the Ritualist has spell damage to raise"), None > 0.0f))
	{
		return false;
	}
	const float Others = PlainIncreases(Player);

	const FVector Here = Player.Character->GetActorLocation();
	if (!TestNotNull(TEXT("a first minion"),
					 ACataclysmMinion::Spawn(Player.Character,
											 Here + FVector(3.0f * M, 0.0f, 0.0f), 60.0f,
											 false)))
	{
		return false;
	}
	TestEqual(TEXT("one minion: 6% more increased"), Spell(Player) / None,
			  Ratio(Others, 6.0f), 0.0001f);

	if (!TestNotNull(TEXT("a second minion"),
					 ACataclysmMinion::Spawn(Player.Character,
											 Here + FVector(4.0f * M, 0.0f, 0.0f), 60.0f,
											 false))
		|| !TestNotNull(TEXT("and a third"),
						ACataclysmMinion::Spawn(Player.Character,
												Here + FVector(5.0f * M, 0.0f, 0.0f),
												60.0f, false)))
	{
		return false;
	}
	TestEqual(TEXT("three minions: 18%"), Spell(Player) / None, Ratio(Others, 18.0f),
			  0.0001f);

	// NONE WAS READ WITH THE POINTS AND NO MINION, which is also what the
	// points given back and three minions must read.
	Take(Player, TEXT("Ritualist_basic_spine_010"), 0);
	TestEqual(TEXT("and with the points given back, three minions add nothing"),
			  Spell(Player), None, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveUnbrokenFocusOnARealCharacterTest,
	"Cataclysm.RitualistRows.UnbrokenFocusRaisesARealRitualistsSpellDamageAfterTwoSecondsStill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_basic_d_b2` Unbroken Focus: "+2% increased Spell Damage per point
 * while you have not moved for 2 seconds." Six points, 12%.
 *
 * A STEP IS TAKEN, THEN THE CLOCK RUNS, as `CataclysmMovement.cpp` records one:
 * nothing at 1.5 seconds still, the bonus at 2.5, and a new step takes it away
 * at once.
 */
bool FCataclysmPassiveUnbrokenFocusOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmRitualistRowTest;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRitualist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!Ready(*this, Player))
	{
		return false;
	}

	Take(Player, TEXT("Ritualist_basic_d_b2"), 6);
	const float Others = PlainIncreases(Player);

	Player.AbilitySystem->NoteMovedMetres(1.0f);
	const float JustMoved = Spell(Player);
	if (!TestTrue(TEXT("the Ritualist has spell damage to raise"), JustMoved > 0.0f))
	{
		return false;
	}

	CataclysmTestWorld::RunClock(World, 1.5f);
	TestEqual(TEXT("1.5 seconds still is not 2: nothing"), Spell(Player) / JustMoved,
			  1.0f, 0.0001f);

	CataclysmTestWorld::RunClock(World, 1.0f);
	TestTrue(TEXT("the clock says it has stood still for at least 2 seconds"),
			 Player.AbilitySystem->SecondsSinceMoved() >= 2.0f);
	TestEqual(TEXT("2.5 seconds still: 12% more increased"), Spell(Player) / JustMoved,
			  Ratio(Others, 12.0f), 0.0001f);

	Player.AbilitySystem->NoteMovedMetres(1.0f);
	TestEqual(TEXT("and a step taken removes it at once"), Spell(Player) / JustMoved,
			  1.0f, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveColdReadingOnARealCharacterTest,
	"Cataclysm.RitualistRows.ColdReadingRaisesARealRitualistsSpellDamageOnlyWithAFullShield",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_basic_c_a2` Cold Reading: "+2% increased Spell Damage per point
 * while your Energy Shield is full." Eight points, 16%.
 *
 * ONE SHORT OF THE TOP IS THE CONTROL, which is what a threshold read as
 * "nearly full" gets wrong. The Ritualist's own maximum is read, not stated.
 */
bool FCataclysmPassiveColdReadingOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmRitualistRowTest;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRitualist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!Ready(*this, Player))
	{
		return false;
	}

	Take(Player, TEXT("Ritualist_basic_c_a2"), 8);
	const float Others = PlainIncreases(Player);
	const float Maximum = Player.AbilitySystem->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute());
	if (!TestTrue(TEXT("a Ritualist has an energy shield bar"), Maximum > 1.0f))
	{
		return false;
	}
	const auto HoldShield = [&](float Held)
	{
		Player.AbilitySystem->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), Held);
		return Player.AbilitySystem->GetNumericAttribute(
			UCataclysmVitalAttributeSet::GetEnergyShieldAttribute());
	};

	if (!TestEqual(TEXT("the shield is one short of the top"), HoldShield(Maximum - 1.0f),
				   Maximum - 1.0f, 0.001f))
	{
		return false;
	}
	const float Short = Spell(Player);

	if (!TestEqual(TEXT("the shield is full"), HoldShield(Maximum), Maximum, 0.001f))
	{
		return false;
	}
	TestEqual(TEXT("a full shield: 16% more increased than one short"),
			  Spell(Player) / Short, Ratio(Others, 16.0f), 0.0001f);

	HoldShield(0.0f);
	TestEqual(TEXT("and a broken shield grants nothing"), Spell(Player) / Short, 1.0f,
			  0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveUnstoppableOnARealCharacterTest,
	"Cataclysm.Passives.UnstoppableGrantsARealRavagerBothStatsOnlyWhileCrowded",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_keystone_spine_003` Unstoppable, and it is the only one of the eight
 * with TWO rows: "You cannot be stunned, slowed, knocked back or knocked down
 * while an enemy is within 4 metres of you."
 *
 * THE ATTRIBUTES DO NOT MOVE AND THAT IS THE POINT RATHER THAN A MISS. Both rows
 * carry a condition, and a conditioned row is never folded into a gameplay
 * attribute, so this reads through `StatForSkill` instead.
 *
 * A BODY IS SPAWNED RATHER THAN A COUNT STATED. Nothing here tells the pipeline
 * how many enemies are near; a hostile character is placed and the game
 * measures. A test that supplies the missing step proves nothing.
 */
bool FCataclysmPassiveUnstoppableOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmKeystoneRowTest;
	using Combat = UCataclysmCombatAttributeSet;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ravager_keystone_spine_003"));
	const FName Resistance(UCataclysmSkillEffects::CrowdControlResistanceStat);
	const FName SpeedFlag(
		ACataclysmPlayerCharacter::MovementSpeedReductionSuppressedStat);

	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	if (!TestEqual(TEXT("Unstoppable grants TWO stats, one sentence apiece"),
				   Effects.Num(), 2))
	{
		return false;
	}
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		TestEqual(TEXT("each row is conditioned on an enemy being in reach"),
				  Row->Condition, FString(TEXT("enemies_in_reach_at_least")));
		TestEqual(TEXT("asking for one enemy"), Row->ConditionValue, 1.0f);
		TestEqual(TEXT("within four metres"), Row->ReachMetres, 4.0f);
		TestEqual(TEXT("and stated flat"), Row->ValueKind,
				  FString(TEXT("flat")));
	}

	// WHAT THE CHARACTER CARRIES BEFORE A POINT IS SPENT, READ RATHER THAN
	// ASSUMED TO BE ZERO. The first version of this test assumed zero and
	// failed at 7.85: game/Data/ClassStats.csv grants a Ravager
	// crowd_control_resistance 5 plus 0.15 a level. Every reading below is a
	// difference from this, so the test survives that line being retuned.
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	const float Carried = Player.AbilitySystem->GetNumericAttribute(
		Combat::GetCrowdControlResistanceAttribute());

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);

	// NEITHER ATTRIBUTE MOVES, because a conditioned row is never folded in.
	TestEqual(TEXT("the crowd control resistance attribute does not move"),
			  Player.AbilitySystem->GetNumericAttribute(
				  Combat::GetCrowdControlResistanceAttribute()),
			  Carried, 0.001f);
	TestEqual(TEXT("and neither does the movement flag"),
			  Player.AbilitySystem->GetNumericAttribute(
				  Combat::GetMovementSpeedReductionSuppressedAttribute()),
			  0.0f, 0.001f);

	// ALONE, THE CONDITION IS FALSE AND BOTH ROWS GRANT NOTHING, so each stat
	// answers the fallback it was given -- which for the resistance is what the
	// class line already put on the attribute, exactly as the real read site
	// passes it.
	TestEqual(TEXT("alone, the resistance is what the class line grants"),
			  Player.AbilitySystem->StatForSkill(Resistance,
												 FGameplayTagContainer(), Carried),
			  Carried, 0.001f);
	TestEqual(TEXT("alone, the movement flag is the fallback"),
			  Player.AbilitySystem->StatForSkill(SpeedFlag,
												 FGameplayTagContainer(), 0.0f),
			  0.0f, 0.001f);

	// TEN METRES AWAY IS NOT WITHIN FOUR, and this reading is the control.
	SpawnHostile(World, Player.Character->GetActorLocation()
						+ FVector(10.0f * M, 0.0f, 0.0f));
	TestEqual(TEXT("a body ten metres away does not satisfy the condition"),
			  Player.AbilitySystem->StatForSkill(Resistance,
												 FGameplayTagContainer(), Carried),
			  Carried, 0.001f);

	// AND TWO METRES AWAY, ON A DIFFERENT AXIS so a spawn refused for
	// overlapping cannot quietly move a body somewhere else.
	SpawnHostile(World, Player.Character->GetActorLocation()
						+ FVector(0.0f, 2.0f * M, 0.0f));
	TestEqual(TEXT("one within four metres adds the whole hundred to it"),
			  Player.AbilitySystem->StatForSkill(Resistance,
												 FGameplayTagContainer(), Carried),
			  Carried + 100.0f, 0.001f);
	TestEqual(TEXT("and turns the movement flag on"),
			  Player.AbilitySystem->StatForSkill(SpeedFlag,
												 FGameplayTagContainer(), 0.0f),
			  1.0f, 0.001f);

	// AND A HUNDRED IS IMMUNITY, read through the function that scales it.
	TestEqual(TEXT("which refuses a three second stun outright"),
			  UCataclysmSkillEffects::AfterCrowdControlResistance(
				  Player.Character, 3.0f), 0.0f, 0.01f);
	return true;
}


// ---------------------------------------------------------------------------
// NOTHING MOVES YOU'S SECOND CLAUSE. Issue #1515.
//
// "Crowd control effects on you last half as long, AND ONE ENDS ENTIRELY WHEN
// YOU KILL THE ENEMY THAT APPLIED IT." The first clause is a separate row
// granting fifty crowd control resistance and is tested elsewhere; these four
// are the second.
//
// A STUN IS WHAT "CROWD CONTROL" REACHES TODAY, and that was ruled rather than
// assumed: crowd control in this game is a stun and displacement, displacement
// is instantaneous and has nothing to end, and the first clause's own mechanism
// draws the same line.
//
// THE DEATH IS A REAL ONE. The player lands a real blow with `ApplyHit`, which
// is what records the victim's last blow, and `NoteDeath` then names the player
// as the killer from that record. Nothing here writes a death notice by hand,
// so a build where killer attribution broke would fail these rather than pass
// them.
// ---------------------------------------------------------------------------

namespace CataclysmApplierDeathTest
{
	using namespace CataclysmFourRowTest;

	/** The node, and the stun it is asked to end. */
	const TCHAR* const Node = TEXT("Ravager_keystone_a_kB");

	/** A stun long enough that it would plainly still be running. */
	constexpr float TenSeconds = 10.0f;

	/** One whole swing, as a share of the attacker's weapon damage. */
	constexpr float FullSwing = 100.0f;

	/** A hostile body that can stun and can be killed. */
	static ACataclysmEnemyCharacter* SpawnEnemy(UWorld* World,
											    const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made =
			World->SpawnActor<ACataclysmEnemyCharacter>(Where,
														FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(
				UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetRarityStep(0);
			Made->SetHealth(1'000'000.0f);
			Made->SetAttackDamage(0.0f);
		}
		return Made;
	}

	/** Spend the node's point, or take it back again. */
	static void Hold(FRealCharacter& Player, bool bHeld)
	{
		FCataclysmPassiveAllocation Allocation;
		if (bHeld)
		{
			Allocation.Add(FName(Node), 1);
		}
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	}

	/**
	 * The player kills this enemy, the way play kills one.
	 *
	 * A REAL BLOW FIRST, because that is what records the victim's last blow,
	 * and the death notice reads the killer out of that record rather than
	 * being told. Then the death is announced.
	 */
	static void KilledByThePlayer(FRealCharacter& Player,
								  ACataclysmEnemyCharacter* Enemy)
	{
		UCataclysmSkillEffects::ApplyHit(Player.Character, Enemy, FullSwing,
										 FGameplayTagContainer());
		UCataclysmCombatEvents::NoteDeath(Enemy);
	}
}

// --- the Masochist keystone that caps healing -------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassivePointOfNoReturnOnARealCharacterTest,
	"Cataclysm.Passives.PointOfNoReturnStopsARealMasochistHealingPastHalf",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Masochist_keystone_ll_kB` Point of No Return, first clause: "You cannot be
 * healed above 50% of your maximum health". Issue #1904.
 *
 * WHY IT EXISTS. The owner reported the keystone no longer holding them at half
 * health in the playtest of 2026-09-15. The only test of the ceiling,
 * `Cataclysm.Regeneration.HealingStopsAtAReducedCeilingAndAnUncappedOneDoesNot`,
 * WRITES the attribute, so nothing checked that spending the point reaches it.
 * This reads the row out of the built asset, spends the point on a real
 * Masochist, and heals through `UCataclysmRegeneration::TopUp`.
 *
 * FIVE TIMES THE MAXIMUM IS OFFERED, as the regeneration test offers, rather than
 * a little more than the twenty per cent that would fit. Whatever else a
 * Masochist does to healing it receives, that is more than fits, so the only
 * thing that can stop it at exactly half is the ceiling.
 *
 * WHAT IT DOES NOT SHOW. The ceiling stops healing and does not pull health down
 * to it -- the regeneration test asserts that is the design -- so a character
 * that arrives in the world with full health stays above half until damage
 * takes it below.
 */
bool FCataclysmPassivePointOfNoReturnOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmKeystoneRowTest;
	using Vital = UCataclysmVitalAttributeSet;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Masochist with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Masochist_keystone_ll_kB"));
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);

	// THE CEILING'S ROW, FOUND BY ITS STAT. The keystone has three rows -- the
	// ceiling, and 25% more attack and spell damage -- and their order in the
	// table is not a promise.
	const FCataclysmPassiveEffectRow* Ceiling = nullptr;
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		if (Row && Row->Stat == TEXT("healing_ceiling_reduction"))
		{
			Ceiling = Row;
		}
	}
	if (!TestNotNull(TEXT("Point of No Return has a row for the healing ceiling"),
					 Ceiling))
	{
		return false;
	}
	TestEqual(TEXT("stated as a flat reduction"), Ceiling->ValueKind,
			  FString(TEXT("flat")));
	TestEqual(TEXT("of fifty"), Ceiling->ValuePerPoint, 50.0f);
	TestEqual(TEXT("and carrying no condition"), Ceiling->Condition, FString());

	const FGameplayAttribute Reduction = Vital::GetHealingCeilingReductionAttribute();
	const FGameplayAttribute Health = Vital::GetHealthAttribute();
	const FGameplayAttribute MaxHealth = Vital::GetMaxHealthAttribute();

	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("an unspent Masochist has no ceiling"),
			  Player.AbilitySystem->GetNumericAttribute(Reduction), 0.0f, 0.001f);

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	if (!TestEqual(TEXT("spending the point sets the reduction to fifty"),
				   Player.AbilitySystem->GetNumericAttribute(Reduction), 50.0f,
				   0.001f))
	{
		return false;
	}

	// HEALING STOPS AT HALF. Forty per cent of the character's own maximum, set
	// after the refresh so nothing the refresh does to the pools can move it.
	const float Maximum = Player.AbilitySystem->GetNumericAttribute(MaxHealth);
	if (!TestTrue(FString::Printf(TEXT("the Masochist has a maximum (%.1f)"),
								  Maximum),
				  Maximum > 0.0f))
	{
		return false;
	}
	Player.AbilitySystem->SetNumericAttributeBase(Health, Maximum * 0.4f);
	UCataclysmRegeneration::TopUp(*Player.AbilitySystem, Health, MaxHealth,
								  /*Gain=*/Maximum * 5.0f, FGameplayTagContainer());
	TestEqual(TEXT("healing stops at half of maximum health"),
			  Player.AbilitySystem->GetNumericAttribute(Health), Maximum * 0.5f,
			  0.05f);

	// AND GIVING THE POINT BACK LIFTS IT, so the half above is the keystone's
	// doing and not something every Masochist carries.
	Player.State->SetPassiveAllocation(FCataclysmPassiveAllocation(),
									   TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("giving the point back removes the reduction"),
			  Player.AbilitySystem->GetNumericAttribute(Reduction), 0.0f, 0.001f);
	Player.AbilitySystem->SetNumericAttributeBase(Health, Maximum * 0.4f);
	UCataclysmRegeneration::TopUp(*Player.AbilitySystem, Health, MaxHealth,
								  /*Gain=*/Maximum * 5.0f, FGameplayTagContainer());
	TestEqual(TEXT("and the same healing then fills the pool"),
			  Player.AbilitySystem->GetNumericAttribute(Health), Maximum, 0.05f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveEndOnApplierDeathFlagTest,
	"Cataclysm.Passives.NothingMovesYouGrantsTheEndOnApplierDeathFlagOnARealRavager",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The row reaches a real character, read out of the built ASSET.
 *
 * NOTHING MOVES YOU NOW HAS TWO ROWS, one per clause, and this asserts both are
 * there rather than only the one it is about. A build that dropped the first
 * would leave the node half working with this test still green.
 */
bool FCataclysmPassiveEndOnApplierDeathFlagTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmApplierDeathTest;
	using Combat = UCataclysmCombatAttributeSet;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, FName(Node));
	// FOUR SINCE THE RAVAGER TREE REWORK OF 2026-11-24: the two clauses this
	// test is about, unconditioned, and the third sentence's two under 50 or
	// more Fervour. The two clauses are the unconditioned rows.
	if (!TestEqual(TEXT("Nothing Moves You grants four rows"), Effects.Num(), 4))
	{
		return false;
	}
	TSet<FString> Stats;
	int32 Conditioned = 0;
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		TestEqual(TEXT("each stated flat"), Row->ValueKind,
				  FString(TEXT("flat")));
		if (Row->Condition.IsEmpty())
		{
			Stats.Add(Row->Stat);
		}
		else
		{
			++Conditioned;
			TestEqual(TEXT("the third sentence's rows ask for 50 or more Fervour"), Row->Condition,
					  FString(TEXT("class_resource_points_at_least")));
		}
	}
	TestEqual(TEXT("two clauses carry no condition"), Stats.Num(), 2);
	TestEqual(TEXT("and two rows are the third sentence's"), Conditioned, 2);
	TestTrue(TEXT("one is the resistance that halves an effect's length"),
			 Stats.Contains(
				 FString(UCataclysmSkillEffects::CrowdControlResistanceStat)));
	TestTrue(TEXT("and one ends an effect when its applier dies"),
			 Stats.Contains(FString(
				 ACataclysmPlayerCharacter::
					 CrowdControlEndsWhenItsApplierDiesStat)));

	const FGameplayAttribute Flag =
		Combat::GetCrowdControlEndsWhenItsApplierDiesAttribute();
	Hold(Player, false);
	TestEqual(TEXT("an unspent Ravager's stuns outlive whoever applied them"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 0.0f, 0.001f);

	Hold(Player, true);
	TestEqual(TEXT("taking Nothing Moves You turns the flag on"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 1.0f, 0.001f);

	Hold(Player, false);
	TestEqual(TEXT("and giving the point back turns it off"),
			  Player.AbilitySystem->GetNumericAttribute(Flag), 0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveEndsAStunOnItsAppliersDeathTest,
	"Cataclysm.Passives.NothingMovesYouEndsAStunWhenYouKillTheEnemyThatAppliedIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The clause itself, end to end through a real death.
 *
 * THE STUN IS ASSERTED RUNNING FIRST. Without that opening reading this test
 * would pass against a build where the stun never landed at all, which is the
 * failure it is least able to notice otherwise.
 */
bool FCataclysmPassiveEndsAStunOnItsAppliersDeathTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmApplierDeathTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		return false;
	}
	Hold(Player, true);

	ACataclysmEnemyCharacter* Stunner =
		SpawnEnemy(World, FVector(300.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("an enemy to do the stunning"), Stunner))
	{
		return false;
	}

	UCataclysmSkillEffects::ApplyStun(Stunner, Player.Character, TenSeconds,
									  /*DamageDealt=*/0.0f,
									  /*bStunIsDesigned=*/true);
	if (!TestTrue(TEXT("the enemy's stun landed, which every reading below is "
					   "about"),
				  UCataclysmSkillEffects::IsStunned(Player.Character)))
	{
		return false;
	}

	KilledByThePlayer(Player, Stunner);

	TestFalse(TEXT("killing the enemy that applied it ends the stun outright"),
			  UCataclysmSkillEffects::IsStunned(Player.Character));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveAStunSurvivesAnotherKillTest,
	"Cataclysm.Passives.AStunSurvivesWhenYouKillSomeOtherEnemy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The applier and not just anybody, which is the whole rule.
 *
 * WITHOUT THIS THE CHANGE LOOKS CORRECT WHILE ENDING STUNS FROM ENEMIES THE
 * PLAYER NEVER TOUCHED. The test above passes just as well against a build that
 * removed every stun on any kill; only this one separates them.
 */
bool FCataclysmPassiveAStunSurvivesAnotherKillTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmApplierDeathTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		return false;
	}
	Hold(Player, true);

	ACataclysmEnemyCharacter* Stunner =
		SpawnEnemy(World, FVector(300.0f, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Bystander =
		SpawnEnemy(World, FVector(0.0f, 300.0f, 0.0f));
	if (!TestNotNull(TEXT("an enemy to do the stunning"), Stunner)
		|| !TestNotNull(TEXT("and another to kill instead"), Bystander))
	{
		return false;
	}

	UCataclysmSkillEffects::ApplyStun(Stunner, Player.Character, TenSeconds,
									  /*DamageDealt=*/0.0f,
									  /*bStunIsDesigned=*/true);
	if (!TestTrue(TEXT("the stun landed"),
				  UCataclysmSkillEffects::IsStunned(Player.Character)))
	{
		return false;
	}

	// THE ONE KILLED IS NOT THE ONE THAT STUNNED.
	KilledByThePlayer(Player, Bystander);

	TestTrue(TEXT("killing some other enemy leaves the stun running"),
			 UCataclysmSkillEffects::IsStunned(Player.Character));

	// AND KILLING THE RIGHT ONE STILL ENDS IT, so this test cannot pass because
	// the rule never fires at all.
	KilledByThePlayer(Player, Stunner);
	TestFalse(TEXT("and killing the one that did stun ends it"),
			  UCataclysmSkillEffects::IsStunned(Player.Character));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveNoNodeNoEndingTest,
	"Cataclysm.Passives.WithoutNothingMovesYouAKillEndsNoStun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The node and not a rule everybody has.
 *
 * Being stunned until the stun runs out is what happens to every character in
 * the game. A test that only checked the half WITH the node would pass against
 * a build where killing anything ended every stun for everyone.
 */
bool FCataclysmPassiveNoNodeNoEndingTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmApplierDeathTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		return false;
	}

	// NO POINT SPENT.
	Hold(Player, false);

	ACataclysmEnemyCharacter* Stunner =
		SpawnEnemy(World, FVector(300.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("an enemy to do the stunning"), Stunner))
	{
		return false;
	}

	UCataclysmSkillEffects::ApplyStun(Stunner, Player.Character, TenSeconds,
									  /*DamageDealt=*/0.0f,
									  /*bStunIsDesigned=*/true);
	if (!TestTrue(TEXT("the stun landed"),
				  UCataclysmSkillEffects::IsStunned(Player.Character)))
	{
		return false;
	}

	KilledByThePlayer(Player, Stunner);

	TestTrue(TEXT("without the node the stun outlives the enemy that applied "
				  "it, as it does for every character"),
			 UCataclysmSkillEffects::IsStunned(Player.Character));
	return true;
}

// --------------------------------------------------------------------------
// The Ravager's Fervour: it fills from nearby enemies and drains out of
// contact. Issue #1515.
// --------------------------------------------------------------------------

namespace CataclysmRavagerFervourTest
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;

	/** The tree's starting node: the rate, the decay and the radius. */
	const TCHAR* const StartingNode = TEXT("Ravager_basic_spine_000");

	/** "+5% increased Fervour gained per point." The rework of 2026-11-24. */
	const TCHAR* const HeldGround = TEXT("Ravager_basic_d_b0");

	/** "Your Fervour does not decay." The rework of 2026-11-24. */
	const TCHAR* const NoGroundGiven = TEXT("Ravager_keystone_d_kC");

	/**
	 * A STEP LONG ENOUGH TO READ AND SHORT ENOUGH TO BE A STEP. The real one is
	 * `UCataclysmRegeneration::StepSeconds` and runs several times a second;
	 * these tests call the same functions directly with a whole second so the
	 * arithmetic in each assertion is the node's own number rather than that
	 * number divided by a step length.
	 */
	constexpr float OneSecond = 1.0f;

	/** 100 Unreal units to the metre; `UCataclysmTargeting::MetresBetween`. */
	constexpr float Metre = 100.0f;

	const FGameplayAttribute Pool()
	{
		return UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
	}

	float FervourOf(const FRealCharacter& Player)
	{
		return Player.AbilitySystem->GetNumericAttribute(Pool());
	}

	/** Put Fervour in the bar without waiting for a fight to fill it. */
	void GiveFervour(FRealCharacter& Player, float Amount)
	{
		Player.AbilitySystem->ApplyModToAttribute(
			Pool(), EGameplayModOp::Additive, Amount);
	}

	/** Spend points across any number of nodes, or take them all back. */
	void Hold(FRealCharacter& Player,
			  const TMap<FName, int32>& PointsByNode)
	{
		FCataclysmPassiveAllocation Allocation;
		for (const TPair<FName, int32>& Each : PointsByNode)
		{
			Allocation.Add(Each.Key, Each.Value);
		}
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	}

	/** One enemy, that many metres along the x axis, harmless and unkillable. */
	ACataclysmEnemyCharacter* EnemyAtMetres(UWorld* World, float Metres)
	{
		ACataclysmEnemyCharacter* Made =
			World->SpawnActor<ACataclysmEnemyCharacter>(
				FVector(Metres * Metre, 0.0f, 0.0f), FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(
				UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetRarityStep(0);
			Made->SetHealth(1'000'000.0f);
			Made->SetAttackDamage(0.0f);
		}
		return Made;
	}
}

// ---------------------------------------------------------------------------
// Three rows that read Fervour or make it, each shown through its real row.
// Issue #1755.
//
// UNSPENT RUIN AND BANKED RUIN HAD ROWS AND NO TEST AT ALL, and the Ritualist's
// starting node was tested only with its two rates given by hand
// (`GiveRitualistGenerator` in `CataclysmCommandTests.cpp`). These spend real
// points on a real character, fill the bar the way the game fills it, and read
// through the function the game calls.
// ---------------------------------------------------------------------------

namespace CataclysmFervourRowTest
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using namespace CataclysmRavagerFervourTest;

	/** Empty the bar, then put exactly this much in it. */
	void SetFervourTo(FRealCharacter& Player, float Amount)
	{
		GiveFervour(Player, -FervourOf(Player));
		GiveFervour(Player, Amount);
	}

	/** Points in one node, or none when `Points` is zero. */
	void Take(FRealCharacter& Player, const TCHAR* Node, int32 Points)
	{
		FCataclysmPassiveAllocation Allocation;
		if (Points > 0)
		{
			Allocation.Add(FName(Node), Points);
		}
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	}

	/**
	 * The unconditioned, unscaled increases a stat carries, in percent: the part
	 * of its "increased" sum the node's own scaled row stands beside. Summed off
	 * the recorded modifiers rather than asked of the pipeline, so no state the
	 * scale reads can leak into it.
	 */
	float PlainIncreases(const FRealCharacter& Player, const TCHAR* Stat)
	{
		float Sum = 0.0f;
		if (const FCataclysmStatInputs* Inputs =
				Player.AbilitySystem->GetStatInputs(FName(Stat)))
		{
			for (const FCataclysmStatModifier& Modifier : Inputs->Modifiers)
			{
				if (Modifier.Bucket == ECataclysmStatBucket::Increased
					&& Modifier.Condition == ECataclysmStatCondition::Always
					&& Modifier.Scale == ECataclysmStatScale::Fixed)
				{
					Sum += Modifier.Value;
				}
			}
		}
		return Sum;
	}

	bool Ready(FAutomationTestBase& Test, const FRealCharacter& Player)
	{
		if (!Test.TestTrue(TEXT("a possessed player with an effect table"),
						   Player.IsComplete()))
		{
			Test.AddError(TEXT("If the effect table is what is missing, run  python "
							   "tools/run_editor_python.py "
							   "tools/generate_datatable_assets.py"));
			return false;
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveUnspentRuinOnARealCharacterTest,
	"Cataclysm.FervourRows.UnspentRuinRaisesARealRavagersAttackDamageForEachFullTwentyFervourHeld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_basic_spine_010` Unspent Ruin: "+1% increased Attack Damage per point
 * for every full 20 Fervour you currently hold." Six points, so 6% a step.
 *
 * "FULL" IS WHAT 19 AND 59 ARE FOR: one short of a step must not round up.
 */
bool FCataclysmPassiveUnspentRuinOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmFervourRowTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!Ready(*this, Player))
	{
		return false;
	}

	const auto Increases = [&Player]()
	{
		return Player.AbilitySystem->AttackDamageIncreasesForSkill(FGameplayTagContainer());
	};

	Take(Player, TEXT("Ravager_basic_spine_010"), 6);
	SetFervourTo(Player, 0.0f);
	const float Empty = Increases();

	const auto At = [&](float Fervour)
	{
		SetFervourTo(Player, Fervour);
		if (!TestEqual(*FString::Printf(TEXT("the bar holds %.0f"), Fervour),
					   FervourOf(Player), Fervour, 0.001f))
		{
			return -1.0f;
		}
		return Increases() - Empty;
	};

	TestEqual(TEXT("19 Fervour is not a full 20: nothing"), At(19.0f), 0.0f, 0.0001f);
	TestEqual(TEXT("20 Fervour: 6%"), At(20.0f), 0.06f, 0.0001f);
	TestEqual(TEXT("59 Fervour is two full 20s: 12%"), At(59.0f), 0.12f, 0.0001f);
	TestEqual(TEXT("60 Fervour: 18%"), At(60.0f), 0.18f, 0.0001f);

	Take(Player, TEXT("Ravager_basic_spine_010"), 0);
	TestEqual(TEXT("with the points given back, 60 Fervour is worth nothing"),
			  At(60.0f), 0.0f, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveBankedRuinOnARealCharacterTest,
	"Cataclysm.FervourRows.BankedRuinRaisesARealRavagersAttackSpeedForEachFullTwentyFervourHeld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_basic_d_b2` Banked Ruin: "+1% increased Attack Speed per point for
 * every full 20 Fervour you hold." The Ravager tree rework of 2026-11-24; until
 * then it raised damage reduction per full 25, which this test measured. Six
 * points, so 6% a step. Read as the increases the attack speed line carries with
 * the character's state, because a test player holds no weapon and so has no
 * attack speed base for a rate to be read off.
 *
 * "FULL" IS WHAT 19 AND 59 ARE FOR: one short of a step must not round up.
 */
bool FCataclysmPassiveBankedRuinOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmFervourRowTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!Ready(*this, Player))
	{
		return false;
	}

	const auto Increases = [&Player]()
	{
		return Player.AbilitySystem->IncreasesForStat(FName(TEXT("attack_speed")), FGameplayTagContainer());
	};

	Take(Player, TEXT("Ravager_basic_d_b2"), 6);
	SetFervourTo(Player, 0.0f);
	const float Empty = Increases();

	const auto At = [&](float Fervour)
	{
		SetFervourTo(Player, Fervour);
		if (!TestEqual(*FString::Printf(TEXT("the bar holds %.0f"), Fervour),
					   FervourOf(Player), Fervour, 0.001f))
		{
			return -1.0f;
		}
		return Increases() - Empty;
	};

	TestEqual(TEXT("19 Fervour is not a full 20: nothing"), At(19.0f), 0.0f, 0.0001f);
	TestEqual(TEXT("20 Fervour: 6%"), At(20.0f), 0.06f, 0.0001f);
	TestEqual(TEXT("59 Fervour is two full 20s: 12%"), At(59.0f), 0.12f, 0.0001f);
	TestEqual(TEXT("100 Fervour: 30%"), At(100.0f), 0.30f, 0.0001f);

	Take(Player, TEXT("Ravager_basic_d_b2"), 0);
	TestEqual(TEXT("with the points given back, 100 Fervour is worth nothing"),
			  At(100.0f), 0.0f, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveRitualistGeneratorOnARealCharacterTest,
	"Cataclysm.FervourRows.TheRitualistsStartingNodeMakesARealRitualistFervourFromItsMinions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_basic_spine_000` Fervour: "Your minions generate Fervour: 1 per
 * second for each minion you have, and 5 when one of them dies."
 *
 * THE SAME CHECKS `Cataclysm.Fervour.MinionsHeldGenerateFervourEverySecond` AND
 * `AMinionDyingGrantsFervour` MAKE, ON THE REAL ROWS. Those give the two rates
 * by hand, so a row with the wrong figure, the wrong stat or no scale passed
 * them. One minion against three is what separates "per minion" from "while you
 * have one", and the minion killed by its health reaching zero is the route the
 * game really takes.
 */
bool FCataclysmPassiveRitualistGeneratorOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmFervourRowTest;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRitualist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!Ready(*this, Player))
	{
		return false;
	}

	const FVector Here = Player.Character->GetActorLocation();
	ACataclysmMinion* First = ACataclysmMinion::Spawn(
		Player.Character, Here + FVector(3.0f * Metre, 0.0f, 0.0f), 60.0f, false);
	if (!TestNotNull(TEXT("a first minion"), First))
	{
		return false;
	}

	Take(Player, TEXT("Ritualist_basic_spine_000"), 0);
	SetFervourTo(Player, 0.0f);
	TestEqual(TEXT("without the node, a minion makes nothing"),
			  UCataclysmFervour::GainPerSecondStep(Player.AbilitySystem, OneSecond), 0.0f,
			  0.001f);

	Take(Player, TEXT("Ritualist_basic_spine_000"), 1);
	SetFervourTo(Player, 0.0f);
	TestEqual(TEXT("with it, one minion makes one a second"),
			  UCataclysmFervour::GainPerSecondStep(Player.AbilitySystem, OneSecond), 1.0f,
			  0.001f);

	ACataclysmMinion* Second = ACataclysmMinion::Spawn(
		Player.Character, Here + FVector(4.0f * Metre, 0.0f, 0.0f), 60.0f, false);
	ACataclysmMinion* Third = ACataclysmMinion::Spawn(
		Player.Character, Here + FVector(5.0f * Metre, 0.0f, 0.0f), 60.0f, false);
	if (!TestNotNull(TEXT("a second minion"), Second)
		|| !TestNotNull(TEXT("and a third"), Third))
	{
		return false;
	}
	SetFervourTo(Player, 0.0f);
	TestEqual(TEXT("and three minions make three a second"),
			  UCataclysmFervour::GainPerSecondStep(Player.AbilitySystem, OneSecond), 3.0f,
			  0.001f);

	// AND A DEATH, BY THE ROUTE THE GAME TAKES: the minion's health reaching zero
	// pays its commander through `NotifyIfHealthReachedZero`.
	UAbilitySystemComponent* ThirdSystem = UCataclysmTargeting::AbilitySystemOf(Third);
	if (!TestNotNull(TEXT("the third minion has an ability system"), ThirdSystem))
	{
		return false;
	}
	SetFervourTo(Player, 0.0f);
	ThirdSystem->SetNumericAttributeBase(
		UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
	TestTrue(TEXT("the third minion is recorded as dead"),
			 UCataclysmSkillEffects::IsDead(Third));
	TestEqual(TEXT("and its death paid the Ritualist five"), FervourOf(Player), 5.0f,
			  0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveRitualistRisenImpTest,
	"Cataclysm.FervourRows.TheRitualistsStartingNodeRaisesACursedEnemyForARealRitualist",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_basic_spine_000`'s third row on a real Ritualist, read out of the
 * built ASSET. Issue #1479: "An enemy that dies carrying a curse you laid on it
 * rises as a lesser imp that fights for you for 20 seconds".
 *
 * WITHOUT THE NODE AND THEN WITH IT, one creature each, both carrying the
 * Ritualist's Shred. The rule's behaviour is covered by `Cataclysm.RisenImps.`
 * with the stat granted by hand; this is what says the node's row grants it.
 */
bool FCataclysmPassiveRitualistRisenImpTest::RunTest(const FString&)
{
	using namespace CataclysmFervourRowTest;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRitualist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!Ready(*this, Player))
	{
		return false;
	}

	const FGameplayTag Shred = FGameplayTag::RequestGameplayTag(
		FName(TEXT("Status.Debuff.Shred")), /*ErrorIfNotFound=*/false);
	const auto CursedDeath = [&](const FVector& Where) -> int32
	{
		ACataclysmEnemyCharacter* Victim = World->SpawnActor<ACataclysmEnemyCharacter>(
			Where, FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("set-up: a creature"), Victim))
		{
			return -1;
		}
		Victim->SetHealth(1000.0f);
		if (!TestTrue(TEXT("set-up: the Ritualist lays Shred on it"),
				UCataclysmSkillEffects::ApplyTagForDuration(
					Player.Character, Victim, Shred, 10.0f)))
		{
			return -1;
		}
		UCataclysmTargeting::AbilitySystemOf(Victim)->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
		if (!TestTrue(TEXT("set-up: it is recorded as dead"),
					  UCataclysmSkillEffects::IsDead(Victim)))
		{
			return -1;
		}
		return UCataclysmCommand::MinionsOfTypeCommandedBy(
			Player.Character, TEXT("Imp")).Num();
	};

	const FVector Here = Player.Character->GetActorLocation();

	Take(Player, TEXT("Ritualist_basic_spine_000"), 0);
	TestEqual(TEXT("without the node, a cursed death raises nothing"),
			  CursedDeath(Here + FVector(4.0f * Metre, 0.0f, 0.0f)), 0);

	Take(Player, TEXT("Ritualist_basic_spine_000"), 1);
	TestEqual(TEXT("with it, a cursed death raises an imp for the Ritualist"),
			  CursedDeath(Here + FVector(0.0f, 4.0f * Metre, 0.0f)), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRavagerFervourArrivesTest,
	"Cataclysm.Passives.FervourArrivesForEnemiesStandingNearARealRavager",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_basic_spine_000` on a real character, read out of the built ASSET.
 * Issue #1515.
 *
 * "1 per second for every enemy within 4 metres of you."
 *
 * THE BAR EXISTS ALREADY AND NOTHING COULD MOVE IT. `Default_class_resource` in
 * `game/Data/ClassStats.csv` gives every class a pool of 100, and every stat
 * that filled one belonged to a Masochist node, so this asserts the bar rises
 * from zero rather than that a rate stat holds a number.
 */
bool FCataclysmRavagerFervourArrivesTest::RunTest(const FString&)
{
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	Hold(Player, {{FName(StartingNode), 1}});
	if (!TestEqual(TEXT("the bar starts empty"), FervourOf(Player), 0.0f,
				   0.001f))
	{
		return false;
	}

	if (!TestNotNull(TEXT("an enemy three metres away, inside the four"),
					 EnemyAtMetres(World, 3.0f)))
	{
		return false;
	}

	UCataclysmFervour::GainPerSecondStep(Player.AbilitySystem, OneSecond);
	TestEqual(TEXT("one second beside one enemy is one Fervour"),
			  FervourOf(Player), 1.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRavagerFervourCountsEachEnemyTest,
	"Cataclysm.Passives.TheFervourRateCountsEachEnemyRatherThanAnyEnemy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The rate is PER enemy, not a flat rate gated on one being near. Issue #1515.
 *
 * THE SCALE IS WHAT THIS PINS AND THE CONDITION WOULD PASS WITHOUT IT. A row
 * written with `enemies_in_reach_at_least` instead of `Scale=enemies_in_reach`
 * would grant one Fervour a second to a Ravager standing in any crowd, and the
 * test above could not tell the two apart. Two enemies giving twice what one
 * gives can only be the scale.
 */
bool FCataclysmRavagerFervourCountsEachEnemyTest::RunTest(const FString&)
{
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		return false;
	}
	Hold(Player, {{FName(StartingNode), 1}});

	if (!TestNotNull(TEXT("the first enemy"), EnemyAtMetres(World, 3.0f)))
	{
		return false;
	}
	UCataclysmFervour::GainPerSecondStep(Player.AbilitySystem, OneSecond);
	const float AfterOne = FervourOf(Player);
	if (!TestEqual(TEXT("one enemy gives one a second"), AfterOne, 1.0f, 0.001f))
	{
		return false;
	}

	if (!TestNotNull(TEXT("a second enemy, also inside the four"),
					 EnemyAtMetres(World, 2.0f)))
	{
		return false;
	}
	UCataclysmFervour::GainPerSecondStep(Player.AbilitySystem, OneSecond);
	TestEqual(TEXT("two enemies give two a second, so the rate counts bodies"),
			  FervourOf(Player) - AfterOne, 2.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRavagerFervourRespectsTheRadiusTest,
	"Cataclysm.Passives.NoFervourArrivesFromEnemiesOutsideTheFourMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The row's `ReachMetres` is four and an enemy further off is not counted.
 * Issue #1515.
 */
bool FCataclysmRavagerFervourRespectsTheRadiusTest::RunTest(const FString&)
{
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		return false;
	}
	Hold(Player, {{FName(StartingNode), 1}});

	if (!TestNotNull(TEXT("an enemy five metres away, outside the four"),
					 EnemyAtMetres(World, 5.0f)))
	{
		return false;
	}
	UCataclysmFervour::GainPerSecondStep(Player.AbilitySystem, OneSecond);
	TestEqual(TEXT("an enemy outside the radius generates nothing"),
			  FervourOf(Player), 0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRavagerFervourGraceHoldsTest,
	"Cataclysm.Passives.FervourHoldsForThreeSecondsAfterContactIsLost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The three second grace. Issue #1515.
 *
 * "Fervour decays at 5 per second AFTER 3 seconds with no enemy within 4
 * metres."
 *
 * THE GRACE IS THE HALF A DECAY TEST ALONE CANNOT SEE. A decay written with no
 * delay drains the bar the instant a fight ends and still passes a test that
 * only checks the bar falls.
 */
bool FCataclysmRavagerFervourGraceHoldsTest::RunTest(const FString&)
{
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		return false;
	}
	Hold(Player, {{FName(StartingNode), 1}});
	GiveFervour(Player, 50.0f);
	if (!TestEqual(TEXT("fifty in the bar to lose"), FervourOf(Player), 50.0f,
				   0.001f))
	{
		return false;
	}

	// CONTACT FIRST, so the clock has a moment to count from. Without this the
	// character has never been in contact, which counts as out of contact and
	// would decay at once -- correct behaviour, and not what this test is about.
	ACataclysmEnemyCharacter* Near = EnemyAtMetres(World, 3.0f);
	if (!TestNotNull(TEXT("an enemy inside the radius"), Near))
	{
		return false;
	}
	UCataclysmFervour::DecayStep(Player.Character, OneSecond);
	if (!TestEqual(TEXT("nothing decays while contact holds"),
				   FervourOf(Player), 50.0f, 0.001f))
	{
		return false;
	}

	Near->Destroy();
	World->TimeSeconds += 2.0f;
	UCataclysmFervour::DecayStep(Player.Character, OneSecond);
	TestEqual(TEXT("two seconds after contact is lost, the bar is untouched"),
			  FervourOf(Player), 50.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRavagerFervourDecaysTest,
	"Cataclysm.Passives.FervourDecaysAtFivePerSecondOnceTheGraceHasLapsed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The decay itself, once the grace has run out. Issue #1515.
 */
bool FCataclysmRavagerFervourDecaysTest::RunTest(const FString&)
{
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		return false;
	}
	Hold(Player, {{FName(StartingNode), 1}});
	GiveFervour(Player, 50.0f);

	ACataclysmEnemyCharacter* Near = EnemyAtMetres(World, 3.0f);
	if (!TestNotNull(TEXT("an enemy inside the radius"), Near))
	{
		return false;
	}
	UCataclysmFervour::DecayStep(Player.Character, OneSecond);
	Near->Destroy();

	World->TimeSeconds += 4.0f;
	UCataclysmFervour::DecayStep(Player.Character, OneSecond);
	TestEqual(TEXT("one second of decay takes five"), FervourOf(Player), 45.0f,
			  0.001f);

	UCataclysmFervour::DecayStep(Player.Character, 2.0f);
	TestEqual(TEXT("and two more seconds take ten more"), FervourOf(Player),
			  35.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRavagerFervourGraceResetsTest,
	"Cataclysm.Passives.ReenteringReachInsideTheGraceMeansNoDecayAtAll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The grace counts from the LAST moment contact held, not from the first time
 * it was lost. Issue #1515.
 *
 * "...so losing contact is what empties it rather than a timer." A character
 * stepping in and out of reach never decays, and a grace counted from the first
 * loss would drain one that had been back in the fight for two seconds.
 */
bool FCataclysmRavagerFervourGraceResetsTest::RunTest(const FString&)
{
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		return false;
	}
	Hold(Player, {{FName(StartingNode), 1}});
	GiveFervour(Player, 50.0f);

	ACataclysmEnemyCharacter* Near = EnemyAtMetres(World, 3.0f);
	if (!TestNotNull(TEXT("an enemy inside the radius"), Near))
	{
		return false;
	}
	UCataclysmFervour::DecayStep(Player.Character, OneSecond);

	// OUT FOR TWO SECONDS, WHICH IS INSIDE THE THREE.
	Near->Destroy();
	World->TimeSeconds += 2.0f;
	UCataclysmFervour::DecayStep(Player.Character, OneSecond);

	// AND BACK IN, WHICH RESTARTS THE COUNT.
	if (!TestNotNull(TEXT("another enemy steps into reach"),
					 EnemyAtMetres(World, 3.0f)))
	{
		return false;
	}
	UCataclysmFervour::DecayStep(Player.Character, OneSecond);

	// TWO MORE SECONDS: four since the FIRST loss, two since the last.
	World->TimeSeconds += 2.0f;
	UCataclysmFervour::DecayStep(Player.Character, OneSecond);
	TestEqual(TEXT("four seconds after the first loss but two after the last, "
				   "nothing has drained"),
			  FervourOf(Player), 50.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNowhereToRunFervourTest,
	"Cataclysm.Passives.NowhereToRunKeepsFervourWithAnEnemyWithinEightMetresNotTwelve",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Nowhere to Run's third sentence, `Ravager_capstone_200` option 1: "Your
 * Fervour does not decay while any enemy is held this way." Issue #1515.
 *
 * A RAVAGER WITH ITS STARTING NODE, whose grace is 4 metres, and an enemy at 6.
 * Without the option, Fervour decays once the grace seconds pass. With it, the
 * enemy at 6 metres is within 8 and nothing decays. Moved to 10 metres, it
 * decays again: the radius is the larger of 4 and 8, ruled 2026-09-25, not
 * their sum, which would reach 12.
 *
 * THE OPTION IS GIVEN THROUGH THE DUNGEON STAT MODIFIERS, which the refresh
 * keeps beside the character's real rows, so the starting node's grace stays
 * what its row makes it. The option has no row yet.
 */
bool FCataclysmNowhereToRunFervourTest::RunTest(const FString&)
{
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"), Player.IsComplete()))
	{
		return false;
	}
	Hold(Player, {{FName(StartingNode), 1}});
	GiveFervour(Player, 50.0f);

	ACataclysmEnemyCharacter* Enemy = EnemyAtMetres(World, 6.0f);
	if (!TestNotNull(TEXT("an enemy at 6 metres"), Enemy))
	{
		return false;
	}

	// WITHOUT THE OPTION: THE CONTROL.
	UCataclysmFervour::DecayStep(Player.Character, OneSecond);
	World->TimeSeconds += 4.0f;
	UCataclysmFervour::DecayStep(Player.Character, OneSecond);
	const float AfterDecay = FervourOf(Player);
	if (!TestTrue(TEXT("without the option, an enemy at 6 metres is outside the "
					   "4 metre grace and Fervour decays"),
				  AfterDecay < 50.0f))
	{
		return false;
	}

	// WITH IT.
	FCataclysmStatModifier Flat;
	Flat.Bucket = ECataclysmStatBucket::Flat;
	Flat.Source = ECataclysmModifierSource::PassiveKeystone;
	Flat.Value = 8.0f;
	TMap<FName, TArray<FCataclysmStatModifier>> Option;
	Option.Add(FName(UCataclysmDebuffs::NowhereToRunMetresStat), {Flat});
	Player.AbilitySystem->SetDungeonStatModifiers(MoveTemp(Option));
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);

	UCataclysmFervour::DecayStep(Player.Character, OneSecond);
	World->TimeSeconds += 4.0f;
	UCataclysmFervour::DecayStep(Player.Character, OneSecond);
	TestEqual(TEXT("with Nowhere to Run, the enemy at 6 metres is held and nothing "
				   "decays"),
			  FervourOf(Player), AfterDecay, 0.001f);

	Enemy->SetActorLocation(FVector(10.0f * Metre, 0.0f, 0.0f));
	World->TimeSeconds += 4.0f;
	UCataclysmFervour::DecayStep(Player.Character, OneSecond);
	TestTrue(TEXT("and at 10 metres it decays again: the radius is 8, not 4 and 8 "
				  "added"),
			 FervourOf(Player) < AfterDecay);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGenerationRateOnARealRavagerTest,
	"Cataclysm.Passives.ClassResourceGenerationScalesARealRavagersGainAndNotItsDecay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `class_resource_generation` on a real character, with the starting node's real rows. Ruled 2026-10-07.
 *
 * TWO THINGS THE TESTS IN `CataclysmFervourTests.cpp` CANNOT SEE. The first is the BASE: those give the stat its
 * base of 100 by hand, and a real player gets it from `UCataclysmPlayerClassStats::EngineSuppliedBases`. Both
 * authored rows are `increased`, so without that base every gain a player carrying one made would be scaled by
 * nought. The second is `UCataclysmFervour::DecayStep`, which takes a real character.
 *
 * THREE RAVAGERS, EACH IN A WORLD OF ITS OWN, so no two characters ever stand on one spot: a control, one whose
 * generation is increased by 40 and one whose generation is decreased by 50. The increase is given through the
 * dungeon stat modifiers, as `NowhereToRunKeepsFervourWithAnEnemyWithinEightMetresNotTwelve` gives its option,
 * since neither sentence has an effect row.
 *
 * THE ENEMY STANDS 3 METRES FROM THE RAVAGER, inside the starting node's 4.
 */
bool FCataclysmGenerationRateOnARealRavagerTest::RunTest(const FString&)
{
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}

	struct FRead
	{
		bool bSetUp = false;
		float Gained = 0.0f;
		float Decayed = 0.0f;
	};

	const auto ReadOne = [this](const TCHAR* Who, float Increase) -> FRead
	{
		FRead Read;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(*FString::Printf(TEXT("%s: set-up: a world"), Who), World))
		{
			return Read;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };

		FRealCharacter Player = Spawn(World);
		if (!TestTrue(*FString::Printf(TEXT("%s: set-up: a possessed Ravager with an effect table"), Who),
					  Player.IsComplete()))
		{
			return Read;
		}
		Hold(Player, {{FName(StartingNode), 1}});
		if (!FMath::IsNearlyZero(Increase))
		{
			FCataclysmStatModifier Rate;
			Rate.Bucket = ECataclysmStatBucket::Increased;
			Rate.Source = ECataclysmModifierSource::Enchantment;
			Rate.Value = Increase;
			TMap<FName, TArray<FCataclysmStatModifier>> Worn;
			Worn.Add(FName(UCataclysmAbilitySystemComponent::ClassResourceGenerationStat), {Rate});
			Player.AbilitySystem->SetDungeonStatModifiers(MoveTemp(Worn));
			Player.Equipment->RefreshAttributes(Player.AbilitySystem);
		}

		// A CARRIER IS ASKED WITH A FALLBACK OF -1, so a stat line that never recorded the stat reads -1 here
		// and says so; what it must read is the engine-supplied base of 100 with the increase on it. THE CONTROL
		// IS ASKED WITH THE BASE AS THE FALLBACK, as the game asks: `ApplyTo` records only a stat that has a
		// modifier, so the control has no line for it and the fallback is its whole answer.
		const float Fallback = FMath::IsNearlyZero(Increase)
			? UCataclysmAbilitySystemComponent::NormalClassResourceGeneration
			: -1.0f;
		if (!TestEqual(
				*FString::Printf(TEXT("%s: set-up: the stat reads the base of 100 and the increase"), Who),
				Player.AbilitySystem->StatForSkill(
					FName(UCataclysmAbilitySystemComponent::ClassResourceGenerationStat),
					FGameplayTagContainer(), Fallback),
				100.0f + Increase, 0.001f))
		{
			return Read;
		}
		if (!TestEqual(*FString::Printf(TEXT("%s: set-up: the bar starts empty"), Who),
					   FervourOf(Player), 0.0f, 0.001f))
		{
			return Read;
		}
		ACataclysmEnemyCharacter* Near = EnemyAtMetres(World, 3.0f);
		if (!TestNotNull(*FString::Printf(TEXT("%s: set-up: an enemy three metres away"), Who), Near))
		{
			return Read;
		}

		// THE GAIN: one second beside one enemy.
		UCataclysmFervour::GainPerSecondStep(Player.AbilitySystem, OneSecond);
		Read.Gained = FervourOf(Player);

		// THE DECAY, the way `FervourDecaysAtFivePerSecondOnceTheGraceHasLapsed` reaches it: fifty in the bar,
		// one step in contact, the enemy gone, four seconds, one second of decay.
		GiveFervour(Player, 50.0f - FervourOf(Player));
		if (!TestEqual(*FString::Printf(TEXT("%s: set-up: fifty in the bar to lose"), Who),
					   FervourOf(Player), 50.0f, 0.001f))
		{
			return Read;
		}
		UCataclysmFervour::DecayStep(Player.Character, OneSecond);
		if (!TestEqual(*FString::Printf(TEXT("%s: set-up: nothing decays while contact holds"), Who),
					   FervourOf(Player), 50.0f, 0.001f))
		{
			return Read;
		}
		Near->Destroy();
		World->TimeSeconds += 4.0f;
		UCataclysmFervour::DecayStep(Player.Character, OneSecond);
		Read.Decayed = FervourOf(Player) - 50.0f;
		Read.bSetUp = true;
		return Read;
	};

	const FRead Control = ReadOne(TEXT("the control"), 0.0f);
	const FRead Faster = ReadOne(TEXT("increased by 40"), 40.0f);
	const FRead Slower = ReadOne(TEXT("decreased by 50"), -50.0f);
	if (!Control.bSetUp || !Faster.bSetUp || !Slower.bSetUp)
	{
		return false;
	}

	if (TestEqual(TEXT("set-up: the control gains one in a second beside one enemy"), Control.Gained, 1.0f, 0.001f))
	{
		TestEqual(TEXT("increased by 40, a real Ravager gains 1.4 times the control's"),
				  Faster.Gained, Control.Gained * 1.4f, 0.001f);
		TestEqual(TEXT("decreased by 50, a real Ravager gains half the control's"),
				  Slower.Gained, Control.Gained * 0.5f, 0.001f);
	}
	if (TestEqual(TEXT("set-up: the control's bar decays by five in a second"), Control.Decayed, -5.0f, 0.001f))
	{
		TestEqual(TEXT("increased by 40, the decay is what the control's was"),
				  Faster.Decayed, Control.Decayed, 0.001f);
		TestEqual(TEXT("decreased by 50, the decay is what the control's was"),
				  Slower.Decayed, Control.Decayed, 0.001f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFervourWithoutTheNodeNeverDecaysTest,
	"Cataclysm.Passives.AMasochistWithoutTheRavagerNodeNeverDecays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The decay is a stat the node grants, not a rule of the game. Issue #1515.
 *
 * THE CONTROL FOR THE WHOLE CHANGE. A decay written as a constant would drain
 * every pool in the game for a sentence one node states, and every test above
 * would still pass. The Masochist fills its bar by being hurt and has no
 * reason to lose it for standing alone.
 */
bool FCataclysmFervourWithoutTheNodeNeverDecaysTest::RunTest(const FString&)
{
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Masochist with an effect table"),
				  Player.IsComplete()))
	{
		return false;
	}
	GiveFervour(Player, 50.0f);
	if (!TestEqual(TEXT("fifty in the bar"), FervourOf(Player), 50.0f, 0.001f))
	{
		return false;
	}

	// NO ENEMY AND A LONG TIME, which is the worst case for a character the
	// rule does not apply to.
	World->TimeSeconds += 30.0f;
	UCataclysmFervour::DecayStep(Player.Character, 30.0f);
	TestEqual(TEXT("a character without the Ravager's node keeps every point"),
			  FervourOf(Player), 50.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHeldGroundRaisesTheRateTest,
	"Cataclysm.Passives.HeldGroundRaisesEveryFervourGain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_basic_d_b0` Held Ground. The Ravager tree rework of 2026-11-24.
 *
 * "+5% increased Fervour gained per point." Until then it read "+2% increased
 * Fervour gained from enemies near you per point" and raised only the contact
 * rate, which this test measured as 1.16 a second.
 *
 * ITS ROW IS `class_resource_generation`, the stat every gain of class resource
 * is scaled by (`UCataclysmAbilitySystemComponent::ClassResourceGainScaled`, on
 * its engine base of 100). Eight points is 40%, so the starting node's contact
 * rate of one a second becomes 1.4, and so does a hit's one.
 */
bool FCataclysmHeldGroundRaisesTheRateTest::RunTest(const FString&)
{
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		return false;
	}
	if (!TestNotNull(TEXT("one enemy inside the radius"),
					 EnemyAtMetres(World, 3.0f)))
	{
		return false;
	}

	Hold(Player, {{FName(StartingNode), 1}});
	UCataclysmFervour::GainPerSecondStep(Player.AbilitySystem, OneSecond);
	const float Plain = FervourOf(Player);
	if (!TestEqual(TEXT("one a second without Held Ground"), Plain, 1.0f,
				   0.001f))
	{
		return false;
	}

	Hold(Player, {{FName(StartingNode), 1}, {FName(HeldGround), 8}});
	UCataclysmFervour::GainPerSecondStep(Player.AbilitySystem, OneSecond);
	const float AfterContact = FervourOf(Player);
	TestEqual(TEXT("eight points of Held Ground is forty per cent more from contact"),
			  AfterContact - Plain, 1.4f, 0.001f);

	// AND FROM A HIT, the other half of the starting node: every gain, not only
	// the one from enemies standing near.
	UCataclysmFervour::GainForEnemiesHit(Player.AbilitySystem, FGameplayTagContainer(),
										 /*EnemiesHit=*/1);
	TestEqual(TEXT("and forty per cent more from one enemy hit"),
			  FervourOf(Player) - AfterContact, 1.4f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNoGroundGivenWidensTheRadiusTest,
	"Cataclysm.Passives.NoGroundGivenStopsFervourDecaying",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_keystone_d_kC` No Ground Given. The Ravager tree rework of
 * 2026-11-24.
 *
 * "Your Fervour does not decay." Until then it widened the no-decay radius from
 * 4 metres to 8, which this test measured. Its row is now
 * `fervour_decay_per_second` in the `removed` bucket, which takes the starting
 * node's 5 a second to nothing whatever else reaches it; the enchantment of the
 * same sentence is the precedent.
 *
 * NO ENEMY AND A LONG TIME, the starting node's worst case: without the
 * keystone the bar drains once the grace lapses, with it nothing drains.
 */
bool FCataclysmNoGroundGivenWidensTheRadiusTest::RunTest(const FString&)
{
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		return false;
	}

	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, FName(NoGroundGiven));
	if (!TestEqual(TEXT("No Ground Given carries one row"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("on the decay rate"), Effects[0]->Stat,
			  FString(UCataclysmFervour::DecayPerSecondStat));
	TestEqual(TEXT("which it removes"), Effects[0]->ValueKind, FString(TEXT("removed")));

	// WITHOUT THE KEYSTONE: nobody near, so the bar drains once the grace lapses.
	Hold(Player, {{FName(StartingNode), 1}});
	GiveFervour(Player, 50.0f);
	World->TimeSeconds += 4.0f;
	UCataclysmFervour::DecayStep(Player.Character, OneSecond);
	if (!TestEqual(TEXT("CONTROL: out of contact past the grace, the bar drains five"),
				   FervourOf(Player), 45.0f, 0.001f))
	{
		return false;
	}

	// WITH IT: the same character, longer out of contact, loses nothing.
	Hold(Player, {{FName(StartingNode), 1}, {FName(NoGroundGiven), 1}});
	World->TimeSeconds += 30.0f;
	UCataclysmFervour::DecayStep(Player.Character, 30.0f);
	TestEqual(TEXT("with No Ground Given thirty seconds out of contact take nothing"),
			  FervourOf(Player), 45.0f, 0.001f);
	return true;
}

// --------------------------------------------------------------------------
// Wrung Out spends Fervour on a kill to restore health, and Grinding Halt
// generates it from crippled enemies near the character. Issue #1515.
// --------------------------------------------------------------------------

namespace CataclysmSpenderTest
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;

	/** "Killing an enemy spends 5 Fervour to restore 1% ... per point." */
	const TCHAR* const WrungOut = TEXT("Ravager_basic_d_c1");

	/** "Each Crippled enemy within 4 metres of you grants you 1 Fervour..." */
	const TCHAR* const GrindingHalt = TEXT("Ravager_keystone_c_kC");

	/** Wrung Out's full six points, which is six per cent. */
	constexpr int32 WrungOutPoints = 6;

	float HealthOf(const FRealCharacter& Player)
	{
		return Player.AbilitySystem->GetNumericAttribute(
			UCataclysmVitalAttributeSet::GetHealthAttribute());
	}

	float MaxHealthOf(const FRealCharacter& Player)
	{
		return Player.AbilitySystem->GetNumericAttribute(
			UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	}

	/** Put the character at half health, so a restoration has room to land. */
	void HalfHealth(FRealCharacter& Player)
	{
		Player.AbilitySystem->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetHealthAttribute(),
			MaxHealthOf(Player) * 0.5f);
	}

	/** Cripple an enemy the way the game curses anything: a tag for a time. */
	bool Cripple(FRealCharacter& Player, ACataclysmEnemyCharacter* Enemy)
	{
		const FGameplayTag Tag = UCataclysmDebuffs::CrippleTag();
		return Tag.IsValid()
			&& UCataclysmSkillEffects::ApplyTagForDuration(
				   Player.Character, Enemy, Tag, 10.0f);
	}

	bool IsCrippled(const ACataclysmEnemyCharacter* Enemy)
	{
		return UCataclysmDebuffs::TagsOnActor(Enemy).HasTag(
			UCataclysmDebuffs::CrippleTag());
	}
}

// ---- Wrung Out --------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWrungOutRestoresTest,
	"Cataclysm.Passives.WrungOutRestoresHealthWhenARealRavagerKills",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_basic_d_c1` Wrung Out on a real character, read out of the built
 * ASSET. Issue #1515.
 *
 * "Killing an enemy spends 5 Fervour to restore 1% of your maximum health per
 * point."
 *
 * HEALTH IS READ IMMEDIATELY EITHER SIDE OF THE KILL. The blow the kill helper
 * lands records a life leech payment for a Ravager, whose class line grants
 * leech, but leech is paid out by the periodic step and this test runs none.
 * If that ever changed, the difference would stop being exactly six per cent
 * and this would fail loudly rather than pass for the wrong reason.
 */
bool FCataclysmWrungOutRestoresTest::RunTest(const FString&)
{
	using namespace CataclysmSpenderTest;
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = CataclysmFourRowTest::Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	ACataclysmEnemyCharacter* Victim = EnemyAtMetres(World, 3.0f);
	if (!TestNotNull(TEXT("an enemy to kill"), Victim))
	{
		return false;
	}

	CataclysmRavagerFervourTest::Hold(Player, {{FName(WrungOut), WrungOutPoints}});
	HalfHealth(Player);
	GiveFervour(Player, 50.0f);

	const float Maximum = MaxHealthOf(Player);
	const float HealthBefore = HealthOf(Player);
	CataclysmApplierDeathTest::KilledByThePlayer(Player, Victim);

	TestEqual(TEXT("six points of Wrung Out restore six per cent of maximum "
				   "health"),
			  HealthOf(Player) - HealthBefore, Maximum * 0.06f, 0.01f);
	TestEqual(TEXT("and cost five Fervour"), FervourOf(Player), 45.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWrungOutUnpayableTest,
	"Cataclysm.Passives.WrungOutRestoresNothingWithoutFiveFervour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An unpayable cost buys nothing, and nothing is spent. Issue #1515.
 *
 * ALL OR NOTHING IS A READING, recorded in `UCataclysmFervour::RestoreHealthOnKill`:
 * the same tree's Bought With Ruin says "If you cannot pay, the attack still
 * hits but gains nothing". Three Fervour is less than the five a kill costs.
 */
bool FCataclysmWrungOutUnpayableTest::RunTest(const FString&)
{
	using namespace CataclysmSpenderTest;
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = CataclysmFourRowTest::Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Victim = EnemyAtMetres(World, 3.0f);
	if (!TestNotNull(TEXT("an enemy to kill"), Victim))
	{
		return false;
	}

	CataclysmRavagerFervourTest::Hold(Player, {{FName(WrungOut), WrungOutPoints}});
	HalfHealth(Player);
	GiveFervour(Player, 3.0f);

	const float HealthBefore = HealthOf(Player);
	CataclysmApplierDeathTest::KilledByThePlayer(Player, Victim);

	TestEqual(TEXT("three Fervour cannot pay five, so no health arrives"),
			  HealthOf(Player), HealthBefore, 0.01f);
	TestEqual(TEXT("and none of the three is spent"), FervourOf(Player), 3.0f,
			  0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWrungOutFullHealthTest,
	"Cataclysm.Passives.WrungOutSpendsNothingAtFullHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A restoration that restores nothing costs nothing. Issue #1515.
 *
 * A JUDGEMENT RATHER THAN A WORD OF THE SENTENCE, recorded in
 * `UCataclysmFervour::RestoreHealthOnKill`: paying five Fervour to restore health
 * the character already has is a cost with no effect, and no sentence
 * describes one.
 */
bool FCataclysmWrungOutFullHealthTest::RunTest(const FString&)
{
	using namespace CataclysmSpenderTest;
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = CataclysmFourRowTest::Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Victim = EnemyAtMetres(World, 3.0f);
	if (!TestNotNull(TEXT("an enemy to kill"), Victim))
	{
		return false;
	}

	CataclysmRavagerFervourTest::Hold(Player, {{FName(WrungOut), WrungOutPoints}});
	Player.AbilitySystem->SetNumericAttributeBase(
		UCataclysmVitalAttributeSet::GetHealthAttribute(), MaxHealthOf(Player));
	GiveFervour(Player, 50.0f);

	CataclysmApplierDeathTest::KilledByThePlayer(Player, Victim);
	TestEqual(TEXT("at full health a kill spends no Fervour"), FervourOf(Player),
			  50.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWrungOutCeilingTest,
	"Cataclysm.Passives.WrungOutSpendsNothingAtTheHealingCeiling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A player as high as healing may bring it pays nothing for a kill. Issue #1607,
 * ruled 2026-09-30.
 *
 * HALF HEALTH WITH THE CEILING AT HALF. Point of No Return's reduction of 50
 * means healing can bring this player no higher than it already is, so the
 * restoration would restore nothing. Until the ruling Wrung Out compared with
 * maximum health, took five Fervour here, and restored nothing.
 */
bool FCataclysmWrungOutCeilingTest::RunTest(const FString&)
{
	using namespace CataclysmSpenderTest;
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = CataclysmFourRowTest::Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Victim = EnemyAtMetres(World, 3.0f);
	if (!TestNotNull(TEXT("an enemy to kill"), Victim))
	{
		return false;
	}

	CataclysmRavagerFervourTest::Hold(Player, {{FName(WrungOut), WrungOutPoints}});
	Player.AbilitySystem->SetNumericAttributeBase(
		UCataclysmVitalAttributeSet::GetHealingCeilingReductionAttribute(), 50.0f);
	HalfHealth(Player);
	GiveFervour(Player, 50.0f);

	const float HealthBefore = HealthOf(Player);
	CataclysmApplierDeathTest::KilledByThePlayer(Player, Victim);

	TestEqual(TEXT("at the healing ceiling a kill spends no Fervour"),
			  FervourOf(Player), 50.0f, 0.001f);
	TestEqual(TEXT("and restores no health"), HealthOf(Player), HealthBefore, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWrungOutControlTest,
	"Cataclysm.Passives.AKillWithoutWrungOutRestoresNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The control: a kill is not a heal for anyone without the node. Issue #1515.
 *
 * THE DEATH HANDLER RETURNED EARLY BEFORE THIS CHANGE and now runs two rules in
 * sequence. This is what fails if the new rule ever runs without its row.
 */
bool FCataclysmWrungOutControlTest::RunTest(const FString&)
{
	using namespace CataclysmSpenderTest;
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = CataclysmFourRowTest::Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Victim = EnemyAtMetres(World, 3.0f);
	if (!TestNotNull(TEXT("an enemy to kill"), Victim))
	{
		return false;
	}

	CataclysmRavagerFervourTest::Hold(Player, {});
	HalfHealth(Player);
	GiveFervour(Player, 50.0f);

	const float HealthBefore = HealthOf(Player);
	CataclysmApplierDeathTest::KilledByThePlayer(Player, Victim);
	TestEqual(TEXT("without Wrung Out a kill restores no health"),
			  HealthOf(Player), HealthBefore, 0.01f);
	TestEqual(TEXT("and spends no Fervour"), FervourOf(Player), 50.0f, 0.001f);
	return true;
}

// ---- Grinding Halt ----------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGrindingHaltGrantsTest,
	"Cataclysm.Passives.GrindingHaltGrantsFervourForACrippledEnemyNear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_keystone_c_kC` Grinding Halt on a real character, read out of the
 * built ASSET. Issue #1515.
 *
 * "Each Crippled enemy within 4 metres of you grants you 1 Fervour per second."
 *
 * THE KEYSTONE ALONE, WITHOUT THE STARTING NODE, so the one Fervour this asserts
 * can only have come from the crippled-enemy row. The starting node grants the
 * same rate over every enemy and would add its own one; that is its own test.
 */
bool FCataclysmGrindingHaltGrantsTest::RunTest(const FString&)
{
	using namespace CataclysmSpenderTest;
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = CataclysmFourRowTest::Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	ACataclysmEnemyCharacter* Near = EnemyAtMetres(World, 3.0f);
	if (!TestNotNull(TEXT("an enemy three metres away"), Near)
		|| !TestTrue(TEXT("and it is crippled"), Cripple(Player, Near)
					 && IsCrippled(Near)))
	{
		return false;
	}

	CataclysmRavagerFervourTest::Hold(Player, {{FName(GrindingHalt), 1}});
	UCataclysmFervour::GainPerSecondStep(Player.AbilitySystem, OneSecond);
	TestEqual(TEXT("one crippled enemy within four metres gives one Fervour a "
				   "second"),
			  FervourOf(Player), 1.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGrindingHaltUncrippledTest,
	"Cataclysm.Passives.GrindingHaltIgnoresAnEnemyThatIsNotCrippled",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The filter: an enemy near but not crippled grants nothing. Issue #1515.
 *
 * THE TEST THE DATA HALF CANNOT VOUCH FOR. It asserts nothing arrives, which is
 * true without the row too, so only a break of the filter itself can show it
 * discriminates.
 */
bool FCataclysmGrindingHaltUncrippledTest::RunTest(const FString&)
{
	using namespace CataclysmSpenderTest;
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = CataclysmFourRowTest::Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Near = EnemyAtMetres(World, 3.0f);
	if (!TestNotNull(TEXT("an enemy three metres away"), Near)
		|| !TestFalse(TEXT("and it is not crippled"), IsCrippled(Near)))
	{
		return false;
	}

	CataclysmRavagerFervourTest::Hold(Player, {{FName(GrindingHalt), 1}});
	UCataclysmFervour::GainPerSecondStep(Player.AbilitySystem, OneSecond);
	TestEqual(TEXT("an enemy near but not crippled gives nothing"),
			  FervourOf(Player), 0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGrindingHaltCountsTest,
	"Cataclysm.Passives.GrindingHaltCountsEachCrippledEnemy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The rate is PER crippled enemy, not a flat rate gated on one. Issue #1515.
 */
bool FCataclysmGrindingHaltCountsTest::RunTest(const FString&)
{
	using namespace CataclysmSpenderTest;
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = CataclysmFourRowTest::Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* First = EnemyAtMetres(World, 3.0f);
	ACataclysmEnemyCharacter* Second = EnemyAtMetres(World, 2.0f);
	if (!TestNotNull(TEXT("a first enemy"), First)
		|| !TestNotNull(TEXT("and a second"), Second)
		|| !TestTrue(TEXT("both crippled"), Cripple(Player, First)
					 && Cripple(Player, Second) && IsCrippled(First)
					 && IsCrippled(Second)))
	{
		return false;
	}

	CataclysmRavagerFervourTest::Hold(Player, {{FName(GrindingHalt), 1}});
	UCataclysmFervour::GainPerSecondStep(Player.AbilitySystem, OneSecond);
	TestEqual(TEXT("two crippled enemies give two a second"), FervourOf(Player),
			  2.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGrindingHaltRadiusTest,
	"Cataclysm.Passives.GrindingHaltIgnoresACrippledEnemyBeyondFourMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The row's `ReachMetres` is four. Issue #1515. */
bool FCataclysmGrindingHaltRadiusTest::RunTest(const FString&)
{
	using namespace CataclysmSpenderTest;
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = CataclysmFourRowTest::Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Far = EnemyAtMetres(World, 5.0f);
	if (!TestNotNull(TEXT("an enemy five metres away"), Far)
		|| !TestTrue(TEXT("and it is crippled"), Cripple(Player, Far)
					 && IsCrippled(Far)))
	{
		return false;
	}

	CataclysmRavagerFervourTest::Hold(Player, {{FName(GrindingHalt), 1}});
	UCataclysmFervour::GainPerSecondStep(Player.AbilitySystem, OneSecond);
	TestEqual(TEXT("a crippled enemy beyond four metres gives nothing"),
			  FervourOf(Player), 0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCrippledCountsTwiceTest,
	"Cataclysm.Passives.ACrippledEnemyCountsForTheStartingNodeAndGrindingHalt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The two rows ADD. Issue #1515.
 *
 * THE STARTING NODE grants one Fervour a second for every enemy within four
 * metres, and GRINDING HALT grants one more for every CRIPPLED enemy there. A
 * crippled enemy is both, so it earns two. They share one rate statistic, which
 * is why Held Ground increases both; this pins that the shared statistic sums
 * the two rows rather than one replacing the other.
 */
bool FCataclysmCrippledCountsTwiceTest::RunTest(const FString&)
{
	using namespace CataclysmSpenderTest;
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = CataclysmFourRowTest::Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Near = EnemyAtMetres(World, 3.0f);
	if (!TestNotNull(TEXT("an enemy three metres away"), Near)
		|| !TestTrue(TEXT("and it is crippled"), Cripple(Player, Near)
					 && IsCrippled(Near)))
	{
		return false;
	}

	CataclysmRavagerFervourTest::Hold(
		Player, {{FName(StartingNode), 1}, {FName(GrindingHalt), 1}});
	UCataclysmFervour::GainPerSecondStep(Player.AbilitySystem, OneSecond);
	TestEqual(TEXT("a crippled enemy earns one from each row, so two"),
			  FervourOf(Player), 2.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// THE THREE RAVAGER NODES THAT READ HOW MANY ENEMIES ONE ATTACK STRUCK. Issue
// #1515. The count and what reads it were built and tested in
// `CataclysmSkillTemplateTests.cpp` and `CataclysmStatPipelineTests.cpp`; these
// three read each node's REAL ROW on a real Ravager, so a row authored with the
// wrong stat, bucket, tag, condition or scale fails here rather than granting
// nothing in play.
// ---------------------------------------------------------------------------

namespace CataclysmEnemiesStruckRowTest
{
	/** `Type.Melee`, or an empty container if the tag does not exist. */
	FGameplayTagContainer MeleeTags()
	{
		FGameplayTagContainer Tags;
		const FGameplayTag Melee = UGameplayTagsManager::Get().RequestGameplayTag(
			FName(TEXT("Type.Melee")), /*ErrorIfNotFound=*/false);
		if (Melee.IsValid())
		{
			Tags.AddTag(Melee);
		}
		return Tags;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveCleavingArcOnARealCharacterTest,
	"Cataclysm.Passives.CleavingArcRaisesARealRavagersAttackDamageForEachEnemyBeyondTheFirst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_basic_b_a2` Cleaving Arc on a real character. Issue #1515.
 *
 * "+1% increased Attack Damage per point for each enemy your attack hits beyond
 * the first." Eight points.
 *
 * A SCALED ROW IS NEVER FOLDED INTO THE ATTRIBUTE, so
 * `AttackDamageIncreasesForSkill` answers, given the count the way a blow gives
 * it. EVERY READING IS A DIFFERENCE FROM ONE ENEMY STRUCK, so whatever else the
 * character's attack damage increases hold cancels out and only this row is
 * left.
 */
bool FCataclysmPassiveCleavingArcOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ravager_basic_b_a2"));

	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	if (!TestEqual(TEXT("Cleaving Arc grants one stat"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and it is attack damage"), Effects[0]->Stat,
			  FString(TEXT("attack_damage")));
	TestEqual(TEXT("stated as an increase"), Effects[0]->ValueKind,
			  FString(TEXT("increased")));
	TestEqual(TEXT("of one a point"), Effects[0]->ValuePerPoint, 1.0f);
	TestEqual(TEXT("scaled by each enemy the attack struck beyond the first"),
			  Effects[0]->Scale, FString(TEXT("enemies_hit_beyond_the_first")));
	TestEqual(TEXT("one step at a time"), Effects[0]->ScaleStep, 1.0f);
	TestEqual(TEXT("and requiring no tag, because the node says \"your attack\""),
			  Effects[0]->RequiredTags, FString());

	// THE INCREASES FOR AN ATTACK THAT STRUCK THIS MANY ENEMIES TOGETHER, as a
	// fraction. -1 is a blow that carries no count.
	const auto IncreasesFor = [&Player](int32 EnemiesStruckTogether)
	{
		return Player.AbilitySystem->AttackDamageIncreasesForSkill(
			FGameplayTagContainer(), -1.0f, -1.0f, -1.0f, false, nullptr,
			EnemiesStruckTogether);
	};

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 8);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);

	TestEqual(TEXT("eight points are worth 16% more against three enemies "
				   "struck than against one"),
			  IncreasesFor(3) - IncreasesFor(1), 0.16f, 0.0001f);
	TestEqual(TEXT("and 8% more against two"),
			  IncreasesFor(2) - IncreasesFor(1), 0.08f, 0.0001f);
	TestEqual(TEXT("and a blow carrying no count gets what one enemy gets"),
			  IncreasesFor(-1) - IncreasesFor(1), 0.0f, 0.0001f);

	// AND GIVING THE POINTS BACK TAKES IT AWAY, so the difference above belongs
	// to the points and to nothing else on the character.
	Player.State->SetPassiveAllocation(FCataclysmPassiveAllocation(),
									   TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("with the points given back, three enemies are worth no "
				   "more than one"),
			  IncreasesFor(3) - IncreasesFor(1), 0.0f, 0.0001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveBoughtWithRuinOnARealCharacterTest,
	"Cataclysm.Passives.BoughtWithRuinLetsARealRavagersMeleeAttacksBuyDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_basic_b_b2` Bought With Ruin on a real character. Issue #1515.
 *
 * "Each enemy your melee attack hits beyond the first costs 2 Fervour and deals
 * +3% increased damage per point. If you cannot pay, the attack still hits but
 * gains nothing." Eight points.
 *
 * THE ROW HOLDS THE PERCENTAGE ONLY. The 2 Fervour is
 * `UCataclysmFervour::ExtraEnemyHitCost`, because no node changes it, and what
 * the purchase does is pinned by the Skills tests that give the stat directly.
 * This reads what the real row gives, where the purchase asks for it: through
 * `StatForSkill` with the attacking skill's own tags.
 */
bool FCataclysmPassiveBoughtWithRuinOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using namespace CataclysmEnemiesStruckRowTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ravager_basic_b_b2"));
	const FName Stat(UCataclysmFervour::IncreasedDamageBoughtPerExtraEnemyHitStat);

	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	if (!TestEqual(TEXT("Bought With Ruin grants one stat"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and it is the damage bought for each extra enemy"),
			  Effects[0]->Stat,
			  FString(TEXT("increased_damage_bought_per_extra_enemy_hit")));
	TestEqual(TEXT("stated as a flat amount, because the stat starts at zero"),
			  Effects[0]->ValueKind, FString(TEXT("flat")));
	TestEqual(TEXT("of three a point"), Effects[0]->ValuePerPoint, 3.0f);
	TestEqual(TEXT("for melee attacks only"), Effects[0]->RequiredTags,
			  FString(TEXT("Type.Melee")));
	TestEqual(TEXT("and carrying no condition"), Effects[0]->Condition,
			  FString());

	const FGameplayTagContainer Melee = MeleeTags();
	if (!TestEqual(TEXT("the melee tag exists in the vocabulary"), Melee.Num(), 1))
	{
		return false;
	}

	const FGameplayAttribute Bought = UCataclysmClassResourceAttributeSet::
		GetIncreasedDamageBoughtPerExtraEnemyHitAttribute();

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 8);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);

	const float Attribute = Player.AbilitySystem->GetNumericAttribute(Bought);

	TestEqual(TEXT("eight points let a melee attack buy 24% for each enemy "
				   "beyond the first"),
			  Player.AbilitySystem->StatForSkill(Stat, Melee, Attribute), 24.0f,
			  0.001f);
	TestEqual(TEXT("and an attack that is not melee buys nothing"),
			  Player.AbilitySystem->StatForSkill(Stat, FGameplayTagContainer(),
												 Attribute),
			  0.0f, 0.001f);

	Player.State->SetPassiveAllocation(FCataclysmPassiveAllocation(),
									   TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	TestEqual(TEXT("and with the points given back a melee attack buys nothing"),
			  Player.AbilitySystem->StatForSkill(
				  Stat, Melee, Player.AbilitySystem->GetNumericAttribute(Bought)),
			  0.0f, 0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveSunderingOnARealCharacterTest,
	"Cataclysm.Passives.SunderingIgnoresArmourOnlyWhenARealRavagersMeleeAttackStrikesThree",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_keystone_b_kA` Sundering on a real character. Issue #1515.
 *
 * "Your melee attacks ignore enemy Armor entirely when they hit three or more
 * enemies at once."
 *
 * "ENTIRELY" IS 100 POINTS OF ARMOUR PENETRATION, the share of armour a blow
 * ignores, which the damage calculation clamps to 100. A defender that forbids
 * penetration still keeps its armour; the decisions entry of 2026-09-16 on the
 * count records why.
 *
 * READ THE WAY THE DEFENDER'S ARMOUR LOOKUP READS IT: `StatForSkill` with the
 * skill's tags and the count the blow carried. Every reading is a difference
 * from the attribute, so any other source of penetration cancels out.
 */
bool FCataclysmPassiveSunderingOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using namespace CataclysmEnemiesStruckRowTest;
	using Combat = UCataclysmCombatAttributeSet;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ravager_keystone_b_kA"));
	const FName Stat(TEXT("armor_penetration"));

	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	if (!TestEqual(TEXT("Sundering grants one stat"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and it is armour penetration"), Effects[0]->Stat,
			  FString(TEXT("armor_penetration")));
	TestEqual(TEXT("stated as a flat amount"), Effects[0]->ValueKind,
			  FString(TEXT("flat")));
	TestEqual(TEXT("of a hundred, which is all of it"),
			  Effects[0]->ValuePerPoint, 100.0f);
	TestEqual(TEXT("for melee attacks only"), Effects[0]->RequiredTags,
			  FString(TEXT("Type.Melee")));
	TestEqual(TEXT("when the attack struck at least"), Effects[0]->Condition,
			  FString(TEXT("enemies_hit_at_least")));
	TestEqual(TEXT("three enemies"), Effects[0]->ConditionValue, 3.0f);

	const FGameplayTagContainer Melee = MeleeTags();
	if (!TestEqual(TEXT("the melee tag exists in the vocabulary"), Melee.Num(), 1))
	{
		return false;
	}

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);

	const float Attribute = Player.AbilitySystem->GetNumericAttribute(
		Combat::GetArmorPenetrationAttribute());

	// WHAT A BLOW WITH THESE TAGS THAT STRUCK THIS MANY ENEMIES TOGETHER GETS ON
	// TOP OF THE ATTRIBUTE. -1 is a blow that carries no count.
	const auto AddedFor = [&](const FGameplayTagContainer& Tags,
							  int32 EnemiesStruckTogether)
	{
		return Player.AbilitySystem->StatForSkill(
				   Stat, Tags, Attribute, -1.0f, FCataclysmBlowContext(), -1.0f,
				   -1.0f, false, nullptr, EnemiesStruckTogether)
			- Attribute;
	};

	TestEqual(TEXT("a melee attack striking three enemies ignores all armour"),
			  AddedFor(Melee, 3), 100.0f, 0.001f);
	TestEqual(TEXT("and one striking four does too"), AddedFor(Melee, 4),
			  100.0f, 0.001f);
	TestEqual(TEXT("a melee attack striking two ignores none of it"),
			  AddedFor(Melee, 2), 0.0f, 0.001f);
	TestEqual(TEXT("an attack that is not melee, striking three, ignores none"),
			  AddedFor(FGameplayTagContainer(), 3), 0.0f, 0.001f);
	TestEqual(TEXT("and a blow carrying no count ignores none"),
			  AddedFor(Melee, -1), 0.0f, 0.001f);

	return true;
}

// ---------------------------------------------------------------------------
// THREE ROWS THAT NEEDED NO NEW MECHANISM OF THEIR OWN. Issue #1515. Each test
// reads its row out of the table the game loads, so a row authored with the
// wrong stat, bucket, value, tag, condition or scale fails here rather than
// granting the wrong thing in play.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveStartingNodePerHitRowTest,
	"Cataclysm.Passives.TheRavagersStartingNodeGrantsFervourForEachEnemyItsAttacksHit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_basic_spine_000`, the Ravager's starting node, on a real character:
 * its fourth row. Issue #1515.
 *
 * "Enemies in reach generate Fervour: 1 for each enemy your attacks hit, and 1
 * per second for every enemy within 4 metres of you."
 *
 * THE ROW HOLDS ONE AND NOTHING IS COUNTED HERE. The enemies are counted where
 * the blows land, by `UCataclysmFervour::GainForEnemiesHit`, whose own tests in
 * `CataclysmSkillTemplateTests.cpp` record this modifier directly. This reads
 * the real row where that function asks for it: through `StatForSkill`.
 */
bool FCataclysmPassiveStartingNodePerHitRowTest::RunTest(const FString&)
{
	using namespace CataclysmRavagerFervourTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = CataclysmFourRowTest::Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, FName(StartingNode));
	TestEqual(TEXT("the starting node grants four stats"), Effects.Num(), 4);

	const FCataclysmPassiveEffectRow* PerHit = nullptr;
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		if (Row && Row->Stat == TEXT("fervour_per_enemy_hit"))
		{
			PerHit = Row;
		}
	}
	if (!TestNotNull(TEXT("and one of them is Fervour for each enemy hit"), PerHit))
	{
		return false;
	}
	TestEqual(TEXT("stated as a flat count"), PerHit->ValueKind,
			  FString(TEXT("flat")));
	TestEqual(TEXT("of one"), PerHit->ValuePerPoint, 1.0f);
	TestEqual(TEXT("for any attack"), PerHit->RequiredTags, FString());
	TestEqual(TEXT("with no condition"), PerHit->Condition, FString());
	TestEqual(TEXT("and no scale, because the enemies are counted where the "
				   "blows land"),
			  PerHit->Scale, FString());

	const FName Stat(UCataclysmFervour::PerEnemyHitStat);
	const auto PerEnemy = [&Player, &Stat]()
	{
		return Player.AbilitySystem->StatForSkill(Stat, FGameplayTagContainer(),
												  0.0f);
	};

	Hold(Player, TMap<FName, int32>());
	TestEqual(TEXT("a Ravager without the node earns nothing for an enemy hit"),
			  PerEnemy(), 0.0f, 0.001f);

	Hold(Player, {{FName(StartingNode), 1}});
	TestEqual(TEXT("holding the starting node earns one for each enemy hit"),
			  PerEnemy(), 1.0f, 0.001f);

	Hold(Player, TMap<FName, int32>());
	TestEqual(TEXT("and giving the point back takes it away"), PerEnemy(), 0.0f,
			  0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassivePressTheAdvantageRowTest,
	"Cataclysm.Passives.PressTheAdvantageGrantsSpellDamageForEachMinionHeld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_basic_a_b2` Press the Advantage, read out of the tables the game
 * loads. Issue #1515.
 *
 * "+2% increased Spell Damage per point for each minion you have."
 *
 * THROUGH THE TREE'S OWN ACCUMULATION AND THE STAT PIPELINE, the way the test of
 * The Final Pact's second option reads its rows, with the number of minions
 * stated in the conditions. Eight points and three minions are 48 percentage
 * points, and no minions are none.
 */
bool FCataclysmPassivePressTheAdvantageRowTest::RunTest(const FString&)
{
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable)
		|| !TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ritualist_basic_a_b2"));

	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	if (!TestEqual(TEXT("Press the Advantage grants one stat"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and it is spell damage"), Effects[0]->Stat,
			  FString(TEXT("spell_damage")));
	TestEqual(TEXT("stated as an increase"), Effects[0]->ValueKind,
			  FString(TEXT("increased")));
	TestEqual(TEXT("of two a point"), Effects[0]->ValuePerPoint, 2.0f);
	TestEqual(TEXT("for each minion held"), Effects[0]->Scale,
			  FString(TEXT("minions_held")));
	TestEqual(TEXT("one minion at a time"), Effects[0]->ScaleStep, 1.0f);

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 8);
	const TMap<FName, TArray<FCataclysmStatModifier>> Granted =
		UCataclysmPassiveTree::ModifiersFor(Allocation, NodeTable, EffectTable,
											{FName(TEXT("Demonic"))});
	const TArray<FCataclysmStatModifier>* SpellDamage =
		Granted.Find(FName(TEXT("spell_damage")));
	if (!TestNotNull(TEXT("eight points grant spell damage"), SpellDamage))
	{
		return false;
	}

	const auto IncreasesWith = [SpellDamage](int32 Minions)
	{
		FCataclysmStatConditions State;
		State.MinionsHeld = Minions;
		return UCataclysmStatPipeline::Evaluate(
			100.0f, *SpellDamage, FGameplayTagContainer(), State).SumOfIncreases;
	};

	TestEqual(TEXT("with no minions it grants nothing"), IncreasesWith(0), 0.0f,
			  0.001f);
	TestEqual(TEXT("with three it grants 48 percentage points: two a point, "
				   "eight points, three minions"),
			  IncreasesWith(3), 48.0f, 0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveHeadlongSecondClauseRowTest,
	"Cataclysm.Passives.HeadlongsFirstMeleeAttackAfterMovingFiveMetresDealsFiftyPercentMore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The First Onslaught's third option, Headlong, read out of the tables the game
 * loads: its second clause. Issue #1515.
 *
 * "+25% increased Movement Speed, and your first melee attack after moving 5
 * metres deals 50% more damage." "50% increased" until the Ravager tree rework
 * of 2026-11-24, which moved the vows' damage clauses to "more".
 *
 * THE CONDITION IS HOW FAR THE ATTACKER MOVED BEFORE THE ATTACK, measured when
 * the skill is paid for and reset at each attack, which is what makes it the
 * first attack after moving. It holds at five metres or more and refuses a blow
 * that carries no distance. Read through the tree's own accumulation and the
 * stat pipeline, as The Final Pact's test reads its option.
 */
bool FCataclysmPassiveHeadlongSecondClauseRowTest::RunTest(const FString&)
{
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable)
		|| !TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Capstone(TEXT("Ravager_capstone_25"));

	const FCataclysmPassiveEffectRow* Clause = nullptr;
	for (const FCataclysmPassiveEffectRow* Row :
		 UCataclysmPassiveTree::EffectsFor(EffectTable, Capstone))
	{
		if (Row && Row->Option == 3 && Row->Stat == TEXT("attack_damage"))
		{
			Clause = Row;
		}
	}
	if (!TestNotNull(TEXT("Headlong has an attack damage row"), Clause))
	{
		return false;
	}
	TestEqual(TEXT("stated as a multiplier, the rework of 2026-11-24: 50% more"), Clause->ValueKind,
			  FString(TEXT("more")));
	TestEqual(TEXT("of fifty"), Clause->ValuePerPoint, 50.0f);
	TestEqual(TEXT("for melee attacks only"), Clause->RequiredTags,
			  FString(TEXT("Type.Melee")));
	TestEqual(TEXT("after moving at least"), Clause->Condition,
			  FString(TEXT("metres_moved_before_attack")));
	TestEqual(TEXT("five metres"), Clause->ConditionValue, 5.0f);

	FCataclysmPassiveAllocation Picked;
	Picked.Add(Capstone, 1);
	Picked.SetChosenOption(Capstone, 3);
	const TMap<FName, TArray<FCataclysmStatModifier>> Granted =
		UCataclysmPassiveTree::ModifiersFor(Picked, NodeTable, EffectTable,
											{FName(TEXT("Demonic"))});
	const TArray<FCataclysmStatModifier>* AttackDamage =
		Granted.Find(FName(TEXT("attack_damage")));
	if (!TestNotNull(TEXT("choosing Headlong grants attack damage"), AttackDamage))
	{
		return false;
	}

	FGameplayTagContainer Melee;
	const FGameplayTag MeleeTag = UCataclysmDamageCalculation::MeleeTag();
	if (MeleeTag.IsValid())
	{
		Melee.AddTag(MeleeTag);
	}
	if (!TestEqual(TEXT("the melee tag exists"), Melee.Num(), 1))
	{
		return false;
	}

	// THE "MORE" MULTIPLIER, since the rework of 2026-11-24 moved the vows'
	// damage clauses to "more" (the owner's ruling that day). One means nothing.
	const auto MoreAfter = [AttackDamage](float Metres,
										  const FGameplayTagContainer& Tags)
	{
		FCataclysmStatConditions State;
		State.MetresMovedBeforeBlow = Metres;
		return UCataclysmStatPipeline::Evaluate(100.0f, *AttackDamage, Tags, State)
			.MoreMultiplier;
	};

	TestEqual(TEXT("a melee attack after moving six metres deals 50% more"),
			  MoreAfter(6.0f, Melee), 1.5f, 0.001f);
	TestEqual(TEXT("and after exactly five, because the condition is at least"),
			  MoreAfter(5.0f, Melee), 1.5f, 0.001f);
	TestEqual(TEXT("after four it gains nothing"), MoreAfter(4.0f, Melee),
			  1.0f, 0.001f);
	TestEqual(TEXT("an attack that is not melee gains nothing after six"),
			  MoreAfter(6.0f, FGameplayTagContainer()), 1.0f, 0.001f);
	TestEqual(TEXT("and a blow that carries no distance gains nothing"),
			  MoreAfter(-1.0f, Melee), 1.0f, 0.001f);

	return true;
}

// ---- Two death rules that cost nothing: Long Hold and Fed by the Fallen -----

namespace CataclysmDeathRewardsTest
{
	using namespace CataclysmFourRowTest;

	/** A flat row of one stat, the shape each capstone option's row will take. */
	FCataclysmStatModifier Flat(float Value)
	{
		FCataclysmStatModifier Made;
		Made.Bucket = ECataclysmStatBucket::Flat;
		Made.Source = ECataclysmModifierSource::PassiveKeystone;
		Made.Value = Value;
		return Made;
	}

	/**
	 * Record these stats as the character's stat lines, one flat row each.
	 *
	 * STATED HERE BECAUSE THE ASSET DOES NOT CARRY THE ROWS YET: they follow in a
	 * later turn of the design workbook. WHOLESALE, as `SetStatInputs` always
	 * is. The kill and death routes read nothing else off a stat line: health,
	 * its maximum and the pool are attributes, and a stat with nothing recorded
	 * answers its attribute.
	 */
	void Record(FRealCharacter& Player, const TMap<FName, float>& FlatByStat)
	{
		TMap<FName, FCataclysmStatInputs> Lines;
		for (const TPair<FName, float>& Each : FlatByStat)
		{
			FCataclysmStatInputs& Line = Lines.FindOrAdd(Each.Key);
			Line.Base = 0.0f;
			Line.Modifiers.Add(Flat(Each.Value));
		}
		Player.AbilitySystem->SetStatInputs(MoveTemp(Lines));
	}

	/** Health as a share of the maximum, so a reading names no class's pool size. */
	float ShareOfMaximum(const FRealCharacter& Player, float Health)
	{
		const float Maximum = Player.AbilitySystem->GetNumericAttribute(
			UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
		return Maximum > 0.0f ? Health / Maximum : -1.0f;
	}

	float MaximumFervourOf(const FRealCharacter& Player)
	{
		return Player.AbilitySystem->GetNumericAttribute(
			UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute());
	}

	/** How far this body stands from the player, in metres. */
	float MetresFrom(const FRealCharacter& Player, const AActor* Other)
	{
		return FVector::Dist(Player.Character->GetActorLocation(),
							 Other->GetActorLocation()) / 100.0f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLongHoldRestoresOnAKillTest,
	"Cataclysm.DeathRewards.LongHoldRestoresHealthOnAKillAndNothingOnADeathItDidNotCause",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Ravager's Long Hold capstone option on a real character. Issue #1515.
 *
 * "Killing an enemy restores 5% of your maximum health."
 *
 * THE BREAK THIS IS FOR: paying the restoration on a death this character did
 * not cause. The kill comes first, so a version that restores on no death at
 * all fails as well, and the kill at full health holds the ceiling.
 *
 * EVERY READING IS A SHARE OF THE MAXIMUM, so no assertion depends on how much
 * health a Ravager has at the level the test world gives it.
 */
bool FCataclysmLongHoldRestoresOnAKillTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmSpenderTest;
	using namespace CataclysmRavagerFervourTest;
	using namespace CataclysmDeathRewardsTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = CataclysmFourRowTest::Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager"), Player.IsComplete()))
	{
		return false;
	}

	ACataclysmEnemyCharacter* Killed = CataclysmApplierDeathTest::SpawnEnemy(
		World, FVector(3.0f * Metre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* DiedAnyway = CataclysmApplierDeathTest::SpawnEnemy(
		World, FVector(0.0f, 3.0f * Metre, 0.0f));
	ACataclysmEnemyCharacter* KilledAtFull = CataclysmApplierDeathTest::SpawnEnemy(
		World, FVector(-3.0f * Metre, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("an enemy to kill"), Killed)
		|| !TestNotNull(TEXT("an enemy that dies to nobody"), DiedAnyway)
		|| !TestNotNull(TEXT("an enemy to kill at full health"), KilledAtFull))
	{
		return false;
	}

	Record(Player, {{FName(UCataclysmFervour::HealthRestoredOnKillAtNoCostStat), 5.0f}});
	HalfHealth(Player);
	GiveFervour(Player, 50.0f);

	const float BeforeKill = HealthOf(Player);
	CataclysmApplierDeathTest::KilledByThePlayer(Player, Killed);
	TestEqual(TEXT("a kill restores five per cent of maximum health"),
			  ShareOfMaximum(Player, HealthOf(Player) - BeforeKill), 0.05f, 0.001f);
	TestEqual(TEXT("and spends no Fervour"), FervourOf(Player), 50.0f, 0.001f);

	const float BeforeOtherDeath = HealthOf(Player);
	UCataclysmCombatEvents::NoteDeath(DiedAnyway);
	TestEqual(TEXT("a death this Ravager did not cause restores nothing"),
			  ShareOfMaximum(Player, HealthOf(Player) - BeforeOtherDeath), 0.0f,
			  0.001f);

	Player.AbilitySystem->SetNumericAttributeBase(
		UCataclysmVitalAttributeSet::GetHealthAttribute(), MaxHealthOf(Player));
	CataclysmApplierDeathTest::KilledByThePlayer(Player, KilledAtFull);
	TestEqual(TEXT("and a kill at full health leaves it at full"),
			  ShareOfMaximum(Player, HealthOf(Player)), 1.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLongHoldBeforeWrungOutTest,
	"Cataclysm.DeathRewards.LongHoldHealsBeforeWrungOutBuysAnything",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Long Hold and Wrung Out held together. Issue #1515.
 *
 * RULED 2026-09-17 under the project owner's delegation: the restoration that
 * costs nothing runs first. A Ravager three per cent below full is healed to
 * full by Long Hold's five, and Wrung Out, finding full health, spends nothing.
 * In the other order Wrung Out would spend five Fervour to restore the same
 * three per cent.
 *
 * THE FIRST KILL IS THE CONTROL. From half health both run: five per cent at no
 * cost and six bought with five Fervour. Without it, "no Fervour was spent"
 * could pass because Wrung Out never ran at all.
 */
bool FCataclysmLongHoldBeforeWrungOutTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmSpenderTest;
	using namespace CataclysmRavagerFervourTest;
	using namespace CataclysmDeathRewardsTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = CataclysmFourRowTest::Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager"), Player.IsComplete()))
	{
		return false;
	}

	ACataclysmEnemyCharacter* First = CataclysmApplierDeathTest::SpawnEnemy(
		World, FVector(3.0f * Metre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Second = CataclysmApplierDeathTest::SpawnEnemy(
		World, FVector(0.0f, 3.0f * Metre, 0.0f));
	if (!TestNotNull(TEXT("a first enemy to kill"), First)
		|| !TestNotNull(TEXT("a second enemy to kill"), Second))
	{
		return false;
	}

	Record(Player, {
		{FName(UCataclysmFervour::HealthRestoredOnKillAtNoCostStat), 5.0f},
		{FName(UCataclysmFervour::HealthRestoredOnKillStat),
		 static_cast<float>(WrungOutPoints)}});
	GiveFervour(Player, 50.0f);

	HalfHealth(Player);
	const float BeforeFirst = HealthOf(Player);
	CataclysmApplierDeathTest::KilledByThePlayer(Player, First);
	TestEqual(TEXT("from half health both run: five per cent free and six bought"),
			  ShareOfMaximum(Player, HealthOf(Player) - BeforeFirst), 0.11f, 0.001f);
	TestEqual(TEXT("and the six cost five Fervour"), FervourOf(Player), 45.0f, 0.001f);

	Player.AbilitySystem->SetNumericAttributeBase(
		UCataclysmVitalAttributeSet::GetHealthAttribute(),
		MaxHealthOf(Player) * 0.97f);
	CataclysmApplierDeathTest::KilledByThePlayer(Player, Second);
	TestEqual(TEXT("three per cent below full, the kill heals to full"),
			  ShareOfMaximum(Player, HealthOf(Player)), 1.0f, 0.001f);
	TestEqual(TEXT("and Wrung Out, finding full health, spends no Fervour"),
			  FervourOf(Player), 45.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFedByTheFallenRadiusTest,
	"Cataclysm.DeathRewards.TheDeathNearbyRowGrantsFervourForAnEnemyDyingWithinTenMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `fervour_on_enemy_death_nearby` on a real character, granted by hand. Issue #1515.
 * The Ritualist's Fed by the Fallen capstone option until the demonic tree rework
 * of 2026-11-24; the Masochist's Gorge and the Ravager's Swing Through since.
 *
 * "You gain 10 Fervour whenever an enemy dies within 10 metres of you."
 *
 * THE BREAK THIS IS FOR: the worn rows' three metres read in place of ten. Six
 * metres is inside ten and outside three, so both deaths there fail under it,
 * and twelve is outside both.
 *
 * WHOEVER KILLED IT: the first enemy dies to nobody here and the second to this
 * Ritualist. Ruled 2026-09-17: any enemy's death counts, the character's own
 * kills included.
 */
bool FCataclysmFedByTheFallenRadiusTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmRavagerFervourTest;
	using namespace CataclysmDeathRewardsTest;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRitualist.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = CataclysmFourRowTest::Spawn(World);
	if (!TestTrue(TEXT("a possessed Ritualist"), Player.IsComplete()))
	{
		return false;
	}

	ACataclysmEnemyCharacter* SixAway = CataclysmApplierDeathTest::SpawnEnemy(
		World, FVector(6.0f * Metre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* KilledSixAway = CataclysmApplierDeathTest::SpawnEnemy(
		World, FVector(0.0f, 6.0f * Metre, 0.0f));
	ACataclysmEnemyCharacter* TwelveAway = CataclysmApplierDeathTest::SpawnEnemy(
		World, FVector(-12.0f * Metre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* AtMaximum = CataclysmApplierDeathTest::SpawnEnemy(
		World, FVector(0.0f, -6.0f * Metre, 0.0f));
	if (!TestNotNull(TEXT("an enemy six metres away"), SixAway)
		|| !TestNotNull(TEXT("an enemy to kill six metres away"), KilledSixAway)
		|| !TestNotNull(TEXT("an enemy twelve metres away"), TwelveAway)
		|| !TestNotNull(TEXT("an enemy for the full bar"), AtMaximum))
	{
		return false;
	}
	if (!TestTrue(TEXT("six metres is inside ten and outside three"),
				  MetresFrom(Player, SixAway) > 5.5f && MetresFrom(Player, SixAway) < 6.5f
				  && MetresFrom(Player, KilledSixAway) > 5.5f
				  && MetresFrom(Player, KilledSixAway) < 6.5f
				  && MetresFrom(Player, AtMaximum) > 5.5f
				  && MetresFrom(Player, AtMaximum) < 6.5f)
		|| !TestTrue(TEXT("and twelve is outside ten"),
					 MetresFrom(Player, TwelveAway) > 11.5f))
	{
		return false;
	}

	Record(Player, {{FName(UCataclysmFervour::OnEnemyDeathNearbyStat), 10.0f}});

	// AN EMPTY BAR TO START, so a pool that began full cannot read as a death
	// that granted nothing.
	GiveFervour(Player, -FervourOf(Player));
	if (!TestEqual(TEXT("the bar starts empty"), FervourOf(Player), 0.0f, 0.001f)
		|| !TestTrue(TEXT("and can hold more than twenty"),
					 MaximumFervourOf(Player) > 20.0f))
	{
		return false;
	}

	const float BeforeSix = FervourOf(Player);
	UCataclysmCombatEvents::NoteDeath(SixAway);
	TestEqual(TEXT("an enemy dying six metres away, killed by nobody here, grants ten"),
			  FervourOf(Player) - BeforeSix, 10.0f, 0.001f);

	// THE KILL IS SPLIT FROM ITS ANNOUNCEMENT HERE, so the test can show the blow
	// is on record as the Ritualist's before the death is announced. Without that
	// check, a blow that recorded nobody would make this a second death killed by
	// nobody, and the case would pass without being the case it names.
	const float BeforeKilled = FervourOf(Player);
	UCataclysmSkillEffects::ApplyHit(Player.Character, KilledSixAway,
									 CataclysmApplierDeathTest::FullSwing,
									 FGameplayTagContainer());
	const UCataclysmAbilitySystemComponent* VictimSystem =
		Cast<UCataclysmAbilitySystemComponent>(
			UCataclysmTargeting::AbilitySystemOf(KilledSixAway));
	if (!TestTrue(TEXT("the killing blow is on record as the Ritualist's"),
				  VictimSystem && VictimSystem->GetLastBlow().IsOnRecord()
				  && VictimSystem->GetLastBlow().Attacker.Get() == Player.Character))
	{
		return false;
	}
	UCataclysmCombatEvents::NoteDeath(KilledSixAway);
	TestEqual(TEXT("and one this Ritualist kills there grants ten as well"),
			  FervourOf(Player) - BeforeKilled, 10.0f, 0.001f);

	const float BeforeTwelve = FervourOf(Player);
	UCataclysmCombatEvents::NoteDeath(TwelveAway);
	TestEqual(TEXT("one dying twelve metres away grants nothing"),
			  FervourOf(Player) - BeforeTwelve, 0.0f, 0.001f);

	GiveFervour(Player, MaximumFervourOf(Player) - FervourOf(Player));
	if (!TestEqual(TEXT("the bar is full before the last death"),
				   FervourOf(Player), MaximumFervourOf(Player), 0.001f))
	{
		return false;
	}
	UCataclysmCombatEvents::NoteDeath(AtMaximum);
	TestEqual(TEXT("and a full bar stays at its maximum"),
			  FervourOf(Player), MaximumFervourOf(Player), 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFedByTheFallenOwnMinionTest,
	"Cataclysm.DeathRewards.TheDeathNearbyRowGrantsNothingForTheRitualistsOwnMinion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "WHENEVER AN ENEMY DIES", AND THE RITUALIST'S OWN MINION IS NOT AN ENEMY.
 * Issue #1515. Ruled 2026-09-17 under the project owner's delegation, the
 * rule the worn rows' nearby death already follows: a minion dying beside its
 * summoner is announced exactly as an enemy's death is.
 *
 * THE BREAK THIS IS FOR: letting any death through Fed by the Fallen's branch.
 * The enemy comes after, as near, so a version refusing every death fails too.
 *
 * THE MINION DIES BY THE ROUTE PLAY USES: health written to zero reaches the
 * body's own death handling, which announces the death.
 */
bool FCataclysmFedByTheFallenOwnMinionTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmRavagerFervourTest;
	using namespace CataclysmDeathRewardsTest;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRitualist.IsUsable()))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = CataclysmFourRowTest::Spawn(World);
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	if (!TestTrue(TEXT("a possessed Ritualist"), Player.IsComplete())
		|| !TestNotNull(TEXT("the announcements"), Events))
	{
		return false;
	}

	Record(Player, {{FName(UCataclysmFervour::OnEnemyDeathNearbyStat), 10.0f}});
	GiveFervour(Player, -FervourOf(Player));
	if (!TestEqual(TEXT("the bar starts empty"), FervourOf(Player), 0.0f, 0.001f))
	{
		return false;
	}

	ACataclysmMinion* Imp = ACataclysmMinion::Spawn(
		Player.Character, FVector(2.0f * Metre, 0.0f, 0.0f), /*Lifetime=*/60.0f,
		/*bBurns=*/false);
	UAbilitySystemComponent* ImpSystem = UCataclysmTargeting::AbilitySystemOf(Imp);
	if (!TestNotNull(TEXT("a minion"), Imp)
		|| !TestNotNull(TEXT("with an ability system"), ImpSystem)
		|| !TestEqual(TEXT("on the Ritualist's side"),
					  static_cast<int32>(UCataclysmTeams::AttitudeBetween(
						  Player.Character, Imp)),
					  static_cast<int32>(ETeamAttitude::Friendly))
		|| !TestTrue(TEXT("and inside ten metres"), MetresFrom(Player, Imp) < 10.0f))
	{
		return false;
	}

	const float BeforeMinion = FervourOf(Player);
	const int32 DeathsBefore = static_cast<int32>(Events->DeathsSent());
	ImpSystem->SetNumericAttributeBase(
		UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
	if (!TestTrue(TEXT("the minion died"), UCataclysmSkillEffects::IsDead(Imp))
		|| !TestEqual(TEXT("and its death was announced"),
					  static_cast<int32>(Events->DeathsSent()), DeathsBefore + 1))
	{
		return false;
	}
	TestEqual(TEXT("the Ritualist's own minion dying two metres away grants nothing"),
			  FervourOf(Player) - BeforeMinion, 0.0f, 0.001f);

	ACataclysmEnemyCharacter* Enemy = CataclysmApplierDeathTest::SpawnEnemy(
		World, FVector(0.0f, 2.0f * Metre, 0.0f));
	if (!TestNotNull(TEXT("an enemy"), Enemy)
		|| !TestEqual(TEXT("on the other side"),
					  static_cast<int32>(UCataclysmTeams::AttitudeBetween(
						  Player.Character, Enemy)),
					  static_cast<int32>(ETeamAttitude::Hostile)))
	{
		return false;
	}
	const float BeforeEnemy = FervourOf(Player);
	UCataclysmCombatEvents::NoteDeath(Enemy);
	TestEqual(TEXT("and an enemy dying as near grants ten"),
			  FervourOf(Player) - BeforeEnemy, 10.0f, 0.001f);
	return true;
}

// ---- The four rows of 2026-09-17: two stat scales and two death rules -------

namespace CataclysmFourRowsReadTest
{
	/** The one row a node or capstone option carries for this stat, or null. */
	const FCataclysmPassiveEffectRow* RowFor(const UDataTable* EffectTable,
											 const TCHAR* Node, int32 Option,
											 const TCHAR* Stat)
	{
		const FCataclysmPassiveEffectRow* Found = nullptr;
		for (const FCataclysmPassiveEffectRow* Row :
			 UCataclysmPassiveTree::EffectsFor(EffectTable, FName(Node)))
		{
			if (Row && Row->Option == Option && Row->Stat == Stat)
			{
				Found = Row;
			}
		}
		return Found;
	}

	/** What spending these points, and choosing this option, grants one stat. */
	const TArray<FCataclysmStatModifier>* Granted(
		TMap<FName, TArray<FCataclysmStatModifier>>& Out,
		const UDataTable* NodeTable, const UDataTable* EffectTable,
		const TCHAR* Node, int32 Points, int32 Option, const TCHAR* Stat)
	{
		FCataclysmPassiveAllocation Allocation;
		Allocation.Add(FName(Node), Points);
		if (Option > 0)
		{
			Allocation.SetChosenOption(FName(Node), Option);
		}
		Out = UCataclysmPassiveTree::ModifiersFor(Allocation, NodeTable, EffectTable,
												  {FName(TEXT("Demonic"))});
		return Out.Find(FName(Stat));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveWeightAgainstThemRowTest,
	"Cataclysm.Passives.ThrongedTakesFiveFervourOffTheUltimateForEachEnemyWithinFourMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Third Onslaught's second option, Thronged, read out of the tables the game
 * loads. The Ravager tree rework of 2026-11-24, which replaced Weight Against
 * Them ("+1% increased Attack Damage for every 2% of Damage Reduction you have")
 * in this place; the class name is kept so the test keeps its slot.
 *
 * "Your Ultimate costs 5 less Fervour for each enemy within 4 metres of you when
 * you use it."
 *
 * Through the tree's own accumulation and the stat pipeline, as Headlong's test
 * reads its clause, with the enemies' distances stated in the conditions. What
 * the cost does with the figure, and the count a real world gives, is
 * `Cataclysm.Thronged.`.
 */
bool FCataclysmPassiveWeightAgainstThemRowTest::RunTest(const FString&)
{
	using namespace CataclysmFourRowsReadTest;

	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable)
		|| !TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FCataclysmPassiveEffectRow* Row = RowFor(
		EffectTable, TEXT("Ravager_capstone_100"), 2, TEXT("ultimate_fervour_cost_reduction"));
	if (!TestNotNull(TEXT("Thronged has a row taking Fervour off the Ultimate"), Row))
	{
		return false;
	}
	TestEqual(TEXT("stated flat"), Row->ValueKind, FString(TEXT("flat")));
	TestEqual(TEXT("of five"), Row->ValuePerPoint, 5.0f);
	TestEqual(TEXT("under no condition"), Row->Condition, FString());
	TestEqual(TEXT("scaled by the enemies in reach"), Row->Scale,
			  FString(TEXT("enemies_in_reach")));
	TestEqual(TEXT("one enemy a step"), Row->ScaleStep, 1.0f);
	TestEqual(TEXT("within four metres"), Row->ReachMetres, 4.0f);

	TMap<FName, TArray<FCataclysmStatModifier>> Out;
	const TArray<FCataclysmStatModifier>* Less = Granted(
		Out, NodeTable, EffectTable, TEXT("Ravager_capstone_100"), 1, 2,
		TEXT("ultimate_fervour_cost_reduction"));
	if (!TestNotNull(TEXT("choosing Thronged grants the stat"), Less))
	{
		return false;
	}

	const auto FervourOffWith = [Less](const TArray<float>& Distances)
	{
		FCataclysmStatConditions State;
		State.HostileDistancesMetres = Distances;
		return UCataclysmStatPipeline::Evaluate(0.0f, *Less, FGameplayTagContainer(), State).Final;
	};

	TestEqual(TEXT("nobody near takes nothing off"), FervourOffWith({}), 0.0f, 0.001f);
	TestEqual(TEXT("two within four metres and one at five take ten off"),
			  FervourOffWith({2.0f, 3.5f, 5.0f}), 10.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveDrawnDeepRowTest,
	"Cataclysm.Passives.DrawnDeepGrantsSpellDamageForEveryFullTwoHundredMaximumMana",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_basic_d_a2` Drawn Deep, read out of the tables the game loads.
 * Issue #1515.
 *
 * "+1% increased Spell Damage per point for every full 200 maximum mana you have."
 *
 * Six points and 450 maximum mana are two full steps of six, twelve percentage
 * points; 199 is not one full step. Where a real character's reading comes from
 * is `Cataclysm.ConditionalDamage.SpellDamageGrowsWithTheMaximumManaAndNotTheManaInHand`.
 */
bool FCataclysmPassiveDrawnDeepRowTest::RunTest(const FString&)
{
	using namespace CataclysmFourRowsReadTest;

	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable)
		|| !TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, FName(TEXT("Ritualist_basic_d_a2")));
	if (!TestEqual(TEXT("Drawn Deep grants one stat"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and it is spell damage"), Effects[0]->Stat,
			  FString(TEXT("spell_damage")));
	TestEqual(TEXT("stated as an increase"), Effects[0]->ValueKind,
			  FString(TEXT("increased")));
	TestEqual(TEXT("of one a point"), Effects[0]->ValuePerPoint, 1.0f);
	TestEqual(TEXT("scaled by maximum mana"), Effects[0]->Scale,
			  FString(TEXT("max_mana")));
	TestEqual(TEXT("in steps of 200"), Effects[0]->ScaleStep, 200.0f);

	TMap<FName, TArray<FCataclysmStatModifier>> Out;
	const TArray<FCataclysmStatModifier>* SpellDamage = Granted(
		Out, NodeTable, EffectTable, TEXT("Ritualist_basic_d_a2"), 6, 0,
		TEXT("spell_damage"));
	if (!TestNotNull(TEXT("six points grant spell damage"), SpellDamage))
	{
		return false;
	}

	const auto IncreasesWith = [SpellDamage](float Mana)
	{
		FCataclysmStatConditions State;
		State.MaximumMana = Mana;
		return UCataclysmStatPipeline::Evaluate(100.0f, *SpellDamage,
												FGameplayTagContainer(), State)
			.SumOfIncreases;
	};

	TestEqual(TEXT("450 maximum mana at six points grants twelve"),
			  IncreasesWith(450.0f), 12.0f, 0.001f);
	TestEqual(TEXT("399 grants six, one full step"), IncreasesWith(399.0f), 6.0f,
			  0.001f);
	TestEqual(TEXT("and 199 grants nothing"), IncreasesWith(199.0f), 0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveLongHoldRowTest,
	"Cataclysm.Passives.LongHoldGrantsOnePercentOfMaximumHealthOnAKillForEachEnemyNear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Second Onslaught's third option, Long Hold, read out of the tables the game
 * loads. Issue #1515, and the Ravager tree rework of 2026-11-24.
 *
 * "Killing an enemy restores 1% of your maximum health for each enemy within 4
 * metres of you." Until the rework a flat 5%, which this test measured; now the
 * tier's option that scales with the Ravager's core count, the enemies within
 * 4 metres (the owner's ruling that day).
 *
 * A SCALED ROW IS NEVER FOLDED INTO THE ATTRIBUTE, so the count is stated in the
 * conditions here, and `UCataclysmFervour::RestoreHealthOnKillAtNoCost` asks the
 * stat through `StatForSkill` with the character's state, which
 * `Cataclysm.StatExemption.EveryStatTheDataScalesIsAskedForThroughThePipeline`
 * measures. What a kill does with the stat is
 * `Cataclysm.DeathRewards.LongHoldRestoresHealthOnAKillAndNothingOnADeathItDidNotCause`.
 */
bool FCataclysmPassiveLongHoldRowTest::RunTest(const FString&)
{
	using namespace CataclysmFourRowsReadTest;

	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable)
		|| !TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FCataclysmPassiveEffectRow* Row = RowFor(
		EffectTable, TEXT("Ravager_capstone_50"), 3,
		UCataclysmFervour::HealthRestoredOnKillAtNoCostStat);
	if (!TestNotNull(TEXT("Long Hold has a row"), Row))
	{
		return false;
	}
	TestEqual(TEXT("stated flat"), Row->ValueKind, FString(TEXT("flat")));
	TestEqual(TEXT("of one"), Row->ValuePerPoint, 1.0f);
	TestEqual(TEXT("under no condition"), Row->Condition, FString());
	TestEqual(TEXT("scaled by the enemies in reach"), Row->Scale,
			  FString(TEXT("enemies_in_reach")));
	TestEqual(TEXT("one enemy a step"), Row->ScaleStep, 1.0f);
	TestEqual(TEXT("within four metres"), Row->ReachMetres, 4.0f);

	TMap<FName, TArray<FCataclysmStatModifier>> Out;
	const TArray<FCataclysmStatModifier>* Restored = Granted(
		Out, NodeTable, EffectTable, TEXT("Ravager_capstone_50"), 1, 3,
		UCataclysmFervour::HealthRestoredOnKillAtNoCostStat);
	if (!TestNotNull(TEXT("choosing Long Hold grants the stat"), Restored))
	{
		return false;
	}
	const auto PercentWith = [Restored](const TArray<float>& Distances)
	{
		FCataclysmStatConditions State;
		State.HostileDistancesMetres = Distances;
		return UCataclysmStatPipeline::Evaluate(0.0f, *Restored, FGameplayTagContainer(), State).Final;
	};
	TestEqual(TEXT("alone, nothing"), PercentWith({}), 0.0f, 0.001f);
	TestEqual(TEXT("three within four metres and one at six, three per cent"),
			  PercentWith({1.0f, 2.0f, 3.9f, 6.0f}), 3.0f, 0.001f);
	TestNotNull(TEXT("and the stat has an attribute for ApplyTo to write"),
				UCataclysmPlayerClassStats::StatToAttribute().Find(
					FString(UCataclysmFervour::HealthRestoredOnKillAtNoCostStat)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveFedByTheFallenRowTest,
	"Cataclysm.Passives.WallOfServantsTakesOnePercentLessDamagePerMinionUpToTwenty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Second Pact's second option, Wall of Servants, read out of the tables the game loads. The demonic tree rework of
 * 2026-11-24, which replaced Fed by the Fallen ("You gain 10 Fervour whenever an enemy dies within 10 metres of you",
 * issue #1515) with the tier's option that scales with the minions held, and the owner's answer that day that the
 * per-minion damage reduction is capped at 20%.
 *
 * "You take 1% less damage for each minion you have, up to 20% less."
 *
 * The row, its cap in the `ScaleMaxSteps` column, and the modifier it becomes: worth 1% less a minion and stopping at
 * 20 minions. Fed by the Fallen's stat, `fervour_on_enemy_death_nearby`, is still read and still tested by hand in
 * `Cataclysm.DeathRewards.`; the reworked Masochist and Ravager trees grant it.
 */
bool FCataclysmPassiveFedByTheFallenRowTest::RunTest(const FString&)
{
	using namespace CataclysmFourRowsReadTest;

	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable)
		|| !TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FCataclysmPassiveEffectRow* Row = RowFor(
		EffectTable, TEXT("Ritualist_capstone_50"), 2, TEXT("damage_taken"));
	if (!TestNotNull(TEXT("Wall of Servants has a row"), Row))
	{
		return false;
	}
	TestEqual(TEXT("stated as more"), Row->ValueKind, FString(TEXT("more")));
	TestEqual(TEXT("of minus one"), Row->ValuePerPoint, -1.0f);
	TestEqual(TEXT("under no condition"), Row->Condition, FString());
	TestEqual(TEXT("scaled by the minions held"), Row->Scale, FString(TEXT("minions_held")));
	TestEqual(TEXT("one minion a step"), Row->ScaleStep, 1.0f);
	TestEqual(TEXT("and capped at twenty steps"), Row->ScaleMaxSteps, 20);

	TMap<FName, TArray<FCataclysmStatModifier>> Out;
	const TArray<FCataclysmStatModifier>* Gained = Granted(
		Out, NodeTable, EffectTable, TEXT("Ritualist_capstone_50"), 1, 2, TEXT("damage_taken"));
	if (!TestNotNull(TEXT("choosing Wall of Servants grants the stat"), Gained)
		|| !TestEqual(TEXT("as one modifier"), Gained->Num(), 1))
	{
		return false;
	}
	FCataclysmStatConditions Ten;
	Ten.MinionsHeld = 10;
	FCataclysmStatConditions ThirtyMinions;
	ThirtyMinions.MinionsHeld = 30;
	TestEqual(TEXT("ten minions make 10% less"),
			  UCataclysmStatPipeline::ScaledValue((*Gained)[0], Ten), -10.0f, 0.001f);
	TestEqual(TEXT("and thirty make 20% less, the ceiling"),
			  UCataclysmStatPipeline::ScaledValue((*Gained)[0], ThirtyMinions), -20.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveNeverLetsGoRowTest,
	"Cataclysm.Passives.NeverLetsGoAlwaysCripplesAndAddsDamageAgainstCrippledEnemies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The First Onslaught's second option, Never Lets Go, read out of the tables the
 * game loads. Issue #1515.
 *
 * "Enemies you hit are Crippled for 4 seconds, and your attacks deal 20% more
 * damage to Crippled enemies." "20% increased" until the Ravager tree rework of
 * 2026-11-24, which moved the vows' damage clauses to "more".
 *
 * ITS TWO ROWS ARE DELIVERED BY DIFFERENT ROUTES, which is why both are asserted
 * here. The Cripple chance carries no condition, so it folds into the gameplay
 * attribute that the ailment roll reads -- `UCataclysmAilments` asks
 * `GetCrippleChanceAttribute`, and a conditioned row would never reach it. The
 * attack damage row does carry a condition, so it is resolved at the blow with
 * the target's debuffs in hand and never touches an attribute at all.
 *
 * FOUR SECONDS IS NOT A ROW. Cripple already lasts four seconds in
 * `game/Data/StatusEffects.csv`, so the sentence's figure is true without a row
 * granting it, and nothing here pretends one does.
 */
bool FCataclysmPassiveNeverLetsGoRowTest::RunTest(const FString&)
{
	using namespace CataclysmFourRowsReadTest;

	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable)
		|| !TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FCataclysmPassiveEffectRow* Chance = RowFor(
		EffectTable, TEXT("Ravager_capstone_25"), 2, TEXT("cripple_chance"));
	if (!TestNotNull(TEXT("Never Lets Go has a cripple chance row"), Chance))
	{
		return false;
	}
	TestEqual(TEXT("stated flat"), Chance->ValueKind, FString(TEXT("flat")));
	TestEqual(TEXT("of a hundred"), Chance->ValuePerPoint, 100.0f);
	TestEqual(TEXT("under no condition, so it folds into the attribute"),
			  Chance->Condition, FString());
	TestEqual(TEXT("and on no scale"), Chance->Scale, FString());

	const FCataclysmPassiveEffectRow* Damage = RowFor(
		EffectTable, TEXT("Ravager_capstone_25"), 2, TEXT("attack_damage"));
	if (!TestNotNull(TEXT("and an attack damage row"), Damage))
	{
		return false;
	}
	TestEqual(TEXT("stated as a multiplier, the rework of 2026-11-24: 20% more"), Damage->ValueKind,
			  FString(TEXT("more")));
	TestEqual(TEXT("of twenty"), Damage->ValuePerPoint, 20.0f);
	TestEqual(TEXT("only against a crippled target"), Damage->Condition,
			  FString(TEXT("target_carries_cripple")));
	TestEqual(TEXT("for every attack rather than melee alone"),
			  Damage->RequiredTags, FString());

	TMap<FName, TArray<FCataclysmStatModifier>> Out;
	const TArray<FCataclysmStatModifier>* Chances = Granted(
		Out, NodeTable, EffectTable, TEXT("Ravager_capstone_25"), 1, 2,
		TEXT("cripple_chance"));
	if (!TestNotNull(TEXT("choosing Never Lets Go grants the cripple chance"),
					 Chances))
	{
		return false;
	}
	TestEqual(TEXT("worth a hundred"),
			  UCataclysmStatPipeline::Evaluate(0.0f, *Chances,
											   FGameplayTagContainer()).Final,
			  100.0f, 0.001f);
	TestNotNull(TEXT("and the chance has the attribute the ailment roll reads"),
				UCataclysmPlayerClassStats::StatToAttribute().Find(
					FString(TEXT("cripple_chance"))));

	const TArray<FCataclysmStatModifier>* AttackDamage =
		Out.Find(FName(TEXT("attack_damage")));
	if (!TestNotNull(TEXT("and the attack damage"), AttackDamage))
	{
		return false;
	}
	// ONE ROW AND NOT THE OTHER OPTIONS' TWO. The First Onslaught's first and
	// third options both grant attack damage as well, so a chosen option that
	// was not honoured would show up here as three modifiers.
	TestEqual(TEXT("one attack damage row, the chosen option's"),
			  AttackDamage->Num(), 1);

	const FGameplayTag Cripple = UCataclysmDebuffs::CrippleTag();
	if (!TestTrue(TEXT("the Cripple tag exists in the vocabulary"),
				  Cripple.IsValid()))
	{
		return false;
	}

	FCataclysmStatConditions Crippled;
	Crippled.TargetDebuffs.AddTag(Cripple);
	TestEqual(TEXT("20% more against a crippled target"),
			  UCataclysmStatPipeline::Evaluate(100.0f, *AttackDamage,
											   FGameplayTagContainer(), Crippled)
				  .MoreMultiplier,
			  1.2f, 0.001f);
	TestEqual(TEXT("and nothing against a target that is not"),
			  UCataclysmStatPipeline::Evaluate(100.0f, *AttackDamage,
											   FGameplayTagContainer(),
											   FCataclysmStatConditions())
				  .MoreMultiplier,
			  1.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveEveryOneBurstsRowTest,
	"Cataclysm.Passives.EveryOneBurstsGrantsTheFlagThatExplodesAMinionOnItsDeath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_keystone_b_kB` Every One Bursts, read out of the tables the game
 * loads. Issue #1515.
 *
 * "Every minion explodes when it dies, with the radius and damage of the skill
 * that brought it."
 *
 * A FLAG OF ONE, because the death path asks whether the stat is above zero
 * rather than how much of it there is. What a death then does with it is
 * `Cataclysm.MinionDeath.AFlaggedMinionsDeathExplodesAndHurtsOnlyWhatIsInsideTheRadius`;
 * this reads the row and the delivery.
 *
 * THE STAT HAS NO GAMEPLAY ATTRIBUTE ON PURPOSE, so the assertion that matters
 * for delivery is that the engine records it: a name missing from
 * `UCataclysmPlayerClassStats::StatsWithNoAttribute` is recorded nowhere, and
 * `StatForSkill` would answer nothing however well the row was written.
 */
bool FCataclysmPassiveEveryOneBurstsRowTest::RunTest(const FString&)
{
	using namespace CataclysmFourRowsReadTest;

	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable)
		|| !TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FCataclysmPassiveEffectRow* Row = RowFor(
		EffectTable, TEXT("Ritualist_keystone_b_kB"), 0,
		TEXT("minion_explodes_on_death"));
	if (!TestNotNull(TEXT("Every One Bursts has the explosion flag"), Row))
	{
		return false;
	}
	TestEqual(TEXT("stated flat"), Row->ValueKind, FString(TEXT("flat")));
	TestEqual(TEXT("of one"), Row->ValuePerPoint, 1.0f);
	TestEqual(TEXT("under no condition"), Row->Condition, FString());
	TestEqual(TEXT("and on no scale"), Row->Scale, FString());

	TMap<FName, TArray<FCataclysmStatModifier>> Out;
	const TArray<FCataclysmStatModifier>* Flag = Granted(
		Out, NodeTable, EffectTable, TEXT("Ritualist_keystone_b_kB"), 1, 0,
		TEXT("minion_explodes_on_death"));
	if (!TestNotNull(TEXT("taking the keystone grants the flag"), Flag))
	{
		return false;
	}
	TestEqual(TEXT("worth one"),
			  UCataclysmStatPipeline::Evaluate(0.0f, *Flag,
											   FGameplayTagContainer()).Final,
			  1.0f, 0.001f);
	TestTrue(TEXT("and the engine records the stat, which has no attribute"),
			 UCataclysmPlayerClassStats::StatsWithNoAttribute().Contains(
				 FString(TEXT("minion_explodes_on_death"))));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveVolatileRowTest,
	"Cataclysm.Passives.VolatileGrantsThreePerCentOfExplosionDamageAPoint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_basic_b_b2` Volatile, read out of the tables the game loads.
 * Issue #1515. AT `basic_b_b2` SINCE THE DEMONIC TREE REWORK OF 2026-11-24, which
 * swapped it with Spiteful Ash so the explosion node is the parent of Every One
 * Bursts, the keystone that makes minions explode; `basic_b_a2` is now Legion.
 *
 * "+3% increased damage of the explosion a minion leaves per point."
 *
 * EIGHT POINTS IS THE WHOLE NODE and +24%, which is worth asserting rather than
 * the single point: a row whose value per point was written as the total would
 * pass a one-point reading and be worth an eighth of what it says.
 *
 * WHICH EXPLOSION IT REACHES is `Cataclysm.MinionDeath.` -- the death's and the
 * summon cap's alike, because the stat is read inside `ACataclysmMinion::Explode`
 * rather than at either caller.
 */
bool FCataclysmPassiveVolatileRowTest::RunTest(const FString&)
{
	using namespace CataclysmFourRowsReadTest;

	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable)
		|| !TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FCataclysmPassiveEffectRow* Row = RowFor(
		EffectTable, TEXT("Ritualist_basic_b_b2"), 0,
		TEXT("minion_explosion_damage"));
	if (!TestNotNull(TEXT("Volatile has an explosion damage row"), Row))
	{
		return false;
	}
	TestEqual(TEXT("stated as an increase"), Row->ValueKind,
			  FString(TEXT("increased")));
	TestEqual(TEXT("of three a point"), Row->ValuePerPoint, 3.0f);
	TestEqual(TEXT("under no condition"), Row->Condition, FString());
	TestEqual(TEXT("and on no scale"), Row->Scale, FString());

	TMap<FName, TArray<FCataclysmStatModifier>> Out;
	const TArray<FCataclysmStatModifier>* Damage = Granted(
		Out, NodeTable, EffectTable, TEXT("Ritualist_basic_b_b2"), 8, 0,
		TEXT("minion_explosion_damage"));
	if (!TestNotNull(TEXT("eight points grant explosion damage"), Damage))
	{
		return false;
	}
	TestEqual(TEXT("eight points are twenty-four per cent"),
			  UCataclysmStatPipeline::Evaluate(100.0f, *Damage,
											   FGameplayTagContainer())
				  .SumOfIncreases,
			  24.0f, 0.001f);
	TestTrue(TEXT("and the engine records the stat, which has no attribute"),
			 UCataclysmPlayerClassStats::StatsWithNoAttribute().Contains(
				 FString(TEXT("minion_explosion_damage"))));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveRitualFocusRowTest,
	"Cataclysm.Passives.RitualFocusTakesASkillsManaCostToNothingWhileStandingStill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_keystone_d_kB` Ritual Focus, read out of the tables the game loads.
 * Issue #1515.
 *
 * "Skills you cast while standing still cost no mana."
 *
 * A REMOVAL RATHER THAN A REDUCTION, and the first removal row in
 * `game/Data/PassiveEffects.csv`. The pipeline clamps a Less multiplier at -99
 * on purpose, so a rule that says "no mana" cannot be written as a reduction at
 * all; twenty-five removals exist on the enchantment side and this is the shape
 * they use.
 *
 * BOTH STATES ARE MEASURED, and that is the point of the case. A removal under a
 * condition that is never true costs nothing and reads exactly like one that is
 * always true, if only the standing-still half is asked.
 *
 * THE COST IS A FIGURE THE CALLER SUPPLIES rather than one the character has,
 * which is why the mechanism added
 * `UCataclysmAbilitySystemComponent::StatAppliedTo`. This case runs the same
 * pipeline on the same figure, so it reads the row rather than the ability.
 */
bool FCataclysmPassiveRitualFocusRowTest::RunTest(const FString&)
{
	using namespace CataclysmFourRowsReadTest;

	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable)
		|| !TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FCataclysmPassiveEffectRow* Row = RowFor(
		EffectTable, TEXT("Ritualist_keystone_d_kB"), 0,
		UCataclysmSkillSlots::ManaCostStat);
	if (!TestNotNull(TEXT("Ritual Focus has a mana cost row"), Row))
	{
		return false;
	}
	TestEqual(TEXT("stated as a removal"), Row->ValueKind,
			  FString(TEXT("removed")));
	TestEqual(TEXT("of one, which is how a removal states itself"),
			  Row->ValuePerPoint, 1.0f);
	TestEqual(TEXT("while standing still"), Row->Condition,
			  FString(TEXT("while_stationary")));
	TestEqual(TEXT("and on no scale"), Row->Scale, FString());

	TMap<FName, TArray<FCataclysmStatModifier>> Out;
	const TArray<FCataclysmStatModifier>* Cost = Granted(
		Out, NodeTable, EffectTable, TEXT("Ritualist_keystone_d_kB"), 1, 0,
		UCataclysmSkillSlots::ManaCostStat);
	if (!TestNotNull(TEXT("taking the keystone grants the removal"), Cost))
	{
		return false;
	}

	// FORTY IS A SKILL'S STATED COST, handed in as the figure the stat applies
	// to, which is what `StatAppliedTo` does with a skill's own cost.
	const float Stated = 40.0f;

	FCataclysmStatConditions Still;
	Still.bIsMoving = false;
	Still.SecondsSinceMoved = 1.0f;
	TestEqual(TEXT("standing still, the skill costs nothing"),
			  UCataclysmStatPipeline::Evaluate(Stated, *Cost,
											   FGameplayTagContainer(), Still)
				  .Final,
			  0.0f, 0.001f);

	FCataclysmStatConditions Moving;
	Moving.bIsMoving = true;
	Moving.SecondsSinceMoved = 0.0f;
	TestEqual(TEXT("and moving, it costs what it states"),
			  UCataclysmStatPipeline::Evaluate(Stated, *Cost,
											   FGameplayTagContainer(), Moving)
				  .Final,
			  Stated, 0.001f);

	TestTrue(TEXT("and the engine records the stat, which has no attribute"),
			 UCataclysmPlayerClassStats::StatsWithNoAttribute().Contains(
				 FString(UCataclysmSkillSlots::ManaCostStat)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveConduitRowTest,
	"Cataclysm.Passives.ConduitGrantsTheFlagThatMakesAMinionsHitItsSummonersOwn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_keystone_spine_003` Conduit, read out of the tables the game loads.
 * Issue #1515.
 *
 * "Damage dealt by your minions counts as damage you dealt, for every effect of
 * yours that asks."
 *
 * THE ENGINE READ THIS STAT BEFORE ANYTHING GRANTED IT, which is the reason this
 * case exists rather than trusting the two that measure the crediting.
 * `UCataclysmCombatEvents::NoteBlow` asked for `minion_hits_count_as_yours` from
 * the morning of 2026-09-17; no row supplied it until this one, and both cases
 * that measure the keystone put the stat on by hand. So the keystone was
 * written, built and tested, and a player who took it got nothing. A case that
 * reads the ROW is what would have caught that.
 *
 * A FLAG OF ONE, as `Every One Bursts` is: the crediting asks whether the stat
 * stands above zero rather than how much of it there is.
 *
 * WHAT A CREDITED HIT THEN DOES is
 * `Cataclysm.CombatEvents.TheConduitKeystoneCreditsAMinionsHitAndKillToItsSummoner`
 * and its partner for a summoner without the keystone; this reads the row.
 */
bool FCataclysmPassiveConduitRowTest::RunTest(const FString&)
{
	using namespace CataclysmFourRowsReadTest;

	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable)
		|| !TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FCataclysmPassiveEffectRow* Row = RowFor(
		EffectTable, TEXT("Ritualist_keystone_spine_003"), 0,
		TEXT("minion_hits_count_as_yours"));
	if (!TestNotNull(TEXT("Conduit has the crediting flag"), Row))
	{
		return false;
	}
	TestEqual(TEXT("stated flat"), Row->ValueKind, FString(TEXT("flat")));
	TestEqual(TEXT("of one"), Row->ValuePerPoint, 1.0f);
	TestEqual(TEXT("under no condition"), Row->Condition, FString());
	TestEqual(TEXT("and on no scale"), Row->Scale, FString());

	TMap<FName, TArray<FCataclysmStatModifier>> Out;
	const TArray<FCataclysmStatModifier>* Flag = Granted(
		Out, NodeTable, EffectTable, TEXT("Ritualist_keystone_spine_003"), 1, 0,
		TEXT("minion_hits_count_as_yours"));
	if (!TestNotNull(TEXT("taking the keystone grants the flag"), Flag))
	{
		return false;
	}
	TestEqual(TEXT("worth one"),
			  UCataclysmStatPipeline::Evaluate(0.0f, *Flag,
											   FGameplayTagContainer()).Final,
			  1.0f, 0.001f);
	TestTrue(TEXT("and the engine records the stat, which has no attribute"),
			 UCataclysmPlayerClassStats::StatsWithNoAttribute().Contains(
				 FString(TEXT("minion_hits_count_as_yours"))));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSetAgainstItTest,
	"Cataclysm.Passives.SetAgainstItsOwnRowsTurnOnAtFiftyFervour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Set Against It works from the rows the game loads, at the Fervour they name.
 *
 * WHY IT DOES NOT READ AN ATTRIBUTE, unlike the armour test above. Both of this
 * node's rows are CONDITIONED, and a conditioned modifier is never folded into a
 * gameplay attribute -- it would be stale the moment the reading moved. So the
 * bonus exists only where something asks for the stat through the pipeline, and
 * that is what this asks.
 *
 * AND WHY IT READS THE ROWS RATHER THAN GRANTING THE STATS BY HAND. A test that
 * writes the two modifiers itself passes with no row in the data at all, which
 * is how `Ritualist_capstone_200#3` granted nothing from the day it was written
 * and how the Conduit keystone was read by the engine for a day before any row
 * supplied it. This one takes the node's rows out of the imported table, states
 * no figures of its own beyond what they carry, and fails with a message naming
 * the regeneration command when they are absent.
 *
 * THE THRESHOLD IS MOVED ACROSS, NOT JUST SATISFIED. One Fervour below the row's
 * own number the bonuses are absent; at it they are there. A condition stuck on
 * "true" passes the second half alone. Issue #1515.
 */
bool FCataclysmSetAgainstItTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!State || !Equipment || !AbilitySystem)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the effect table loads"),
					 const_cast<UDataTable*>(EffectTable)))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	// THE NODE'S OWN ROWS. Two of them, one per bonus the sentence promises.
	const FName Node(TEXT("Ravager_basic_a_b1"));
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
	if (!TestEqual(TEXT("Set Against It carries two rows"), Effects.Num(), 2))
	{
		AddError(TEXT("The node's rows are missing from the data, so it grants "
					  "nothing in play however the condition behaves. Author "
					  "them in the Passive Effects sheet of "
					  "docs/All_Things_Cataclysm.xlsx and regenerate."));
		return false;
	}

	// THE FIGURES COME FROM THE ROWS AND NOT FROM HERE.
	float Threshold = -1.0f;
	float ReductionPerPoint = 0.0f;
	float DamagePerPoint = 0.0f;
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		TestEqual(*FString::Printf(TEXT("%s is conditioned"), *Row->Stat),
				  Row->Condition,
				  FString(TEXT("class_resource_points_at_least")));
		Threshold = Row->ConditionValue;
		if (Row->Stat == FString(TEXT("damage_reduction")))
		{
			ReductionPerPoint = Row->ValuePerPoint;
		}
		else if (Row->Stat == FString(TEXT("attack_damage")))
		{
			DamagePerPoint = Row->ValuePerPoint;
		}
	}
	if (!TestTrue(*FString::Printf(TEXT("the rows state a threshold: %.0f"),
								   Threshold), Threshold > 0.0f)
		|| !TestTrue(TEXT("and both bonuses"),
					 ReductionPerPoint > 0.0f && DamagePerPoint > 0.0f))
	{
		return false;
	}

	constexpr int32 Points = 3;
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, Points);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	const auto HoldFervour = [AbilitySystem](float Amount)
	{
		AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
			Amount);
	};
	const auto IncreaseIn = [AbilitySystem](const TCHAR* Stat)
	{
		return AbilitySystem->IncreasesForStat(FName(Stat),
											   FGameplayTagContainer());
	};
	// THE DAMAGE REDUCTION ROW IS FLAT SINCE THE RAVAGER TREE REWORK OF
	// 2026-11-24 ("+1% Damage Reduction ... per point", the owner's ruling that
	// such nodes give flat points), so it is read as the figure the stat comes
	// to rather than as an increase: the class line's base and the row's points.
	const auto FigureOf = [AbilitySystem](const TCHAR* Stat)
	{
		return AbilitySystem->StatForSkill(FName(Stat), FGameplayTagContainer(), 0.0f);
	};

	// ONE SHORT OF WHAT THE ROW ASKS FOR: neither bonus is there.
	HoldFervour(Threshold - 1.0f);
	const float ReductionBelow = FigureOf(TEXT("damage_reduction"));
	TestEqual(*FString::Printf(
				  TEXT("and no attack damage bonus at %.0f"), Threshold - 1.0f),
			  IncreaseIn(TEXT("attack_damage")), 0.0f, 0.0001f);

	// AT IT: both, worth the row's own figure for every point spent.
	HoldFervour(Threshold);
	TestEqual(*FString::Printf(
				  TEXT("at %.0f Fervour the damage reduction rises by the row's points, "
					   "and below it did not"),
				  Threshold),
			  FigureOf(TEXT("damage_reduction")) - ReductionBelow,
			  ReductionPerPoint * Points, 0.0001f);
	TestEqual(*FString::Printf(TEXT("and the attack damage bonus at %.0f"),
							   Threshold),
			  IncreaseIn(TEXT("attack_damage")),
			  DamagePerPoint * Points / 100.0f, 0.0001f);

	return true;
}

// ---------------------------------------------------------------------------
// A maximum of one pool granting another, read out of the rows. Issue #1515.
//
// WHY THESE TWO EXIST. Every other test of Weight Bearing and Vessel puts the
// scaled modifier on by hand, and so would pass with no row in
// `game/Data/PassiveEffects.csv` at all -- which is how
// `Ritualist_capstone_200#3` and the Conduit keystone each came to grant nothing
// in play. These take the node's row out of the imported table, spend the point
// through the player state as the passive screen does, and state no figure of
// their own beyond the row's value and step.
//
// THE MAXIMUM IS MOVED, NOT JUST READ. The owner's delegation ruled that the
// grant tracks the maximum as it moves (docs/DECISIONS.md, 2026-09-23), so each
// test writes two maxima and watches the grant follow. The first is 37.6 steps,
// where rounding down (37), rounding to nearest (38) and not rounding at all
// (37.6) give three different answers, so only the ruled arithmetic passes.
//
// EACH GRANT IS A DIFFERENCE from the same character with the point given back,
// at the same maximum, so the class line's own figure never enters an assertion.
// ---------------------------------------------------------------------------

namespace CataclysmMaximumGrantTest
{
	/** The node's one row, checked for the kind, stat and scale it must carry. */
	const FCataclysmPassiveEffectRow* OneScaledRow(
		FAutomationTestBase& Test, const UDataTable* EffectTable, FName Node,
		const TCHAR* Stat, const TCHAR* Scale)
	{
		const TArray<const FCataclysmPassiveEffectRow*> Effects =
			UCataclysmPassiveTree::EffectsFor(EffectTable, Node);
		if (!Test.TestEqual(*FString::Printf(TEXT("%s carries one row"),
											 *Node.ToString()),
							Effects.Num(), 1))
		{
			Test.AddError(TEXT("The node's row is missing from the data, so it "
							   "grants nothing in play. Author it in the Passive "
							   "Effects sheet of docs/All_Things_Cataclysm.xlsx and "
							   "regenerate."));
			return nullptr;
		}
		const FCataclysmPassiveEffectRow* Row = Effects[0];
		Test.TestEqual(TEXT("the row grants the stat"), Row->Stat, FString(Stat));
		Test.TestEqual(TEXT("stated flat"), Row->ValueKind, FString(TEXT("flat")));
		Test.TestEqual(TEXT("under no condition"), Row->Condition, FString());
		Test.TestEqual(TEXT("on the maximum's scale"), Row->Scale, FString(Scale));
		if (!Test.TestTrue(*FString::Printf(
								TEXT("the row states a value and a step: %.2f per %.2f"),
								Row->ValuePerPoint, Row->ScaleStep),
							Row->ValuePerPoint > 0.0f && Row->ScaleStep > 0.0f))
		{
			return nullptr;
		}
		return Row;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveWeightBearingRowTest,
	"Cataclysm.Passives.WeightBearingsRowGrantsArmourThatFollowsMaximumHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_keystone_a_kC` Weight Bearing, from its row, on a real Ravager.
 * Issue #1515.
 *
 * "Your Maximum Health also grants Armor: 1 Armor for every 4 maximum health you
 * have." Every 10 until the Ravager tree rework of 2026-11-24; the step is read
 * off the row, so nothing below states it.
 *
 * THE ARMOUR IS ASKED FOR THE WAY A BLOW ASKS FOR IT. A scaled row is never
 * folded into the armour attribute, so reading the attribute would read no grant
 * whatever the row said. `UCataclysmDamageCalculation` asks
 * `StatForSkill("armor", ..., the attribute)` of the defender, and so does this.
 */
bool FCataclysmPassiveWeightBearingRowTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using Vital = UCataclysmVitalAttributeSet;
	using Combat = UCataclysmCombatAttributeSet;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ravager_keystone_a_kC"));
	const FCataclysmPassiveEffectRow* Row = CataclysmMaximumGrantTest::OneScaledRow(
		*this, Player.EffectTable, Node, TEXT("armor"), TEXT("max_health"));
	if (!Row)
	{
		return false;
	}

	UCataclysmAbilitySystemComponent* AbilitySystem = Player.AbilitySystem;

	// WRITTEN AFTER EVERY SPEND, because spending refreshes the class line and
	// the refresh writes the maximum back. Read back, so a clamp on the write
	// shows as its own failure rather than as a wrong grant.
	const auto HoldMaximum = [this, AbilitySystem](float Maximum)
	{
		AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(),
											   Maximum);
		TestEqual(*FString::Printf(TEXT("the maximum holds %.1f"), Maximum),
				  AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute()),
				  Maximum, 0.001f);
	};
	const auto ArmourAsABlowMeetsIt = [AbilitySystem]()
	{
		return AbilitySystem->StatForSkill(
			FName(TEXT("armor")), FGameplayTagContainer(),
			AbilitySystem->GetNumericAttribute(Combat::GetArmorAttribute()));
	};
	const auto Spend = [&Player, Node](int32 Points)
	{
		FCataclysmPassiveAllocation Allocation;
		if (Points > 0)
		{
			Allocation.Add(Node, Points);
		}
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	};

	const float Step = Row->ScaleStep;
	const float Smaller = Step * 37.6f;
	const float Larger = Step * 52.2f;

	// THE SAME CHARACTER WITHOUT THE NODE, at each maximum: the figure every
	// grant below is measured from.
	Spend(0);
	HoldMaximum(Smaller);
	const float UnspentAtSmaller = ArmourAsABlowMeetsIt();
	HoldMaximum(Larger);
	const float UnspentAtLarger = ArmourAsABlowMeetsIt();
	TestEqual(TEXT("without the node, the maximum does not move the armour"),
			  UnspentAtLarger, UnspentAtSmaller, 0.001f);

	Spend(1);
	HoldMaximum(Smaller);
	TestEqual(*FString::Printf(
				  TEXT("at %.1f maximum health the node grants %.0f whole steps "
					   "of armour, rounded down"), Smaller, 37.0f),
			  ArmourAsABlowMeetsIt() - UnspentAtSmaller,
			  Row->ValuePerPoint * 37.0f, 0.001f);

	// AND IT FOLLOWS THE MAXIMUM UP, with no refresh in between.
	HoldMaximum(Larger);
	TestEqual(*FString::Printf(
				  TEXT("raise the maximum to %.1f and the grant is %.0f steps"),
				  Larger, 52.0f),
			  ArmourAsABlowMeetsIt() - UnspentAtLarger,
			  Row->ValuePerPoint * 52.0f, 0.001f);

	// AND DOWN AGAIN.
	HoldMaximum(Smaller);
	TestEqual(TEXT("lower it back and the grant falls back"),
			  ArmourAsABlowMeetsIt() - UnspentAtSmaller,
			  Row->ValuePerPoint * 37.0f, 0.001f);

	// GIVING THE POINT BACK takes the grant away, which a build that granted it
	// once and never worked it out again would not.
	Spend(0);
	HoldMaximum(Larger);
	TestEqual(TEXT("and giving the point back takes the armour away"),
			  ArmourAsABlowMeetsIt() - UnspentAtLarger, 0.0f, 0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveVesselRowTest,
	"Cataclysm.Passives.VesselsRowGrantsMaximumFervourThatFollowsMaximumMana",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_keystone_d_kC` Vessel, from its row, on a real Ritualist.
 * Issue #1515.
 *
 * "Your Maximum Mana also grants maximum Fervour: 1 Fervour for every 20 maximum
 * mana you have."
 *
 * THE MAXIMUM IS ASKED FOR THROUGH `MaximumClassResource`, which thirteen of the
 * fourteen readers of the Fervour maximum use. The attribute never holds a scaled
 * row, so reading it would read no grant whatever the row said.
 */
bool FCataclysmPassiveVesselRowTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using Vital = UCataclysmVitalAttributeSet;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRitualist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ritualist with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ritualist_keystone_d_kC"));
	const FCataclysmPassiveEffectRow* Row = CataclysmMaximumGrantTest::OneScaledRow(
		*this, Player.EffectTable, Node, TEXT("class_resource"),
		TEXT("max_mana"));
	if (!Row)
	{
		return false;
	}

	UCataclysmAbilitySystemComponent* AbilitySystem = Player.AbilitySystem;

	const auto HoldMaximum = [this, AbilitySystem](float Maximum)
	{
		AbilitySystem->SetNumericAttributeBase(Vital::GetMaxManaAttribute(),
											   Maximum);
		TestEqual(*FString::Printf(TEXT("the maximum mana holds %.1f"), Maximum),
				  AbilitySystem->GetNumericAttribute(Vital::GetMaxManaAttribute()),
				  Maximum, 0.001f);
	};
	const auto Spend = [&Player, Node](int32 Points)
	{
		FCataclysmPassiveAllocation Allocation;
		if (Points > 0)
		{
			Allocation.Add(Node, Points);
		}
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	};

	const float Step = Row->ScaleStep;
	const float Smaller = Step * 37.6f;
	const float Larger = Step * 52.2f;

	Spend(0);
	HoldMaximum(Smaller);
	const float UnspentAtSmaller = AbilitySystem->MaximumClassResource();
	HoldMaximum(Larger);
	const float UnspentAtLarger = AbilitySystem->MaximumClassResource();
	TestEqual(TEXT("without the node, maximum mana does not move maximum Fervour"),
			  UnspentAtLarger, UnspentAtSmaller, 0.001f);

	Spend(1);
	HoldMaximum(Smaller);
	TestEqual(*FString::Printf(
				  TEXT("at %.1f maximum mana the node grants %.0f whole steps of "
					   "maximum Fervour, rounded down"), Smaller, 37.0f),
			  AbilitySystem->MaximumClassResource() - UnspentAtSmaller,
			  Row->ValuePerPoint * 37.0f, 0.001f);

	HoldMaximum(Larger);
	TestEqual(*FString::Printf(
				  TEXT("raise maximum mana to %.1f and the grant is %.0f steps"),
				  Larger, 52.0f),
			  AbilitySystem->MaximumClassResource() - UnspentAtLarger,
			  Row->ValuePerPoint * 52.0f, 0.001f);

	HoldMaximum(Smaller);
	TestEqual(TEXT("lower it back and the grant falls back"),
			  AbilitySystem->MaximumClassResource() - UnspentAtSmaller,
			  Row->ValuePerPoint * 37.0f, 0.001f);

	Spend(0);
	HoldMaximum(Larger);
	TestEqual(TEXT("and giving the point back takes the maximum Fervour away"),
			  AbilitySystem->MaximumClassResource() - UnspentAtLarger, 0.0f,
			  0.001f);

	return true;
}

// ---------------------------------------------------------------------------
// A maximum's lookup counts an unconditioned row once. Issue #1515.
//
// THE FAULT THESE TWO GUARD, found while writing the two cases above. The
// refresh writes a maximum's attribute from every row on the stat, so a flat row
// or an increase is already inside it. Both lookups then ran every row over that
// attribute a second time, so a Ritualist holding Room for One More and points
// in Wider Circle had a larger Fervour bar than its attribute, and one holding
// Second Sight a larger shield bar. Neither case above could see it: Vessel's
// one row is scaled, and a scaled row is folded as nothing.
//
// EACH ALSO CHECKS THAT THE ROWS REACHED THE ATTRIBUTE AT ALL. Without that, the
// lookup equalling the attribute would pass just as well for a character whose
// rows had been dropped.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveMaximumFervourCountedOnceTest,
	"Cataclysm.Passives.AMaximumFervourRowIsCountedOnceAndVesselsGrantIsIncreased",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Room for One More, Wider Circle and Vessel, from their rows, on a real
 * Ritualist.
 *
 * `Ritualist_keystone_spine_001` Room for One More: "+30 maximum Fervour".
 * `Ritualist_basic_spine_001` Wider Circle: "+2% increased maximum Fervour per
 * point". Both unconditioned, so both are inside the attribute, and the lookup
 * must add nothing for them.
 *
 * THEN VESSEL, whose grant is the one thing the attribute lacks. It is a flat
 * row, so the pipeline adds it before the increases multiply: the lookup must
 * add the grant times Wider Circle's increase, and not the bare grant.
 */
bool FCataclysmPassiveMaximumFervourCountedOnceTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using Vital = UCataclysmVitalAttributeSet;
	using Resource = UCataclysmClassResourceAttributeSet;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRitualist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ritualist with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Flat(TEXT("Ritualist_keystone_spine_001"));
	const FName Increase(TEXT("Ritualist_basic_spine_001"));
	const FName Vessel(TEXT("Ritualist_keystone_d_kC"));

	const TArray<const FCataclysmPassiveEffectRow*> IncreaseRows =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Increase);
	if (!TestEqual(TEXT("Wider Circle carries one row"), IncreaseRows.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("on maximum Fervour"), IncreaseRows[0]->Stat,
			  FString(TEXT("class_resource")));
	TestEqual(TEXT("stated as an increase"), IncreaseRows[0]->ValueKind,
			  FString(TEXT("increased")));
	const TArray<const FCataclysmPassiveEffectRow*> FlatRows =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Flat);
	if (!TestEqual(TEXT("Room for One More carries one row"), FlatRows.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("on maximum Fervour, too"), FlatRows[0]->Stat,
			  FString(TEXT("class_resource")));
	TestEqual(TEXT("stated flat"), FlatRows[0]->ValueKind, FString(TEXT("flat")));

	const FCataclysmPassiveEffectRow* VesselRow =
		CataclysmMaximumGrantTest::OneScaledRow(
			*this, Player.EffectTable, Vessel, TEXT("class_resource"),
			TEXT("max_mana"));
	if (!VesselRow)
	{
		return false;
	}

	UCataclysmAbilitySystemComponent* AbilitySystem = Player.AbilitySystem;
	const auto Attribute = [AbilitySystem]()
	{
		return AbilitySystem->GetNumericAttribute(
			Resource::GetMaxClassResourceAttribute());
	};
	const auto Spend = [&Player](const FCataclysmPassiveAllocation& Allocation)
	{
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	};

	constexpr int32 IncreasePoints = 5;

	Spend(FCataclysmPassiveAllocation());
	const float Unspent = Attribute();

	FCataclysmPassiveAllocation TwoNodes;
	TwoNodes.Add(Flat, 1);
	TwoNodes.Add(Increase, IncreasePoints);
	Spend(TwoNodes);

	// THE ROWS REACHED THE ATTRIBUTE, so the equality below is about something.
	TestTrue(*FString::Printf(TEXT("the two nodes raise the attribute: %.2f to %.2f"),
							  Unspent, Attribute()),
			 Attribute() > Unspent);
	TestEqual(TEXT("and the lookup is the attribute, not the rows applied twice"),
			  AbilitySystem->MaximumClassResource(), Attribute(), 0.001f);

	// AND VESSEL BESIDE THEM, at a maximum mana where rounding matters.
	FCataclysmPassiveAllocation ThreeNodes = TwoNodes;
	ThreeNodes.Add(Vessel, 1);
	Spend(ThreeNodes);
	const float Maximum = VesselRow->ScaleStep * 37.6f;
	AbilitySystem->SetNumericAttributeBase(Vital::GetMaxManaAttribute(), Maximum);
	TestEqual(TEXT("the maximum mana holds what was written"),
			  AbilitySystem->GetNumericAttribute(Vital::GetMaxManaAttribute()),
			  Maximum, 0.001f);

	const float Increased =
		1.0f + IncreaseRows[0]->ValuePerPoint * IncreasePoints / 100.0f;
	TestEqual(*FString::Printf(
				  TEXT("Vessel adds 37 whole steps, raised by Wider Circle's "
					   "%.0f%%, and nothing else"),
				  (Increased - 1.0f) * 100.0f),
			  AbilitySystem->MaximumClassResource() - Attribute(),
			  VesselRow->ValuePerPoint * 37.0f * Increased, 0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveMaximumShieldCountedOnceTest,
	"Cataclysm.Passives.AMaximumEnergyShieldRowIsCountedOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_basic_spine_004` Second Sight, from its row, on a real Ritualist.
 *
 * An unconditioned increase to maximum energy shield. It is inside the
 * attribute, so `MaximumEnergyShield` -- which the three shield clamps and the
 * overlay bar ask -- must answer the attribute. From issue #1973 until this
 * change it answered the attribute raised by the increase a second time.
 */
bool FCataclysmPassiveMaximumShieldCountedOnceTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using Vital = UCataclysmVitalAttributeSet;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRitualist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ritualist with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ritualist_basic_spine_004"));
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	if (!TestEqual(TEXT("Second Sight carries one row"), Effects.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("on maximum energy shield"), Effects[0]->Stat,
			  FString(TEXT("max_energy_shield")));
	TestEqual(TEXT("stated as an increase"), Effects[0]->ValueKind,
			  FString(TEXT("increased")));
	TestEqual(TEXT("under no condition"), Effects[0]->Condition, FString());
	TestEqual(TEXT("and on no scale"), Effects[0]->Scale, FString());

	UCataclysmAbilitySystemComponent* AbilitySystem = Player.AbilitySystem;
	const auto Attribute = [AbilitySystem]()
	{
		return AbilitySystem->GetNumericAttribute(
			Vital::GetMaxEnergyShieldAttribute());
	};

	Player.State->SetPassiveAllocation(FCataclysmPassiveAllocation(),
									   TArray<FName>());
	Player.Equipment->RefreshAttributes(AbilitySystem);
	const float Unspent = Attribute();

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 5);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(AbilitySystem);

	TestTrue(*FString::Printf(TEXT("five points raise the attribute: %.2f to %.2f"),
							  Unspent, Attribute()),
			 Attribute() > Unspent);
	TestEqual(TEXT("and the lookup is the attribute, not the increase applied "
				   "twice"),
			  AbilitySystem->MaximumEnergyShield(), Attribute(), 0.001f);

	return true;
}

// ---------------------------------------------------------------------------
// Attrition, from its rows. Issue #1515.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveAttritionOnARealCharacterTest,
	"Cataclysm.Passives.AttritionMakesARealRavagersMeleeBlowCrippleAndWeakenWithoutARoll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_keystone_c_kA` Attrition, from its rows, on a real Ravager.
 *
 * "Your melee attacks always Cripple and always Weaken, with no chance roll."
 *
 * TWO ROWS AND NO NEW MECHANISM. Each grants a hundred chance, the whole of the
 * roll's range, to melee skills only. The chance is asked for with the skill's
 * tags by `UCataclysmAilments::ChancesFor`, which is what made a row scoped to
 * melee reach the roll at all; `docs/DECISIONS.md` recorded the node as
 * unwritable until that was so.
 *
 * "ALWAYS" IS PROVED AT THE TOP OF THE ROLL. The roll is pinned at 99.99, the
 * highest a draw from 0 to 100 can come, so only a chance of the whole range
 * passes. A node granting half would pass a roll pinned at nought.
 *
 * THE BLOW MUST STILL HAVE DEALT SOMETHING. The project owner's ruling of
 * 2026-11-26 ("I agree, fix it") covers every ailment that does not come from
 * the skill's own row: it applies from any blow that landed, dealt more than
 * nought and left the target alive. It replaced the tenth of maximum health of
 * 2026-09-02 (#917), so a melee blow taking less than a tenth now applies both,
 * and the sentence removes the roll, not that rule.
 *
 * EVERY CLAIM HAS ITS CONTROL: the same blow without the point, the same blow
 * with a spell's tags, and a melee blow that dealt nothing, each applying
 * neither.
 */
bool FCataclysmPassiveAttritionOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using namespace CataclysmEnemiesStruckRowTest;
	using Combat = UCataclysmCombatAttributeSet;
	using Vital = UCataclysmVitalAttributeSet;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ravager_keystone_c_kA"));
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	if (!TestEqual(TEXT("Attrition carries two rows"), Effects.Num(), 2))
	{
		AddError(TEXT("The node's rows are missing from the data, so it grants "
					  "nothing in play. Author them in the Passive Effects sheet "
					  "of docs/All_Things_Cataclysm.xlsx and regenerate."));
		return false;
	}

	TSet<FString> Stats;
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		Stats.Add(Row->Stat);
		TestEqual(*FString::Printf(TEXT("%s is stated flat"), *Row->Stat),
				  Row->ValueKind, FString(TEXT("flat")));
		TestTrue(*FString::Printf(TEXT("%s is the whole roll: %.1f"), *Row->Stat,
								  Row->ValuePerPoint),
				 Row->ValuePerPoint >= UCataclysmAilments::ChanceCap);
		TestEqual(*FString::Printf(TEXT("%s is for melee attacks only"),
								   *Row->Stat),
				  Row->RequiredTags, FString(TEXT("Type.Melee")));
		TestEqual(*FString::Printf(TEXT("%s carries no condition"), *Row->Stat),
				  Row->Condition, FString());
	}
	TestTrue(TEXT("one row is the chance to Cripple"),
			 Stats.Contains(TEXT("cripple_chance")));
	TestTrue(TEXT("and the other the chance to Weaken"),
			 Stats.Contains(TEXT("weaken_chance")));

	const FGameplayTagContainer Melee = MeleeTags();
	const FGameplayTagContainer Spell(UCataclysmSkillEffects::SpellTag());
	const FCataclysmAilmentKind* Cripple =
		UCataclysmAilments::KindNamed(TEXT("Cripple"));
	const FCataclysmAilmentKind* Weaken =
		UCataclysmAilments::KindNamed(TEXT("Weaken"));
	if (!TestEqual(TEXT("the melee tag exists"), Melee.Num(), 1)
		|| !TestEqual(TEXT("and the spell tag"), Spell.Num(), 1)
		|| !TestNotNull(TEXT("Cripple is an ailment"), Cripple)
		|| !TestNotNull(TEXT("and Weaken"), Weaken))
	{
		return false;
	}

	const auto Spend = [&Player, Node](int32 Points)
	{
		FCataclysmPassiveAllocation Allocation;
		if (Points > 0)
		{
			Allocation.Add(Node, Points);
		}
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);

		// A WEAPON'S WORTH OF DAMAGE, AFTER THE REFRESH. A test player has none.
		Player.AbilitySystem->SetNumericAttributeBase(
			Combat::GetAttackDamageAttribute(), 1000.0f);
	};

	// ONE BLOW WITH THESE TAGS AT A FRESH, UNDEFENDED ENEMY WITH THIS MUCH
	// HEALTH. Says what the blow took, and whether each ailment is on it after.
	struct FStruck
	{
		float Taken = 0.0f;
		bool bCrippled = false;
		bool bWeakened = false;
	};
	const auto Strike = [&](const FGameplayTagContainer& Tags, float MaxHealth)
	{
		FStruck Out;
		ACataclysmEnemyCharacter* Enemy = SpawnUndefendedEnemy(World);
		UAbilitySystemComponent* EnemySystem =
			Enemy ? Enemy->GetAbilitySystemComponent() : nullptr;
		if (!EnemySystem)
		{
			AddError(TEXT("An enemy could not be spawned."));
			return Out;
		}
		EnemySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(),
											 MaxHealth);
		EnemySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
											 MaxHealth);

		UCataclysmSkillEffects::ApplyHit(Player.Character, Enemy,
										 /*DamagePercent=*/100.0f, Tags);

		Out.Taken = MaxHealth
			- EnemySystem->GetNumericAttribute(Vital::GetHealthAttribute());
		Out.bCrippled = EnemySystem->HasMatchingGameplayTag(
			FGameplayTag::RequestGameplayTag(FName(Cripple->TagName)));
		Out.bWeakened = EnemySystem->HasMatchingGameplayTag(
			FGameplayTag::RequestGameplayTag(FName(Weaken->TagName)));
		Enemy->Destroy();
		return Out;
	};

	// THE TOP OF THE ROLL. Only a chance of the whole range passes this.
	const CataclysmTestWorld::FScopedAilmentRoll AtTheTop(99.99f);

	// A POOL THE BLOW TAKES WELL OVER A TENTH OF, and one it takes far less of.
	constexpr float SmallPool = 4000.0f;
	constexpr float DeepPool = 1'000'000.0f;

	// WITHOUT THE POINT: a melee blow over the threshold applies neither.
	Spend(0);
	const FStruck Unspent = Strike(Melee, SmallPool);
	TestTrue(*FString::Printf(TEXT("without Attrition the blow takes over a "
								   "tenth: %.1f"), Unspent.Taken),
			 Unspent.Taken >= SmallPool / 10.0f);
	TestFalse(TEXT("and does not Cripple"), Unspent.bCrippled);
	TestFalse(TEXT("or Weaken"), Unspent.bWeakened);

	Spend(1);

	// THE CHANCE ASKED WITH EACH SKILL'S TAGS, as the roll asks it.
	const TPair<const TCHAR*, FGameplayAttribute> Chances[] = {
		{TEXT("cripple_chance"), Combat::GetCrippleChanceAttribute()},
		{TEXT("weaken_chance"), Combat::GetWeakenChanceAttribute()},
	};
	for (const TPair<const TCHAR*, FGameplayAttribute>& Chance : Chances)
	{
		const float Held =
			Player.AbilitySystem->GetNumericAttribute(Chance.Value);
		TestTrue(*FString::Printf(TEXT("a melee skill asks the whole roll of %s"),
								  Chance.Key),
				 Player.AbilitySystem->StatForSkill(FName(Chance.Key), Melee, Held)
					 >= UCataclysmAilments::ChanceCap);
		TestEqual(*FString::Printf(TEXT("and a spell asks none of %s"),
								   Chance.Key),
				  Player.AbilitySystem->StatForSkill(FName(Chance.Key), Spell, Held),
				  0.0f, 0.001f);
	}

	const FStruck MeleeBlow = Strike(Melee, SmallPool);
	TestTrue(*FString::Printf(TEXT("with Attrition a melee blow takes over a "
								   "tenth: %.1f of %.0f"),
							  MeleeBlow.Taken, SmallPool),
			 MeleeBlow.Taken >= SmallPool / 10.0f);
	TestTrue(TEXT("and Cripples at the top of the roll"), MeleeBlow.bCrippled);
	TestTrue(TEXT("and Weakens at the top of the roll"), MeleeBlow.bWeakened);

	const FStruck SpellBlow = Strike(Spell, SmallPool);
	TestTrue(TEXT("a spell's blow takes over a tenth as well"),
			 SpellBlow.Taken >= SmallPool / 10.0f);
	TestFalse(TEXT("and does not Cripple"), SpellBlow.bCrippled);
	TestFalse(TEXT("or Weaken"), SpellBlow.bWeakened);

	const FStruck Small = Strike(Melee, DeepPool);
	TestTrue(*FString::Printf(TEXT("a melee blow that takes under a tenth lands: "
								   "%.1f of %.0f"), Small.Taken, DeepPool),
			 Small.Taken > 0.0f && Small.Taken < DeepPool / 10.0f);
	TestTrue(TEXT("and Cripples, a blow that dealt anything being enough"),
			 Small.bCrippled);
	TestTrue(TEXT("and Weakens"), Small.bWeakened);

	// THE CONTROL FOR THE RULE THAT REPLACED THE TENTH: a melee blow that deals
	// nothing applies neither, Attrition or not.
	Player.AbilitySystem->SetNumericAttributeBase(
		Combat::GetAttackDamageAttribute(), 0.0f);
	const FStruck Nothing = Strike(Melee, SmallPool);
	if (!TestEqual(TEXT("set-up: a melee blow with no attack damage takes nothing"),
				   Nothing.Taken, 0.0f, 0.01f))
	{
		return false;
	}
	TestFalse(TEXT("CONTROL: a melee blow that dealt nothing does not Cripple"),
			  Nothing.bCrippled);
	TestFalse(TEXT("CONTROL: or Weaken"), Nothing.bWeakened);

	return true;
}

// ---------------------------------------------------------------------------
// The five "on melee hit" chance nodes, from their rows. Issue #944.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveOnMeleeHitChancesTest,
	"Cataclysm.Passives.TheRavagersOnMeleeHitChancesRollOnAMeleeBlowAndNotOnASpell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Wearing Blows, Hobbling Blows, Blunting Blows, Hamstring and Take the Edge Off, each
 * "+N% chance to Cripple" or "to Weaken" "on melee hit per point". Issue #944.
 *
 * UNTIL #944 THEIR SIX ROWS REQUIRED NO TAG, so each chance rolled on every hit, a spell's
 * and a projectile's included. Each row now requires `Type.Melee`, as Attrition's two rows
 * above already did, and the chance is asked with the skill's tags.
 *
 * READ FROM THE BUILT ASSET, so this fails until the DataTable is regenerated from the
 * workbook. Then one node, Hobbling Blows, is proved in play on a real Ravager: with the
 * roll pinned at nought, any chance above nothing lands, so a melee blow Cripples and a
 * spell's blow from the same character does not.
 */
bool FCataclysmPassiveOnMeleeHitChancesTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using namespace CataclysmEnemiesStruckRowTest;
	using Combat = UCataclysmCombatAttributeSet;
	using Vital = UCataclysmVitalAttributeSet;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"), Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py tools/generate_datatable_assets.py"));
		return false;
	}

	// EVERY ONE OF THE SIX ROWS, AS BUILT.
	const TCHAR* const Nodes[] = {
		TEXT("Ravager_basic_spine_007"), TEXT("Ravager_basic_c_stem0"),
		TEXT("Ravager_basic_c_stem1"), TEXT("Ravager_basic_c_a0"), TEXT("Ravager_basic_c_b0"),
	};
	int32 Rows = 0;
	for (const TCHAR* Node : Nodes)
	{
		for (const FCataclysmPassiveEffectRow* Row :
				 UCataclysmPassiveTree::EffectsFor(Player.EffectTable, FName(Node)))
		{
			++Rows;
			TestEqual(*FString::Printf(TEXT("%s's %s is for melee hits only"), Node, *Row->Stat),
					  Row->RequiredTags, FString(TEXT("Type.Melee")));
		}
	}
	TestEqual(TEXT("the five nodes carry six rows"), Rows, 6);

	const FName Hobbling(TEXT("Ravager_basic_c_stem0"));
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Hobbling, 6);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	// A WEAPON'S WORTH OF DAMAGE, AFTER THE REFRESH. A test player has none.
	Player.AbilitySystem->SetNumericAttributeBase(Combat::GetAttackDamageAttribute(), 1000.0f);

	const FGameplayTagContainer Melee = MeleeTags();
	const FGameplayTagContainer Spell(UCataclysmSkillEffects::SpellTag());
	const FCataclysmAilmentKind* Cripple = UCataclysmAilments::KindNamed(TEXT("Cripple"));
	if (!TestEqual(TEXT("the melee tag exists"), Melee.Num(), 1)
		|| !TestEqual(TEXT("and the spell tag"), Spell.Num(), 1)
		|| !TestNotNull(TEXT("Cripple is an ailment"), Cripple))
	{
		return false;
	}

	// ONE BLOW AT A FRESH ENEMY THE BLOW TAKES WELL OVER A TENTH OF.
	constexpr float Pool = 4000.0f;
	const auto Crippled = [&](const FGameplayTagContainer& Tags, float& OutTaken)
	{
		ACataclysmEnemyCharacter* Enemy = SpawnUndefendedEnemy(World);
		UAbilitySystemComponent* EnemySystem = Enemy ? Enemy->GetAbilitySystemComponent() : nullptr;
		if (!EnemySystem)
		{
			AddError(TEXT("An enemy could not be spawned."));
			return false;
		}
		EnemySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), Pool);
		EnemySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), Pool);
		UCataclysmSkillEffects::ApplyHit(Player.Character, Enemy, /*DamagePercent=*/100.0f, Tags);
		OutTaken = Pool - EnemySystem->GetNumericAttribute(Vital::GetHealthAttribute());
		const bool bCrippled = EnemySystem->HasMatchingGameplayTag(
			FGameplayTag::RequestGameplayTag(FName(Cripple->TagName)));
		Enemy->Destroy();
		return bCrippled;
	};

	// THE BOTTOM OF THE ROLL: any chance above nothing lands.
	const CataclysmTestWorld::FScopedAilmentRoll AtTheBottom(0.0f);

	float Taken = 0.0f;
	TestTrue(TEXT("Hobbling Blows makes a melee blow Cripple"), Crippled(Melee, Taken));
	TestTrue(*FString::Printf(TEXT("a blow over a tenth: %.1f of %.0f"), Taken, Pool),
			 Taken >= Pool / 10.0f);
	TestFalse(TEXT("and does not make a spell's blow Cripple"), Crippled(Spell, Taken));
	TestTrue(*FString::Printf(TEXT("though that blow is over a tenth too: %.1f"), Taken),
			 Taken >= Pool / 10.0f);
	return true;
}

// ---------------------------------------------------------------------------
// Kept Longer, from its row. Issue #1515.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveKeptLongerOnARealCharacterTest,
	"Cataclysm.Passives.KeptLongerLengthensWhatARealRitualistSummons",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_basic_b_c0` Kept Longer, from its row, on a real Ritualist.
 *
 * "+3% increased duration of what you summon per point."
 *
 * READ FROM THE ROW AND SPENT THROUGH THE PLAYER STATE, not granted by hand,
 * so this fails while the row is missing. The stat is read at the summoning by
 * `ACataclysmMinion::Spawn`, which both the summon and the deploy skills call,
 * so a summoning here is that call with the Ritualist as the summoner.
 *
 * THREE READINGS: unspent, the stated lifetime; with five points, the stated
 * lifetime raised by five times the row's own figure; and the points given
 * back, the stated lifetime again. The only figures the test states are the
 * lifetime handed in and the number of points.
 */
bool FCataclysmPassiveKeptLongerOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRitualist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ritualist with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ritualist_basic_b_c0"));
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	if (!TestEqual(TEXT("Kept Longer carries one row"), Effects.Num(), 1))
	{
		AddError(TEXT("The node's row is missing from the data, so it grants "
					  "nothing in play. Author it in the Passive Effects sheet "
					  "of docs/All_Things_Cataclysm.xlsx and regenerate."));
		return false;
	}
	const FCataclysmPassiveEffectRow* Row = Effects[0];
	TestEqual(TEXT("on the duration of what is summoned"), Row->Stat,
			  FString(TEXT("minion_duration")));
	TestEqual(TEXT("stated as an increase"), Row->ValueKind,
			  FString(TEXT("increased")));
	TestEqual(TEXT("under no condition"), Row->Condition, FString());
	TestEqual(TEXT("for every summoning"), Row->RequiredTags, FString());
	if (!TestTrue(*FString::Printf(TEXT("of a figure above nothing: %.1f"),
								   Row->ValuePerPoint),
				  Row->ValuePerPoint > 0.0f))
	{
		return false;
	}

	const auto Spend = [&Player, Node](int32 Points)
	{
		FCataclysmPassiveAllocation Allocation;
		if (Points > 0)
		{
			Allocation.Add(Node, Points);
		}
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	};

	// ONE SUMMONING WITH THIS LIFETIME, and how long the minion is given. A
	// test world's clock does not move, so that is the whole of it.
	constexpr float Stated = 20.0f;
	const auto LifespanOfOneSummoned = [&]()
	{
		ACataclysmMinion* Minion = ACataclysmMinion::Spawn(
			Player.Character, FVector(200.0f, 0.0f, 0.0f), Stated,
			/*bBurns=*/false, TEXT("Imp"));
		if (!Minion)
		{
			AddError(TEXT("A minion could not be summoned."));
			return -1.0f;
		}
		const float Lifespan = Minion->GetLifeSpan();
		Minion->Destroy();
		return Lifespan;
	};

	constexpr int32 Points = 5;

	Spend(0);
	TestEqual(TEXT("unspent, a minion is given the lifetime stated"),
			  LifespanOfOneSummoned(), Stated, 0.01f);

	Spend(Points);
	TestEqual(*FString::Printf(TEXT("with %d points it is given %.0f%% more"),
							   Points, Row->ValuePerPoint * Points),
			  LifespanOfOneSummoned(),
			  Stated * (1.0f + Row->ValuePerPoint * Points / 100.0f), 0.01f);

	Spend(0);
	TestEqual(TEXT("and with the points given back, the lifetime stated again"),
			  LifespanOfOneSummoned(), Stated, 0.01f);

	return true;
}

// ---------------------------------------------------------------------------
// Deeper Hurt, from its row. Issue #1515.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveDeeperHurtOnARealCharacterTest,
	"Cataclysm.Passives.DeeperHurtPassesTheCrippleAndWeakenARealRavagerAppliedWhenItsCarrierDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_basic_c_stem2` Deeper Hurt, from its row, on a real Ravager.
 *
 * "When an enemy you have Crippled or Weakened dies, its Cripple and Weaken pass
 * to the nearest enemy within 1 metre per point." The Ravager tree rework of
 * 2026-11-24; until then the node read "+3% increased duration of Cripple and
 * Weaken you apply per point", and this test measured that. The duration stat it
 * granted keeps its reader and its probe and no longer has a row.
 *
 * ATTRITION IS HELD THROUGHOUT, so a melee blow that deals the target anything
 * Cripples and Weakens it (a tenth of its maximum health until the owner's ruling
 * of 2026-11-26). Both nodes are spent through the player
 * state; nothing is granted by hand, so this fails while the row is missing. The
 * blow is a real one, and the death is the game's own: the victim's health set to
 * nought, which runs `ACataclysmEnemyCharacter::HandleDeath`.
 *
 * THE CONTROL IS THE SAME SCENE WITH NO POINT IN DEEPER HURT: the victim's
 * neighbour catches nothing.
 */
bool FCataclysmPassiveDeeperHurtOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using namespace CataclysmEnemiesStruckRowTest;
	using Combat = UCataclysmCombatAttributeSet;
	using Vital = UCataclysmVitalAttributeSet;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ravager_basic_c_stem2"));
	const FName Attrition(TEXT("Ravager_keystone_c_kA"));

	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	if (!TestEqual(TEXT("Deeper Hurt carries one row"), Effects.Num(), 1))
	{
		AddError(TEXT("The node's row is missing from the data, so it grants "
					  "nothing in play. Author it in the Passive Effects sheet "
					  "of docs/All_Things_Cataclysm.xlsx and regenerate."));
		return false;
	}
	const FCataclysmPassiveEffectRow* Row = Effects[0];
	TestEqual(TEXT("on the radius a Cripple and a Weaken pass within"),
			  Row->Stat, FString(UCataclysmDebuffs::SpreadOnDeathMetresStat));
	TestEqual(TEXT("stated flat"), Row->ValueKind, FString(TEXT("flat")));
	TestEqual(TEXT("a metre a point"), Row->ValuePerPoint, 1.0f);
	TestEqual(TEXT("under no condition"), Row->Condition, FString());
	if (!TestEqual(TEXT("and Attrition still carries its two rows"),
				   UCataclysmPassiveTree::EffectsFor(Player.EffectTable,
													Attrition).Num(), 2))
	{
		return false;
	}

	const FGameplayTagContainer Melee = MeleeTags();
	const FGameplayTag CrippleTag = UCataclysmDebuffs::CrippleTag();
	const FGameplayTag WeakenTag = UCataclysmDebuffs::WeakenTag();
	if (!TestEqual(TEXT("the melee tag exists"), Melee.Num(), 1)
		|| !TestTrue(TEXT("and both debuff tags"),
					 CrippleTag.IsValid() && WeakenTag.IsValid()))
	{
		return false;
	}

	const auto Spend = [&Player, Node, Attrition](int32 Points)
	{
		FCataclysmPassiveAllocation Allocation;
		Allocation.Add(Attrition, 1);
		if (Points > 0)
		{
			Allocation.Add(Node, Points);
		}
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);

		// A WEAPON'S WORTH OF DAMAGE, AFTER THE REFRESH. A test player has none.
		Player.AbilitySystem->SetNumericAttributeBase(
			Combat::GetAttackDamageAttribute(), 1000.0f);
	};

	// AN UNDEFENDED MONSTER WITH A POOL A 1000 BLOW TAKES A QUARTER OF, WHERE IT IS
	// TOLD TO STAND.
	const auto MonsterAt = [&](const FVector& Where) -> ACataclysmEnemyCharacter*
	{
		ACataclysmEnemyCharacter* Enemy = SpawnUndefendedEnemy(World);
		UAbilitySystemComponent* System =
			Enemy ? Enemy->GetAbilitySystemComponent() : nullptr;
		if (!System)
		{
			AddError(TEXT("An enemy could not be spawned."));
			return nullptr;
		}
		Enemy->SetActorLocation(Where);
		Enemy->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		System->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), 4000.0f);
		System->SetNumericAttributeBase(Vital::GetHealthAttribute(), 4000.0f);
		return Enemy;
	};

	// ATTRITION'S CHANCE IS THE WHOLE ROLL; PINNED AT NOUGHT all the same.
	const CataclysmTestWorld::FScopedAilmentRoll Always(0.0f);

	// ONE SCENE: the victim struck and killed with its neighbour two metres off;
	// answers whether the neighbour caught each.
	struct FCaught
	{
		bool bStruckCarriedBoth = false;
		bool bCripple = false;
		bool bWeaken = false;
	};
	const auto Scene = [&](float Along) -> FCaught
	{
		FCaught Out;
		ACataclysmEnemyCharacter* Victim = MonsterAt(FVector(500.0f, Along, 0.0f));
		ACataclysmEnemyCharacter* Neighbour = MonsterAt(FVector(700.0f, Along, 0.0f));
		if (!Victim || !Neighbour)
		{
			return Out;
		}
		UCataclysmSkillEffects::ApplyHit(Player.Character, Victim,
										 /*DamagePercent=*/100.0f, Melee);
		Out.bStruckCarriedBoth = UCataclysmSkillEffects::HasTag(Victim, CrippleTag)
			&& UCataclysmSkillEffects::HasTag(Victim, WeakenTag);
		Victim->GetAbilitySystemComponent()->SetNumericAttributeBase(
			Vital::GetHealthAttribute(), 0.0f);
		Out.bCripple = UCataclysmSkillEffects::HasTag(Neighbour, CrippleTag);
		Out.bWeaken = UCataclysmSkillEffects::HasTag(Neighbour, WeakenTag);
		Neighbour->Destroy();
		return Out;
	};

	Spend(0);
	const FCaught Unspent = Scene(0.0f);
	Spend(6);
	const FCaught Spent = Scene(3000.0f);
	AddInfo(FString::Printf(TEXT("DEEPER HURT ROW: unspent %d %d %d, six points %d %d %d"),
							Unspent.bStruckCarriedBoth, Unspent.bCripple, Unspent.bWeaken,
							Spent.bStruckCarriedBoth, Spent.bCripple, Spent.bWeaken));

	if (!TestTrue(TEXT("set-up: with Attrition alone the blow Cripples and Weakens"),
				  Unspent.bStruckCarriedBoth && Spent.bStruckCarriedBoth))
	{
		return false;
	}
	TestFalse(TEXT("CONTROL: without Deeper Hurt the neighbour catches no Cripple"),
			  Unspent.bCripple);
	TestFalse(TEXT("CONTROL: nor a Weaken"), Unspent.bWeaken);
	TestTrue(TEXT("**with six points the neighbour two metres off is Crippled**"),
			 Spent.bCripple);
	TestTrue(TEXT("**and Weakened**"), Spent.bWeaken);
	return true;
}

// ---------------------------------------------------------------------------
// Overreach, from its row. Issue #1515.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveOverreachOnARealCharacterTest,
	"Cataclysm.Passives.OverreachLengthensARealRavagersBasicAttackReach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_keystone_b_kC` Overreach, from its row, on a real Ravager.
 *
 * "Your melee attacks reach 2 metres further than the skill states."
 *
 * THE REAL BASIC ATTACK OF A REAL SWORD, equipped on the character's own weapon
 * slots, whose reach comes from the item base table. Read from the row and
 * spent through the player state, so this fails while the row is missing. The
 * reach gained is a difference from the same character with no point spent, so
 * the only figure it states is the row's own.
 */
bool FCataclysmPassiveOverreachOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	UCataclysmWeaponSlotsComponent* Slots = Player.Character
		? Player.Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>()
		: nullptr;
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete())
		|| !TestNotNull(TEXT("and weapon slots"), Slots))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ravager_keystone_b_kC"));
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	if (!TestEqual(TEXT("Overreach carries one row"), Effects.Num(), 1))
	{
		AddError(TEXT("The node's row is missing from the data, so it grants "
					  "nothing in play. Author it in the Passive Effects sheet "
					  "of docs/All_Things_Cataclysm.xlsx and regenerate."));
		return false;
	}
	const FCataclysmPassiveEffectRow* Row = Effects[0];
	TestEqual(TEXT("on melee reach, in metres"), Row->Stat,
			  FString(UCataclysmSkillTemplate::MeleeReachMetresStat));
	TestEqual(TEXT("stated flat"), Row->ValueKind, FString(TEXT("flat")));
	TestEqual(TEXT("for melee attacks only"), Row->RequiredTags,
			  FString(TEXT("Type.Melee")));
	if (!TestTrue(*FString::Printf(TEXT("of a figure above nothing: %.1f"),
								   Row->ValuePerPoint),
				  Row->ValuePerPoint > 0.0f))
	{
		return false;
	}

	const auto Spend = [&Player, Node](int32 Points)
	{
		FCataclysmPassiveAllocation Allocation;
		if (Points > 0)
		{
			Allocation.Add(Node, Points);
		}
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	};

	Slots->EquipWeaponType(TEXT("Sword"));

	Spend(0);
	const float Unspent = UCataclysmBasicAttack::ReachCmOf(Player.AbilitySystem);
	if (!TestTrue(*FString::Printf(TEXT("a Sword's basic attack reaches: %.0f cm"),
								   Unspent),
				  Unspent > 0.0f))
	{
		return false;
	}

	Spend(1);
	TestEqual(*FString::Printf(TEXT("with Overreach it reaches %.1f m further"),
							   Row->ValuePerPoint),
			  UCataclysmBasicAttack::ReachCmOf(Player.AbilitySystem) - Unspent,
			  Row->ValuePerPoint * 100.0f, 0.01f);

	Spend(0);
	TestEqual(TEXT("and with the point given back, no further"),
			  UCataclysmBasicAttack::ReachCmOf(Player.AbilitySystem), Unspent,
			  0.01f);
	return true;
}

// ---------------------------------------------------------------------------
// Every Swing Lands' second clause, the full-circle melee arc. Issue #1515.
// ---------------------------------------------------------------------------

namespace CataclysmMeleeArcTest
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;

	const FName EverySwingLands(TEXT("Ravager_keystone_spine_002"));

	/** A real Ravager, with or without Every Swing Lands, read from its rows. */
	void Hold(FRealCharacter& Player, bool bTaken)
	{
		FCataclysmPassiveAllocation Allocation;
		if (bTaken)
		{
			Allocation.Add(EverySwingLands, 1);
		}
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	}

	/** A creature that takes blows and never dies of them. */
	ACataclysmEnemyCharacter* Enemy(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made =
			World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(1000000.0f);
			Made->SetAttackDamage(0.0f);
		}
		return Made;
	}

	float HealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
					  : 0.0f;
	}

	/** Where the swing points with no cursor: the character's own facing. */
	FVector Facing(const AActor* Actor)
	{
		FVector Forward = Actor->GetActorForwardVector();
		Forward.Z = 0.0f;
		return Forward.GetSafeNormal();
	}

	/** A 60-degree swing granted to the real player, scoped by the tag cell. */
	UCataclysmStrikeSkill* GrantSwing(FRealCharacter& Player, const TCHAR* TagCell)
	{
		const FGameplayAbilitySpecHandle Handle = Player.AbilitySystem->GiveAbilityInSlot(
			UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy,
			/*Level=*/100, Player.Character);
		FGameplayAbilitySpec* Spec = Player.AbilitySystem->FindAbilitySpecFromHandle(Handle);
		UCataclysmStrikeSkill* Skill =
			Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Skill)
		{
			Skill->SkillName = TEXT("Test Swing");
			Skill->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=60"));
			Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TagCell);
		}
		return Skill;
	}

	/** The basic attack an equipped weapon granted, or null. */
	UCataclysmStrikeSkill* BasicAttackOf(const FRealCharacter& Player)
	{
		for (const FGameplayAbilitySpec& Spec : Player.AbilitySystem->GetActivatableAbilities())
		{
			UCataclysmStrikeSkill* Skill = Cast<UCataclysmStrikeSkill>(Spec.GetPrimaryInstance());
			if (Skill && Skill->Slot == ECataclysmAbilitySlot::BasicAttack)
			{
				return Skill;
			}
		}
		return nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMeleeArcRowsTest,
	"Cataclysm.MeleeArc.EverySwingLandsGrantsBothItsRows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_keystone_spine_002` Every Swing Lands: "Your melee attacks cannot be
 * evaded, and your melee arc is a full circle rather than a cone." One row for
 * each clause, read from the built effect table.
 */
bool FCataclysmMeleeArcRowsTest::RunTest(const FString&)
{
	using namespace CataclysmMeleeArcTest;

	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		return false;
	}
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(EffectTable, EverySwingLands);
	if (!TestEqual(TEXT("Every Swing Lands carries two rows"), Effects.Num(), 2))
	{
		return false;
	}
	TSet<FString> Stats;
	for (const FCataclysmPassiveEffectRow* Row : Effects)
	{
		Stats.Add(Row->Stat);
	}
	TestTrue(TEXT("one says melee attacks cannot be evaded"),
			 Stats.Contains(TEXT("melee_evasion_suppressed")));
	TestTrue(TEXT("and one makes the melee arc a full circle"),
			 Stats.Contains(FString(UCataclysmStrikeSkill::MeleeArcFullCircleStat)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMeleeArcHitsBehindTest,
	"Cataclysm.MeleeArc.AMeleeSwingHitsAnEnemyBehindARealRavagerHoldingEverySwingLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMeleeArcHitsBehindTest::RunTest(const FString&)
{
	using namespace CataclysmMeleeArcTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"), Player.IsComplete()))
	{
		return false;
	}
	UCataclysmStrikeSkill* Swing = GrantSwing(Player, TEXT("Type.Melee"));
	if (!TestNotNull(TEXT("set-up: a 60-degree melee swing is granted"), Swing))
	{
		return false;
	}

	const FVector Here = Player.Character->GetActorLocation();
	const FVector Ahead = Facing(Player.Character);
	ACataclysmEnemyCharacter* Front = Enemy(World, Here + Ahead * 150.0f);
	ACataclysmEnemyCharacter* Behind = Enemy(World, Here - Ahead * 150.0f);
	if (!TestNotNull(TEXT("set-up: an enemy in front"), Front)
		|| !TestNotNull(TEXT("set-up: and one behind"), Behind))
	{
		return false;
	}

	Hold(Player, false);
	if (!TestEqual(TEXT("without the node, the swing hits the one in front only"),
				   Swing->SwingOnce(), 1))
	{
		return false;
	}

	Hold(Player, true);
	const float BehindBefore = HealthOf(Behind);
	TestEqual(TEXT("with Every Swing Lands, it hits both"), Swing->SwingOnce(), 2);
	TestTrue(TEXT("including the one behind"), HealthOf(Behind) < BehindBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMeleeArcSpellTest,
	"Cataclysm.MeleeArc.ASpellConeIsNotWidenedByEverySwingLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** "Your MELEE arc": a spell's cone stays a cone, ruled 2026-09-30. */
bool FCataclysmMeleeArcSpellTest::RunTest(const FString&)
{
	using namespace CataclysmMeleeArcTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"), Player.IsComplete()))
	{
		return false;
	}
	UCataclysmStrikeSkill* Spell = GrantSwing(Player, TEXT("Type.Spell"));
	if (!TestNotNull(TEXT("set-up: a 60-degree spell cone is granted"), Spell))
	{
		return false;
	}

	const FVector Here = Player.Character->GetActorLocation();
	const FVector Ahead = Facing(Player.Character);
	if (!TestNotNull(TEXT("set-up: an enemy in front"), Enemy(World, Here + Ahead * 150.0f))
		|| !TestNotNull(TEXT("set-up: and one behind"), Enemy(World, Here - Ahead * 150.0f)))
	{
		return false;
	}

	Hold(Player, true);
	TestEqual(TEXT("with Every Swing Lands, a spell cone still hits the one in front only"),
			  Spell->SwingOnce(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMeleeArcBasicAttackTest,
	"Cataclysm.MeleeArc.ARealRavagersBasicAttackTakesALoneEnemyBehindIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The basic attack is a melee arc, ruled 2026-09-30, and it holds one target. */
bool FCataclysmMeleeArcBasicAttackTest::RunTest(const FString&)
{
	using namespace CataclysmMeleeArcTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	UCataclysmWeaponSlotsComponent* Slots = Player.Character
		? Player.Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>()
		: nullptr;
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"), Player.IsComplete())
		|| !TestNotNull(TEXT("and weapon slots"), Slots))
	{
		return false;
	}
	Slots->EquipWeaponType(TEXT("Sword"));
	UCataclysmStrikeSkill* Basic = BasicAttackOf(Player);
	const float Reach = UCataclysmBasicAttack::ReachCmOf(Player.AbilitySystem);
	if (!TestNotNull(TEXT("set-up: the Sword grants a strike as its basic attack"), Basic)
		|| !TestTrue(TEXT("set-up: which reaches"), Reach > 0.0f)
		|| !TestTrue(TEXT("set-up: and is a cone narrower than a circle"),
					 Basic->Params.AngleDegrees < 360.0f))
	{
		return false;
	}

	const FVector Here = Player.Character->GetActorLocation();
	const FVector Ahead = Facing(Player.Character);
	ACataclysmEnemyCharacter* Behind = Enemy(World, Here - Ahead * (Reach * 0.6f));
	if (!TestNotNull(TEXT("set-up: a lone enemy behind"), Behind))
	{
		return false;
	}

	Hold(Player, false);
	TestEqual(TEXT("without the node, the basic attack finds nothing in front"),
			  Basic->SwingOnce(), 0);

	Hold(Player, true);
	const float Before = HealthOf(Behind);
	TestEqual(TEXT("with Every Swing Lands, it takes the enemy behind"), Basic->SwingOnce(), 1);
	TestTrue(TEXT("and hurts it"), HealthOf(Behind) < Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMeleeArcTargetLimitTest,
	"Cataclysm.MeleeArc.TheBasicAttacksOneTargetStillHoldsInAFullCircle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** MaxTargets is unchanged, ruled 2026-09-30: the nearer of two is the one hit. */
bool FCataclysmMeleeArcTargetLimitTest::RunTest(const FString&)
{
	using namespace CataclysmMeleeArcTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	UCataclysmWeaponSlotsComponent* Slots = Player.Character
		? Player.Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>()
		: nullptr;
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"), Player.IsComplete())
		|| !TestNotNull(TEXT("and weapon slots"), Slots))
	{
		return false;
	}
	Slots->EquipWeaponType(TEXT("Sword"));
	UCataclysmStrikeSkill* Basic = BasicAttackOf(Player);
	const float Reach = UCataclysmBasicAttack::ReachCmOf(Player.AbilitySystem);
	if (!TestNotNull(TEXT("set-up: the Sword grants a strike as its basic attack"), Basic)
		|| !TestEqual(TEXT("set-up: which takes one target"), Basic->Params.MaxTargets, 1))
	{
		return false;
	}

	const FVector Here = Player.Character->GetActorLocation();
	const FVector Ahead = Facing(Player.Character);
	ACataclysmEnemyCharacter* NearBehind = Enemy(World, Here - Ahead * (Reach * 0.4f));
	ACataclysmEnemyCharacter* FarAhead = Enemy(World, Here + Ahead * (Reach * 0.8f));
	if (!TestNotNull(TEXT("set-up: an enemy near, behind"), NearBehind)
		|| !TestNotNull(TEXT("set-up: and one further off, in front"), FarAhead))
	{
		return false;
	}

	Hold(Player, true);
	const float NearBefore = HealthOf(NearBehind);
	const float FarBefore = HealthOf(FarAhead);
	TestEqual(TEXT("with Every Swing Lands, the basic attack still hits one"),
			  Basic->SwingOnce(), 1);
	TestTrue(TEXT("the nearer, behind"), HealthOf(NearBehind) < NearBefore);
	TestEqual(TEXT("and not the one in front"), HealthOf(FarAhead), FarBefore, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------
// Press-Ganged and Rekindled, from their rows. Issue #1515.
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// Four Masochist rows about the debuffs on the Masochist, each through its real
// row. Issue #2119, second batch.
//
// THE DEBUFFS ARE REAL AND THEIR COUNT IS ASSERTED AS SET-UP. Cripple and Weaken
// are put on the real character as a skill puts them, and
// `UCataclysmDebuffs::CountOnActor` -- what the pipeline's `debuffs_carried`
// reads -- is asserted before each reading. "Unique" is shown by putting the
// same debuff on twice and counting it once.
// ---------------------------------------------------------------------------

namespace CataclysmDebuffRowTest
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using namespace CataclysmKeystoneRowTest;

	void Take(FRealCharacter& Player, const TCHAR* Node, int32 Points)
	{
		FCataclysmPassiveAllocation Allocation;
		if (Points > 0)
		{
			Allocation.Add(FName(Node), Points);
		}
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	}

	float PlainIncreases(const FRealCharacter& Player, const TCHAR* Stat)
	{
		float Sum = 0.0f;
		if (const FCataclysmStatInputs* Inputs =
				Player.AbilitySystem->GetStatInputs(FName(Stat)))
		{
			for (const FCataclysmStatModifier& Modifier : Inputs->Modifiers)
			{
				if (Modifier.Bucket == ECataclysmStatBucket::Increased
					&& Modifier.Condition == ECataclysmStatCondition::Always
					&& Modifier.Scale == ECataclysmStatScale::Fixed)
				{
					Sum += Modifier.Value;
				}
			}
		}
		return Sum;
	}

	float Ratio(float Others, float Extra)
	{
		return (1.0f + (Others + Extra) / 100.0f) / (1.0f + Others / 100.0f);
	}

	/** Put a debuff on the character for half a minute, as a skill would. */
	bool Carry(const FRealCharacter& Player, const FGameplayTag& Tag)
	{
		return UCataclysmSkillEffects::ApplyTagForDuration(Player.Character,
														   Player.Character, Tag, 30.0f);
	}

	bool Start(FAutomationTestBase& Test, UWorld* World, FRealCharacter& Player)
	{
		Player = Spawn(World);
		if (!Test.TestTrue(TEXT("a possessed Masochist with an effect table"),
						   Player.IsComplete()))
		{
			Test.AddError(TEXT("If the effect table is what is missing, run  python "
							   "tools/run_editor_python.py "
							   "tools/generate_datatable_assets.py"));
			return false;
		}
		return true;
	}

	/** SET-UP: the debuffs the pipeline will count are exactly this many. */
	bool Counted(FAutomationTestBase& Test, const FRealCharacter& Player, int32 Expected)
	{
		return Test.TestEqual(
			*FString::Printf(TEXT("set-up: the Masochist carries %d unique debuffs"),
							 Expected),
			UCataclysmDebuffs::CountOnActor(Player.Character), Expected);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBattleScarredTest,
	"Cataclysm.MasochistRows.BattleScarredGivesARealMasochistLifeLeechAtOrBelowHalfHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Masochist_basic_fc_b0` Battle-Scarred: "While you are at or below 50% health,
 *  +0.5% Life Leech per point." One flat row of 0.5 a point under
 *  `health_at_or_below` 50, since the "every point pays" batch (2026-12-20); it
 *  was four rows of 1 from 2, 4, 6 and 8 points, the same 4% at 8. It was "+2% increased Armor per point
 *  for each unique debuff on you" until the tree rework the project owner
 *  approved on 2026-11-24, and this test was
 *  `BattleScarredRaisesARealMasochistsArmourForEachUniqueDebuff`. Life leech is
 *  read through `StatForSkill`, which judges the condition; a Masochist has no
 *  leech of its own, so what is read is the node. */
bool FCataclysmBattleScarredTest::RunTest(const FString&)
{
	using namespace CataclysmDebuffRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}

	using Vital = UCataclysmVitalAttributeSet;
	const auto Leech = [&Player]()
	{
		return Player.AbilitySystem->StatForSkill(FName(TEXT("life_leech")), FGameplayTagContainer(), 0.0f);
	};
	const auto AtHealthShare = [&Player](float Share)
	{
		const float Maximum = Player.AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute());
		Player.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), Maximum * Share);
	};

	Take(Player, TEXT("Masochist_basic_fc_b0"), 8);
	AtHealthShare(1.0f);
	const float Whole = Leech();
	TestEqual(TEXT("at full health the node gives nothing"), Whole, 0.0f, 0.001f);

	AtHealthShare(0.5f);
	TestEqual(TEXT("at half health, eight points give 4% life leech"), Leech() - Whole, 4.0f, 0.001f);

	// THE FIRST POINT PAYS.
	Take(Player, TEXT("Masochist_basic_fc_b0"), 1);
	AtHealthShare(0.5f);
	TestEqual(TEXT("and one point gives 0.5%"), Leech() - Whole, 0.5f, 0.001f);

	AtHealthShare(0.51f);
	TestEqual(TEXT("and just above half health, nothing"), Leech(), Whole, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnduranceInSufferingTest,
	"Cataclysm.MasochistRows.EnduranceInSufferingRaisesARealMasochistsDamageForEachDebuff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Masochist_basic_fl_a0` Endurance in Suffering: "+2% increased damage per point
 *  for each debuff on you." Eight points and two debuffs: 32% attack and spell
 *  damage. It read "For each unique debuff on you, +1% increased damage and +0.5%
 *  increased Damage Reduction per point" until the tree rework the project owner
 *  approved on 2026-11-24, and this test was
 *  `EnduranceInSufferingRaisesARealMasochistsDamageAndReductionForEachDebuff`; the
 *  damage reduction half is gone, and is read here to stay where it was. */
bool FCataclysmEnduranceInSufferingTest::RunTest(const FString&)
{
	using namespace CataclysmDebuffRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}

	Take(Player, TEXT("Masochist_basic_fl_a0"), 8);
	const float SpellOthers = PlainIncreases(Player, TEXT("spell_damage"));
	struct FReading
	{
		float Attack;
		float Spell;
		float Reduction;
	};
	const auto Read = [&Player]()
	{
		return FReading{
			Player.AbilitySystem->AttackDamageIncreasesForSkill(FGameplayTagContainer()),
			Player.AbilitySystem->StatAppliedTo(FName(TEXT("spell_damage")),
												FGameplayTagContainer(), 100.0f),
			Player.AbilitySystem->StatAppliedTo(FName(TEXT("damage_reduction")),
												FGameplayTagContainer(), 100.0f)};
	};

	if (!Counted(*this, Player, 0))
	{
		return false;
	}
	const FReading Clean = Read();
	if (!TestTrue(TEXT("Crippled"), Carry(Player, UCataclysmDebuffs::CrippleTag()))
		|| !TestTrue(TEXT("and Weakened"), Carry(Player, UCataclysmDebuffs::WeakenTag()))
		|| !Counted(*this, Player, 2))
	{
		return false;
	}
	const FReading Two = Read();
	TestEqual(TEXT("two debuffs: 32% more increased attack damage"),
			  Two.Attack - Clean.Attack, 0.32f, 0.0001f);
	TestEqual(TEXT("32% more increased spell damage"), Two.Spell / Clean.Spell,
			  Ratio(SpellOthers, 32.0f), 0.0001f);
	TestEqual(TEXT("and damage reduction where it was"), Two.Reduction, Clean.Reduction, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDoctrineOfPainTest,
	"Cataclysm.MasochistRows.DoctrineOfPainMultipliesARealMasochistsDamageForEachDebuff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Masochist_keystone_fl_kB` Doctrine of Pain: "You deal 4% more damage for each
 *  unique debuff on you." Two debuffs: 8% more, a multiplier, on attack damage
 *  (`AttackDamageMoreForSkill`) and on spell damage. */
bool FCataclysmDoctrineOfPainTest::RunTest(const FString&)
{
	using namespace CataclysmDebuffRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}

	Take(Player, TEXT("Masochist_keystone_fl_kB"), 1);
	const auto Read = [&Player]()
	{
		return TPair<float, float>(
			Player.AbilitySystem->AttackDamageMoreForSkill(FGameplayTagContainer()),
			Player.AbilitySystem->StatAppliedTo(FName(TEXT("spell_damage")),
												FGameplayTagContainer(), 100.0f));
	};

	if (!Counted(*this, Player, 0))
	{
		return false;
	}
	const TPair<float, float> Clean = Read();
	if (!TestTrue(TEXT("Crippled"), Carry(Player, UCataclysmDebuffs::CrippleTag()))
		|| !TestTrue(TEXT("and Weakened"), Carry(Player, UCataclysmDebuffs::WeakenTag()))
		|| !Counted(*this, Player, 2))
	{
		return false;
	}
	const TPair<float, float> Two = Read();
	TestEqual(TEXT("two debuffs: attack damage 8% more"), Two.Key / Clean.Key, 1.08f,
			  0.0001f);
	TestEqual(TEXT("and spell damage 8% more"), Two.Value / Clean.Value, 1.08f, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWoundChannelingTest,
	"Cataclysm.MasochistRows.WoundChannelingRaisesTicksOnARealMasochistAndItsBlowsOnASharedDebuff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Masochist_basic_fl_a1` Wound Channeling: "You deal 3% increased damage per
 * point to enemies carrying a debuff you also carry." Eight points, 24%.
 *
 * IT ALSO READ "Damage from debuffs on you is increased by 1% per point" UNTIL
 * THE TREE REWORK THE PROJECT OWNER APPROVED ON 2026-11-24, a hidden drawback the
 * rework dropped, and its other half was 1% a point.
 *
 * BOTH THROUGH REAL DAMAGE. A tick from a creature on the Masochist, with the
 * points against without, which must now be the same; and a real blow from a
 * Bleeding Masochist on a Bleeding creature against the same blow on a clean one. The blow's share is
 * read against the attack damage increases the blow already carries, since the
 * shared-debuff bonus joins that same sum (`CataclysmSkillEffects.cpp`).
 */
bool FCataclysmWoundChannelingTest::RunTest(const FString&)
{
	using namespace CataclysmDebuffRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}
	using Vital = UCataclysmVitalAttributeSet;
	const auto MakeWhole = [&Player]()
	{
		Player.AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(),
													  1'000'000.0f);
		Player.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
													  1'000'000.0f);
	};

	const FVector Here = Player.Character->GetActorLocation();
	ACataclysmEnemyCharacter* Ticker =
		SpawnHostile(World, Here + FVector(6.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("a creature to deliver the tick"), Ticker))
	{
		return false;
	}
	FCataclysmHitDelivery AsATick;
	AsATick.bIsDamageOverTime = true;
	AsATick.bIsArea = true;
	const auto Tick = [&]()
	{
		MakeWhole();
		FCataclysmDamageResult Resolved;
		UCataclysmSkillEffects::ApplyDirectDamage(Ticker, Player.Character, 50.0f, AsATick,
												  &Resolved);
		return Resolved.DealtToHealth;
	};

	// THE DROPPED HALF: A TICK ON THE MASOCHIST IS NOT WORSENED.
	Take(Player, TEXT("Masochist_basic_fl_a1"), 0);
	const float TickWithout = Tick();
	Take(Player, TEXT("Masochist_basic_fl_a1"), 8);
	const float TickWith = Tick();
	if (!TestTrue(TEXT("set-up: both ticks reached the Masochist's health"),
				  TickWithout > 0.0f && TickWith > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("a tick on the Masochist is what it was without the points"), TickWith / TickWithout,
			  1.0f, 0.001f);

	// THE SECOND HALF: A BLOW ON A CREATURE SHARING A DEBUFF.
	const FGameplayTag Bleed = FGameplayTag::RequestGameplayTag(
		FName(TEXT("Keyword.DoT.Bleed")), /*ErrorIfNotFound=*/false);
	ACataclysmEnemyCharacter* Sharing =
		SpawnHostile(World, Here + FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Clean =
		SpawnHostile(World, Here + FVector(0.0f, 2.0f * M, 0.0f));
	if (!TestTrue(TEXT("the bleed tag exists"), Bleed.IsValid())
		|| !TestNotNull(TEXT("a creature to share it"), Sharing)
		|| !TestNotNull(TEXT("and a clean one"), Clean)
		|| !TestTrue(TEXT("the Masochist bleeds"), Carry(Player, Bleed))
		|| !TestTrue(TEXT("and so does the first creature"),
					 UCataclysmSkillEffects::ApplyTagForDuration(Sharing, Sharing, Bleed,
																 30.0f))
		|| !TestTrue(TEXT("set-up: they share a debuff"),
					 UCataclysmDebuffs::ShareADebuff(Player.AbilitySystem, Sharing))
		|| !TestFalse(TEXT("set-up: the clean creature shares none"),
					  UCataclysmDebuffs::ShareADebuff(Player.AbilitySystem, Clean)))
	{
		return false;
	}

	// NOTHING OF THE CREATURES' OWN TURNS A BLOW AWAY, so both land every time.
	for (ACataclysmEnemyCharacter* Creature : {Sharing, Clean})
	{
		if (UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Creature))
		{
			System->SetNumericAttributeBase(
				UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			System->SetNumericAttributeBase(
				UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		}
	}

	FCataclysmHitDelivery Blow;
	Blow.bCannotCriticallyStrike = true;
	const auto Struck = [&](AActor* Target)
	{
		FCataclysmDamageResult Resolved;
		UCataclysmSkillEffects::ApplyHit(Player.Character, Target, 100.0f,
										 FGameplayTagContainer(), Blow, &Resolved);
		return Resolved.DealtToHealth;
	};
	const float Increases =
		Player.AbilitySystem->AttackDamageIncreasesForSkill(FGameplayTagContainer());
	const float OnClean = Struck(Clean);
	const float OnSharing = Struck(Sharing);
	if (!TestTrue(TEXT("set-up: both blows landed"), OnClean > 0.0f && OnSharing > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("a blow on a creature sharing a debuff is 24% more increased"),
			  OnSharing / OnClean, (1.0f + Increases + 0.24f) / (1.0f + Increases), 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveReplacementRowsTest,
	"Cataclysm.Passives.PressGangedReplacesAndRekindledKeepsARealRitualistsImp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_keystone_a_kB` Press-Ganged and `Ritualist_keystone_b_kC`
 * Rekindled, from their rows, on a real Ritualist holding Summon Imp.
 *
 * READ FROM THE ROWS AND SPENT THROUGH THE PLAYER STATE, not granted by hand,
 * so this fails while either row is missing. Each row's value is the seconds
 * between two, the number its sentence states.
 *
 * REKINDLED IS THE DEMONIC TREE REWORK'S OF 2026-11-24: "When one of your
 * minions reaches the end of its time, it stays for that long again, no more
 * than once every 5 seconds", on `minion_lifetime_renewed_every_seconds`. It
 * replaced an exploded minion until then, on
 * `minion_explosion_replaced_every_seconds`, which no row grants now.
 *
 * AN IMP THAT DIES, with Press-Ganged held, is replaced; AN IMP WHOSE TIME RUNS
 * OUT, with Rekindled held, stays. With nothing spent, neither.
 */
bool FCataclysmPassiveReplacementRowsTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRitualist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ritualist with an effect table"),
				  Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName PressGanged(TEXT("Ritualist_keystone_a_kB"));
	const FName Rekindled(TEXT("Ritualist_keystone_b_kC"));

	const auto OneRow = [&](FName Node, const TCHAR* Stat) -> bool
	{
		const TArray<const FCataclysmPassiveEffectRow*> Effects =
			UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
		if (!TestEqual(*FString::Printf(TEXT("%s carries one row"),
										*Node.ToString()),
					   Effects.Num(), 1))
		{
			AddError(TEXT("The node's row is missing from the data, so it grants "
						  "nothing in play. Author it in the Passive Effects "
						  "sheet of docs/All_Things_Cataclysm.xlsx and "
						  "regenerate."));
			return false;
		}
		TestEqual(*FString::Printf(TEXT("%s grants its stat"), *Node.ToString()),
				  Effects[0]->Stat, FString(Stat));
		TestEqual(TEXT("stated flat"), Effects[0]->ValueKind, FString(TEXT("flat")));
		return TestTrue(TEXT("of the seconds between two, above nothing"),
						Effects[0]->ValuePerPoint > 0.0f);
	};
	if (!OneRow(PressGanged, UCataclysmSummonSkill::ReplacedOnDeathStat)
		|| !OneRow(Rekindled, ACataclysmMinion::LifetimeRenewedEverySecondsStat))
	{
		return false;
	}

	// SUMMON IMP ON THE REAL CHARACTER, with its own figures.
	UCataclysmAbilitySystemComponent* System = Player.AbilitySystem;
	const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
		UCataclysmSummonSkill::StaticClass(), ECataclysmAbilitySlot::Special,
		/*Level=*/100, Player.Character);
	FGameplayAbilitySpec* Spec = System->FindAbilitySpecFromHandle(Handle);
	UCataclysmSummonSkill* Skill =
		Spec ? Cast<UCataclysmSummonSkill>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("Summon Imp is granted"), Skill))
	{
		return false;
	}
	Skill->Params = UCataclysmSkillShapes::ParseParams(
		TEXT("Count=1; Duration=20; Radius=3; Minions=Imp:1"));

	const auto Spend = [&Player](const TArray<FName>& Nodes)
	{
		FCataclysmPassiveAllocation Allocation;
		for (const FName& Node : Nodes)
		{
			Allocation.Add(Node, 1);
		}
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	};

	// ONE LOSS: summon an imp, kill it, and say how many the skill holds after.
	const auto LivingAfterALoss = [&]()
	{
		ACataclysmMinion* Imp = Skill->SummonOne();
		UAbilitySystemComponent* ImpSystem =
			UCataclysmTargeting::AbilitySystemOf(Imp);
		if (!ImpSystem)
		{
			AddError(TEXT("The imp has no ability system."));
			return -1;
		}
		ImpSystem->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
		const int32 Living = Skill->LivingMinionCount();
		for (ACataclysmMinion* Left : Skill->Minions)
		{
			if (IsValid(Left))
			{
				Left->Destroy();
			}
		}
		Skill->LivingMinionCount();
		return Living;
	};

	Spend({});
	TestEqual(TEXT("with nothing spent a dead imp is not replaced"),
			  LivingAfterALoss(), 0);

	Spend({PressGanged});
	TestEqual(TEXT("with Press-Ganged a dead imp is replaced"),
			  LivingAfterALoss(), 1);

	// AN IMP WHOSE TIME RUNS OUT: kept with Rekindled, gone without it.
	const auto StaysWhenItsTimeRunsOut = [&]()
	{
		ACataclysmMinion* Imp = Skill->SummonOne();
		if (!Imp)
		{
			AddError(TEXT("No imp was summoned."));
			return false;
		}
		Imp->LifeSpanExpired();
		const bool bStayed = IsValid(Imp);
		if (bStayed)
		{
			Imp->Destroy();
		}
		Skill->LivingMinionCount();
		return bStayed;
	};

	Spend({});
	TestFalse(TEXT("with nothing spent an imp whose time runs out is gone"),
			  StaysWhenItsTimeRunsOut());

	Spend({Rekindled});
	TestTrue(TEXT("with Rekindled an imp whose time runs out stays"),
			 StaysWhenItsTimeRunsOut());

	return true;
}

// ---------------------------------------------------------------------------
// Two Hands, from its row. Issue #1515.
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// Five Masochist rows that turn on at a share of health, each on a real
// Masochist through its real row. Issue #2119, first batch.
//
// EACH IS READ AT THE THRESHOLD AND ONE POINT ABOVE IT. "At or below" includes
// the threshold, so the reading exactly on it is where a row written as "below"
// would fail, and one point above is the control. The health is set on the real
// character's attribute as a share of its real maximum, and each share is
// asserted before anything is read.
// ---------------------------------------------------------------------------

namespace CataclysmLowHealthRowTest
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;

	/** Points in one node, or none when `Points` is zero. */
	void Take(FRealCharacter& Player, const TCHAR* Node, int32 Points)
	{
		FCataclysmPassiveAllocation Allocation;
		if (Points > 0)
		{
			Allocation.Add(FName(Node), Points);
		}
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	}

	/**
	 * Hold this share of maximum health, in percent; the share now held.
	 *
	 * A MAXIMUM OF 1000, SET HERE, so every share these tests use is a whole
	 * number of health and the threshold is reached exactly rather than to within
	 * the rounding of whatever the class line's maximum happens to be.
	 */
	float HoldHealth(const FRealCharacter& Player, float Percent)
	{
		using Vital = UCataclysmVitalAttributeSet;
		Player.AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(),
													  1000.0f);
		const float Maximum =
			Player.AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute());
		Player.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
													  Maximum * Percent / 100.0f);
		return Maximum > 0.0f
			? 100.0f * Player.AbilitySystem->GetNumericAttribute(
						   Vital::GetHealthAttribute()) / Maximum
			: -1.0f;
	}

	/** The unconditioned, unscaled increases a stat carries, in percent. */
	float PlainIncreases(const FRealCharacter& Player, const TCHAR* Stat)
	{
		float Sum = 0.0f;
		if (const FCataclysmStatInputs* Inputs =
				Player.AbilitySystem->GetStatInputs(FName(Stat)))
		{
			for (const FCataclysmStatModifier& Modifier : Inputs->Modifiers)
			{
				if (Modifier.Bucket == ECataclysmStatBucket::Increased
					&& Modifier.Condition == ECataclysmStatCondition::Always
					&& Modifier.Scale == ECataclysmStatScale::Fixed)
				{
					Sum += Modifier.Value;
				}
			}
		}
		return Sum;
	}

	/**
	 * SET-UP, NOT BEHAVIOUR: the health share the pipeline is handed is at or
	 * below the threshold EXACTLY, with no tolerance. A share that rounded a hair
	 * above it would otherwise fail the behaviour assertion after it and read as
	 * a node that does not work.
	 */
	bool AtOrBelowExactly(FAutomationTestBase& Test, const FRealCharacter& Player,
						   float Threshold)
	{
		const float Reported = Player.AbilitySystem->CurrentConditions().HealthPercent;
		return Test.TestTrue(
			*FString::Printf(TEXT("set-up: the conditions report %.6f%% health, at or "
								"below %.0f%% exactly"),
							 Reported, Threshold),
			Reported <= Threshold);
	}

	/** What `Extra` percent more increased makes of a reading. */
	float Ratio(float Others, float Extra)
	{
		return (1.0f + (Others + Extra) / 100.0f) / (1.0f + Others / 100.0f);
	}

	/** A real Masochist, ready, or false with the reason. */
	bool Start(FAutomationTestBase& Test, UWorld* World, FRealCharacter& Player)
	{
		Player = Spawn(World);
		if (!Test.TestTrue(TEXT("a possessed Masochist with an effect table"),
						   Player.IsComplete()))
		{
			Test.AddError(TEXT("If the effect table is what is missing, run  python "
							   "tools/run_editor_python.py "
							   "tools/generate_datatable_assets.py"));
			return false;
		}
		return true;
	}
}

/** `Masochist_basic_ll_a0` Living on the Edge: "While at or below 35% health,
 *  +2% increased damage per point." Ten points, 20%, on attack and on spell
 *  damage (`StatAppliedTo` on a figure of 100, since the class holds no spell
 *  damage of its own). */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLivingOnTheEdgeTest,
	"Cataclysm.MasochistRows.LivingOnTheEdgeRaisesARealMasochistsDamageAtOrBelowThirtyFivePercent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLivingOnTheEdgeTest::RunTest(const FString&)
{
	using namespace CataclysmLowHealthRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}

	Take(Player, TEXT("Masochist_basic_ll_a0"), 10);
	const float Spell = PlainIncreases(Player, TEXT("spell_damage"));
	const auto Read = [&Player]()
	{
		return TPair<float, float>(
			Player.AbilitySystem->AttackDamageIncreasesForSkill(FGameplayTagContainer()),
			Player.AbilitySystem->StatAppliedTo(FName(TEXT("spell_damage")),
												FGameplayTagContainer(), 100.0f));
	};

	if (!TestEqual(TEXT("health held at 36%"), HoldHealth(Player, 36.0f), 36.0f, 0.01f))
	{
		return false;
	}
	const TPair<float, float> Above = Read();
	if (!TestEqual(TEXT("health held at exactly 35%"), HoldHealth(Player, 35.0f), 35.0f,
				   0.01f))
	{
		return false;
	}
	if (!AtOrBelowExactly(*this, Player, 35.0f))
	{
		return false;
	}
	const TPair<float, float> At = Read();
	TestEqual(TEXT("at 35%: 20% more increased attack damage than at 36%"),
			  At.Key - Above.Key, 0.20f, 0.0001f);
	TestEqual(TEXT("and 20% more increased spell damage"), At.Value / Above.Value,
			  Ratio(Spell, 20.0f), 0.0001f);
	return true;
}

/** `Masochist_basic_ll_a1` Last Stand: "While you are at or below 35% health, +1%
 *  Damage Reduction per point." Eight points, 8 points of damage reduction, flat.
 *  It read "While at or below 20% health, +3% increased Critical Strike Chance per
 *  point" until the tree rework the project owner approved on 2026-11-24, and this
 *  test was `LastStandRaisesARealMasochistsCritChanceAtOrBelowTwentyPercent`. Read
 *  as the flat sum of the stat's own line, with the character's state in hand. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLastStandTest,
	"Cataclysm.MasochistRows.LastStandGivesARealMasochistDamageReductionAtOrBelowThirtyFivePercent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLastStandTest::RunTest(const FString&)
{
	using namespace CataclysmLowHealthRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}

	Take(Player, TEXT("Masochist_basic_ll_a1"), 8);
	const auto FlatReduction = [&Player]()
	{
		FCataclysmStatBreakdown Breakdown;
		return Player.AbilitySystem->StatBreakdownForSkill(FName(TEXT("damage_reduction")),
														   FGameplayTagContainer(), Breakdown)
			? Breakdown.Flat : 0.0f;
	};

	if (!TestEqual(TEXT("health held at 36%"), HoldHealth(Player, 36.0f), 36.0f, 0.01f))
	{
		return false;
	}
	const float Above = FlatReduction();
	if (!TestEqual(TEXT("health held at exactly 35%"), HoldHealth(Player, 35.0f), 35.0f,
				   0.01f))
	{
		return false;
	}
	if (!AtOrBelowExactly(*this, Player, 35.0f))
	{
		return false;
	}
	TestEqual(TEXT("at 35%: 8 points more damage reduction than at 36%"),
			  FlatReduction() - Above, 8.0f, 0.001f);
	return true;
}

/** `Masochist_basic_ll_a2` The Catalyst: "While you are at or below 35% health,
 *  your skills have a 4% chance per point not to go on cooldown." Eight points,
 *  32, read the way `CataclysmGameplayAbility.cpp` asks for it before a cooldown.
 *  It read "While at or below 5% health ... a 5% chance per point" until the tree
 *  rework the project owner approved on 2026-11-24, and this test was
 *  `TheCatalystGivesARealMasochistItsCooldownSkipChanceAtOrBelowFivePercent`. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTheCatalystTest,
	"Cataclysm.MasochistRows.TheCatalystGivesARealMasochistItsCooldownSkipChanceAtOrBelowThirtyFivePercent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTheCatalystTest::RunTest(const FString&)
{
	using namespace CataclysmLowHealthRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}

	Take(Player, TEXT("Masochist_basic_ll_a2"), 8);
	const auto Chance = [&Player]()
	{
		return Player.AbilitySystem->StatForSkill(FName(TEXT("cooldown_skip_chance")),
												  FGameplayTagContainer(), 0.0f);
	};

	if (!TestEqual(TEXT("health held at 36%"), HoldHealth(Player, 36.0f), 36.0f, 0.01f))
	{
		return false;
	}
	TestEqual(TEXT("at 36%: no chance"), Chance(), 0.0f, 0.001f);
	if (!TestEqual(TEXT("health held at exactly 35%"), HoldHealth(Player, 35.0f), 35.0f,
				   0.01f))
	{
		return false;
	}
	if (!AtOrBelowExactly(*this, Player, 35.0f))
	{
		return false;
	}
	TestEqual(TEXT("at 35%: a 32% chance"), Chance(), 32.0f, 0.001f);
	return true;
}

/** `Masochist_basic_ll_b0` Desperate Measures: "While you are at or below 50%
 *  health, +3% increased Attack Speed per point." Eight points, 24%, read off the
 *  gap between the character's swings. It read "+1% increased Movement Speed per
 *  point" until the tree rework the project owner approved on 2026-11-24, and this
 *  test was `DesperateMeasuresQuickensARealMasochistAtOrBelowHalfHealth`. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDesperateMeasuresTest,
	"Cataclysm.MasochistRows.DesperateMeasuresSpeedsARealMasochistsSwingAtOrBelowHalfHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDesperateMeasuresTest::RunTest(const FString&)
{
	using namespace CataclysmLowHealthRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}

	Take(Player, TEXT("Masochist_basic_ll_b0"), 8);
	const float Others = PlainIncreases(Player, TEXT("attack_speed"));
	const auto Gap = [&Player]()
	{
		return UCataclysmBasicAttack::SecondsBetweenSwingsFor(Player.AbilitySystem);
	};

	if (!TestEqual(TEXT("health held at 51%"), HoldHealth(Player, 51.0f), 51.0f, 0.01f))
	{
		return false;
	}
	const float Above = Gap();
	if (!TestTrue(TEXT("the Masochist swings at all"), Above > 0.0f)
		|| !TestEqual(TEXT("health held at exactly 50%"), HoldHealth(Player, 50.0f), 50.0f,
					  0.01f))
	{
		return false;
	}
	if (!AtOrBelowExactly(*this, Player, 50.0f))
	{
		return false;
	}
	TestEqual(TEXT("at 50%: 24% more increased attack speed than at 51%, a shorter gap"),
			  Above / Gap(), Ratio(Others, 24.0f), 0.0001f);
	return true;
}

/** `Masochist_keystone_ll_kC` Low Life: "While at or below 35% health you gain 10
 *  Fervour per second." Through the Fervour step the character's job list runs,
 *  on an empty bar. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLowLifeTest,
	"Cataclysm.MasochistRows.LowLifeGivesARealMasochistTenFervourASecondAtOrBelowThirtyFivePercent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLowLifeTest::RunTest(const FString&)
{
	using namespace CataclysmLowHealthRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}

	Take(Player, TEXT("Masochist_keystone_ll_kC"), 1);
	const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
	const auto GainedInASecond = [&Player, &Pool]()
	{
		Player.AbilitySystem->SetNumericAttributeBase(Pool, 0.0f);
		UCataclysmFervour::GainPerSecondStep(Player.AbilitySystem, 1.0f);
		return Player.AbilitySystem->GetNumericAttribute(Pool);
	};

	if (!TestEqual(TEXT("health held at 36%"), HoldHealth(Player, 36.0f), 36.0f, 0.01f))
	{
		return false;
	}
	TestEqual(TEXT("at 36%: no Fervour"), GainedInASecond(), 0.0f, 0.001f);
	if (!TestEqual(TEXT("health held at exactly 35%"), HoldHealth(Player, 35.0f), 35.0f,
				   0.01f))
	{
		return false;
	}
	if (!AtOrBelowExactly(*this, Player, 35.0f))
	{
		return false;
	}
	TestEqual(TEXT("at 35%: ten Fervour in a second"), GainedInASecond(), 10.0f, 0.001f);
	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveTwoHandsOnARealCharacterTest,
	"Cataclysm.Passives.TwoHandsRaisesARealRavagersAttackDamageOnlyWithATwoHandedWeapon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_basic_b_b0` Two Hands, from its row, on a real Ravager.
 *
 * "Two-handed weapons only. +3% increased Attack Damage per point."
 *
 * READ FROM THE ROW AND SPENT THROUGH THE PLAYER STATE, not granted by hand, so
 * this fails while the row is missing. The weapon is equipped on the
 * character's own weapon slots, whose hands come from the item base table: a
 * Greatsword takes two and a Sword one.
 *
 * TWO POINTS, NOT ONE, so a row that paid its figure once rather than per point
 * reads differently. Each reading is a difference from the same character with
 * no point spent, so the only figure it states is the row's own.
 */
bool FCataclysmPassiveTwoHandsOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRavager.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	UCataclysmWeaponSlotsComponent* Slots = Player.Character
		? Player.Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>()
		: nullptr;
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"),
				  Player.IsComplete())
		|| !TestNotNull(TEXT("and weapon slots"), Slots))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ravager_basic_b_b0"));
	const TArray<const FCataclysmPassiveEffectRow*> Effects =
		UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
	if (!TestEqual(TEXT("Two Hands carries one row"), Effects.Num(), 1))
	{
		AddError(TEXT("The node's row is missing from the data, so it grants "
					  "nothing in play. Author it in the Passive Effects sheet "
					  "of docs/All_Things_Cataclysm.xlsx and regenerate."));
		return false;
	}
	const FCataclysmPassiveEffectRow* Row = Effects[0];
	TestEqual(TEXT("on attack damage"), Row->Stat,
			  FString(TEXT("attack_damage")));
	TestEqual(TEXT("joining the additive sum"), Row->ValueKind,
			  FString(TEXT("increased")));
	TestEqual(TEXT("while wielding a two-handed weapon"), Row->Condition,
			  FString(TEXT("wielding_two_handed_weapon")));
	if (!TestTrue(*FString::Printf(TEXT("of a figure above nothing: %.1f"),
								   Row->ValuePerPoint),
				  Row->ValuePerPoint > 0.0f))
	{
		return false;
	}

	const auto Spend = [&Player, Node](int32 Points)
	{
		FCataclysmPassiveAllocation Allocation;
		if (Points > 0)
		{
			Allocation.Add(Node, Points);
		}
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	};
	const auto Gained = [&](const TCHAR* Weapon)
	{
		Slots->EquipWeaponType(Weapon);
		Spend(0);
		const float Unspent = IncreasesOn(Player.AbilitySystem, TEXT("attack_damage"));
		Spend(2);
		const float Spent = IncreasesOn(Player.AbilitySystem, TEXT("attack_damage"));
		Spend(0);
		return Spent - Unspent;
	};

	Slots->EquipWeaponType(TEXT("Greatsword"));
	TestEqual(TEXT("a Greatsword takes two hands"), Slots->GetEquippedWeaponHands(), 2);
	TestEqual(*FString::Printf(
				  TEXT("with a Greatsword two points add %.1f percentage points"),
				  Row->ValuePerPoint * 2.0f),
			  Gained(TEXT("Greatsword")), Row->ValuePerPoint * 2.0f, 0.01f);

	Slots->EquipWeaponType(TEXT("Sword"));
	TestEqual(TEXT("a Sword takes one hand"), Slots->GetEquippedWeaponHands(), 1);
	TestEqual(TEXT("and with a Sword they add nothing"),
			  Gained(TEXT("Sword")), 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------
// Set Upon and Set the Pack On, from their rows. Issue #1515.
// ---------------------------------------------------------------------------

namespace CataclysmDamagedByYouRowTest
{
	/** A bare actor with an ability system: something the record can live on. */
	struct FScopedEnemy
	{
		explicit FScopedEnemy(UWorld* World)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);
			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
		}

		~FScopedEnemy()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/**
	 * Fill the Ritualist tree to a capstone's threshold, skipping the capstone
	 * and Set Upon. Set Upon is skipped so the one row under the window in the
	 * spend is the option's own, and the struck and unstruck readings differ
	 * by that row alone.
	 */
	int32 FillRitualistTreeToOpen(const UDataTable* NodeTable, const FName& Capstone,
								  const FName& Skip,
								  FCataclysmPassiveAllocation& Allocation,
								  int32& OutFilled)
	{
		OutFilled = 0;
		if (!NodeTable)
		{
			return 0;
		}

		int32 Threshold = 0;
		for (const TPair<FName, uint8*>& Pair : NodeTable->GetRowMap())
		{
			if (Pair.Key == Capstone)
			{
				Threshold = reinterpret_cast<const FCataclysmPassiveNodeRow*>(
					Pair.Value)->Threshold;
			}
		}
		if (Threshold <= 0)
		{
			return 0;
		}

		for (const TPair<FName, uint8*>& Pair : NodeTable->GetRowMap())
		{
			if (OutFilled >= Threshold)
			{
				break;
			}
			const auto* Row =
				reinterpret_cast<const FCataclysmPassiveNodeRow*>(Pair.Value);
			if (Row->Tree != TEXT("Ritualist") || Pair.Key == Capstone
				|| Pair.Key == Skip || Row->MaxPoints <= 0)
			{
				continue;
			}
			const int32 Take = FMath::Min(Row->MaxPoints, Threshold - OutFilled);
			Allocation.Add(Pair.Key, Take);
			OutFilled += Take;
		}
		return Threshold;
	}

	/** The rows a node grants under one option, 0 meaning the node's own. */
	TArray<const FCataclysmPassiveEffectRow*> RowsOf(const UDataTable* EffectTable,
													 const FName& Node, int32 Option)
	{
		TArray<const FCataclysmPassiveEffectRow*> Mine;
		for (const FCataclysmPassiveEffectRow* Row :
			 UCataclysmPassiveTree::EffectsFor(EffectTable, Node))
		{
			if (Row->Option == Option)
			{
				Mine.Add(Row);
			}
		}
		return Mine;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveSetUponRowTest,
	"Cataclysm.Passives.SetUponRaisesARealRitualistsMinionDamageOnlyAgainstAnEnemyItDamagedWithinTwoSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_basic_a_b0` Set Upon, from its row, on a real Ritualist. Issue
 * #1515. "+2% increased Minion Damage per point against enemies you have
 * damaged in the last 2 seconds."
 *
 * READ FROM THE ROW AND SPENT THROUGH THE PLAYER STATE, so this fails while the
 * row is missing; every other test grants the stat by hand. Two enemies, one
 * the character struck a moment ago and one it never struck, and the same
 * enemy again after the window.
 */
bool FCataclysmPassiveSetUponRowTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmDamagedByYouRowTest;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRitualist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	ACataclysmPlayerState* State =
		Character ? Character->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	UCataclysmEquipmentComponent* Equipment =
		Character ? Character->GetEquipment() : nullptr;
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!State || !Equipment || !AbilitySystem
		|| !TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("A possessed Ritualist with an effect table was not built. "
					  "If the table is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ritualist_basic_a_b0"));
	const TArray<const FCataclysmPassiveEffectRow*> Rows =
		RowsOf(EffectTable, Node, 0);
	if (!TestEqual(TEXT("Set Upon carries one row"), Rows.Num(), 1))
	{
		AddError(TEXT("The node's row is missing from the data, so it grants "
					  "nothing in play. Author it in the Passive Effects sheet "
					  "of docs/All_Things_Cataclysm.xlsx and regenerate."));
		return false;
	}
	const FCataclysmPassiveEffectRow* Row = Rows[0];
	TestEqual(TEXT("on minion damage"), Row->Stat, FString(TEXT("minion_damage")));
	TestEqual(TEXT("in the increases"), Row->ValueKind, FString(TEXT("increased")));
	TestEqual(TEXT("against enemies you damaged"), Row->Condition,
			  FString(TEXT("target_damaged_by_you_within_seconds")));
	TestEqual(TEXT("in the last 2 seconds"), Row->ConditionValue, 2.0f, 0.001f);
	if (!TestTrue(*FString::Printf(TEXT("of a figure above nothing: %.1f"),
								   Row->ValuePerPoint),
				  Row->ValuePerPoint > 0.0f))
	{
		return false;
	}

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	FScopedEnemy Struck(World);
	FScopedEnemy Untouched(World);
	Struck.AbilitySystem->NoteStruckBy(AbilitySystem, /*bCritical=*/false);

	const FGameplayTagContainer NoTags;
	const auto Multiplier = [&](const FScopedEnemy& Enemy)
	{
		return AbilitySystem->MultiplierForStatAgainst(
			FName(TEXT("minion_damage")), NoTags, Enemy.Actor);
	};

	const float Unstruck = Multiplier(Untouched);
	TestEqual(*FString::Printf(TEXT("one point adds %.1f%% against an enemy "
									"struck a moment ago"),
							   Row->ValuePerPoint),
			  Multiplier(Struck) - Unstruck, Row->ValuePerPoint / 100.0f, 0.0001f);

	World->TimeSeconds += 2.5f;
	TestEqual(TEXT("and nothing once 2.5 seconds have passed"),
			  Multiplier(Struck), Unstruck, 0.0001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveSetThePackOnRowTest,
	"Cataclysm.Passives.SetThePackOnMultipliesARealRitualistsMinionDamageAgainstAnEnemyItDamagedWithinTwoSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_capstone_100` option 1, Set the Pack On, from its row, on a real
 * Ritualist. Issue #1515. "Enemies you have damaged in the last 2 seconds take
 * 3% more damage from your minions for each minion you have", since the demonic
 * tree rework of 2026-11-24 made it the tier's option that scales with the
 * minions held; it was a flat 25% more until then. TWO IMPS ARE HELD when the
 * multiplier is read, so the struck reading is the unstruck one times 1 + 2 x 3%.
 *
 * A HUNDRED POINTS FIRST, because that is when the capstone opens, placed
 * everywhere in the tree except Set Upon, so the one row under the window is
 * this option's and the struck reading is the unstruck one times its "more".
 */
bool FCataclysmPassiveSetThePackOnRowTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmDamagedByYouRowTest;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"),
				  AsRitualist.IsUsable()))
	{
		return false;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	ACataclysmPlayerState* State =
		Character ? Character->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	UCataclysmEquipmentComponent* Equipment =
		Character ? Character->GetEquipment() : nullptr;
	UCataclysmAbilitySystemComponent* AbilitySystem =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!State || !Equipment || !AbilitySystem
		|| !TestNotNull(TEXT("the effect table loads"), EffectTable)
		|| !TestNotNull(TEXT("the node table loads"), NodeTable))
	{
		AddError(TEXT("A possessed Ritualist with both passive tables was not "
					  "built. If a table is missing, run  python "
					  "tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FName Node(TEXT("Ritualist_capstone_100"));
	const TArray<const FCataclysmPassiveEffectRow*> Rows =
		RowsOf(EffectTable, Node, 1);
	if (!TestEqual(TEXT("Set the Pack On carries one row"), Rows.Num(), 1))
	{
		AddError(TEXT("The option's row is missing from the data, so it grants "
					  "nothing in play. Author it in the Passive Effects sheet "
					  "of docs/All_Things_Cataclysm.xlsx and regenerate."));
		return false;
	}
	const FCataclysmPassiveEffectRow* Row = Rows[0];
	TestEqual(TEXT("on minion damage"), Row->Stat, FString(TEXT("minion_damage")));
	TestEqual(TEXT("as a multiplier of its own"), Row->ValueKind,
			  FString(TEXT("more")));
	TestEqual(TEXT("against enemies you damaged"), Row->Condition,
			  FString(TEXT("target_damaged_by_you_within_seconds")));
	TestEqual(TEXT("in the last 2 seconds"), Row->ConditionValue, 2.0f, 0.001f);
	TestEqual(TEXT("for each minion held"), Row->Scale, FString(TEXT("minions_held")));
	if (!TestTrue(*FString::Printf(TEXT("of a figure above nothing: %.1f"),
								   Row->ValuePerPoint),
				  Row->ValuePerPoint > 0.0f))
	{
		return false;
	}

	FCataclysmPassiveAllocation Allocation;
	int32 Filled = 0;
	const int32 Threshold = FillRitualistTreeToOpen(
		NodeTable, Node, FName(TEXT("Ritualist_basic_a_b0")), Allocation, Filled);
	if (!TestTrue(TEXT("the capstone states a threshold"), Threshold > 0)
		|| !TestEqual(*FString::Printf(
			   TEXT("the tree can hold the %d points it opens at"), Threshold),
			   Filled, Threshold))
	{
		return false;
	}
	Allocation.Add(Node, 1);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(AbilitySystem);

	FScopedEnemy Struck(World);
	FScopedEnemy Untouched(World);
	Struck.AbilitySystem->NoteStruckBy(AbilitySystem, /*bCritical=*/false);

	const FGameplayTagContainer NoTags;
	const auto Multiplier = [&](const FScopedEnemy& Enemy)
	{
		return AbilitySystem->MultiplierForStatAgainst(
			FName(TEXT("minion_damage")), NoTags, Enemy.Actor);
	};

	// NOTHING BEFORE THE OPTION IS CHOSEN, which is the control: the points in
	// the node alone must not grant an option's row.
	TestEqual(TEXT("with no option chosen, a struck enemy is no different"),
			  Multiplier(Struck), Multiplier(Untouched), 0.0001f);

	FString Refusal;
	if (!TestTrue(TEXT("the first option can be chosen"),
				  State->ChoosePassiveOption(Node, 1, Refusal)))
	{
		AddError(FString::Printf(TEXT("Refused: %s"), *Refusal));
		return false;
	}
	Equipment->RefreshAttributes(AbilitySystem);

	// TWO IMPS, so the scale has a count to read.
	for (const float Metres : {3.0f, 6.0f})
	{
		if (!TestNotNull(TEXT("set-up: an imp of the Ritualist's"),
						 ACataclysmMinion::Spawn(Character, Character->GetActorLocation()
												 + FVector(Metres * 100.0f, 0.0f, 0.0f),
												 /*Lifetime=*/60.0f, /*bBurns=*/false, TEXT("Imp"))))
		{
			return false;
		}
	}

	const float Unstruck = Multiplier(Untouched);
	TestEqual(*FString::Printf(TEXT("against an enemy struck a moment ago, %.0f%% more for each of two minions"),
							   Row->ValuePerPoint),
			  Multiplier(Struck), Unstruck * (1.0f + 2.0f * Row->ValuePerPoint / 100.0f),
			  0.0001f);

	World->TimeSeconds += 2.5f;
	TestEqual(TEXT("and no more once 2.5 seconds have passed"),
			  Multiplier(Struck), Unstruck, 0.0001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmClassPointsReachTheConditionsTest,
	"Cataclysm.Passives.ThePointsSpentReachTheStatConditionsAndOnlyAPlayerHasThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `FCataclysmStatConditions::ClassPointsSpent` is the allocation's total,
 * read through the player state that owns a player's ability system. Issue
 * #1686. An ability system with no player state reads -1, which gives a class
 * point row nothing.
 *
 * A NODE IN NO TREE HOLDS THE POINTS, so they grant nothing of their own and
 * the count is the only thing that moves. The allocation is not validated
 * when it is set, the way a loaded save is not.
 */
bool FCataclysmClassPointsReachTheConditionsTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	UCataclysmAbilitySystemComponent* ASC =
		State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!TestNotNull(TEXT("a player state's ability system"), ASC))
	{
		return false;
	}

	TestEqual(TEXT("a player that has spent nothing reads nought"),
		ASC->CurrentConditions().ClassPointsSpent, 0);

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(FName(TEXT("Test_node_in_no_tree")), 137);
	State->SetPassiveAllocation(Allocation, {});
	TestEqual(TEXT("and one that has spent 137 reads 137"),
		ASC->CurrentConditions().ClassPointsSpent, 137);

	AActor* Creature = World->SpawnActor<AActor>();
	UCataclysmAbilitySystemComponent* Other = Creature
		? NewObject<UCataclysmAbilitySystemComponent>(Creature) : nullptr;
	if (!TestNotNull(TEXT("an ability system with no player state"), Other))
	{
		return false;
	}
	Other->RegisterComponent();
	Other->InitAbilityActorInfo(Creature, Creature);
	TestEqual(TEXT("an ability system no player state owns reads -1"),
		Other->CurrentConditions().ClassPointsSpent, -1);

	return true;
}

// ---------------------------------------------------------------------------
// One class tree per damage type. Issue #2064.
// ---------------------------------------------------------------------------

namespace CataclysmOneClassTest
{
	const FName RavagerRoot(TEXT("Ravager_basic_spine_000"));
	const FName RavagerNext(TEXT("Ravager_basic_spine_001"));
	const FName MasochistRoot(TEXT("Masochist_basic_spine_000"));
	const FName MasochistCapstone(TEXT("Masochist_capstone_25"));
	const FName BulwarkRoot(TEXT("Bulwark_basic_trunk_000"));

	/** A possessed Demonic player at level 100, so points never run out. */
	ACataclysmPlayerState* DemonicPlayer(FAutomationTestBase& Test, UWorld* World,
										 APlayerController*& OutController)
	{
		ACataclysmPlayerCharacter* Character =
			CataclysmPassiveTest::SpawnPossessedPlayer(World);
		OutController = Character ? Cast<APlayerController>(Character->GetController())
								  : nullptr;
		ACataclysmPlayerState* State =
			Character ? Character->GetPlayerState<ACataclysmPlayerState>() : nullptr;
		if (!Test.TestNotNull(TEXT("a possessed player with a player state"), State))
		{
			return nullptr;
		}
		State->SetCreationChoice(FName(TEXT("Greataxe")), FName(TEXT("Demonic")));
		State->SetLevelAndExperience(100, 0);
		return State;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneClassFirstPointChoosesTest,
	"Cataclysm.Passives.OneClass.TheFirstPointChoosesTheDamageTypesClass",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Demonic character's first point, in Ravager, makes Ravager its Demonic
 * class: Masochist then refuses a point and a capstone option, with the reason,
 * and Ravager goes on taking them.
 */
bool FCataclysmOneClassFirstPointChoosesTest::RunTest(const FString&)
{
	using namespace CataclysmOneClassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	APlayerController* Controller = nullptr;
	ACataclysmPlayerState* State = DemonicPlayer(*this, World, Controller);
	if (!State)
	{
		return false;
	}

	FString Reason;
	if (!TestTrue(TEXT("the first point goes into Ravager"),
				  State->SpendPassivePoint(RavagerRoot, Reason)))
	{
		AddError(Reason);
		return false;
	}

	Reason.Empty();
	TestFalse(TEXT("then Masochist refuses a point"),
			  State->SpendPassivePoint(MasochistRoot, Reason));
	TestEqual(TEXT("and says why"), Reason,
			  FString(TEXT("Ravager is your Demonic class. A respec frees the choice.")));
	TestEqual(TEXT("and Masochist holds nothing"),
			  State->GetPassiveAllocation().PointsIn(MasochistRoot), 0);

	Reason.Empty();
	TestFalse(TEXT("a Masochist capstone option is refused as well"),
			  State->ChoosePassiveOption(MasochistCapstone, 1, Reason));
	TestTrue(TEXT("for the same reason"),
			 Reason.StartsWith(TEXT("Ravager is your Demonic class.")));

	Reason.Empty();
	TestTrue(TEXT("and Ravager takes a second point"),
			 State->SpendPassivePoint(RavagerNext, Reason));
	TestEqual(TEXT("so two points are spent, both in Ravager"),
			  State->GetPassiveAllocation().Total(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneClassRespecFreesTest,
	"Cataclysm.Passives.OneClass.TheRespecFreesTheChoice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Emptying the trees frees the choice, and the next first point chooses again. */
bool FCataclysmOneClassRespecFreesTest::RunTest(const FString&)
{
	using namespace CataclysmOneClassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	APlayerController* Controller = nullptr;
	ACataclysmPlayerState* State = DemonicPlayer(*this, World, Controller);
	if (!State)
	{
		return false;
	}

	FString Reason;
	if (!TestTrue(TEXT("a point in Ravager"), State->SpendPassivePoint(RavagerRoot, Reason)))
	{
		AddError(Reason);
		return false;
	}

	State->ResetPassivePoints();

	Reason.Empty();
	TestTrue(TEXT("after a respec Masochist takes a point"),
			 State->SpendPassivePoint(MasochistRoot, Reason));
	Reason.Empty();
	TestFalse(TEXT("and now Ravager is the one refused"),
			  State->SpendPassivePoint(RavagerRoot, Reason));
	TestTrue(TEXT("because Masochist is the Demonic class now"),
			 Reason.StartsWith(TEXT("Masochist is your Demonic class.")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneClassPerDamageTypeTest,
	"Cataclysm.Passives.OneClass.AnotherDamageTypeChoosesItsOwnClass",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The choice is one per damage type, not one for the character: a Demonic
 * class chosen does not stop a War tree from taking a point once the character
 * carries War. The Ravager point stays spent, as a weapon change leaves it.
 */
bool FCataclysmOneClassPerDamageTypeTest::RunTest(const FString&)
{
	using namespace CataclysmOneClassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	APlayerController* Controller = nullptr;
	ACataclysmPlayerState* State = DemonicPlayer(*this, World, Controller);
	if (!State)
	{
		return false;
	}

	FString Reason;
	if (!TestTrue(TEXT("a point in Ravager"), State->SpendPassivePoint(RavagerRoot, Reason)))
	{
		AddError(Reason);
		return false;
	}

	State->SetCreationChoice(FName(TEXT("Greataxe")), FName(TEXT("War")));

	Reason.Empty();
	TestTrue(TEXT("carrying War, Bulwark takes a point"),
			 State->SpendPassivePoint(BulwarkRoot, Reason));
	TestEqual(TEXT("and the Ravager point is still spent"),
			  State->GetPassiveAllocation().PointsIn(RavagerRoot), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneClassScreenDimsTest,
	"Cataclysm.Passives.OneClass.TheScreenDimsTheClassesNotChosen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * After a Ravager point, the screen draws Masochist's tree button dimmed but
 * still enabled, and a Masochist node as not takeable, both with the reason as
 * their tool tip; Ravager's are unchanged.
 *
 * ON BUTTONS THIS TEST MADE. A headless test has no Widget Blueprint, so the
 * screen's own panels never exist; `DescribeButtonForTests` runs the function
 * those panels run. Whether the tool tip is shown on hover is not something a
 * headless test can see.
 */
bool FCataclysmOneClassScreenDimsTest::RunTest(const FString&)
{
	using namespace CataclysmOneClassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	APlayerController* Controller = nullptr;
	ACataclysmPlayerState* State = DemonicPlayer(*this, World, Controller);
	if (!State || !TestNotNull(TEXT("a player controller"), Controller))
	{
		return false;
	}

	FString Reason;
	if (!TestTrue(TEXT("a point in Ravager"), State->SpendPassivePoint(RavagerRoot, Reason)))
	{
		AddError(Reason);
		return false;
	}

	// `NewObject` WITH THE CONTROLLER, as `TheScreenSpendsThroughTheCharacterAndNotIntoItself`
	// makes it and for its reason.
	UCataclysmPassiveTreeWidget* Screen = NewObject<UCataclysmPassiveTreeWidget>(Controller);
	Screen->SetPlayerStateForTests(State);

	const FString Why(TEXT("Ravager is your Demonic class. A respec frees the choice."));

	UCataclysmChoiceButton* MasochistTree = NewObject<UCataclysmChoiceButton>();
	Screen->DescribeButtonForTests(*MasochistTree, FName(TEXT("Masochist")), true);
	TestTrue(TEXT("the Masochist tree button is dimmed"), MasochistTree->IsDimmed());
	TestTrue(TEXT("but can still be clicked, to read the tree"),
			 MasochistTree->IsAvailable());
	TestEqual(TEXT("and its tool tip says why"),
			  MasochistTree->GetToolTipText().ToString(), Why);

	UCataclysmChoiceButton* RavagerTree = NewObject<UCataclysmChoiceButton>();
	Screen->DescribeButtonForTests(*RavagerTree, FName(TEXT("Ravager")), true);
	TestFalse(TEXT("the Ravager tree button is not dimmed"), RavagerTree->IsDimmed());
	TestTrue(TEXT("and has no tool tip"), RavagerTree->GetToolTipText().IsEmpty());

	UCataclysmChoiceButton* MasochistNode = NewObject<UCataclysmChoiceButton>();
	Screen->DescribeButtonForTests(*MasochistNode, MasochistRoot, false);
	TestFalse(TEXT("the Masochist root cannot be taken"), MasochistNode->IsAvailable());
	TestEqual(TEXT("and its tool tip says why, on the node"),
			  MasochistNode->GetToolTipText().ToString(), Why);

	UCataclysmChoiceButton* RavagerNode = NewObject<UCataclysmChoiceButton>();
	Screen->DescribeButtonForTests(*RavagerNode, RavagerNext, false);
	TestTrue(TEXT("the next Ravager node can be taken"), RavagerNode->IsAvailable());
	TestTrue(TEXT("and has no tool tip, on the node"),
			 RavagerNode->GetToolTipText().IsEmpty());
	return true;
}

// ---------------------------------------------------------------------------
// Five rows that ask about the enemy on the other end of a blow, each shown
// through its real row. Issue #1755.
//
// EACH OF THESE WAS TESTED WITH ITS STAT GIVEN BY HAND. The tests in
// `CataclysmTargetAilmentTests.cpp` and `CataclysmTargetHealthTests.cpp` name
// Run Them Ragged, Nothing Left In Them, Wearing Them Down, Cornered Quarry and
// Broken Will, and build the modifier themselves, so a row with the wrong
// condition, figure or stat passed them all. These spend real points on a real
// player and read the node's own row out of the built table.
//
// A REAL AILMENT AND A REAL WOUND, NOT A STATED ONE. Cripple and Weaken are
// applied by the player through `ApplyNamedEffect`, as a skill applies them, and
// each target's state is asserted before anything is read. Each reading goes
// through the function a blow calls: `AttackDamageIncreasesForSkill` with the
// target, `SpellDamageOf` with the target, and `StatForSkill` for
// `damage_reduction` with the blow `BlowContextFor` builds from the attacker's
// own debuffs, as `CataclysmVitalAttributeSet.cpp` fills it for every hit.
// ---------------------------------------------------------------------------

namespace CataclysmTargetRowTest
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;

	constexpr float M = 100.0f;

	/** A creature's maximum health, so a share of it is a round number. */
	constexpr float CreatureMax = 10'000.0f;

	/**
	 * A harmless creature on the monsters' side holding this share of its
	 * maximum. THE MAXIMUM FIRST, because health is clamped to it and the
	 * other order gives a creature at full health.
	 */
	ACataclysmEnemyCharacter* Creature(UWorld* World, const FVector& Where,
									   float HealthShare = 1.0f)
	{
		ACataclysmEnemyCharacter* Made =
			World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (!Made)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Made->SetRarityStep(0);
		Made->SetAttackDamage(0.0f);
		Made->SetHealth(CreatureMax);
		if (UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Made))
		{
			System->SetNumericAttributeBase(
				UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), CreatureMax);
			System->SetNumericAttributeBase(
				UCataclysmVitalAttributeSet::GetHealthAttribute(),
				CreatureMax * HealthShare);
		}
		return Made;
	}

	/** The share of its maximum a creature holds, read off its ability system. */
	float ShareOf(AActor* Made)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Made);
		if (!System)
		{
			return -1.0f;
		}
		const float Max = System->GetNumericAttribute(
			UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
		return Max > 0.0f
			? 100.0f * System->GetNumericAttribute(
						   UCataclysmVitalAttributeSet::GetHealthAttribute()) / Max
			: -1.0f;
	}

	/** Cripple or Weaken, applied as a skill applies it, for its own duration. */
	bool Afflict(AActor* From, AActor* Target, const TCHAR* EffectName)
	{
		const FGameplayTag Tag = UCataclysmSkillShapes::StatusTagFor(EffectName);
		return UCataclysmSkillEffects::ApplyNamedEffect(
			From, Target, Tag,
			UCataclysmSkillEffects::NumbersForEffectTag(Tag).DurationSeconds);
	}

	bool Carries(AActor* Target, const FGameplayTag& Tag)
	{
		return Tag.IsValid() && UCataclysmDebuffs::TagsOnActor(Target).HasTagExact(Tag);
	}

	FGameplayTagContainer Melee()
	{
		FGameplayTagContainer Tags;
		Tags.AddTag(FGameplayTag::RequestGameplayTag(
			FName(UCataclysmDamageCalculation::MeleeTagName), /*ErrorIfNotFound=*/false));
		return Tags;
	}

	/** Points in one node, or none at all when `Points` is zero. */
	void Take(FRealCharacter& Player, const TCHAR* Node, int32 Points)
	{
		FCataclysmPassiveAllocation Allocation;
		if (Points > 0)
		{
			Allocation.Add(FName(Node), Points);
		}
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	}

	/** The attack damage increases a melee blow on this target sees, as a fraction. */
	float AttackAgainst(const FRealCharacter& Player, const AActor* Target)
	{
		return Player.AbilitySystem->AttackDamageIncreasesForSkill(
			Melee(), -1.0f, -1.0f, -1.0f, false, Target);
	}

	/**
	 * The sum of increases a stat holds with no condition judged, in percent.
	 * A conditioned row is refused by the default state, so this is what the
	 * node's own row stands beside when its condition holds.
	 */
	float UnconditionedIncreases(const FRealCharacter& Player, const TCHAR* Stat,
								 const FGameplayTagContainer& Tags)
	{
		const FCataclysmStatInputs* Inputs =
			Player.AbilitySystem->GetStatInputs(FName(Stat));
		return Inputs
			? UCataclysmStatPipeline::Evaluate(Inputs->Base, Inputs->Modifiers, Tags)
				  .SumOfIncreases
			: 0.0f;
	}

	/** A real player of a class, or false with the reason. */
	bool Ready(FAutomationTestBase& Test, const FRealCharacter& Player)
	{
		if (!Test.TestTrue(TEXT("a possessed player with an effect table"),
						   Player.IsComplete()))
		{
			Test.AddError(TEXT("If the effect table is what is missing, run  python "
							   "tools/run_editor_python.py "
							   "tools/generate_datatable_assets.py"));
			return false;
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveRunThemRaggedOnARealCharacterTest,
	"Cataclysm.TargetRows.RunThemRaggedRaisesARealRavagersAttackDamageOnlyAgainstACrippledEnemy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ravager_basic_c_a2` Run Them Ragged: "+2% increased Attack Damage per point
 *  against Crippled enemies." Eight points, so 16%. */
bool FCataclysmPassiveRunThemRaggedOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmTargetRowTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!Ready(*this, Player))
	{
		return false;
	}
	const FVector Here = Player.Character->GetActorLocation();
	ACataclysmEnemyCharacter* Crippled = Creature(World, Here + FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Clean = Creature(World, Here + FVector(0.0f, 2.0f * M, 0.0f));
	if (!TestNotNull(TEXT("a target to cripple"), Crippled)
		|| !TestNotNull(TEXT("and one to leave alone"), Clean))
	{
		return false;
	}

	const FGameplayTag Cripple = UCataclysmDebuffs::CrippleTag();
	if (!TestTrue(TEXT("the player crippled the first"),
				  Afflict(Player.Character, Crippled, TEXT("Cripple")))
		|| !TestTrue(TEXT("which carries it"), Carries(Crippled, Cripple))
		|| !TestFalse(TEXT("and the other does not"), Carries(Clean, Cripple)))
	{
		return false;
	}

	TestEqual(TEXT("with no points, a Crippled target is worth no more"),
			  AttackAgainst(Player, Crippled) - AttackAgainst(Player, Clean), 0.0f,
			  0.0001f);

	Take(Player, TEXT("Ravager_basic_c_a2"), 8);
	TestEqual(TEXT("with eight points, a blow on the Crippled target sees 16% more "
				   "increased attack damage than one on the clean target"),
			  AttackAgainst(Player, Crippled) - AttackAgainst(Player, Clean), 0.16f,
			  0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveNothingLeftInThemOnARealCharacterTest,
	"Cataclysm.TargetRows.NothingLeftInThemPaysOnlyAgainstAnEnemyBothCrippledAndWeakened",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_basic_c_c1` Nothing Left In Them: "+2% increased Attack Damage per
 * point against enemies that are both Crippled and Weakened." Six points, 12%.
 *
 * THE TWO TARGETS CARRYING ONE AILMENT EACH ARE THE POINT: a row written as
 * either ailment, not both, pays on one of them.
 */
bool FCataclysmPassiveNothingLeftInThemOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmTargetRowTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!Ready(*this, Player))
	{
		return false;
	}
	const FVector Here = Player.Character->GetActorLocation();
	ACataclysmEnemyCharacter* Both = Creature(World, Here + FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* OnlyCrippled = Creature(World, Here + FVector(0.0f, 2.0f * M, 0.0f));
	ACataclysmEnemyCharacter* OnlyWeakened = Creature(World, Here + FVector(-2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Neither = Creature(World, Here + FVector(0.0f, -2.0f * M, 0.0f));
	for (ACataclysmEnemyCharacter* Who : {Both, OnlyCrippled, OnlyWeakened, Neither})
	{
		if (!TestNotNull(TEXT("every target spawned"), Who))
		{
			return false;
		}
	}

	const FGameplayTag Cripple = UCataclysmDebuffs::CrippleTag();
	const FGameplayTag Weaken = UCataclysmDebuffs::WeakenTag();
	if (!TestTrue(TEXT("the first is Crippled"), Afflict(Player.Character, Both, TEXT("Cripple")))
		|| !TestTrue(TEXT("and Weakened"), Afflict(Player.Character, Both, TEXT("Weaken")))
		|| !TestTrue(TEXT("the second only Crippled"),
					 Afflict(Player.Character, OnlyCrippled, TEXT("Cripple")))
		|| !TestTrue(TEXT("the third only Weakened"),
					 Afflict(Player.Character, OnlyWeakened, TEXT("Weaken"))))
	{
		return false;
	}
	if (!TestTrue(TEXT("the first carries both"),
				  Carries(Both, Cripple) && Carries(Both, Weaken))
		|| !TestTrue(TEXT("the second carries only Cripple"),
					 Carries(OnlyCrippled, Cripple) && !Carries(OnlyCrippled, Weaken))
		|| !TestTrue(TEXT("the third carries only Weaken"),
					 Carries(OnlyWeakened, Weaken) && !Carries(OnlyWeakened, Cripple))
		|| !TestTrue(TEXT("the fourth carries neither"),
					 !Carries(Neither, Cripple) && !Carries(Neither, Weaken)))
	{
		return false;
	}

	Take(Player, TEXT("Ravager_basic_c_c1"), 6);
	const float Base = AttackAgainst(Player, Neither);
	TestEqual(TEXT("against a target both Crippled and Weakened: 12% more"),
			  AttackAgainst(Player, Both) - Base, 0.12f, 0.0001f);
	TestEqual(TEXT("against one only Crippled: nothing"),
			  AttackAgainst(Player, OnlyCrippled) - Base, 0.0f, 0.0001f);
	TestEqual(TEXT("against one only Weakened: nothing"),
			  AttackAgainst(Player, OnlyWeakened) - Base, 0.0f, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveCorneredQuarryOnARealCharacterTest,
	"Cataclysm.TargetRows.CorneredQuarryPaysOnlyAgainstAnEnemyBelowThirtyFivePercentHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_basic_d_a2` Cornered Quarry: "+2% increased Attack Damage per point
 * against enemies below 35% health." Six points, 12%.
 *
 * A TARGET EXACTLY AT 35% IS THE BOUNDARY, and "below" leaves it out. Its share
 * is asserted before it is struck, so the boundary is really reached.
 */
bool FCataclysmPassiveCorneredQuarryOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmTargetRowTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!Ready(*this, Player))
	{
		return false;
	}
	const FVector Here = Player.Character->GetActorLocation();
	ACataclysmEnemyCharacter* Wounded =
		Creature(World, Here + FVector(2.0f * M, 0.0f, 0.0f), 0.30f);
	ACataclysmEnemyCharacter* OnTheLine =
		Creature(World, Here + FVector(0.0f, 2.0f * M, 0.0f), 0.35f);
	ACataclysmEnemyCharacter* Healthy =
		Creature(World, Here + FVector(-2.0f * M, 0.0f, 0.0f), 0.40f);
	if (!TestNotNull(TEXT("a wounded target"), Wounded)
		|| !TestNotNull(TEXT("one on the line"), OnTheLine)
		|| !TestNotNull(TEXT("and a healthier one"), Healthy)
		|| !TestEqual(TEXT("the wounded one holds 30%"), ShareOf(Wounded), 30.0f, 0.01f)
		|| !TestEqual(TEXT("the one on the line holds 35%"), ShareOf(OnTheLine), 35.0f, 0.01f)
		|| !TestEqual(TEXT("the healthier one holds 40%"), ShareOf(Healthy), 40.0f, 0.01f))
	{
		return false;
	}

	Take(Player, TEXT("Ravager_basic_d_a2"), 6);
	const float Base = AttackAgainst(Player, Healthy);
	TestEqual(TEXT("against a target at 30%: 12% more"),
			  AttackAgainst(Player, Wounded) - Base, 0.12f, 0.0001f);
	TestEqual(TEXT("against one at exactly 35%: nothing, since it is not below"),
			  AttackAgainst(Player, OnTheLine) - Base, 0.0f, 0.0001f);

	Take(Player, TEXT("Ravager_basic_d_a2"), 0);
	TestEqual(TEXT("and with the points given back, the wounded target is worth no more"),
			  AttackAgainst(Player, Wounded) - AttackAgainst(Player, Healthy), 0.0f,
			  0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveWearingThemDownOnARealCharacterTest,
	"Cataclysm.TargetRows.WearingThemDownRaisesARealRavagersDamageReductionOnlyAgainstAWeakenedAttacker",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_basic_c_b2` Wearing Them Down: "+1% Damage Reduction per point
 * against enemies you have Weakened." Eight points, eight. "+2% increased" until
 * the Ravager tree rework of 2026-11-24.
 *
 * THE RAVAGER IS THE DEFENDER HERE. The attacker's debuffs reach the reading
 * through the blow `BlowContextFor` builds from them, as every hit's is. The
 * ruling in `CataclysmVitalAttributeSet.cpp` reads "enemies you have Weakened"
 * as an enemy carrying Weaken, so the player applies it and it is not asked who
 * did.
 */
bool FCataclysmPassiveWearingThemDownOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmTargetRowTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!Ready(*this, Player))
	{
		return false;
	}
	const FVector Here = Player.Character->GetActorLocation();
	ACataclysmEnemyCharacter* Weakened = Creature(World, Here + FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Plain = Creature(World, Here + FVector(0.0f, 2.0f * M, 0.0f));
	const FGameplayTag Weaken = UCataclysmDebuffs::WeakenTag();
	if (!TestNotNull(TEXT("an attacker to weaken"), Weakened)
		|| !TestNotNull(TEXT("and one to leave alone"), Plain)
		|| !TestTrue(TEXT("the player weakened the first"),
					 Afflict(Player.Character, Weakened, TEXT("Weaken")))
		|| !TestTrue(TEXT("which carries it"), Carries(Weakened, Weaken))
		|| !TestFalse(TEXT("and the other does not"), Carries(Plain, Weaken)))
	{
		return false;
	}

	const FName Reduction(TEXT("damage_reduction"));
	const auto ReductionAgainst = [&](AActor* Attacker)
	{
		FCataclysmIncomingHit Hit;
		Hit.bIsMelee = true;
		Hit.AttackerDebuffs = UCataclysmDebuffs::TagsOnActor(Attacker);
		return Player.AbilitySystem->StatForSkill(
			Reduction, FGameplayTagContainer(),
			Player.AbilitySystem->GetNumericAttribute(
				UCataclysmCombatAttributeSet::GetDamageReductionAttribute()),
			-1.0f, UCataclysmDamageCalculation::BlowContextFor(Hit));
	};

	Take(Player, TEXT("Ravager_basic_c_b2"), 8);
	const float AgainstPlain = ReductionAgainst(Plain);
	if (!TestTrue(TEXT("the Ravager has damage reduction to raise"), AgainstPlain > 0.0f))
	{
		return false;
	}
	// FLAT POINTS SINCE THE RAVAGER TREE REWORK OF 2026-11-24, "+1% Damage
	// Reduction per point", the owner's ruling that such nodes give points: eight
	// points add eight, times whatever increases the line already carries.
	const float Others = UnconditionedIncreases(Player, TEXT("damage_reduction"),
												FGameplayTagContainer());
	TestEqual(TEXT("against a Weakened attacker, damage reduction carries eight points "
				   "more than against a plain one"),
			  ReductionAgainst(Weakened) - AgainstPlain,
			  8.0f * (1.0f + Others / 100.0f), 0.0001f);

	Take(Player, TEXT("Ravager_basic_c_b2"), 0);
	TestEqual(TEXT("and with the points given back, the two attackers are alike"),
			  ReductionAgainst(Weakened), ReductionAgainst(Plain), 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveBrokenWillOnARealCharacterTest,
	"Cataclysm.TargetRows.BrokenWillRaisesARealRitualistsSpellDamageOnlyAgainstAnEnemyBelowHalfHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_basic_a_stem1` Broken Will: "+2% increased Spell Damage per point
 * against enemies below half health." Six points, 12%. Read through
 * `SpellDamageOf`, which every spell's hit asks with its target.
 */
bool FCataclysmPassiveBrokenWillOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmTargetRowTest;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRitualist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!Ready(*this, Player))
	{
		return false;
	}
	const FVector Here = Player.Character->GetActorLocation();
	ACataclysmEnemyCharacter* Wounded =
		Creature(World, Here + FVector(2.0f * M, 0.0f, 0.0f), 0.40f);
	ACataclysmEnemyCharacter* Healthy =
		Creature(World, Here + FVector(0.0f, 2.0f * M, 0.0f), 0.60f);
	if (!TestNotNull(TEXT("a wounded target"), Wounded)
		|| !TestNotNull(TEXT("and a healthier one"), Healthy)
		|| !TestEqual(TEXT("the wounded one holds 40%"), ShareOf(Wounded), 40.0f, 0.01f)
		|| !TestEqual(TEXT("the healthier one holds 60%"), ShareOf(Healthy), 60.0f, 0.01f))
	{
		return false;
	}

	const auto SpellOn = [&Player](const AActor* Target)
	{
		return UCataclysmSkillEffects::SpellDamageOf(
			Player.AbilitySystem, FGameplayTagContainer(), -1.0f, -1.0f, false, Target);
	};

	Take(Player, TEXT("Ritualist_basic_a_stem1"), 6);
	const float OnHealthy = SpellOn(Healthy);
	if (!TestTrue(TEXT("the Ritualist has spell damage to raise"), OnHealthy > 0.0f))
	{
		return false;
	}
	const float Others = UnconditionedIncreases(Player, TEXT("spell_damage"),
												FGameplayTagContainer());
	TestEqual(TEXT("against a target below half health, spell damage carries 12% "
				   "more increased"),
			  SpellOn(Wounded) / OnHealthy,
			  (1.0f + (Others + 12.0f) / 100.0f) / (1.0f + Others / 100.0f), 0.0001f);

	Take(Player, TEXT("Ritualist_basic_a_stem1"), 0);
	TestEqual(TEXT("and with the points given back, the two targets are alike"),
			  SpellOn(Wounded), SpellOn(Healthy), 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// The nine Demonic options built engine first, from their rows. Issue #1515.
// ---------------------------------------------------------------------------

namespace CataclysmDemonicRowsTest
{
	using namespace CataclysmPassiveTest;

	/** A stat an option's row carries, named by the constant the engine reads
	 *  it through, and the figure the option's sentence states. */
	struct FStatFigure
	{
		const TCHAR* Stat;
		float Value;
	};

	/**
	 * Fill one class's tree to a capstone's threshold, skipping the capstone.
	 * `FillTreeToOpen` above does this for the Masochist's tree and
	 * `FillRitualistTreeToOpen` for the Ritualist's; this one names the tree,
	 * because the Ravager's options need it too.
	 */
	int32 FillClassTreeToOpen(const UDataTable* NodeTable, const TCHAR* Tree,
							  const FName& Capstone,
							  FCataclysmPassiveAllocation& Allocation,
							  int32& OutFilled)
	{
		OutFilled = 0;
		if (!NodeTable)
		{
			return 0;
		}

		int32 Threshold = 0;
		for (const TPair<FName, uint8*>& Pair : NodeTable->GetRowMap())
		{
			if (Pair.Key == Capstone)
			{
				Threshold = reinterpret_cast<const FCataclysmPassiveNodeRow*>(
					Pair.Value)->Threshold;
			}
		}
		if (Threshold <= 0)
		{
			return 0;
		}

		for (const TPair<FName, uint8*>& Pair : NodeTable->GetRowMap())
		{
			if (OutFilled >= Threshold)
			{
				break;
			}
			const auto* Row =
				reinterpret_cast<const FCataclysmPassiveNodeRow*>(Pair.Value);
			if (Row->Tree != Tree || Pair.Key == Capstone || Row->MaxPoints <= 0)
			{
				continue;
			}
			const int32 Take = FMath::Min(Row->MaxPoints, Threshold - OutFilled);
			Allocation.Add(Pair.Key, Take);
			OutFilled += Take;
		}
		return Threshold;
	}

	/**
	 * THE TEST EACH OF THE NINE RUNS, with its own node, option and figures.
	 *
	 * On a real player of the class, spending real points: the option's rows
	 * are exactly the stats named, each flat and of the figure its sentence
	 * states. Each stat, read through the constant the engine reads it by, is
	 * nothing before the points are spent; for a capstone it is still nothing
	 * with the points spent and no option chosen; and it is the figure once
	 * the option is chosen, or once a keystone's point is spent.
	 *
	 * SO A ROW THAT IS MISSING, MISSPELT OR OF THE WRONG FIGURE FAILS HERE,
	 * which the engine tests, granting each stat by hand, cannot see.
	 *
	 * Option 0 is a keystone: the node's own rows, one point, no choice.
	 *
	 * `OtherRows` IS HOW MANY MORE ROWS THE OPTION CARRIES THAT ARE NOT FLAT
	 * FIGURES, which another test reads. Nought for eight of the nine; two for
	 * Nowhere to Run since the Ravager tree rework of 2026-11-24, whose damage
	 * clause is a "more" row scaled by the enemies held, read in that test.
	 */
	bool WearsTheRows(FAutomationTestBase& Test, const TCHAR* ClassName,
					  const FName& Node, int32 Option,
					  const TArray<FStatFigure>& Figures, int32 OtherRows = 0)
	{
		FScopedPlayerClass AsClass(ClassName);
		if (!Test.TestTrue(TEXT("the class console variable exists"),
						   AsClass.IsUsable()))
		{
			return false;
		}

		UWorld* World = MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };

		ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
		ACataclysmPlayerState* State = Character
			? Character->GetPlayerState<ACataclysmPlayerState>() : nullptr;
		UCataclysmEquipmentComponent* Equipment =
			Character ? Character->GetEquipment() : nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem =
			State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
		const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
		const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
		if (!State || !Equipment || !AbilitySystem
			|| !Test.TestNotNull(TEXT("the effect table loads"), EffectTable)
			|| !Test.TestNotNull(TEXT("the node table loads"), NodeTable))
		{
			Test.AddError(TEXT("A possessed player with both passive tables was "
							   "not built. If a table is missing, run  python "
							   "tools/run_editor_python.py "
							   "tools/generate_datatable_assets.py"));
			return false;
		}

		const TArray<const FCataclysmPassiveEffectRow*> Rows =
			CataclysmDamagedByYouRowTest::RowsOf(EffectTable, Node, Option);
		if (!Test.TestEqual(*FString::Printf(TEXT("%s option %d carries %d rows"),
											 *Node.ToString(), Option,
											 Figures.Num() + OtherRows),
							Rows.Num(), Figures.Num() + OtherRows))
		{
			Test.AddError(TEXT("The option's rows are missing from the data, so "
							   "it grants nothing in play. Author them in the "
							   "Passive Effects sheet of "
							   "docs/All_Things_Cataclysm.xlsx and regenerate."));
			return false;
		}
		for (const FStatFigure& Figure : Figures)
		{
			const FCataclysmPassiveEffectRow* const* Found = Rows.FindByPredicate(
				[&Figure](const FCataclysmPassiveEffectRow* Row)
				{
					return Row->Stat == Figure.Stat;
				});
			if (!Test.TestNotNull(*FString::Printf(
									  TEXT("a row grants %s, the stat the engine reads"),
									  Figure.Stat),
								  Found))
			{
				return false;
			}
			Test.TestEqual(*FString::Printf(TEXT("%s is stated flat"), Figure.Stat),
						   (*Found)->ValueKind, FString(TEXT("flat")));
			Test.TestEqual(*FString::Printf(TEXT("%s is %g, the figure its sentence states"),
											Figure.Stat, Figure.Value),
						   (*Found)->ValuePerPoint, Figure.Value, 0.001f);
		}

		const FGameplayTagContainer NoTags;
		const auto Read = [AbilitySystem, &NoTags](const FStatFigure& Figure)
		{
			return AbilitySystem->StatForSkill(FName(Figure.Stat), NoTags, 0.0f);
		};

		for (const FStatFigure& Figure : Figures)
		{
			Test.TestEqual(*FString::Printf(TEXT("with nothing spent, %s is nothing"),
											Figure.Stat),
						   Read(Figure), 0.0f, 0.001f);
		}

		FCataclysmPassiveAllocation Allocation;
		if (Option > 0)
		{
			int32 Filled = 0;
			const int32 Threshold = FillClassTreeToOpen(
				NodeTable, ClassName, Node, Allocation, Filled);
			if (!Test.TestTrue(TEXT("the capstone states a threshold"), Threshold > 0)
				|| !Test.TestEqual(*FString::Printf(
									   TEXT("the tree can hold the %d points it opens at"),
									   Threshold),
								   Filled, Threshold))
			{
				return false;
			}
		}
		Allocation.Add(Node, 1);
		State->SetPassiveAllocation(Allocation, TArray<FName>());
		Equipment->RefreshAttributes(AbilitySystem);

		if (Option > 0)
		{
			// THE CONTROL: the points in the capstone alone must not grant an
			// option's rows.
			for (const FStatFigure& Figure : Figures)
			{
				Test.TestEqual(*FString::Printf(
								   TEXT("with the points spent and no option chosen, %s is nothing"),
								   Figure.Stat),
							   Read(Figure), 0.0f, 0.001f);
			}

			FString Refusal;
			if (!Test.TestTrue(TEXT("the option can be chosen"),
							   State->ChoosePassiveOption(Node, Option, Refusal)))
			{
				Test.AddError(FString::Printf(TEXT("Refused: %s"), *Refusal));
				return false;
			}
			Equipment->RefreshAttributes(AbilitySystem);
		}

		for (const FStatFigure& Figure : Figures)
		{
			Test.TestEqual(*FString::Printf(TEXT("held, %s reads %g"),
											Figure.Stat, Figure.Value),
						   Read(Figure), Figure.Value, 0.001f);
		}
		return true;
	}
}

// ---------------------------------------------------------------------------
// How far away a player's attacker stood, through a real hit. The two rows that
// read it, each at two placements. Issue #1755.
//
// THE DISTANCE IS MEASURED IN `CataclysmVitalAttributeSet.cpp` WHEN A HIT
// ARRIVES, from the thing that struck to the defender. A player's vital
// attribute set lives on its player state, not on its body, so the defender
// has to be the ability system's AVATAR for the distance to be the player's.
//
// TWO PLACEMENTS EACH, CHOSEN SO THE TWO POSSIBLE MEASUREMENTS DISAGREE. The
// player stands away from the world's origin, and one attacker stands near the
// player but far from the origin, the other at the origin but far from the
// player. A distance measured to anything that stays at the origin answers
// each placement the wrong way round, where one placement alone could agree by
// chance.
//
// THE WHOLE HIT, NOT THE LOOKUP. `ApplyHit` from a creature, the damage the
// player received read off the result, with no critical strike. A Ritualist has
// no evasion or block line, so every hit lands and each is deterministic.
// ---------------------------------------------------------------------------

namespace CataclysmDefenderDistanceTest
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using namespace CataclysmKeystoneRowTest;

	/** Stand the player here, at its own height. */
	void StandAt(const FRealCharacter& Player, float MetresAlongX)
	{
		FVector Where = Player.Character->GetActorLocation();
		Where.X = MetresAlongX * M;
		Where.Y = 0.0f;
		Player.Character->SetActorLocation(Where);
	}

	/** A creature striking for 10, standing at this many metres along x. */
	ACataclysmEnemyCharacter* AttackerAt(UWorld* World, const FRealCharacter& Player,
										 float MetresAlongX)
	{
		FVector Where = Player.Character->GetActorLocation();
		Where.X = MetresAlongX * M;
		Where.Y = 0.0f;
		ACataclysmEnemyCharacter* Made = SpawnHostile(World, Where);
		if (Made)
		{
			Made->SetAttackDamage(10.0f);
		}
		return Made;
	}

	/** Everything one hit took from the player, with the player made whole first. */
	float Received(const FRealCharacter& Player, AActor* Attacker)
	{
		using Vital = UCataclysmVitalAttributeSet;
		UCataclysmAbilitySystemComponent* System = Player.AbilitySystem;
		System->SetNumericAttributeBase(Vital::GetHealthAttribute(),
			System->GetNumericAttribute(Vital::GetMaxHealthAttribute()));
		System->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(),
			System->GetNumericAttribute(Vital::GetMaxEnergyShieldAttribute()));

		FCataclysmHitDelivery Delivery;
		Delivery.bCannotCriticallyStrike = true;
		FCataclysmDamageResult Resolved;
		UCataclysmSkillEffects::ApplyHit(Attacker, Player.Character, 100.0f,
										 FGameplayTagContainer(), Delivery, &Resolved);
		return Resolved.DealtToHealth + Resolved.AbsorbedByShield
			+ Resolved.AbsorbedByMana;
	}

	bool Ready(FAutomationTestBase& Test, const FRealCharacter& Player)
	{
		if (!Test.TestTrue(TEXT("a possessed Ritualist with an effect table"),
						   Player.IsComplete()))
		{
			Test.AddError(TEXT("If the effect table is what is missing, run  python "
							   "tools/run_editor_python.py "
							   "tools/generate_datatable_assets.py"));
			return false;
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStandingApartDistanceTest,
	"Cataclysm.DefenderBody.StandingApartSoftensAHitFromAnAttackerMoreThanSixMetresFromTheRitualist",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_capstone_100` option 3, Standing Apart: "You take 25% less damage
 * from enemies more than 6 metres away from you." The tree filled to the
 * capstone's 100 points, and each hit with the option chosen compared with the
 * same hit and no option chosen, so only the option's row differs.
 *
 * A: the Ritualist 20 metres from the origin, struck from 4 metres away (24
 *    from the origin). Not beyond 6, so no softening: 1.00.
 * B: the Ritualist 8 metres from the origin, struck from the origin itself,
 *    8 metres away. Beyond 6, so 0.75.
 */
bool FCataclysmStandingApartDistanceTest::RunTest(const FString&)
{
	using namespace CataclysmDefenderDistanceTest;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRitualist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!Ready(*this, Player) || !TestNotNull(TEXT("the node table loads"), NodeTable))
	{
		return false;
	}

	const FName Capstone(TEXT("Ritualist_capstone_100"));
	FCataclysmPassiveAllocation Unchosen;
	int32 Filled = 0;
	const int32 Threshold = CataclysmDemonicRowsTest::FillClassTreeToOpen(
		NodeTable, TEXT("Ritualist"), Capstone, Unchosen, Filled);
	if (!TestTrue(TEXT("the capstone states a threshold"), Threshold > 0)
		|| !TestEqual(TEXT("and the tree holds it"), Filled, Threshold))
	{
		return false;
	}
	Unchosen.Add(Capstone, 1);
	FCataclysmPassiveAllocation Chosen = Unchosen;
	Chosen.SetChosenOption(Capstone, 3);

	const auto Ratio = [&](AActor* Attacker)
	{
		Player.State->SetPassiveAllocation(Unchosen, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
		const float Without = Received(Player, Attacker);
		Player.State->SetPassiveAllocation(Chosen, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
		const float With = Received(Player, Attacker);
		return Without > 0.0f ? With / Without : -1.0f;
	};

	StandAt(Player, 20.0f);
	ACataclysmEnemyCharacter* Near = AttackerAt(World, Player, 24.0f);
	if (!TestNotNull(TEXT("an attacker 4 metres from the Ritualist"), Near)
		|| !TestEqual(TEXT("which really is 4 metres from its body"),
					  UCataclysmTargeting::MetresBetween(Near, Player.Character), 4.0f,
					  0.01f))
	{
		return false;
	}
	TestEqual(TEXT("A: struck from 4 metres, 24 from the origin: not softened"),
			  Ratio(Near), 1.0f, 0.001f);
	Near->Destroy();

	StandAt(Player, 8.0f);
	ACataclysmEnemyCharacter* Far = AttackerAt(World, Player, 0.0f);
	if (!TestNotNull(TEXT("an attacker at the origin"), Far)
		|| !TestEqual(TEXT("which really is 8 metres from the Ritualist's body"),
					  UCataclysmTargeting::MetresBetween(Far, Player.Character), 8.0f,
					  0.01f))
	{
		return false;
	}
	TestEqual(TEXT("B: struck from 8 metres, at the origin: 25% less"), Ratio(Far),
			  0.75f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNearbyEnemiesDistanceTest,
	"Cataclysm.DefenderBody.NearbyEnemiesDealLessOnlyFromWithinFiveMetresOfThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The enchantment "Nearby enemies deal 10%-30% less damage to you, from within 5
 * metres", worn on a helm at a roll of 1, so 30%. Each hit wearing it compared
 * with the same hit wearing a helm whose enchantment does nothing.
 *
 * A: the player 20 metres from the origin, struck from 3 metres away (23 from
 *    the origin). Within 5, so 0.70.
 * B: the player 8 metres from the origin, struck from the origin, 8 metres
 *    away. Not within 5, so 1.00.
 */
bool FCataclysmNearbyEnemiesDistanceTest::RunTest(const FString&)
{
	using namespace CataclysmDefenderDistanceTest;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRitualist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!Ready(*this, Player))
	{
		return false;
	}

	const auto Helm = [](const TCHAR* Positive)
	{
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Head_Helm"));
		FCataclysmRolledEnchantment Rolled;
		Rolled.Positive = FName(Positive);
		Rolled.Negative = FName(TEXT("Negative_Can_t_use_a_basic_attack"));
		Rolled.PositiveRoll = 1.0f;
		Item.Enchantments.Add(Rolled);
		Item.EnchantmentCount = 1;
		return Item;
	};
	const FCataclysmItem Nearby =
		Helm(TEXT("Positive_Nearby_enemies_deal_10_30_less_damage_to_you"));
	const FCataclysmItem Plain = Helm(TEXT("Positive_Ultimate_has_1_3_additional_charges"));

	const auto Wear = [&](const FCataclysmItem& Item)
	{
		FCataclysmItem Removed;
		FCataclysmItem AlsoRemoved;
		ECataclysmGearSlot Slot = ECataclysmGearSlot::Count;
		const ECataclysmEquipResult Result =
			Player.Equipment->Equip(Item, Removed, AlsoRemoved, Slot);
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
		return Result == ECataclysmEquipResult::Equipped
			|| Result == ECataclysmEquipResult::Swapped;
	};

	const auto Ratio = [&](AActor* Attacker)
	{
		if (!Wear(Plain))
		{
			return -1.0f;
		}
		const float Without = Received(Player, Attacker);
		if (!Wear(Nearby))
		{
			return -1.0f;
		}
		const float With = Received(Player, Attacker);
		return Without > 0.0f ? With / Without : -1.0f;
	};

	const float Less = UCataclysmItemValues::EnchantmentValue(-10.0f, -30.0f, 1.0f);
	if (!TestEqual(TEXT("a roll of 1 is the 30% end"), Less, -30.0f, 0.001f))
	{
		return false;
	}

	StandAt(Player, 20.0f);
	ACataclysmEnemyCharacter* Near = AttackerAt(World, Player, 23.0f);
	if (!TestNotNull(TEXT("an attacker 3 metres from the player"), Near)
		|| !TestEqual(TEXT("which really is 3 metres from its body"),
					  UCataclysmTargeting::MetresBetween(Near, Player.Character), 3.0f,
					  0.01f))
	{
		return false;
	}
	TestEqual(TEXT("A: struck from 3 metres, 23 from the origin: 30% less"),
			  Ratio(Near), 0.70f, 0.001f);
	Near->Destroy();

	StandAt(Player, 8.0f);
	ACataclysmEnemyCharacter* Far = AttackerAt(World, Player, 0.0f);
	if (!TestNotNull(TEXT("an attacker at the origin"), Far)
		|| !TestEqual(TEXT("which really is 8 metres from the player's body"),
					  UCataclysmTargeting::MetresBetween(Far, Player.Character), 8.0f,
					  0.01f))
	{
		return false;
	}
	TestEqual(TEXT("B: struck from 8 metres, at the origin: not reduced"), Ratio(Far),
			  1.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOwnTypeOnAPlayerTest,
	"Cataclysm.DefenderBody.AHitOfAPlayersOwnDamageTypeOpensNoForeignWindow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The foreign-damage window, which Cataclysmic Resonance (`Masochist_basic_
 * spine_003`) reads, on a real player. The window opens on a hit of a Cataclysm
 * type the character does not wield, and the character's own type is read off
 * its weapon slots -- which are on the character, not on the player state the
 * vital set lives on.
 *
 * `Cataclysm.ConditionalDamage.DamageOfTheCharactersOwnTypeOpensNoWindow` makes
 * the same check on an actor that owns its own ability system, which is why it
 * passed while a player read no type at all.
 */
bool FCataclysmOwnTypeOnAPlayerTest::RunTest(const FString&)
{
	using namespace CataclysmDefenderDistanceTest;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRitualist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!Ready(*this, Player))
	{
		return false;
	}
	UCataclysmWeaponSlotsComponent* Slots =
		Player.Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
	if (!TestNotNull(TEXT("the player character carries weapon slots"), Slots))
	{
		return false;
	}
	Slots->SetDamageType(TEXT("Demonic"));
	if (!TestEqual(TEXT("and wields Demonic damage"),
				   UCataclysmWeaponSlotsComponent::DamageTypeOf(Player.Character),
				   FString(TEXT("Demonic"))))
	{
		return false;
	}

	StandAt(Player, 20.0f);
	ACataclysmEnemyCharacter* Kin = AttackerAt(World, Player, 22.0f);
	ACataclysmEnemyCharacter* Stranger = AttackerAt(World, Player, 18.0f);
	if (!TestNotNull(TEXT("a Demonic attacker"), Kin)
		|| !TestNotNull(TEXT("and a War one"), Stranger))
	{
		return false;
	}
	Kin->DamageType = FName(TEXT("Demonic"));
	Stranger->DamageType = FName(TEXT("War"));

	TestTrue(TEXT("the Demonic hit landed"), Received(Player, Kin) > 0.0f);
	TestEqual(TEXT("a Demonic hit on a Demonic player opens no window"),
			  Player.AbilitySystem->SecondsSinceForeignDamageTaken(), -1.0f, 0.001f);

	TestTrue(TEXT("the War hit landed"), Received(Player, Stranger) > 0.0f);
	TestEqual(TEXT("and a War hit on the same player opens it, now"),
			  Player.AbilitySystem->SecondsSinceForeignDamageTaken(), 0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTormentAroundAPlayerTest,
	"Cataclysm.DefenderBody.ADebuffTickOnAPlayerSpreadsToEnemiesNearThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Contagious Torment (`Masochist_basic_fl_b0`) on a real player: "When a debuff
 * on you deals damage, enemies within 6 metres ... receive a random debuff you
 * carry." Searched for around the defender, which for a player is the character
 * and not the player state at the world's origin.
 *
 * THE CHANCE IS GIVEN AS 100, NOT THE ROW'S 5% A POINT (1% until the tree
 * rework of 2026-11-24), for the reason
 * `Cataclysm.Contagion.ARealDamageOverTimeTickSpreadsWithoutAnybodyCallingIt`
 * gives: nothing passes a pinned roll through a real tick. What is under test
 * is where the search is made. TWO BYSTANDERS SAY WHERE: one 2 metres from the
 * player, 22 from the origin, must catch it; one at the origin, 20 metres from
 * the player, must not.
 */
bool FCataclysmTormentAroundAPlayerTest::RunTest(const FString&)
{
	using namespace CataclysmDefenderDistanceTest;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRitualist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!Ready(*this, Player))
	{
		return false;
	}

	FCataclysmStatModifier Chance;
	Chance.Bucket = ECataclysmStatBucket::Flat;
	Chance.Source = ECataclysmModifierSource::PassiveKeystone;
	Chance.Value = 100.0f;
	TMap<FName, FCataclysmStatInputs> Inputs;
	Inputs.FindOrAdd(FName(UCataclysmContagion::TormentChanceStat)).Modifiers = {Chance};
	Player.AbilitySystem->SetStatInputs(MoveTemp(Inputs));

	const FGameplayTag Bleed = FGameplayTag::RequestGameplayTag(
		FName(TEXT("Keyword.DoT.Bleed")), /*ErrorIfNotFound=*/false);
	if (!TestTrue(TEXT("the bleed tag exists"), Bleed.IsValid())
		|| !TestTrue(TEXT("the player is bleeding"),
					 UCataclysmSkillEffects::ApplyTagForDuration(
						 Player.Character, Player.Character, Bleed, 30.0f)))
	{
		return false;
	}

	StandAt(Player, 20.0f);
	ACataclysmEnemyCharacter* Beside = AttackerAt(World, Player, 22.0f);
	ACataclysmEnemyCharacter* AtOrigin = AttackerAt(World, Player, 0.0f);
	if (!TestNotNull(TEXT("an enemy 2 metres from the player"), Beside)
		|| !TestNotNull(TEXT("and one at the origin, 20 metres off"), AtOrigin))
	{
		return false;
	}
	const auto Carries = [&Bleed](AActor* Who)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Who);
		return System && System->HasMatchingGameplayTag(Bleed);
	};
	if (!TestFalse(TEXT("neither enemy is bleeding to begin with"),
				   Carries(Beside) || Carries(AtOrigin)))
	{
		return false;
	}

	FCataclysmHitDelivery AsATick;
	AsATick.bIsDamageOverTime = true;
	AsATick.bIsArea = true;

	// NO SHIELD, SO THE TICK REACHES HEALTH. Every tick but a bleed goes to
	// the energy shield first (issue #2014), a Ritualist has one, and Torment
	// spreads only on damage that reached health. Both are asserted as set-up,
	// so an absorbed tick fails here, named, and not as a spread that did not
	// happen.
	using Vital = UCataclysmVitalAttributeSet;
	Player.AbilitySystem->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(), 0.0f);
	if (!TestEqual(TEXT("set-up: the player's energy shield is empty"),
				   Player.AbilitySystem->GetNumericAttribute(
					   Vital::GetEnergyShieldAttribute()),
				   0.0f, 0.001f))
	{
		return false;
	}
	const float HealthBefore =
		Player.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute());
	UCataclysmSkillEffects::ApplyDirectDamage(Beside, Player.Character, 10.0f, AsATick);
	if (!TestTrue(TEXT("set-up: the tick took health off the player"),
				  Player.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute())
					  < HealthBefore))
	{
		return false;
	}

	TestTrue(TEXT("the enemy 2 metres from the player caught the bleed"),
			 Carries(Beside));
	TestFalse(TEXT("and the one at the origin, 20 metres off, did not"),
			  Carries(AtOrigin));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRetaliationCreditedToTheCharacterTest,
	"Cataclysm.DefenderBody.APlayersRetaliationIsDealtAndCreditedByTheCharacter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A real Masochist's retaliation kills the creature that struck it, and the
 * blow and the kill belong to the CHARACTER, not to the player state its vital
 * set lives on. Issue #1755, ruled 2026-09-25: every other blow a player deals
 * already names the character.
 *
 * READ OFF THE COMBAT EVENTS, which is what a kill counter, a quest and the
 * combat log all hear. The distance the retaliation blow reports is asserted
 * too: the Masochist stands 20 metres from the origin and the creature 2 metres
 * from the Masochist, so a blow dealt by the player state reads 22.
 */
bool FCataclysmRetaliationCreditedToTheCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmDefenderDistanceTest;

	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Masochist"), Player.Character && Player.AbilitySystem))
	{
		return false;
	}
	using Vital = UCataclysmVitalAttributeSet;
	Player.AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(),
												  1'000'000.0f);
	Player.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
												  1'000'000.0f);
	if (!TestTrue(TEXT("a Masochist retaliates against a blow of 1000"),
				  UCataclysmRetaliation::AmountFor(Player.AbilitySystem, 1000.0f) > 0.0f))
	{
		return false;
	}

	StandAt(Player, 20.0f);
	ACataclysmEnemyCharacter* Striker = AttackerAt(World, Player, 22.0f);
	if (!TestNotNull(TEXT("a creature 2 metres from the Masochist"), Striker))
	{
		return false;
	}
	Striker->SetAttackDamage(1000.0f);
	if (UAbilitySystemComponent* StrikerSystem = UCataclysmTargeting::AbilitySystemOf(Striker))
	{
		StrikerSystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), 0.01f);
	}

	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	if (!TestNotNull(TEXT("the world has combat events"), Events))
	{
		return false;
	}
	AActor* DealtBy = nullptr;
	float Distance = -1.0f;
	AActor* Killer = nullptr;
	AActor* KillingCauser = nullptr;
	const FDelegateHandle HitHandle = Events->OnHit.AddLambda(
		[&](const FCataclysmHitNotice& Notice)
		{
			if (Notice.Target == Striker)
			{
				DealtBy = Notice.DealtBy;
				Distance = Notice.DistanceMetres;
			}
		});
	const FDelegateHandle DeathHandle = Events->OnDeath.AddLambda(
		[&](const FCataclysmDeathNotice& Notice)
		{
			if (Notice.Victim == Striker)
			{
				Killer = Notice.Killer;
				KillingCauser = Notice.KillingCauser;
			}
		});
	ON_SCOPE_EXIT
	{
		Events->OnHit.Remove(HitHandle);
		Events->OnDeath.Remove(DeathHandle);
	};

	FCataclysmHitDelivery Delivery;
	Delivery.bCannotCriticallyStrike = true;
	UCataclysmSkillEffects::ApplyHit(Striker, Player.Character, 100.0f,
									 FGameplayTagContainer(), Delivery);

	if (!TestTrue(TEXT("the retaliation killed the creature"),
				  UCataclysmSkillEffects::IsDead(Striker)))
	{
		return false;
	}
	TestTrue(TEXT("the retaliation blow was dealt by the character"),
			 DealtBy == Player.Character);
	TestEqual(TEXT("and measured from the character, 2 metres"), Distance, 2.0f, 0.01f);
	TestTrue(TEXT("the kill is credited to the character"), Killer == Player.Character);
	TestTrue(TEXT("and the character is what caused it"),
			 KillingCauser == Player.Character);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDemonicRowsSharedRuinTest,
	"Cataclysm.DemonicRows.SharedRuinReachesARealRitualistFromItsRows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ritualist_capstone_100` option 2, Shared Ruin: "When a minion of yours
 *  dies, everything within 4 metres takes damage equal to 20% of that
 *  minion's maximum health." */
bool FCataclysmDemonicRowsSharedRuinTest::RunTest(const FString&)
{
	return CataclysmDemonicRowsTest::WearsTheRows(
		*this, TEXT("Ritualist"), FName(TEXT("Ritualist_capstone_100")), 2,
		{{ACataclysmMinion::DeathBlastPercentOfMaximumHealthStat, 20.0f},
		 {ACataclysmMinion::DeathBlastRadiusMetresStat, 4.0f}});
}

// ---------------------------------------------------------------------------
// The clauses a real-row test left out. Issue #1755, its fifth batch.
//
// EACH NODE BELOW ALREADY HAS A TEST THROUGH ITS REAL ROW, AND EACH OF THOSE
// SHOWS PART OF ITS SENTENCE. Unstoppable's shows the stun half and not the
// slow; Never Lets Go's reads the Cripple chance off the attribute and never
// lands a blow; Press-Ganged's and Rekindled's show a replacement and not "no
// more than once every N seconds"; Hollow Crown's shows the shield and not the
// 4% more damage. These show the rest, on a real character.
// ---------------------------------------------------------------------------

namespace CataclysmPartialClauseTest
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using namespace CataclysmKeystoneRowTest;

	bool Ready(FAutomationTestBase& Test, const FRealCharacter& Player)
	{
		if (!Test.TestTrue(TEXT("a possessed player with an effect table"),
						   Player.IsComplete()))
		{
			Test.AddError(TEXT("If the effect table is what is missing, run  python "
							   "tools/run_editor_python.py "
							   "tools/generate_datatable_assets.py"));
			return false;
		}
		return true;
	}

	/** A class's tree filled to a capstone and a point in it, no option chosen. */
	bool FillTo(FAutomationTestBase& Test, const TCHAR* Tree, const FName& Capstone,
				FCataclysmPassiveAllocation& Out)
	{
		const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
		int32 Filled = 0;
		const int32 Threshold = NodeTable
			? CataclysmDemonicRowsTest::FillClassTreeToOpen(NodeTable, Tree, Capstone,
															Out, Filled)
			: 0;
		if (!Test.TestTrue(TEXT("the capstone states a threshold"), Threshold > 0)
			|| !Test.TestEqual(TEXT("and the tree holds it"), Filled, Threshold))
		{
			return false;
		}
		Out.Add(Capstone, 1);
		return true;
	}

	void Hold(FRealCharacter& Player, const FCataclysmPassiveAllocation& Allocation)
	{
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmUnstoppableSlowClauseTest,
	"Cataclysm.PartialClauses.UnstoppableDropsARealRavagersWornSlowOnlyWithAnEnemyNear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_keystone_spine_003` Unstoppable: "You cannot be ... slowed ... while an
 * enemy is within 4 metres of you." The slow is a real one worn on a helm,
 * "You are permanently slowed by 10%-20%" at a roll of 1, so 20% less. Read off
 * the movement component, which is what the character walks at.
 */
bool FCataclysmUnstoppableSlowClauseTest::RunTest(const FString&)
{
	using namespace CataclysmPartialClauseTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!Ready(*this, Player))
	{
		return false;
	}

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(FName(TEXT("Ravager_keystone_spine_003")), 1);
	Hold(Player, Allocation);

	const auto Walk = [&Player]()
	{
		Player.Character->RefreshMovementSpeed();
		return Player.Character->GetCharacterMovement()->MaxWalkSpeed;
	};
	const float Free = Walk();
	if (!TestTrue(TEXT("the Ravager walks at a speed"), Free > 0.0f))
	{
		return false;
	}

	FCataclysmItem Helm;
	Helm.Base = FName(TEXT("Head_Helm"));
	FCataclysmRolledEnchantment Rolled;
	Rolled.Positive = FName(TEXT("Positive_Ultimate_has_1_3_additional_charges"));
	Rolled.Negative = FName(TEXT("Negative_You_are_permanently_slowed_by_10_20"));
	Rolled.NegativeRoll = 1.0f;
	Helm.Enchantments.Add(Rolled);
	Helm.EnchantmentCount = 1;
	FCataclysmItem Removed;
	FCataclysmItem AlsoRemoved;
	ECataclysmGearSlot Slot = ECataclysmGearSlot::Count;
	const ECataclysmEquipResult Result =
		Player.Equipment->Equip(Helm, Removed, AlsoRemoved, Slot);
	if (!TestTrue(TEXT("the slowing helm is worn"),
				  Result == ECataclysmEquipResult::Equipped
					  || Result == ECataclysmEquipResult::Swapped))
	{
		return false;
	}
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);

	TestEqual(TEXT("alone, the worn slow stands: 20% less"), Walk(), Free * 0.8f, 0.5f);

	SpawnHostile(World, Player.Character->GetActorLocation()
							+ FVector(10.0f * M, 0.0f, 0.0f));
	TestEqual(TEXT("an enemy ten metres off is not within four: still 20% less"),
			  Walk(), Free * 0.8f, 0.5f);

	if (!TestNotNull(TEXT("an enemy two metres off"),
					 SpawnHostile(World, Player.Character->GetActorLocation()
											 + FVector(0.0f, 2.0f * M, 0.0f))))
	{
		return false;
	}
	TestEqual(TEXT("with an enemy within four metres, the slow is dropped"), Walk(), Free,
			  0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNeverLetsGoRealHitTest,
	"Cataclysm.PartialClauses.NeverLetsGoCripplesEveryEnemyARealRavagerHitsForAtLeastFourSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_capstone_25` option 2, Never Lets Go: "Enemies you hit are Crippled
 * for 4 seconds". Real melee blows from a real Ravager, the tree filled to 25
 * and the option chosen. Two enemies, so "every" is shown by more than one roll.
 *
 * "AT LEAST" FOUR SECONDS, AND WHY NOT EXACTLY. Cripple lasts four seconds in
 * `game/Data/StatusEffects.csv` and its magnitude can only lengthen it; the
 * filled tree may hold a node that raises the magnitude, so exactly four is not
 * what this character's Cripple must last.
 */
bool FCataclysmNeverLetsGoRealHitTest::RunTest(const FString&)
{
	using namespace CataclysmPartialClauseTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	FCataclysmPassiveAllocation Allocation;
	if (!Ready(*this, Player)
		|| !FillTo(*this, TEXT("Ravager"), FName(TEXT("Ravager_capstone_25")), Allocation))
	{
		return false;
	}
	Allocation.SetChosenOption(FName(TEXT("Ravager_capstone_25")), 2);
	Hold(Player, Allocation);

	const FGameplayTag Cripple = UCataclysmDebuffs::CrippleTag();
	FGameplayTagContainer Melee;
	Melee.AddTag(FGameplayTag::RequestGameplayTag(
		FName(UCataclysmDamageCalculation::MeleeTagName), /*ErrorIfNotFound=*/false));
	FCataclysmHitDelivery Delivery;
	Delivery.bIsMelee = true;
	Delivery.bCannotCriticallyStrike = true;

	const FVector Here = Player.Character->GetActorLocation();
	for (const FVector& Offset : {FVector(2.0f * M, 0.0f, 0.0f), FVector(0.0f, 2.0f * M, 0.0f)})
	{
		ACataclysmEnemyCharacter* Enemy = SpawnHostile(World, Here + Offset);
		if (!TestNotNull(TEXT("an enemy two metres off"), Enemy))
		{
			return false;
		}
		UAbilitySystemComponent* EnemySystem = UCataclysmTargeting::AbilitySystemOf(Enemy);
		if (!TestNotNull(TEXT("with an ability system"), EnemySystem)
			|| !TestFalse(TEXT("which is not Crippled before the blow"),
						  EnemySystem->HasMatchingGameplayTag(Cripple)))
		{
			return false;
		}

		// A BLOW THAT DEALS SOMETHING, AND NOT A KILLING ONE. An ailment that does not
		// come from the skill's own row is rolled only on a blow that dealt more than
		// nought and left the target alive, the owner's rule of 2026-11-26. From
		// 2026-09-02 until then it asked a tenth of the target's maximum health (#917),
		// which is why this blow is so large: the test first hit for 100 and rolled
		// nothing. Both are set-up, asserted, so a wrong guess about the enemy's
		// armour or the Ravager's multipliers fails here and not on "Crippled it".
		const FGameplayAttribute EnemyHealth = UCataclysmVitalAttributeSet::GetHealthAttribute();
		const float MaxHealth = EnemySystem->GetNumericAttribute(
			UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
		const float HealthBefore = EnemySystem->GetNumericAttribute(EnemyHealth);
		UCataclysmSkillEffects::ApplyHit(Player.Character, Enemy, 250'000.0f, Melee, Delivery);
		const float Taken = HealthBefore - EnemySystem->GetNumericAttribute(EnemyHealth);
		if (!TestTrue(*FString::Printf(TEXT("set-up: the blow took %.0f of %.0f, more than nought"),
									   Taken, MaxHealth),
					  Taken > 0.0f)
			|| !TestTrue(TEXT("set-up: and the enemy is still alive"),
						 EnemySystem->GetNumericAttribute(EnemyHealth) > 0.0f))
		{
			return false;
		}

		TestTrue(TEXT("the Ravager's blow Crippled it"),
				 EnemySystem->HasMatchingGameplayTag(Cripple));
		float Longest = 0.0f;
		for (const float Seconds : EnemySystem->GetActiveEffectsTimeRemaining(
				 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(
					 FGameplayTagContainer(Cripple))))
		{
			Longest = FMath::Max(Longest, Seconds);
		}
		TestTrue(*FString::Printf(TEXT("for at least 4 seconds: %.2f"), Longest),
				 Longest >= 4.0f - 0.01f);
	}
	return true;
}

namespace CataclysmPartialClauseTest
{
	/**
	 * A real Ritualist holding Summon Imp and these nodes, and a way to lose an
	 * imp: summon one, take it to nothing, and say how many the skill then holds.
	 * The same steps `PressGangedReplacesAndRekindledKeepsARealRitualistsImp`
	 * takes, and a way to let an imp's time run out.
	 */
	struct FReplacer
	{
		FRealCharacter Player;
		UCataclysmSummonSkill* Skill = nullptr;

		bool Start(FAutomationTestBase& Test, UWorld* World, const TArray<FName>& Nodes)
		{
			Player = Spawn(World);
			if (!Ready(Test, Player))
			{
				return false;
			}
			FCataclysmPassiveAllocation Allocation;
			for (const FName& Node : Nodes)
			{
				Allocation.Add(Node, 1);
			}
			Hold(Player, Allocation);

			const FGameplayAbilitySpecHandle Handle =
				Player.AbilitySystem->GiveAbilityInSlot(
					UCataclysmSummonSkill::StaticClass(), ECataclysmAbilitySlot::Special,
					/*Level=*/100, Player.Character);
			FGameplayAbilitySpec* Spec = Player.AbilitySystem->FindAbilitySpecFromHandle(Handle);
			Skill = Spec ? Cast<UCataclysmSummonSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (!Test.TestNotNull(TEXT("Summon Imp is granted"), Skill))
			{
				return false;
			}
			Skill->Params = UCataclysmSkillShapes::ParseParams(
				TEXT("Count=1; Duration=20; Radius=3; Minions=Imp:1"));
			return true;
		}

		/** Lose one imp; how many are living after, with every one then cleared. */
		int32 LivingAfterALoss(FAutomationTestBase& Test)
		{
			ACataclysmMinion* Imp = Skill->SummonOne();
			UAbilitySystemComponent* ImpSystem = UCataclysmTargeting::AbilitySystemOf(Imp);
			if (!ImpSystem)
			{
				Test.AddError(TEXT("The imp has no ability system."));
				return -1;
			}
			ImpSystem->SetNumericAttributeBase(
				UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
			const int32 Living = Skill->LivingMinionCount();
			for (ACataclysmMinion* Left : Skill->Minions)
			{
				if (IsValid(Left))
				{
					Left->Destroy();
				}
			}
			Skill->LivingMinionCount();
			return Living;
		}

		/** Summon one imp and let its time run out; whether it stayed, with it then cleared. */
		bool StaysWhenItsTimeRunsOut(FAutomationTestBase& Test)
		{
			ACataclysmMinion* Imp = Skill->SummonOne();
			if (!Imp)
			{
				Test.AddError(TEXT("No imp was summoned."));
				return false;
			}
			Imp->LifeSpanExpired();
			const bool bStayed = IsValid(Imp);
			if (bStayed)
			{
				Imp->Destroy();
			}
			Skill->LivingMinionCount();
			return bStayed;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPressGangedLimitTest,
	"Cataclysm.PartialClauses.PressGangedReplacesARealRitualistsLostImpNoMoreThanOnceEveryTenSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_keystone_a_kB` Press-Ganged: "... a new minion is summoned where it
 * died at no cost, no more than once every 10 seconds." Replaced; a second loss
 * at once, not; nine seconds on, still not; ten and a little, replaced again.
 */
bool FCataclysmPressGangedLimitTest::RunTest(const FString&)
{
	using namespace CataclysmPartialClauseTest;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRitualist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FReplacer Ritualist;
	if (!Ritualist.Start(*this, World, {FName(TEXT("Ritualist_keystone_a_kB"))}))
	{
		return false;
	}

	TestEqual(TEXT("the first loss is replaced"), Ritualist.LivingAfterALoss(*this), 1);
	TestEqual(TEXT("a second loss at once is not"), Ritualist.LivingAfterALoss(*this), 0);
	CataclysmTestWorld::RunClock(World, 9.0f);
	TestEqual(TEXT("nor nine seconds after the replacement"),
			  Ritualist.LivingAfterALoss(*this), 0);
	CataclysmTestWorld::RunClock(World, 1.1f);
	TestEqual(TEXT("and ten seconds and a little after it, one is again"),
			  Ritualist.LivingAfterALoss(*this), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRekindledLimitTest,
	"Cataclysm.PartialClauses.RekindledKeepsARealRitualistsImpWhoseTimeRanOutNoMoreThanOnceEveryFiveSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_keystone_b_kC` Rekindled since the demonic tree rework of
 * 2026-11-24: "When one of your minions reaches the end of its time, it stays
 * for that long again, no more than once every 5 seconds." Kept; at once, not;
 * four seconds on, still not; five and a little, kept again. Until the rework it
 * replaced an exploded minion on the same clock.
 */
bool FCataclysmRekindledLimitTest::RunTest(const FString&)
{
	using namespace CataclysmPartialClauseTest;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRitualist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FReplacer Ritualist;
	if (!Ritualist.Start(*this, World, {FName(TEXT("Ritualist_keystone_b_kC"))}))
	{
		return false;
	}

	TestTrue(TEXT("the first imp whose time runs out stays"), Ritualist.StaysWhenItsTimeRunsOut(*this));
	TestFalse(TEXT("a second at once does not"), Ritualist.StaysWhenItsTimeRunsOut(*this));
	CataclysmTestWorld::RunClock(World, 4.0f);
	TestFalse(TEXT("nor four seconds after the first stayed"), Ritualist.StaysWhenItsTimeRunsOut(*this));
	CataclysmTestWorld::RunClock(World, 1.1f);
	TestTrue(TEXT("and five seconds and a little after it, one stays again"),
			 Ritualist.StaysWhenItsTimeRunsOut(*this));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHollowCrownDamageTest,
	"Cataclysm.PartialClauses.HollowCrownMultipliesARealRitualistsDamageForEachMinion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ritualist_capstone_200` option 2, Hollow Crown: "Each minion you have grants
 * you 4% more damage". The tree filled to 200, the option chosen against no
 * option, with the same minions, so only the option's rows differ. More, so a
 * multiplier: three minions, 1.12, on attack damage and on spell damage.
 */
bool FCataclysmHollowCrownDamageTest::RunTest(const FString&)
{
	using namespace CataclysmPartialClauseTest;

	FScopedPlayerClass AsRitualist(TEXT("Ritualist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRitualist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	FCataclysmPassiveAllocation Unchosen;
	const FName Capstone(TEXT("Ritualist_capstone_200"));
	if (!Ready(*this, Player) || !FillTo(*this, TEXT("Ritualist"), Capstone, Unchosen))
	{
		return false;
	}
	FCataclysmPassiveAllocation Chosen = Unchosen;
	Chosen.SetChosenOption(Capstone, 2);

	const auto Ratios = [&]()
	{
		Hold(Player, Unchosen);
		const float AttackWithout =
			Player.AbilitySystem->AttackDamageMoreForSkill(FGameplayTagContainer());
		const float SpellWithout = UCataclysmSkillEffects::SpellDamageOf(
			Player.AbilitySystem, FGameplayTagContainer());
		Hold(Player, Chosen);
		const float AttackWith =
			Player.AbilitySystem->AttackDamageMoreForSkill(FGameplayTagContainer());
		const float SpellWith = UCataclysmSkillEffects::SpellDamageOf(
			Player.AbilitySystem, FGameplayTagContainer());
		return TPair<float, float>(AttackWithout > 0.0f ? AttackWith / AttackWithout : -1.0f,
								   SpellWithout > 0.0f ? SpellWith / SpellWithout : -1.0f);
	};

	const TPair<float, float> None = Ratios();
	TestEqual(TEXT("with no minion, attack damage is unchanged"), None.Key, 1.0f, 0.0001f);
	TestEqual(TEXT("and spell damage too"), None.Value, 1.0f, 0.0001f);

	const FVector Here = Player.Character->GetActorLocation();
	for (int32 Index = 0; Index < 3; ++Index)
	{
		if (!TestNotNull(TEXT("a minion"),
						 ACataclysmMinion::Spawn(Player.Character,
												 Here + FVector((3.0f + Index) * M, 0.0f, 0.0f),
												 60.0f, false)))
		{
			return false;
		}
	}
	const TPair<float, float> Three = Ratios();
	TestEqual(TEXT("three minions: attack damage 12% more"), Three.Key, 1.12f, 0.0001f);
	TestEqual(TEXT("and spell damage 12% more"), Three.Value, 1.12f, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDemonicRowsNothingStopsItTest,
	"Cataclysm.DemonicRows.NothingStopsItReachesARealRavagerFromItsRows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ravager_capstone_200` option 3, Nothing Stops It: "You cannot be brought
 *  below 1 health by a single hit. When a hit would have done so you take no
 *  damage for 2 seconds, no more than once every 20 seconds." */
bool FCataclysmDemonicRowsNothingStopsItTest::RunTest(const FString&)
{
	return CataclysmDemonicRowsTest::WearsTheRows(
		*this, TEXT("Ravager"), FName(TEXT("Ravager_capstone_200")), 3,
		{{UCataclysmAbilitySystemComponent::LethalHitSurvivedEverySecondsStat, 20.0f},
		 {UCataclysmAbilitySystemComponent::ImmuneAfterLethalHitSecondsStat, 2.0f}});
}

// ---------------------------------------------------------------------------
// Five Masochist rows about damage taken, healing and health owed, each
// through its real row on a real Masochist. Issue #2119, fourth batch.
//
// THE EVENTS ARE THE GAME'S OWN. Damage arrives as real hits and ticks from a
// creature, regeneration as `UCataclysmRegeneration::ApplyStep`, and leech as a
// payment paid out by `UCataclysmLeech::PayOutStep`. What each reading depends
// on -- the health a hit took, the health a heal restored, the window a foreign
// hit opened -- is asserted as set-up before the reading.
//
// "OTHER THAN DEMONIC" IS NOT CHECKED HERE. On development the foreign-damage
// check compares the hit's type with the player STATE's, which has no weapon,
// so a Demonic hit also opens the window. Branch
// fix/defender-distance-from-avatar changes that and carries the test for it,
// `Cataclysm.DefenderBody.AHitOfAPlayersOwnDamageTypeOpensNoForeignWindow`.
// ---------------------------------------------------------------------------

namespace CataclysmHealingRowTest
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using namespace CataclysmKeystoneRowTest;
	using namespace CataclysmRavagerFervourTest;
	using Vital = UCataclysmVitalAttributeSet;
	using Resource = UCataclysmClassResourceAttributeSet;

	/** The tree's starting node, which carries the Fervour rates. */
	const TCHAR* const FervourNode = TEXT("Masochist_basic_spine_000");

	bool Start(FAutomationTestBase& Test, UWorld* World, FRealCharacter& Player)
	{
		Player = Spawn(World);
		if (!Test.TestTrue(TEXT("a possessed Masochist with an effect table"),
						   Player.IsComplete()))
		{
			Test.AddError(TEXT("If the effect table is what is missing, run  python "
							   "tools/run_editor_python.py "
							   "tools/generate_datatable_assets.py"));
			return false;
		}
		return true;
	}

	float MaxHealthOf(const FRealCharacter& Player)
	{
		return Player.AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute());
	}

	float HealthOf(const FRealCharacter& Player)
	{
		return Player.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute());
	}

	/** Health at this share of the character's own maximum, and this much Fervour. */
	void Stand(FRealCharacter& Player, float HealthShare, float Fervour)
	{
		Player.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
													  MaxHealthOf(Player) * HealthShare);
		Player.AbilitySystem->SetNumericAttributeBase(Resource::GetClassResourceAttribute(),
													  Fervour);
	}

	/** The sum of the spell damage increases, as the character stands now. */
	float SpellIncreases(const FRealCharacter& Player)
	{
		const FCataclysmStatInputs* Inputs =
			Player.AbilitySystem->GetStatInputs(FName(TEXT("spell_damage")));
		return Inputs
			? UCataclysmStatPipeline::Evaluate(Inputs->Base, Inputs->Modifiers,
											   FGameplayTagContainer(),
											   Player.AbilitySystem->CurrentConditions())
				  .SumOfIncreases
			: -1.0f;
	}

	/** A leech payment of this much health, paid out in full by the real payout. */
	void Leech(FRealCharacter& Player, float Health)
	{
		FCataclysmLeechPayment Payment;
		Payment.Pool = ECataclysmLeechPool::Health;
		Payment.Remaining = Health;
		Payment.SecondsLeft = 1.0f;
		Player.AbilitySystem->AddLeechPayment(Payment);
		UCataclysmLeech::PayOutStep(Player.Character, 1.0f);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCataclysmicResonanceTest,
	"Cataclysm.MasochistHealingRows.GatheredPainRaisesARealMasochistsDamageForEveryTwentyFiveFervourHeld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Masochist_basic_spine_003` Gathered Pain: "+1% increased damage per point for
 *  every full 25 Fervour you hold." Twelve points: 12% at 25 Fervour, 24% at 50,
 *  48% at 100, on attack and spell damage, and nothing below 25. It was
 *  Cataclysmic Resonance, "+1% increased damage per point for 5 seconds after you
 *  take damage of a Cataclysm type other than Demonic", until the tree rework the
 *  project owner approved on 2026-11-24, and this test was
 *  `CataclysmicResonanceRaisesARealMasochistsDamageForFiveSecondsAfterAForeignHit`;
 *  the audit found every creature archetype Demonic. */
bool FCataclysmCataclysmicResonanceTest::RunTest(const FString&)
{
	using namespace CataclysmHealingRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}

	Hold(Player, {{FName(TEXT("Masochist_basic_spine_003")), 12}});
	const auto ReadAt = [&Player](float Fervour)
	{
		Stand(Player, 1.0f, Fervour);
		return TPair<float, float>(
			Player.AbilitySystem->AttackDamageIncreasesForSkill(FGameplayTagContainer()),
			SpellIncreases(Player));
	};
	const TPair<float, float> Empty = ReadAt(0.0f);
	const TPair<float, float> Short = ReadAt(24.0f);
	TestEqual(TEXT("24 Fervour is no full 25: nothing on attack damage"), Short.Key - Empty.Key, 0.0f,
			  0.0001f);
	const TPair<float, float> Fifty = ReadAt(50.0f);
	TestEqual(TEXT("50 Fervour: 24% more increased attack damage"), Fifty.Key - Empty.Key, 0.24f,
			  0.0001f);
	TestEqual(TEXT("and 24% more increased spell damage"), Fifty.Value - Empty.Value, 24.0f, 0.001f);
	const TPair<float, float> Full = ReadAt(100.0f);
	TestEqual(TEXT("100 Fervour: 48% on attack damage"), Full.Key - Empty.Key, 0.48f, 0.0001f);
	TestEqual(TEXT("and 48% on spell damage"), Full.Value - Empty.Value, 48.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSanguineLedgerTest,
	"Cataclysm.MasochistHealingRows.SanguineLedgerKeepsARealMasochistsFervourAtFiftyThroughHealing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Masochist_keystone_spine_002` Sanguine Ledger: "Healing never takes your
 *  Fervour below 50." Real regeneration on a Masochist at half health holding the
 *  Fervour node and 55 Fervour: without the keystone each 1% restored removes 1,
 *  down past 50; with it the pool stops at 50, and the health restored is the
 *  same. It read "Health regeneration no longer removes Fervour, but your Health
 *  Regeneration is reduced by 50% (multiplicative)" until the tree rework the
 *  project owner approved on 2026-11-24, and this test was
 *  `SanguineLedgerHalvesARealMasochistsRegenerationAndItRemovesNoFervour`. */
bool FCataclysmSanguineLedgerTest::RunTest(const FString&)
{
	using namespace CataclysmHealingRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}

	// A STEP LONG ENOUGH TO RESTORE MORE THAN 5% OF THE BAR, so that without the
	// keystone the pool falls below 50 and with it the floor is what stops it.
	// Measured as set-up rather than assumed: the class line's regeneration is
	// data and could move.
	const auto Regenerate = [&Player](float Seconds, float& OutHealed, float& OutFervourLeft)
	{
		Stand(Player, 0.5f, 55.0f);
		const float Before = HealthOf(Player);
		UCataclysmRegeneration::ApplyStep(Player.Character, Seconds, 100.0f);
		OutHealed = HealthOf(Player) - Before;
		OutFervourLeft = FervourOf(Player);
	};

	Hold(Player, {{FName(FervourNode), 1}});
	float HealedWithout = 0.0f;
	float LeftWithout = 0.0f;
	Regenerate(10.0f, HealedWithout, LeftWithout);
	const float PercentRestored = HealedWithout / MaxHealthOf(Player) * 100.0f;
	if (!TestTrue(*FString::Printf(TEXT("set-up: ten seconds of regeneration restored more than 5%% of the "
										"bar (%.2f%%)"), PercentRestored),
				  PercentRestored > 5.0f))
	{
		return false;
	}
	TestEqual(TEXT("without the keystone: 1 Fervour removed for each 1% restored"),
			  55.0f - LeftWithout, FMath::Min(PercentRestored, 55.0f), 0.01f);

	Hold(Player, {{FName(FervourNode), 1},
				  {FName(TEXT("Masochist_keystone_spine_002")), 1}});
	float HealedWith = 0.0f;
	float LeftWith = 0.0f;
	Regenerate(10.0f, HealedWith, LeftWith);
	TestEqual(TEXT("with it: the pool stops at 50"), LeftWith, 50.0f, 0.01f);
	TestEqual(TEXT("and regeneration restores what it did, the keystone costing nothing now"),
			  HealedWith, HealedWithout, FMath::Max(HealedWithout * 0.001f, 0.01f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWoundsThatFeedTest,
	"Cataclysm.MasochistHealingRows.WoundsThatFeedLetsARealMasochistsLeechHealWithoutRemovingFervour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Masochist_keystone_fc_kB` Wounds That Feed: "Healing from Life Leech does not
 *  remove Fervour." A leech payment of 10% of maximum health, paid out by the
 *  real payout: without the keystone it removes 10 Fervour, with it none. With
 *  the keystone, regeneration still removes Fervour, because the row is scoped
 *  to leech. */
bool FCataclysmWoundsThatFeedTest::RunTest(const FString&)
{
	using namespace CataclysmHealingRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}

	const auto Leeched = [&Player](float& OutFervourLost)
	{
		Stand(Player, 0.5f, 50.0f);
		const float Before = HealthOf(Player);
		Leech(Player, MaxHealthOf(Player) * 0.1f);
		OutFervourLost = 50.0f - FervourOf(Player);
		return HealthOf(Player) - Before;
	};

	Hold(Player, {{FName(FervourNode), 1}});
	float LostWithout = 0.0f;
	if (!TestEqual(TEXT("set-up: the leech restored 10% of maximum health"),
				   Leeched(LostWithout), MaxHealthOf(Player) * 0.1f, 0.01f))
	{
		return false;
	}
	TestEqual(TEXT("without the keystone: the leech removes 10 Fervour"), LostWithout,
			  10.0f, 0.01f);

	Hold(Player, {{FName(FervourNode), 1},
				  {FName(TEXT("Masochist_keystone_fc_kB")), 1}});
	float LostWith = 0.0f;
	if (!TestEqual(TEXT("set-up: the leech restored 10% of maximum health"),
				   Leeched(LostWith), MaxHealthOf(Player) * 0.1f, 0.01f))
	{
		return false;
	}
	TestEqual(TEXT("with it: the leech removes no Fervour"), LostWith, 0.0f, 0.001f);

	Stand(Player, 0.5f, 50.0f);
	const float Before = HealthOf(Player);
	UCataclysmRegeneration::ApplyStep(Player.Character, 1.0f, 100.0f);
	const float Regenerated = HealthOf(Player) - Before;
	if (!TestTrue(TEXT("set-up: regeneration restored health"), Regenerated > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("and regeneration still removes Fervour"), 50.0f - FervourOf(Player),
			  Regenerated / MaxHealthOf(Player) * 100.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSharedAgonyTest,
	"Cataclysm.MasochistHealingRows.SharedAgonyRaisesTheFervourARealMasochistGainsFromDamageOverTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Masochist_basic_fl_c0` Shared Agony: "+5% increased Fervour gained from
 *  health lost to damage over time per point." Eight points, 40% (16% until the
 *  tree rework the project owner approved on 2026-11-24). The Fervour a real tick
 *  gains for each 1% of health it took, against a real hit's, on a Masochist
 *  holding the Fervour node. */
bool FCataclysmSharedAgonyTest::RunTest(const FString&)
{
	using namespace CataclysmHealingRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Creature = SpawnHostile(
		World, Player.Character->GetActorLocation() + FVector(6.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("a creature to hurt the Masochist"), Creature))
	{
		return false;
	}

	Hold(Player, {{FName(FervourNode), 1},
				  {FName(TEXT("Masochist_basic_fl_c0")), 8}});
	float Others = 0.0f;
	if (const FCataclysmStatInputs* Inputs = Player.AbilitySystem->GetStatInputs(
			FName(UCataclysmFervour::FromDamageStat)))
	{
		for (const FCataclysmStatModifier& Modifier : Inputs->Modifiers)
		{
			if (Modifier.Bucket == ECataclysmStatBucket::Increased
				&& Modifier.Condition == ECataclysmStatCondition::Always
				&& Modifier.Scale == ECataclysmStatScale::Fixed
				&& Modifier.RequiredTags.IsEmpty())
			{
				Others += Modifier.Value;
			}
		}
	}

	/** Fervour gained for each 1% of maximum health the damage took. */
	const auto PerPercent = [&](const FCataclysmHitDelivery& Delivery, float& OutPerPercent)
	{
		Stand(Player, 1.0f, 0.0f);
		FCataclysmDamageResult Resolved;
		UCataclysmSkillEffects::ApplyDirectDamage(Creature, Player.Character,
												  MaxHealthOf(Player) * 0.05f, Delivery,
												  &Resolved);
		OutPerPercent = Resolved.DealtToHealth > 0.0f
			? FervourOf(Player) / (Resolved.DealtToHealth / MaxHealthOf(Player) * 100.0f)
			: -1.0f;
		return Resolved.DealtToHealth > 0.0f;
	};

	FCataclysmHitDelivery Blow;
	Blow.bCannotCriticallyStrike = true;
	FCataclysmHitDelivery AsATick;
	AsATick.bIsDamageOverTime = true;
	AsATick.bIsArea = true;
	float FromHit = 0.0f;
	float FromTick = 0.0f;
	if (!TestTrue(TEXT("set-up: the hit reached the Masochist's health"),
				  PerPercent(Blow, FromHit))
		|| !TestTrue(TEXT("set-up: the tick reached the Masochist's health"),
					 PerPercent(AsATick, FromTick))
		|| !TestTrue(TEXT("set-up: a hit gains Fervour"), FromHit > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("a tick gains 40% more increased Fervour than a hit, for the same health"),
			  FromTick / FromHit, (1.0f + (Others + 40.0f) / 100.0f) / (1.0f + Others / 100.0f),
			  0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCompoundInterestRowTest,
	"Cataclysm.MasochistHealingRows.CompoundInterestRaisesARealMasochistsDamageForEachFivePercentOwed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Masochist_basic_bt_a1` Compound Interest: "+1% increased damage per point for
 *  every 5% of your maximum health you currently owe." Eight points, 8% a whole
 *  step. The debt is written onto the attribute `UCataclysmHealthDebt::Defer`
 *  adds to, with the same additive operation. The figures avoid exact multiples
 *  of 5%. */
bool FCataclysmCompoundInterestRowTest::RunTest(const FString&)
{
	using namespace CataclysmHealingRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}

	Hold(Player, {{FName(TEXT("Masochist_basic_bt_a1")), 8}});
	const auto Owing = [this, &Player](float Share, TPair<float, float>& OutReading)
	{
		const FGameplayAttribute Owed = Resource::GetHealthOwedAttribute();
		Player.AbilitySystem->SetNumericAttributeBase(Owed, 0.0f);
		Player.AbilitySystem->ApplyModToAttribute(Owed, EGameplayModOp::Additive,
												  MaxHealthOf(Player) * Share);
		OutReading = TPair<float, float>(
			Player.AbilitySystem->AttackDamageIncreasesForSkill(FGameplayTagContainer()),
			SpellIncreases(Player));
		return TestEqual(*FString::Printf(TEXT("set-up: the Masochist owes %g%% of its "
											   "maximum health"), Share * 100.0f),
						 Player.AbilitySystem->GetNumericAttribute(Owed)
							 / MaxHealthOf(Player),
						 Share, 0.0001f);
	};

	TPair<float, float> Nothing;
	TPair<float, float> Four;
	TPair<float, float> Eleven;
	TPair<float, float> TwentySix;
	if (!Owing(0.0f, Nothing) || !Owing(0.04f, Four) || !Owing(0.11f, Eleven)
		|| !Owing(0.26f, TwentySix))
	{
		return false;
	}
	TestEqual(TEXT("4% owed is no whole step: nothing"), Four.Key - Nothing.Key, 0.0f,
			  0.0001f);
	TestEqual(TEXT("11% owed is two steps: 16% attack damage"), Eleven.Key - Nothing.Key,
			  0.16f, 0.0001f);
	TestEqual(TEXT("26% owed is five steps: 40% attack damage"),
			  TwentySix.Key - Nothing.Key, 0.40f, 0.0001f);
	TestEqual(TEXT("and 40% spell damage"), TwentySix.Value - Nothing.Value, 40.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDemonicRowsSacrificialWardTest,
	"Cataclysm.DemonicRows.SacrificialWardReachesARealRitualistFromItsRow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ritualist_keystone_c_kC` Sacrificial Ward: "Damage that would break your
 *  Energy Shield instead destroys the minion with the least health remaining,
 *  no more than once every 3 seconds." */
bool FCataclysmDemonicRowsSacrificialWardTest::RunTest(const FString&)
{
	return CataclysmDemonicRowsTest::WearsTheRows(
		*this, TEXT("Ritualist"), FName(TEXT("Ritualist_keystone_c_kC")), 0,
		{{UCataclysmAbilitySystemComponent::ShieldBreakDestroysMinionEverySecondsStat, 3.0f}});
}

// ---------------------------------------------------------------------------
// Five Masochist rows about health costs and the debt they build, each through
// its real row on a real Masochist. Issue #2119, fifth batch.
//
// WHAT A COST IS, IS READ THROUGH WHAT THE COST CODE ASKS. The share deferred
// and the share of current health are the two figures
// `UCataclysmSkillTemplate::PayHealthCost` reads, asked through the same stat
// lookups; the cost itself is covered by `Cataclysm.Skills.*` and
// `Cataclysm.MasochistBuild.*`. A paid cost is recorded through the component's
// `NoteHealthCostPaid`, the call `PayHealthCost` makes; a debt is written onto
// the attribute `UCataclysmHealthDebt::Defer` adds to, with the same additive
// operation; a kill is a real creature's `HandleDeath`.
// ---------------------------------------------------------------------------

namespace CataclysmCostRowTest
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using namespace CataclysmKeystoneRowTest;
	using namespace CataclysmRavagerFervourTest;
	using Vital = UCataclysmVitalAttributeSet;
	using Resource = UCataclysmClassResourceAttributeSet;

	bool Start(FAutomationTestBase& Test, UWorld* World, FRealCharacter& Player)
	{
		Player = Spawn(World);
		if (!Test.TestTrue(TEXT("a possessed Masochist with an effect table"),
						   Player.IsComplete()))
		{
			Test.AddError(TEXT("If the effect table is what is missing, run  python "
							   "tools/run_editor_python.py "
							   "tools/generate_datatable_assets.py"));
			return false;
		}
		return true;
	}

	float MaxHealthOf(const FRealCharacter& Player)
	{
		return Player.AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute());
	}

	/** Owe exactly this share of maximum health, as `Defer` would write it. */
	void Owe(FRealCharacter& Player, float Share)
	{
		const FGameplayAttribute Owed = Resource::GetHealthOwedAttribute();
		Player.AbilitySystem->SetNumericAttributeBase(Owed, 0.0f);
		Player.AbilitySystem->ApplyModToAttribute(Owed, EGameplayModOp::Additive,
												  MaxHealthOf(Player) * Share);
	}

	float OwedShare(const FRealCharacter& Player)
	{
		return Player.AbilitySystem->GetNumericAttribute(Resource::GetHealthOwedAttribute())
			/ MaxHealthOf(Player);
	}

	/** The spell damage breakdown, as the character stands now. */
	FCataclysmStatBreakdown SpellLine(const FRealCharacter& Player,
									  float SkillHealthCostPercent = -1.0f)
	{
		const FCataclysmStatInputs* Inputs =
			Player.AbilitySystem->GetStatInputs(FName(TEXT("spell_damage")));
		return Inputs
			? UCataclysmStatPipeline::Evaluate(
				  Inputs->Base, Inputs->Modifiers, FGameplayTagContainer(),
				  Player.AbilitySystem->CurrentConditions(SkillHealthCostPercent))
			: FCataclysmStatBreakdown();
	}

	/** A creature dies beside the Masochist, credited to it. */
	bool Kill(UWorld* World, const FRealCharacter& Player)
	{
		ACataclysmEnemyCharacter* Victim = SpawnHostile(
			World, Player.Character->GetActorLocation() + FVector(3.0f * M, 0.0f, 0.0f));
		if (Victim)
		{
			Victim->HandleDeath();
		}
		return Victim != nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTheReckoningRowTest,
	"Cataclysm.MasochistCostRows.TheReckoningDefersARealMasochistsCostsAndMultipliesItsDamageByWhatItOwes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Masochist_keystone_bt_kA` The Reckoning: "Health costs are never taken. They
 *  accumulate as a debt. You deal 1% more damage for every 2% of your maximum
 *  health that you owe, and the debt is cleared by killing an enemy and never by
 *  time." The whole cost is deferred; owing 11% is five whole steps, 5% more
 *  attack and spell damage; a real kill clears the debt, and without the
 *  keystone the same kill leaves it. */
bool FCataclysmTheReckoningRowTest::RunTest(const FString&)
{
	using namespace CataclysmCostRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}

	// THE CONTROL: a kill without the keystone leaves the debt where it is.
	Hold(Player, {});
	Owe(Player, 0.11f);
	if (!TestTrue(TEXT("a creature killed without the keystone"), Kill(World, Player)))
	{
		return false;
	}
	TestEqual(TEXT("without the keystone a kill does not clear the debt"),
			  OwedShare(Player), 0.11f, 0.0001f);

	Hold(Player, {{FName(TEXT("Masochist_keystone_bt_kA")), 1}});
	TestEqual(TEXT("the whole of every health cost is deferred"),
			  Player.AbilitySystem->StatForSkill(FName(TEXT("deferred_health_cost_share")),
												 FGameplayTagContainer(), 0.0f),
			  100.0f, 0.001f);

	Owe(Player, 0.0f);
	const float AttackClean =
		Player.AbilitySystem->AttackDamageMoreForSkill(FGameplayTagContainer());
	const float SpellClean = SpellLine(Player).MoreMultiplier;
	Owe(Player, 0.11f);
	if (!TestEqual(TEXT("set-up: the Masochist owes 11% of its maximum health"),
				   OwedShare(Player), 0.11f, 0.0001f))
	{
		return false;
	}
	TestEqual(TEXT("11% owed is five steps: attack damage 5% more"),
			  Player.AbilitySystem->AttackDamageMoreForSkill(FGameplayTagContainer())
				  / AttackClean,
			  1.05f, 0.0001f);
	TestEqual(TEXT("and spell damage 5% more"), SpellLine(Player).MoreMultiplier / SpellClean,
			  1.05f, 0.0001f);

	if (!TestTrue(TEXT("a creature killed with the keystone"), Kill(World, Player)))
	{
		return false;
	}
	TestEqual(TEXT("with the keystone a kill clears the debt"), OwedShare(Player), 0.0f,
			  0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBloodRushRowTest,
	"Cataclysm.MasochistCostRows.BloodRushRaisesARealMasochistsDamageForTwoSecondsAfterAHealthCost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Masochist_basic_bt_b0` Blood Rush: "+2% increased damage per point for 2
 *  seconds after you pay a health cost." Eight points, 16%. Nothing before any
 *  cost, 16% on attack and spell damage just after one, and nothing 2.5 seconds
 *  later. */
bool FCataclysmBloodRushRowTest::RunTest(const FString&)
{
	using namespace CataclysmCostRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}

	Hold(Player, {{FName(TEXT("Masochist_basic_bt_b0")), 8}});
	const auto Read = [&Player]()
	{
		return TPair<float, float>(
			Player.AbilitySystem->AttackDamageIncreasesForSkill(FGameplayTagContainer()),
			SpellLine(Player).SumOfIncreases);
	};
	if (!TestTrue(TEXT("set-up: no health cost has been paid yet"),
				  Player.AbilitySystem->SecondsSinceHealthCostPaid() < 0.0f))
	{
		return false;
	}
	const TPair<float, float> Clean = Read();

	Player.AbilitySystem->NoteHealthCostPaid(10.0f);
	const TPair<float, float> Paid = Read();
	TestEqual(TEXT("just after a cost: 16% more increased attack damage"),
			  Paid.Key - Clean.Key, 0.16f, 0.0001f);
	TestEqual(TEXT("and 16% more increased spell damage"), Paid.Value - Clean.Value, 16.0f,
			  0.001f);

	CataclysmTestWorld::RunClock(World, 2.5f);
	const TPair<float, float> Later = Read();
	TestEqual(TEXT("2.5 seconds later: nothing on attack damage"), Later.Key - Clean.Key,
			  0.0f, 0.0001f);
	TestEqual(TEXT("and nothing on spell damage"), Later.Value - Clean.Value, 0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGrandTitheRowTest,
	"Cataclysm.MasochistCostRows.GrandTitheRaisesARealMasochistsDamageOnASkillCostingAboveTwoPercent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Masochist_basic_bt_b2` Grand Tithe: "A skill whose health cost is above 2% of
 *  your maximum health deals 4% increased damage per point." Six points, 24%. The
 *  threshold was 10% until the passive order fixes the project owner approved on
 *  2026-11-24, and this test was
 *  `GrandTitheRaisesARealMasochistsDamageOnASkillCostingAboveTenPercent`. Read with
 *  the skill's cost in hand, as a blow passes it: nothing at no cost in hand,
 *  nothing at exactly 2%, 24% at 3%. */
bool FCataclysmGrandTitheRowTest::RunTest(const FString&)
{
	using namespace CataclysmCostRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}

	Hold(Player, {{FName(TEXT("Masochist_basic_bt_b2")), 6}});
	const auto Read = [&Player](float CostPercent)
	{
		return TPair<float, float>(
			Player.AbilitySystem->AttackDamageIncreasesForSkill(FGameplayTagContainer(),
																CostPercent),
			SpellLine(Player, CostPercent).SumOfIncreases);
	};
	const TPair<float, float> NoSkill = Read(-1.0f);
	const TPair<float, float> Two = Read(2.0f);
	const TPair<float, float> Three = Read(3.0f);
	TestEqual(TEXT("a cost of exactly 2% is not above it: nothing"),
			  Two.Key - NoSkill.Key, 0.0f, 0.0001f);
	TestEqual(TEXT("a cost of 3%: 24% more increased attack damage"),
			  Three.Key - NoSkill.Key, 0.24f, 0.0001f);
	TestEqual(TEXT("and 24% more increased spell damage"), Three.Value - NoSkill.Value,
			  24.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmExsanguinateRowTest,
	"Cataclysm.MasochistCostRows.ExsanguinateMultipliesARealMasochistsDamageOnASkillThatCostsHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Masochist_keystone_bt_kB` Exsanguinate: "A skill that costs health deals 30%
 *  more damage." It read "Every skill costs an additional 15% of your current
 *  health, and every skill deals 40% more damage" until the tree rework the
 *  project owner approved on 2026-11-24, and this test was
 *  `ExsanguinateAddsACostOfCurrentHealthAndMultipliesARealMasochistsDamage`. The
 *  added cost is gone; the multiplier is a `more` 30 under `skill_health_cost_above`
 *  0, so it is NOT folded into the attack damage attribute and is read with the
 *  skill's cost in hand: 1.3 at a cost of 1%, nothing at no cost and at a cost of
 *  exactly 0. */
bool FCataclysmExsanguinateRowTest::RunTest(const FString&)
{
	using namespace CataclysmCostRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}

	const auto Read = [&Player](float CostPercent)
	{
		return TPair<float, float>(
			Player.AbilitySystem->AttackDamageMoreForSkill(FGameplayTagContainer(), CostPercent),
			SpellLine(Player, CostPercent).MoreMultiplier);
	};
	const auto AddedOfCurrent = [&Player]()
	{
		return Player.AbilitySystem->StatForSkill(
			FName(TEXT("added_health_cost_of_current")), FGameplayTagContainer(),
			Player.AbilitySystem->GetNumericAttribute(
				Resource::GetAddedHealthCostOfCurrentAttribute()));
	};

	Hold(Player, {{FName(TEXT("Masochist_keystone_bt_kB")), 1}});
	TestEqual(TEXT("the keystone adds no cost of current health now"), AddedOfCurrent(), 0.0f,
			  0.001f);
	const TPair<float, float> NoSkill = Read(-1.0f);
	const TPair<float, float> Free = Read(0.0f);
	const TPair<float, float> Costly = Read(1.0f);
	TestEqual(TEXT("a skill costing no health is not multiplied"), Free.Key / NoSkill.Key, 1.0f,
			  0.0001f);
	TestEqual(TEXT("a skill costing 1% of health: attack damage 30% more"), Costly.Key / NoSkill.Key,
			  1.3f, 0.0001f);
	TestEqual(TEXT("and spell damage 30% more"), Costly.Value / NoSkill.Value, 1.3f, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStaunchRowTest,
	"Cataclysm.MasochistCostRows.StaunchReducesTheFervourARealMasochistsRegenerationRemoves",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Masochist_basic_bt_c0` Staunch: "The Fervour removed by your own health
 *  regeneration is reduced by 5% per point." Six points, 30%. On a Masochist
 *  holding the Fervour node at half health: a second of real regeneration
 *  removes 0.7 as much Fervour for each 1% restored as it did without the
 *  node, and a leech heal, which is not regeneration, is unchanged. */
bool FCataclysmStaunchRowTest::RunTest(const FString&)
{
	using namespace CataclysmCostRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}

	const auto Stand = [&Player]()
	{
		Player.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
													  MaxHealthOf(Player) * 0.5f);
		Player.AbilitySystem->SetNumericAttributeBase(
			Resource::GetClassResourceAttribute(), 50.0f);
	};
	/** Fervour removed for each 1% of maximum health the heal restored. */
	const auto PerPercent = [&Player, &Stand](bool bLeech, float& OutPerPercent)
	{
		Stand();
		const float Before = Player.AbilitySystem->GetNumericAttribute(
			Vital::GetHealthAttribute());
		if (bLeech)
		{
			FCataclysmLeechPayment Payment;
			Payment.Pool = ECataclysmLeechPool::Health;
			Payment.Remaining = MaxHealthOf(Player) * 0.1f;
			Payment.SecondsLeft = 1.0f;
			Player.AbilitySystem->AddLeechPayment(Payment);
			UCataclysmLeech::PayOutStep(Player.Character, 1.0f);
		}
		else
		{
			UCataclysmRegeneration::ApplyStep(Player.Character, 1.0f, 100.0f);
		}
		const float Healed =
			Player.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute()) - Before;
		OutPerPercent = Healed > 0.0f
			? (50.0f - FervourOf(Player)) / (Healed / MaxHealthOf(Player) * 100.0f)
			: -1.0f;
		return Healed > 0.0f;
	};

	const FName FervourNode(TEXT("Masochist_basic_spine_000"));
	float RegenWithout = 0.0f;
	float LeechWithout = 0.0f;
	Hold(Player, {{FervourNode, 1}});
	if (!TestTrue(TEXT("set-up: regeneration restored health"), PerPercent(false, RegenWithout))
		|| !TestTrue(TEXT("set-up: the leech restored health"), PerPercent(true, LeechWithout))
		|| !TestTrue(TEXT("set-up: regeneration removes Fervour without the node"),
					 RegenWithout > 0.0f))
	{
		return false;
	}

	float RegenWith = 0.0f;
	float LeechWith = 0.0f;
	Hold(Player, {{FervourNode, 1}, {FName(TEXT("Masochist_basic_bt_c0")), 6}});
	if (!TestTrue(TEXT("set-up: regeneration restored health"), PerPercent(false, RegenWith))
		|| !TestTrue(TEXT("set-up: the leech restored health"), PerPercent(true, LeechWith)))
	{
		return false;
	}
	TestEqual(TEXT("regeneration removes 30% less Fervour for the same health"),
			  RegenWith / RegenWithout, 0.7f, 0.0001f);
	TestEqual(TEXT("and a leech heal removes the same as before"), LeechWith, LeechWithout,
			  0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThreadbareRowTest,
	"Cataclysm.MasochistCostRows.ThreadbareReducesTheFervourARealMasochistsRegenerationRemovesAtOrBelowHalfHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Masochist_basic_ll_c1` Threadbare, as reworked by the project owner's
 *  approval of 2026-11-24: "While you are at or below 50% health, Fervour removed
 *  by your health regeneration is reduced by 10% per point." Six points, 60%.
 *  Staunch's row with a condition: `fervour_lost_to_healing` increased -10 a
 *  point, scoped to `Keyword.Regeneration`, under `health_at_or_below` 50. It
 *  reaches play because `UCataclysmFervour::RateFor` asks the removal rate
 *  through `StatForSkill` with the healing's tags and the character's state.
 *  A short step of real regeneration from 45% health removes 0.4 as much Fervour
 *  for each 1% restored; from three fifths, as much as without the node; and a
 *  leech heal at 45%, which is not regeneration, is unchanged. */
bool FCataclysmThreadbareRowTest::RunTest(const FString&)
{
	using namespace CataclysmCostRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}

	/** Fervour removed for each 1% of maximum health the heal restored, from this share of health. */
	const auto PerPercent = [&Player](float HealthShare, bool bLeech, float& OutPerPercent)
	{
		Player.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
													  MaxHealthOf(Player) * HealthShare);
		Player.AbilitySystem->SetNumericAttributeBase(Resource::GetClassResourceAttribute(), 50.0f);
		const float Before = Player.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute());
		if (bLeech)
		{
			FCataclysmLeechPayment Payment;
			Payment.Pool = ECataclysmLeechPool::Health;
			Payment.Remaining = MaxHealthOf(Player) * 0.01f;
			Payment.SecondsLeft = 1.0f;
			Player.AbilitySystem->AddLeechPayment(Payment);
			UCataclysmLeech::PayOutStep(Player.Character, 1.0f);
		}
		else
		{
			// A SHORT STEP FROM 45%. `UCataclysmRegeneration::TopUp` raises health
			// and then asks what the heal removes, so the condition is judged on the
			// health AFTER the heal; a step from exactly half would be judged above
			// it. A tenth of a second restores a small share and stays below half.
			UCataclysmRegeneration::ApplyStep(Player.Character, 0.1f, 100.0f);
		}
		const float Healed =
			Player.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute()) - Before;
		OutPerPercent = Healed > 0.0f
			? (50.0f - FervourOf(Player)) / (Healed / MaxHealthOf(Player) * 100.0f)
			: -1.0f;
		return Healed > 0.0f;
	};

	const FName FervourNode(TEXT("Masochist_basic_spine_000"));
	float RegenWithout = 0.0f;
	float LeechWithout = 0.0f;
	Hold(Player, {{FervourNode, 1}});
	if (!TestTrue(TEXT("set-up: regeneration restored health"), PerPercent(0.45f, false, RegenWithout))
		|| !TestTrue(TEXT("set-up: the leech restored health"), PerPercent(0.45f, true, LeechWithout))
		|| !TestTrue(TEXT("set-up: regeneration removes Fervour without the node"),
					 RegenWithout > 0.0f))
	{
		return false;
	}

	Hold(Player, {{FervourNode, 1}, {FName(TEXT("Masochist_basic_ll_c1")), 6}});
	float RegenAtHalf = 0.0f;
	float RegenAbove = 0.0f;
	float LeechAtHalf = 0.0f;
	if (!TestTrue(TEXT("set-up: regeneration at 45% restored health"),
				  PerPercent(0.45f, false, RegenAtHalf))
		|| !TestTrue(TEXT("set-up: regeneration at three fifths restored health"),
					 PerPercent(0.6f, false, RegenAbove))
		|| !TestTrue(TEXT("set-up: the leech restored health"), PerPercent(0.45f, true, LeechAtHalf)))
	{
		return false;
	}
	TestEqual(TEXT("at 45% regeneration removes 60% less Fervour for the same health"),
			  RegenAtHalf / RegenWithout, 0.4f, 0.0001f);
	TestEqual(TEXT("above half health it removes as much as without the node"),
			  RegenAbove / RegenWithout, 1.0f, 0.0001f);
	TestEqual(TEXT("and a leech heal at 45% removes the same as before"), LeechAtHalf,
			  LeechWithout, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDemonicRowsCastFromWardTest,
	"Cataclysm.DemonicRows.CastFromWardReachesARealRitualistFromItsRow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ritualist_capstone_50` option 3, Cast from Ward: "A skill may be paid for
 *  with Energy Shield when your mana is not enough." A flag of 1. */
bool FCataclysmDemonicRowsCastFromWardTest::RunTest(const FString&)
{
	return CataclysmDemonicRowsTest::WearsTheRows(
		*this, TEXT("Ritualist"), FName(TEXT("Ritualist_capstone_50")), 3,
		{{UCataclysmGameplayAbility::CostPaidFromEnergyShieldStat, 1.0f}});
}

// ---------------------------------------------------------------------------
// The Second Vow's options 1 and 3, Rock Bottom and Ceaseless Penance, through
// their real rows on a real Masochist. Issue #2119, sixth batch.
//
// THE TREE IS FILLED TO 50 WITH BASIC NODES ONLY, so no keystone's rule sits
// between the option and what these tests read. Rock Bottom's drop is a real
// creature's hit crossing 20% health, which reaches
// `UCataclysmLowHealthRelief::NoteHealthChanged` the way every health change
// does. Ceaseless Penance's hold is `UCataclysmDebuffs::HoldStep`, called at each
// regeneration step as the character's regeneration timer calls it.
// ---------------------------------------------------------------------------

namespace CataclysmSecondVowTest
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using namespace CataclysmKeystoneRowTest;
	using namespace CataclysmRavagerFervourTest;
	using Vital = UCataclysmVitalAttributeSet;
	using Resource = UCataclysmClassResourceAttributeSet;

	const FName SecondVow(TEXT("Masochist_capstone_50"));

	/** A Masochist with 50 points in basic nodes and a point in the Second Vow. */
	bool AtTheSecondVow(FAutomationTestBase& Test, UWorld* World, FRealCharacter& Player)
	{
		Player = Spawn(World);
		const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
		if (!Test.TestTrue(TEXT("a possessed Masochist with an effect table"),
						   Player.IsComplete())
			|| !Test.TestNotNull(TEXT("the node table loads"), NodeTable))
		{
			Test.AddError(TEXT("If a table is missing, run  python "
							   "tools/run_editor_python.py "
							   "tools/generate_datatable_assets.py"));
			return false;
		}

		FCataclysmPassiveAllocation Allocation;
		int32 Filled = 0;
		for (const TPair<FName, uint8*>& Pair : NodeTable->GetRowMap())
		{
			const auto* Row = reinterpret_cast<const FCataclysmPassiveNodeRow*>(Pair.Value);
			if (Filled >= 50 || Row->Tree != TEXT("Masochist")
				|| Row->Kind != TEXT("basic") || Row->MaxPoints <= 0)
			{
				continue;
			}
			const int32 Points = FMath::Min(Row->MaxPoints, 50 - Filled);
			Allocation.Add(Pair.Key, Points);
			Filled += Points;
		}
		if (!Test.TestEqual(TEXT("set-up: the Masochist's basic nodes hold 50 points"),
							Filled, 50))
		{
			return false;
		}
		Allocation.Add(SecondVow, 1);
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
		return true;
	}

	bool Choose(FAutomationTestBase& Test, FRealCharacter& Player, int32 Option)
	{
		FString Refusal;
		if (!Test.TestTrue(*FString::Printf(TEXT("option %d can be chosen"), Option),
						   Player.State->ChoosePassiveOption(SecondVow, Option, Refusal)))
		{
			Test.AddError(FString::Printf(TEXT("Refused: %s"), *Refusal));
			return false;
		}
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
		return true;
	}

	float MaxHealthOf(const FRealCharacter& Player)
	{
		return Player.AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute());
	}

	float StatOf(const FRealCharacter& Player, const TCHAR* Stat)
	{
		return Player.AbilitySystem->StatForSkill(FName(Stat), FGameplayTagContainer(), 0.0f);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRockBottomRowTest,
	"Cataclysm.MasochistVowRows.RockBottomClearsARealMasochistsDebtAndGrantsFervourOnDroppingLowOnceInThirtySeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Masochist_capstone_50` option 1, Rock Bottom: "A health cost can never reduce
 * you below 1 health; anything you cannot pay becomes health debt instead.
 * Dropping below 20% health clears all outstanding debt and grants 50 Fervour, no
 * more than once every 30 seconds."
 *
 * Each drop is a real creature's hit taking the Masochist from 22% of its
 * maximum health to below 20%, owing 30% and holding no Fervour. Without the
 * option the drop leaves the debt and gains only the Fervour the hit itself
 * generates. With it, the first drop clears the debt and gains exactly 50 more;
 * a second drop at once clears nothing; a drop 31 seconds later clears it again.
 * The cost half is read as the cost code asks it: the stat that turns an
 * unpayable cost into debt reads 1 with the option and 0 without.
 */
bool FCataclysmRockBottomRowTest::RunTest(const FString&)
{
	using namespace CataclysmSecondVowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!AtTheSecondVow(*this, World, Player))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Creature = SpawnHostile(
		World, Player.Character->GetActorLocation() + FVector(6.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("a creature to hit the Masochist"), Creature))
	{
		return false;
	}

	struct FDrop
	{
		float OwedAfter = -1.0f;
		float FervourGained = -1.0f;
	};
	/** Stand at 22%, owing 30% with an empty bar, and take a hit to below 20%. */
	const auto Drop = [this, &Player, Creature](FDrop& Out)
	{
		const float Maximum = MaxHealthOf(Player);
		Player.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
													  Maximum * 0.22f);
		Player.AbilitySystem->SetNumericAttributeBase(Resource::GetHealthOwedAttribute(),
													  Maximum * 0.3f);
		Player.AbilitySystem->SetNumericAttributeBase(Resource::GetClassResourceAttribute(),
													  0.0f);
		FCataclysmHitDelivery Blow;
		Blow.bCannotCriticallyStrike = true;
		UCataclysmSkillEffects::ApplyDirectDamage(Creature, Player.Character,
												  Maximum * 0.1f, Blow);
		const float Health =
			Player.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute());
		Out.OwedAfter =
			Player.AbilitySystem->GetNumericAttribute(Resource::GetHealthOwedAttribute())
			/ Maximum;
		Out.FervourGained = FervourOf(Player);
		return TestTrue(TEXT("set-up: the hit took the Masochist from 22% to below 20%, "
							 "and not to nothing"),
						Health < Maximum * 0.2f && Health > 0.0f);
	};

	TestEqual(TEXT("without the option an unpayable cost does not become debt"),
			  StatOf(Player, TEXT("unpayable_health_cost_becomes_debt")), 0.0f, 0.001f);
	FDrop Without;
	if (!Drop(Without))
	{
		return false;
	}
	TestEqual(TEXT("without the option, dropping low leaves the debt"), Without.OwedAfter,
			  0.3f, 0.0001f);

	if (!Choose(*this, Player, 1))
	{
		return false;
	}
	TestEqual(TEXT("with it an unpayable cost becomes debt"),
			  StatOf(Player, TEXT("unpayable_health_cost_becomes_debt")), 1.0f, 0.001f);
	FDrop First;
	if (!Drop(First))
	{
		return false;
	}
	TestEqual(TEXT("with it, the first drop clears the whole debt"), First.OwedAfter, 0.0f,
			  0.0001f);
	TestEqual(TEXT("and grants 50 Fervour beyond what the hit generated"),
			  First.FervourGained - Without.FervourGained, 50.0f, 0.01f);

	FDrop AtOnce;
	if (!Drop(AtOnce))
	{
		return false;
	}
	TestEqual(TEXT("a second drop at once clears nothing"), AtOnce.OwedAfter, 0.3f, 0.0001f);
	TestEqual(TEXT("and grants no Fervour of its own"),
			  AtOnce.FervourGained - Without.FervourGained, 0.0f, 0.01f);

	// NOTHING OWED AND FULL HEALTH ACROSS THE WAIT, so no debt falls due and
	// drains the Masochist while the clock runs.
	Player.AbilitySystem->SetNumericAttributeBase(Resource::GetHealthOwedAttribute(), 0.0f);
	Player.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
												  MaxHealthOf(Player));
	CataclysmTestWorld::RunClock(World, 31.0f);
	FDrop Later;
	if (!Drop(Later))
	{
		return false;
	}
	TestEqual(TEXT("a drop 31 seconds later clears the debt again"), Later.OwedAfter, 0.0f,
			  0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCeaselessPenanceRowTest,
	"Cataclysm.MasochistVowRows.CeaselessPenanceKeepsARealMasochistsDebuffsWhileAboveHalfHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Masochist_capstone_50` option 3, Ceaseless Penance: debuffs on the Masochist
 * do not expire while it is above 50% health (row #5, `debuffs_do_not_expire`,
 * condition `health_above` 50).
 *
 * A two-second Cripple, then three seconds of the world's clock with
 * `UCataclysmDebuffs::HoldStep` called at each regeneration step. Without
 * the option the Cripple is gone. With it, at 80% health the Cripple is still
 * there; at 30% health it is gone.
 */
bool FCataclysmCeaselessPenanceRowTest::RunTest(const FString&)
{
	using namespace CataclysmSecondVowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!AtTheSecondVow(*this, World, Player))
	{
		return false;
	}

	/**
	 * Three seconds of clock, in regeneration steps. THE HOLD COMES FROM THE GAME'S
	 * OWN TIMER ALONE: `RunClock` ticks the world's timers, and the character's
	 * regeneration timer calls `UCataclysmDebuffs::HoldStep` each step, as in play.
	 * This test first ALSO called `HoldStep` by hand, so a held debuff was held
	 * twice a step, gained time, and outlasted the three seconds at 30% health.
	 */
	const auto WaitThreeSeconds = [World]()
	{
		CataclysmTestWorld::RunClock(World, 3.0f, UCataclysmRegeneration::StepSeconds);
	};

	/** Stand at this share of maximum health, take a two-second Cripple, and wait three. */
	const auto StillCrippledAfter = [this, &Player, &WaitThreeSeconds](float HealthShare,
																		bool& OutStill)
	{
		Player.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
													  MaxHealthOf(Player) * HealthShare);
		if (!TestTrue(TEXT("set-up: the Masochist is Crippled"),
					  UCataclysmSkillEffects::ApplyTagForDuration(
						  Player.Character, Player.Character, UCataclysmDebuffs::CrippleTag(),
						  2.0f))
			|| !TestEqual(TEXT("set-up: it carries one debuff"),
						  UCataclysmDebuffs::CountOnActor(Player.Character), 1))
		{
			return false;
		}
		WaitThreeSeconds();
		OutStill = UCataclysmDebuffs::CountOnActor(Player.Character) > 0;
		return true;
	};

	bool bWithout = true;
	if (!StillCrippledAfter(0.8f, bWithout))
	{
		return false;
	}
	TestFalse(TEXT("without the option, a two-second Cripple is gone three seconds later"),
			  bWithout);

	if (!Choose(*this, Player, 3))
	{
		return false;
	}
	bool bAboveHalf = false;
	if (!StillCrippledAfter(0.8f, bAboveHalf))
	{
		return false;
	}
	TestTrue(TEXT("with it, at 80% health, the Cripple is still there"), bAboveHalf);
	if (!TestTrue(TEXT("set-up: before the drop to 30%, the Cripple is still held, by the "
					   "character's own timer alone"),
				  UCataclysmDebuffs::CountOnActor(Player.Character) > 0))
	{
		return false;
	}

	// THE HELD CRIPPLE IS STILL ON, so it is taken off before the last case by
	// dropping to 30%, where the rule no longer holds it, and letting it run out.
	Player.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
												  MaxHealthOf(Player) * 0.3f);
	WaitThreeSeconds();
	if (!TestEqual(TEXT("set-up: at 30% the held Cripple has run out"),
				   UCataclysmDebuffs::CountOnActor(Player.Character), 0))
	{
		return false;
	}
	bool bBelowHalf = true;
	if (!StillCrippledAfter(0.3f, bBelowHalf))
	{
		return false;
	}
	TestFalse(TEXT("with it, at 30% health, the Cripple is gone"), bBelowHalf);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDemonicRowsNoSecondWindTest,
	"Cataclysm.DemonicRows.NoSecondWindReachesARealRavagerFromItsRow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ravager_keystone_c_kB` No Second Wind: "Cripple and Weaken you applied do
 *  not expire while that enemy is within 4 metres of you." */
bool FCataclysmDemonicRowsNoSecondWindTest::RunTest(const FString&)
{
	return CataclysmDemonicRowsTest::WearsTheRows(
		*this, TEXT("Ravager"), FName(TEXT("Ravager_keystone_c_kB")), 0,
		{{UCataclysmDebuffs::AppliedHeldWithinMetresStat, 4.0f}});
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDemonicRowsRenderingBlowsTest,
	"Cataclysm.DemonicRows.RenderingBlowsReachesARealRavagerFromItsRows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ravager_capstone_50` option 1, Rendering Blows: "Every third melee attack
 *  against the same enemy removes 20% of its Armor for 6 seconds." */
bool FCataclysmDemonicRowsRenderingBlowsTest::RunTest(const FString&)
{
	return CataclysmDemonicRowsTest::WearsTheRows(
		*this, TEXT("Ravager"), FName(TEXT("Ravager_capstone_50")), 1,
		{{UCataclysmAbilitySystemComponent::RendPercentStat, 20.0f},
		 {UCataclysmAbilitySystemComponent::RendSecondsStat, 6.0f}});
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDemonicRowsGroundDownTest,
	"Cataclysm.DemonicRows.GroundDownReachesARealRavagerFromItsRows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ravager_capstone_100` option 1, Ground Down: "Enemies within 4 metres of
 *  you have 15% reduced Movement Speed and 15% reduced Attack Speed." */
bool FCataclysmDemonicRowsGroundDownTest::RunTest(const FString&)
{
	return CataclysmDemonicRowsTest::WearsTheRows(
		*this, TEXT("Ravager"), FName(TEXT("Ravager_capstone_100")), 1,
		{{UCataclysmDebuffs::GroundDownMetresStat, 4.0f},
		 {UCataclysmDebuffs::GroundDownPercentStat, 15.0f}});
}

// ---------------------------------------------------------------------------
// Five Masochist rows that read the character's health or its stacks, each
// through its real row on a real Masochist. Issue #2119, third batch.
//
// THE STACKS ARE EARNED THE WAY THE GAME EARNS THEM. Bloodlust and Carnivore's
// Carnage come from real hits reaching the character's health, Carnage from a
// real creature's `HandleDeath`, and Sanguine Momentum from the two recorders
// `UCataclysmSkillTemplate::PayHealthCost` calls, in its order. Each count is
// asserted through `UCataclysmStacks::Held` as set-up before a reading, so a
// stack that was never granted fails there, named, and not as a bonus that
// looks too small.
// ---------------------------------------------------------------------------

namespace CataclysmStackRowTest
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using namespace CataclysmKeystoneRowTest;
	using Vital = UCataclysmVitalAttributeSet;

	void Take(FRealCharacter& Player, const TCHAR* Node, int32 Points)
	{
		FCataclysmPassiveAllocation Allocation;
		if (Points > 0)
		{
			Allocation.Add(FName(Node), Points);
		}
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	}

	bool Start(FAutomationTestBase& Test, UWorld* World, FRealCharacter& Player)
	{
		Player = Spawn(World);
		if (!Test.TestTrue(TEXT("a possessed Masochist with an effect table"),
						   Player.IsComplete()))
		{
			Test.AddError(TEXT("If the effect table is what is missing, run  python "
							   "tools/run_editor_python.py "
							   "tools/generate_datatable_assets.py"));
			return false;
		}
		return true;
	}

	/** Health so deep a run of small hits never moves its percentage a step. */
	void MakeHuge(FRealCharacter& Player)
	{
		Player.AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(),
													  1'000'000.0f);
		Player.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
													  1'000'000.0f);
	}

	/** A creature's hit on the Masochist that reached its health. */
	bool HitsHealth(ACataclysmEnemyCharacter* Creature, FRealCharacter& Player)
	{
		FCataclysmHitDelivery Blow;
		Blow.bCannotCriticallyStrike = true;
		FCataclysmDamageResult Resolved;
		UCataclysmSkillEffects::ApplyDirectDamage(Creature, Player.Character, 10.0f,
												  Blow, &Resolved);
		return Resolved.DealtToHealth > 0.0f;
	}

	/** SET-UP: the character holds exactly this many stacks of a kind. */
	bool Holds(FAutomationTestBase& Test, const FRealCharacter& Player,
			   ECataclysmStackKind Kind, int32 Expected)
	{
		return Test.TestEqual(
			*FString::Printf(TEXT("set-up: the Masochist holds %d %s"), Expected,
							 UCataclysmStacks::NameOf(Kind)),
			UCataclysmStacks::Held(Player.AbilitySystem, Kind), Expected);
	}

	FGameplayTagContainer MeleeTags()
	{
		FGameplayTagContainer Tags;
		const FGameplayTag Melee = FGameplayTag::RequestGameplayTag(
			FName(TEXT("Type.Melee")), /*ErrorIfNotFound=*/false);
		if (Melee.IsValid())
		{
			Tags.AddTag(Melee);
		}
		return Tags;
	}

	/** The spell damage "more" multiplier, as the character stands now. */
	float SpellMore(const FRealCharacter& Player)
	{
		const FCataclysmStatInputs* Inputs =
			Player.AbilitySystem->GetStatInputs(FName(TEXT("spell_damage")));
		return Inputs
			? UCataclysmStatPipeline::Evaluate(Inputs->Base, Inputs->Modifiers,
											   FGameplayTagContainer(),
											   Player.AbilitySystem->CurrentConditions())
				  .MoreMultiplier
			: -1.0f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmViciousOnslaughtTest,
	"Cataclysm.MasochistStackRows.ViciousOnslaughtRaisesARealMasochistsAttackDamageForEachFivePercentMissing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Masochist_basic_fc_a0` Vicious Onslaught: "+1% increased Attack Damage per
 *  point for every 5% of your maximum health that is missing." Twelve points,
 *  12% a whole step. Health is set on a real Masochist and the increases a blow
 *  carries are read through `AttackDamageIncreasesForSkill`. The figures avoid
 *  exact multiples of 5%, so no reading sits on a rounding boundary. */
bool FCataclysmViciousOnslaughtTest::RunTest(const FString&)
{
	using namespace CataclysmStackRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}

	Take(Player, TEXT("Masochist_basic_fc_a0"), 12);
	const auto AtHealth = [this, &Player](float Health, float& OutIncreases)
	{
		Player.AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(),
													  1'000.0f);
		Player.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), Health);
		OutIncreases =
			Player.AbilitySystem->AttackDamageIncreasesForSkill(FGameplayTagContainer());
		return TestEqual(*FString::Printf(TEXT("set-up: the Masochist is on %g of 1000"),
										  Health),
						 Player.AbilitySystem->GetNumericAttribute(
							 Vital::GetHealthAttribute()),
						 Health, 0.001f);
	};

	float Whole = 0.0f;
	float FourMissing = 0.0f;
	float TwentyFourMissing = 0.0f;
	float ThirtyOneMissing = 0.0f;
	if (!AtHealth(1'000.0f, Whole) || !AtHealth(960.0f, FourMissing)
		|| !AtHealth(760.0f, TwentyFourMissing) || !AtHealth(690.0f, ThirtyOneMissing))
	{
		return false;
	}
	TestEqual(TEXT("4% missing is no whole step: nothing"), FourMissing - Whole, 0.0f,
			  0.0001f);
	TestEqual(TEXT("24% missing is four steps: 48%"), TwentyFourMissing - Whole, 0.48f,
			  0.0001f);
	TestEqual(TEXT("31% missing is six steps: 72%"), ThirtyOneMissing - Whole, 0.72f,
			  0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBloodOfferingTest,
	"Cataclysm.MasochistStackRows.BloodOfferingRaisesARealMasochistsMeleeDamageForEachHitTaken",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Masochist_basic_fc_a1` Blood Offering: "Taking damage grants a stack of
 *  Bloodlust for 5 seconds, up to 5 stacks. Each stack gives +1% increased melee
 *  damage per point." Ten points: three real hits are 30% on a melee blow and
 *  nothing on one without the tag; eight hits stop at five stacks, 50%. */
bool FCataclysmBloodOfferingTest::RunTest(const FString&)
{
	using namespace CataclysmStackRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}
	const FGameplayTagContainer Melee = MeleeTags();
	ACataclysmEnemyCharacter* Creature = SpawnHostile(
		World, Player.Character->GetActorLocation() + FVector(6.0f * M, 0.0f, 0.0f));
	if (!TestEqual(TEXT("the melee tag exists"), Melee.Num(), 1)
		|| !TestNotNull(TEXT("a creature to hit the Masochist"), Creature))
	{
		return false;
	}

	Take(Player, TEXT("Masochist_basic_fc_a1"), 10);
	MakeHuge(Player);
	const auto Read = [&Player, &Melee]()
	{
		return TPair<float, float>(
			Player.AbilitySystem->AttackDamageIncreasesForSkill(Melee),
			Player.AbilitySystem->AttackDamageIncreasesForSkill(FGameplayTagContainer()));
	};
	if (!Holds(*this, Player, ECataclysmStackKind::Bloodlust, 0))
	{
		return false;
	}
	const TPair<float, float> Clean = Read();

	for (int32 Hit = 0; Hit < 3; ++Hit)
	{
		if (!TestTrue(TEXT("set-up: the hit reached the Masochist's health"),
					  HitsHealth(Creature, Player)))
		{
			return false;
		}
	}
	if (!Holds(*this, Player, ECataclysmStackKind::Bloodlust, 3))
	{
		return false;
	}
	const TPair<float, float> Three = Read();
	TestEqual(TEXT("three stacks: 30% increased melee damage"), Three.Key - Clean.Key,
			  0.30f, 0.0001f);
	TestEqual(TEXT("and nothing on a blow that is not melee"), Three.Value - Clean.Value,
			  0.0f, 0.0001f);

	for (int32 Hit = 0; Hit < 5; ++Hit)
	{
		if (!TestTrue(TEXT("set-up: the hit reached the Masochist's health"),
					  HitsHealth(Creature, Player)))
		{
			return false;
		}
	}
	if (!Holds(*this, Player, ECataclysmStackKind::Bloodlust, 5))
	{
		return false;
	}
	TestEqual(TEXT("eight hits hold five stacks: 50%"), Read().Key - Clean.Key, 0.50f,
			  0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCarnageTest,
	"Cataclysm.MasochistStackRows.CarnageMultipliesARealMasochistsMeleeDamageAfterAKillAboveSeventyFiveFervour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Masochist_keystone_fc_kA` Carnage: a kill while holding more than 75 Fervour
 *  grants a stack, and each stack is 3% more melee damage. A real creature's
 *  `HandleDeath` credits the possessed Masochist. A kill on an empty bar grants
 *  nothing; a kill on 80 grants one, and a melee blow is 3% more while a blow
 *  without the tag is unmoved. */
bool FCataclysmCarnageTest::RunTest(const FString&)
{
	using namespace CataclysmStackRowTest;
	using namespace CataclysmRavagerFervourTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}
	const FGameplayTagContainer Melee = MeleeTags();
	if (!TestEqual(TEXT("the melee tag exists"), Melee.Num(), 1))
	{
		return false;
	}

	Take(Player, TEXT("Masochist_keystone_fc_kA"), 1);
	const auto Kill = [World, &Player]()
	{
		ACataclysmEnemyCharacter* Victim = SpawnHostile(
			World, Player.Character->GetActorLocation() + FVector(3.0f * M, 0.0f, 0.0f));
		if (Victim)
		{
			Victim->HandleDeath();
		}
		return Victim != nullptr;
	};
	const auto Read = [&Player, &Melee]()
	{
		return TPair<float, float>(
			Player.AbilitySystem->AttackDamageMoreForSkill(Melee),
			Player.AbilitySystem->AttackDamageMoreForSkill(FGameplayTagContainer()));
	};

	if (!TestEqual(TEXT("set-up: the bar is empty"), FervourOf(Player), 0.0f, 0.001f)
		|| !TestTrue(TEXT("a creature killed on an empty bar"), Kill())
		|| !Holds(*this, Player, ECataclysmStackKind::Carnage, 0))
	{
		return false;
	}
	const TPair<float, float> Clean = Read();

	GiveFervour(Player, 80.0f);
	if (!TestTrue(TEXT("set-up: the Masochist holds more than 75 Fervour"),
				  FervourOf(Player) > 75.0f)
		|| !TestTrue(TEXT("a creature killed on 80"), Kill())
		|| !Holds(*this, Player, ECataclysmStackKind::Carnage, 1))
	{
		return false;
	}
	const TPair<float, float> One = Read();
	TestEqual(TEXT("one stack: a melee blow is 3% more"), One.Key / Clean.Key, 1.03f,
			  0.0001f);
	TestEqual(TEXT("and a blow that is not melee is unmoved"), One.Value / Clean.Value,
			  1.0f, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSanguineMomentumTest,
	"Cataclysm.MasochistStackRows.SanguineMomentumQuickensARealMasochistsSwingForEachHealthCostInARow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Masochist_basic_bt_b1` Sanguine Momentum: "Each health cost paid within 3
 *  seconds of the last grants a stack, up to 5 stacks. Each stack gives +1%
 *  increased attack speed per point." Six points. A payment is recorded
 *  through the two calls `PayHealthCost` makes, in its order; the first of a
 *  fight grants nothing. The interval is read through
 *  `UCataclysmBasicAttack::SecondsBetweenSwingsFor`, what the basic attack
 *  waits between swings. */
bool FCataclysmSanguineMomentumTest::RunTest(const FString&)
{
	using namespace CataclysmStackRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	if (!Start(*this, World, Player))
	{
		return false;
	}

	Take(Player, TEXT("Masochist_basic_bt_b1"), 6);
	const auto Pay = [&Player]()
	{
		UCataclysmStacks::NoteHealthCostPaid(Player.AbilitySystem);
		Player.AbilitySystem->NoteHealthCostPaid(10.0f);
	};
	const auto Interval = [&Player]()
	{
		return UCataclysmBasicAttack::SecondsBetweenSwingsFor(Player.AbilitySystem);
	};
	float Others = 0.0f;
	if (const FCataclysmStatInputs* Inputs =
			Player.AbilitySystem->GetStatInputs(FName(TEXT("attack_speed"))))
	{
		for (const FCataclysmStatModifier& Modifier : Inputs->Modifiers)
		{
			if (Modifier.Bucket == ECataclysmStatBucket::Increased
				&& Modifier.Condition == ECataclysmStatCondition::Always
				&& Modifier.Scale == ECataclysmStatScale::Fixed)
			{
				Others += Modifier.Value;
			}
		}
	}
	const auto Quicker = [Others](float Extra)
	{
		return (1.0f + (Others + Extra) / 100.0f) / (1.0f + Others / 100.0f);
	};

	const float Clean = Interval();
	Pay();
	if (!TestTrue(TEXT("set-up: the Masochist swings at all"), Clean > 0.0f)
		|| !Holds(*this, Player, ECataclysmStackKind::SanguineMomentum, 0))
	{
		return false;
	}
	TestEqual(TEXT("the first cost of a fight is not within 3 seconds of a last one"),
			  Interval(), Clean, 0.0001f);

	Pay();
	if (!Holds(*this, Player, ECataclysmStackKind::SanguineMomentum, 1))
	{
		return false;
	}
	TestEqual(TEXT("one stack: 6% increased attack speed"), Clean / Interval(),
			  Quicker(6.0f), 0.0001f);

	for (int32 More = 0; More < 5; ++More)
	{
		Pay();
	}
	if (!Holds(*this, Player, ECataclysmStackKind::SanguineMomentum, 5))
	{
		return false;
	}
	TestEqual(TEXT("seven costs in a row hold five stacks: 30%"), Clean / Interval(),
			  Quicker(30.0f), 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCarnivoreTest,
	"Cataclysm.MasochistStackRows.CarnivoreGivesARealMasochistUnlimitedCarnageFromHitsTaken",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Masochist_capstone_200` option 2, Carnivore: "Every hit you take grants a
 * stack of Carnage. Carnage has no maximum, each stack grants 2% more damage,
 * and each stack lasts 1 second longer for every 10 Fervour you hold." The last
 * clause is the tree rework the project owner approved on 2026-11-24, a fifth
 * row on `carnage_stack_seconds`; how long a stack lasts is
 * `Cataclysm.Carnivore.*`. This test reads the first three clauses.
 *
 * The tree is filled to 200 with BASIC nodes only, because every Masochist
 * "more" row outside this option is on a keystone or a capstone. The attack and
 * spell multipliers therefore read exactly 1 with no Carnage and 1.24 with
 * twelve stacks, on blows with no tags. Hits taken before the option is chosen
 * grant no Carnage. Twelve is more than Carnage's own cap of five, which is
 * what the no-maximum row changes.
 */
bool FCataclysmCarnivoreTest::RunTest(const FString&)
{
	using namespace CataclysmStackRowTest;
	FScopedPlayerClass AsMasochist(TEXT("Masochist"));
	if (!TestTrue(TEXT("the class console variable exists"), AsMasochist.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealCharacter Player;
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	ACataclysmEnemyCharacter* Creature = nullptr;
	if (!Start(*this, World, Player)
		|| !TestNotNull(TEXT("the node table loads"), NodeTable))
	{
		return false;
	}
	Creature = SpawnHostile(
		World, Player.Character->GetActorLocation() + FVector(6.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("a creature to hit the Masochist"), Creature))
	{
		return false;
	}

	const FName Capstone(TEXT("Masochist_capstone_200"));
	FCataclysmPassiveAllocation Allocation;
	int32 Filled = 0;
	for (const TPair<FName, uint8*>& Pair : NodeTable->GetRowMap())
	{
		const auto* Row = reinterpret_cast<const FCataclysmPassiveNodeRow*>(Pair.Value);
		if (Filled >= 200 || Row->Tree != TEXT("Masochist") || Row->Kind != TEXT("basic")
			|| Row->MaxPoints <= 0)
		{
			continue;
		}
		const int32 Points = FMath::Min(Row->MaxPoints, 200 - Filled);
		Allocation.Add(Pair.Key, Points);
		Filled += Points;
	}
	if (!TestEqual(TEXT("set-up: the Masochist's basic nodes hold 200 points"), Filled,
				   200))
	{
		return false;
	}
	Allocation.Add(Capstone, 1);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	MakeHuge(Player);

	const auto Read = [&Player]()
	{
		return TPair<float, float>(
			Player.AbilitySystem->AttackDamageMoreForSkill(FGameplayTagContainer()),
			SpellMore(Player));
	};

	// THE CONTROL: without the option, a hit grants no Carnage.
	if (!TestTrue(TEXT("set-up: the hit reached the Masochist's health"),
				  HitsHealth(Creature, Player))
		|| !Holds(*this, Player, ECataclysmStackKind::Carnage, 0))
	{
		return false;
	}

	FString Refusal;
	if (!TestTrue(TEXT("Carnivore can be chosen"),
				  Player.State->ChoosePassiveOption(Capstone, 2, Refusal)))
	{
		AddError(FString::Printf(TEXT("Refused: %s"), *Refusal));
		return false;
	}
	Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	MakeHuge(Player);

	const TPair<float, float> Clean = Read();
	TestEqual(TEXT("no Carnage: attack damage is 1x more"), Clean.Key, 1.0f, 0.0001f);
	TestEqual(TEXT("and spell damage 1x more"), Clean.Value, 1.0f, 0.0001f);

	for (int32 Hit = 0; Hit < 12; ++Hit)
	{
		if (!TestTrue(TEXT("set-up: the hit reached the Masochist's health"),
					  HitsHealth(Creature, Player)))
		{
			return false;
		}
	}
	if (!Holds(*this, Player, ECataclysmStackKind::Carnage, 12))
	{
		return false;
	}
	const TPair<float, float> Twelve = Read();
	TestEqual(TEXT("twelve stacks: attack damage is 1.24x more"), Twelve.Key, 1.24f,
			  0.0001f);
	TestEqual(TEXT("and spell damage 1.24x more"), Twelve.Value, 1.24f, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDemonicRowsNothingWastedTest,
	"Cataclysm.DemonicRows.NothingWastedReachesARealRavagerFromItsRow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ravager_capstone_50` option 2, Nothing Wasted: "Damage your Armor and
 *  Damage Reduction remove is added to your next melee attack, up to 100% of
 *  that attack's damage." */
bool FCataclysmDemonicRowsNothingWastedTest::RunTest(const FString&)
{
	return CataclysmDemonicRowsTest::WearsTheRows(
		*this, TEXT("Ravager"), FName(TEXT("Ravager_capstone_50")), 2,
		{{UCataclysmAbilitySystemComponent::MitigatedAddedCapStat, 100.0f}});
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDemonicRowsSharedBloodTest,
	"Cataclysm.DemonicRows.SharedBloodReachesARealRitualistFromItsRow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ritualist_capstone_50` option 1, Shared Blood: "Your minions each have 20%
 *  of your Maximum Energy Shield as their own, and it recharges when yours
 *  does." */
bool FCataclysmDemonicRowsSharedBloodTest::RunTest(const FString&)
{
	return CataclysmDemonicRowsTest::WearsTheRows(
		*this, TEXT("Ritualist"), FName(TEXT("Ritualist_capstone_50")), 1,
		{{UCataclysmRegeneration::SharedBloodStat, 20.0f}});
}

// ---------------------------------------------------------------------------
// Five Ravager rows that ask how many enemies stand within 4 metres, each
// shown through its real row. Issue #1755.
//
// EACH OF THESE HAD A ROW AND NO TEST OF WHAT IT DOES. Weight of the Axe,
// Onset, Unbreaking, In Among Them and Wade In were authored by rows whose
// condition or scale counts enemies in reach, and the counting was tested only
// with other nodes' rows or with the stat given by hand. A row with the wrong
// condition value, the wrong reach or the wrong bucket passed everything.
//
// A BODY IS PLACED RATHER THAN A COUNT STATED, for the reason the Unstoppable
// test gives: the game measures who is near, and a test that supplies the
// count proves nothing about the measuring. Each reading goes through the
// function a blow calls: `AttackDamageIncreasesForSkill` and
// `AttackDamageMoreForSkill` for the attacker, `StatForSkill` for
// `damage_taken` and `armor` as `DefenderStat` asks for them, and
// `StatAppliedTo` for spell damage, which a Ravager holds none of by default.
// ---------------------------------------------------------------------------

namespace CataclysmReachRowTest
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using namespace CataclysmKeystoneRowTest;

	/** Where the Nth body within reach stands: two metres off, on its own axis
	 *  or diagonal, so no two spawns overlap and none is refused. */
	FVector NearSpot(const FRealCharacter& Player, int32 Index)
	{
		static const FVector Directions[] = {
			FVector(1.0f, 0.0f, 0.0f), FVector(0.0f, 1.0f, 0.0f),
			FVector(-1.0f, 0.0f, 0.0f), FVector(0.0f, -1.0f, 0.0f)};
		return Player.Character->GetActorLocation()
			+ Directions[Index % 4] * (2.0f * M);
	}

	/** A body ten metres off: in the world, and not within four. */
	FVector FarSpot(const FRealCharacter& Player)
	{
		return Player.Character->GetActorLocation()
			+ FVector(10.0f * M, 10.0f * M, 0.0f);
	}

	/** Spend points, or give them all back when `Points` is empty. */
	void Take(FRealCharacter& Player, const FCataclysmPassiveAllocation& Points)
	{
		Player.State->SetPassiveAllocation(Points, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	}

	/** The attack damage increases a blow sees, as a fraction. */
	float Increases(const FRealCharacter& Player)
	{
		return Player.AbilitySystem->AttackDamageIncreasesForSkill(
			FGameplayTagContainer());
	}

	/** A possessed Ravager with the effect table, or false with the reason. */
	bool Ready(FAutomationTestBase& Test, const FRealCharacter& Player)
	{
		if (!Test.TestTrue(TEXT("a possessed Ravager with an effect table"),
						   Player.IsComplete()))
		{
			Test.AddError(TEXT("If the effect table is what is missing, run  python "
							   "tools/run_editor_python.py "
							   "tools/generate_datatable_assets.py"));
			return false;
		}
		return true;
	}

	/**
	 * The shared shape of Weight of the Axe and Onset, whose sentences are the
	 * same: "+2% increased Attack Damage per point while an enemy is within 4
	 * metres." Full points; nothing near, a body ten metres off, a body two
	 * metres off; then the points given back with the body still near.
	 */
	bool AnEnemyNearRaisesAttackDamage(FAutomationTestBase& Test,
									   const TCHAR* NodeName, int32 Points,
									   float ExpectedFraction)
	{
		FScopedPlayerClass AsRavager(TEXT("Ravager"));
		if (!Test.TestTrue(TEXT("the class console variable exists"),
						   AsRavager.IsUsable()))
		{
			return false;
		}
		UWorld* World = MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };

		FRealCharacter Player = Spawn(World);
		if (!Ready(Test, Player))
		{
			return false;
		}

		const FName Node(NodeName);
		const TArray<const FCataclysmPassiveEffectRow*> Effects =
			UCataclysmPassiveTree::EffectsFor(Player.EffectTable, Node);
		if (!Test.TestEqual(TEXT("the node has one row"), Effects.Num(), 1))
		{
			return false;
		}

		const float Unspent = Increases(Player);
		FCataclysmPassiveAllocation Allocation;
		Allocation.Add(Node, Points);
		Take(Player, Allocation);

		Test.TestEqual(TEXT("with nothing near, the points grant nothing"),
					   Increases(Player) - Unspent, 0.0f, 0.0001f);

		SpawnHostile(World, FarSpot(Player));
		Test.TestEqual(TEXT("a body ten metres off is not within four, so still "
							"nothing"),
					   Increases(Player) - Unspent, 0.0f, 0.0001f);

		if (!Test.TestNotNull(TEXT("a body two metres off"),
							  SpawnHostile(World, NearSpot(Player, 0))))
		{
			return false;
		}
		Test.TestEqual(*FString::Printf(TEXT("with an enemy two metres off, %d "
											 "points add %.2f to attack damage"),
										Points, ExpectedFraction),
					   Increases(Player) - Unspent, ExpectedFraction, 0.0001f);

		SpawnHostile(World, NearSpot(Player, 1));
		Test.TestEqual(TEXT("and a second enemy adds nothing more: the sentence "
							"asks for an enemy, not each one"),
					   Increases(Player) - Unspent, ExpectedFraction, 0.0001f);

		Take(Player, FCataclysmPassiveAllocation());
		Test.TestEqual(TEXT("with the points given back, the enemies near are "
							"worth nothing"),
					   Increases(Player) - Unspent, 0.0f, 0.0001f);
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveWeightOfTheAxeOnARealCharacterTest,
	"Cataclysm.ReachRows.WeightOfTheAxeRaisesARealRavagersAttackDamageOnlyWithAnEnemyNear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ravager_basic_spine_003` Weight of the Axe: "+2% increased Attack Damage per
 *  point while an enemy is within 4 metres." Twelve points, so 24%. */
bool FCataclysmPassiveWeightOfTheAxeOnARealCharacterTest::RunTest(const FString&)
{
	return CataclysmReachRowTest::AnEnemyNearRaisesAttackDamage(
		*this, TEXT("Ravager_basic_spine_003"), 12, 0.24f);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveOnsetOnARealCharacterTest,
	"Cataclysm.ReachRows.OnsetIgnoresFivePercentOfArmourAPointOnTheFirstHitAgainstEachEnemy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ravager_basic_d_a0` Onset: "Your first hit against each enemy ignores 5% of
 *  its Armor per point." Ten points, so half. The Ravager tree rework of
 *  2026-11-24; until then "+2% increased Attack Damage per point while an enemy
 *  is within 4 metres", a copy of Weight of the Axe, which this test measured
 *  with an enemy placed near. Read out of the tables through the tree's own
 *  accumulation and the stat pipeline, with the strike history stated: armour
 *  penetration is asked while a hit is priced, with the character struck, and
 *  `Cataclysm.StatExemption.AConditionedRowIsJudgedWhereEachOfTheseStatsIsUsed`
 *  measures that ask. Not under the reach group's helper any more, which places
 *  bodies near: this row asks about the target, not the crowd. */
bool FCataclysmPassiveOnsetOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmFourRowsReadTest;

	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable)
		|| !TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	const FCataclysmPassiveEffectRow* Row =
		RowFor(EffectTable, TEXT("Ravager_basic_d_a0"), 0, TEXT("armor_penetration"));
	if (!TestNotNull(TEXT("Onset has an armour penetration row"), Row))
	{
		return false;
	}
	TestEqual(TEXT("stated flat"), Row->ValueKind, FString(TEXT("flat")));
	TestEqual(TEXT("of five a point"), Row->ValuePerPoint, 5.0f);
	TestEqual(TEXT("on a target not yet struck"), Row->Condition,
			  FString(TEXT("target_not_yet_struck_by_you")));

	TMap<FName, TArray<FCataclysmStatModifier>> Out;
	const TArray<FCataclysmStatModifier>* Penetration = Granted(
		Out, NodeTable, EffectTable, TEXT("Ravager_basic_d_a0"), 10, 0, TEXT("armor_penetration"));
	if (!TestNotNull(TEXT("ten points of Onset grant armour penetration"), Penetration))
	{
		return false;
	}
	const auto IgnoredWhen = [Penetration](bool bKnown, bool bStruck)
	{
		FCataclysmStatConditions State;
		State.bTargetStrikeHistoryKnown = bKnown;
		State.bTargetStruckByYou = bStruck;
		return UCataclysmStatPipeline::Evaluate(0.0f, *Penetration, FGameplayTagContainer(), State).Final;
	};
	TestEqual(TEXT("**the first hit on an enemy ignores half its armour**"), IgnoredWhen(true, false), 50.0f,
			  0.001f);
	TestEqual(TEXT("**a later hit on the same enemy ignores none**"), IgnoredWhen(true, true), 0.0f, 0.001f);
	TestEqual(TEXT("and a lookup with no target in hand ignores none"), IgnoredWhen(false, false), 0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveUnbreakingOnARealCharacterTest,
	"Cataclysm.ReachRows.UnbreakingCutsTheDamageARealRavagerTakesOnlyWithThreeEnemiesNear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_keystone_a_kA` Unbreaking: "You take 15% less damage while three or
 * more enemies are within 4 metres of you."
 *
 * TWO NEAR IS THE CONTROL THAT MATTERS. A row asking for one enemy instead of
 * three passes a test that only places three. `damage_taken` is read as
 * `DefenderStat` reads it for every hit, from the attribute's own figure.
 */
bool FCataclysmPassiveUnbreakingOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmReachRowTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!Ready(*this, Player))
	{
		return false;
	}

	const FName Node(TEXT("Ravager_keystone_a_kA"));
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	Take(Player, Allocation);

	const auto Taken = [&Player]()
	{
		return Player.AbilitySystem->StatForSkill(
			FName(UCataclysmDamageCalculation::DamageTakenStat),
			FGameplayTagContainer(),
			Player.AbilitySystem->GetNumericAttribute(
				UCataclysmCombatAttributeSet::GetDamageTakenAttribute()));
	};

	const float Alone = Taken();
	if (!TestTrue(TEXT("damage taken reads a figure to cut"), Alone > 0.0f))
	{
		return false;
	}

	SpawnHostile(World, NearSpot(Player, 0));
	SpawnHostile(World, NearSpot(Player, 1));
	TestEqual(TEXT("two enemies near are not three, so nothing is cut"),
			  Taken(), Alone, 0.001f);

	if (!TestNotNull(TEXT("a third enemy two metres off"),
					 SpawnHostile(World, NearSpot(Player, 2))))
	{
		return false;
	}
	TestEqual(TEXT("with three near, a Ravager takes 15% less"),
			  Taken(), Alone * 0.85f, 0.001f);

	Take(Player, FCataclysmPassiveAllocation());
	TestEqual(TEXT("and with the point given back, three near cut nothing"),
			  Taken(), Alone, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveInAmongThemOnARealCharacterTest,
	"Cataclysm.ReachRows.InAmongThemMultipliesARealRavagersDamageForEachEnemyNear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_keystone_d_kB` In Among Them: "You deal 2% more damage for each
 * enemy within 4 metres of you." Two rows, attack damage and spell damage,
 * each "more", scaled by the enemies in reach.
 *
 * MORE, NOT INCREASED: each reading is a MULTIPLIER, and one enemy against
 * three shows it counts bodies rather than asking for one.
 */
bool FCataclysmPassiveInAmongThemOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmReachRowTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!Ready(*this, Player))
	{
		return false;
	}

	const FName Node(TEXT("Ravager_keystone_d_kB"));
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Node, 1);
	Take(Player, Allocation);

	const auto AttackMore = [&Player]()
	{
		return Player.AbilitySystem->AttackDamageMoreForSkill(FGameplayTagContainer());
	};
	// SPELL DAMAGE AS A MULTIPLIER, THROUGH A READ THAT COUNTS ENEMIES IN REACH.
	// `StatAppliedTo` never counts them, so every per-enemy-in-reach row reads
	// zero there; a skill's spell damage goes through `StatForSkill`, which does.
	// `MultiplierForStatAgainst` builds the same state and returns the increases
	// and the "more" product, so the ratio holds whatever base is recorded.
	const auto Spell = [&Player]()
	{
		return Player.AbilitySystem->MultiplierForStatAgainst(
			FName(TEXT("spell_damage")), FGameplayTagContainer(), nullptr);
	};

	const float AttackAlone = AttackMore();
	const float SpellAlone = Spell();
	if (!TestTrue(TEXT("readings to compare"), AttackAlone > 0.0f && SpellAlone > 0.0f))
	{
		return false;
	}

	if (!TestNotNull(TEXT("one enemy two metres off"),
					 SpawnHostile(World, NearSpot(Player, 0))))
	{
		return false;
	}
	TestEqual(TEXT("one enemy near: attack damage is 2% more"),
			  AttackMore() / AttackAlone, 1.02f, 0.0001f);
	TestEqual(TEXT("and spell damage is 2% more"), Spell() / SpellAlone, 1.02f,
			  0.0001f);

	SpawnHostile(World, NearSpot(Player, 1));
	SpawnHostile(World, NearSpot(Player, 2));
	SpawnHostile(World, FarSpot(Player));
	TestEqual(TEXT("three near and one ten metres off: 6% more, the far one not "
				   "counted"),
			  AttackMore() / AttackAlone, 1.06f, 0.0001f);
	TestEqual(TEXT("and spell damage 6% more too"), Spell() / SpellAlone, 1.06f,
			  0.0001f);

	Take(Player, FCataclysmPassiveAllocation());
	TestEqual(TEXT("with the point given back, the enemies near add nothing"),
			  AttackMore() / AttackAlone, 1.0f, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveWadeInOnARealCharacterTest,
	"Cataclysm.ReachRows.WadeInGrantsARealRavagerArmourAndAttackDamageForEachEnemyNear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_capstone_25` option 1, Wade In: "Each enemy within 4 metres of you
 * grants 3% increased Armor and 2% more Attack Damage." "3% increased Attack
 * Damage" until the Ravager tree rework of 2026-11-24, which moved the vows'
 * damage clauses to "more".
 *
 * THE TREE IS FILLED TO THE CAPSTONE'S THRESHOLD, and whatever those 25 points
 * grant is on both sides of every comparison: each reading here is the option
 * CHOSEN against the same points with NO option chosen, at the same enemies.
 * That leaves only the option's rows, even where a filled node also counts
 * enemies near.
 */
bool FCataclysmPassiveWadeInOnARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmReachRowTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!Ready(*this, Player))
	{
		return false;
	}
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable))
	{
		return false;
	}

	const FName Capstone(TEXT("Ravager_capstone_25"));
	FCataclysmPassiveAllocation Unchosen;
	int32 Filled = 0;
	const int32 Threshold = CataclysmDemonicRowsTest::FillClassTreeToOpen(
		NodeTable, TEXT("Ravager"), Capstone, Unchosen, Filled);
	if (!TestTrue(TEXT("the capstone states a threshold"), Threshold > 0)
		|| !TestEqual(TEXT("and the tree holds it"), Filled, Threshold))
	{
		return false;
	}
	Unchosen.Add(Capstone, 1);
	FCataclysmPassiveAllocation Chosen = Unchosen;
	Chosen.SetChosenOption(Capstone, 1);

	// ARMOUR AS A HIT READS IT: `UCataclysmDamageCalculation` asks
	// `StatForSkill` for "armor" with the attribute as its fallback, and that read
	// counts enemies in reach. `StatAppliedTo`, which this test used first, never
	// counts them, so the row read zero there.
	const auto Armour = [&Player]()
	{
		return Player.AbilitySystem->StatForSkill(
			FName(TEXT("armor")), FGameplayTagContainer(),
			Player.AbilitySystem->GetNumericAttribute(
				UCataclysmCombatAttributeSet::GetArmorAttribute()));
	};

	// WHAT OPTION 1 ADDS, AS THINGS STAND: to attack damage as a multiplier, the
	// "more" its row has carried since the Ravager tree rework of 2026-11-24, and
	// to armour as a hit reads it.
	const auto AttackMore = [&Player]()
	{
		return Player.AbilitySystem->AttackDamageMoreForSkill(FGameplayTagContainer());
	};
	const auto OptionAdds = [&]()
	{
		Take(Player, Unchosen);
		const float AttackWithout = AttackMore();
		const float ArmourWithout = Armour();
		Take(Player, Chosen);
		return TPair<float, float>(AttackWithout > 0.0f ? AttackMore() / AttackWithout : -1.0f,
								   Armour() - ArmourWithout);
	};

	const TPair<float, float> None = OptionAdds();
	TestEqual(TEXT("with nothing near, Wade In multiplies attack damage by nothing"),
			  None.Key, 1.0f, 0.0001f);
	TestEqual(TEXT("and adds no armour"), None.Value, 0.0f, 0.001f);

	SpawnHostile(World, FarSpot(Player));
	if (!TestNotNull(TEXT("one enemy two metres off"),
					 SpawnHostile(World, NearSpot(Player, 0))))
	{
		return false;
	}
	const TPair<float, float> One = OptionAdds();
	TestEqual(TEXT("one near, and one ten metres off: 2% more attack damage"),
			  One.Key, 1.02f, 0.0001f);
	if (!TestTrue(TEXT("and some armour"), One.Value > 0.0f))
	{
		return false;
	}

	SpawnHostile(World, NearSpot(Player, 1));
	const TPair<float, float> Two = OptionAdds();
	TestEqual(TEXT("two near: 4% more attack damage, 2% for each"),
			  Two.Key, 1.04f, 0.0001f);
	TestEqual(TEXT("and twice the armour one enemy gave, since each grants 3%"),
			  Two.Value, 2.0f * One.Value, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// The last six Demonic options built engine first, issue #1515. Their engine
// entries each said the rows change must add a test that wears the real row.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDemonicRowsNowhereToRunTest,
	"Cataclysm.DemonicRows.NowhereToRunReachesARealRavagerFromItsRow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ravager_capstone_200` option 1, Nowhere to Run: "Enemies within 8 metres of
 *  you cannot move away from you. They may move toward you or around you, but
 *  not further away. Your Fervour does not decay while any enemy is held this
 *  way, and you deal 2% more damage for each enemy within 8 metres of you."
 *
 *  THE LAST CLAUSE IS THE RAVAGER TREE REWORK'S OF 2026-11-24, the tier's option
 *  that scales with the core count: two "more" rows, attack and spell damage,
 *  scaled by the enemies within eight metres. They are checked here as
 *  authored and evaluated with the distances stated; the flat radius is worn
 *  by the shared helper as before. */
bool FCataclysmDemonicRowsNowhereToRunTest::RunTest(const FString&)
{
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		return false;
	}
	for (const TCHAR* Stat : {TEXT("attack_damage"), TEXT("spell_damage")})
	{
		const FCataclysmPassiveEffectRow* Row =
			CataclysmFourRowsReadTest::RowFor(EffectTable, TEXT("Ravager_capstone_200"), 1, Stat);
		if (!TestNotNull(*FString::Printf(TEXT("Nowhere to Run has a %s row"), Stat), Row))
		{
			return false;
		}
		TestEqual(TEXT("in the more bucket"), Row->ValueKind, FString(TEXT("more")));
		TestEqual(TEXT("of two"), Row->ValuePerPoint, 2.0f);
		TestEqual(TEXT("scaled by the enemies in reach"), Row->Scale, FString(TEXT("enemies_in_reach")));
		TestEqual(TEXT("within eight metres"), Row->ReachMetres, 8.0f);
		FCataclysmStatModifier Built;
		Built.Bucket = ECataclysmStatBucket::More;
		Built.Source = ECataclysmModifierSource::PassiveKeystone;
		Built.Value = Row->ValuePerPoint;
		Built.Scale = ECataclysmStatScale::PerEnemyInReach;
		Built.ScaleStep = Row->ScaleStep;
		Built.ReachMetres = Row->ReachMetres;
		FCataclysmStatConditions State;
		State.HostileDistancesMetres = {2.0f, 7.5f, 9.0f};
		TestEqual(TEXT("two held within eight and one at nine: 4% more"),
				  UCataclysmStatPipeline::Evaluate(100.0f, {Built}, FGameplayTagContainer(), State).MoreMultiplier,
				  1.04f, 0.001f);
	}
	return CataclysmDemonicRowsTest::WearsTheRows(
		*this, TEXT("Ravager"), FName(TEXT("Ravager_capstone_200")), 1,
		{{UCataclysmDebuffs::NowhereToRunMetresStat, 8.0f}}, /*OtherRows=*/2);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDemonicRowsBothHandsFullTest,
	"Cataclysm.DemonicRows.BothHandsFullReachesARealRavagerFromItsRow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ravager_capstone_200` option 2, Both Hands Full: "You may hold a two-handed
 *  weapon in each hand. Both contribute their damage, their affixes and their
 *  sockets." A flag of 1. */
bool FCataclysmDemonicRowsBothHandsFullTest::RunTest(const FString&)
{
	return CataclysmDemonicRowsTest::WearsTheRows(
		*this, TEXT("Ravager"), FName(TEXT("Ravager_capstone_200")), 2,
		{{UCataclysmEquipmentComponent::BothHandsFullStat, 1.0f}});
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDemonicRowsShoulderThroughTest,
	"Cataclysm.DemonicRows.ShoulderThroughReachesARealRavagerFromItsRow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ravager_capstone_100` option 3, Shoulder Through: "Moving into an enemy
 *  pushes it aside and deals your melee damage to it." A flag of 1. */
bool FCataclysmDemonicRowsShoulderThroughTest::RunTest(const FString&)
{
	return CataclysmDemonicRowsTest::WearsTheRows(
		*this, TEXT("Ravager"), FName(TEXT("Ravager_capstone_100")), 3,
		{{UCataclysmShoulderThrough::Stat, 1.0f}});
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDemonicRowsFollowThroughTest,
	"Cataclysm.DemonicRows.FollowThroughReachesARealRavagerFromItsRow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ravager_keystone_b_kB` Follow Through: "Killing an enemy with a melee attack
 *  immediately repeats that attack at no cost, no more than once every 3
 *  seconds." */
bool FCataclysmDemonicRowsFollowThroughTest::RunTest(const FString&)
{
	return CataclysmDemonicRowsTest::WearsTheRows(
		*this, TEXT("Ravager"), FName(TEXT("Ravager_keystone_b_kB")), 0,
		{{UCataclysmFollowThrough::EverySecondsStat, 3.0f}});
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDemonicRowsASecondSelfTest,
	"Cataclysm.DemonicRows.ASecondSelfReachesARealRitualistFromItsRow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ritualist_capstone_200` option 1, A Second Self: "The minion you have held
 *  longest becomes your equal: it has your Maximum Health, your Spell Damage
 *  and your Area of Effect, and reserves twice the Fervour it would. When it is
 *  gone, the next longest-held takes its place." A flag of 1. */
bool FCataclysmDemonicRowsASecondSelfTest::RunTest(const FString&)
{
	return CataclysmDemonicRowsTest::WearsTheRows(
		*this, TEXT("Ritualist"), FName(TEXT("Ritualist_capstone_200")), 1,
		{{UCataclysmSecondSelf::Stat, 1.0f}});
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDemonicRowsChorusTest,
	"Cataclysm.DemonicRows.ChorusReachesARealRitualistFromItsRow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Ritualist_capstone_200` option 3, Chorus: "Your minions repeat each skill you
 *  cast, dealing 30% of its damage." A flag of 1; the 30% is
 *  `UCataclysmChorus::SharePercent`, not a row. */
bool FCataclysmDemonicRowsChorusTest::RunTest(const FString&)
{
	return CataclysmDemonicRowsTest::WearsTheRows(
		*this, TEXT("Ritualist"), FName(TEXT("Ritualist_capstone_200")), 3,
		{{UCataclysmChorus::Stat, 1.0f}});
}

// ---------------------------------------------------------------------------
// Set Stance's engine half: a knockback asks the target whether it may be
// knocked back. Issue #1755.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmKnockbackSuppressedTest,
	"Cataclysm.SetStance.AKnockbackMovesARavagerAloneAndNotOneWithAnEnemyNear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `knockback_suppressed` given by hand, carrying the condition its row will:
 * an enemy within 4 metres. Issue #1755.
 *
 * THE CONDITION IS THE POINT. A flag with no condition would be read off an
 * attribute as easily, and would pass a test that only placed an enemy near.
 * So the same flag, on the same character, must let a knockback land while the
 * only hostile body is the shover six metres off, and refuse it once a second
 * one stands two metres away. That can only be the pipeline being asked.
 *
 * THE ROW ITSELF, AND ITS "AT 4 POINTS", COME WITH THE ROWS CHANGE, which must
 * add a test that wears it.
 */
bool FCataclysmKnockbackSuppressedTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;
	using namespace CataclysmKeystoneRowTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager"), Player.Character && Player.AbilitySystem))
	{
		return false;
	}

	FCataclysmStatModifier Held;
	Held.Bucket = ECataclysmStatBucket::Flat;
	Held.Source = ECataclysmModifierSource::PassiveKeystone;
	Held.Value = 1.0f;
	Held.Condition = ECataclysmStatCondition::EnemiesInReachAtLeast;
	Held.ConditionValue = 1.0f;
	Held.ReachMetres = 4.0f;
	TMap<FName, FCataclysmStatInputs> Inputs;
	Inputs.FindOrAdd(FName(UCataclysmSkillEffects::KnockbackSuppressedStat))
		.Modifiers = {Held};
	Player.AbilitySystem->SetStatInputs(MoveTemp(Inputs));

	ACataclysmEnemyCharacter* Shover = SpawnHostile(
		World, Player.Character->GetActorLocation() + FVector(-6.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("a shover six metres off, outside the four"), Shover))
	{
		return false;
	}

	const FVector Before = Player.Character->GetActorLocation();
	TestTrue(TEXT("with no enemy within four metres, the knockback lands"),
			 UCataclysmSkillEffects::ApplyKnockback(Shover, Player.Character, 150.0f));
	const FVector Moved = Player.Character->GetActorLocation();
	TestTrue(TEXT("and the Ravager was moved"),
			 FVector::Dist2D(Before, Moved) > 1.0f);

	if (!TestNotNull(TEXT("a second enemy two metres off"),
					 SpawnHostile(World, Moved + FVector(0.0f, 2.0f * M, 0.0f))))
	{
		return false;
	}
	TestFalse(TEXT("with an enemy within four metres, the knockback is refused"),
			  UCataclysmSkillEffects::ApplyKnockback(Shover, Player.Character, 150.0f));
	TestTrue(TEXT("and the Ravager stays where it stood"),
			 static_cast<float>(FVector::Dist2D(Moved,
												Player.Character->GetActorLocation()))
				 < 1.0f);
	return true;
}

// ---------------------------------------------------------------------------
// The two "At 4 points:" clauses, each from its real row. Issue #1755.
// ---------------------------------------------------------------------------

namespace CataclysmAtPointsRowTest
{
	using namespace CataclysmPassiveTest;
	using namespace CataclysmFourRowTest;

	/** Points in one node, or none when `Points` is zero. */
	void Take(FRealCharacter& Player, const TCHAR* Node, int32 Points)
	{
		FCataclysmPassiveAllocation Allocation;
		if (Points > 0)
		{
			Allocation.Add(FName(Node), Points);
		}
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.AbilitySystem);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmScarredPlateAtFourPointsTest,
	"Cataclysm.AtPointsRows.ScarredPlateGrantsARealRavagerItsCrowdControlResistanceFromFourPointsOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_basic_spine_008` Scarred Plate: "+2% increased Armor per point. At
 * 4 points: +10% Crowd Control Resistance." Until the Ravager tree rework of
 * 2026-11-24, "+1.5% increased Armor per point. At 4 points: +5% increased Crowd
 * Control Resistance"; the clause is flat points now, the owner's ruling that
 * crowd control resistance nodes give points.
 *
 * UNCONDITIONED, SO THE ATTRIBUTE CARRIES IT, and the attribute is what
 * `AfterCrowdControlResistance` starts from. Nothing at three points, ten points
 * at four, and still ten at eight rather than twenty or eighty. Each reading is
 * against the same Ravager with no points. The class line carries no increases
 * to this stat, so the ten arrive whole.
 */
bool FCataclysmScarredPlateAtFourPointsTest::RunTest(const FString&)
{
	using namespace CataclysmAtPointsRowTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"), Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py tools/generate_datatable_assets.py"));
		return false;
	}

	const TCHAR* const Node = TEXT("Ravager_basic_spine_008");
	const auto Resistance = [&Player]()
	{
		return Player.AbilitySystem->GetNumericAttribute(
			UCataclysmCombatAttributeSet::GetCrowdControlResistanceAttribute());
	};

	Take(Player, Node, 0);
	const float None = Resistance();
	if (!TestTrue(TEXT("a Ravager's class line gives resistance to raise"), None > 0.0f))
	{
		return false;
	}

	Take(Player, Node, 3);
	TestEqual(TEXT("at three points the clause grants nothing"), Resistance(), None,
			  0.001f);

	Take(Player, Node, 4);
	TestEqual(TEXT("at four points the resistance is ten points higher"), Resistance(),
			  None + 10.0f, 0.001f);

	Take(Player, Node, 8);
	TestEqual(TEXT("and at eight still ten, not per point"), Resistance(),
			  None + 10.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSetStanceAtFourPointsTest,
	"Cataclysm.AtPointsRows.SetStanceKeepsARealRavagerFromBeingKnockedBackFromFourPointsWithAnEnemyNear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Ravager_basic_spine_006` Set Stance: "+1% Damage Reduction per point. At 4
 * points: you cannot be knocked back while an enemy is within 4 metres." (The
 * first clause was "+1% increased" until the Ravager tree rework of 2026-11-24;
 * this test is about the second and reads nothing of the first.)
 *
 * THE SAME ENEMY TWO METRES OFF IN ALL THREE READINGS but the last, so the
 * points decide the first two and the enemy the third: three points, knocked
 * back; four, not; four with the near enemy gone, knocked back again.
 */
bool FCataclysmSetStanceAtFourPointsTest::RunTest(const FString&)
{
	using namespace CataclysmAtPointsRowTest;
	using namespace CataclysmKeystoneRowTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"), Player.IsComplete()))
	{
		AddError(TEXT("If the effect table is what is missing, run  python "
					  "tools/run_editor_python.py tools/generate_datatable_assets.py"));
		return false;
	}

	const TCHAR* const Node = TEXT("Ravager_basic_spine_006");
	ACataclysmEnemyCharacter* Shover = SpawnHostile(
		World, Player.Character->GetActorLocation() + FVector(-6.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Near = SpawnHostile(
		World, Player.Character->GetActorLocation() + FVector(0.0f, 2.0f * M, 0.0f));
	if (!TestNotNull(TEXT("a shover six metres off"), Shover)
		|| !TestNotNull(TEXT("and an enemy two metres off"), Near))
	{
		return false;
	}

	const auto KnockedBack = [&]()
	{
		const FVector Before = Player.Character->GetActorLocation();
		const bool bLanded =
			UCataclysmSkillEffects::ApplyKnockback(Shover, Player.Character, 150.0f);
		return bLanded
			&& FVector::Dist2D(Before, Player.Character->GetActorLocation()) > 1.0;
	};

	Take(Player, Node, 3);
	TestTrue(TEXT("at three points, with an enemy near, the Ravager is knocked back"),
			 KnockedBack());

	Take(Player, Node, 4);
	TestFalse(TEXT("at four points, with an enemy near, it is not"), KnockedBack());

	Near->Destroy();
	TestTrue(TEXT("and at four points with no enemy near, it is again"),
			 KnockedBack());
	return true;
}

// --------------------------------------------------------------------------
// "Your heavy attack hits all enemies in a 180 degree arc in front of you"
// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHeavyArcAtLeastTest,
	"Cataclysm.OneSiteStats.AHeavyStrikeUnderTheRowHitsEveryEnemyInAHalfCircleAndNoOtherStrikeChanges",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `strike_arc_at_least_degrees` at 180 on a line requiring `Slot.Heavy`. Ruled 2026-10-07: the arc becomes 180
 * degrees AND the target limit is lifted.
 *
 * WHERE EACH STANDS, in metres ahead of the player and metres to its right. The player is where it spawns, and
 * its strike reaches 6 metres across 60 degrees and takes 2 targets. Six enemies, none within 2 metres of
 * another: `Front` at (3, 0), `InsideNear` at (4.5, 1.5) and `InsideFar` at (5, -1.5), all three inside the 60
 * degrees; `WideRight` at (1, 3.5) and `WideLeft` at (1, -3.5), 74 degrees off the aim, outside the 60 and inside
 * the 180; and `Behind` at (-3.5, 0), outside both.
 *
 * THE SAME CHARACTER AND THE SAME STRIKE THROUGHOUT. Its stat line is written by hand for each reading: empty for
 * the control, and the one line for the wearer. Which enemies a swing hurt is read off their health.
 */
bool FCataclysmHeavyArcAtLeastTest::RunTest(const FString&)
{
	using namespace CataclysmMeleeArcTest;

	FScopedPlayerClass AsRavager(TEXT("Ravager"));
	if (!TestTrue(TEXT("the class console variable exists"), AsRavager.IsUsable()))
	{
		return false;
	}
	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FRealCharacter Player = Spawn(World);
	if (!TestTrue(TEXT("a possessed Ravager with an effect table"), Player.IsComplete()))
	{
		return false;
	}
	UCataclysmStrikeSkill* Strike = GrantSwing(Player, TEXT("Type.Melee, Slot.Heavy"));
	if (!TestNotNull(TEXT("set-up: a melee strike is granted"), Strike))
	{
		return false;
	}
	const auto Shape = [Strike](const TCHAR* ParamsCell, const TCHAR* TagCell)
	{
		Strike->Params = UCataclysmSkillShapes::ParseParams(ParamsCell);
		Strike->SkillTags = UCataclysmSkillShapes::TagsFromCell(TagCell);
	};
	const TCHAR* Narrow = TEXT("Radius=6; Angle=60; MaxTargets=2");
	Shape(Narrow, TEXT("Type.Melee, Slot.Heavy"));
	if (!TestEqual(TEXT("set-up: the strike takes two targets"), Strike->Params.MaxTargets, 2)
		|| !TestEqual(TEXT("set-up: and carries the melee tag and the heavy slot's"), Strike->SkillTags.Num(), 2))
	{
		return false;
	}

	const FVector Here = Player.Character->GetActorLocation();
	const FVector Ahead = Facing(Player.Character);
	const FVector Right(-Ahead.Y, Ahead.X, 0.0f);
	const auto Place = [&](float AheadMetres, float RightMetres)
	{
		return Enemy(World, Here + Ahead * (AheadMetres * 100.0f) + Right * (RightMetres * 100.0f));
	};
	// IN THIS ORDER, which is the order of the letters in every reading below.
	const TArray<ACataclysmEnemyCharacter*> Enemies = {
		Place(3.0f, 0.0f),    // Front
		Place(4.5f, 1.5f),    // InsideNear
		Place(5.0f, -1.5f),   // InsideFar
		Place(1.0f, 3.5f),    // WideRight
		Place(1.0f, -3.5f),   // WideLeft
		Place(-3.5f, 0.0f),   // Behind
	};
	int32 Spawned = 0;
	for (const ACataclysmEnemyCharacter* One : Enemies)
	{
		Spawned += One ? 1 : 0;
	}
	if (!TestEqual(TEXT("set-up: six enemies are spawned"), Spawned, 6))
	{
		return false;
	}

	// The player's stat line, written whole: nothing, or the one line a row of this sentence would give.
	const auto Carry = [&Player](bool bTheRow)
	{
		TMap<FName, FCataclysmStatInputs> Inputs;
		if (bTheRow)
		{
			FCataclysmStatModifier HalfCircle;
			HalfCircle.Bucket = ECataclysmStatBucket::Flat;
			HalfCircle.Source = ECataclysmModifierSource::Enchantment;
			HalfCircle.Value = 180.0f;
			HalfCircle.RequiredTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Slot.Heavy"));
			FCataclysmStatInputs& Line =
				Inputs.FindOrAdd(FName(UCataclysmStrikeSkill::StrikeArcAtLeastDegreesStat));
			Line.Base = 0.0f;
			Line.Modifiers = {HalfCircle};
		}
		Player.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
	};

	// One swing, read as a letter for each enemy in the order above: X for one that lost health, a dot for one
	// that did not.
	const auto Swing = [&Enemies, Strike]() -> FString
	{
		TArray<float> Before;
		for (const ACataclysmEnemyCharacter* One : Enemies)
		{
			Before.Add(HealthOf(One));
		}
		Strike->SwingOnce();
		FString Hurt;
		for (int32 Index = 0; Index < Enemies.Num(); ++Index)
		{
			Hurt += HealthOf(Enemies[Index]) < Before[Index] ? TEXT("X") : TEXT(".");
		}
		return Hurt;
	};

	// THE CONTROL: the two nearest inside its own 60 degrees, and nobody else.
	Carry(false);
	if (!TestEqual(TEXT("control: without the row the heavy strike hurts Front and InsideNear only"),
				   Swing(), FString(TEXT("XX...."))))
	{
		return false;
	}

	// THE WEARER, THE SAME STRIKE: all five inside the half circle, past its limit of two, and not the one behind.
	Carry(true);
	TestEqual(TEXT("with the row the heavy strike is 180 degrees wide"), Strike->ArcDegrees(), 180.0f, 0.001f);
	TestEqual(TEXT("and it hurts every enemy in the half circle in front, and not the one behind"),
			  Swing(), FString(TEXT("XXXXX.")));

	// A STRIKE OF THE SAME WEARER THAT IS NOT THE HEAVY ATTACK is what the control was.
	Shape(Narrow, TEXT("Type.Melee"));
	TestEqual(TEXT("the same wearer's strike that is not the heavy attack hurts Front and InsideNear only"),
			  Swing(), FString(TEXT("XX....")));

	// A HEAVY STRIKE THAT IS NOT MELEE IS WIDENED TOO. The sentence does not say melee.
	Shape(Narrow, TEXT("Type.Spell, Slot.Heavy"));
	TestEqual(TEXT("the wearer's heavy strike that is a spell hurts the same five"),
			  Swing(), FString(TEXT("XXXXX.")));

	// A HEAVY STRIKE ALREADY WIDER THAN 180 IS NOT NARROWED, and its limit is lifted all the same.
	const TCHAR* Circle = TEXT("Radius=6; Angle=360; MaxTargets=2");
	Shape(Circle, TEXT("Type.Melee, Slot.Heavy"));
	Carry(false);
	TestEqual(TEXT("control: a full-circle heavy strike of two targets hurts the two nearest, Front and Behind"),
			  Swing(), FString(TEXT("X....X")));
	Carry(true);
	TestEqual(TEXT("with the row it is still a full circle"), Strike->ArcDegrees(), 360.0f, 0.001f);
	TestEqual(TEXT("and it hurts all six, the one behind included"), Swing(), FString(TEXT("XXXXXX")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
