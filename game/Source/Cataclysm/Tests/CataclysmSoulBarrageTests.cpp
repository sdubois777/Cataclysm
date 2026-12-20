// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmPassiveTree.h"
#include "Data/CataclysmDataRows.h"
#include "Tests/CataclysmTestWorld.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Misc/ScopeExit.h"

/**
 * The Soul Collector tree's slice 7 (2026-12-20): the Final Vow's Soul Barrage, from the owner's answer 7 of 2026-12-19:
 * "spend 50% of your current Fervour to add an additional projectile per 10 Fervour spent". The coordinator's rulings:
 * projectile skills only, one projectile for each FULL 10 spent, a melee skill spends nothing.
 *
 * The spend is `UCataclysmSkillTemplate::SpendSoulBarrage`, taken in `CommitAndBegin` after the cost and Soul Fuel; the
 * projectiles it buys are added by `UCataclysmProjectileSkill::ExtraProjectilesWithRows`.
 *
 * THE REAL-ROW TEST PASSES once the slice's row is in the workbook and the DataTable assets are rebuilt.
 */

namespace CataclysmSoulBarrageTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	constexpr float Allowance = 0.01f;
	constexpr float Metre = 100.0f;

	/** A bare fighter with health, mana, the combat set, resistances and a Fervour bar of 150. */
	struct FFighter
	{
		FFighter(UWorld* World, const FVector& Where)
		{
			Actor = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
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
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		~FFighter()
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

		float Fervour() const
		{
			return AbilitySystem->GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute());
		}

		/** Soul Barrage's stat given by hand at `Percent`, as its row gives it; nought gives nothing. */
		void Wear(float Percent) const
		{
			TMap<FName, FCataclysmStatInputs> Lines;
			Lines.Add(FName(TEXT("attack_damage"))).Base = 100.0f;
			Lines.Add(FName(TEXT("spell_damage"))).Base = 100.0f;
			if (Percent > 0.0f)
			{
				FCataclysmStatModifier Flat;
				Flat.Bucket = ECataclysmStatBucket::Flat;
				Flat.Source = ECataclysmModifierSource::PassiveKeystone;
				Flat.Value = Percent;
				Lines.FindOrAdd(FName(UCataclysmSkillTemplate::SoulBarrageSpendPercentStat)).Modifiers.Add(Flat);
			}
			AbilitySystem->SetStatInputs(MoveTemp(Lines));
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** Grant a template into the special slot at level 100, its cell parsed as the game parses a row's. */
	template <typename T>
	T* Grant(const FFighter& Fighter, const TCHAR* ParamText)
	{
		const FGameplayAbilitySpecHandle Handle = Fighter.AbilitySystem->GiveAbilityInSlot(
			T::StaticClass(), ECataclysmAbilitySlot::Special, /*Level=*/100, Fighter.Actor);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Fighter.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Instance = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Instance)
		{
			Instance->SkillName = TEXT("A test skill");
			Instance->Params = UCataclysmSkillShapes::ParseParams(ParamText);
		}
		return Instance;
	}

	/** Activate a granted ability and report whether it started. */
	bool Press(UAbilitySystemComponent* System, UGameplayAbility* Ability)
	{
		return System && Ability
			&& System->TryActivateAbility(Ability->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
	}

	/** Whether a use of `Skill` carries the mark of a use that spent Fervour. */
	bool Marked(const UCataclysmSkillTemplate* Skill)
	{
		const FGameplayTag Mark = UCataclysmSkillTemplate::SpentFervourTag();
		return Skill && Mark.IsValid() && Skill->SkillTags.HasTagExact(Mark);
	}

	/** What one press of a projectile skill left behind, read while its fighter still stands. */
	struct FPressed
	{
		bool bPressed = false;
		float Spent = -1.0f;
		float Left = -1.0f;
		float SpentInAll = -1.0f;
		int32 OfOneUse = -1;
		int32 OfOneThrow = -1;
		bool bMarked = false;
	};

	/** A fighter `Across` metres along Y holding `Held`, wearing Soul Barrage at `Percent`, pressing this projectile skill. */
	FPressed PressProjectile(UWorld* World, float Across, float Held, float Percent, const TCHAR* ParamText)
	{
		FPressed Out;
		const FFighter Fighter(World, FVector(0.0f, Across * Metre, 0.0f));
		Fighter.Wear(Percent);
		Fighter.Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), Held);
		UCataclysmProjectileSkill* Skill = Grant<UCataclysmProjectileSkill>(Fighter, ParamText);
		if (!Skill)
		{
			return Out;
		}
		Out.bPressed = Press(Fighter.AbilitySystem, Skill);
		Out.Spent = Skill->SoulBarrageSpentThisUse;
		Out.Left = Fighter.Fervour();
		Out.SpentInAll = Skill->FervourSpentByThisUse;
		Out.OfOneUse = Skill->ProjectilesOfOneUse();
		Out.OfOneThrow = Skill->ProjectilesOfOneThrow();
		Out.bMarked = Marked(Skill);
		return Out;
	}

	const TCHAR* const OneThrow = TEXT("Range=12; Radius=1; Speed=2400");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoulBarrageSpendsHalfForProjectilesTest,
	"Cataclysm.SoulBarrage.AProjectileSkillSpendsHalfTheFervourHeldAndFiresOneMoreForEachWholeTen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Soul Barrage at 50 on a projectile skill that throws once:
 *
 * - holding 35, a use spends 17.5, keeps 17.5, and fires 2 (one more for the one whole ten); the use spent 17.5 in all
 *   and is marked as a use that spent Fervour;
 * - holding 40, it spends 20 and fires 3;
 * - holding 15, it spends 7.5, the whole half, and fires 1: under a whole ten buys nothing (the owner's sentence states
 *   no exception to the 50%);
 * - THE CONTROL: without the row, holding 35, nothing is spent and it fires 1.
 */
bool FCataclysmSoulBarrageSpendsHalfForProjectilesTest::RunTest(const FString&)
{
	using namespace CataclysmSoulBarrageTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FPressed ThirtyFive = PressProjectile(World, 0.0f, 35.0f, 50.0f, OneThrow);
	if (!TestTrue(TEXT("set-up: a projectile skill holding 35 was pressed"), ThirtyFive.bPressed))
	{
		return false;
	}
	TestEqual(TEXT("holding 35, Soul Barrage spent 17.5"), ThirtyFive.Spent, 17.5f, Allowance);
	TestEqual(TEXT("and 17.5 are left"), ThirtyFive.Left, 17.5f, Allowance);
	TestEqual(TEXT("one whole ten: the use fires 2"), ThirtyFive.OfOneUse, 2);
	TestEqual(TEXT("the use spent 17.5 in all"), ThirtyFive.SpentInAll, 17.5f, Allowance);
	TestTrue(TEXT("and is marked as a use that spent Fervour"), ThirtyFive.bMarked);

	const FPressed Forty = PressProjectile(World, 20.0f, 40.0f, 50.0f, OneThrow);
	if (TestTrue(TEXT("set-up: holding 40, pressed"), Forty.bPressed))
	{
		TestEqual(TEXT("holding 40, it spent 20"), Forty.Spent, 20.0f, Allowance);
		TestEqual(TEXT("two whole tens: the use fires 3"), Forty.OfOneUse, 3);
	}

	const FPressed Fifteen = PressProjectile(World, 40.0f, 15.0f, 50.0f, OneThrow);
	if (TestTrue(TEXT("set-up: holding 15, pressed"), Fifteen.bPressed))
	{
		TestEqual(TEXT("holding 15, it spent the whole half, 7.5"), Fifteen.Spent, 7.5f, Allowance);
		TestEqual(TEXT("which is no whole ten: the use fires 1"), Fifteen.OfOneUse, 1);
	}

	const FPressed Without = PressProjectile(World, 60.0f, 35.0f, 0.0f, OneThrow);
	if (TestTrue(TEXT("set-up: without the row, pressed"), Without.bPressed))
	{
		TestEqual(TEXT("control: without the row nothing is spent"), Without.Spent, 0.0f, Allowance);
		TestEqual(TEXT("and 35 are kept"), Without.Left, 35.0f, Allowance);
		TestEqual(TEXT("and the use fires 1"), Without.OfOneUse, 1);
		TestFalse(TEXT("and is not marked"), Without.bMarked);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoulBarrageOnlyProjectilesTest,
	"Cataclysm.SoulBarrage.AMeleeSkillAndAProjectileSkillWithNoSpeedSpendNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Soul Barrage at 50, holding 35:
 *
 * - a strike (melee) skill spends nothing and keeps 35: "a melee skill spends nothing";
 * - a projectile skill that states no speed, as Grasping Dead does, spends nothing: no added projectile can reach it;
 * - THE CONTROL, the same fighter set-up on a projectile skill with a speed, spends 17.5 (also in the test above).
 */
bool FCataclysmSoulBarrageOnlyProjectilesTest::RunTest(const FString&)
{
	using namespace CataclysmSoulBarrageTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	{
		const FFighter Fighter(World, FVector::ZeroVector);
		Fighter.Wear(50.0f);
		Fighter.Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 35.0f);
		UCataclysmStrikeSkill* Strike = Grant<UCataclysmStrikeSkill>(Fighter, TEXT("Radius=2; Angle=360"));
		if (TestTrue(TEXT("set-up: a strike holding 35 was pressed"), Press(Fighter.AbilitySystem, Strike)))
		{
			TestEqual(TEXT("a melee skill spends nothing"), Strike->SoulBarrageSpentThisUse, 0.0f, Allowance);
			TestEqual(TEXT("and keeps 35"), Fighter.Fervour(), 35.0f, Allowance);
		}
	}

	const FPressed NoSpeed = PressProjectile(World, 20.0f, 35.0f, 50.0f, TEXT("Range=14; Radius=5; Pierce=0; Speed=0"));
	if (TestTrue(TEXT("set-up: a projectile skill with no speed was pressed"), NoSpeed.bPressed))
	{
		TestEqual(TEXT("a projectile skill with no speed spends nothing"), NoSpeed.Spent, 0.0f, Allowance);
		TestEqual(TEXT("and keeps 35"), NoSpeed.Left, 35.0f, Allowance);
	}

	const FPressed WithSpeed = PressProjectile(World, 40.0f, 35.0f, 50.0f, OneThrow);
	if (TestTrue(TEXT("set-up: a projectile skill with a speed was pressed"), WithSpeed.bPressed))
	{
		TestEqual(TEXT("control: one with a speed spends 17.5"), WithSpeed.Spent, 17.5f, Allowance);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoulBarrageRackTest,
	"Cataclysm.SoulBarrage.ARackSpendsOnceAndEveryThrowCarriesTheProjectiles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Soul Barrage at 50 on a rack shaped as Restless Spirits (6 throws over 2 seconds), holding 40: the use spends 20 once,
 * and each throw puts 3 in the air (one plus two whole tens), as each throw carries a row's added projectiles (issue
 * #3098). A rack's use counts 1 itself, its throws being what fan.
 */
bool FCataclysmSoulBarrageRackTest::RunTest(const FString&)
{
	using namespace CataclysmSoulBarrageTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FPressed Rack = PressProjectile(World, 0.0f, 40.0f, 50.0f,
										  TEXT("Range=12; Radius=1; Speed=1800; Count=6; Duration=2; Interval=0.33; "
											   "TargetMode=Nearest"));
	if (!TestTrue(TEXT("set-up: a rack holding 40 was pressed"), Rack.bPressed))
	{
		return false;
	}
	TestEqual(TEXT("the rack spent 20 once"), Rack.Spent, 20.0f, Allowance);
	TestEqual(TEXT("and 20 are left"), Rack.Left, 20.0f, Allowance);
	TestEqual(TEXT("each throw puts 3 in the air"), Rack.OfOneThrow, 3);
	TestEqual(TEXT("control: the rack's use itself counts 1"), Rack.OfOneUse, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoulBarrageRealRowTest,
	"Cataclysm.SoulBarrage.TheRealRowSpendsHalfAndNoLongerAddsByFervourHeld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Final Vow's third option, by the generated table: one row, `projectile_skill_fervour_spend_percent` 50. THE
 * CONTROL: no `projectile_count` row is left on the option, which gave a projectile for every 10 Fervour held.
 */
bool FCataclysmSoulBarrageRealRowTest::RunTest(const FString&)
{
	float Percent = 0.0f;
	int32 SpendRows = 0;
	int32 CountRows = 0;
	for (const FCataclysmPassiveEffectRow* Row : UCataclysmPassiveTree::EffectsFor(
			 UCataclysmPassiveTree::LoadEffectTable(), FName(TEXT("SoulCollector_capstone_200"))))
	{
		if (!Row || Row->Option != 3)
		{
			continue;
		}
		if (Row->Stat == UCataclysmSkillTemplate::SoulBarrageSpendPercentStat)
		{
			Percent += Row->ValuePerPoint;
			++SpendRows;
		}
		if (Row->Stat == TEXT("projectile_count"))
		{
			++CountRows;
		}
	}
	TestEqual(TEXT("Soul Barrage spends 50%"), Percent, 50.0f, CataclysmSoulBarrageTest::Allowance);
	TestEqual(TEXT("in one row"), SpendRows, 1);
	TestEqual(TEXT("control: no projectile row by Fervour held is left"), CountRows, 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
