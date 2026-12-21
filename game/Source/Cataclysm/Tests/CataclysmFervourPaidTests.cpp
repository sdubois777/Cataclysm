// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPassiveTree.h"
#include "Data/CataclysmDataRows.h"
#include "Tests/CataclysmTestWorld.h"
#include "Components/SphereComponent.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameplayEffect.h"
#include "Misc/ScopeExit.h"

/**
 * Three Death nodes that pay with Fervour (the Death trees' slice C3c, 2026-11-25): the Soul Collector's Cinders Kept,
 * "3% per point of the Fervour you spend returns to you 4 seconds later"; its Phylactery, the third vow's first option,
 * "A blow that would kill you instead spends all your Fervour (at least 50) and leaves you at that many percent of your
 * health. Once every 60 seconds."; and the Shadow's Borrowed Step, "Your movement skill can be used while it is on
 * cooldown by spending 40 Fervour, reduced by 2 per point."
 *
 * EACH STAT IS GIVEN BY HAND for the mechanism, so each figure is exact; one test reads the real rows' figures at the
 * points the trees allow.
 */

namespace CataclysmFervourPaidTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;
	using CataclysmTestWorld::RunClock;

	/** An actor with health, mana, the combat set and a Fervour pool of 100, findable by a skill's search. */
	struct FPayer
	{
		FPayer(UWorld* World, const FVector& Where)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);
			USphereComponent* Sphere = NewObject<USphereComponent>(Actor);
			Sphere->InitSphereRadius(34.0f);
			Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Sphere->SetCollisionObjectType(ECC_Pawn);
			Sphere->SetCollisionResponseToAllChannels(ECR_Overlap);
			Actor->SetRootComponent(Sphere);
			Sphere->RegisterComponent();
			Actor->SetActorLocation(Where);

			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			// Raw pointers on purpose: AddAttributeSetSubobject is a template and a TObjectPtr deduces the wrapper.
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 200.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 200.0f);
			Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
		}

		~FPayer()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			AbilitySystem->SetNumericAttributeBase(Attribute, Value);
		}

		float Get(const FGameplayAttribute& Attribute) const
		{
			return AbilitySystem->GetNumericAttribute(Attribute);
		}

		float Fervour() const { return Get(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()); }
		float Health() const { return Get(UCataclysmVitalAttributeSet::GetHealthAttribute()); }

		/** One stat given flat by hand, as its row will give it. Replaces every stat given before. */
		void Grant(const TCHAR* Stat, float Value) const
		{
			GrantEach({{Stat, Value}});
		}

		/** Several stats given flat by hand at once, since a grant replaces the whole stat line. */
		void GrantEach(std::initializer_list<TPair<const TCHAR*, float>> Stats) const
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			for (const TPair<const TCHAR*, float>& Each : Stats)
			{
				FCataclysmStatModifier Flat;
				Flat.Bucket = ECataclysmStatBucket::Flat;
				Flat.Source = ECataclysmModifierSource::PassiveKeystone;
				Flat.Value = Each.Value;
				FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Each.Key));
				Line.Base = 0.0f;
				Line.Modifiers = {Flat};
			}
			AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** The longest time left on the movement key's cooldown, or nought. */
	float MovementSecondsLeft(const UAbilitySystemComponent* System)
	{
		const FGameplayTag Tag = UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Movement);
		float Most = 0.0f;
		for (const float Left : System->GetActiveEffectsTimeRemaining(
				 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag))))
		{
			Most = FMath::Max(Most, Left);
		}
		return Most;
	}

	/** The total of one stat's modifiers that this allocation's real rows grant. */
	float RealRowsTotal(const FName Node, int32 Points, const TCHAR* Stat)
	{
		FCataclysmPassiveAllocation Allocation;
		Allocation.Add(Node, Points);
		const TMap<FName, TArray<FCataclysmStatModifier>> Rows = UCataclysmPassiveTree::ModifiersFor(
			Allocation, UCataclysmPassiveTree::LoadNodeTable(), UCataclysmPassiveTree::LoadEffectTable(),
			{FName(TEXT("Death"))});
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
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFervourPaidCindersTest,
	"Cataclysm.FervourPaid.CindersKeptReturnsAShareOfEachSpendFourSecondsLater",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A returned share of 18% (Cinders Kept at six points until the owner's edit of 2026-12-19, 30% since; the share is
 * granted here, not read from the node): a spend of 50 returns 9 Fervour 4 seconds later, not before, and a return to a bar
 * with too little room is cut to the room left. THE CONTROLS: before the stat a spend leaves nothing to return; at 3.9
 * seconds nothing is due; and a death forgets what was waiting.
 */
bool FCataclysmFervourPaidCindersTest::RunTest(const FString&)
{
	using namespace CataclysmFervourPaidTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FPayer Payer(World, FVector::ZeroVector);
	UCataclysmAbilitySystemComponent* System = Payer.AbilitySystem;
	Payer.Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 20.0f);

	System->NoteFervourSpent(50.0f);
	TestEqual(TEXT("control: with no Cinders Kept nothing waits to return"), System->FervourWaitingToReturn(), 0.0f);

	Payer.Grant(UCataclysmAbilitySystemComponent::FervourSpentReturnedPercentStat, 18.0f);
	System->NoteFervourSpent(50.0f);
	TestEqual(TEXT("a spend of 50 leaves 9 to return"), System->FervourWaitingToReturn(), 9.0f, 0.001f);
	RunClock(World, 3.9f);
	TestEqual(TEXT("control: at 3.9 seconds none is due"), System->ReturnFervourDue(), 0.0f);
	TestEqual(TEXT("control: and the bar is as it was"), Payer.Fervour(), 20.0f, 0.001f);
	RunClock(World, 0.2f);
	TestEqual(TEXT("at 4.1 seconds the 9 return"), System->ReturnFervourDue(), 9.0f, 0.001f);
	TestEqual(TEXT("to the bar"), Payer.Fervour(), 29.0f, 0.001f);
	TestEqual(TEXT("and nothing waits any more"), System->FervourWaitingToReturn(), 0.0f);

	Payer.Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 95.0f);
	System->NoteFervourSpent(50.0f);
	RunClock(World, 4.1f);
	TestEqual(TEXT("a return to a bar with 5 of room adds 5"), System->ReturnFervourDue(), 5.0f, 0.001f);
	TestEqual(TEXT("and fills it"), Payer.Fervour(), 100.0f, 0.001f);

	System->NoteFervourSpent(50.0f);
	System->ClearWhatDeathEnds();
	TestEqual(TEXT("control: a death forgets what was waiting"), System->FervourWaitingToReturn(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFervourPaidReserveNotReturnedTest,
	"Cataclysm.FervourPaid.CindersKeptReturnsNothingOfAReserveCountedAsSpent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Ruled by the coordinating session on 2026-11-25: Cinders Kept returns a share only of Fervour taken from the pool. With
 * Bound Offering at 90% and Cinders Kept at 18%, holding back 20 for a follower counts as a spend, and nothing waits to
 * return. THE CONTROL: the same character's spend of 50 on a skill's cost leaves its 9.
 */
bool FCataclysmFervourPaidReserveNotReturnedTest::RunTest(const FString&)
{
	using namespace CataclysmFervourPaidTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FPayer Payer(World, FVector::ZeroVector);
	UCataclysmAbilitySystemComponent* System = Payer.AbilitySystem;
	ACataclysmEnemyCharacter* Follower =
		World->SpawnActor<ACataclysmEnemyCharacter>(FVector(300.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a follower"), Follower))
	{
		return false;
	}
	Payer.GrantEach({{UCataclysmCommand::ReservedFervourSpentPercentStat, 90.0f},
					 {UCataclysmAbilitySystemComponent::FervourSpentReturnedPercentStat, 18.0f}});

	UCataclysmCommand::HoldReserve(Payer.Actor, Follower, 20.0f);
	TestEqual(TEXT("holding back 20 counts as a spend"), System->SecondsSinceFervourSpent(), 0.0f, 0.001f);
	TestEqual(TEXT("and nothing of it waits to return, since nothing was taken"), System->FervourWaitingToReturn(),
			  0.0f);

	System->NoteFervourSpent(50.0f);
	TestEqual(TEXT("control: a spend of 50 taken from the pool leaves 9 to return"), System->FervourWaitingToReturn(),
			  9.0f, 0.001f);
	return true;
}

// PHYLACTERY'S TWO TESTS STOOD HERE UNTIL 2026-12-20: `PhylacterySavesALethalBlowBySpendingAllTheFervourHeld` and
// `PhylacteryWaitsItsSecondsAndNeedsFiftyHeld`, of the Death trees' slice C3c save. The Soul Collector tree's slice 8a
// replaced that save with a revival once per dungeon and deleted both; its tests are `Cataclysm.ThirdVow.`.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFervourPaidBorrowedStepTest,
	"Cataclysm.FervourPaid.BorrowedStepUsesTheMovementSkillOnCooldownForFervour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Borrowed Step at eight points, 24 Fervour: a skill on the movement key, used once, waits for its cooldown; a second
 * later, holding 30 Fervour, it may be used again, which takes 24, is a spend, and leaves the cooldown running as it was
 * rather than starting it again. THE
 * CONTROLS: without the stat the second use is refused, and holding the 6 left the third is refused too.
 */
bool FCataclysmFervourPaidBorrowedStepTest::RunTest(const FString&)
{
	using namespace CataclysmFervourPaidTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FPayer Mover(World, FVector::ZeroVector);
	UCataclysmAbilitySystemComponent* System = Mover.AbilitySystem;
	const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
		UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Movement, /*Level=*/100, Mover.Actor);
	FGameplayAbilitySpec* Spec = System->FindAbilitySpecFromHandle(Handle);
	UCataclysmSkillTemplate* Skill = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a skill on the movement key"), Skill))
	{
		return false;
	}
	Skill->SkillName = TEXT("Test Step");
	Skill->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=90"));
	Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee"));
	Mover.Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 30.0f);

	if (!TestTrue(TEXT("set-up: the first use"), System->TryActivateAbility(Handle)))
	{
		return false;
	}
	// A SECOND OF IT RUN, so a use that started the cooldown again would show as more left than this.
	RunClock(World, 1.0f);
	const float Left = MovementSecondsLeft(System);
	if (!TestTrue(*FString::Printf(TEXT("set-up: it waits for its cooldown: %.2f"), Left), Left > 0.0f))
	{
		return false;
	}
	TestFalse(TEXT("control: without Borrowed Step the second use is refused"), System->TryActivateAbility(Handle));

	Mover.Grant(UCataclysmGameplayAbility::MovementOnCooldownFervourCostStat, 24.0f);
	TestTrue(TEXT("with it, holding 30, the second use is made"), System->TryActivateAbility(Handle));
	TestEqual(TEXT("and takes 24 Fervour"), Mover.Fervour(), 6.0f, 0.001f);
	TestEqual(TEXT("which is a spend"), System->SecondsSinceFervourSpent(), 0.0f, 0.001f);
	TestEqual(TEXT("and the cooldown runs on as it was"), MovementSecondsLeft(System), Left, 0.01f);
	TestFalse(TEXT("control: holding the 6 left, the third use is refused"), System->TryActivateAbility(Handle));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFervourPaidRealRowsTest,
	"Cataclysm.FervourPaid.TheRealRowsGiveEighteenSixtyAndTwentyFour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The real rows through the tree's own sum: Cinders Kept at six points is 30 (5% a point since the owner's edit of
 * 2026-12-19; 3%, so 18, before it); Borrowed Step at eight is 40 less 16, 24,
 * and at one 38 (THE CONTROL that the 40 is paid once and the 2 per point). Phylactery's row, the third vow's first
 * option at 60 seconds, was checked here too until the Soul Collector tree's slice 8a replaced it (2026-12-20); its
 * new row is checked by `Cataclysm.ThirdVow.`. The name keeps the sixty because the decisions log cites it.
 */
bool FCataclysmFervourPaidRealRowsTest::RunTest(const FString&)
{
	using namespace CataclysmFervourPaidTest;

	TestEqual(TEXT("Cinders Kept at six points: 30"),
			  RealRowsTotal(FName(TEXT("SoulCollector_basic_d_c1")), 6,
							UCataclysmAbilitySystemComponent::FervourSpentReturnedPercentStat), 30.0f, 0.001f);
	TestEqual(TEXT("Borrowed Step at eight points: 24"),
			  RealRowsTotal(FName(TEXT("Shadow_basic_c_c0")), 8,
							UCataclysmGameplayAbility::MovementOnCooldownFervourCostStat), 24.0f, 0.001f);
	TestEqual(TEXT("control: Borrowed Step at one point: 38"),
			  RealRowsTotal(FName(TEXT("Shadow_basic_c_c0")), 1,
							UCataclysmGameplayAbility::MovementOnCooldownFervourCostStat), 38.0f, 0.001f);

	return true;
}

#endif // WITH_AUTOMATION_TESTS
