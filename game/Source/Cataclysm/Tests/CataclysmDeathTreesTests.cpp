// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmClassStats.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPlayerClassStats.h"
// For the bucket, condition and scale an authored row's modifier carries.
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Interface/CataclysmPassiveTreeWidget.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "Misc/ScopeExit.h"

/**
 * The three Death class trees, entered as data on 2026-11-24.
 *
 * WHAT IS NEW HERE AND COULD GO WRONG WITHOUT AN ERROR. The Soul Collector is the
 * first class whose name holds a space. The tree files, the generator and the
 * save step each spell it their own way: the file is
 * `docs/Soul_Collector_Class_Tree_Final.json`, every row is named
 * `SoulCollector_...` because that is how the save step reads a node's tree back
 * out of its name, and the node table's `Tree` column says "Soul Collector",
 * because that is how `UCataclysmCharacterCreation::ClassesFor` spells the class
 * and `UCataclysmPassiveTree::TreeIsReachable` compares the two as written. A
 * slip in any one of those leaves a tree a Death character cannot reach, a node
 * no lookup finds, or a class line nothing reads -- and each of those imports
 * cleanly and fails silently.
 *
 * WHAT THESE ARE NOT. The Death trees' own mechanics -- Fervour per kill, its
 * decay, remains, the Siphon -- are later slices. These cover the data and the
 * forty-odd rows that are stats the game already had.
 */

namespace CataclysmDeathTreesTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	/** A possessed player character in this world, or null. The shape
	 *  `CataclysmPassiveTreeTests.cpp` uses for the screen test. */
	ACataclysmPlayerCharacter* SpawnPossessedDeathTreesPlayer(UWorld* World)
	{
		ACataclysmPlayerState* PlayerState = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		ACataclysmPlayerCharacter* Character =
			World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector,
														 FRotator::ZeroRotator);
		if (!PlayerState || !Controller || !Character)
		{
			return nullptr;
		}
		Controller->SetPlayerState(PlayerState);
		Controller->Possess(Character);
		return Character;
	}

	/** The one modifier a stat holds in a set of totals, or null when it holds
	 *  none or several. */
	const FCataclysmStatModifier* OnlyModifierOf(
		const TMap<FName, TArray<FCataclysmStatModifier>>& Totals, const TCHAR* Stat)
	{
		const TArray<FCataclysmStatModifier>* Found = Totals.Find(FName(Stat));
		return (Found && Found->Num() == 1) ? &(*Found)[0] : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathTreesReachableTest,
	"Cataclysm.DeathTrees.ADeathWeaponReachesTheThreeDeathTreesAndNoOther",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathTreesReachableTest::RunTest(const FString&)
{
	const FName Death(TEXT("Death"));
	const FName Demonic(TEXT("Demonic"));

	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the passive node table loads"), NodeTable))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	// EXACTLY THE THREE, in the table's sorted order. A Death weapon reaches no
	// Demonic or War tree, and every Death class has a tree to spend in.
	const TArray<FString> ForDeath =
		UCataclysmPassiveTree::ReachableTrees(NodeTable, {Death});
	TestEqual(TEXT("a Death character reaches three trees"), ForDeath.Num(), 3);
	TestTrue(TEXT("the Necromancer's"), ForDeath.Contains(TEXT("Necromancer")));
	TestTrue(TEXT("the Shadow's"), ForDeath.Contains(TEXT("Shadow")));
	TestTrue(TEXT("and the Soul Collector's, spelt with its space"),
			 ForDeath.Contains(TEXT("Soul Collector")));

	// THE CONTROL: a Demonic character reaches its own three and none of these.
	const TArray<FString> ForDemonic =
		UCataclysmPassiveTree::ReachableTrees(NodeTable, {Demonic});
	TestTrue(TEXT("a Demonic character reaches the Ravager"),
			 ForDemonic.Contains(TEXT("Ravager")));
	TestFalse(TEXT("and not the Soul Collector"),
			  ForDemonic.Contains(TEXT("Soul Collector")));
	TestFalse(TEXT("nor the Shadow"), ForDemonic.Contains(TEXT("Shadow")));

	// AND THE SPACE IS WHAT MAKES IT A CLASS. The row names drop it; the tree's
	// name must not, or no damage type would reach the tree at all.
	TestFalse(TEXT("\"SoulCollector\" is no class a damage type unlocks"),
			  UCataclysmPassiveTree::TreeIsReachable(TEXT("SoulCollector"), {Death}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathTreesNamedTest,
	"Cataclysm.DeathTrees.ADeathNodeIsNamedForItsTreeAndEachTreeStartsAtFervour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathTreesNamedTest::RunTest(const FString&)
{
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* EdgeTable = UCataclysmPassiveTree::LoadEdgeTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable)
		|| !TestNotNull(TEXT("the edge table loads"), EdgeTable))
	{
		return false;
	}

	// THE ROW NAME DROPS THE SPACE AND THE TREE KEEPS IT.
	const FCataclysmPassiveNodeRow* Root = UCataclysmPassiveTree::FindNode(
		NodeTable, FName(TEXT("SoulCollector_basic_spine_000")));
	if (!TestNotNull(TEXT("the Soul Collector's starting node is found by its row name"),
					 Root))
	{
		return false;
	}
	TestEqual(TEXT("its tree is the class as the game spells it"), Root->Tree,
			  FString(TEXT("Soul Collector")));
	TestEqual(TEXT("and it is the Fervour node"), Root->NodeName, FString(TEXT("Fervour")));
	TestNull(TEXT("no row is named with the space"),
			 UCataclysmPassiveTree::FindNode(
				 NodeTable, FName(TEXT("Soul Collector_basic_spine_000"))));

	// EACH OF THE THREE TREES HOLDS NODES, AND NONE IS UNDER THE SPACE-FREE NAME. The counts (73, 73 and 74) are no
	// longer pinned here: they only restated the tree files, and moved with every node the owner added (issue #2928).
	// Which nodes the table holds is the generator's to check against the files.
	TestTrue(TEXT("the Soul Collector has nodes"),
			 UCataclysmPassiveTree::NodesIn(NodeTable, TEXT("Soul Collector")).Num() > 0);
	TestTrue(TEXT("the Necromancer has nodes"),
			 UCataclysmPassiveTree::NodesIn(NodeTable, TEXT("Necromancer")).Num() > 0);
	TestTrue(TEXT("the Shadow has nodes"),
			 UCataclysmPassiveTree::NodesIn(NodeTable, TEXT("Shadow")).Num() > 0);
	TestEqual(TEXT("and no tree is called \"SoulCollector\""),
			  UCataclysmPassiveTree::NodesIn(NodeTable, TEXT("SoulCollector")).Num(), 0);

	// EACH STARTS FROM ONE NODE, AND IT IS THE ONE NAMED FERVOUR: the node that
	// says how the class fills the shared bar. An edge copied with the wrong
	// prefix would leave a second node open, or none.
	FCataclysmPassiveAllocation Nothing;
	for (const TCHAR* Tree : {TEXT("Soul Collector"), TEXT("Necromancer"), TEXT("Shadow")})
	{
		TArray<FString> Open;
		for (const FName& Node : UCataclysmPassiveTree::NodesIn(NodeTable, Tree))
		{
			const FCataclysmPassiveNodeRow* Row = UCataclysmPassiveTree::FindNode(NodeTable, Node);
			if (Row && Row->Kind != UCataclysmPassiveTree::CapstoneKind
				&& UCataclysmPassiveTree::EdgesAllow(NodeTable, EdgeTable, Nothing, Node))
			{
				Open.Add(Row->NodeName);
			}
		}
		TestEqual(*FString::Printf(TEXT("%s opens at one node"), Tree), Open.Num(), 1);
		TestTrue(*FString::Printf(TEXT("%s's open node is Fervour"), Tree),
				 Open.Num() == 1 && Open[0] == TEXT("Fervour"));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathTreesOneClassTest,
	"Cataclysm.DeathTrees.ADeathCharacterSpendsInOnlyOneOfTheThreeDeathTrees",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathTreesOneClassTest::RunTest(const FString&)
{
	using namespace CataclysmDeathTreesTest;

	const FName Death(TEXT("Death"));
	const FName Demonic(TEXT("Demonic"));

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// A PLAYER STATE WITH NO PAWN, so the damage type it carries is its creation
	// type alone (`ACataclysmPlayerState::CarriedDamageTypes`).
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	if (!TestNotNull(TEXT("a player state was spawned"), State))
	{
		return false;
	}
	State->SetCreationChoice(FName(TEXT("Dagger")), Death);

	const TArray<FString> Reachable = State->ReachableTrees();
	TestTrue(TEXT("a Death character reaches the Soul Collector's tree"),
			 Reachable.Contains(TEXT("Soul Collector")));

	// ONE POINT IN THE SOUL COLLECTOR CHOOSES IT AS THE DEATH CLASS.
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(FName(TEXT("SoulCollector_basic_spine_000")), 1);
	State->SetPassiveAllocation(Allocation, {});

	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	TestEqual(TEXT("the Soul Collector is the Death class chosen"),
			  UCataclysmPassiveTree::ClassChosenFor(NodeTable, State->GetPassiveAllocation(), Death),
			  FString(TEXT("Soul Collector")));
	TestEqual(TEXT("and no Demonic class is chosen by it"),
			  UCataclysmPassiveTree::ClassChosenFor(NodeTable, State->GetPassiveAllocation(), Demonic),
			  FString());

	// SO A POINT IN THE SHADOW IS REFUSED, AND THE REASON NAMES THE CLASS HELD.
	FString Reason;
	TestFalse(TEXT("a point in the Shadow's starting node is refused"),
			  State->SpendPassivePoint(FName(TEXT("Shadow_basic_spine_000")), Reason));
	TestTrue(FString::Printf(TEXT("and the reason names the Soul Collector: \"%s\""), *Reason),
			 Reason.Contains(TEXT("Soul Collector is your Death class")));

	// THE CONTROL: the Soul Collector's own tree is not refused for its class.
	TestTrue(TEXT("nothing refuses the class its own tree"),
			 UCataclysmPassiveTree::RefusalForClassChoice(
				 NodeTable, State->GetPassiveAllocation(), TEXT("Soul Collector"),
				 {Death}).IsEmpty());

	// AND A DEMONIC TREE IS REFUSED FOR THE WEAPON, not for the class.
	Reason.Reset();
	TestFalse(TEXT("a point in the Ravager is refused"),
			  State->SpendPassivePoint(FName(TEXT("Ravager_basic_spine_000")), Reason));
	TestTrue(FString::Printf(TEXT("because no weapon carries Demonic: \"%s\""), *Reason),
			 Reason.Contains(TEXT("No equipped weapon")));
	TestEqual(TEXT("and nothing was spent"), State->GetPassiveAllocation().Total(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathTreesRowsTest,
	"Cataclysm.DeathTrees.ADeathNodesRowGrantsItsStatOnlyWhileADeathWeaponIsCarried",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathTreesRowsTest::RunTest(const FString&)
{
	using namespace CataclysmDeathTreesTest;

	const FName Death(TEXT("Death"));
	const FName Demonic(TEXT("Demonic"));

	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("the node table loads"), NodeTable)
		|| !TestNotNull(TEXT("the effect table loads"), EffectTable))
	{
		return false;
	}

	// THE SHADOW'S Keen Edge, TWO POINTS: "+3% increased Critical Strike Chance
	// per point."
	FCataclysmPassiveAllocation KeenEdge;
	KeenEdge.Add(FName(TEXT("Shadow_basic_b_stem0")), 2);
	const TMap<FName, TArray<FCataclysmStatModifier>> WithDeath =
		UCataclysmPassiveTree::ModifiersFor(KeenEdge, NodeTable, EffectTable, {Death});
	const FCataclysmStatModifier* Chance = OnlyModifierOf(WithDeath, TEXT("crit_chance"));
	if (TestNotNull(TEXT("Keen Edge grants one critical strike chance modifier"), Chance))
	{
		TestEqual(TEXT("in the increased bucket"), Chance->Bucket, ECataclysmStatBucket::Increased);
		TestEqual(TEXT("worth 3 a point for 2 points"), Chance->Value, 6.0f);
	}

	// THE CONTROL: the same points with only a Demonic weapon grant nothing,
	// which is the owner's rule of 2026-08-25 reaching the new trees.
	const TMap<FName, TArray<FCataclysmStatModifier>> WithDemonic =
		UCataclysmPassiveTree::ModifiersFor(KeenEdge, NodeTable, EffectTable, {Demonic});
	TestNull(TEXT("with a Demonic weapon Keen Edge grants nothing"),
			 WithDemonic.Find(FName(TEXT("crit_chance"))));

	// A SCALED ROW AND A CONDITIONED ROW CARRY THEIR SCALE AND CONDITION. Held
	// Breath: "+1% increased damage per point for every full 20 Fervour you
	// currently hold". Executioner: "100% more damage against enemies below 30%
	// health".
	FCataclysmPassiveAllocation Shadow;
	Shadow.Add(FName(TEXT("Shadow_basic_spine_005")), 3);
	Shadow.Add(FName(TEXT("Shadow_keystone_b_kA")), 1);
	const TMap<FName, TArray<FCataclysmStatModifier>> ShadowRows =
		UCataclysmPassiveTree::ModifiersFor(Shadow, NodeTable, EffectTable, {Death});
	const TArray<FCataclysmStatModifier>* Attack = ShadowRows.Find(FName(TEXT("attack_damage")));
	if (TestNotNull(TEXT("the two nodes grant attack damage"), Attack)
		&& TestEqual(TEXT("two attack damage modifiers"), Attack->Num(), 2))
	{
		const FCataclysmStatModifier* Held = nullptr;
		const FCataclysmStatModifier* Low = nullptr;
		for (const FCataclysmStatModifier& Each : *Attack)
		{
			(Each.Bucket == ECataclysmStatBucket::More ? Low : Held) = &Each;
		}
		if (TestNotNull(TEXT("Held Breath's"), Held) && TestNotNull(TEXT("Executioner's"), Low))
		{
			TestEqual(TEXT("Held Breath is 1 a point for 3 points"), Held->Value, 3.0f);
			TestEqual(TEXT("scaled by the Fervour held"), Held->Scale,
					  ECataclysmStatScale::PerPointOfClassResourceHeld);
			TestEqual(TEXT("in steps of 20"), Held->ScaleStep, 20.0f);
			TestEqual(TEXT("Executioner is 100% more"), Low->Value, 100.0f);
			TestEqual(TEXT("against a target below a share of its health"), Low->Condition,
					  ECataclysmStatCondition::TargetHealthBelowPercent);
			TestEqual(TEXT("of 30%"), Low->ConditionValue, 30.0f);
		}
	}

	// AND A SOUL COLLECTOR ROW, under the space-free row name. Deep Urn: "+2%
	// increased maximum Fervour per point".
	FCataclysmPassiveAllocation DeepUrn;
	DeepUrn.Add(FName(TEXT("SoulCollector_basic_spine_008")), 4);
	// KEPT IN A LOCAL: the modifier found is a pointer into this map.
	const TMap<FName, TArray<FCataclysmStatModifier>> DeepUrnRows =
		UCataclysmPassiveTree::ModifiersFor(DeepUrn, NodeTable, EffectTable, {Death});
	const FCataclysmStatModifier* Pool = OnlyModifierOf(DeepUrnRows, TEXT("class_resource"));
	if (TestNotNull(TEXT("Deep Urn grants maximum Fervour"), Pool))
	{
		TestEqual(TEXT("2 a point for 4 points"), Pool->Value, 8.0f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathTreesClassLinesTest,
	"Cataclysm.DeathTrees.TheThreeDeathClassLinesAreReadUnderTheClassesOwnNames",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathTreesClassLinesTest::RunTest(const FString&)
{
	const UDataTable* Table = UCataclysmPlayerClassStats::LoadTable();
	if (!TestNotNull(TEXT("the class stat table loads"), Table))
	{
		return false;
	}

	// LEVEL 20, SO THE PER-LEVEL GAIN IS IN EVERY FIGURE: base + 19 x gain.
	// The Soul Collector's health is 115 + 19 x 17 and the Necromancer's armour
	// 15 + 19 x 2. The Shadow's area of effect has no gain: 90 at every level.
	TestEqual(TEXT("the Soul Collector's health, read with the space in its name"),
			  UCataclysmClassStats::BaseFor(Table, TEXT("Soul Collector"), TEXT("max_health"), 20),
			  438.0f);
	TestEqual(TEXT("the Necromancer's armour"),
			  UCataclysmClassStats::BaseFor(Table, TEXT("Necromancer"), TEXT("armor"), 20), 53.0f);
	TestEqual(TEXT("the Shadow's smaller area of effect"),
			  UCataclysmClassStats::BaseFor(Table, TEXT("Shadow"), TEXT("area_of_effect"), 20), 90.0f);

	// WHAT EACH REFUSES IS NOUGHT, and that is the design: the Shadow takes no
	// armour, and no class -- the Shadow included -- has a base of evasion; the
	// Shadow's comes from its tree's Counterstroke.
	TestEqual(TEXT("the Shadow has no armour"),
			  UCataclysmClassStats::BaseFor(Table, TEXT("Shadow"), TEXT("armor"), 20), 0.0f);
	TestEqual(TEXT("the Shadow has no evasion from its class"),
			  UCataclysmClassStats::BaseFor(Table, TEXT("Shadow"), TEXT("evasion"), 20), 0.0f);

	// THE CONTROL: the space-free spelling names no line, so it falls back to
	// the shared default, 100 + 19 x 15. A character on that line would have
	// none of what its class is for.
	TestEqual(TEXT("\"SoulCollector\" reads the default line"),
			  UCataclysmClassStats::BaseFor(Table, TEXT("SoulCollector"), TEXT("max_health"), 20),
			  385.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathTreesScreenTest,
	"Cataclysm.DeathTrees.ThePassiveScreenShowsTheSoulCollectorsWholeTree",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathTreesScreenTest::RunTest(const FString&)
{
	using namespace CataclysmDeathTreesTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedDeathTreesPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}
	APlayerController* Controller = Cast<APlayerController>(Character->GetController());
	ACataclysmPlayerState* State = Character->GetPlayerState<ACataclysmPlayerState>();
	if (!TestNotNull(TEXT("a controller"), Controller) || !TestNotNull(TEXT("a player state"), State))
	{
		return false;
	}

	// `NewObject` RATHER THAN `CreateWidget`, for the reason the screen test in
	// `CataclysmPassiveTreeTests.cpp` gives: a world made for a test has no
	// local player, and `CreateWidget` refuses a controller without one.
	UCataclysmPassiveTreeWidget* Screen = NewObject<UCataclysmPassiveTreeWidget>(Controller);
	if (!TestNotNull(TEXT("the screen was created"), Screen))
	{
		return false;
	}
	Screen->SetPlayerStateForTests(State);

	// A DAGGER CARRYING DEATH IN THE FIRST HAND, over the starting Greataxe (Demonic), since the screen lists only the
	// trees of a worn weapon's damage type (issue #2984). Until then the Soul Collector's tree was shown to a Demonic
	// character too.
	FCataclysmItem DeathDagger;
	DeathDagger.Base = FName(TEXT("Weapon_Dagger"));
	DeathDagger.DamageTypes = {FName(TEXT("Death"))};
	FCataclysmItem CameOff;
	FCataclysmItem AlsoCameOff;
	const ECataclysmEquipResult Worn =
		Character->GetEquipment()->EquipInto(DeathDagger, ECataclysmGearSlot::Weapon1, CameOff, AlsoCameOff);
	if (!TestTrue(TEXT("set-up: the Death dagger is worn"),
				  Worn == ECataclysmEquipResult::Equipped || Worn == ECataclysmEquipResult::Swapped)
		|| !TestTrue(TEXT("set-up: and the screen lists the Soul Collector's tree"),
					 Screen->ListedTrees().Contains(TEXT("Soul Collector"))))
	{
		return false;
	}

	TestTrue(TEXT("the Soul Collector's tree can be shown"), Screen->ShowTree(TEXT("Soul Collector")));
	TestEqual(TEXT("and it is the one shown"), Screen->GetShownTree(), FString(TEXT("Soul Collector")));
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the passive node table loads"), NodeTable))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: the table holds nodes for the Soul Collector"),
			 UCataclysmPassiveTree::NodesIn(NodeTable, TEXT("Soul Collector")).Num() > 0);
	TestEqual(TEXT("with every one of its nodes, as many as the table holds for it"), Screen->ShownNodes().Num(),
			  UCataclysmPassiveTree::NodesIn(NodeTable, TEXT("Soul Collector")).Num());

	// THE CONTROL: the row names' spelling is not a tree the screen knows, and
	// asking for it leaves the shown tree where it was.
	TestFalse(TEXT("\"SoulCollector\" is not a tree"), Screen->ShowTree(TEXT("SoulCollector")));
	TestEqual(TEXT("so the Soul Collector's is still shown"), Screen->GetShownTree(),
			  FString(TEXT("Soul Collector")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathTreesRealActionRowTest,
	"Cataclysm.DeathTrees.KillChainsRealRowsCountASoulCollectorsKillsThroughThePortsBuilder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A REAL ACTION ROW, END TO END (asked by the coordinating session on 2026-11-25, the Death trees' slice C2). Kill
 * Chain's two rows in `DT_PassiveEffects` as the generator wrote them (`own_stacks` on the `kill` event, 2 seconds,
 * up to 10, 0.5% a point; eight rows, 1% at each of 2, 4, 6 and 8 points, until the owner's edit of 2026-12-19), copied
 * by the passive row port and built by the enchantment rows' builder through the equipment's refresh, as the game does
 * for a real level 10 Death character holding a Death weapon. A kill announced for the character grants one stack, a
 * second kill a second later a second, and both lapse
 * together 2 seconds after the last. THE CONTROL: the same character with only the starting node gets no action and no
 * stack from the same kill.
 */
bool FCataclysmDeathTreesRealActionRowTest::RunTest(const FString&)
{
	using namespace CataclysmDeathTreesTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerState* SpawnedState = World->SpawnActor<ACataclysmPlayerState>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	ACataclysmPlayerCharacter* Character =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!SpawnedState || !Controller || !Character)
	{
		AddError(TEXT("A possessed player could not be built."));
		return false;
	}
	Controller->SetPlayerState(SpawnedState);
	Controller->Possess(Character);
	ACataclysmPlayerState* State = Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* System = State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	if (!TestNotNull(TEXT("set-up: the player state"), State) || !TestNotNull(TEXT("set-up: equipment"), Equipment)
		|| !TestNotNull(TEXT("set-up: the ability system"), System) || !TestNotNull(TEXT("set-up: the combat events"), Events))
	{
		return false;
	}
	State->SetCreationChoice(FName(TEXT("Dagger")), FName(TEXT("Death")));
	// THE STARTING WEAPON TAKEN OFF: `ACataclysmPlayerCharacter::GiveStartingWeapon` made it at spawn with the default
	// damage type, before Death was chosen, so it carried the character to the Demonic trees and no Death tree was
	// reachable. Window death3-w2 found it. With nothing worn the creation type is what the character carries.
	Equipment->UnequipEverything();
	State->SetLevelAndExperience(10, 0);
	Equipment->RefreshAttributes(System);
	if (!TestTrue(TEXT("set-up: a Death character reaches the Soul Collector tree"),
			State->ReachableTrees().Contains(TEXT("Soul Collector"))))
	{
		return false;
	}

	const FName Root(TEXT("SoulCollector_basic_spine_000"));
	const FName KillChain(TEXT("SoulCollector_basic_b_a0"));
	const FName StackKey(TEXT("Passive_SoulCollector_basic_b_a0:attack_damage"));
	const auto ActionsUnderTheKey = [System, &StackKey]()
	{
		TArray<FCataclysmPoolAction> Found;
		for (const FCataclysmPoolAction& Action : System->GetPoolActions())
		{
			if (Action.StackKey == StackKey)
			{
				Found.Add(Action);
			}
		}
		return Found;
	};
	float AlongX = 600.0f;
	const auto KillOne = [World, Events, Character, &AlongX]()
	{
		ACataclysmEnemyCharacter* Creature =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector(AlongX, 0.0f, 0.0f), FRotator::ZeroRotator);
		AlongX += 300.0f;
		if (!Creature)
		{
			return false;
		}
		FCataclysmDeathNotice Notice;
		Notice.Victim = Creature;
		Notice.Killer = Character;
		Events->OnDeath.Broadcast(Notice);
		return true;
	};

	// THE CONTROL FIRST: the starting node alone.
	FCataclysmPassiveAllocation RootOnly;
	RootOnly.Add(Root, 1);
	State->SetPassiveAllocation(RootOnly, TArray<FName>());
	Equipment->RefreshAttributes(System);
	TestEqual(TEXT("control: without Kill Chain no action is handed over under its key"),
			  ActionsUnderTheKey().Num(), 0);
	if (!TestTrue(TEXT("set-up: a kill"), KillOne()))
	{
		return false;
	}
	TestEqual(TEXT("control: and a kill grants no stack"), System->OwnStacksHeld(StackKey), 0);

	// KILL CHAIN, EIGHT POINTS: one row a point on attack damage and one on spell damage, 0.5% a point, so 4% a stack.
	FCataclysmPassiveAllocation WithKillChain = RootOnly;
	WithKillChain.Add(KillChain, 8);
	State->SetPassiveAllocation(WithKillChain, TArray<FName>());
	Equipment->RefreshAttributes(System);
	const TArray<FCataclysmPoolAction> Granting = ActionsUnderTheKey();
	if (!TestTrue(TEXT("Kill Chain's rows are handed over as actions under its key"), Granting.Num() > 0))
	{
		return false;
	}
	for (const FCataclysmPoolAction& Action : Granting)
	{
		TestEqual(TEXT("each on a kill"), Action.Event, FName(TEXT("kill")));
		TestEqual(TEXT("with a 2 second window"), Action.StackSeconds, 2.0f, 0.001f);
		TestEqual(TEXT("and a cap of 10"), Action.StackCap, 10);
	}
	int32 KeyedModifiers = 0;
	if (const FCataclysmStatInputs* Attack = System->GetStatInputs(FName(TEXT("attack_damage"))))
	{
		for (const FCataclysmStatModifier& Modifier : Attack->Modifiers)
		{
			if (Modifier.Scale == ECataclysmStatScale::PerOwnStack && Modifier.StackKey == StackKey)
			{
				++KeyedModifiers;
				TestEqual(TEXT("attack damage's modifier is 4% a stack, 0.5% for each of 8 points"), Modifier.Value, 4.0f,
						  0.001f);
			}
		}
	}
	TestEqual(TEXT("one attack damage modifier reads the stacks"), KeyedModifiers, 1);

	TestEqual(TEXT("before a kill, no stack"), System->OwnStacksHeld(StackKey), 0);
	KillOne();
	TestEqual(TEXT("a kill grants one stack"), System->OwnStacksHeld(StackKey), 1);
	CataclysmTestWorld::RunClock(World, 1.0f);
	KillOne();
	TestEqual(TEXT("a kill a second later grants a second"), System->OwnStacksHeld(StackKey), 2);
	CataclysmTestWorld::RunClock(World, 2.5f);
	TestEqual(TEXT("and both lapse together 2 seconds after the last kill"), System->OwnStacksHeld(StackKey), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathTreesPerfectHunterTest,
	"Cataclysm.DeathTrees.PerfectHuntersKillStacksEachLapseAloneThroughThePortsBuilder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * AN UNCAPPED KILL STACK, END TO END: the owner's edit of the Shadow tree, slice S2 (2026-12-20), ruled by the
 * coordinating session (J1 (a)). Perfect Hunter's evasion row in `DT_PassiveEffects` as the generator wrote it
 * (`own_stacks` on the `kill` event, 4 seconds, NO CAP, 5% increased), copied by the passive row port and built by the
 * enchantment rows' builder, as Kill Chain's test above does. "Each enemy you kill gives you +5% increased Evasion chance
 * for 4 seconds": a kill grants one stack, a kill 2 seconds later a second, and 4.5 seconds after the first the first has
 * lapsed ALONE while the second still stands, so 1 -- stacks that lapse together, as Kill Chain's do, would still be 2.
 * Two seconds later the second has lapsed too. THE CONTROL: the same character with only the starting node gets no action
 * and no stack from the same kill.
 */
bool FCataclysmDeathTreesPerfectHunterTest::RunTest(const FString&)
{
	using namespace CataclysmDeathTreesTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerState* SpawnedState = World->SpawnActor<ACataclysmPlayerState>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	ACataclysmPlayerCharacter* Character =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!SpawnedState || !Controller || !Character)
	{
		AddError(TEXT("A possessed player could not be built."));
		return false;
	}
	Controller->SetPlayerState(SpawnedState);
	Controller->Possess(Character);
	ACataclysmPlayerState* State = Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* System = State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	if (!TestNotNull(TEXT("set-up: the player state"), State) || !TestNotNull(TEXT("set-up: equipment"), Equipment)
		|| !TestNotNull(TEXT("set-up: the ability system"), System) || !TestNotNull(TEXT("set-up: the combat events"), Events))
	{
		return false;
	}
	State->SetCreationChoice(FName(TEXT("Dagger")), FName(TEXT("Death")));
	// The starting weapon taken off, as Kill Chain's test above explains.
	Equipment->UnequipEverything();
	State->SetLevelAndExperience(10, 0);
	Equipment->RefreshAttributes(System);
	if (!TestTrue(TEXT("set-up: a Death character reaches the Shadow tree"),
			State->ReachableTrees().Contains(TEXT("Shadow"))))
	{
		return false;
	}

	const FName Root(TEXT("Shadow_basic_spine_000"));
	const FName PerfectHunter(TEXT("Shadow_keystone_spine_002"));
	const FName StackKey(TEXT("Passive_Shadow_keystone_spine_002:evasion"));
	const auto ActionsUnderTheKey = [System, &StackKey]()
	{
		TArray<FCataclysmPoolAction> Found;
		for (const FCataclysmPoolAction& Action : System->GetPoolActions())
		{
			if (Action.StackKey == StackKey)
			{
				Found.Add(Action);
			}
		}
		return Found;
	};
	float AlongX = 600.0f;
	const auto KillOne = [World, Events, Character, &AlongX]()
	{
		ACataclysmEnemyCharacter* Creature =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector(AlongX, 0.0f, 0.0f), FRotator::ZeroRotator);
		AlongX += 300.0f;
		if (!Creature)
		{
			return false;
		}
		FCataclysmDeathNotice Notice;
		Notice.Victim = Creature;
		Notice.Killer = Character;
		Events->OnDeath.Broadcast(Notice);
		return true;
	};

	// THE CONTROL FIRST: the starting node alone.
	FCataclysmPassiveAllocation RootOnly;
	RootOnly.Add(Root, 1);
	State->SetPassiveAllocation(RootOnly, TArray<FName>());
	Equipment->RefreshAttributes(System);
	TestEqual(TEXT("control: without Perfect Hunter no action is handed over under its key"),
			  ActionsUnderTheKey().Num(), 0);
	if (!TestTrue(TEXT("set-up: a kill"), KillOne()))
	{
		return false;
	}
	TestEqual(TEXT("control: and a kill grants no stack"), System->OwnStacksHeld(StackKey), 0);

	FCataclysmPassiveAllocation WithPerfectHunter = RootOnly;
	WithPerfectHunter.Add(PerfectHunter, 1);
	State->SetPassiveAllocation(WithPerfectHunter, TArray<FName>());
	Equipment->RefreshAttributes(System);
	const TArray<FCataclysmPoolAction> Granting = ActionsUnderTheKey();
	if (!TestEqual(TEXT("Perfect Hunter's evasion row is handed over as one action under its key"), Granting.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("on a kill"), Granting[0].Event, FName(TEXT("kill")));
	TestEqual(TEXT("with a 4 second window"), Granting[0].StackSeconds, 4.0f, 0.001f);
	TestEqual(TEXT("no cap"), Granting[0].StackCap, 0);
	TestTrue(TEXT("and its stacks lapse alone"), Granting[0].bOwnStacksLapseAlone);

	TestEqual(TEXT("before a kill, no stack"), System->OwnStacksHeld(StackKey), 0);
	KillOne();
	TestEqual(TEXT("a kill grants one stack"), System->OwnStacksHeld(StackKey), 1);
	CataclysmTestWorld::RunClock(World, 2.0f);
	KillOne();
	TestEqual(TEXT("a kill 2 seconds later grants a second"), System->OwnStacksHeld(StackKey), 2);
	CataclysmTestWorld::RunClock(World, 2.5f);
	TestEqual(TEXT("4.5 seconds after the first kill, the first stack has lapsed alone and the second stands"),
			  System->OwnStacksHeld(StackKey), 1);
	CataclysmTestWorld::RunClock(World, 2.0f);
	TestEqual(TEXT("and 4.5 seconds after the second kill, the second has lapsed too"), System->OwnStacksHeld(StackKey), 0);
	return true;
}

namespace CataclysmDeathTreesTest
{
	/** One point in the Shadow capstone `Node`, `Option` chosen, as the War vows' tests take one. */
	FCataclysmPassiveAllocation ShadowCapstoneTaking(const TCHAR* Node, int32 Option)
	{
		FCataclysmPassiveAllocation Allocation;
		Allocation.Add(FName(Node), 1);
		Allocation.SetChosenOption(FName(Node), Option);
		return Allocation;
	}

	/**
	 * A possessed level 10 Death character holding nothing, so its creation type carries it to the Shadow tree, as
	 * Perfect Hunter's test above builds it. False, with an error, when any part is missing.
	 */
	bool BuildShadowCharacter(FAutomationTestBase& Test, UWorld* World, ACataclysmPlayerCharacter*& Character,
							  ACataclysmPlayerState*& State, UCataclysmEquipmentComponent*& Equipment,
							  UCataclysmAbilitySystemComponent*& System)
	{
		Character = SpawnPossessedDeathTreesPlayer(World);
		State = Character ? Character->GetPlayerState<ACataclysmPlayerState>() : nullptr;
		Equipment = Character ? Character->GetEquipment() : nullptr;
		System = State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
		if (!Test.TestNotNull(TEXT("set-up: a possessed player"), Character)
			|| !Test.TestNotNull(TEXT("set-up: the player state"), State)
			|| !Test.TestNotNull(TEXT("set-up: equipment"), Equipment)
			|| !Test.TestNotNull(TEXT("set-up: the ability system"), System))
		{
			return false;
		}
		State->SetCreationChoice(FName(TEXT("Dagger")), FName(TEXT("Death")));
		Equipment->UnequipEverything();
		State->SetLevelAndExperience(10, 0);
		Equipment->RefreshAttributes(System);
		return Test.TestTrue(TEXT("set-up: a Death character reaches the Shadow tree"),
							 State->ReachableTrees().Contains(TEXT("Shadow")));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathTreesChainExecutionTest,
	"Cataclysm.DeathTrees.ChainExecutionsKillStacksOfCriticalMultiplierEachLapseAlone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE SHADOW TREE'S SLICE S4 (2026-12-20): Chain Execution, the Third Cut's option 2, "Each kill gives you +10%
 * increased Critical Strike Multiplier for 4 seconds." Its row in `DT_PassiveEffects` as the generator wrote it, through
 * the player's real allocation: one own stack a kill, 4 seconds, NO CAP, each lapsing alone (J1 (a), as Perfect
 * Hunter's above). Three kills a second apart hold three stacks; 4.5 seconds after the first, the first has lapsed alone
 * and two stand -- stacks that lapse together would still be three; 6.5 seconds after it, none. THE CONTROL: the same
 * capstone with Shadow Step chosen hands over no action under Chain Execution's key, and a kill grants nothing.
 */
bool FCataclysmDeathTreesChainExecutionTest::RunTest(const FString&)
{
	using namespace CataclysmDeathTreesTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Character = nullptr;
	ACataclysmPlayerState* State = nullptr;
	UCataclysmEquipmentComponent* Equipment = nullptr;
	UCataclysmAbilitySystemComponent* System = nullptr;
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	if (!BuildShadowCharacter(*this, World, Character, State, Equipment, System)
		|| !TestNotNull(TEXT("set-up: the combat events"), Events))
	{
		return false;
	}

	const TCHAR* const ThirdCut = TEXT("Shadow_capstone_100");
	const FString KeyPrefix(TEXT("Passive_Shadow_capstone_100_Option2:"));
	const auto ChainActions = [System, &KeyPrefix]()
	{
		TArray<FCataclysmPoolAction> Found;
		for (const FCataclysmPoolAction& Action : System->GetPoolActions())
		{
			if (Action.StackKey.ToString().StartsWith(KeyPrefix))
			{
				Found.Add(Action);
			}
		}
		return Found;
	};
	float AlongX = 600.0f;
	const auto KillOne = [World, Events, Character, &AlongX]()
	{
		ACataclysmEnemyCharacter* Creature =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector(AlongX, 0.0f, 0.0f), FRotator::ZeroRotator);
		AlongX += 300.0f;
		if (!Creature)
		{
			return false;
		}
		FCataclysmDeathNotice Notice;
		Notice.Victim = Creature;
		Notice.Killer = Character;
		Events->OnDeath.Broadcast(Notice);
		return true;
	};

	// THE CONTROL FIRST: Shadow Step chosen.
	State->SetPassiveAllocation(ShadowCapstoneTaking(ThirdCut, 1), TArray<FName>());
	Equipment->RefreshAttributes(System);
	TestEqual(TEXT("control: with Shadow Step chosen no action is handed over under Chain Execution's key"),
			  ChainActions().Num(), 0);

	State->SetPassiveAllocation(ShadowCapstoneTaking(ThirdCut, 2), TArray<FName>());
	Equipment->RefreshAttributes(System);
	const TArray<FCataclysmPoolAction> Granting = ChainActions();
	if (!TestEqual(TEXT("Chain Execution's row is handed over as one action"), Granting.Num(), 1))
	{
		return false;
	}
	const FName StackKey = Granting[0].StackKey;
	TestEqual(TEXT("its key names the critical strike multiplier"), StackKey,
			  FName(TEXT("Passive_Shadow_capstone_100_Option2:crit_multiplier")));
	TestEqual(TEXT("on a kill"), Granting[0].Event, FName(TEXT("kill")));
	TestEqual(TEXT("with a 4 second window"), Granting[0].StackSeconds, 4.0f, 0.001f);
	TestEqual(TEXT("no cap"), Granting[0].StackCap, 0);
	TestTrue(TEXT("and its stacks lapse alone"), Granting[0].bOwnStacksLapseAlone);
	TestFalse(TEXT("and it is no longer the next-hit charge"), Granting[0].bNextHitCritical);

	TestEqual(TEXT("before a kill, no stack"), System->OwnStacksHeld(StackKey), 0);
	if (!TestTrue(TEXT("set-up: a kill"), KillOne()))
	{
		return false;
	}
	TestEqual(TEXT("a kill grants one stack"), System->OwnStacksHeld(StackKey), 1);
	CataclysmTestWorld::RunClock(World, 1.0f);
	KillOne();
	CataclysmTestWorld::RunClock(World, 1.0f);
	KillOne();
	TestEqual(TEXT("three kills a second apart hold three stacks"), System->OwnStacksHeld(StackKey), 3);
	CataclysmTestWorld::RunClock(World, 2.5f);
	TestEqual(TEXT("4.5 seconds after the first kill, the first stack has lapsed alone and two stand"),
			  System->OwnStacksHeld(StackKey), 2);
	CataclysmTestWorld::RunClock(World, 2.0f);
	TestEqual(TEXT("and 4.5 seconds after the third kill, all three have lapsed"), System->OwnStacksHeld(StackKey), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathTreesQuickeningTest,
	"Cataclysm.DeathTrees.QuickeningHalvesTheGapBetweenTicksAndDoublesEveryDamageOverTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE SHADOW TREE'S SLICE S4 (2026-12-20): Quickening, the First Cut's option 3, "+100% increased damage over time
 * frequency." Its row in `DT_PassiveEffects` as the generator wrote it, unscoped (J3 (a)), through the player's real
 * allocation and `UCataclysmSkillEffects::DamageOverTimeNumbers`. Against the same capstone with Opening Strike chosen,
 * THE CONTROL: the gap between ticks is half, each tick deals the same, the duration is the same, and so the total is
 * twice (J2 (a)). Asked with no tags, which asks only unscoped rows, and with Poison's tag, so it reaches an ailment's
 * own question too.
 */
bool FCataclysmDeathTreesQuickeningTest::RunTest(const FString&)
{
	using namespace CataclysmDeathTreesTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Character = nullptr;
	ACataclysmPlayerState* State = nullptr;
	UCataclysmEquipmentComponent* Equipment = nullptr;
	UCataclysmAbilitySystemComponent* System = nullptr;
	if (!BuildShadowCharacter(*this, World, Character, State, Equipment, System))
	{
		return false;
	}

	const TCHAR* const FirstCut = TEXT("Shadow_capstone_25");
	FGameplayTagContainer Poison;
	Poison.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Keyword.DoT.Poison"))));
	const FGameplayTagContainer Unscoped;
	const auto Numbers = [System](const FGameplayTagContainer& Tags)
	{
		return UCataclysmSkillEffects::DamageOverTimeNumbers(System, /*DamagePerTick=*/20.0f,
															 /*DurationSeconds=*/4.0f, Tags);
	};

	State->SetPassiveAllocation(ShadowCapstoneTaking(FirstCut, 1), TArray<FName>());
	Equipment->RefreshAttributes(System);
	const FCataclysmDamageOverTimeNumbers Control = Numbers(Unscoped);
	const FCataclysmDamageOverTimeNumbers ControlPoison = Numbers(Poison);
	if (!TestTrue(TEXT("set-up: with Opening Strike chosen the effect ticks"), Control.SecondsPerTick > 0.0f)
		|| !TestTrue(TEXT("set-up: and deals something"), Control.TotalDamage > 0.0f))
	{
		return false;
	}

	State->SetPassiveAllocation(ShadowCapstoneTaking(FirstCut, 3), TArray<FName>());
	Equipment->RefreshAttributes(System);
	const FCataclysmDamageOverTimeNumbers Quick = Numbers(Unscoped);
	TestEqual(TEXT("Quickening halves the gap between ticks"), Quick.SecondsPerTick, Control.SecondsPerTick / 2.0f,
			  0.0001f);
	TestEqual(TEXT("and leaves what one tick deals alone"), Quick.DamagePerTick, Control.DamagePerTick, 0.001f);
	TestEqual(TEXT("and the duration alone"), Quick.DurationSeconds, Control.DurationSeconds, 0.001f);
	TestEqual(TEXT("so the total is twice"), Quick.TotalDamage, Control.TotalDamage * 2.0f, 0.01f);
	const FCataclysmDamageOverTimeNumbers QuickPoison = Numbers(Poison);
	TestEqual(TEXT("and a Poison's total is twice too"), QuickPoison.TotalDamage, ControlPoison.TotalDamage * 2.0f,
			  0.01f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
