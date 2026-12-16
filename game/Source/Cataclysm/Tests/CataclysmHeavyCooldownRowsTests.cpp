// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmPrimaryAttributeSet.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameplayTagContainer.h"
#include "Items/CataclysmItem.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The Heavy cooldown rows of 2026-12-16: the enchantments that reset, cut or added charges to a Heavy skill's cooldown
 * give Heavy skills attack speed or damage instead, ahead of Heavy skills losing their cooldowns (the owner's "No
 * cooldown, slower swing"). `tools/apply_heavy_cooldown_rows_to_attack_speed_2026_12_16.py` wrote them.
 *
 * THE SHIPPED ROWS, read from `game/Data`, are worn here on one item each and passed through
 * `UCataclysmItemModifiers::AccumulateEnchantmentsInto`, so a change to a row's event, scope, figure or Event Tags
 * shows here. The three timed rows are own stacks: Required Tags `Slot.Heavy` scope the speed, and every block or
 * critical strike grants it. Recoil Dash's row carries Recoil Dash's three tags in its Event Tags, so only that skill's
 * use grants it (`CataclysmItem.cpp` hands them to the grant, which `PoolActionAllowed` judges).
 *
 * A USE IS HANDED TO THE ROWS BY HAND, `ActOnSkillUse` with the skill's tags, the call a use's notice makes, and a block
 * or a critical strike is `ActOnEvent`. Time is moved by adding to the world's clock. The attack speed line's base is
 * one swing a second, so the speed read is 1 plus the increase.
 */
namespace CataclysmHeavyCooldownRowsTest
{
	const TCHAR* const Block = TEXT("Positive_Blocking_an_attack_grants_your_heavy_attack_20");
	const TCHAR* const Critical = TEXT("Positive_Critical_strikes_grant_your_heavy_attack_10_20");
	const TCHAR* const RecoilDash = TEXT("Positive_Using_Recoil_Dash_grants_your_heavy_attack_30_i");
	const TCHAR* const Speed = TEXT("Positive_Your_heavy_attack_has_10_20_increased_attack_s");
	const TCHAR* const Staggered = TEXT("Positive_Your_heavy_attack_deals_25_more_damage_to_stagg");
	/** A drawback with no effect row, so the item adds nothing but the benefit. */
	const TCHAR* const Drawback = TEXT("Negative_Can_t_use_a_basic_attack");

	constexpr float StackSeconds = 3.0f;

	const TCHAR* const HeavyStrikeTagCell = TEXT("Item.Weapon.Greatsword, Element.War, Type.Strike, Type.Melee, Slot.Heavy");
	const TCHAR* const SpecialTagCell = TEXT("Item.Weapon.Greatsword, Element.War, Type.Strike, Type.Melee, Slot.Special");
	const TCHAR* const RecoilDashTagCell = TEXT("Item.Weapon.2HCrossbow, Element.War, Slot.Movement");
	/** Shield Charge's three tags: War, and the movement slot, but not the two-handed crossbow. */
	const TCHAR* const ShieldChargeTagCell = TEXT("Item.Weapon.Shield, Element.War, Slot.Movement");
	/** Siege Bolt's: War's two-handed crossbow, but the Heavy slot. */
	const TCHAR* const SiegeBoltTagCell = TEXT("Item.Weapon.2HCrossbow, Element.War, Slot.Heavy");

	template <typename RowType>
	UDataTable* LoadData(const TCHAR* FileName)
	{
		FString Contents;
		if (!FFileHelper::LoadFileToString(Contents, *(FPaths::ProjectDir() / TEXT("Data") / FileName)))
		{
			return nullptr;
		}
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = RowType::StaticStruct();
		return Table->CreateTableFromCSVString(Contents).Num() > 0 ? nullptr : Table;
	}

	/** An actor carrying all five attribute sets. */
	struct FWearer
	{
		explicit FWearer(UWorld* World)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);
			System = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			System->RegisterComponent();
			System->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmPrimaryAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			System->InitAbilityActorInfo(Actor, Actor);
		}

		~FWearer()
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** What one shipped benefit, worn alone at `Roll`, makes: its modifiers by stat, and its grants. */
	struct FWorn
	{
		bool bRead = false;
		TMap<FName, TArray<FCataclysmStatModifier>> Totals;
		TArray<FCataclysmPoolAction> Actions;
	};

	FWorn Wear(FAutomationTestBase& Test, const TCHAR* Benefit, float Roll)
	{
		FWorn Out;
		UDataTable* Positive = LoadData<FCataclysmEnchantmentRow>(TEXT("EnchantmentsPositive.csv"));
		UDataTable* Negative = LoadData<FCataclysmEnchantmentRow>(TEXT("EnchantmentsNegative.csv"));
		UDataTable* Effects = LoadData<FCataclysmEnchantmentEffectRow>(TEXT("EnchantmentEffects.csv"));
		if (!Test.TestNotNull(TEXT("set-up: the positive enchantments"), Positive)
			|| !Test.TestNotNull(TEXT("set-up: the negative enchantments"), Negative)
			|| !Test.TestNotNull(TEXT("set-up: the shipped effect rows"), Effects)
			|| !Test.TestNotNull(TEXT("set-up: the benefit is a shipped enchantment"),
								 Positive->FindRow<FCataclysmEnchantmentRow>(FName(Benefit), TEXT("Heavy rows"), false)))
		{
			return Out;
		}
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Head_Helm"));
		FCataclysmRolledEnchantment Rolled;
		Rolled.Positive = FName(Benefit);
		Rolled.Negative = FName(Drawback);
		Rolled.PositiveRoll = Roll;
		Item.Enchantments.Add(Rolled);
		Item.EnchantmentCount = 1;
		UCataclysmItemModifiers::AccumulateEnchantmentsInto(Out.Totals, {Item}, Effects, Positive, Negative,
															&Out.Actions);
		Out.bRead = true;
		return Out;
	}

	/**
	 * Wears a timed row: one attack speed modifier scoped to `Slot.Heavy` and one grant on `Event`, a stack lasting
	 * three seconds under the modifier's key. Answers the key; None, with a failed set-up assertion, otherwise.
	 */
	FName WearTimed(FAutomationTestBase& Test, FWearer& Wearer, const TCHAR* Benefit, float Roll, FName Event,
					float Increase)
	{
		FWorn Worn = Wear(Test, Benefit, Roll);
		const TArray<FCataclysmStatModifier>* Made = Worn.Totals.Find(FName(TEXT("attack_speed")));
		if (!Worn.bRead
			|| !Test.TestTrue(TEXT("set-up: the row became one attack speed modifier and one grant"),
				Made && Made->Num() == 1 && Worn.Totals.Num() == 1 && Worn.Actions.Num() == 1))
		{
			return NAME_None;
		}
		const FCataclysmStatModifier Modifier = (*Made)[0];
		const FCataclysmPoolAction Grant = Worn.Actions[0];
		const FGameplayTag Heavy = FGameplayTag::RequestGameplayTag(FName(TEXT("Slot.Heavy")), false);
		if (!Test.TestTrue(TEXT("set-up: the modifier is the rolled increase a stack, under a key, requiring Slot.Heavy"),
				Modifier.Bucket == ECataclysmStatBucket::Increased && FMath::IsNearlyEqual(Modifier.Value, Increase)
					&& Modifier.Scale == ECataclysmStatScale::PerOwnStack && !Modifier.StackKey.IsNone()
					&& Heavy.IsValid() && Modifier.RequiredTags.HasTagExact(Heavy) && Modifier.RequiredTags.Num() == 1)
			|| !Test.TestTrue(TEXT("set-up: the grant is on its event under the same key, one stack, three seconds"),
				Grant.Event == Event && Grant.StackKey == Modifier.StackKey && Grant.StackCap == 1
					&& FMath::IsNearlyEqual(Grant.StackSeconds, StackSeconds)))
		{
			return NAME_None;
		}
		Wearer.System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 1.0f);
		TMap<FName, FCataclysmStatInputs> Lines;
		FCataclysmStatInputs& Line = Lines.Add(FName(TEXT("attack_speed")));
		Line.Base = 1.0f;
		Line.Modifiers = {Modifier};
		Wearer.System->SetStatInputs(MoveTemp(Lines));
		Wearer.System->SetPoolActions(MoveTemp(Worn.Actions));
		return Grant.StackKey;
	}

	/** The wearer's attack speed asked for a skill with these tags. */
	float SpeedFor(const FWearer& Wearer, const TCHAR* TagCell)
	{
		return Wearer.System->StatForSkill(FName(TEXT("attack_speed")), UCataclysmSkillShapes::TagsFromCell(TagCell),
										   1.0f);
	}

	void Use(FWearer& Wearer, const TCHAR* Name, const TCHAR* TagCell)
	{
		const FGameplayTagContainer Tags = UCataclysmSkillShapes::TagsFromCell(TagCell);
		Wearer.System->ActOnSkillUse(FName(Name), &Tags, FVector(300.0f, 0.0f, 0.0f));
	}

	/**
	 * The shared body of the two rows granted by an event every use may raise. Control: no stack, and a Heavy skill's
	 * speed is 1. The event: one stack, the Heavy skill's speed is 1 plus the increase and a Special skill's is still 1.
	 * A second event a second later: still one stack and the same speed. 2.9 s after it the stack is held, so it
	 * restarted the three seconds; 3.1 s after it the stack is gone and the speed is 1 again.
	 */
	void RunTimed(FAutomationTestBase& Test, UWorld* World, const TCHAR* Benefit, float Roll, FName Event,
				  float Increase, const FGameplayTagContainer* EventTags)
	{
		FWearer Wearer(World);
		const FName Key = WearTimed(Test, Wearer, Benefit, Roll, Event, Increase);
		if (Key.IsNone())
		{
			return;
		}
		if (!Test.TestEqual(TEXT("control: no stack is held"), Wearer.System->OwnStacksHeld(Key), 0)
			|| !Test.TestEqual(TEXT("control: a Heavy skill's attack speed is 1"), SpeedFor(Wearer, HeavyStrikeTagCell),
							   1.0f, 0.0001f))
		{
			return;
		}
		Wearer.System->ActOnEvent(Event, EventTags);
		const float Raised = 1.0f + Increase / 100.0f;
		Test.TestEqual(TEXT("the event grants one stack"), Wearer.System->OwnStacksHeld(Key), 1);
		Test.TestEqual(TEXT("and a Heavy skill's attack speed is raised by the increase"),
					   SpeedFor(Wearer, HeavyStrikeTagCell), Raised, 0.0001f);
		Test.TestEqual(TEXT("and a Special skill's is not: the row reaches Heavy skills alone"),
					   SpeedFor(Wearer, SpecialTagCell), 1.0f, 0.0001f);
		World->TimeSeconds += 1.0f;
		Wearer.System->ActOnEvent(Event, EventTags);
		Test.TestEqual(TEXT("a second event a second later leaves one stack: the speed does not stack"),
					   Wearer.System->OwnStacksHeld(Key), 1);
		Test.TestEqual(TEXT("and the speed is the same"), SpeedFor(Wearer, HeavyStrikeTagCell), Raised, 0.0001f);
		World->TimeSeconds += StackSeconds - 0.1f;
		Test.TestEqual(TEXT("2.9 s after the second event, 3.9 s after the first, the stack is held: the second restarted "
							"it"),
					   Wearer.System->OwnStacksHeld(Key), 1);
		World->TimeSeconds += 0.2f;
		Test.TestEqual(TEXT("3.1 s after the second event it is gone"), Wearer.System->OwnStacksHeld(Key), 0);
		Test.TestEqual(TEXT("and a Heavy skill's attack speed is 1 again"), SpeedFor(Wearer, HeavyStrikeTagCell), 1.0f,
					   0.0001f);
	}
}

// EVERY TEST OPENS THE NAMESPACE INSIDE ITS OWN BODY, because this module is built as a unity blob.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHeavyRowsBlockTest,
	"Cataclysm.HeavyCooldownRows.BlockingGrantsHeavySkillsAttackSpeedForThreeSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** "Blocking an attack grants your heavy attack 20%-40% increased attack speed for 3 seconds", rolled at its top: 40. */
bool FCataclysmHeavyRowsBlockTest::RunTest(const FString&)
{
	using namespace CataclysmHeavyCooldownRowsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	RunTimed(*this, World, Block, /*Roll=*/1.0f, FName(TEXT("block")), 40.0f, nullptr);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHeavyRowsCriticalTest,
	"Cataclysm.HeavyCooldownRows.ACriticalStrikeGrantsHeavySkillsAttackSpeedForThreeSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Critical strikes grant your heavy attack 10%-20% increased attack speed for 3 seconds", rolled at its bottom: 10.
 * The critical strike is a Special skill's, which grants the speed as a Heavy skill's would: the row's Required Tags
 * scope the speed and not the grant.
 */
bool FCataclysmHeavyRowsCriticalTest::RunTest(const FString&)
{
	using namespace CataclysmHeavyCooldownRowsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FGameplayTagContainer BySpecial = UCataclysmSkillShapes::TagsFromCell(SpecialTagCell);
	RunTimed(*this, World, Critical, /*Roll=*/0.0f, FName(TEXT("critical_strike")), 10.0f, &BySpecial);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHeavyRowsRecoilDashTest,
	"Cataclysm.HeavyCooldownRows.OnlyRecoilDashsUseGrantsItsRowsHeavyAttackSpeed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Using Recoil Dash grants your heavy attack 30% increased attack speed for 3 seconds". In order: Shield Charge's use
 * (War, the movement slot, another weapon) grants nothing, nor does Siege Bolt's (War's two-handed crossbow, the Heavy
 * slot); each is a use that raises `skill_use`, the row's event. Recoil Dash's use grants the stack, and a Heavy skill's
 * attack speed is 1.3 while a Special skill's stays 1. The grant's tags are the row's Event Tags, checked first: the
 * stat's Required Tags are `Slot.Heavy` alone.
 */
bool FCataclysmHeavyRowsRecoilDashTest::RunTest(const FString&)
{
	using namespace CataclysmHeavyCooldownRowsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWearer Wearer(World);
	const FName Key = WearTimed(*this, Wearer, RecoilDash, /*Roll=*/1.0f, FName(TEXT("skill_use")), 30.0f);
	if (Key.IsNone())
	{
		return false;
	}
	const FGameplayTagContainer Recoil = UCataclysmSkillShapes::TagsFromCell(RecoilDashTagCell);
	const FCataclysmPoolAction* Grant = Wearer.System->GetPoolActions().FindByPredicate(
		[Key](const FCataclysmPoolAction& Action) { return Action.StackKey == Key; });
	if (!TestNotNull(TEXT("set-up: the grant is held"), Grant)
		|| !TestTrue(TEXT("set-up: the grant requires Recoil Dash's three tags, and no others"),
					 Grant->RequiredTags.HasAllExact(Recoil) && Grant->RequiredTags.Num() == Recoil.Num()))
	{
		return false;
	}

	Use(Wearer, TEXT("Shield Charge"), ShieldChargeTagCell);
	TestEqual(TEXT("Shield Charge's use grants no stack"), Wearer.System->OwnStacksHeld(Key), 0);
	Use(Wearer, TEXT("Siege Bolt"), SiegeBoltTagCell);
	TestEqual(TEXT("nor does Siege Bolt's"), Wearer.System->OwnStacksHeld(Key), 0);
	TestEqual(TEXT("and a Heavy skill's attack speed is 1"), SpeedFor(Wearer, HeavyStrikeTagCell), 1.0f, 0.0001f);

	Use(Wearer, TEXT("Recoil Dash"), RecoilDashTagCell);
	TestEqual(TEXT("Recoil Dash's use grants the stack"), Wearer.System->OwnStacksHeld(Key), 1);
	TestEqual(TEXT("and a Heavy skill's attack speed is 1.3"), SpeedFor(Wearer, HeavyStrikeTagCell), 1.3f, 0.0001f);
	TestEqual(TEXT("and a Special skill's is 1"), SpeedFor(Wearer, SpecialTagCell), 1.0f, 0.0001f);
	World->TimeSeconds += StackSeconds + 0.1f;
	TestEqual(TEXT("3.1 s later it is gone"), Wearer.System->OwnStacksHeld(Key), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHeavyRowsUntimedTest,
	"Cataclysm.HeavyCooldownRows.TheSpeedAndStaggerRowsReachHeavySkillsAlone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Your heavy attack has 10%-20% increased attack speed", rolled at its top: one modifier, a 20% increase on
 * `attack_speed` requiring `Slot.Heavy`, and no grant. "Your heavy attack deals 25% more damage to staggered enemies":
 * two modifiers, 25 more on `attack_damage` and on `spell_damage`, each requiring `Slot.Heavy` and a staggered target,
 * and no grant. Worn, the first raises a Heavy skill's attack speed to 1.2 and leaves a Special skill's at 1.
 */
bool FCataclysmHeavyRowsUntimedTest::RunTest(const FString&)
{
	using namespace CataclysmHeavyCooldownRowsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FGameplayTag Heavy = FGameplayTag::RequestGameplayTag(FName(TEXT("Slot.Heavy")), false);
	if (!TestTrue(TEXT("set-up: Slot.Heavy is a tag"), Heavy.IsValid()))
	{
		return false;
	}

	FWorn Fast = Wear(*this, Speed, /*Roll=*/1.0f);
	const TArray<FCataclysmStatModifier>* Made = Fast.Totals.Find(FName(TEXT("attack_speed")));
	if (!Fast.bRead
		|| !TestTrue(TEXT("the speed row is one attack speed modifier and no grant"),
					 Made && Made->Num() == 1 && Fast.Totals.Num() == 1 && Fast.Actions.Num() == 0))
	{
		return false;
	}
	const FCataclysmStatModifier Modifier = (*Made)[0];
	TestTrue(TEXT("a 20% increase requiring Slot.Heavy alone, always"),
			 Modifier.Bucket == ECataclysmStatBucket::Increased && FMath::IsNearlyEqual(Modifier.Value, 20.0f)
				 && Modifier.RequiredTags.HasTagExact(Heavy) && Modifier.RequiredTags.Num() == 1
				 && Modifier.Condition == ECataclysmStatCondition::Always);
	FWearer Wearer(World);
	TMap<FName, FCataclysmStatInputs> Lines;
	FCataclysmStatInputs& Line = Lines.Add(FName(TEXT("attack_speed")));
	Line.Base = 1.0f;
	Line.Modifiers = {Modifier};
	Wearer.System->SetStatInputs(MoveTemp(Lines));
	TestEqual(TEXT("worn, a Heavy skill's attack speed is 1.2"), SpeedFor(Wearer, HeavyStrikeTagCell), 1.2f, 0.0001f);
	TestEqual(TEXT("and a Special skill's is 1"), SpeedFor(Wearer, SpecialTagCell), 1.0f, 0.0001f);

	FWorn Stagger = Wear(*this, Staggered, /*Roll=*/0.5f);
	if (!Stagger.bRead
		|| !TestTrue(TEXT("the stagger row is two modifiers and no grant"),
					 Stagger.Totals.Num() == 2 && Stagger.Actions.Num() == 0))
	{
		return false;
	}
	for (const TCHAR* Stat : {TEXT("attack_damage"), TEXT("spell_damage")})
	{
		const TArray<FCataclysmStatModifier>* Each = Stagger.Totals.Find(FName(Stat));
		TestTrue(FString::Printf(TEXT("%s: 25 more, requiring Slot.Heavy and a staggered target"), Stat),
				 Each && Each->Num() == 1 && (*Each)[0].Bucket == ECataclysmStatBucket::More
					 && FMath::IsNearlyEqual((*Each)[0].Value, 25.0f) && (*Each)[0].RequiredTags.HasTagExact(Heavy)
					 && (*Each)[0].RequiredTags.Num() == 1
					 && (*Each)[0].Condition == ECataclysmStatCondition::TargetIsStaggered);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
