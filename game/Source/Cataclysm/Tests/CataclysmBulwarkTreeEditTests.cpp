// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmRetaliation.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWarFervour.h"
#include "Character/CataclysmPassiveTree.h"
#include "Data/CataclysmDataRows.h"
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
		void FervourPool(float Maximum, float Held) const
		{
			AbilitySystem->SetNumericAttributeBase(Resource::GetMaxClassResourceAttribute(), Maximum);
			AbilitySystem->SetNumericAttributeBase(Resource::GetClassResourceAttribute(), Held);
		}
		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/**
	 * The stat lines `Node`'s generated rows give, at `Option` when it is a capstone option, folded by the real path:
	 * the two calls `UCataclysmEquipmentComponent` makes, `UCataclysmPassiveTree::AccumulateInto` for the stat rows and
	 * `EnchantmentRowsFor` with `AccumulateEnchantmentsInto` for the rows that act. (The first was missing until the
	 * window of 2026-12-21, so no stat row reached a test.)
	 */
	TMap<FName, TArray<FCataclysmStatModifier>> RowsOf(const TCHAR* Node, int32 Option,
													   TArray<FCataclysmPoolAction>& OutActions)
	{
		FCataclysmPassiveAllocation Allocation;
		Allocation.Add(FName(Node), 1);
		if (Option > 0)
		{
			Allocation.SetChosenOption(FName(Node), Option);
		}
		TMap<FName, TArray<FCataclysmStatModifier>> Totals;
		UCataclysmPassiveTree::AccumulateInto(Totals, Allocation, UCataclysmPassiveTree::LoadNodeTable(),
											  UCataclysmPassiveTree::LoadEffectTable(), {FName(TEXT("War"))});
		const TArray<FCataclysmEnchantmentEffectRow> Rows = UCataclysmPassiveTree::EnchantmentRowsFor(
			Allocation, UCataclysmPassiveTree::LoadNodeTable(), UCataclysmPassiveTree::LoadEffectTable(),
			{FName(TEXT("War"))});
		TArray<FCataclysmSkillTagChange> TagChanges;
		UCataclysmItemModifiers::AccumulateEnchantmentsInto(Totals, TArray<FCataclysmItem>(),
			UCataclysmItemModifiers::LoadEnchantmentEffectTable(), UCataclysmDropRoll::LoadPositiveEnchantmentTable(),
			UCataclysmDropRoll::LoadNegativeEnchantmentTable(), &OutActions, &Rows, &TagChanges);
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

	TArray<FCataclysmPoolAction> Actions;
	const TMap<FName, TArray<FCataclysmStatModifier>> Lines = RowsOf(TEXT("Bulwark_keystone_trunk_001"), 0, Actions);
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

	TArray<FCataclysmPoolAction> Actions;
	const TMap<FName, TArray<FCataclysmStatModifier>> Lines = RowsOf(TEXT("Bulwark_capstone_100"), 2, Actions);
	const TArray<FCataclysmStatModifier>* Flag = Lines.Find(FName(FCataclysmWarFervour::LethalHitPaidFromFervourStat));
	if (!TestTrue(TEXT("set-up: Bloodied but Unbroken gives one flag row"), Flag && Flag->Num() == 1)
		|| !TestEqual(TEXT("set-up: of 1"), (*Flag)[0].Value, 1.0f, 0.0001f)
		|| !TestFalse(TEXT("set-up: and no longer raises retaliation"), Lines.Contains(FName(TEXT("retaliation"))))
		|| !TestEqual(TEXT("set-up: and gives no action"), Actions.Num(), 0))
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBulwarkLastResortTest,
	"Cataclysm.BulwarkEdit.LastResortSpendsAllFervourBelowTwentyPercentToHealAndSavesAKillingBlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmBulwarkLastResortTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBulwarkTreeEditTest;
	// LAST RESORT (Bulwark_keystone_trunk_003): "When you drop below 20% HP, spend all your Fervour and heal 0.25% of
	// your Maximum HP for each Fervour spent, up to 30% of your Maximum HP. Can only trigger once every 60 seconds."
	// Each defender has 10,000 health.
	// - AN ORDINARY FALL: a hit of 9,000 leaves 1,000 (10%); 80 Fervour are spent and heal 2,000.
	// - THE CAP: 160 Fervour of 200 would heal 4,000, and 30% holds it to 3,000.
	// - A KILLING BLOW, by the Archon's Aegis ruling of 2026-09-30 that a heal on such a fall saves one: a hit of
	//   20,000 leaves 1, and 40 Fervour heal 1,000.
	// THE CONTROL: holding no Fervour, the heal would restore nothing, so the same killing blow kills.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	TArray<FCataclysmPoolAction> Actions;
	const TMap<FName, TArray<FCataclysmStatModifier>> Lines = RowsOf(TEXT("Bulwark_keystone_trunk_003"), 0, Actions);
	const TArray<FCataclysmStatModifier>* Cap = Lines.Find(FName(FCataclysmWarFervour::FervourSpentHealCapStat));
	if (!TestEqual(TEXT("set-up: Last Resort gives one action"), Actions.Num(), 1)
		|| !TestEqual(TEXT("set-up: on health"), Actions[0].Pool, FName(TEXT("health")))
		|| !TestTrue(TEXT("set-up: for each Fervour held, all spent"),
					 Actions[0].Base == ECataclysmPoolActionBase::ForEachFervourHeldSpent)
		|| !TestEqual(TEXT("set-up: 0.25% each"), Actions[0].Percent, 0.25f, 0.0001f)
		|| !TestEqual(TEXT("set-up: below 20%"), Actions[0].EventValue, 20.0f, 0.0001f)
		|| !TestEqual(TEXT("set-up: once every 60 seconds"), Actions[0].TriggerCooldownSeconds, 60.0f, 0.0001f)
		|| !TestTrue(TEXT("set-up: and one cap row"), Cap && Cap->Num() == 1)
		|| !TestEqual(TEXT("set-up: of 30"), (*Cap)[0].Value, 30.0f, 0.0001f))
	{
		return false;
	}

	const FBulwarkFighter Attacker(World, 1000.0f, 1000.0f, 0.0f);
	const FBulwarkFighter Falling(World, 10000.0f, 10000.0f, 80.0f);
	const FBulwarkFighter Capped(World, 10000.0f, 10000.0f, 0.0f);
	const FBulwarkFighter Saved(World, 10000.0f, 10000.0f, 40.0f);
	const FBulwarkFighter Empty(World, 10000.0f, 10000.0f, 0.0f);
	Capped.FervourPool(200.0f, 160.0f);
	for (const FBulwarkFighter* Defender : {&Falling, &Capped, &Saved, &Empty})
	{
		Wear(*Defender, Lines);
		TArray<FCataclysmPoolAction> Copy = Actions;
		Defender->AbilitySystem->SetPoolActions(MoveTemp(Copy));
	}

	UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Falling.Actor, 9000.0f);
	TestEqual(TEXT("**a fall to 10% spends all 80 Fervour**"), Falling.Fervour(), 0.0f, 0.001f);
	TestEqual(TEXT("**and heals 2,000**"), Falling.Health(), 3000.0f, 0.5f);

	UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Capped.Actor, 9000.0f);
	TestEqual(TEXT("160 Fervour are all spent"), Capped.Fervour(), 0.0f, 0.001f);
	TestEqual(TEXT("**and the heal stops at 30%, 3,000**"), Capped.Health(), 4000.0f, 0.5f);

	float Lowest = TNumericLimits<float>::Max();
	const FDelegateHandle Watching = Saved.AbilitySystem->GetGameplayAttributeValueChangeDelegate(
		Vital::GetHealthAttribute()).AddLambda(
		[&Lowest](const FOnAttributeChangeData& Change) { Lowest = FMath::Min(Lowest, Change.NewValue); });
	UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Saved.Actor, 20000.0f);
	Saved.AbilitySystem->GetGameplayAttributeValueChangeDelegate(Vital::GetHealthAttribute()).Remove(Watching);
	TestEqual(TEXT("**a killing blow leaves 1 health**"), Lowest, 1.0f, 0.01f);
	TestEqual(TEXT("**and 40 Fervour then heal 1,000**"), Saved.Health(), 1001.0f, 0.5f);

	UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Empty.Actor, 20000.0f);
	TestEqual(TEXT("control: holding no Fervour, the killing blow kills"), Empty.Health(), 0.0f, 0.01f);

	World->TimeSeconds += 30.0;
	Falling.FervourPool(100.0f, 80.0f);
	Falling.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), 10000.0f);
	UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Falling.Actor, 9000.0f);
	TestEqual(TEXT("control: a second fall 30 seconds later spends nothing"), Falling.Fervour(), 80.0f, 0.001f);
	TestEqual(TEXT("control: and heals nothing"), Falling.Health(), 1000.0f, 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBulwarkFleshOathTest,
	"Cataclysm.BulwarkEdit.FleshOathRegeneratesTwoPercentOfWhatArmourAndReductionRemovedFromHits",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmBulwarkFleshOathTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBulwarkTreeEditTest;
	// FLESH OATH (Bulwark_capstone_25, option 2): "Every second, regenerate health equal to 2% of the damage your Armor
	// and damage reduction prevented from hits in the last 10 seconds." A defender with 2,000 armour and 20 damage
	// reduction takes a hit of 10,000, and its regeneration rate is 2% of what the two removed; a regeneration step of
	// a second restores that much. THE CONTROLS: a defender without the row regenerates nothing from the same hit; a
	// tick, which armour and damage reduction also reduce, adds nothing ("from hits"); and 10.5 seconds on, nothing.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	TArray<FCataclysmPoolAction> Actions;
	const TMap<FName, TArray<FCataclysmStatModifier>> Lines = RowsOf(TEXT("Bulwark_capstone_25"), 2, Actions);
	const TArray<FCataclysmStatModifier>* Share =
		Lines.Find(FName(UCataclysmRegeneration::RegenerationOfMitigatedFromHitsStat));
	if (!TestTrue(TEXT("set-up: Flesh Oath gives one share row"), Share && Share->Num() == 1)
		|| !TestEqual(TEXT("set-up: of 2"), (*Share)[0].Value, 2.0f, 0.0001f)
		|| !TestEqual(TEXT("set-up: and no action"), Actions.Num(), 0))
	{
		return false;
	}

	const FBulwarkFighter Attacker(World, 1000.0f, 1000.0f, 0.0f);
	const FBulwarkFighter Oathed(World, 100000.0f, 50000.0f, 0.0f);
	const FBulwarkFighter Plain(World, 100000.0f, 50000.0f, 0.0f);
	for (const FBulwarkFighter* Defender : {&Oathed, &Plain})
	{
		Defender->AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 2000.0f);
		Defender->AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetDamageReductionAttribute(),
														 20.0f);
		// NO PLAIN REGENERATION, so a step restores Flesh Oath's rate alone: the vital set starts every character at 1
		// a second (`InitHealthRegen`).
		Defender->AbilitySystem->SetNumericAttributeBase(Vital::GetHealthRegenAttribute(), 0.0f);
	}
	Wear(Oathed, Lines);
	FCataclysmDamageResult Hit;
	UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Oathed.Actor, 10000.0f, FCataclysmHitDelivery(), &Hit);
	UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Plain.Actor, 10000.0f);
	const float Removed = Hit.RemovedByArmour + Hit.RemovedByDamageReduction;
	if (!TestTrue(TEXT("set-up: armour and damage reduction removed some of the hit"), Removed > 1.0f))
	{
		return false;
	}
	const auto Rate = [](const FBulwarkFighter& Who)
	{
		return UCataclysmRegeneration::MitigationRegenerationRatePerSecond(Who.AbilitySystem);
	};
	TestEqual(TEXT("**the rate is 2% of what was removed**"), Rate(Oathed), Removed * 0.02f, 0.01f);
	TestEqual(TEXT("control: without the row the rate is nought"), Rate(Plain), 0.0f, 0.0001f);

	FCataclysmHitDelivery AsATick;
	AsATick.bIsDamageOverTime = true;
	FCataclysmDamageResult Tick;
	UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Oathed.Actor, 10000.0f, AsATick, &Tick);
	TestTrue(TEXT("set-up: armour and damage reduction removed some of the tick"),
			 Tick.RemovedByArmour + Tick.RemovedByDamageReduction > 1.0f);
	TestEqual(TEXT("**control: a tick adds nothing to the rate**"), Rate(Oathed), Removed * 0.02f, 0.01f);

	const float Before = Oathed.Health();
	UCataclysmRegeneration::ApplyStep(Oathed.Actor, /*SecondsInStep=*/1.0f, /*SecondsSinceLastDamage=*/100.0f);
	TestEqual(TEXT("**a second's regeneration step restores the rate**"), Oathed.Health() - Before, Removed * 0.02f,
			  0.05f);

	World->TimeSeconds += 10.5;
	TestEqual(TEXT("control: 10.5 seconds on, the hit is out of the record"), Rate(Oathed), 0.0f, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBulwarkBloodOathTest,
	"Cataclysm.BulwarkEdit.BloodOathAddsAllRetaliationDealtSinceTheLastAttackToTheNext",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmBulwarkBloodOathTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBulwarkTreeEditTest;
	// BLOOD OATH (Bulwark_capstone_25, option 3): "Each attack you make also deals, to its target, all the retaliation
	// damage you have dealt since your previous attack." Two retaliators with retaliation at 20 each pay twice for a
	// blow of 500 struck by one attacker. The one holding the row has all four payments' health taken added to the
	// next attack: the sum of the two, not the larger. THE CONTROLS: the retaliator without the row has nothing added,
	// and the attack after the first has nothing added ("since your previous attack").
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	TArray<FCataclysmPoolAction> Actions;
	const TMap<FName, TArray<FCataclysmStatModifier>> Lines = RowsOf(TEXT("Bulwark_capstone_25"), 3, Actions);
	if (!TestEqual(TEXT("set-up: Blood Oath gives one action"), Actions.Num(), 1)
		|| !TestEqual(TEXT("set-up: on retaliation dealt"), Actions[0].Event, FName(TEXT("retaliation_dealt")))
		|| !TestEqual(TEXT("set-up: adding the event's amount"), Actions[0].NextAttackBonusOf, 3)
		|| !TestEqual(TEXT("set-up: all of it"), Actions[0].Percent, 100.0f, 0.0001f)
		|| !TestFalse(TEXT("set-up: and no retaliation penetration"),
					  Lines.Contains(FName(TEXT("retaliation_penetration")))))
	{
		return false;
	}

	const FBulwarkFighter Attacker(World, 100000.0f, 100000.0f, 0.0f);
	const FBulwarkFighter Oathed(World, 10000.0f, 10000.0f, 0.0f);
	const FBulwarkFighter Plain(World, 10000.0f, 10000.0f, 0.0f);
	for (const FBulwarkFighter* Retaliator : {&Oathed, &Plain})
	{
		Retaliator->AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetRetaliationAttribute(),
														   20.0f);
	}
	Wear(Oathed, Lines);
	Oathed.AbilitySystem->SetPoolActions(MoveTemp(Actions));

	const float First = UCataclysmRetaliation::Pay(Oathed.AbilitySystem, Oathed.Actor, Attacker.Actor, 500.0f);
	const float Second = UCataclysmRetaliation::Pay(Oathed.AbilitySystem, Oathed.Actor, Attacker.Actor, 500.0f);
	UCataclysmRetaliation::Pay(Plain.AbilitySystem, Plain.Actor, Attacker.Actor, 500.0f);
	if (!TestTrue(*FString::Printf(TEXT("set-up: each payment took health, %.2f and %.2f"), First, Second),
				  First > 1.0f && Second > 1.0f))
	{
		return false;
	}
	TestEqual(TEXT("**the next attack has all the retaliation dealt added, both payments summed**"),
			  Oathed.AbilitySystem->SpendStoredAbsorbedDamage(1000.0f), First + Second, 0.01f);
	TestEqual(TEXT("**control: the attack after it has nothing added**"),
			  Oathed.AbilitySystem->SpendStoredAbsorbedDamage(1000.0f), 0.0f, 0.0001f);
	TestEqual(TEXT("control: without the row nothing is added"),
			  Plain.AbilitySystem->SpendStoredAbsorbedDamage(1000.0f), 0.0f, 0.0001f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
