// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPassiveTree.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"

/**
 * The Soul Collector tree's slice 3 (2026-12-20): the strict Fervour condition and the Second Vow, from the owner's file of
 * 2026-12-19 and the names the owner approved ("Second Wind -> Death's Focus; Death's Focus -> Unspent").
 *
 * - `class_resource_points_above`: more than N Fervour counted as held, STRICTLY, as the owner ruled ("over 100").
 * - DEATH'S FOCUS, the Second Vow's option 1: "While above 100 Fervour, you have 100% crit chance and +200% crit multiplier."
 * - UNSPENT, its option 3: "When you spend Fervour there is a 15% chance to regain the full amount." Only Fervour taken
 *   from the pool (Bound Offering's reserve share is not, as the coordinating session ruled for Cinders Kept on
 *   2026-11-25), and A REGAINED SPEND RETURNS NOTHING THROUGH CINDERS KEPT (ruled 2026-12-20).
 * - WEARER OF THE DEAD'S GATE, the Final Vow's option 1: "While above 100 Fervour, killing an Elite or stronger creature
 *   gives you its modifiers for 20 seconds." The gate is on the kill; what is worn lasts its 20 seconds.
 *
 * A SPEND HERE IS MADE AS THE GAME MAKES ONE: the pool lowered with `ApplyModToAttribute`, then `NoteFervourSpent` told,
 * the order of `UCataclysmSkillTemplate`'s Soul Fuel and every skill cost.
 */

namespace CataclysmSecondVowTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;
	using CataclysmTestWorld::RunClock;

	/** A stat line of one modifier evaluated against this state, from this base. */
	float FinalUnder(float Base, const TArray<FCataclysmStatModifier>& Rows, const FCataclysmStatConditions& State)
	{
		return UCataclysmStatPipeline::Evaluate(Base, Rows, FGameplayTagContainer(), State).Final;
	}

	/** A 50% increase that holds only under `Condition` at `Value`. */
	FCataclysmStatModifier RowUnderCondition(ECataclysmStatCondition Condition, float Value)
	{
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Increased;
		Row.Source = ECataclysmModifierSource::PassiveKeystone;
		Row.Value = 50.0f;
		Row.Condition = Condition;
		Row.ConditionValue = Value;
		return Row;
	}

	/** A state holding this much Fervour of a bar of 200, and this much counted as held beside it. */
	FCataclysmStatConditions Holding(float Held, float CountedAsHeld = 0.0f)
	{
		FCataclysmStatConditions State;
		State.ClassResourceHeld = Held;
		State.ClassResourceMaximum = 200.0f;
		State.ClassResourceCountedAsHeld = CountedAsHeld;
		return State;
	}

	/** The real rows' modifiers this one capstone option grants at one point, by stat. */
	TMap<FName, TArray<FCataclysmStatModifier>> RealOptionRows(const TCHAR* Node, int32 Option)
	{
		FCataclysmPassiveAllocation Allocation;
		Allocation.Add(FName(Node), 1);
		Allocation.SetChosenOption(FName(Node), Option);
		return UCataclysmPassiveTree::ModifiersFor(Allocation, UCataclysmPassiveTree::LoadNodeTable(),
												   UCataclysmPassiveTree::LoadEffectTable(), {FName(TEXT("Death"))});
	}

	/** The total of one stat's modifiers that this allocation's real rows grant. */
	float RealTotal(const TMap<FName, TArray<FCataclysmStatModifier>>& Rows, const TCHAR* Stat)
	{
		float Total = 0.0f;
		if (const TArray<FCataclysmStatModifier>* Found = Rows.Find(FName(Stat)))
		{
			for (const FCataclysmStatModifier& Each : *Found)
			{
				Total += Each.Value;
			}
		}
		return Total;
	}

	/** Pins the roll every class resource chance makes, and puts it back on leaving. */
	struct FPinnedChanceRoll
	{
		explicit FPinnedChanceRoll(float Roll)
		{
			Variable = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.ClassResourceChanceRoll"));
			if (Variable)
			{
				Before = Variable->GetFloat();
				Variable->Set(Roll, ECVF_SetByConsole);
			}
		}

		~FPinnedChanceRoll()
		{
			if (Variable)
			{
				Variable->Set(Before, ECVF_SetByConsole);
			}
		}

		IConsoleVariable* Variable = nullptr;
		float Before = -1.0f;
	};

	/** An actor with health, mana, the combat set and a Fervour bar of 200. */
	struct FSpender
	{
		explicit FSpender(UWorld* World)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);
			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			// Raw pointers on purpose: AddAttributeSetSubobject is a template and a TObjectPtr deduces the wrapper.
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(),
												   200.0f);
		}

		~FSpender()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		float Fervour() const
		{
			return AbilitySystem->GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute());
		}

		void SetFervour(float Value) const
		{
			AbilitySystem->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), Value);
		}

		/** A spend of `Amount` from the pool, made as the game makes one. */
		void Spend(float Amount) const
		{
			AbilitySystem->ApplyModToAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
											   EGameplayModOp::Additive, -Amount);
			AbilitySystem->NoteFervourSpent(Amount);
		}

		/** These stat lines, replacing every line given before. */
		void Give(TMap<FName, FCataclysmStatInputs> Lines) const
		{
			AbilitySystem->SetStatInputs(MoveTemp(Lines));
		}

		/** Several stats given flat by hand at once, since a grant replaces the whole stat line. */
		void GrantEach(std::initializer_list<TPair<const TCHAR*, float>> Stats) const
		{
			TMap<FName, FCataclysmStatInputs> Lines;
			for (const TPair<const TCHAR*, float>& Each : Stats)
			{
				FCataclysmStatModifier Flat;
				Flat.Bucket = ECataclysmStatBucket::Flat;
				Flat.Source = ECataclysmModifierSource::PassiveKeystone;
				Flat.Value = Each.Value;
				FCataclysmStatInputs& Line = Lines.FindOrAdd(FName(Each.Key));
				Line.Base = 0.0f;
				Line.Modifiers = {Flat};
			}
			Give(MoveTemp(Lines));
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	const TCHAR* const SecondVow = TEXT("SoulCollector_capstone_50");
	const TCHAR* const FinalVow = TEXT("SoulCollector_capstone_200");
	constexpr int32 DeathsFocusOption = 1;
	constexpr int32 UnspentOption = 3;
	constexpr int32 WearerOption = 1;
	constexpr int32 OverpoweredPlace = 2;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSecondVowStrictlyAboveTest,
	"Cataclysm.SecondVow.AboveAHundredRefusesAtExactlyAHundredAndHoldsAtAHundredAndAHalf",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `class_resource_points_above` at 100: exactly 100 held refuses, 100.5 holds (strictly, as the owner ruled "over 100"),
 * and 99.5 held with 1 counted beside it is 100.5 and holds, the Fervour counted as held as its two siblings read it.
 * THE CONTROLS: `class_resource_points_at_least` 100 holds at exactly 100, so the two differ only there; and an unknown
 * holding, every enemy's, refuses.
 */
bool FCataclysmSecondVowStrictlyAboveTest::RunTest(const FString&)
{
	using namespace CataclysmSecondVowTest;
	using C = ECataclysmStatCondition;

	const TArray<FCataclysmStatModifier> Above = {RowUnderCondition(C::ClassResourcePointsAbove, 100.0f)};
	TestEqual(TEXT("exactly 100 held is not above 100"), FinalUnder(100.0f, Above, Holding(100.0f)), 100.0f, 0.01f);
	TestEqual(TEXT("100.5 held is"), FinalUnder(100.0f, Above, Holding(100.5f)), 150.0f, 0.01f);
	TestEqual(TEXT("99.5 held and 1 counted is 100.5, above 100"), FinalUnder(100.0f, Above, Holding(99.5f, 1.0f)),
			  150.0f, 0.01f);
	TestEqual(TEXT("control: at least 100 holds at exactly 100"),
			  FinalUnder(100.0f, {RowUnderCondition(C::ClassResourcePointsAtLeast, 100.0f)}, Holding(100.0f)), 150.0f,
			  0.01f);
	TestEqual(TEXT("control: an unknown holding is not above 100"), FinalUnder(100.0f, Above, Holding(-1.0f)), 100.0f,
			  0.01f);

	ECataclysmStatCondition Named = C::Always;
	TestTrue(TEXT("the sheet's name reads"), UCataclysmStatPipeline::ConditionNamed(TEXT("class_resource_points_above"),
																				  Named));
	TestTrue(TEXT("as this condition"), Named == C::ClassResourcePointsAbove);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSecondVowDeathsFocusTest,
	"Cataclysm.SecondVow.DeathsFocusGivesAllItsCritsAboveAHundredFervourAndNoneAtAHundred",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The real rows of the Second Vow's option 1, through the tree's own sum: critical strike chance on a base of 5 reads 5 at
 * exactly 100 Fervour and 105 at 100.5; the multiplier's rows add nothing at 100 and 200 at 100.5. THE CONTROL: option 3,
 * Unspent, gives neither.
 */
bool FCataclysmSecondVowDeathsFocusTest::RunTest(const FString&)
{
	using namespace CataclysmSecondVowTest;

	const TMap<FName, TArray<FCataclysmStatModifier>> Rows = RealOptionRows(SecondVow, DeathsFocusOption);
	const TArray<FCataclysmStatModifier>* Chance = Rows.Find(FName(TEXT("crit_chance")));
	const TArray<FCataclysmStatModifier>* Multiplier = Rows.Find(FName(TEXT("crit_multiplier")));
	if (!TestNotNull(TEXT("set-up: Death's Focus grants critical strike chance"), Chance)
		|| !TestNotNull(TEXT("set-up: and the critical strike multiplier"), Multiplier))
	{
		return false;
	}
	TestEqual(TEXT("at exactly 100 Fervour, chance stays 5"), FinalUnder(5.0f, *Chance, Holding(100.0f)), 5.0f, 0.001f);
	TestEqual(TEXT("at 100.5, chance is 105"), FinalUnder(5.0f, *Chance, Holding(100.5f)), 105.0f, 0.001f);
	TestEqual(TEXT("at exactly 100, the multiplier gains nothing"), FinalUnder(0.0f, *Multiplier, Holding(100.0f)), 0.0f,
			  0.001f);
	TestEqual(TEXT("at 100.5, it gains 200"), FinalUnder(0.0f, *Multiplier, Holding(100.5f)), 200.0f, 0.001f);

	const TMap<FName, TArray<FCataclysmStatModifier>> Other = RealOptionRows(SecondVow, UnspentOption);
	TestEqual(TEXT("control: Unspent gives no critical strike chance"), RealTotal(Other, TEXT("crit_chance")), 0.0f);
	TestEqual(TEXT("control: nor multiplier"), RealTotal(Other, TEXT("crit_multiplier")), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSecondVowUnspentChanceTest,
	"Cataclysm.SecondVow.UnspentRegainsTheWholeSpendOnARollUnderItsChanceAndNothingAtIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Unspent at the real row's figure, 15, from a pool of 80: with the roll pinned at 14 a spend of 20 is regained at once and
 * the pool is 80 again; pinned at 15 it is not, and the pool is 60. THE CONTROL: before the stat, a roll of 0 regains
 * nothing.
 */
bool FCataclysmSecondVowUnspentChanceTest::RunTest(const FString&)
{
	using namespace CataclysmSecondVowTest;

	const float Chance = RealTotal(RealOptionRows(SecondVow, UnspentOption),
								   UCataclysmAbilitySystemComponent::FervourSpentRegainedChancePercentStat);
	TestEqual(TEXT("set-up: Unspent's real row is 15"), Chance, 15.0f, 0.001f);

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FSpender Spender(World);

	{
		const FPinnedChanceRoll Pin(0.0f);
		Spender.SetFervour(80.0f);
		Spender.Spend(20.0f);
		TestEqual(TEXT("control: with no Unspent a spend of 20 is not regained"), Spender.Fervour(), 60.0f, 0.001f);
	}
	Spender.GrantEach({{UCataclysmAbilitySystemComponent::FervourSpentRegainedChancePercentStat, Chance}});
	{
		const FPinnedChanceRoll Pin(14.0f);
		Spender.SetFervour(80.0f);
		Spender.Spend(20.0f);
		TestEqual(TEXT("a roll of 14 regains the whole 20 at once"), Spender.Fervour(), 80.0f, 0.001f);
	}
	{
		const FPinnedChanceRoll Pin(15.0f);
		Spender.SetFervour(80.0f);
		Spender.Spend(20.0f);
		TestEqual(TEXT("a roll of 15 regains nothing"), Spender.Fervour(), 60.0f, 0.001f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSecondVowUnspentCindersTest,
	"Cataclysm.SecondVow.ARegainedSpendReturnsNothingThroughCindersKept",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * As ruled on 2026-12-20: a spend Unspent regains cost nothing, so Cinders Kept returns nothing of it. Cinders Kept at its
 * full six points (the real rows' 30) and Unspent's real 15, from a pool of 80, the roll pinned at 14: a spend of 20
 * leaves the pool at 80, what it was before the spend; nothing waits to return; and 4.1 seconds later the pool is still
 * 80. THE CONTROL: the same spend with Cinders Kept alone, Unspent not granted, leaves 60 and Cinders Kept's 6 wait to
 * return. NOT A ROLL OF 15: that half would also fail when Unspent's chance is ignored, and this test is the guard on
 * Cinders Kept's exclusion alone, which `Cataclysm.SecondVow.UnspentRegains...` does not reach.
 */
bool FCataclysmSecondVowUnspentCindersTest::RunTest(const FString&)
{
	using namespace CataclysmSecondVowTest;

	FCataclysmPassiveAllocation Cinders;
	Cinders.Add(FName(TEXT("SoulCollector_basic_d_c1")), 6);
	const float Returned = RealTotal(
		UCataclysmPassiveTree::ModifiersFor(Cinders, UCataclysmPassiveTree::LoadNodeTable(),
											UCataclysmPassiveTree::LoadEffectTable(), {FName(TEXT("Death"))}),
		UCataclysmAbilitySystemComponent::FervourSpentReturnedPercentStat);
	const float Chance = RealTotal(RealOptionRows(SecondVow, UnspentOption),
								   UCataclysmAbilitySystemComponent::FervourSpentRegainedChancePercentStat);
	TestEqual(TEXT("set-up: Cinders Kept at six points is 30"), Returned, 30.0f, 0.001f);
	TestEqual(TEXT("set-up: Unspent is 15"), Chance, 15.0f, 0.001f);

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FSpender Spender(World);

	{
		const FPinnedChanceRoll Pin(14.0f);
		Spender.GrantEach({{UCataclysmAbilitySystemComponent::FervourSpentReturnedPercentStat, Returned}});
		Spender.SetFervour(80.0f);
		Spender.Spend(20.0f);
		TestEqual(TEXT("control: with Cinders Kept alone a spend of 20 leaves 60"), Spender.Fervour(), 60.0f, 0.001f);
		TestEqual(TEXT("control: and its 6 wait to return"), Spender.AbilitySystem->FervourWaitingToReturn(), 6.0f,
				  0.001f);
		Spender.AbilitySystem->ClearWhatDeathEnds();
	}
	Spender.GrantEach({{UCataclysmAbilitySystemComponent::FervourSpentReturnedPercentStat, Returned},
					   {UCataclysmAbilitySystemComponent::FervourSpentRegainedChancePercentStat, Chance}});
	{
		const FPinnedChanceRoll Pin(14.0f);
		Spender.SetFervour(80.0f);
		Spender.Spend(20.0f);
		TestEqual(TEXT("a regained spend leaves the pool as it was before it"), Spender.Fervour(), 80.0f, 0.001f);
		TestEqual(TEXT("and nothing waits to return"), Spender.AbilitySystem->FervourWaitingToReturn(), 0.0f, 0.001f);
		RunClock(World, 4.1f);
		Spender.AbilitySystem->ReturnFervourDue();
		TestEqual(TEXT("4.1 seconds later the pool is still 80"), Spender.Fervour(), 80.0f, 0.001f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSecondVowUnspentReserveTest,
	"Cataclysm.SecondVow.UnspentNeverRegainsAReserveCountedAsSpent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * As ruled for Cinders Kept on 2026-11-25: Bound Offering's share of a reserve is counted as spent and nothing was taken
 * from the pool, so Unspent regains nothing of it. Bound Offering at 90% and Unspent at 15, the roll pinned at 0: holding
 * back 20 for a follower counts as a spend and the pool stays 40. THE CONTROL: the same character's spend of 20 taken from
 * the pool is regained.
 */
bool FCataclysmSecondVowUnspentReserveTest::RunTest(const FString&)
{
	using namespace CataclysmSecondVowTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FSpender Spender(World);
	ACataclysmEnemyCharacter* Follower =
		World->SpawnActor<ACataclysmEnemyCharacter>(FVector(300.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a follower"), Follower))
	{
		return false;
	}
	Spender.GrantEach({{UCataclysmCommand::ReservedFervourSpentPercentStat, 90.0f},
					   {UCataclysmAbilitySystemComponent::FervourSpentRegainedChancePercentStat, 15.0f}});
	const FPinnedChanceRoll Pin(0.0f);

	Spender.SetFervour(40.0f);
	UCataclysmCommand::HoldReserve(Spender.Actor, Follower, 20.0f);
	TestEqual(TEXT("set-up: holding back 20 counts as a spend"), Spender.AbilitySystem->SecondsSinceFervourSpent(), 0.0f,
			  0.001f);
	TestEqual(TEXT("and nothing of it is regained, since nothing was taken"), Spender.Fervour(), 40.0f, 0.001f);

	Spender.Spend(20.0f);
	TestEqual(TEXT("control: a spend of 20 taken from the pool is regained"), Spender.Fervour(), 40.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSecondVowWearerGateTest,
	"Cataclysm.SecondVow.WearerOfTheDeadLendsOnlyAboveAHundredFervourAndWhatIsWornOutlastsTheFervour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Overpowered's worn row (critical strike chance 100 at its place) and the real gate's figure, 100: an Elite carrying
 * Overpowered killed at exactly 100 Fervour lends nothing, and chance stays 5; killed at 100.5 it lends Overpowered, and
 * chance reads 105. THE GATE IS ON THE KILL (ruled 2026-12-20): the Fervour then dropping to 0 leaves the worn modifier,
 * and chance still reads 105. THE CONTROL: the real gate is 100.
 */
bool FCataclysmSecondVowWearerGateTest::RunTest(const FString&)
{
	using namespace CataclysmSecondVowTest;

	const float Gate = RealTotal(RealOptionRows(FinalVow, WearerOption),
								 UCataclysmAbilitySystemComponent::WearModifiersAboveFervourPointsStat);
	TestEqual(TEXT("set-up: the real gate is 100 Fervour"), Gate, 100.0f, 0.001f);

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FSpender Wearer(World);
	ACataclysmEnemyCharacter* Elite =
		World->SpawnActor<ACataclysmEnemyCharacter>(FVector(500.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: an Elite"), Elite))
	{
		return false;
	}
	// THE RUNG AND THE ROWS ALONE: `SetRarityStep` would also scale the creature and draw modifiers of its own.
	Elite->RarityStep = 1;
	Elite->ModifierRows = {FName(TEXT("Generic_Overpowered"))};

	TMap<FName, FCataclysmStatInputs> Lines;
	FCataclysmStatModifier Worn;
	Worn.Bucket = ECataclysmStatBucket::Flat;
	Worn.Source = ECataclysmModifierSource::PassiveKeystone;
	Worn.Value = 100.0f;
	Worn.Condition = ECataclysmStatCondition::WearingEnemyModifier;
	Worn.ConditionValue = static_cast<float>(OverpoweredPlace);
	FCataclysmStatInputs& Chance = Lines.Add(FName(TEXT("crit_chance")));
	Chance.Base = 5.0f;
	Chance.Modifiers = {Worn};
	FCataclysmStatModifier GateRow;
	GateRow.Bucket = ECataclysmStatBucket::Flat;
	GateRow.Source = ECataclysmModifierSource::PassiveKeystone;
	GateRow.Value = Gate;
	Lines.Add(FName(UCataclysmAbilitySystemComponent::WearModifiersAboveFervourPointsStat)).Modifiers = {GateRow};
	Wearer.Give(MoveTemp(Lines));
	const auto ChanceNow = [&Wearer]()
	{
		return Wearer.AbilitySystem->StatForSkill(FName(TEXT("crit_chance")), FGameplayTagContainer(), 0.0f);
	};

	Wearer.SetFervour(100.0f);
	TestEqual(TEXT("killed at exactly 100 Fervour, the Elite lends nothing"),
			  UCataclysmFervour::WearTheModifiersOf(Wearer.AbilitySystem, Elite), 0);
	TestEqual(TEXT("and chance stays 5"), ChanceNow(), 5.0f, 0.001f);

	Wearer.SetFervour(100.5f);
	TestEqual(TEXT("killed at 100.5, it lends Overpowered"),
			  UCataclysmFervour::WearTheModifiersOf(Wearer.AbilitySystem, Elite), 1);
	TestEqual(TEXT("and chance is 105"), ChanceNow(), 105.0f, 0.001f);

	Wearer.SetFervour(0.0f);
	RunClock(World, 1.0f);
	TestEqual(TEXT("the Fervour gone a second later, what is worn stays: 105"), ChanceNow(), 105.0f, 0.001f);
	return true;
}

namespace CataclysmSecondVowTest
{
	/** What one War node's real rows grant at this many points, through the tree's own sum. */
	TMap<FName, TArray<FCataclysmStatModifier>> WarGrantedBy(const TCHAR* Node, int32 Points)
	{
		FCataclysmPassiveAllocation Allocation;
		Allocation.Add(FName(Node), Points);
		return UCataclysmPassiveTree::ModifiersFor(Allocation, UCataclysmPassiveTree::LoadNodeTable(),
												   UCataclysmPassiveTree::LoadEffectTable(), {FName(TEXT("War"))});
	}

	/** One stat of those rows from a base of nought, holding this much Fervour; -1000 when no row grants it. */
	float StatHolding(const TMap<FName, TArray<FCataclysmStatModifier>>& Rows, const TCHAR* Stat, float Held)
	{
		const TArray<FCataclysmStatModifier>* Found = Rows.Find(FName(Stat));
		return Found ? FinalUnder(0.0f, *Found, Holding(Held)) : -1000.0f;
	}
}

/*
 * "ABOVE N FERVOUR" MEANS STRICTLY ABOVE EVERYWHERE (the coordinating session, 2026-12-20, applying the owner's rule of
 * one phrase, one meaning). Three Bulwark nodes said it and were read as AT LEAST N until then. One test each, on the real
 * rows.
 */

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSecondVowSteeledResolveTest,
	"Cataclysm.SecondVow.SteeledResolveHoldsAboveFiftyFervourAndNotAtFifty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Steeled Resolve at six points, "While above 50 Fervour" (read as at least 50 until 2026-12-20): at exactly 50 no damage
 * reduction, and its drain sums to nought or less, so it takes nothing; at 50.5, 18 and a drain of 2.
 */
bool FCataclysmSecondVowSteeledResolveTest::RunTest(const FString&)
{
	using namespace CataclysmSecondVowTest;
	const TMap<FName, TArray<FCataclysmStatModifier>> Rows = WarGrantedBy(TEXT("Bulwark_basic_trunk_009"), 6);
	TestEqual(TEXT("at exactly 50: no damage reduction"), StatHolding(Rows, TEXT("damage_reduction"), 50.0f), 0.0f,
			  0.001f);
	TestTrue(TEXT("and its drain sums to nought or less, so it takes nothing"),
			 StatHolding(Rows, TEXT("fervour_drain_per_second"), 50.0f) <= 0.0f);
	TestEqual(TEXT("at 50.5: 18"), StatHolding(Rows, TEXT("damage_reduction"), 50.5f), 18.0f, 0.001f);
	TestEqual(TEXT("and a drain of 2"), StatHolding(Rows, TEXT("fervour_drain_per_second"), 50.5f), 2.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSecondVowIronWillTest,
	"Cataclysm.SecondVow.IronWillNegatesAboveSeventyFiveFervourAndNotAtSeventyFive",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Iron Will at one point, "While above 75 Fervour" (read as at least 75 until 2026-12-20): block negation 0 at exactly 75,
 * 100 at 75.5; and its cost per negated block, 18 at one point, is asked under the same condition.
 */
bool FCataclysmSecondVowIronWillTest::RunTest(const FString&)
{
	using namespace CataclysmSecondVowTest;
	const TMap<FName, TArray<FCataclysmStatModifier>> Rows = WarGrantedBy(TEXT("Bulwark_basic_ic_resolve_001"), 1);
	TestEqual(TEXT("at exactly 75: no negation"), StatHolding(Rows, TEXT("block_negation_chance"), 75.0f), 0.0f, 0.001f);
	TestEqual(TEXT("at 75.5: every block negated"), StatHolding(Rows, TEXT("block_negation_chance"), 75.5f), 100.0f,
			  0.001f);
	TestEqual(TEXT("at 75.5 a negation costs 18"), StatHolding(Rows, TEXT("fervour_cost_per_negated_block"), 75.5f),
			  18.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSecondVowUnbrokenTest,
	"Cataclysm.SecondVow.UnbrokenIsImmuneToStunAboveFiftyFervourAndNotAtFifty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Unbroken, "You cannot be stunned while above 50 Fervour" (read as at least 50 until 2026-12-20): not at 50, at 50.5. */
bool FCataclysmSecondVowUnbrokenTest::RunTest(const FString&)
{
	using namespace CataclysmSecondVowTest;
	const TMap<FName, TArray<FCataclysmStatModifier>> Rows = WarGrantedBy(TEXT("Bulwark_keystone_trunk_001"), 1);
	TestEqual(TEXT("at exactly 50: not immune to stun"), StatHolding(Rows, TEXT("immune_to_stun"), 50.0f), 0.0f, 0.001f);
	TestEqual(TEXT("at 50.5: immune"), StatHolding(Rows, TEXT("immune_to_stun"), 50.5f), 1.0f, 0.001f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
