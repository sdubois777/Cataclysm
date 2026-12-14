// Copyright Stephen Dubois. All Rights Reserved.

/**
 * ATTACK SPEED MAKES A REPEATING SKILL HIT MORE OFTEN IN THE SAME LENGTH OF TIME. Ruled by the owner on 2026-12-13
 * ("More hits, same length"), with the coordinating session's rulings of 2026-12-13 and 2026-12-14 on the baseline and
 * on what does not scale (docs/DECISIONS.md).
 *
 * THE FIRST TEST WAS WRITTEN BEFORE ANY OF THAT, to pin what Butcher's Bill does today for a character with an axe
 * pair and nothing else, read from the generated table: an axe every 0.2664 seconds, thirty of them, a rack that runs
 * for 8 seconds. The rule changes how those figures are reached and the row is re-stated so they do not move.
 */

#include "Misc/AutomationTest.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Components/SphereComponent.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

namespace CataclysmAttackSpeedIntervalTest
{
	/** An axe's attack speed, `ItemBases.csv`'s `Weapon_Axe` row. A pair of axes averages to the same. */
	constexpr float AxeRate = 1.25f;

	/**
	 * A body an overlap finds, with mana, and an attack speed stat line whose base is `Base` and whose rows are
	 * `Rows`, as `UCataclysmEquipmentComponent::StatBasesFromWeapons` and the refresh record a player's. The attribute
	 * is set to the base, as an unbuffed refresh leaves it.
	 */
	struct FBody
	{
		FBody(UWorld* World, const FVector& Where, float Base, const TArray<FCataclysmStatModifier>& Rows = {})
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
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), Base);

			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Speed = Inputs.FindOrAdd(FName(TEXT("attack_speed")));
			Speed.Base = Base;
			Speed.Modifiers = Rows;
			AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		~FBody()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		/** The generated table's row, granted on the Special slot so that no fervour is needed to use it. */
		UCataclysmProjectileSkill* GrantRack(FName RowName, const FCataclysmWeaponSkillRow& Row) const
		{
			const FGameplayAbilitySpecHandle Handle = AbilitySystem->GiveAbilityInSlot(
				UCataclysmProjectileSkill::StaticClass(), ECataclysmAbilitySlot::Special, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmProjectileSkill* Granted =
				Spec ? Cast<UCataclysmProjectileSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Granted)
			{
				Granted->SkillName = Row.SkillName;
				Granted->SkillRow = RowName;
				Granted->Params = UCataclysmSkillShapes::ParseParams(Row.ShapeParams);
				Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Row.Tags);
				Granted->DamagePercentOverride = 100.0f;
			}
			return Granted;
		}

		bool Use(UCataclysmProjectileSkill* Skill) const
		{
			return Skill && AbilitySystem->TryActivateAbility(
				Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmButchersBillUnbuffedTest,
	"Cataclysm.AttackSpeedInterval.ButchersBillWithAnAxePairAndNoAttackSpeedThrowsThirtyAxesInEightSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Butcher's Bill from the generated table, used by a character with an axe pair (1.25 swings a second) and no attack
 * speed row, with an enemy 4 m away. Its first axe goes at the press; the rack's interval, its count and the time its
 * ceiling gives it are read at once, in a world that never ticks.
 *
 * TODAY'S FIGURES, WRITTEN BEFORE THE RULE CHANGED THEM: the row's 0.333 s divided by the absolute rate, 1.25, is
 * 0.2664 s; the ceiling, `Duration × Interval ÷ the row's Interval`, is 10 × 0.2664 ÷ 0.333 = 8 s; and the count is
 * the row's thirty. Under the ratio baseline the row is re-stated to `Interval=0.2664; Duration=8; Count=30`, so the
 * same character gets the same three figures and this test does not move.
 */
bool FCataclysmButchersBillUnbuffedTest::RunTest(const FString&)
{
	using namespace CataclysmAttackSpeedIntervalTest;

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	const FCataclysmWeaponSkillRow* Row =
		Skills ? Skills->FindRow<FCataclysmWeaponSkillRow>(FName(TEXT("Demonic_Axe_Ultimate")), TEXT("AttackSpeedInterval"), false)
			   : nullptr;
	if (!TestNotNull(TEXT("Butcher's Bill's row in the generated table"), Row))
	{
		return false;
	}

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FBody User(World, FVector::ZeroVector, AxeRate);
	FBody Enemy(World, FVector(400.0f, 0.0f, 0.0f), AxeRate);
	UCataclysmProjectileSkill* Rack = User.GrantRack(FName(TEXT("Demonic_Axe_Ultimate")), *Row);
	if (!TestNotNull(TEXT("Butcher's Bill is granted"), Rack) || !TestTrue(TEXT("and is a rack"), Rack->ThrowsRepeatedly()))
	{
		return false;
	}
	if (!TestTrue(TEXT("Butcher's Bill is used"), User.Use(Rack)))
	{
		return false;
	}

	TestEqual(TEXT("an axe every 0.2664 seconds"), Rack->SecondsBetweenThrows(), 0.2664f, 0.0005f);
	TestEqual(TEXT("thirty axes in the rack"), Rack->ThrowsInThisRack(), 30);
	TestEqual(TEXT("and a rack that runs for 8 seconds"), Rack->SecondsLeftOnTheRack(), 8.0f, 0.01f);
	TestEqual(TEXT("the first axe went at the press"), Rack->ThrowsMade, 1);
	return true;
}
