// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Interface/CataclysmChoiceButton.h"
#include "Interface/CataclysmPassiveTreeWidget.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmWearing.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"

/**
 * The passive tree screen lists only the classes the character has access to. Issue #2984.
 *
 * THE OWNER'S RULE, 2026-11-28, chosen from three options. A tree is listed when its damage type is on a worn weapon
 * (all three classes of that type; once one is the chosen class the other two stay listed and greyed, with the reason
 * `ClassRefusalFor` gives), or when it holds points, even after the weapon that opened it came off. Every other tree is
 * not listed. The coordinating session's rulings the same day: a tree the screen does not list is refused by
 * `ShowTree` (false, one log line, the shown tree unchanged), and with nothing listed the screen says
 * `UCataclysmPassiveTreeWidget::NoTreeListedText`.
 *
 * A POSSESSED PLAYER WEARING THE STARTING GREATAXE, which carries Demonic, the default creation type.
 */
namespace CataclysmPassiveTreeListTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	const FName Demonic(TEXT("Demonic"));
	const TCHAR* MasochistRoot = TEXT("Masochist_basic_spine_000");

	/** The parts of one possessed player a test reads, and its passive screen. */
	struct FLister
	{
		ACataclysmPlayerCharacter* Character = nullptr;
		ACataclysmPlayerState* State = nullptr;
		UCataclysmPassiveTreeWidget* Screen = nullptr;

		bool IsComplete() const { return Character && State && Screen; }
	};

	/** One set-up check, and one that it wears a weapon carrying Demonic. */
	FLister SpawnLister(FAutomationTestBase& Test, UWorld* World)
	{
		FLister Made;
		ACataclysmPlayerState* PlayerState = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		Made.Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (PlayerState && Controller && Made.Character)
		{
			Controller->SetPlayerState(PlayerState);
			Controller->Possess(Made.Character);
			Made.State = Made.Character->GetPlayerState<ACataclysmPlayerState>();
			// `NewObject` RATHER THAN `CreateWidget`: a test world has no local player (see the screen test in
			// `CataclysmPassiveTreeTests.cpp`).
			Made.Screen = NewObject<UCataclysmPassiveTreeWidget>(Controller);
			if (Made.Screen && Made.State)
			{
				Made.Screen->SetPlayerStateForTests(Made.State);
			}
		}
		if (!Test.TestTrue(TEXT("set-up: a possessed player, its state and its passive screen"), Made.IsComplete()))
		{
			return FLister();
		}
		if (!Test.TestTrue(TEXT("set-up: it wears a weapon carrying Demonic"),
						   Made.State->WornWeaponDamageTypes().Contains(Demonic)))
		{
			return FLister();
		}
		return Made;
	}

	/** The three Demonic trees, as the node table names them, in its order. One set-up check. */
	TArray<FString> DemonicTrees(FAutomationTestBase& Test)
	{
		const TArray<FString> Trees =
			UCataclysmPassiveTree::ReachableTrees(UCataclysmPassiveTree::LoadNodeTable(), {Demonic});
		Test.TestEqual(TEXT("set-up: Demonic has three trees"), Trees.Num(), 3);
		return Trees;
	}

	/** Takes the starting Greataxe off into the bag (#2983). One check. */
	bool TakeTheWeaponOff(FAutomationTestBase& Test, const FLister& Lister)
	{
		return Test.TestEqual(TEXT("set-up: the Greataxe comes off"),
							  UCataclysmWearing::TakeOffInto(Lister.Character->GetInventory(),
															 Lister.Character->GetEquipment(),
															 ECataclysmGearSlot::Weapon1),
							  ECataclysmWearResult::TakenOff);
	}

	/** A list of trees as one string, so a mismatch prints both lists. */
	FString Joined(const TArray<FString>& Trees)
	{
		return FString::Join(Trees, TEXT(", "));
	}

	/** Whether the screen dims this tree's button, as it draws it. */
	bool Dims(const FLister& Lister, const FString& Tree)
	{
		UCataclysmChoiceButton* Button = NewObject<UCataclysmChoiceButton>();
		Lister.Screen->DescribeButtonForTests(*Button, FName(*Tree), /*bIsTree=*/true);
		return Button->IsDimmed();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveTreeListOneWeaponTest,
	"Cataclysm.PassiveTreeList.OneWeaponListsExactlyItsDamageTypesThreeTrees",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Greataxe, carrying Demonic: the screen lists exactly the three Demonic trees, none dimmed, and refuses a War tree.
 * CONTROL: the table has more trees than three, so the list is not every tree.
 */
bool FCataclysmPassiveTreeListOneWeaponTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTreeListTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLister Lister = SpawnLister(*this, World);
	const TArray<FString> Demonics = DemonicTrees(*this);
	if (!Lister.IsComplete() || Demonics.Num() != 3)
	{
		return false;
	}

	TestTrue(TEXT("CONTROL: the table has more trees than Demonic's three"), Lister.Screen->AllTrees().Num() > 3);
	TestEqual(TEXT("**the screen lists exactly the three Demonic trees**"), Joined(Lister.Screen->ListedTrees()), Joined(Demonics));
	for (const FString& Tree : Demonics)
	{
		TestFalse(*FString::Printf(TEXT("with no class chosen, %s is not dimmed"), *Tree), Dims(Lister, Tree));
	}

	TestTrue(TEXT("a Demonic tree can be shown"), Lister.Screen->ShowTree(Demonics[0]));
	TestFalse(TEXT("**a War tree, not listed, is refused**"), Lister.Screen->ShowTree(TEXT("Bulwark")));
	TestEqual(TEXT("and the tree shown stays as it was"), Lister.Screen->GetShownTree(), Demonics[0]);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveTreeListPointTest,
	"Cataclysm.PassiveTreeList.APointInOneLeavesTheOtherTwoListedAndGreyed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A point spent through the screen in the Masochist tree's starting node: the three Demonic trees are still listed,
 * the Masochist not dimmed and the other two dimmed with the class sentence as their tool tip.
 */
bool FCataclysmPassiveTreeListPointTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTreeListTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLister Lister = SpawnLister(*this, World);
	const TArray<FString> Demonics = DemonicTrees(*this);
	if (!Lister.IsComplete() || Demonics.Num() != 3)
	{
		return false;
	}
	if (!TestTrue(TEXT("set-up: the Masochist tree is shown"), Lister.Screen->ShowTree(TEXT("Masochist")))
		|| !TestTrue(TEXT("set-up: a point goes into its starting node"), Lister.Screen->SpendInto(FName(MasochistRoot))))
	{
		AddError(Lister.Screen->RefusalText().ToString());
		return false;
	}

	TestEqual(TEXT("**the three Demonic trees are still listed**"), Joined(Lister.Screen->ListedTrees()), Joined(Demonics));
	for (const FString& Tree : Demonics)
	{
		if (Tree == TEXT("Masochist"))
		{
			TestFalse(TEXT("the Masochist tree, the chosen class, is not dimmed"), Dims(Lister, Tree));
			continue;
		}
		TestTrue(*FString::Printf(TEXT("**%s, another Demonic class, is dimmed**"), *Tree), Dims(Lister, Tree));
		UCataclysmChoiceButton* Button = NewObject<UCataclysmChoiceButton>();
		Lister.Screen->DescribeButtonForTests(*Button, FName(*Tree), /*bIsTree=*/true);
		TestTrue(*FString::Printf(TEXT("with the class sentence as its tool tip: %s"),
								  *Button->GetToolTipText().ToString()),
				 Button->GetToolTipText().ToString().Contains(TEXT("Masochist")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveTreeListWeaponOffTest,
	"Cataclysm.PassiveTreeList.AfterTheWeaponComesOffOnlyTheTreeHoldingPointsIsListed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A point in the Masochist tree, then the Greataxe taken off: only the Masochist tree is listed, it is the tree a
 * screen opens on, and another Demonic tree is refused. CONTROL: before the weapon came off, three were listed.
 */
bool FCataclysmPassiveTreeListWeaponOffTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTreeListTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLister Lister = SpawnLister(*this, World);
	if (!Lister.IsComplete()
		|| !TestTrue(TEXT("set-up: the Masochist tree is shown"), Lister.Screen->ShowTree(TEXT("Masochist")))
		|| !TestTrue(TEXT("set-up: a point goes into its starting node"), Lister.Screen->SpendInto(FName(MasochistRoot))))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: with the weapon on, three trees are listed"), Lister.Screen->ListedTrees().Num(), 3);
	if (!TakeTheWeaponOff(*this, Lister))
	{
		return false;
	}

	TestTrue(TEXT("CONTROL: no weapon's damage type is worn now"), Lister.State->WornWeaponDamageTypes().IsEmpty());
	TestEqual(TEXT("**only the Masochist tree, which holds the point, is listed**"), Joined(Lister.Screen->ListedTrees()),
			  FString(TEXT("Masochist")));
	TestEqual(TEXT("and it is the tree a screen opens on"),
			  UCataclysmPassiveTree::TreeToOpenOn(UCataclysmPassiveTree::LoadNodeTable(),
												  Lister.State->GetPassiveAllocation(),
												  Lister.State->WornWeaponDamageTypes()),
			  FString(TEXT("Masochist")));
	TestFalse(TEXT("another Demonic tree, no longer listed, is refused"), Lister.Screen->ShowTree(TEXT("Ritualist")));
	TestEqual(TEXT("and the Masochist tree is still the one shown"), Lister.Screen->GetShownTree(),
			  FString(TEXT("Masochist")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPassiveTreeListNoneTest,
	"Cataclysm.PassiveTreeList.NoWeaponAndNoPointsListsNoneAndTheScreenSaysWhy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Greataxe taken off with no point spent: no tree is listed, no tree is opened on, the screen says
 * `NoTreeListedText`, and a Demonic tree is refused. CONTROL: the character still REACHES the Demonic trees (the
 * creation type, with nothing worn), so the empty list is the screen's rule and not reachability.
 */
bool FCataclysmPassiveTreeListNoneTest::RunTest(const FString&)
{
	using namespace CataclysmPassiveTreeListTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLister Lister = SpawnLister(*this, World);
	if (!Lister.IsComplete() || !TakeTheWeaponOff(*this, Lister))
	{
		return false;
	}

	TestEqual(TEXT("CONTROL: with nothing worn the character still reaches the three Demonic trees"),
			  Lister.Screen->ReachableTrees().Num(), 3);
	TestEqual(TEXT("**no tree is listed**"), Lister.Screen->ListedTrees().Num(), 0);
	TestTrue(TEXT("no tree is opened on"),
			 UCataclysmPassiveTree::TreeToOpenOn(UCataclysmPassiveTree::LoadNodeTable(),
												 Lister.State->GetPassiveAllocation(),
												 Lister.State->WornWeaponDamageTypes())
				 .IsEmpty());
	TestTrue(TEXT("no tree is shown"), Lister.Screen->GetShownTree().IsEmpty());
	TestEqual(TEXT("**and the screen says why**"), Lister.Screen->TreeText().ToString(),
			  FString(UCataclysmPassiveTreeWidget::NoTreeListedText));
	TestFalse(TEXT("a Demonic tree is refused"), Lister.Screen->ShowTree(TEXT("Masochist")));
	TestTrue(TEXT("and still no tree is shown"), Lister.Screen->GetShownTree().IsEmpty());
	return true;
}

#endif // WITH_AUTOMATION_TESTS
