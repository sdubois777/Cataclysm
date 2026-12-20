// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmEmpireTree.h"
#include "Player/CataclysmForgeCraft.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayLoopLog.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Tests/CataclysmSaveFixtures.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/Package.h"

/**
 * LEARNING AFFIXES BY DISMANTLING. Crafting slice 3, issue #2919: "Learning Recipes by Dismantling" in
 * `docs/Cataclysm_GDD_v2.md`, and the rulings recorded in `docs/DECISIONS.md` on 2026-12-17.
 *
 * - Dismantling a piece teaches every affix on it, dropped or crafted: known tier = max(known + 1, the affix's tier), at
 *   most 7 (the owner, #2919).
 * - The chosen-affix craft offers learned affixes only and adds them at tier 1 (the owner, 2026-12-16).
 * - Raise Tier moves one tier, never past the tier learned, and takes days equal to the tier it reaches; a dropped affix
 *   above its known tier keeps its tier and cannot be raised until that tier is learned (the owner, 2026-12-16).
 * - Apprentice Smith's raise teaches the tier it reaches when it was not learned (the owner's tree text, 2026-12-17).
 * - The record is kept per lethality mode beside the gold, a Solo Self-Found character's its own; old saves start empty,
 *   with no version raised (the coordinating session, 2026-12-17, by `docs/Save_System_Design.md` section 5).
 *
 * The scene is `CataclysmDismantleTests.cpp`'s, copied into this file's namespace because the module is built in unity
 * files; the per-mode scene is `CataclysmEmpireTreeAccountTests.cpp`'s.
 */
namespace CataclysmLearnedAffixesTest
{
	const FName FlatArmor(TEXT("Stat_Flat_armor"));
	const FName FlatEvasion(TEXT("Stat_Flat_evasion"));
	const FName Retaliation(TEXT("Stat_Flat_retaliation"));
	const FName MaximumHealth(TEXT("Stat_Flat_maximum_health"));
	const FName ApprenticeSmith(TEXT("basic_0000004y")); // Artisan, 10 points: 1% a point to raise an affix a tier.
	const FName Crystal(UCataclysmForge::PotencyCrystalRow);
	const FName Spark(UCataclysmForge::PrimalSparkRow);

	FCataclysmRolledAffix MakeAffix(FName Row, int32 Tier, float Roll)
	{
		FCataclysmRolledAffix Out;
		Out.Affix = Row;
		Out.Tier = Tier;
		Out.Roll = Roll;
		return Out;
	}

	/** A Quality helm, +3, with the affixes given and no residue. */
	FCataclysmItem Helm(TArray<FCataclysmRolledAffix> Affixes)
	{
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Head_Helm"));
		Item.GearLevel = 3;
		Item.Affixes = MoveTemp(Affixes);
		return Item;
	}

	/** "Flat armor 4, Flat evasion 7": a record as text for a log line, in the affix table's order. */
	FString Describe(const TMap<FName, int32>& Learned)
	{
		TArray<FString> Parts;
		for (const TPair<FName, int32>& Each : Learned)
		{
			Parts.Add(FString::Printf(TEXT("%s %d"), *Each.Key.ToString(), Each.Value));
		}
		Parts.Sort();
		return Parts.IsEmpty() ? FString(TEXT("nothing")) : FString::Join(Parts, TEXT(", "));
	}

	struct FLearnedScene
	{
		UWorld* World = nullptr;
		UCataclysmGameInstance* Instance = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		ACataclysmPlayerState* State = nullptr;
		UCataclysmEmpireRun* Run = nullptr;
		FCataclysmCharacterPartition Partition;

		bool IsUsable() const
		{
			return World && Instance && Character && State && Character->GetInventory() && Character->GetEquipment()
				&& Run && Run->Clock;
		}
		UCataclysmInventoryComponent* Bag() const { return Character->GetInventory(); }
		UCataclysmAccountSave* Account() const { return Instance != nullptr ? Instance->AccountFor(Partition) : nullptr; }
		void Destroy() const
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}
	};

	/**
	 * A world with this project's game instance, a possessed player of the partition given with a million gold, and a
	 * run. A Solo Self-Found player's gold and learning are its own; any other's are its lethality mode's account's.
	 */
	FLearnedScene MakeScene(ECataclysmLethality Lethality, bool bSoloSelfFound)
	{
		FLearnedScene Out;
		Out.Partition.Lethality = Lethality;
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
			Out.State->SetIdentity(TEXT("Learner"), Out.Partition);
			Out.State->SetOwnGold(1000000);
		}
		Out.Run = NewObject<UCataclysmEmpireRun>(Out.Instance);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Out.Run->Begin(/* InSeed */ 2919, ECataclysmSurgeMode::Static, /* LethalityRung */ static_cast<int32>(Lethality));
		Out.Instance->EmpireRun = Out.Run;
		if (Out.Character && Out.Character->GetInventory() && Out.Character->GetEquipment())
		{
			Out.Character->GetInventory()->RemoveEverything();
			Out.Character->GetEquipment()->RestoreWornGear({});
		}
		return Out;
	}

	/** What the character playing in a world has learned. */
	TMap<FName, int32> LearnedIn(const UWorld* World)
	{
		return UCataclysmForgeCraft::LearnedAffixTiersFor(World);
	}
}

// --------------------------------------------------------------------------------------------------------------------
// LA1. The dismantling rule: one more tier, or the affix's own when that is higher, at most 7.
// --------------------------------------------------------------------------------------------------------------------
/**
 * known 0 and an affix at tier 1 teaches 1; known 0 and tier 4 teaches 4 (the affix's own); known 3 and tier 2 teaches 4
 * (one more); known 6 and tier 7 teaches 7; known 7 stays 7 whatever the tier. A piece with Flat armor at tier 2 and
 * Flat evasion at tier 5 against "Flat armor 3" teaches armor 4 and evasion 5, in the piece's order; the same row twice
 * on a piece is taught from where the first left it. CONTROL: a piece whose every affix is known at 7 teaches nothing.
 * Prints "TEACHING RULE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedAffixesRuleTest,
	"Cataclysm.LearnedAffixes.ADismantleTeachesOneMoreTierOrTheAffixsOwnAtMostSeven",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedAffixesRuleTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedAffixesTest;
	TestEqual(TEXT("**known 0, tier 1: 1**"), UCataclysmForge::TierTaughtByDismantling(0, 1), 1);
	TestEqual(TEXT("**known 0, tier 4: the affix's own, 4**"), UCataclysmForge::TierTaughtByDismantling(0, 4), 4);
	TestEqual(TEXT("**known 3, tier 2: one more, 4**"), UCataclysmForge::TierTaughtByDismantling(3, 2), 4);
	TestEqual(TEXT("**known 3, tier 4: 4, which is both**"), UCataclysmForge::TierTaughtByDismantling(3, 4), 4);
	TestEqual(TEXT("**known 6, tier 7: 7**"), UCataclysmForge::TierTaughtByDismantling(6, 7), 7);
	TestEqual(TEXT("**known 7, tier 2: at most 7**"), UCataclysmForge::TierTaughtByDismantling(7, 2), 7);

	const TMap<FName, int32> Learned = {{FlatArmor, 3}};
	const TArray<FCataclysmAffixTaught> Taught = UCataclysmForge::TaughtByDismantling(
		Helm({MakeAffix(FlatArmor, 2, 0.5f), MakeAffix(FlatEvasion, 5, 0.5f)}), Learned);
	const TArray<FCataclysmAffixTaught> Twice = UCataclysmForge::TaughtByDismantling(
		Helm({MakeAffix(FlatArmor, 1, 0.5f), MakeAffix(FlatArmor, 1, 0.5f)}), Learned);
	const TArray<FCataclysmAffixTaught> Nothing = UCataclysmForge::TaughtByDismantling(
		Helm({MakeAffix(FlatArmor, 2, 0.5f)}), TMap<FName, int32>{{FlatArmor, 7}});
	AddInfo(FString::Printf(TEXT("TEACHING RULE: \"%s\"; twice \"%s\"; at 7 %d taught"),
							*UCataclysmForge::TaughtText(Taught, UCataclysmDropRoll::LoadAffixTable()),
							*UCataclysmForge::TaughtText(Twice, UCataclysmDropRoll::LoadAffixTable()), Nothing.Num()));

	if (TestEqual(TEXT("two affixes taught"), Taught.Num(), 2))
	{
		TestTrue(TEXT("**Flat armor, known 3, at tier 2: 3 to 4**"),
				 Taught[0].Affix == FlatArmor && Taught[0].FromTier == 3 && Taught[0].ToTier == 4);
		TestTrue(TEXT("**Flat evasion, not known, at tier 5: 0 to 5**"),
				 Taught[1].Affix == FlatEvasion && Taught[1].FromTier == 0 && Taught[1].ToTier == 5);
	}
	TestEqual(TEXT("and said in the play loop's words"),
			  UCataclysmForge::TaughtText(Taught, UCataclysmDropRoll::LoadAffixTable()),
			  FString(TEXT("Flat armor to tier 4, Flat evasion to tier 5")));
	TestTrue(TEXT("the same row twice: 3 to 4, then 4 to 5"),
			 Twice.Num() == 2 && Twice[0].ToTier == 4 && Twice[1].FromTier == 4 && Twice[1].ToTier == 5);
	TestEqual(TEXT("CONTROL: everything known at 7 teaches nothing"), Nothing.Num(), 0);
	TestEqual(TEXT("a known tier is read held to 0 to 7"), UCataclysmForge::KnownTierIn({{FlatArmor, 9}}, FlatArmor), 7);
	TestEqual(TEXT("and a row not named is not learned"), UCataclysmForge::KnownTierIn({{FlatArmor, 3}}, FlatEvasion), 0);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LA2. Raise Tier stops at the tier learned, takes the tier it reaches in days, and a dropped affix above it waits.
// --------------------------------------------------------------------------------------------------------------------
/**
 * Flat armor at tier 4 with tier 5 learned is raised to 5 in 5 base days; with tier 4 learned it is refused, naming both
 * tiers; with nothing learned it is refused as not learned. A dropped Flat armor at tier 6 against tier 3 learned keeps
 * its tier 6 and is refused. The craft through the world: refused with tier 4 learned, nothing changed and no day
 * passed; done once tier 5 is learned, 5 days passing. Prints "RAISE STOP".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedAffixesRaiseTest,
	"Cataclysm.LearnedAffixes.RaiseTierStopsAtTheTierLearnedAndTakesTheTierItReachesInDays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedAffixesRaiseTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedAffixesTest;
	constexpr ECataclysmForgeAffixCraft Raise = ECataclysmForgeAffixCraft::UpgradeTier;
	const FCataclysmItem AtFour = Helm({MakeAffix(FlatArmor, 4, 0.25f)});
	const FCataclysmForgeAffixWork Learned = UCataclysmForge::AffixWorkOf(AtFour, Raise, 0, 1, 1, 1000000, {}, 5);
	const FCataclysmForgeAffixWork Stopped = UCataclysmForge::AffixWorkOf(AtFour, Raise, 0, 1, 1, 1000000, {}, 4);
	const FCataclysmForgeAffixWork Unlearned = UCataclysmForge::AffixWorkOf(AtFour, Raise, 0, 1, 1, 1000000, {}, 0);
	const FCataclysmForgeAffixWork Dropped =
		UCataclysmForge::AffixWorkOf(Helm({MakeAffix(FlatArmor, 6, 0.25f)}), Raise, 0, 1, 1, 1000000, {}, 3);
	const FCataclysmForgeAffixWork Reroll = UCataclysmForge::AffixWorkOf(
		Helm({MakeAffix(FlatArmor, 6, 0.25f)}), ECataclysmForgeAffixCraft::RerollValue, 0, 1, 1, 1000000, {}, 0);
	AddInfo(FString::Printf(TEXT("RAISE STOP: learned 5: %s, %d days; learned 4: \"%s\"; none: \"%s\"; dropped 6 over 3: "
								 "\"%s\""),
							Learned.bPossible ? TEXT("possible") : *Learned.Refusal, Learned.Days, *Stopped.Refusal,
							*Unlearned.Refusal, *Dropped.Refusal));

	TestTrue(TEXT("**tier 5 learned: tier 4 is raised to 5**"), Learned.bPossible && Learned.ToTier == 5);
	TestEqual(TEXT("**in 5 base days, the tier it reaches**"), Learned.Days, 5);
	TestFalse(TEXT("**tier 4 learned: refused**"), Stopped.bPossible);
	TestEqual(TEXT("saying which tier it needs and which is known"), Stopped.Refusal,
			  FString(TEXT("Raising that affix to tier 5 needs tier 5 learned; you know it to tier 4. Dismantling a piece "
						   "that has it teaches one more tier.")));
	TestEqual(TEXT("**nothing learned: refused as not learned**"), Unlearned.Refusal,
			  FString(TEXT("Raising that affix to tier 5 needs tier 5 learned, and it is not learned. Dismantling a piece "
						   "that has it teaches it.")));
	TestFalse(TEXT("**a dropped tier 6 over tier 3 learned cannot be raised**"), Dropped.bPossible);
	TestEqual(TEXT("and keeps its tier"), Dropped.FromTier, 6);
	TestTrue(TEXT("CONTROL: a reroll is not gated by learning"), Reroll.bPossible);

	FLearnedScene Scene = MakeScene(ECataclysmLethality::Standard, /*bSoloSelfFound*/ true);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	const int32 Cell = Scene.Bag()->AddItem(AtFour);
	Scene.Bag()->AddMaterial(Crystal, 1);
	Scene.State->SetOwnLearnedAffixTiers({{FlatArmor, 4}});
	const int32 DayBefore = Scene.Run->Day();
	FCataclysmForgeAffixWork Done;
	FString Message;
	const ECataclysmForgeResult Refused = UCataclysmForgeCraft::CraftAffix(
		Scene.World, FCataclysmForgeTarget::Carried(Cell), Raise, 0, false, Done, Message);
	TestEqual(TEXT("**in the world, tier 4 learned: refused**"), static_cast<int32>(Refused),
			  static_cast<int32>(ECataclysmForgeResult::Refused));
	TestTrue(TEXT("with the reason"), Message.StartsWith(TEXT("Raising that affix to tier 5 needs tier 5 learned")));
	TestEqual(TEXT("nothing changed: tier 4"), Scene.Bag()->ItemAt(Cell)->Affixes[0].Tier, 4);
	TestEqual(TEXT("the crystal kept"), Scene.Bag()->CountOfMaterial(Crystal), 1);
	TestEqual(TEXT("no day passed"), Scene.Run->Day(), DayBefore);

	Scene.State->SetOwnLearnedAffixTiers({{FlatArmor, 5}});
	const ECataclysmForgeResult Raised = UCataclysmForgeCraft::CraftAffix(
		Scene.World, FCataclysmForgeTarget::Carried(Cell), Raise, 0, false, Done, Message);
	TestEqual(TEXT("**tier 5 learned: done**"), static_cast<int32>(Raised), static_cast<int32>(ECataclysmForgeResult::Done));
	TestEqual(TEXT("tier 5"), Scene.Bag()->ItemAt(Cell)->Affixes[0].Tier, 5);
	TestEqual(TEXT("**5 forge days: one day of the run passed**"), Scene.Run->Day(), DayBefore + 1);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LA3. The chosen-affix craft: only what is learned is offered, and it is added at tier 1.
// --------------------------------------------------------------------------------------------------------------------
/**
 * On a helm with Flat armor: nothing learned offers nothing and refuses Flat retaliation, naming it; with Flat
 * retaliation learned to 4 and Flat maximum health to 1 the forge offers those two, in the table's order, and adds Flat
 * retaliation at tier 1 for 5 residue and 1 day. A row learned that the piece cannot take is not offered. The Learned
 * tab's list holds every affix of the table with its known tier and slots. Prints "CHOSEN AFFIX".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedAffixesChosenTest,
	"Cataclysm.LearnedAffixes.TheChosenAffixCraftOffersOnlyWhatIsLearnedAndAddsItAtTierOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedAffixesChosenTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedAffixesTest;
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	if (!TestNotNull(TEXT("set-up: the affix table"), Affixes))
	{
		return false;
	}
	FLearnedScene Scene = MakeScene(ECataclysmLethality::Standard, /*bSoloSelfFound*/ true);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	const FCataclysmItem Item = Helm({MakeAffix(FlatArmor, 2, 0.5f)});
	const int32 Cell = Scene.Bag()->AddItem(Item);
	Scene.Bag()->AddMaterial(FName(UCataclysmForge::SchematicFragmentsRow), 1);

	const TArray<FName> NothingOffered = UCataclysmForgeCraft::LearnedAddableAffixesFor(Scene.World, Item);
	const FCataclysmForgeAffixChange NotLearned =
		UCataclysmForgeCraft::AddAffixPlanFor(Scene.World, FCataclysmForgeTarget::Carried(Cell), Retaliation);
	TestEqual(TEXT("**nothing learned: nothing offered**"), NothingOffered.Num(), 0);
	TestEqual(TEXT("**and the craft is refused, naming the affix**"), NotLearned.Refusal,
			  FString(TEXT("You have not learned Flat retaliation. Dismantling a piece that has it teaches it.")));

	// FLAT ARMOR LEARNED TOO, which the helm holds, so it cannot be offered.
	Scene.State->SetOwnLearnedAffixTiers({{Retaliation, 4}, {MaximumHealth, 1}, {FlatArmor, 7}});
	const TArray<FName> Offered = UCataclysmForgeCraft::LearnedAddableAffixesFor(Scene.World, Item);
	const FCataclysmForgeAffixChange Plan =
		UCataclysmForgeCraft::AddAffixPlanFor(Scene.World, FCataclysmForgeTarget::Carried(Cell), Retaliation);
	AddInfo(FString::Printf(TEXT("CHOSEN AFFIX: offered %s; plan %s, tier %d, residue %.0f, %d days"),
							*FString::JoinBy(Offered, TEXT(", "), [](const FName& Row) { return Row.ToString(); }),
							Plan.bPossible ? TEXT("possible") : *Plan.Refusal, Plan.Tier, Plan.ResidueAfter, Plan.Days));
	TestTrue(TEXT("**the two learned it can take, in the table's order**"),
			 Offered.Num() == 2 && Offered[0] == MaximumHealth && Offered[1] == Retaliation);
	TestTrue(TEXT("**Flat retaliation, learned to 4, is added at tier 1**"), Plan.bPossible && Plan.Tier == 1);
	TestEqual(TEXT("for 5 residue"), Plan.ResidueAfter - Plan.ResidueBefore, 5.0f, 0.001f);
	TestEqual(TEXT("and 1 day"), Plan.Days, 1);

	FCataclysmForgeAffixChange Done;
	FString Message;
	const ECataclysmForgeResult Result = UCataclysmForgeCraft::AddAffix(
		Scene.World, FCataclysmForgeTarget::Carried(Cell), Retaliation, false, Done, Message);
	TestEqual(TEXT("the craft is done"), static_cast<int32>(Result), static_cast<int32>(ECataclysmForgeResult::Done));
	const FCataclysmItem* After = Scene.Bag()->ItemAt(Cell);
	TestTrue(TEXT("**the helm holds Flat retaliation at tier 1**"),
			 After != nullptr && After->Affixes.Num() == 2 && After->Affixes[1].Affix == Retaliation
				 && After->Affixes[1].Tier == 1);

	const TArray<FCataclysmLearnedAffix> Tab = UCataclysmForgeCraft::LearnedAffixesFor(Scene.World);
	const FCataclysmLearnedAffix* Armor = Tab.FindByPredicate([](const FCataclysmLearnedAffix& Line)
		{ return Line.Affix == FlatArmor; });
	const FCataclysmLearnedAffix* Evasion = Tab.FindByPredicate([](const FCataclysmLearnedAffix& Line)
		{ return Line.Affix == FlatEvasion; });
	TestEqual(TEXT("**the Learned tab lists every affix of the table**"), Tab.Num(), Affixes->GetRowNames().Num());
	TestTrue(TEXT("Flat armor at 7, named, on a helm among its slots"),
			 Armor != nullptr && Armor->KnownTier == 7 && Armor->Name == TEXT("Flat armor") && Armor->Slots.Contains(TEXT("Head")));
	TestTrue(TEXT("Flat evasion not learned: 0"), Evasion != nullptr && Evasion->KnownTier == 0);
	TestEqual(TEXT("and the known tier of one row reads the same"),
			  UCataclysmForgeCraft::KnownAffixTierFor(Scene.World, Retaliation), 4);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LA4. A dismantle in the world teaches every affix on the piece, says so, and a refused one teaches nothing.
// --------------------------------------------------------------------------------------------------------------------
/**
 * A Solo Self-Found player who knows Flat armor to 5 dismantles a helm with Flat evasion at tier 2 and Flat armor at tier
 * 4: the plan says it teaches evasion 0 to 2 and armor 5 to 6, and once done the character knows evasion 2 and armor 6.
 * The play loop line names what it taught. CONTROL: a worn helm is refused and teaches nothing. Prints "DISMANTLE
 * TAUGHT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedAffixesDismantleTest,
	"Cataclysm.LearnedAffixes.ADismantleInTheWorldTeachesEveryAffixOnThePieceAndSaysSo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedAffixesDismantleTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedAffixesTest;
	FLearnedScene Scene = MakeScene(ECataclysmLethality::Standard, /*bSoloSelfFound*/ true);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	Scene.State->SetOwnLearnedAffixTiers({{FlatArmor, 5}});
	const FCataclysmItem Piece = Helm({MakeAffix(FlatEvasion, 2, 0.5f), MakeAffix(FlatArmor, 4, 0.25f)});

	// THE CONTROL FIRST: a worn piece is refused, and nothing is learned.
	FCataclysmItem First;
	FCataclysmItem Second;
	ECataclysmGearSlot Head = ECataclysmGearSlot::Count;
	Scene.Character->GetEquipment()->Equip(Piece, First, Second, Head);
	if (!TestTrue(TEXT("set-up: the helm is worn"), Scene.Character->GetEquipment()->EquippedAt(Head) != nullptr))
	{
		return false;
	}
	FCataclysmForgeDismantle Done;
	FString Message;
	const ECataclysmForgeResult Worn =
		UCataclysmForgeCraft::Dismantle(Scene.World, FCataclysmForgeTarget::Worn(Head), Done, Message);
	TestEqual(TEXT("CONTROL: a worn piece is refused"), static_cast<int32>(Worn),
			  static_cast<int32>(ECataclysmForgeResult::Refused));
	TestEqual(TEXT("CONTROL: and teaches nothing"), Describe(LearnedIn(Scene.World)), FString(TEXT("Stat_Flat_armor 5")));

	const int32 Cell = Scene.Bag()->AddItem(Piece);
	const FCataclysmForgeDismantle Plan = UCataclysmForgeCraft::DismantlePlanFor(Scene.World, FCataclysmForgeTarget::Carried(Cell));
	TestEqual(TEXT("**the plan says what it teaches: two affixes**"), Plan.Teaches.Num(), 2);
	TestEqual(TEXT("in the play loop's words"),
			  UCataclysmForge::TaughtText(Plan.Teaches, UCataclysmDropRoll::LoadAffixTable()),
			  FString(TEXT("Flat evasion to tier 2, Flat armor to tier 6")));
	const ECataclysmForgeResult Result =
		UCataclysmForgeCraft::Dismantle(Scene.World, FCataclysmForgeTarget::Carried(Cell), Done, Message);
	const TMap<FName, int32> After = LearnedIn(Scene.World);
	AddInfo(FString::Printf(TEXT("DISMANTLE TAUGHT: %s; learned now %s; line \"%s\""),
							Result == ECataclysmForgeResult::Done ? TEXT("done") : *Message, *Describe(After),
							*FCataclysmPlayLoopLog::ForgeLearnedLine(
								TEXT("Quality Helm"), UCataclysmForge::TaughtText(Done.Teaches,
																				   UCataclysmDropRoll::LoadAffixTable()))));
	TestEqual(TEXT("the dismantle is done"), static_cast<int32>(Result), static_cast<int32>(ECataclysmForgeResult::Done));
	TestEqual(TEXT("**Flat evasion learned to 2, its own tier**"), UCataclysmForge::KnownTierIn(After, FlatEvasion), 2);
	TestEqual(TEXT("**Flat armor from 5 to 6, one more**"), UCataclysmForge::KnownTierIn(After, FlatArmor), 6);
	TestEqual(TEXT("the play loop line"),
			  FCataclysmPlayLoopLog::ForgeLearnedLine(TEXT("Quality Helm"), TEXT("Flat evasion to tier 2")),
			  FString(TEXT("learned at the forge from Quality Helm: Flat evasion to tier 2")));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LA5. Apprentice Smith's raise teaches the tier it reaches.
// --------------------------------------------------------------------------------------------------------------------
/**
 * A Solo Self-Found player holding Apprentice Smith at 10 points (a 10% chance) and knowing Flat armor to 3 perfects the
 * roll of a helm's one affix, Flat armor at tier 3. The helm's roll is chosen, among 0.01 to 0.99, as the first whose
 * draw on the run's day lands, by the same `UCataclysmForge::AffixNodesOn` the craft calls; the craft then raises Flat
 * armor to tier 4 and the character knows it to 4. CONTROL: a roll whose draw misses leaves the record at 3. Prints
 * "SMITH TAUGHT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedAffixesSmithTest,
	"Cataclysm.LearnedAffixes.ApprenticeSmithsRaiseTeachesTheTierItReaches",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedAffixesSmithTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedAffixesTest;
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	FLearnedScene Scene = MakeScene(ECataclysmLethality::Standard, /*bSoloSelfFound*/ true);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene and the tables"), Scene.IsUsable() && Affixes && Bases))
	{
		return false;
	}
	FCataclysmPassiveAllocation Tree;
	Tree.Add(ApprenticeSmith, 10);
	Scene.State->SetOwnEmpireTree(0.0, Tree);
	const FCataclysmForgeAffixNodes Nodes = UCataclysmForgeCraft::AffixNodesFor(Scene.World);
	if (!TestEqual(TEXT("set-up: Apprentice Smith at 10 points gives 10%"), Nodes.TierRaisedChance, 0.10f, 0.0001f))
	{
		return false;
	}

	// THE ROLL WHOSE DRAW LANDS, OR MISSES, ON THE DAY THE CRAFT BEGINS, read as the craft reads it: on the helm the
	// perfecting changed, drawn from the helm as it stood. Found again before each craft, since a craft passes days.
	auto FirstRoll = [&](bool bLanding) -> float
	{
		for (int32 Hundredth = 1; Hundredth <= 99; ++Hundredth)
		{
			const float Roll = static_cast<float>(Hundredth) / 100.0f;
			const FCataclysmItem Before = Helm({MakeAffix(FlatArmor, 3, Roll)});
			FCataclysmItem Changed = Before;
			Changed.Affixes[0].Roll = 1.0f;
			const FCataclysmForgeAffixNodesDone Drawn = UCataclysmForge::AffixNodesOn(
				Changed, Before, Nodes, Scene.Run->WalkSeedMask, Scene.Run->Day(), Affixes, Bases, Scene.Run->DifficultyTier);
			if ((Drawn.Raised != INDEX_NONE) == bLanding)
			{
				return Roll;
			}
		}
		return -1.0f;
	};
	auto Perfect = [&](float Roll, TMap<FName, int32>& OutLearned, int32& OutTier)
	{
		Scene.Bag()->RemoveEverything();
		Scene.State->SetOwnLearnedAffixTiers({{FlatArmor, 3}});
		const int32 Cell = Scene.Bag()->AddItem(Helm({MakeAffix(FlatArmor, 3, Roll)}));
		Scene.Bag()->AddMaterial(Spark, 1);
		FCataclysmForgeAffixWork Done;
		FString Message;
		const ECataclysmForgeResult Result = UCataclysmForgeCraft::CraftAffix(
			Scene.World, FCataclysmForgeTarget::Carried(Cell), ECataclysmForgeAffixCraft::PerfectRoll, 0, false, Done,
			Message);
		OutLearned = LearnedIn(Scene.World);
		const FCataclysmItem* After = Scene.Bag()->ItemAt(Cell);
		OutTier = After != nullptr ? After->Affixes[0].Tier : 0;
		return Result == ECataclysmForgeResult::Done;
	};
	TMap<FName, int32> LandedLearned;
	TMap<FName, int32> MissedLearned;
	int32 LandedTier = 0;
	int32 MissedTier = 0;
	const float Lands = FirstRoll(/*bLanding*/ true);
	const bool bLanded = Lands > 0.0f && Perfect(Lands, LandedLearned, LandedTier);
	const float Misses = FirstRoll(/*bLanding*/ false);
	const bool bMissed = Misses > 0.0f && Perfect(Misses, MissedLearned, MissedTier);
	AddInfo(FString::Printf(TEXT("SMITH TAUGHT: roll %.2f lands, tier %d, learned %s; roll %.2f misses, tier %d, learned %s"),
							Lands, LandedTier, *Describe(LandedLearned), Misses, MissedTier, *Describe(MissedLearned)));
	TestTrue(TEXT("set-up: a roll whose draw lands and one whose draw misses, among 0.01 to 0.99"),
			 Lands > 0.0f && Misses > 0.0f);
	TestTrue(TEXT("both perfectings are done"), bLanded && bMissed);
	TestEqual(TEXT("**its draw landed: Flat armor rose to tier 4**"), LandedTier, 4);
	TestEqual(TEXT("**and tier 4 is learned**"), UCataclysmForge::KnownTierIn(LandedLearned, FlatArmor), 4);
	TestEqual(TEXT("CONTROL: its draw missed: tier 3"), MissedTier, 3);
	TestEqual(TEXT("CONTROL: and the record stays at 3"), UCataclysmForge::KnownTierIn(MissedLearned, FlatArmor), 3);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LA6. Each lethality mode keeps its own learning, and a Solo Self-Found character its own.
// --------------------------------------------------------------------------------------------------------------------
/**
 * Flat armor learned to 4 by a Standard character lands in the Standard account record; a Hardcore character of the
 * same session knows nothing, and a Solo Self-Found Standard character knows nothing and learns into its own. A known
 * tier only rises: teaching 2 over 4 keeps 4, and 9 is held at 7. Prints "PER MODE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedAffixesModesTest,
	"Cataclysm.LearnedAffixes.EachLethalityModeKeepsItsOwnLearningAndASoloSelfFoundCharacterItsOwn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedAffixesModesTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedAffixesTest;
	FLearnedScene Standard = MakeScene(ECataclysmLethality::Standard, /*bSoloSelfFound*/ false);
	FLearnedScene Hardcore = MakeScene(ECataclysmLethality::Hardcore, /*bSoloSelfFound*/ false);
	FLearnedScene Solo = MakeScene(ECataclysmLethality::Standard, /*bSoloSelfFound*/ true);
	ON_SCOPE_EXIT
	{
		Standard.Destroy();
		Hardcore.Destroy();
		Solo.Destroy();
	};
	if (!TestTrue(TEXT("set-up: the three scenes"), Standard.IsUsable() && Hardcore.IsUsable() && Solo.IsUsable())
		|| !TestNotNull(TEXT("set-up: the Standard account record"), Standard.Account()))
	{
		return false;
	}
	Standard.Account()->LearnedAffixTiers.Reset();
	if (Hardcore.Account() != nullptr)
	{
		Hardcore.Account()->LearnedAffixTiers.Reset();
	}

	bool bStandardIntoTheAccount = false;
	bool bSoloIntoTheAccount = true;
	bool bIgnored = false;
	UCataclysmGameInstance::LearnAffixTierFor(Standard.World, FlatArmor, 4, bStandardIntoTheAccount);
	UCataclysmGameInstance::LearnAffixTierFor(Standard.World, FlatArmor, 2, bIgnored);
	UCataclysmGameInstance::LearnAffixTierFor(Standard.World, FlatEvasion, 9, bIgnored);
	UCataclysmGameInstance::LearnAffixTierFor(Solo.World, Retaliation, 1, bSoloIntoTheAccount);
	AddInfo(FString::Printf(TEXT("PER MODE: Standard %s (account %s); Hardcore %s; Solo Self-Found %s (own %s)"),
							*Describe(LearnedIn(Standard.World)), *Describe(Standard.Account()->LearnedAffixTiers),
							*Describe(LearnedIn(Hardcore.World)), *Describe(LearnedIn(Solo.World)),
							*Describe(Solo.State->GetOwnLearnedAffixTiers())));

	TestTrue(TEXT("**the Standard character learned into its mode's account**"),
			 bStandardIntoTheAccount && UCataclysmForge::KnownTierIn(Standard.Account()->LearnedAffixTiers, FlatArmor) == 4);
	TestEqual(TEXT("**a known tier only rises: 2 over 4 keeps 4**"), UCataclysmForge::KnownTierIn(LearnedIn(Standard.World), FlatArmor), 4);
	TestEqual(TEXT("and 9 is held at 7"), UCataclysmForge::KnownTierIn(LearnedIn(Standard.World), FlatEvasion), 7);
	TestEqual(TEXT("**the Hardcore character knows nothing**"), LearnedIn(Hardcore.World).Num(), 0);
	TestFalse(TEXT("**the Solo Self-Found character learned into its own record**"), bSoloIntoTheAccount);
	TestEqual(TEXT("and knows only that"), Describe(LearnedIn(Solo.World)), FString(TEXT("Stat_Flat_retaliation 1")));
	TestEqual(TEXT("which is its own"), UCataclysmForge::KnownTierIn(Solo.State->GetOwnLearnedAffixTiers(), Retaliation), 1);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LA7. The record through a save and a load, and an older file without it, which loads with nothing learned.
// --------------------------------------------------------------------------------------------------------------------
/**
 * An account record with Flat armor 4 comes back from its JSON with Flat armor 4. A Solo Self-Found character's own
 * learning goes into its character record (`FCataclysmSaveGather::CharacterFrom`) and back onto a player state
 * (`FCataclysmSaveApply::CharacterInto`). The committed account and character files, with their `LearnedAffixTiers` taken
 * out as a file written before this slice would be, still load, with nothing learned: no version is raised (the
 * coordinating session, 2026-12-17). CONTROL: the files as committed hold their field and load it. Prints "LEARNED SAVE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedAffixesSaveTest,
	"Cataclysm.LearnedAffixes.TheRecordIsSavedAndLoadedAndAnOlderFileWithoutItLoadsWithNothingLearned",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedAffixesSaveTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedAffixesTest;
	// THE ACCOUNT RECORD THROUGH ITS JSON.
	UCataclysmAccountSave* Written = NewObject<UCataclysmAccountSave>();
	Written->SchemaVersion = UCataclysmAccountSave::SchemaVersionNow;
	Written->LearnedAffixTiers = {{FlatArmor, 4}};
	FString Json;
	FString Error;
	if (!TestTrue(TEXT("set-up: the account record converts to JSON"), FCataclysmSaveStorage::ToJson(Written, Json, Error)))
	{
		AddError(Error);
		return false;
	}
	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	const UCataclysmAccountSave* Read = Cast<UCataclysmAccountSave>(FCataclysmSaveStorage::FromJson(
		Json, UCataclysmAccountSave::StaticClass(), GetTransientPackage(), Result, Message));
	TestTrue(TEXT("**the account record keeps Flat armor 4**"),
			 Read != nullptr && UCataclysmForge::KnownTierIn(Read->LearnedAffixTiers, FlatArmor) == 4);

	// A SOLO SELF-FOUND CHARACTER'S OWN, GATHERED AND APPLIED.
	FLearnedScene Scene = MakeScene(ECataclysmLethality::Standard, /*bSoloSelfFound*/ true);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	Scene.State->SetOwnLearnedAffixTiers({{Retaliation, 3}});
	UCataclysmCharacterSave* Gathered = NewObject<UCataclysmCharacterSave>();
	const bool bGathered = FCataclysmSaveGather::CharacterFrom(*Scene.Character, *Gathered);
	TestTrue(TEXT("**the character record holds the character's own learning**"),
			 bGathered && UCataclysmForge::KnownTierIn(Gathered->LearnedAffixTiers, Retaliation) == 3);
	Scene.State->SetOwnLearnedAffixTiers({});
	int32 SkillsRefused = 0;
	FString Why;
	FCataclysmSaveApply::CharacterInto(*Gathered, *Scene.Character, SkillsRefused, Why);
	TestEqual(TEXT("**and a load puts it back on the player state**"),
			  UCataclysmForge::KnownTierIn(Scene.State->GetOwnLearnedAffixTiers(), Retaliation), 3);

	// THE COMMITTED FILES, WITH AND WITHOUT THE FIELD.
	struct FOlder
	{
		const TCHAR* FileName;
		UClass* Class;
		FName Row;
		int32 Tier;
	};
	const FOlder Files[] = {
		{TEXT("Account_v8.json"), UCataclysmAccountSave::StaticClass(), FlatArmor, 4},
		{TEXT("Character_v19.json"), UCataclysmCharacterSave::StaticClass(), MaximumHealth, 2},
	};
	for (const FOlder& File : Files)
	{
		FString Text;
		FString Reason;
		if (!CataclysmSaveFixtures::Read(File.FileName, Text, Reason))
		{
			AddError(Reason);
			return false;
		}
		auto LearnedOf = [](const UCataclysmSaveRecord* Record) -> const TMap<FName, int32>*
		{
			if (const UCataclysmAccountSave* Account = Cast<UCataclysmAccountSave>(Record))
			{
				return &Account->LearnedAffixTiers;
			}
			if (const UCataclysmCharacterSave* Character = Cast<UCataclysmCharacterSave>(Record))
			{
				return &Character->LearnedAffixTiers;
			}
			return nullptr;
		};
		const UCataclysmSaveRecord* AsCommitted =
			FCataclysmSaveStorage::FromJson(Text, File.Class, GetTransientPackage(), Result, Message);
		const TMap<FName, int32>* Committed = LearnedOf(AsCommitted);
		TestTrue(FString::Printf(TEXT("CONTROL: %s as committed holds its learning"), File.FileName),
				 Committed != nullptr && UCataclysmForge::KnownTierIn(*Committed, File.Row) == File.Tier);

		// THE OLDER SHAPE: the field's block taken out, from its key to the closing brace and comma.
		const int32 Start = Text.Find(TEXT("\t\"LearnedAffixTiers\": {"));
		const int32 End = Start == INDEX_NONE ? INDEX_NONE : Text.Find(TEXT("},"), ESearchCase::CaseSensitive,
																		   ESearchDir::FromStart, Start);
		if (!TestTrue(FString::Printf(TEXT("set-up: %s carries a LearnedAffixTiers block to take out"), File.FileName),
					  Start != INDEX_NONE && End != INDEX_NONE))
		{
			return false;
		}
		int32 Cut = End + 2;
		while (Cut < Text.Len() && (Text[Cut] == TCHAR('\r') || Text[Cut] == TCHAR('\n')))
		{
			++Cut;
		}
		const FString Older = Text.Left(Start) + Text.Mid(Cut);
		if (!TestFalse(FString::Printf(TEXT("the older %s really is missing the field"), File.FileName),
					   Older.Contains(TEXT("LearnedAffixTiers"))))
		{
			return false;
		}
		const UCataclysmSaveRecord* Loaded =
			FCataclysmSaveStorage::FromJson(Older, File.Class, GetTransientPackage(), Result, Message);
		const TMap<FName, int32>* Learned = LearnedOf(Loaded);
		AddInfo(FString::Printf(TEXT("LEARNED SAVE: %s without the field: %s, %s"), File.FileName,
								Loaded != nullptr ? TEXT("loads") : *Message,
								Learned != nullptr ? *Describe(*Learned) : TEXT("no record")));
		TestNotNull(*FString::Printf(TEXT("**%s without the field still loads**"), File.FileName), Loaded);
		TestTrue(TEXT("**with nothing learned**"), Learned != nullptr && Learned->IsEmpty());
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
