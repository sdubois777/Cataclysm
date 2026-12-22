// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "Misc/ScopeExit.h"

/**
 * THE WAR VOW OPTIONS' FIRST SLICE, 2026-11-25: nine rows on eight options, each on a stat, scale, condition or pool
 * action the game already reads, on the coordinating session's rulings on the vow survey that day.
 *
 * WHAT IS EXERCISED: the generated table, as the game loads it, through the two ways a passive row reaches a character
 * -- `UCataclysmPassiveTree::ModifiersFor` for a stat row and `EnchantmentRowsFor` for a row stating an action or a
 * second condition -- with the option taken and, as the control, another option of the same capstone taken; and the two
 * health oaths handed to a real War player's pool actions by `ACataclysmPlayerState::SetPassiveAllocation`. What each
 * pool action then does on a block or a second is the pool actions' own tests'.
 *
 * Helper types and functions are named after the subject, so no unity build meets two of one name.
 */
namespace CataclysmWarVowsV1Test
{
	/** A capstone with one point and `Option` taken. */
	FCataclysmPassiveAllocation WarVowsV1Taking(const TCHAR* Node, int32 Option)
	{
		FCataclysmPassiveAllocation Allocation;
		Allocation.Add(FName(Node), 1);
		Allocation.SetChosenOption(FName(Node), Option);
		return Allocation;
	}

	/** What the generated stat rows of `Node`'s `Option` give `Stat`, judged by the pipeline from `Base` in `State`. */
	FCataclysmStatBreakdown WarVowsV1Stat(const UDataTable* Nodes, const UDataTable* Effects, const TCHAR* Node,
										  int32 Option, const TCHAR* Stat, float Base,
										  const FCataclysmStatConditions& State)
	{
		const TMap<FName, TArray<FCataclysmStatModifier>> Granted = UCataclysmPassiveTree::ModifiersFor(
			WarVowsV1Taking(Node, Option), Nodes, Effects, {FName(TEXT("War"))});
		const TArray<FCataclysmStatModifier>* Rows = Granted.Find(FName(Stat));
		if (!Rows)
		{
			FCataclysmStatBreakdown None;
			None.Final = Base;
			return None;
		}
		return UCataclysmStatPipeline::Evaluate(Base, *Rows, FGameplayTagContainer(), State);
	}

	/** The rows of `Node`'s `Option` copied for the enchantment builder, with this stat or action. */
	TArray<FCataclysmEnchantmentEffectRow> WarVowsV1Copies(const UDataTable* Nodes, const UDataTable* Effects,
														   const TCHAR* Node, int32 Option, const TCHAR* StatOrAction)
	{
		TArray<FCataclysmEnchantmentEffectRow> Found;
		for (const FCataclysmEnchantmentEffectRow& Row : UCataclysmPassiveTree::EnchantmentRowsFor(
				 WarVowsV1Taking(Node, Option), Nodes, Effects, {FName(TEXT("War"))}))
		{
			if (Row.Stat == StatOrAction || Row.Action == StatOrAction)
			{
				Found.Add(Row);
			}
		}
		return Found;
	}

	/** How many of `System`'s pool actions move health on `Event`. */
	TArray<FCataclysmPoolAction> WarVowsV1HealthActions(const UCataclysmAbilitySystemComponent* System, const TCHAR* Event)
	{
		TArray<FCataclysmPoolAction> Found;
		for (const FCataclysmPoolAction& Action : System->GetPoolActions())
		{
			if (Action.Pool == FName(TEXT("health")) && Action.Event == FName(Event))
			{
				Found.Add(Action);
			}
		}
		return Found;
	}
}

#define CATACLYSM_WAR_VOWS_V1_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ---------------------------------------------------------------------------
// The stat rows
// ---------------------------------------------------------------------------

CATACLYSM_WAR_VOWS_V1_TEST(FCataclysmWarVowsV1StatRowsTest,
	"Cataclysm.WarVowsV1.EachOptionsStatRowsGiveItsFiguresAndAnotherOptionGivesNone")
{
	using namespace CataclysmWarVowsV1Test;
	// THE GENERATED STAT ROWS, judged by the pipeline, each against another option of its capstone (the control):
	// Eternal Hunger's doubled leech; Ragnarok's drain of 5 removed in Wrath and kept out of it; Colossus Eternal
	// doubled healing received; Wrath Incarnate 10% retaliation at 1,000 armour; Bloodied but Unbroken 30% at 30% of
	// maximum health missing.
	const UDataTable* Nodes = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* Effects = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("set-up: the node table loads"), Nodes)
		|| !TestNotNull(TEXT("set-up: the effect table loads"), Effects))
	{
		return false;
	}
	// THREE AND TWO SINCE THE SECOND SLICE, V2a, the same day: Ragnarok's doubling and Bastion.
	struct FCapstoneRows
	{
		const TCHAR* Node;
		int32 Rows;
	};
	// AND 4, 3 AND 3 SINCE V2b, the same day: Ragnarok's shockwaves, Blood Oath and Spiteful Guard.
	// AND 6 AND 4 SINCE V3a, the same day: Eternal Hunger's cap and decay, and Wrath Incarnate's pulse.
	// AND 7 AND 7 SINCE V3b, the same day: Thousand Deaths' chain, and Colossus Eternal's three.
	// AND 4 FOR THE FIRST OATH SINCE THE OWNER'S BULWARK TREE EDIT (2026-12-21): Shield Oath's one action became two
	// stat rows, and Flesh Oath's and Blood Oath's are one each.
	for (const FCapstoneRows& Each : TArray<FCapstoneRows>{{TEXT("Berserker_capstone_200"), 7},
														   {TEXT("Bulwark_capstone_25"), 4},
														   {TEXT("Bulwark_capstone_100"), 3},
														   {TEXT("Bulwark_capstone_200"), 7}})
	{
		const int32 Held = UCataclysmPassiveTree::EffectsFor(Effects, FName(Each.Node)).Num();
		if (Held != Each.Rows)
		{
			AddError(FString::Printf(
				TEXT("DT_PassiveEffects holds %d rows for %s, not %d. If game/Data/PassiveEffects.csv has them, the "
					 "asset is older than the CSV: run  python tools/run_editor_python.py "
					 "tools/generate_datatable_assets.py"),
				Held, Each.Node, Each.Rows));
			return false;
		}
	}
	FCataclysmStatConditions Anywhere;
	const auto Stat = [&](const TCHAR* Node, int32 Option, const TCHAR* Name, float Base,
						  const FCataclysmStatConditions& State)
	{
		return WarVowsV1Stat(Nodes, Effects, Node, Option, Name, Base, State);
	};

	// DOUBLED SINCE THE OWNER'S BERSERKER TREE EDIT (2026-12-21); 50% increased until then.
	TestEqual(TEXT("Eternal Hunger: life leech doubled"),
			  Stat(TEXT("Berserker_capstone_200"), 3, TEXT("life_leech"), 0.0f, Anywhere).MoreMultiplier, 2.0f, 0.001f);
	TestEqual(TEXT("control: Thousand Deaths does not double it"),
			  Stat(TEXT("Berserker_capstone_200"), 2, TEXT("life_leech"), 0.0f, Anywhere).MoreMultiplier, 1.0f, 0.001f);

	FCataclysmStatConditions InWrath;
	InWrath.bInWrath = true;
	TestEqual(TEXT("Ragnarok: a drain of 5 is removed in Wrath"),
			  Stat(TEXT("Berserker_capstone_200"), 1, TEXT("fervour_drain_per_second"), 5.0f, InWrath).Final, 0.0f, 0.001f);
	TestEqual(TEXT("control: and kept out of Wrath"),
			  Stat(TEXT("Berserker_capstone_200"), 1, TEXT("fervour_drain_per_second"), 5.0f, Anywhere).Final, 5.0f,
			  0.001f);
	TestEqual(TEXT("control: Eternal Hunger removes no drain in Wrath"),
			  Stat(TEXT("Berserker_capstone_200"), 3, TEXT("fervour_drain_per_second"), 5.0f, InWrath).Final, 5.0f,
			  0.001f);

	TestEqual(TEXT("Colossus Eternal: healing received doubled"),
			  Stat(TEXT("Bulwark_capstone_200"), 2, TEXT("healing_received"), 0.0f, Anywhere).MoreMultiplier, 2.0f,
			  0.001f);
	TestEqual(TEXT("control: Wrath Incarnate does not double it"),
			  Stat(TEXT("Bulwark_capstone_200"), 3, TEXT("healing_received"), 0.0f, Anywhere).MoreMultiplier, 1.0f,
			  0.001f);

	FCataclysmStatConditions Armoured;
	Armoured.Armor = 1000.0f;
	TestEqual(TEXT("Wrath Incarnate: 10% retaliation at 1,000 armour"),
			  Stat(TEXT("Bulwark_capstone_200"), 3, TEXT("retaliation"), 0.0f, Armoured).SumOfIncreases, 10.0f, 0.001f);
	TestEqual(TEXT("control: Colossus Eternal gives none"),
			  Stat(TEXT("Bulwark_capstone_200"), 2, TEXT("retaliation"), 0.0f, Armoured).SumOfIncreases, 0.0f, 0.001f);

	// BLOODIED BUT UNBROKEN SINCE THE OWNER'S BULWARK TREE EDIT (2026-12-21): the flag that pays a killing hit's damage
	// past 1 health from Fervour, in place of retaliation increased by the health missing.
	TestEqual(TEXT("Bloodied but Unbroken: the lethal-hit payment flag"),
			  Stat(TEXT("Bulwark_capstone_100"), 2, TEXT("lethal_hit_paid_from_fervour"), 0.0f, Anywhere).Final, 1.0f,
			  0.001f);
	TestEqual(TEXT("control: Bastion gives none"),
			  Stat(TEXT("Bulwark_capstone_100"), 1, TEXT("lethal_hit_paid_from_fervour"), 0.0f, Anywhere).Final, 0.0f,
			  0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// The rows copied for the enchantment builder
// ---------------------------------------------------------------------------

CATACLYSM_WAR_VOWS_V1_TEST(FCataclysmWarVowsV1CopiedRowsTest,
	"Cataclysm.WarVowsV1.UnstoppableIsAModifierAndTheHealthOathsAreCopiedForTheBuilderOnlyWhenTaken")
{
	using namespace CataclysmWarVowsV1Test;
	// UNSTOPPABLE IS ONE STAT ROW SINCE THE OWNER'S BERSERKER TREE EDIT (2026-12-21): attacks counted as at maximum
	// Fervour, one for every 25 maximum Fervour, with two hands. `ModifiersFor` makes it into a modifier, and
	// `EnchantmentRowsFor` does not copy it: only a row with an action or an own-stack scale is an enchantment row
	// (`UCataclysmPassiveTree::IsBuiltAsAnEnchantmentRow`). Until then it was flags above 75% Fervour, and it grants none
	// of them any more.
	// A ROW WITH AN ACTION IS COPIED FOR THE ENCHANTMENT BUILDER, and a stat row is not. FLESH OATH COPIES NONE SINCE
	// THE OWNER'S BULWARK TREE EDIT (2026-12-21): its regeneration of what armour and damage reduction removed from
	// hits is one stat row, `regeneration_of_mitigated_from_hits` 2 (1% of current health every second until then). THE
	// CONTROLS: the same capstones' third options grant and copy none. SHIELD OATH COPIES NONE SINCE THE OWNER'S
	// BULWARK TREE EDIT (2026-12-21): "Your Block Chance is doubled. Each block removes half as much of the hit as it
	// otherwise would" is two stat rows, a More of 100 on block chance and a More of -50 on what a block removes, which
	// `ModifiersFor` makes into modifiers. It was 2% of maximum health on a block until then.
	const UDataTable* Nodes = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* Effects = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("set-up: the node table loads"), Nodes)
		|| !TestNotNull(TEXT("set-up: the effect table loads"), Effects))
	{
		return false;
	}
	const auto Copies = [&](const TCHAR* Node, int32 Option, const TCHAR* StatOrAction)
	{
		return WarVowsV1Copies(Nodes, Effects, Node, Option, StatOrAction);
	};

	const auto Granted = [&](int32 Option, const TCHAR* Flag)
	{
		const TMap<FName, TArray<FCataclysmStatModifier>> All = UCataclysmPassiveTree::ModifiersFor(
			WarVowsV1Taking(TEXT("Berserker_capstone_50"), Option), Nodes, Effects, {FName(TEXT("War"))});
		const TArray<FCataclysmStatModifier>* Rows = All.Find(FName(Flag));
		return Rows ? *Rows : TArray<FCataclysmStatModifier>();
	};
	const TCHAR* Counted = UCataclysmAbilitySystemComponent::AttacksCountedAtFullFervourStat;
	const TArray<FCataclysmStatModifier> Taken = Granted(1, Counted);
	if (TestEqual(TEXT("Unstoppable grants one row of counted attacks"), Taken.Num(), 1))
	{
		TestEqual(TEXT("one attack"), Taken[0].Value, 1.0f, 0.001f);
		TestTrue(TEXT("for maximum Fervour"), Taken[0].Scale == ECataclysmStatScale::PerPointOfMaximumClassResource);
		TestEqual(TEXT("for every 25"), Taken[0].ScaleStep, 25.0f, 0.001f);
		TestTrue(TEXT("with two hands"), Taken[0].Condition == ECataclysmStatCondition::WieldingTwoHandedWeapon);
	}
	TestEqual(TEXT("and copies none for the builder"), Copies(TEXT("Berserker_capstone_50"), 1, Counted).Num(), 0);
	TestEqual(TEXT("control: Thrill of the Hunt grants none"), Granted(3, Counted).Num(), 0);
	for (const TCHAR* Flag : {TEXT("movement_speed_reduction_suppressed"), TEXT("knockback_suppressed")})
	{
		TestEqual(*FString::Printf(TEXT("and Unstoppable no longer grants %s"), Flag), Granted(1, Flag).Num(), 0);
	}

	TestEqual(TEXT("Shield Oath copies no health action"),
			  Copies(TEXT("Bulwark_capstone_25"), 1, TEXT("health")).Num(), 0);
	const auto OathRows = [&](int32 Option, const TCHAR* Stat)
	{
		const TMap<FName, TArray<FCataclysmStatModifier>> All = UCataclysmPassiveTree::ModifiersFor(
			WarVowsV1Taking(TEXT("Bulwark_capstone_25"), Option), Nodes, Effects, {FName(TEXT("War"))});
		const TArray<FCataclysmStatModifier>* Rows = All.Find(FName(Stat));
		return Rows ? *Rows : TArray<FCataclysmStatModifier>();
	};
	const TArray<FCataclysmStatModifier> Chance = OathRows(1, TEXT("block_chance"));
	if (TestEqual(TEXT("Shield Oath grants one block chance row"), Chance.Num(), 1))
	{
		TestTrue(TEXT("a More"), Chance[0].Bucket == ECataclysmStatBucket::More);
		TestEqual(TEXT("of 100, which is doubled"), Chance[0].Value, 100.0f, 0.001f);
	}
	const TArray<FCataclysmStatModifier> Halved = OathRows(1, TEXT("block_damage_reduction"));
	if (TestEqual(TEXT("and one row on what a block removes"), Halved.Num(), 1))
	{
		TestTrue(TEXT("a More"), Halved[0].Bucket == ECataclysmStatBucket::More);
		TestEqual(TEXT("of -50, which is half"), Halved[0].Value, -50.0f, 0.001f);
	}
	TestEqual(TEXT("control: Flesh Oath grants no block chance"), OathRows(2, TEXT("block_chance")).Num(), 0);
	TestEqual(TEXT("control: nor anything on what a block removes"),
			  OathRows(2, TEXT("block_damage_reduction")).Num(), 0);
	TestEqual(TEXT("Flesh Oath copies no health action"),
			  Copies(TEXT("Bulwark_capstone_25"), 2, TEXT("health")).Num(), 0);
	const TArray<FCataclysmStatModifier> Flesh = OathRows(2, TEXT("regeneration_of_mitigated_from_hits"));
	if (TestEqual(TEXT("Flesh Oath grants one regeneration row"), Flesh.Num(), 1))
	{
		TestTrue(TEXT("a flat"), Flesh[0].Bucket == ECataclysmStatBucket::Flat);
		TestEqual(TEXT("of 2%"), Flesh[0].Value, 2.0f, 0.001f);
	}
	TestEqual(TEXT("control: Shield Oath grants none"),
			  OathRows(1, TEXT("regeneration_of_mitigated_from_hits")).Num(), 0);
	TestEqual(TEXT("control: Blood Oath copies no health action"),
			  Copies(TEXT("Bulwark_capstone_25"), 3, TEXT("health")).Num(), 0);
	return true;
}

// ---------------------------------------------------------------------------
// A real War player
// ---------------------------------------------------------------------------

CATACLYSM_WAR_VOWS_V1_TEST(FCataclysmWarVowsV1PlayerTest,
	"Cataclysm.WarVowsV1.AWarPlayerTakingAFirstOathIsHandedWhatItsRowsGive")
{
	using namespace CataclysmWarVowsV1Test;
	// A LEVEL 10 WAR GREATAXE PLAYER, through `SetPassiveAllocation`, the way the game hands a build over. THE CONTROL:
	// the First Oath's third option, Blood Oath, hands over no health action. NO OPTION HANDS OVER ONE SINCE THE
	// OWNER'S BULWARK TREE EDIT OF 2026-12-21: Shield Oath's 2% of maximum health on a block became two stat rows, and
	// Flesh Oath's 1% of current health every second became regeneration of what armour and damage reduction removed
	// from hits, a stat this test reads as the player is handed it. RENAMED THE SAME DAY from
	// `AWarPlayerTakingAHealthOathIsHandedItsHealthAction`, which no option is any longer.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	ACataclysmPlayerCharacter* Character =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!State || !Controller || !Character)
	{
		AddError(TEXT("set-up: a player state, a controller and a character"));
		return false;
	}
	Controller->SetPlayerState(State);
	Controller->Possess(Character);
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* System = State->GetCataclysmAbilitySystemComponent();
	if (!TestNotNull(TEXT("set-up: equipment"), Equipment) || !TestNotNull(TEXT("set-up: an ability system"), System))
	{
		return false;
	}
	State->SetCreationChoice(FName(TEXT("Greataxe")), FName(TEXT("War")));
	State->SetLevelAndExperience(10, 0);
	Equipment->RefreshAttributes(System);
	if (!TestTrue(TEXT("set-up: it reaches the Bulwark tree"), State->ReachableTrees().Contains(TEXT("Bulwark"))))
	{
		return false;
	}
	const auto Take = [&](int32 Option)
	{
		State->SetPassiveAllocation(WarVowsV1Taking(TEXT("Bulwark_capstone_25"), Option), TArray<FName>());
		Equipment->RefreshAttributes(System);
	};

	Take(3);
	TestEqual(TEXT("control: Blood Oath hands over no health action on a block"),
			  WarVowsV1HealthActions(System, TEXT("block")).Num(), 0);
	TestEqual(TEXT("control: nor on the clock"), WarVowsV1HealthActions(System, TEXT("every_seconds")).Num(), 0);

	Take(1);
	TestEqual(TEXT("Shield Oath hands over no health action on a block"),
			  WarVowsV1HealthActions(System, TEXT("block")).Num(), 0);
	TestEqual(TEXT("and none on the clock"), WarVowsV1HealthActions(System, TEXT("every_seconds")).Num(), 0);

	const auto Regeneration = [System]()
	{
		return System->StatForSkill(FName(TEXT("regeneration_of_mitigated_from_hits")), FGameplayTagContainer(), 0.0f);
	};
	TestEqual(TEXT("control: and no regeneration of what was removed from hits"), Regeneration(), 0.0f, 0.001f);

	Take(2);
	TestEqual(TEXT("Flesh Oath hands over its regeneration share of 2"), Regeneration(), 2.0f, 0.001f);
	TestEqual(TEXT("and no health action on the clock"),
			  WarVowsV1HealthActions(System, TEXT("every_seconds")).Num(), 0);
	TestEqual(TEXT("and none on a block"), WarVowsV1HealthActions(System, TEXT("block")).Num(), 0);
	return true;
}

#undef CATACLYSM_WAR_VOWS_V1_TEST

#endif // WITH_AUTOMATION_TESTS
