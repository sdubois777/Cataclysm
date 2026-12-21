// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWarFervour.h"
#include "Character/CataclysmPassiveTree.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmItem.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/ScopeExit.h"

/**
 * The owner's Bulwark tree edit of 2026-12-21: the mechanisms it added, each read from the node's real rows in
 * `DT_PassiveEffects` and folded the way the equipment component folds them, with a control beside each.
 */
namespace CataclysmBulwarkTreeEditTest
{
	using Vital = UCataclysmVitalAttributeSet;
	using Resource = UCataclysmClassResourceAttributeSet;

	/** A bare actor with the four combat sets and a Fervour pool of 100. */
	struct FBulwarkFighter
	{
		FBulwarkFighter(UWorld* World, float MaximumHealth, float Health, float Fervour)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);
			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			// Raw pointers on purpose: AddAttributeSetSubobject is a template and a TObjectPtr deduces the wrapper.
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmAllResistanceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), MaximumHealth);
			AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), Health);
			AbilitySystem->SetNumericAttributeBase(Resource::GetMaxClassResourceAttribute(), 100.0f);
			AbilitySystem->SetNumericAttributeBase(Resource::GetClassResourceAttribute(), Fervour);
		}
		~FBulwarkFighter()
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}
		float Health() const { return AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute()); }
		float Fervour() const { return AbilitySystem->GetNumericAttribute(Resource::GetClassResourceAttribute()); }
		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** The stat lines `Node`'s generated rows give, at `Option` when it is a capstone option, folded by the real path. */
	TMap<FName, TArray<FCataclysmStatModifier>> RowsOf(const TCHAR* Node, int32 Option, int32& OutActions)
	{
		FCataclysmPassiveAllocation Allocation;
		Allocation.Add(FName(Node), 1);
		if (Option > 0)
		{
			Allocation.SetChosenOption(FName(Node), Option);
		}
		const TArray<FCataclysmEnchantmentEffectRow> Rows = UCataclysmPassiveTree::EnchantmentRowsFor(
			Allocation, UCataclysmPassiveTree::LoadNodeTable(), UCataclysmPassiveTree::LoadEffectTable(),
			{FName(TEXT("War"))});
		TMap<FName, TArray<FCataclysmStatModifier>> Totals;
		TArray<FCataclysmPoolAction> Actions;
		TArray<FCataclysmSkillTagChange> TagChanges;
		UCataclysmItemModifiers::AccumulateEnchantmentsInto(Totals, TArray<FCataclysmItem>(),
			UCataclysmItemModifiers::LoadEnchantmentEffectTable(), UCataclysmDropRoll::LoadPositiveEnchantmentTable(),
			UCataclysmDropRoll::LoadNegativeEnchantmentTable(), &Actions, &Rows, &TagChanges);
		OutActions = Actions.Num();
		return Totals;
	}

	/** Hand `Lines` to `Who` as its stat inputs, each on a base of nought. */
	void Wear(const FBulwarkFighter& Who, const TMap<FName, TArray<FCataclysmStatModifier>>& Lines)
	{
		TMap<FName, FCataclysmStatInputs> Stats;
		for (const TPair<FName, TArray<FCataclysmStatModifier>>& Line : Lines)
		{
			FCataclysmStatInputs& Inputs = Stats.FindOrAdd(Line.Key);
			Inputs.Base = 0.0f;
			Inputs.Modifiers.Append(Line.Value);
		}
		Who.AbilitySystem->SetStatInputs(MoveTemp(Stats));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBulwarkUnbrokenSoakTest,
	"Cataclysm.BulwarkEdit.UnbrokenTakesFifteenPercentOfEachHitFromFervourAboveFifty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmBulwarkUnbrokenSoakTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBulwarkTreeEditTest;
	// UNBROKEN (Bulwark_keystone_trunk_001): "While above 50 Fervour, you cannot be stunned, and 15% of the damage of
	// each hit you take is taken from your Fervour instead of your health: 1 Fervour for each 1% of your Maximum HP."
	// A defender of 100,000 health takes a hit of 10,000. Holding 80 Fervour, 15% of it, 1,500, is paid by 1.5 Fervour
	// (1% of its maximum is 1,000), so health falls by 8,500. THE CONTROL: holding 40, which is not above 50, the
	// whole hit reaches health and the Fervour is untouched.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	int32 ActionCount = 0;
	const TMap<FName, TArray<FCataclysmStatModifier>> Lines =
		RowsOf(TEXT("Bulwark_keystone_trunk_001"), 0, ActionCount);
	const TArray<FCataclysmStatModifier>* Share = Lines.Find(FName(FCataclysmWarFervour::HitShareTakenFromFervourStat));
	if (!TestTrue(TEXT("set-up: Unbroken gives one share row"), Share && Share->Num() == 1)
		|| !TestEqual(TEXT("set-up: of 15"), (*Share)[0].Value, 15.0f, 0.0001f)
		|| !TestTrue(TEXT("set-up: above an amount of Fervour"),
					 (*Share)[0].Condition == ECataclysmStatCondition::ClassResourcePointsAbove)
		|| !TestEqual(TEXT("set-up: of 50"), (*Share)[0].ConditionValue, 50.0f, 0.0001f)
		|| !TestTrue(TEXT("set-up: and it keeps its stun immunity"), Lines.Contains(FName(TEXT("immune_to_stun")))))
	{
		return false;
	}

	const FBulwarkFighter Attacker(World, 1000.0f, 1000.0f, 0.0f);
	const FBulwarkFighter Above(World, 100000.0f, 100000.0f, 80.0f);
	const FBulwarkFighter AtForty(World, 100000.0f, 100000.0f, 40.0f);
	Wear(Above, Lines);
	Wear(AtForty, Lines);
	UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Above.Actor, 10000.0f);
	UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, AtForty.Actor, 10000.0f);

	TestEqual(TEXT("**above 50 Fervour, a hit of 10,000 takes 8,500 from health**"), Above.Health(), 91500.0f, 0.5f);
	TestEqual(TEXT("**and 1.5 Fervour**"), Above.Fervour(), 78.5f, 0.001f);
	TestEqual(TEXT("control: at 40 Fervour the whole hit reaches health"), AtForty.Health(), 90000.0f, 0.5f);
	TestEqual(TEXT("control: and no Fervour is taken"), AtForty.Fervour(), 40.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBulwarkBloodiedPaysTest,
	"Cataclysm.BulwarkEdit.BloodiedButUnbrokenPaysAKillingHitsOverflowFromFervourOrDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmBulwarkBloodiedPaysTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBulwarkTreeEditTest;
	// BLOODIED BUT UNBROKEN (Bulwark_capstone_100, option 2): "While you hold Fervour, a hit cannot take your health
	// below 1. The damage it would have dealt past that is taken from your Fervour instead, 1 Fervour for each 1% of
	// your Maximum HP. If your Fervour cannot pay all of it, the hit kills you." Defenders of 1,000 health at 600 take
	// a hit of 700. Past the 599 that leaves 1 are 101, and 1% of the maximum is 10, so the hit costs 10.1 Fervour.
	// THE CONTROLS: one holding 5 Fervour cannot pay all of it, so it dies and keeps its 5; and one without the row
	// holding 100 dies as well.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	int32 ActionCount = 0;
	const TMap<FName, TArray<FCataclysmStatModifier>> Lines = RowsOf(TEXT("Bulwark_capstone_100"), 2, ActionCount);
	const TArray<FCataclysmStatModifier>* Flag = Lines.Find(FName(FCataclysmWarFervour::LethalHitPaidFromFervourStat));
	if (!TestTrue(TEXT("set-up: Bloodied but Unbroken gives one flag row"), Flag && Flag->Num() == 1)
		|| !TestEqual(TEXT("set-up: of 1"), (*Flag)[0].Value, 1.0f, 0.0001f)
		|| !TestFalse(TEXT("set-up: and no longer raises retaliation"), Lines.Contains(FName(TEXT("retaliation"))))
		|| !TestEqual(TEXT("set-up: and gives no action"), ActionCount, 0))
	{
		return false;
	}

	const FBulwarkFighter Attacker(World, 1000.0f, 1000.0f, 0.0f);
	const FBulwarkFighter Paying(World, 1000.0f, 600.0f, 100.0f);
	const FBulwarkFighter Short(World, 1000.0f, 600.0f, 5.0f);
	const FBulwarkFighter Without(World, 1000.0f, 600.0f, 100.0f);
	Wear(Paying, Lines);
	Wear(Short, Lines);
	for (const FBulwarkFighter* Defender : {&Paying, &Short, &Without})
	{
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Defender->Actor, 700.0f);
	}

	TestEqual(TEXT("**holding Fervour, a killing hit leaves 1 health**"), Paying.Health(), 1.0f, 0.01f);
	TestEqual(TEXT("**and the 101 past it cost 10.1 Fervour**"), Paying.Fervour(), 89.9f, 0.001f);
	TestEqual(TEXT("control: 5 Fervour cannot pay all of it, so the hit kills"), Short.Health(), 0.0f, 0.01f);
	TestEqual(TEXT("control: and none of the 5 is taken"), Short.Fervour(), 5.0f, 0.001f);
	TestEqual(TEXT("control: without the row, the hit kills"), Without.Health(), 0.0f, 0.01f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
