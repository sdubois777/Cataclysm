// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmBuriedWeapon.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmSkillBar.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * AN AILMENT A SKILL'S OWN SENTENCE LAYS HAS 100% CHANCE, AND THE CHARACTER'S OWN CHANCE IS ADDED
 * (`UCataclysmAilments::LayStated`). The owner, 2026-12-03: "This way the players own bleed chance counts towards it as
 * well and it scales appropriately with the magnitude and such"; and of Shard Rain, from play, 2026-12-28: "treating each
 * projectiles as 100% chance to apply void shard, and then increasing the magnitude based on the other void shard chance
 * affixes I have on my gear". 100% and 45% from gear lay it at 1.45 times its strength; 30% and 45% are one chance of 75%.
 *
 * THE CHARACTER'S OWN ROLL IS PINNED TO LAND THROUGHOUT (`Cataclysm.AilmentRoll` at 0), so an ailment that was rolled
 * apart from the skill's own would show where nothing may be laid.
 *
 * A trap's is `Cataclysm.WarSkills.ATrapsStatedBleedTakesItsOwnersBleedChance`, a gadget's
 * `Cataclysm.SkillGadgets.AGadgetsBurnTakesThePlayersBurnChance`.
 */
namespace CataclysmStatedAilmentTest
{
	constexpr float StatedMetre = 100.0f;
	constexpr float StatedPool = 1000000.0f;

	/** A body an overlap finds, with mana to cast and a weapon's damage of 100. */
	struct FStatedBody
	{
		FStatedBody(UWorld* World, const FVector& Where)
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

			System = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			System->RegisterComponent();
			System->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			System->InitAbilityActorInfo(Actor, Actor);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), StatedPool);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), StatedPool);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		/** The whole stat line: this much of this ailment's chance, as gear gives it, asked by every skill. */
		void HasChance(const TCHAR* Ailment, float Percent) const
		{
			const FCataclysmAilmentKind* const Kind = UCataclysmAilments::KindNamed(Ailment);
			check(Kind);
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::GearAffix;
			Row.Value = Percent;
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Kind->Stat));
			Line.Base = 0.0f;
			Line.Modifiers = {Row};
			System->SetStatInputs(MoveTemp(Inputs));
		}

		/** The 50 Fervour one Ultimate costs, and none left over. A body begins with none, and a use it cannot pay for is refused. */
		void HoldsWhatAnUltimateCosts() const
		{
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 50.0f);
		}

		template <typename T>
		T* Learns(ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* TagCell) const
		{
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			T* Made = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Made)
			{
				Made->SkillName = TEXT("Stated Ailment Skill");
				Made->Params = UCataclysmSkillShapes::ParseParams(Cell);
				Made->SkillTags = UCataclysmSkillShapes::TagsFromCell(TagCell);
				Made->DamagePercentOverride = 100.0f;
			}
			return Made;
		}

		bool Uses(const UCataclysmSkillTemplate* Skill) const
		{
			return Skill && System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** What the running ailment does a second on `Carrier`: damage, or for a Void Splinter its share of health. Or nought. */
	float StatedASecond(AActor* Carrier, const TCHAR* Ailment)
	{
		const FCataclysmAilmentKind* const Kind = UCataclysmAilments::KindNamed(Ailment);
		UCataclysmSkillEffects::FRunningAilment Running;
		return Kind && UCataclysmSkillEffects::RunningAilmentOn(Carrier,
				   FGameplayTag::RequestGameplayTag(FName(Kind->TagName), /*ErrorIfNotFound=*/false), Running)
			? Running.DamagePerSecond : 0.0f;
	}

	/** Pins a skill's own chance roll, and unpins it after. */
	struct FStatedRoll
	{
		explicit FStatedRoll(float Roll)
			: Variable(IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.SkillAilmentRoll")))
		{
			check(Variable);
			Variable->Set(Roll, ECVF_SetByConsole);
		}
		~FStatedRoll() { Variable->Set(-1.0f, ECVF_SetByConsole); }
		IConsoleVariable* Variable = nullptr;
	};

	/** A rack's throws that are still to come, then every shot in the air until it has finished. */
	void ThrowAndFlyAll(UWorld* World, UCataclysmProjectileSkill* Skill, int32 Throws)
	{
		for (int32 Throw = Skill->ThrowsMade; Throw > 0 && Throw < Throws; ++Throw)
		{
			Skill->ThrowOne();
		}
		bool bFlying = true;
		for (int32 Step = 0; bFlying && Step < 600; ++Step)
		{
			bFlying = false;
			for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
			{
				if (!It->bFinished)
				{
					It->Step(1.0f / 60.0f);
					bFlying = true;
				}
			}
		}
	}

	const TCHAR* const StatedWarTags = TEXT("Item.Weapon.Axe, Element.War, Type.Strike, Type.Melee, Slot.Heavy");

	/** SHARD RAIN AS `game/Data/WeaponSkills.csv` HOLDS IT for `Void_Staff_Special`. */
	const TCHAR* const ShardRainCell = TEXT("Range=12; Radius=1; Speed=1800; Count=8; Duration=2; Interval=0.25; "
											"TargetMode=Nearest; Ailment=VoidSplinter");
	const TCHAR* const ShardRainTags = TEXT("Item.Weapon.Staff, Element.Void, Type.Spell, Type.Projectile, Type.Ranged, "
											"Keyword.DoT.VoidSplinter, Slot.Special");
}

#define CATACLYSM_STATED_AILMENT_TEST(Class, Name)                                                                          \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool Class::RunTest(const FString&)

/** Eight shards on one enemy, with 45% Void Splinter chance from gear and with none: 1.45% and 1% of its health a second. */
CATACLYSM_STATED_AILMENT_TEST(FCataclysmStatedShardRainTest,
	"Cataclysm.StatedAilment.EightShardsOfShardRainWith45ChanceFromGearLayASplinterOf145PercentASecond")
{
	using namespace CataclysmStatedAilmentTest;
	for (const float Own : {0.0f, 45.0f})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
		const CataclysmTestWorld::FScopedAilmentRoll OwnChanceLands(0.0f);
		const FStatedBody User(World, FVector::ZeroVector);
		const FStatedBody Enemy(World, FVector(3.0f * StatedMetre, 0.0f, 0.0f));
		User.HasChance(TEXT("Void Splinter"), Own);
		UCataclysmProjectileSkill* Rain =
			User.Learns<UCataclysmProjectileSkill>(ECataclysmAbilitySlot::Special, ShardRainCell, ShardRainTags);
		if (!TestTrue(TEXT("set-up: Shard Rain is used"), User.Uses(Rain)))
		{
			return false;
		}
		ThrowAndFlyAll(World, Rain, 8);
		TestEqual(TEXT("set-up: it threw eight"), Rain->ThrowsMade, 8);
		TestEqual(*FString::Printf(TEXT("with %.0f%% from gear, the share of its health the splinter takes a second"), Own),
				  StatedASecond(Enemy.Actor, TEXT("Void Splinter")), 0.01f * (1.0f + Own / 100.0f), 0.00001f);
	}
	return true;
}

/**
 * Cleaving Blow's 30% and the axe's 45% are one chance of 75%: a roll of 74 lays the bleed, at the strength of a certain
 * one, and a roll of 76 lays none, although the character's own 45% would land if it were rolled apart.
 */
CATACLYSM_STATED_AILMENT_TEST(FCataclysmStatedOneRollTest,
	"Cataclysm.StatedAilment.AStatedChanceBelow100AndTheCharactersOwnAreOneRoll")
{
	using namespace CataclysmStatedAilmentTest;
	const auto BleedOf = [this](const TCHAR* Cell, float Own, float Roll) -> float
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
		const CataclysmTestWorld::FScopedAilmentRoll OwnChanceLands(0.0f);
		const FStatedRoll Pinned(Roll);
		const FStatedBody User(World, FVector::ZeroVector);
		const FStatedBody Enemy(World, FVector(1.5f * StatedMetre, 0.0f, 0.0f));
		User.HasChance(TEXT("Bleed"), Own);
		const UCataclysmStrikeSkill* Blow = User.Learns<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, Cell, StatedWarTags);
		TestTrue(TEXT("set-up: the blow is struck"), User.Uses(Blow));
		TestTrue(TEXT("set-up: and lands"),
				 Enemy.System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) < StatedPool);
		return StatedASecond(Enemy.Actor, TEXT("Bleed"));
	};
	const TCHAR* const Certain = TEXT("Radius=2.5; Angle=60; MaxTargets=1; Ailment=Bleed");
	const TCHAR* const Cleaving = TEXT("Radius=2.5; Angle=60; MaxTargets=1; Ailment=Bleed; AilmentChance=30");
	const TCHAR* const Twice = TEXT("Radius=2.5; Angle=60; MaxTargets=1; Ailment=Bleed; AilmentMagnitude=2");

	const float One = BleedOf(Certain, 0.0f, 99.0f);
	if (!TestTrue(TEXT("control: a stated bleed with nothing from gear is laid"), One > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("100% and 45% from gear: 1.45 times that"), BleedOf(Certain, 45.0f, 99.0f), 1.45f * One, 0.001f * One);
	TestEqual(TEXT("30% and 45%: a roll of 74 lays it, at its plain strength"), BleedOf(Cleaving, 45.0f, 74.0f), One, 0.001f * One);
	TestEqual(TEXT("AND A ROLL OF 76 LAYS NONE: the 45% is not rolled apart"), BleedOf(Cleaving, 45.0f, 76.0f), 0.0f);
	TestEqual(TEXT("30% and 100%: 1.3 times"), BleedOf(Cleaving, 100.0f, 99.0f), 1.3f * One, 0.001f * One);
	TestEqual(TEXT("a row that states twice the strength, and 45%: 2.45 times"), BleedOf(Twice, 45.0f, 99.0f), 2.45f * One,
			  0.001f * One);
	return true;
}

/** A blow whose skill lays a bleed still rolls the character's other chances: 40% poison with the roll landing poisons. */
CATACLYSM_STATED_AILMENT_TEST(FCataclysmStatedLeavesTheOthersTest,
	"Cataclysm.StatedAilment.TheCharactersChanceOfAnotherAilmentIsRolledAsBefore")
{
	using namespace CataclysmStatedAilmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const CataclysmTestWorld::FScopedAilmentRoll OwnChanceLands(0.0f);
	const FStatedBody User(World, FVector::ZeroVector);
	const FStatedBody Enemy(World, FVector(1.5f * StatedMetre, 0.0f, 0.0f));
	User.HasChance(TEXT("Poison"), 40.0f);
	const UCataclysmStrikeSkill* Blow = User.Learns<UCataclysmStrikeSkill>(
		ECataclysmAbilitySlot::Heavy, TEXT("Radius=2.5; Angle=60; Ailment=Bleed"), StatedWarTags);
	TestTrue(TEXT("set-up: the blow is struck"), User.Uses(Blow));
	TestTrue(TEXT("the skill's bleed is laid"), StatedASecond(Enemy.Actor, TEXT("Bleed")) > 0.0f);
	TestTrue(TEXT("and the character's own poison"), StatedASecond(Enemy.Actor, TEXT("Poison")) > 0.0f);
	return true;
}

/** `Burn=1` is a stated ailment too: 45% burn chance burns 1.45 times as hard. */
CATACLYSM_STATED_AILMENT_TEST(FCataclysmStatedBurnTest, "Cataclysm.StatedAilment.ASkillsBurnTakesTheCharactersBurnChance")
{
	using namespace CataclysmStatedAilmentTest;
	const auto BurnOf = [this](float Own) -> float
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
		const CataclysmTestWorld::FScopedAilmentRoll OwnChanceLands(0.0f);
		const FStatedBody User(World, FVector::ZeroVector);
		const FStatedBody Enemy(World, FVector(1.5f * StatedMetre, 0.0f, 0.0f));
		User.HasChance(TEXT("Burn"), Own);
		const UCataclysmStrikeSkill* Lash = User.Learns<UCataclysmStrikeSkill>(
			ECataclysmAbilitySlot::Heavy, TEXT("Radius=5; Angle=45; Burn=1"),
			TEXT("Item.Weapon.Whip, Element.Demonic, Type.Strike, Type.Melee, Keyword.DoT.Burn, Slot.Heavy"));
		TestTrue(TEXT("set-up: the lash is used"), User.Uses(Lash));
		return StatedASecond(Enemy.Actor, TEXT("Burn"));
	};
	const float One = BurnOf(0.0f);
	if (!TestTrue(TEXT("control: it burns"), One > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("with 45% from gear, 1.45 times"), BurnOf(45.0f), 1.45f * One, 0.001f * One);
	return true;
}

/**
 * A buff that lays an ailment with every blow, 50% as Unchained Fury states it, and 10% from gear: 60 for a blow that
 * lays none itself, and one roll of 90 with a blow that states 30.
 */
CATACLYSM_STATED_AILMENT_TEST(FCataclysmStatedEveryBlowTest,
	"Cataclysm.StatedAilment.ABuffsEveryBlowTheBlowsOwnAndTheCharactersAreOneRoll")
{
	using namespace CataclysmStatedAilmentTest;
	const auto Bleeds = [this](const TCHAR* Cell, float Roll) -> bool
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
		const CataclysmTestWorld::FScopedAilmentRoll OwnChanceLands(0.0f);
		const FStatedRoll Pinned(Roll);
		const FStatedBody User(World, FVector::ZeroVector);
		const FStatedBody Enemy(World, FVector(1.5f * StatedMetre, 0.0f, 0.0f));
		User.HasChance(TEXT("Bleed"), 10.0f);
		User.HoldsWhatAnUltimateCosts();
		const UCataclysmSelfBuffSkill* Fury = User.Learns<UCataclysmSelfBuffSkill>(ECataclysmAbilitySlot::Ultimate,
			TEXT("Duration=6; EveryBlow=1; Ailment=Bleed; AilmentChance=50"),
			TEXT("Item.Weapon.Fist, Element.War, Type.Buff, Slot.Ultimate"));
		const UCataclysmStrikeSkill* Punch = User.Learns<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, Cell, StatedWarTags);
		TestTrue(TEXT("set-up: the buff runs"), User.Uses(Fury) && Fury->IsActive());
		TestTrue(TEXT("set-up: the punch is struck"), User.Uses(Punch));
		return StatedASecond(Enemy.Actor, TEXT("Bleed")) > 0.0f;
	};
	const TCHAR* const Plain = TEXT("Radius=2.5; Angle=60");
	const TCHAR* const Bleeding = TEXT("Radius=2.5; Angle=60; Ailment=Bleed; AilmentChance=30");
	TestTrue(TEXT("a plain punch, 50 and 10: a roll of 59 lays it"), Bleeds(Plain, 59.0f));
	TestFalse(TEXT("and one of 61 does not"), Bleeds(Plain, 61.0f));
	TestTrue(TEXT("a punch of 30 as well: a roll of 89 lays it"), Bleeds(Bleeding, 89.0f));
	TestFalse(TEXT("and one of 91 does not"), Bleeds(Bleeding, 91.0f));
	return true;
}

/**
 * AND WITH A BLOW WHOSE SKILL IS GONE: a buried weapon that states a Bleed tears free of its dead host and strikes the next.
 * 100, the buff's 50 and 45 from gear are one Bleed of 1.95 times. Laid apart, the stronger of two stayed: 1.45.
 */
CATACLYSM_STATED_AILMENT_TEST(FCataclysmStatedBuriedWeaponTest,
	"Cataclysm.StatedAilment.ABuriedWeaponsBleedTakesTheBuffsChanceIntoItsSum")
{
	using namespace CataclysmStatedAilmentTest;
	const auto LeapBleeds = [this](bool bBuff, float Own) -> float
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
		const CataclysmTestWorld::FScopedAilmentRoll OwnChanceLands(0.0f);
		const FStatedRoll Lands(0.0f);
		const FStatedBody User(World, FVector::ZeroVector);
		const FStatedBody Host(World, FVector(5.0f * StatedMetre, 0.0f, 0.0f));
		const FStatedBody Next(World, FVector(5.0f * StatedMetre, 3.0f * StatedMetre, 0.0f));
		User.HasChance(TEXT("Bleed"), Own);
		if (bBuff)
		{
			User.HoldsWhatAnUltimateCosts();
			const UCataclysmSelfBuffSkill* Fury = User.Learns<UCataclysmSelfBuffSkill>(ECataclysmAbilitySlot::Ultimate,
				TEXT("Duration=6; EveryBlow=1; Ailment=Bleed; AilmentChance=50"),
				TEXT("Item.Weapon.Fist, Element.War, Type.Buff, Slot.Ultimate"));
			TestTrue(TEXT("set-up: the buff runs"), User.Uses(Fury) && Fury->IsActive());
		}
		UCataclysmBuriedWeapon* Buried = UCataclysmBuriedWeapon::BuryIn(Host.Actor, User.Actor, 4.0f * StatedMetre,
			/*DamagePercent=*/100.0f, UCataclysmSkillShapes::TagsFromCell(StatedWarTags), /*bBurns=*/false);
		if (!TestNotNull(TEXT("set-up: the weapon is in its host"), Buried))
		{
			return 0.0f;
		}
		Buried->StatedAilment = TEXT("Bleed");
		Host.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
		TestTrue(TEXT("set-up: the host died"), UCataclysmSkillEffects::MarkDead(Host.Actor));
		return StatedASecond(Next.Actor, TEXT("Bleed"));
	};
	const float One = LeapBleeds(false, 0.0f);
	if (!TestTrue(TEXT("control: the leap lays its bleed"), One > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("with the buff and 45% from gear, 1.95 times"), LeapBleeds(true, 45.0f), 1.95f * One, 0.001f * One);
	return true;
}

/** The ground a strike leaves, with the ailment its row states (`GroundAilment`), takes the chance its owner had. */
CATACLYSM_STATED_AILMENT_TEST(FCataclysmStatedGroundTest, "Cataclysm.StatedAilment.TheGroundASkillLeavesTakesTheCharactersChance")
{
	using namespace CataclysmStatedAilmentTest;
	const auto GroundsBleed = [this](float Own) -> float
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
		const CataclysmTestWorld::FScopedAilmentRoll OwnChanceLands(0.0f);
		const FStatedBody User(World, FVector::ZeroVector);
		const FStatedBody Enemy(World, FVector(1.5f * StatedMetre, 0.0f, 0.0f));
		User.HasChance(TEXT("Bleed"), Own);
		const UCataclysmStrikeSkill* Blow = User.Learns<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy,
			TEXT("Radius=2.5; Angle=60; GroundRadius=3; GroundDuration=5; GroundPercent=20; GroundAilment=Bleed"), StatedWarTags);
		TestTrue(TEXT("set-up: the blow is struck"), User.Uses(Blow));
		// THE BLOW ITSELF LAYS THE CHARACTER'S OWN, so the enemy that is measured walks in afterwards.
		const FStatedBody Later(World, FVector(1.5f * StatedMetre, 0.5f * StatedMetre, 0.0f));
		int32 Zones = 0;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			++Zones;
			It->Sweep();
		}
		TestEqual(TEXT("set-up: it left one patch of ground"), Zones, 1);
		return StatedASecond(Later.Actor, TEXT("Bleed"));
	};
	const float One = GroundsBleed(0.0f);
	if (!TestTrue(TEXT("control: the ground lays its bleed"), One > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("with 45% from gear, 1.45 times"), GroundsBleed(45.0f), 1.45f * One, 0.001f * One);
	return true;
}

/** The line a skill's pop-up shows: the chance in all, and the strength where it is not 1. */
CATACLYSM_STATED_AILMENT_TEST(FCataclysmStatedTooltipTest, "Cataclysm.StatedAilment.ASkillsPopUpSaysTheChanceAndTheStrength")
{
	using namespace CataclysmStatedAilmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FStatedBody User(World, FVector::ZeroVector);
	const UCataclysmProjectileSkill* Rain =
		User.Learns<UCataclysmProjectileSkill>(ECataclysmAbilitySlot::Special, ShardRainCell, ShardRainTags);
	const UCataclysmStrikeSkill* Cleaving = User.Learns<UCataclysmStrikeSkill>(
		ECataclysmAbilitySlot::Heavy, TEXT("Radius=2.5; Angle=60; Ailment=Bleed; AilmentChance=30"), StatedWarTags);
	const UCataclysmStrikeSkill* Plain =
		User.Learns<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Support, TEXT("Radius=2.5; Angle=60"), StatedWarTags);
	if (!TestTrue(TEXT("set-up: three skills"), Rain && Cleaving && Plain))
	{
		return false;
	}
	const auto Line = [&User](const UCataclysmSkillTemplate* Skill) { return UCataclysmSkillBar::AilmentLineFor(*Skill, User.System); };
	TestEqual(TEXT("nothing from gear"), Line(Rain), FString(TEXT("Void Splinter: 100% chance")));
	User.HasChance(TEXT("Void Splinter"), 45.0f);
	TestEqual(TEXT("45% from gear"), Line(Rain), FString(TEXT("Void Splinter: 145% chance, 1.45x strength")));
	User.HasChance(TEXT("Bleed"), 45.0f);
	TestEqual(TEXT("30% stated and 45%"), Line(Cleaving), FString(TEXT("Bleed: 75% chance")));
	TestTrue(TEXT("a skill that lays none says nothing"), Line(Plain).IsEmpty());
	return true;
}

#undef CATACLYSM_STATED_AILMENT_TEST

#endif // WITH_AUTOMATION_TESTS
