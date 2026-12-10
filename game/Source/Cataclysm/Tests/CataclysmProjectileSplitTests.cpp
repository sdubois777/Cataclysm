// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Templates/UniquePtr.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Skirmish splits on its first hit: WAR-SW-S-7, ruled 2026-12-09, "Your Skirmish splits on its first hit into 2-3
 * swords that fly on in a 40 degree spread". `projectile_split_count`, asked with Skirmish's own tags, gives the swords
 * (`UCataclysmProjectileSkill::FireTheSplit`, `ACataclysmProjectile::BeginsAsASplitOf`).
 *
 * EVERY CASE HAS A WORLD OF ITS OWN, a user at the origin facing along +X, and enemies placed by metres and degrees. A
 * skill used with no player controller is aimed its whole range along its user's facing. Skirmish is its cell and tag
 * cell verbatim from the Weapon Skills sheet, so a row scoped to `Item.Weapon.Sword, Element.War, Slot.Special` reaches
 * it as the workbook's row will. Every projectile the user fired is stepped a sixtieth of a second at a time until all
 * have finished; nothing waits on a tick. NO BLOW CRITS: the roll is pinned after each world is made.
 *
 * THE LAYOUT. Enemy A stands 6 m along the aim. Skirmish stops on A (it does not pierce) at about 5.3 m, where its
 * body touches A's. A sword leaving there at 20 degrees passes within about 0.3 m of a point 5 m past A at 20 degrees,
 * and a contact needs 0.74 m (the shot's 0.4 m body and the enemy's 0.34 m sphere), so an enemy there is struck. An
 * enemy 5 m past A at nought degrees is 1.9 m off either 20 degree sword, so only a sword flying straight on strikes it.
 */
namespace CataclysmProjectileSplitTest
{
	constexpr float Metre = 100.0f;
	constexpr float Pool = 100000.0f;

	/** Skirmish's cell and tags, verbatim from the Weapon Skills sheet. */
	constexpr const TCHAR* SkirmishCell =
		TEXT("Range=14; Radius=0.5; Speed=2400; Ailment=Bleed; Effect=Cripple; EffectMagnitude=30; EffectDuration=4");
	constexpr const TCHAR* SkirmishTags = TEXT(
		"Item.Weapon.Sword, Element.War, Type.Projectile, Keyword.DoT.Bleed, Keyword.CC, Type.Ranged, Slot.Special");

	/** The tag cell a "Your Skirmish" row is scoped by. */
	constexpr const TCHAR* SkirmishRowTags = TEXT("Item.Weapon.Sword, Element.War, Slot.Special");

	/** The same cell with the heavy slot in place of the special one: a row for another of the sword's skills. */
	constexpr const TCHAR* HeavySwordRowTags = TEXT("Item.Weapon.Sword, Element.War, Slot.Heavy");

	/** Where A stands, along the aim. */
	constexpr float AMetres = 6.0f;

	/** One flat stat line of a row, scoped by a tag cell. */
	struct FLine
	{
		const TCHAR* Stat;
		float Value;
		const TCHAR* Tags = SkirmishRowTags;
	};

	/** A character an overlap finds, standing where it was spawned, with health, mana and 100 attack damage. */
	struct FSplitBody
	{
		FSplitBody(UWorld* World, const FVector& Where)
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
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), Pool);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Pool);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		~FSplitBody()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		float Lost() const
		{
			return Pool - AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		}

		/** Whether this creature carries the ailment named. */
		bool Carries(const TCHAR* Ailment) const
		{
			const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindNamed(Ailment);
			return Kind && UCataclysmSkillEffects::HasTag(Actor,
				FGameplayTag::RequestGameplayTag(FName(Kind->TagName), /*ErrorIfNotFound=*/false));
		}

		/** Replace the stat lines with these, as a row's, each flat and scoped by its tag cell. No base on any stat. */
		void Carry(const TArray<FLine>& Lines) const
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			for (const FLine& Line : Lines)
			{
				FCataclysmStatModifier Row;
				Row.Bucket = ECataclysmStatBucket::Flat;
				Row.Source = ECataclysmModifierSource::Enchantment;
				Row.Value = Line.Value;
				Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Line.Tags);
				FCataclysmStatInputs& Stat = Inputs.FindOrAdd(FName(Line.Stat));
				Stat.Base = 0.0f;
				Stat.Modifiers.Add(Row);
			}
			AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		/** Skirmish, granted on the special slot, dealing 100% of weapon damage. */
		UCataclysmProjectileSkill* Skirmish() const
		{
			const FGameplayAbilitySpecHandle Handle = AbilitySystem->GiveAbilityInSlot(
				UCataclysmProjectileSkill::StaticClass(), ECataclysmAbilitySlot::Special, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmProjectileSkill* Granted =
				Spec ? Cast<UCataclysmProjectileSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Granted)
			{
				Granted->SkillName = TEXT("Skirmish");
				Granted->Params = UCataclysmSkillShapes::ParseParams(SkirmishCell);
				Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(SkirmishTags);
				Granted->DamagePercentOverride = 100.0f;
			}
			return Granted;
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** The point `Metres` past `From`, at `Degrees` from the aim (+X), turned the way a split sword is turned. */
	FVector Past(const FVector& From, float Degrees, float Metres)
	{
		return From + FVector(1.0, 0.0, 0.0).RotateAngleAxis(Degrees, FVector::UpVector) * (Metres * Metre);
	}

	/** Where A stands. */
	FVector WhereAStands()
	{
		return FVector(AMetres * Metre, 0.0f, 0.0f);
	}

	/** Every projectile this actor fired, split swords included. */
	TArray<ACataclysmProjectile*> FiredBy(UWorld* World, const AActor* Firer)
	{
		TArray<ACataclysmProjectile*> Found;
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			if (It->GetOwner() == Firer)
			{
				Found.Add(*It);
			}
		}
		return Found;
	}

	/** Step every projectile this actor fired, split swords included, until all have finished. */
	void FlyAllOf(UWorld* World, const AActor* Firer)
	{
		for (int32 Steps = 0; Steps < 1200; ++Steps)
		{
			bool bAnyFlew = false;
			for (ACataclysmProjectile* Shot : FiredBy(World, Firer))
			{
				if (!Shot->bFinished)
				{
					Shot->Step(1.0f / 60.0f);
					bAnyFlew = true;
				}
			}
			if (!bAnyFlew)
			{
				return;
			}
		}
	}

	/**
	 * How many zones were laid in the world: each standing zone, and each earlier zone one of them took over. One skill's
	 * zones that land inside one another merge (ruled 2026-12-06), so a count of the standing ones would not say how many
	 * shots left one.
	 */
	int32 ZonesLaid(UWorld* World)
	{
		int32 Laid = 0;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			Laid += IsValid(*It) ? 1 + It->MergesTaken : 0;
		}
		return Laid;
	}

	/** What one throw did. */
	struct FThrown
	{
		bool bRan = false;
		TArray<float> Lost;
		TArray<bool> Bleeding;
		TArray<bool> Crippled;
		int32 Projectiles = 0;
		int32 SplitSwords = 0;
		int32 Zones = 0;
	};

	/** One world: the user carrying these lines throws Skirmish once at enemies standing here, and every shot flies out. */
	FThrown Throw(const TArray<FLine>& Lines, const TArray<FVector>& Enemies)
	{
		// SIZED FIRST, so a case whose world or use failed reads nought and false for each enemy rather than nothing.
		FThrown Out;
		Out.Lost.Init(0.0f, Enemies.Num());
		Out.Bleeding.Init(false, Enemies.Num());
		Out.Crippled.Init(false, Enemies.Num());
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return Out;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

		FSplitBody User(World, FVector::ZeroVector);
		TArray<TUniquePtr<FSplitBody>> Standing;
		for (const FVector& Where : Enemies)
		{
			Standing.Add(MakeUnique<FSplitBody>(World, Where));
		}
		User.Carry(Lines);
		UCataclysmProjectileSkill* Skill = User.Skirmish();
		Out.bRan = Skill && User.AbilitySystem->TryActivateAbility(
			Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
		if (!Out.bRan)
		{
			return Out;
		}
		FlyAllOf(World, User.Actor);
		for (const ACataclysmProjectile* Shot : FiredBy(World, User.Actor))
		{
			++Out.Projectiles;
			Out.SplitSwords += Shot->IsASplitSword() ? 1 : 0;
		}
		for (int32 Index = 0; Index < Standing.Num(); ++Index)
		{
			Out.Lost[Index] = Standing[Index]->Lost();
			Out.Bleeding[Index] = Standing[Index]->Carries(TEXT("Bleed"));
			Out.Crippled[Index] = Standing[Index]->Carries(TEXT("Cripple"));
		}
		Out.Zones = ZonesLaid(World);
		return Out;
	}

	/** The split line at this count, scoped to Skirmish. */
	FLine Split(float Swords, const TCHAR* Tags = SkirmishRowTags)
	{
		return {UCataclysmProjectileSkill::ProjectileSplitCountStat, Swords, Tags};
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileSplitSpreadTest,
	"Cataclysm.ProjectileSplit.ItSplitsOnItsFirstHitIntoSwordsTwentyDegreesEitherSide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileSplitSpreadTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileSplitTest;

	// A at 6 m; B, C and D 5 m past A at +20, -20 and nought degrees.
	const FVector A = WhereAStands();
	const TArray<FVector> Enemies = {A, Past(A, 20.0f, 5.0f), Past(A, -20.0f, 5.0f), Past(A, 0.0f, 5.0f)};

	// CONTROL: NO ROW. Skirmish stops on A and strikes nothing past it.
	const FThrown Plain = Throw({}, Enemies);
	if (!TestTrue(TEXT("set-up: Skirmish ran with no row"), Plain.bRan))
	{
		return false;
	}
	TestTrue(TEXT("control, no row: A is struck"), Plain.Lost[0] > 0.0f);
	TestEqual(TEXT("control, no row: B is not"), Plain.Lost[1], 0.0f);
	TestEqual(TEXT("control, no row: C is not"), Plain.Lost[2], 0.0f);
	TestEqual(TEXT("control, no row: D is not"), Plain.Lost[3], 0.0f);
	TestEqual(TEXT("control, no row: one projectile flew"), Plain.Projectiles, 1);

	// CONTROL: THE LINE SCOPED TO THE SWORD'S HEAVY SLOT, NOT SKIRMISH'S. It does not reach Skirmish.
	const FThrown Elsewhere = Throw({Split(2.0f, HeavySwordRowTags)}, Enemies);
	TestTrue(TEXT("set-up: Skirmish ran carrying a line for another slot"), Elsewhere.bRan);
	TestEqual(TEXT("control, a line for another slot: one projectile flew"), Elsewhere.Projectiles, 1);
	TestEqual(TEXT("control, a line for another slot: B is not struck"), Elsewhere.Lost[1], 0.0f);

	// TWO SWORDS: at +20 and -20 degrees, so B and C are struck and D, straight on, is not.
	const FThrown Two = Throw({Split(2.0f)}, Enemies);
	TestTrue(TEXT("set-up: Skirmish ran carrying a split of 2"), Two.bRan);
	TestEqual(TEXT("split 2: three projectiles flew, the throw and its two swords"), Two.Projectiles, 3);
	TestEqual(TEXT("split 2: two of them are split swords"), Two.SplitSwords, 2);
	TestTrue(TEXT("split 2: A is struck"), Two.Lost[0] > 0.0f);
	TestTrue(TEXT("split 2: B, 20 degrees one side, is struck"), Two.Lost[1] > 0.0f);
	TestTrue(TEXT("split 2: C, 20 degrees the other side, is struck"), Two.Lost[2] > 0.0f);
	TestEqual(TEXT("split 2: D, straight on, is not struck"), Two.Lost[3], 0.0f);

	// THREE SWORDS: at -20, nought and +20, so D is struck as well.
	const FThrown Three = Throw({Split(3.0f)}, Enemies);
	TestTrue(TEXT("set-up: Skirmish ran carrying a split of 3"), Three.bRan);
	TestEqual(TEXT("split 3: four projectiles flew"), Three.Projectiles, 4);
	TestTrue(TEXT("split 3: B is struck"), Three.Lost[1] > 0.0f);
	TestTrue(TEXT("split 3: C is struck"), Three.Lost[2] > 0.0f);
	TestTrue(TEXT("split 3: D, straight on, is struck"), Three.Lost[3] > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileSplitSparesTheFirstTest,
	"Cataclysm.ProjectileSplit.TheSplitSwordsNeverStrikeTheEnemyTheySplitFrom",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileSplitSparesTheFirstTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileSplitTest;

	// A alone. With three swords one flies straight on through where A stands, and the two others leave from inside the
	// blast that struck A; none strikes A. Ruled 2026-12-09 (judgement C), and so even when the skill can shotgun, which
	// lets every projectile of a use strike the same enemy.
	const TArray<FVector> Enemies = {WhereAStands()};
	const FThrown Plain = Throw({}, Enemies);
	const FThrown Split3 = Throw({Split(3.0f)}, Enemies);
	const FThrown Shotgun = Throw({Split(3.0f), {UCataclysmSkillTemplate::CanShotgunStat, 1.0f}}, Enemies);
	if (!TestTrue(TEXT("set-up: Skirmish ran in all three cases"), Plain.bRan && Split3.bRan && Shotgun.bRan)
		|| !TestTrue(TEXT("control: with no row A is struck"), Plain.Lost[0] > 0.0f)
		|| !TestEqual(TEXT("set-up: the split of 3 fired its three swords"), Split3.SplitSwords, 3)
		|| !TestEqual(TEXT("set-up: and so did the split that can shotgun"), Shotgun.SplitSwords, 3))
	{
		return false;
	}
	TestEqual(TEXT("A loses with a split of 3 what it loses with no row: no sword strikes it"),
			  Split3.Lost[0], Plain.Lost[0], 1.0f);
	TestEqual(TEXT("and the same when the skill can shotgun"), Shotgun.Lost[0], Plain.Lost[0], 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileSplitDamageTest,
	"Cataclysm.ProjectileSplit.EachSplitSwordDealsWhatTheThrowDealt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileSplitDamageTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileSplitTest;

	// No reduction after the split (judgement D): the sentence states none, nor does Path of Exile 1. B is the first
	// enemy its sword lands on, as A is the throw's, so neither is a later hit.
	const FVector A = WhereAStands();
	const FThrown Two = Throw({Split(2.0f)}, {A, Past(A, 20.0f, 5.0f), Past(A, -20.0f, 5.0f)});
	if (!TestTrue(TEXT("set-up: Skirmish ran carrying a split of 2"), Two.bRan)
		|| !TestTrue(TEXT("set-up: A is struck"), Two.Lost[0] > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("B, struck by a split sword, loses what A lost to the throw"), Two.Lost[1], Two.Lost[0], 1.0f);
	TestEqual(TEXT("and so does C"), Two.Lost[2], Two.Lost[0], 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileSplitAilmentsTest,
	"Cataclysm.ProjectileSplit.SkirmishsBleedAndCrippleReachEachSplitSword",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileSplitAilmentsTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileSplitTest;

	// Skirmish's row states `Ailment=Bleed; Effect=Cripple`: "applying bleed ... making them move and attack 30% slower".
	// Each sword carries both. CONTROL: E, standing 10 m to the side, is struck by nothing and carries neither.
	const FVector A = WhereAStands();
	const FThrown Two = Throw({Split(2.0f)},
		{A, Past(A, 20.0f, 5.0f), Past(A, -20.0f, 5.0f), FVector(0.0f, 10.0f * Metre, 0.0f)});
	if (!TestTrue(TEXT("set-up: Skirmish ran carrying a split of 2"), Two.bRan)
		|| !TestTrue(TEXT("set-up: the throw bleeds A"), Two.Bleeding[0])
		|| !TestTrue(TEXT("set-up: and cripples A"), Two.Crippled[0]))
	{
		return false;
	}
	TestFalse(TEXT("control: E, struck by nothing, does not bleed"), Two.Bleeding[3]);
	TestFalse(TEXT("control: and is not crippled"), Two.Crippled[3]);
	TestEqual(TEXT("control: and lost nothing"), Two.Lost[3], 0.0f);
	TestTrue(TEXT("B, struck by a split sword, bleeds"), Two.Bleeding[1]);
	TestTrue(TEXT("and is crippled"), Two.Crippled[1]);
	TestTrue(TEXT("C, struck by the other, bleeds"), Two.Bleeding[2]);
	TestTrue(TEXT("and is crippled"), Two.Crippled[2]);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileSplitOtherRowTest,
	"Cataclysm.ProjectileSplit.AnotherRowReachesEverySplitSword",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileSplitOtherRowTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileSplitTest;

	// The owner's rule of 2026-12-05: "if an enchantment adds multiple projectiles, and another enchantment makes them
	// explode, then all of your projectiles from that skill should explode". `zone_at_impact_seconds` is "Your spells
	// leave a persistent AOE zone at the impact point", scoped here to Skirmish. Each shot that finishes leaves one, the
	// split swords included. CONTROL: the zone line alone leaves one, and the split line alone leaves none.
	const TCHAR* Zone = UCataclysmDamageCalculation::ZoneAtImpactSecondsStat;
	const FVector A = WhereAStands();
	const TArray<FVector> Enemies = {A, Past(A, 20.0f, 5.0f), Past(A, -20.0f, 5.0f)};
	const FThrown ZoneOnly = Throw({{Zone, 3.0f}}, Enemies);
	const FThrown SplitOnly = Throw({Split(2.0f)}, Enemies);
	const FThrown Both = Throw({{Zone, 3.0f}, Split(2.0f)}, Enemies);
	if (!TestTrue(TEXT("set-up: Skirmish ran in all three cases"), ZoneOnly.bRan && SplitOnly.bRan && Both.bRan))
	{
		return false;
	}
	TestEqual(TEXT("control: the zone line alone leaves one zone, the throw's"), ZoneOnly.Zones, 1);
	TestEqual(TEXT("control: the split line alone leaves none"), SplitOnly.Zones, 0);
	TestEqual(TEXT("set-up: carrying both, three projectiles flew"), Both.Projectiles, 3);
	TestEqual(TEXT("carrying both, every one of the three leaves a zone: the rows combine"), Both.Zones, 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileSplitUseEndsLastTest,
	"Cataclysm.ProjectileSplit.TheUseEndsWhenTheLastSplitSwordHasFinished",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileSplitUseEndsLastTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileSplitTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FSplitBody User(World, FVector::ZeroVector);
	const FVector A = WhereAStands();
	FSplitBody EnemyA(World, A);
	FSplitBody EnemyB(World, Past(A, 20.0f, 5.0f));
	FSplitBody EnemyC(World, Past(A, -20.0f, 5.0f));
	User.Carry({Split(2.0f)});
	UCataclysmProjectileSkill* Skill = User.Skirmish();
	if (!TestNotNull(TEXT("set-up: Skirmish was granted"), Skill)
		|| !TestTrue(TEXT("set-up: Skirmish ran"), User.AbilitySystem->TryActivateAbility(
			Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false)))
	{
		return false;
	}
	ACataclysmProjectile* TheThrow = Skill->InFlight.Get();
	if (!TestNotNull(TEXT("set-up: the throw is in the air"), TheThrow))
	{
		return false;
	}

	// THE THROW ALONE, flown until it stops on A and splits.
	for (int32 Steps = 0; Steps < 600 && !TheThrow->bFinished; ++Steps)
	{
		TheThrow->Step(1.0f / 60.0f);
	}
	if (!TestTrue(TEXT("set-up: the throw has finished"), TheThrow->bFinished)
		|| !TestTrue(TEXT("set-up: and stopped where it splits"), TheThrow->SplitWhereItStopped()))
	{
		return false;
	}
	TestEqual(TEXT("the use lists the throw and its two swords"), Skill->FiredThisUse.Num(), 3);
	TestTrue(TEXT("while the swords fly, the skill is still running"), Skill->IsActive());
	TestNotNull(TEXT("and names a sword as in flight"), Skill->InFlight.Get());
	TestTrue(TEXT("which is a split sword"), Skill->InFlight.Get() && Skill->InFlight->IsASplitSword());

	FlyAllOf(World, User.Actor);
	TestFalse(TEXT("when the last sword has finished, the skill is over"), Skill->IsActive());
	TestEqual(TEXT("having counted three landings"), Skill->Landings, 3);
	TestTrue(TEXT("and naming nothing as in flight"), Skill->InFlight.Get() == nullptr);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileSplitOnceTest,
	"Cataclysm.ProjectileSplit.ASplitSwordDoesNotSplitAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileSplitOnceTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileSplitTest;

	// "A projectile can only fork once" (Path of Exile 1). B stands on the +20 degree sword's way; F1 and F2 stand 2 m
	// past B, where swords split from B's sword would fly (nought and +40 degrees), and behind B, where the sword that
	// stops on B cannot reach. Each sword stops on the enemy it strikes, and nothing past it is struck.
	const FVector A = WhereAStands();
	const FVector B = Past(A, 20.0f, 5.0f);
	const FThrown Two = Throw({Split(2.0f)}, {A, B, Past(B, 0.0f, 2.0f), Past(B, 40.0f, 2.0f)});
	if (!TestTrue(TEXT("set-up: Skirmish ran carrying a split of 2"), Two.bRan)
		|| !TestTrue(TEXT("set-up: B is struck by its sword"), Two.Lost[1] > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("three projectiles flew in all: the throw and its two swords, and no more"), Two.Projectiles, 3);
	TestEqual(TEXT("F1, where a sword split from B's would fly straight on, is not struck"), Two.Lost[2], 0.0f);
	TestEqual(TEXT("F2, where one would fly at 40 degrees, is not struck"), Two.Lost[3], 0.0f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
