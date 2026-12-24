// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMinion.h"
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
#include "Misc/ScopeExit.h"
#include "Templates/UniquePtr.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmVoidSkillFixture.h"

/**
 * Projectile speed, a skill's range, and a gadget's attack range. Issue #1833,
 * ruled 2026-09-30 under the owner's delegation: `projectile_speed` quickens a
 * skill's projectile, `skill_range` lengthens the range a skill states, and
 * `minion_range` lengthens a minion's reach and notice radius at the summoning.
 * Each is asked with the tags of what it applies to, so a row's Required Tags
 * decide which skills and which minions it reaches.
 *
 * EACH TEST WRITES THE STAT LINES DIRECTLY, because what is under test is what
 * the engine does with the stats. The rows are measured in
 * CataclysmEnchantmentEffectTests.cpp, where a real enchantment is worn.
 */
namespace CataclysmProjectileRangeTest
{
	/** A character that can be found by an overlap, with mana to cast. */
	struct FCaster
	{
		explicit FCaster(UWorld* World)
		{
			Actor = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
			check(Actor);

			USphereComponent* Sphere = NewObject<USphereComponent>(Actor);
			Sphere->InitSphereRadius(34.0f);
			Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Sphere->SetCollisionObjectType(ECC_Pawn);
			Sphere->SetCollisionResponseToAllChannels(ECR_Overlap);
			Actor->SetRootComponent(Sphere);
			Sphere->RegisterComponent();

			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(
				NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);

			AbilitySystem->SetNumericAttributeBase(
				UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			AbilitySystem->SetNumericAttributeBase(
				UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
			AbilitySystem->SetNumericAttributeBase(
				UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(
				UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(
				UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		~FCaster()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		/** Replace the stat lines with one increase to this stat, scoped by a tag cell. */
		void Increase(const TCHAR* Stat, float Percent, const TCHAR* RequiredTags) const
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Increased;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Percent;
			Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(RequiredTags);
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
			Line.Base = 0.0f;
			Line.Modifiers = {Row};
			AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		/** A projectile skill granted in the Special slot with these params and tags. */
		UCataclysmProjectileSkill* Projectile(const TCHAR* ParamText, const TCHAR* TagCell) const
		{
			const FGameplayAbilitySpecHandle Handle = AbilitySystem->GiveAbilityInSlot(
				UCataclysmProjectileSkill::StaticClass(), ECataclysmAbilitySlot::Special,
				/*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec =
				Handle.IsValid() ? AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmProjectileSkill* Skill =
				Spec ? Cast<UCataclysmProjectileSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				Skill->SkillName = TEXT("Test Bolt");
				Skill->Params = UCataclysmSkillShapes::ParseParams(ParamText);
				Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TagCell);
			}
			return Skill;
		}

		/** Fire a granted skill, and the projectile it put in the air or null. */
		ACataclysmProjectile* Fire(UCataclysmProjectileSkill* Skill) const
		{
			if (!Skill || !AbilitySystem->TryActivateAbility(
					Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false))
			{
				return nullptr;
			}
			return Skill->InFlight;
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	constexpr const TCHAR* RangedBolt = TEXT("Range=10; Radius=1; Speed=2000");
	constexpr const TCHAR* RangedTags = TEXT("Type.Ranged, Type.Projectile");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileSpeedTest,
	"Cataclysm.ProjectileRange.ProjectileSpeedQuickensTheShotsItsTagsReachAndIsFloored",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileSpeedTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileRangeTest;

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// FIRED, NOT ONLY ASKED: the projectile in the air carries the speed the
	// firing site passed, so a site that ignored the stat fails here.
	{
		FCaster Caster(World);
		Caster.Increase(UCataclysmSkillTemplate::ProjectileSpeedStat, 50.0f, TEXT("Type.Ranged"));
		ACataclysmProjectile* Shot = Caster.Fire(Caster.Projectile(RangedBolt, RangedTags));
		if (TestNotNull(TEXT("a ranged bolt is in the air"), Shot))
		{
			TestEqual(TEXT("50% increased projectile speed: twenty metres a second fly at thirty"),
					  Shot->SpeedCmPerSecond, 3000.0f, 0.01f);
		}
	}

	{
		FCaster Caster(World);
		Caster.Increase(UCataclysmSkillTemplate::ProjectileSpeedStat, 50.0f, TEXT("Type.Ranged"));
		const UCataclysmProjectileSkill* Thrown =
			Caster.Projectile(RangedBolt, TEXT("Type.Melee, Type.Projectile"));
		if (TestNotNull(TEXT("a thrown skill"), Thrown))
		{
			TestEqual(TEXT("a row scoped to ranged skills leaves another skill's speed alone"),
					  Thrown->ScaledProjectileSpeed(), 2000.0f, 0.01f);
		}
	}

	// THE FLOOR: a projectile's speed of nought is a beam, so enough "slower"
	// must not make one instant.
	{
		FCaster Caster(World);
		Caster.Increase(UCataclysmSkillTemplate::ProjectileSpeedStat, -95.0f, TEXT(""));
		const UCataclysmProjectileSkill* Slowed = Caster.Projectile(RangedBolt, RangedTags);
		const UCataclysmProjectileSkill* Beam =
			Caster.Projectile(TEXT("Range=10; Radius=1; Speed=0"), RangedTags);
		if (TestNotNull(TEXT("a slowed bolt"), Slowed) && TestNotNull(TEXT("a beam"), Beam))
		{
			TestEqual(TEXT("95% reduced is floored at a tenth of the stated speed"),
					  Slowed->ScaledProjectileSpeed(), 200.0f, 0.01f);
			TestEqual(TEXT("and a beam, stating no speed, stays a beam"),
					  Beam->ScaledProjectileSpeed(), 0.0f, 0.01f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillRangeTest,
	"Cataclysm.ProjectileRange.SkillRangeLengthensTheSkillsItsTagsReach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillRangeTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileRangeTest;

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// WITH NO PLAYER CONTROLLER A SKILL IS AIMED ITS WHOLE RANGE ALONG THE
	// CASTER'S FACING, so the distance the shot has left to fly is its range.
	{
		FCaster Caster(World);
		Caster.Increase(UCataclysmSkillTemplate::SkillRangeStat, 50.0f, TEXT("Type.Ranged"));
		UCataclysmProjectileSkill* Bolt = Caster.Projectile(RangedBolt, RangedTags);
		if (!TestNotNull(TEXT("a ranged bolt"), Bolt))
		{
			return false;
		}
		TestEqual(TEXT("50% increased range: ten metres stated reach fifteen"),
				  Bolt->ScaledRangeCm(), 1500.0f, 0.01f);
		TestEqual(TEXT("and the reach a condition is judged over with it"),
				  Bolt->RequirementReachCm(), 1500.0f, 0.01f);
		ACataclysmProjectile* Shot = Caster.Fire(Bolt);
		if (TestNotNull(TEXT("the bolt is in the air"), Shot))
		{
			TestEqual(TEXT("and the shot is aimed fifteen metres out"),
					  Shot->RemainingRangeCm, 1500.0f, 0.5f);
		}
	}

	{
		FCaster Caster(World);
		Caster.Increase(UCataclysmSkillTemplate::SkillRangeStat, 50.0f, TEXT("Type.Ranged"));
		const UCataclysmProjectileSkill* Thrown =
			Caster.Projectile(RangedBolt, TEXT("Type.Melee, Type.Projectile"));
		if (TestNotNull(TEXT("a thrown skill"), Thrown))
		{
			TestEqual(TEXT("a row scoped to ranged skills leaves another skill's range alone"),
					  Thrown->ScaledRangeCm(), 1000.0f, 0.01f);
		}
	}

	// A SKILL NO CHARACTER HOLDS YET answers its stated range, and raises no
	// ensure for having no actor information.
	{
		UCataclysmProjectileSkill* Loose =
			NewObject<UCataclysmProjectileSkill>(GetTransientPackage());
		Loose->Params = UCataclysmSkillShapes::ParseParams(RangedBolt);
		TestEqual(TEXT("with no owner, the stated range"), Loose->ScaledRangeCm(), 1000.0f, 0.01f);
		TestEqual(TEXT("and the stated speed"), Loose->ScaledProjectileSpeed(), 2000.0f, 0.01f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGadgetRangeTest,
	"Cataclysm.ProjectileRange.GadgetRangeLengthensAMachinesReachAndNoticeAndNotAnImps",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGadgetRangeTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileRangeTest;

	// A WORLD THAT HAS BEGUN PLAY, so a summoned minion has its attribute sets
	// before its health is written. The first run of this test used a bare
	// world and failed on an ensure in ACataclysmMinion::Spawn.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FCaster Plain(World);
	FCaster Geared(World);
	Geared.Increase(TEXT("minion_range"), 40.0f, TEXT("Type.Deployable"));

	const auto Summon = [&](const FCaster& Summoner, const TCHAR* Type) -> ACataclysmMinion*
	{
		ACataclysmMinion* Minion = ACataclysmMinion::Spawn(
			Summoner.Actor, FVector(300.0f, 0.0f, 0.0f), /*Lifetime=*/20.0f,
			/*bBurns=*/false, Type);
		if (Minion && Minion->TypeName != FString(Type))
		{
			AddError(FString::Printf(TEXT("DT_MinionTypes could not supply the %s row. Run "
										  "tools/generate_datatable_assets.py"), Type));
			return nullptr;
		}
		return Minion;
	};

	ACataclysmMinion* PlainTurret = Summon(Plain, TEXT("BoltTurret"));
	ACataclysmMinion* GearedTurret = Summon(Geared, TEXT("BoltTurret"));
	ACataclysmMinion* PlainImp = Summon(Plain, TEXT("Imp"));
	ACataclysmMinion* GearedImp = Summon(Geared, TEXT("Imp"));
	ON_SCOPE_EXIT
	{
		for (ACataclysmMinion* Each : {PlainTurret, GearedTurret, PlainImp, GearedImp})
		{
			if (IsValid(Each))
			{
				Each->Destroy();
			}
		}
	};
	if (!TestNotNull(TEXT("a turret"), PlainTurret) || !TestNotNull(TEXT("a second turret"), GearedTurret)
		|| !TestNotNull(TEXT("an imp"), PlainImp) || !TestNotNull(TEXT("a second imp"), GearedImp))
	{
		return false;
	}

	TestEqual(TEXT("40% increased gadget range: the turret reaches 40% further"),
			  GearedTurret->ReachCm, PlainTurret->ReachCm * 1.4f, 0.01f);
	TestEqual(TEXT("and notices 40% further, so it can fire at what it now reaches"),
			  GearedTurret->NoticeRadiusCm, PlainTurret->NoticeRadiusCm * 1.4f, 0.01f);
	TestEqual(TEXT("an imp, not a gadget, keeps its reach"),
			  GearedImp->ReachCm, PlainImp->ReachCm, 0.01f);
	TestEqual(TEXT("and its notice radius"),
			  GearedImp->NoticeRadiusCm, PlainImp->NoticeRadiusCm, 0.01f);
	return true;
}

/**
 * Ricochets and pierce from a worn row. Ruled 2026-10-07 under the owner's delegation: `projectile_bounces` is a
 * whole number added to the bounces a projectile skill states, and `projectile_pierce_all` is a flag by which a
 * projectile skill pierces all. Each is asked with the skill's tags.
 *
 * EVERY CASE HAS ITS OWN LANE, 60 m from the next, and a user at the lane's start facing along it. A skill used
 * with no player controller is aimed its whole range along its user's facing. Each case reports what each enemy
 * LOST, and every amount is compared with what an enemy of a user with no row lost in the same test.
 */
namespace CataclysmRicochetPierceTest
{
	constexpr float Metre = 100.0f;
	constexpr float Pool = 100000.0f;
	constexpr float LaneApart = 60.0f * Metre;

	/** A character an overlap finds, standing where it was spawned, with health, mana and 100 attack damage. */
	struct FBody
	{
		FBody(UWorld* World, const FVector& Where)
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

		~FBody()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		float Health() const
		{
			return AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		}

		/** Replace the stat lines with one flat line of this stat, as a row's, scoped by a tag cell. */
		void CarryFlatLine(const TCHAR* Stat, float Value, const TCHAR* RequiredTags) const
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Value;
			Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(RequiredTags);
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
			Line.Base = 0.0f;
			Line.Modifiers = {Row};
			AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		/** A projectile skill granted in a slot with these params and tags, dealing 100% of weapon damage. */
		UCataclysmProjectileSkill* Skill(ECataclysmAbilitySlot Slot, const TCHAR* ParamText,
										 const TCHAR* TagCell) const
		{
			const FGameplayAbilitySpecHandle Handle = AbilitySystem->GiveAbilityInSlot(
				UCataclysmProjectileSkill::StaticClass(), Slot, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec =
				Handle.IsValid() ? AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmProjectileSkill* Granted =
				Spec ? Cast<UCataclysmProjectileSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Granted)
			{
				Granted->SkillName = TEXT("Test Shot");
				Granted->Params = UCataclysmSkillShapes::ParseParams(ParamText);
				Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(TagCell);
				Granted->DamagePercentOverride = 100.0f;
			}
			return Granted;
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/**
	 * Use a skill, and step whatever it put in the air until that says it has finished. False when the skill did
	 * not run. A beam puts nothing in the air and has landed by the time the use returns.
	 */
	bool UseAndFly(const FBody& User, UCataclysmProjectileSkill* Skill)
	{
		if (!Skill || !User.AbilitySystem->TryActivateAbility(
				Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false))
		{
			return false;
		}
		ACataclysmProjectile* Shot = Skill->InFlight.Get();
		for (int32 Steps = 0; Shot && Steps < 600 && !Shot->bFinished; ++Steps)
		{
			Shot->Step(1.0f / 60.0f);
		}
		return true;
	}

	/** What each of these has lost from a full pool, in order. */
	TArray<float> LostBy(const TArray<TUniquePtr<FBody>>& Enemies)
	{
		TArray<float> Lost;
		for (const TUniquePtr<FBody>& Enemy : Enemies)
		{
			Lost.Add(Pool - Enemy->Health());
		}
		return Lost;
	}

	constexpr const TCHAR* AttackTags = TEXT("Type.Ranged, Type.Projectile");
	constexpr const TCHAR* SpellTags = TEXT("Type.Spell, Type.Projectile, Type.Ranged");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRicochetRowAddsBouncesTest,
	"Cataclysm.ProjectileRange.ARowsRicochetsAreAddedToTheBouncesAProjectileSkillStates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRicochetRowAddsBouncesTest::RunTest(const FString&)
{
	using namespace CataclysmRicochetPierceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// ONE LANE: the user at its start, and enemies 3 m apart along it, the first 3 m from the user. The shot is
	// aimed 10 m along the lane and a glance looks 10 m, the skill's range, so every enemy is within a glance of
	// the one before it and the only thing that stops the shot is running out of bounces.
	int32 LanesUsed = 0;
	const auto LostInALane = [&](const TCHAR* ParamText, float Ricochets, const TCHAR* RowTags, int32 Enemies,
								 bool& bOutRan)
	{
		const float Y = LaneApart * LanesUsed++;
		FBody User(World, FVector(0.0f, Y, 0.0f));
		TArray<TUniquePtr<FBody>> Row;
		for (int32 Index = 0; Index < Enemies; ++Index)
		{
			Row.Add(MakeUnique<FBody>(World, FVector((3.0f + 3.0f * Index) * Metre, Y, 0.0f)));
		}
		if (Ricochets > 0.0f)
		{
			User.CarryFlatLine(UCataclysmProjectileSkill::ProjectileBouncesStat, Ricochets, RowTags);
		}
		bOutRan = UseAndFly(User, User.Skill(ECataclysmAbilitySlot::Special, ParamText, AttackTags));
		return LostBy(Row);
	};

	// THE SAME, WITH EACH ENEMY PLACED BY HAND: metres along the lane, and metres to its side.
	const auto LostAtPlaces = [&](const TCHAR* ParamText, float Ricochets, const TArray<FVector2D>& Places,
								  bool& bOutRan)
	{
		const float Y = LaneApart * LanesUsed++;
		FBody User(World, FVector(0.0f, Y, 0.0f));
		TArray<TUniquePtr<FBody>> Placed;
		for (const FVector2D& Place : Places)
		{
			Placed.Add(MakeUnique<FBody>(World, FVector(Place.X * Metre, Y + Place.Y * Metre, 0.0)));
		}
		if (Ricochets > 0.0f)
		{
			User.CarryFlatLine(UCataclysmProjectileSkill::ProjectileBouncesStat, Ricochets, TEXT("Type.Projectile"));
		}
		bOutRan = UseAndFly(User, User.Skill(ECataclysmAbilitySlot::Special, ParamText, AttackTags));
		return LostBy(Placed);
	};

	const TCHAR* Glancing = TEXT("Range=10; Radius=1; Speed=2000; Bounces=1");
	const TCHAR* Plain = TEXT("Range=10; Radius=1; Speed=2000");
	bool bRan = false;

	// CONTROL: a skill stating one bounce, no row. It strikes two enemies.
	const TArray<float> Stated = LostInALane(Glancing, 0.0f, TEXT(""), 5, bRan);
	if (!TestTrue(TEXT("set-up: the control's shot ran"), bRan)
		|| !TestTrue(TEXT("set-up: and its first enemy lost health"), Stated[0] > 0.0f))
	{
		return false;
	}
	const float OneHit = Stated[0];
	TestEqual(TEXT("control: one stated bounce strikes the second enemy for what the first took"),
			  Stated[1], OneHit, 0.01f);
	TestEqual(TEXT("control: and not the third"), Stated[2], 0.0f, 0.01f);

	// THE SAME SKILL, its user carrying 2 ricochets scoped to projectile skills: three bounces, four enemies.
	const TArray<float> Added = LostInALane(Glancing, 2.0f, TEXT("Type.Projectile"), 5, bRan);
	TestTrue(TEXT("the carrying user's shot ran"), bRan);
	for (int32 Index = 0; Index < 4; ++Index)
	{
		TestEqual(*FString::Printf(TEXT("2 ricochets on 1 stated bounce: enemy %d is struck once, for what a "
										"control enemy took"), Index + 1),
				  Added[Index], OneHit, 0.01f);
	}
	TestEqual(TEXT("and the fifth is not struck, because the bounces ran out"), Added[4], 0.0f, 0.01f);

	// A ROW SCOPED TO SPELLS DOES NOT REACH AN ATTACK: the lookup is asked with the skill's tags.
	const TArray<float> Scoped = LostInALane(Glancing, 2.0f, TEXT("Type.Spell"), 5, bRan);
	TestTrue(TEXT("the shot of a user whose row names spells ran"), bRan);
	TestEqual(TEXT("a row scoped to spells leaves an attack's second enemy as the control's"),
			  Scoped[1], OneHit, 0.01f);
	TestEqual(TEXT("and its third unstruck, as the control's"), Scoped[2], 0.0f, 0.01f);

	// A SKILL THAT STATES NO BOUNCE. Control: it stops at the first enemy and goes off in its 1 m radius, which
	// the second enemy, 3 m on, is outside. Carrying 2, it strikes the first two by glancing from them and goes
	// off at the third, which its 1 m blast reaches and nothing else.
	const TArray<float> PlainControl = LostInALane(Plain, 0.0f, TEXT(""), 5, bRan);
	TestTrue(TEXT("the plain control's shot ran"), bRan);
	TestEqual(TEXT("control: a skill stating no bounce strikes its first enemy"), PlainControl[0], OneHit, 0.01f);
	TestEqual(TEXT("control: and not its second"), PlainControl[1], 0.0f, 0.01f);

	const TArray<float> PlainAdded = LostInALane(Plain, 2.0f, TEXT("Type.Projectile"), 5, bRan);
	TestTrue(TEXT("the carrying user's plain shot ran"), bRan);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		TestEqual(*FString::Printf(TEXT("2 ricochets on no stated bounce: enemy %d is struck once, for what a "
										"control enemy took"), Index + 1),
				  PlainAdded[Index], OneHit, 0.01f);
	}
	TestEqual(TEXT("and the fourth is not struck"), PlainAdded[3], 0.0f, 0.01f);

	// NO SECOND ENEMY IN REACH: the one enemy is struck once, as a control's is, and nothing more happens.
	const TArray<float> AloneControl = LostInALane(Plain, 0.0f, TEXT(""), 1, bRan);
	TestTrue(TEXT("the lone control's shot ran"), bRan);
	const TArray<float> Alone = LostInALane(Plain, 2.0f, TEXT("Type.Projectile"), 1, bRan);
	TestTrue(TEXT("the lone carrying user's shot ran"), bRan);
	TestEqual(TEXT("control: a lone enemy is struck once"), AloneControl[0], OneHit, 0.01f);
	TestEqual(TEXT("with ricochets and nothing to glance to, the lone enemy is struck once and not twice"),
			  Alone[0], AloneControl[0], 0.01f);

	// THE ROW ONLY ADDS: A SKILL THAT STATES NO BOUNCE KEEPS ITS BLAST FOR WHERE IT FINALLY STOPS. Ruled
	// 2026-10-07. A bolt stating a 2 m radius. Four enemies 3 m apart along the lane, the first 3 m from the
	// user, and a fifth 2.1 m to the side of the THIRD. Control: the bolt goes off at the first enemy, and
	// nothing else is within its blast. Carrying 2: it glances from the first and the second, striking each, and
	// goes off at the third. The blast reaches the third and the one beside it, which the bolt never touched.
	// The fourth is 3 m on and outside it. The second is glanced from and is left out of the blast.
	const TCHAR* Blasting = TEXT("Range=10; Radius=2; Speed=2000");
	const TArray<FVector2D> BesideTheThird = {FVector2D(3.0, 0.0), FVector2D(6.0, 0.0), FVector2D(9.0, 0.0),
											  FVector2D(12.0, 0.0), FVector2D(9.0, 2.1)};
	const TArray<float> BlastControl = LostAtPlaces(Blasting, 0.0f, BesideTheThird, bRan);
	TestTrue(TEXT("the blasting control's shot ran"), bRan);
	TestEqual(TEXT("control: a bolt with a blast strikes its first enemy"), BlastControl[0], OneHit, 0.01f);
	TestEqual(TEXT("control: and not the second"), BlastControl[1], 0.0f, 0.01f);
	TestEqual(TEXT("control: nor the enemy beside the third"), BlastControl[4], 0.0f, 0.01f);

	const TArray<float> BlastAdded = LostAtPlaces(Blasting, 2.0f, BesideTheThird, bRan);
	TestTrue(TEXT("the carrying user's blasting shot ran"), bRan);
	TestEqual(TEXT("2 ricochets on a bolt with a blast: the first enemy is struck once"),
			  BlastAdded[0], OneHit, 0.01f);
	TestEqual(TEXT("the second is struck once, and the blast two bounces on does not strike it again"),
			  BlastAdded[1], OneHit, 0.01f);
	TestEqual(TEXT("the third, where the last bounce ends, is struck once"), BlastAdded[2], OneHit, 0.01f);
	TestEqual(TEXT("the enemy beside the third, never touched, takes the blast"), BlastAdded[4], OneHit, 0.01f);
	TestEqual(TEXT("and the fourth, outside the blast, takes nothing"), BlastAdded[3], 0.0f, 0.01f);

	// CONTROL FOR THE BLAST ITSELF: with no row the same bolt goes off at its first contact, and reaches an enemy
	// 2.1 m beside that one.
	const TArray<FVector2D> BesideTheFirst = {FVector2D(3.0, 0.0), FVector2D(3.0, 2.1)};
	const TArray<float> FirstBlast = LostAtPlaces(Blasting, 0.0f, BesideTheFirst, bRan);
	TestTrue(TEXT("the first-contact control's shot ran"), bRan);
	TestEqual(TEXT("control: with no row the blast goes off at the first contact"), FirstBlast[0], OneHit, 0.01f);
	TestEqual(TEXT("control: and reaches the enemy beside it"), FirstBlast[1], OneHit, 0.01f);

	// A SKILL THAT STATES ITS OWN BOUNCE KEEPS ITS OWN RULE: no blast, with or without the row. The same 2 m
	// radius and one stated bounce. Four enemies along the lane and a fifth 2.1 m beside the FOURTH. Control:
	// two struck. Carrying 2: four struck, and the one beside the fourth takes nothing, because no blast goes off.
	const TCHAR* GlancingWide = TEXT("Range=10; Radius=2; Speed=2000; Bounces=1");
	const TArray<FVector2D> BesideTheFourth = {FVector2D(3.0, 0.0), FVector2D(6.0, 0.0), FVector2D(9.0, 0.0),
											   FVector2D(12.0, 0.0), FVector2D(12.0, 2.1)};
	const TArray<float> OwnRuleControl = LostAtPlaces(GlancingWide, 0.0f, BesideTheFourth, bRan);
	TestTrue(TEXT("the own-rule control's shot ran"), bRan);
	TestEqual(TEXT("control: a skill stating one bounce strikes its second enemy"),
			  OwnRuleControl[1], OneHit, 0.01f);
	TestEqual(TEXT("control: and not its third"), OwnRuleControl[2], 0.0f, 0.01f);
	const TArray<float> OwnRuleAdded = LostAtPlaces(GlancingWide, 2.0f, BesideTheFourth, bRan);
	TestTrue(TEXT("the own-rule carrying user's shot ran"), bRan);
	TestEqual(TEXT("a skill stating a bounce, carrying 2: the fourth enemy is struck once"),
			  OwnRuleAdded[3], OneHit, 0.01f);
	TestEqual(TEXT("and no blast goes off there: the enemy beside the fourth takes nothing"),
			  OwnRuleAdded[4], 0.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPierceAllRowOnAFlyingSpellTest,
	"Cataclysm.ProjectileRange.ARowMakesAFlyingSpellPierceEveryEnemyOnItsLineAndLeavesAnAttackAlone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPierceAllRowOnAFlyingSpellTest::RunTest(const FString&)
{
	using namespace CataclysmRicochetPierceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// A BOLT STATING A 2 M RADIUS, aimed 12 m along its lane. THREE ENEMIES ON THE LINE, 3 m, 6 m and 9 m from the
	// user, and ONE BESIDE THE FIRST, 2.1 m to its side. A bolt that does not pierce stops at the first enemy it
	// touches and goes off there: the blast reaches the one beside it, because a blast counts a body's own 34 cm,
	// and neither of the two further on. A bolt that pierces is a line with a half-width of the same 2 m, measured
	// to a body's centre, so the one beside the first is 10 cm outside it.
	const TCHAR* Bolt = TEXT("Range=12; Radius=2; Speed=2000");
	struct FLane
	{
		FLane(UWorld* InWorld, float LaneY)
			: User(InWorld, FVector(0.0f, LaneY, 0.0f))
		{
			Enemies.Add(MakeUnique<FBody>(InWorld, FVector(3.0f * Metre, LaneY, 0.0f)));
			Enemies.Add(MakeUnique<FBody>(InWorld, FVector(6.0f * Metre, LaneY, 0.0f)));
			Enemies.Add(MakeUnique<FBody>(InWorld, FVector(9.0f * Metre, LaneY, 0.0f)));
			Enemies.Add(MakeUnique<FBody>(InWorld, FVector(3.0f * Metre, LaneY + 2.1f * Metre, 0.0f)));
		}
		FBody User;
		TArray<TUniquePtr<FBody>> Enemies;
	};

	FLane Control(World, 0.0f);
	FLane Wearing(World, LaneApart);
	Wearing.User.CarryFlatLine(UCataclysmProjectileSkill::ProjectilePierceAllStat, 1.0f, TEXT("Type.Spell"));

	if (!TestTrue(TEXT("set-up: the control's spell ran"),
			UseAndFly(Control.User, Control.User.Skill(ECataclysmAbilitySlot::Special, Bolt, SpellTags))))
	{
		return false;
	}
	const TArray<float> Blast = LostBy(Control.Enemies);
	if (!TestTrue(TEXT("set-up: the control's first enemy lost health"), Blast[0] > 0.0f))
	{
		return false;
	}
	const float OneHit = Blast[0];
	TestEqual(TEXT("control: the spell does not reach the second enemy on the line"), Blast[1], 0.0f, 0.01f);
	TestEqual(TEXT("control: nor the third"), Blast[2], 0.0f, 0.01f);
	TestEqual(TEXT("control: its blast reaches the enemy beside the first"), Blast[3], OneHit, 0.01f);

	if (!TestTrue(TEXT("the wearer's spell ran"),
			UseAndFly(Wearing.User, Wearing.User.Skill(ECataclysmAbilitySlot::Special, Bolt, SpellTags))))
	{
		return false;
	}
	const TArray<float> Line = LostBy(Wearing.Enemies);
	TestEqual(TEXT("the wearer's spell strikes the first enemy once, for what a control enemy took"),
			  Line[0], OneHit, 0.01f);
	TestEqual(TEXT("and the second on the line, once"), Line[1], OneHit, 0.01f);
	TestEqual(TEXT("and the third on the line, once"), Line[2], OneHit, 0.01f);
	TestEqual(TEXT("and not the enemy beside the first: no blast went off there"), Line[3], 0.0f, 0.01f);

	// THE SAME WEARER'S ATTACK, the same bolt in another slot without the spell tag, down the same lane. It is
	// what the control's spell was: the first enemy and the one beside it lose one more hit, the other two none.
	if (!TestTrue(TEXT("the wearer's attack ran"),
			UseAndFly(Wearing.User, Wearing.User.Skill(ECataclysmAbilitySlot::Heavy, Bolt, AttackTags))))
	{
		return false;
	}
	const TArray<float> After = LostBy(Wearing.Enemies);
	TestEqual(TEXT("the wearer's attack strikes the first enemy"), After[0] - Line[0], OneHit, 0.01f);
	TestEqual(TEXT("it does not pierce to the second"), After[1] - Line[1], 0.0f, 0.01f);
	TestEqual(TEXT("nor the third"), After[2] - Line[2], 0.0f, 0.01f);
	TestEqual(TEXT("and it goes off where it stopped, reaching the enemy beside the first"),
			  After[3] - Line[3], OneHit, 0.01f);
	return true;
}

/**
 * A SPELL THAT LOOSES SHOT AFTER SHOT AT THE NEAREST ENEMY, with and without "Spells pierce through all enemies in their path".
 * With it the first shot goes the skill's whole 12 m and strikes the enemies 3, 6 and 11 m ahead alike. Until 2026-12-23 it ended
 * at the nearest. THE CONTROLS: the one 15 m ahead and the one 3 m beside the way are not struck, and without the row the
 * nearest alone is.
 */
namespace CataclysmNearestPierceTest
{
	bool PiercesItsWholeRange(FAutomationTestBase& Test, const TCHAR* SkillRow)
	{
		using namespace CataclysmVoidLastSkillsTest;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
		for (const bool bWithTheRow : {true, false})
		{
			const FVector Here = bWithTheRow ? FVector::ZeroVector : FVector(0.0f, 80.0f * LastVoidMetre, 0.0f);
			const auto Ahead = [&Here](float Metres, float Beside = 0.0f)
			{
				return Here + FVector(Metres * LastVoidMetre, Beside * LastVoidMetre, 0.0f);
			};
			const TCHAR* const What = bWithTheRow ? TEXT("with the row") : TEXT("control, without it");
			FLastVoidFighter User(World, Here);
			FLastVoidCreature Nearest(World, Ahead(3.0f));
			FLastVoidCreature Second(World, Ahead(6.0f));
			FLastVoidCreature Third(World, Ahead(11.0f));
			FLastVoidCreature TooFar(World, Ahead(15.0f));
			FLastVoidCreature Beside(World, Ahead(6.0f, 3.0f));
			UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(SkillRow);
			if (!Test.TestNotNull(TEXT("set-up: the skill is granted"), Skill)
				|| (bWithTheRow && !Test.TestEqual(TEXT("set-up: the row gives its line"),
					WearVoidRow(User, TEXT("Positive_Spells_pierce_through_all_enemies_in_their_path")), 1)))
			{
				return false;
			}
			// THE FIRST SHOT ALONE: the clock is not run, so no other is loosed.
			Test.TestTrue(FString::Printf(TEXT("%s: it is used"), What), User.UseAimedAt(Skill, Ahead(3.0f)));
			Test.TestEqual(FString::Printf(TEXT("set-up: %s: one shot"), What), Skill->ThrowsMade, 1);
			LastVoidFlyEveryShot(World);
			const float Blow = Nearest.Lost();
			Test.TestTrue(FString::Printf(TEXT("%s: the nearest is struck"), What), Blow > 0.0f);
			Test.TestEqual(FString::Printf(TEXT("**%s: what the second loses**"), What), Second.Lost(), bWithTheRow ? Blow : 0.0f, 0.01f);
			Test.TestEqual(FString::Printf(TEXT("**%s: what the one 11 m ahead loses**"), What), Third.Lost(),
						   bWithTheRow ? Blow : 0.0f, 0.01f);
			Test.TestEqual(FString::Printf(TEXT("%s: the one 15 m ahead loses nothing"), What), TooFar.Lost(), 0.0f, 0.01f);
			Test.TestEqual(FString::Printf(TEXT("%s: nor does the one beside the way"), What), Beside.Lost(), 0.0f, 0.01f);
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPiercingShardRainTest,
	"Cataclysm.ProjectileRange.AShardOfShardRainThatPiercesFliesTheSkillsWholeRange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPiercingShardRainTest::RunTest(const FString&)
{
	return CataclysmNearestPierceTest::PiercesItsWholeRange(*this, TEXT("Void_Staff_Special"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPiercingRestlessSpiritsTest,
	"Cataclysm.ProjectileRange.ASpiritOfRestlessSpiritsThatPiercesFliesTheSkillsWholeRange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPiercingRestlessSpiritsTest::RunTest(const FString&)
{
	return CataclysmNearestPierceTest::PiercesItsWholeRange(*this, TEXT("Death_Wand_Special"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPierceAllRowOnASpellBeamTest,
	"Cataclysm.ProjectileRange.ARowMakesASpellBeamStrikeAlongItsLineAndNotWhereItWasAimed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPierceAllRowOnASpellBeamTest::RunTest(const FString&)
{
	using namespace CataclysmRicochetPierceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// A BEAM, WHICH STATES NO SPEED, aimed 10 m along its lane with a 2 m radius. THREE ENEMIES ON THE LINE, 3 m,
	// 6.5 m and 10 m from the user, the last where the beam is aimed, and ONE BESIDE THAT POINT, 2.1 m to its side.
	// Without the row the beam lands in its radius at the aimed point and reaches the last enemy and the one
	// beside it. With it the beam is a line from the user to that point, 2 m to each side measured to a body's
	// centre, so the one beside the aimed point is 10 cm outside it.
	const TCHAR* Beam = TEXT("Range=10; Radius=2; Speed=0");
	const auto LostInALane = [&](float Y, bool bCarries, bool& bOutRan)
	{
		FBody User(World, FVector(0.0f, Y, 0.0f));
		TArray<TUniquePtr<FBody>> Enemies;
		Enemies.Add(MakeUnique<FBody>(World, FVector(3.0f * Metre, Y, 0.0f)));
		Enemies.Add(MakeUnique<FBody>(World, FVector(6.5f * Metre, Y, 0.0f)));
		Enemies.Add(MakeUnique<FBody>(World, FVector(10.0f * Metre, Y, 0.0f)));
		Enemies.Add(MakeUnique<FBody>(World, FVector(10.0f * Metre, Y + 2.1f * Metre, 0.0f)));
		if (bCarries)
		{
			User.CarryFlatLine(UCataclysmProjectileSkill::ProjectilePierceAllStat, 1.0f, TEXT("Type.Spell"));
		}
		bOutRan = UseAndFly(User, User.Skill(ECataclysmAbilitySlot::Special, Beam, SpellTags));
		return LostBy(Enemies);
	};

	bool bRan = false;
	const TArray<float> Landed = LostInALane(0.0f, /*bCarries=*/false, bRan);
	if (!TestTrue(TEXT("set-up: the control's beam ran"), bRan)
		|| !TestTrue(TEXT("set-up: and the enemy where it was aimed lost health"), Landed[2] > 0.0f))
	{
		return false;
	}
	const float OneHit = Landed[2];
	TestEqual(TEXT("control: the beam does not strike the first enemy on its line"), Landed[0], 0.0f, 0.01f);
	TestEqual(TEXT("control: nor the second"), Landed[1], 0.0f, 0.01f);
	TestEqual(TEXT("control: it reaches the enemy beside where it was aimed"), Landed[3], OneHit, 0.01f);

	const TArray<float> Line = LostInALane(LaneApart, /*bCarries=*/true, bRan);
	TestTrue(TEXT("the wearer's beam ran"), bRan);
	TestEqual(TEXT("the wearer's beam strikes the first enemy on its line once, for what a control enemy took"),
			  Line[0], OneHit, 0.01f);
	TestEqual(TEXT("and the second, once"), Line[1], OneHit, 0.01f);
	TestEqual(TEXT("and the one where it was aimed, once"), Line[2], OneHit, 0.01f);
	TestEqual(TEXT("and not the enemy beside where it was aimed: it did not land in a radius"),
			  Line[3], 0.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRicochetStrikesNoEnemyTwiceTest,
	"Cataclysm.ProjectileRange.AShotGivenBouncesByARowStrikesNoEnemyTwiceAndStillGoesOffOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRicochetStrikesNoEnemyTwiceTest::RunTest(const FString&)
{
	using namespace CataclysmRicochetPierceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// A BOLT STATING A 2.8 M RADIUS AND NO BOUNCE, aimed 10 m along its lane. Three lanes, 60 m apart, each with its
	// user at the lane's start.
	//
	// WHERE EACH ENEMY STANDS, in the two lanes that hold five: the first 3 m along the lane from the user, the
	// second 4.5 m, the third 6 m, so each is 1.5 m from the next; the fourth 2.5 m to the side of the third, which
	// is 2.5 m from the third and 2.9 m from the second; the fifth 10 m along the lane, 4 m from the third.
	//
	// THE WEARER, carrying 2 ricochets: the bolt glances from the first and from the second and stops at the third,
	// where it goes off. That place is about 5.67 m along the lane. The first is 2.67 m from it and the second
	// 1.17 m, so BOTH ENEMIES IT GLANCED FROM STAND INSIDE THE BLAST, and a blast that did not leave them out would
	// strike each a second time. The fourth is 2.52 m from it and was never touched: only the blast can reach it.
	// The fifth is 4.33 m from it, outside.
	//
	// THE CONTROL, no row: the bolt goes off once at its first contact, about 2.67 m along the lane. The first and
	// the second, 1.83 m on, are inside; the third is 3.33 m from it, outside a blast that reaches 2.8 m and a
	// body's own 34 cm.
	const TCHAR* Bolt = TEXT("Range=10; Radius=2.8; Speed=2000");
	struct FLane
	{
		FLane(UWorld* InWorld, float LaneY)
			: User(InWorld, FVector(0.0f, LaneY, 0.0f))
		{
			Enemies.Add(MakeUnique<FBody>(InWorld, FVector(3.0f * Metre, LaneY, 0.0f)));
			Enemies.Add(MakeUnique<FBody>(InWorld, FVector(4.5f * Metre, LaneY, 0.0f)));
			Enemies.Add(MakeUnique<FBody>(InWorld, FVector(6.0f * Metre, LaneY, 0.0f)));
			Enemies.Add(MakeUnique<FBody>(InWorld, FVector(6.0f * Metre, LaneY + 2.5f * Metre, 0.0f)));
			Enemies.Add(MakeUnique<FBody>(InWorld, FVector(10.0f * Metre, LaneY, 0.0f)));
		}
		FBody User;
		TArray<TUniquePtr<FBody>> Enemies;
	};

	// WHAT ONE CONTACT TAKES: a third lane, one enemy 3 m along it, and the same bolt stating one bounce of its
	// own with no row. A shot with a bounce left strikes the enemy it touches by contact.
	FBody ContactUser(World, FVector(0.0f, 2.0f * LaneApart, 0.0f));
	FBody ContactEnemy(World, FVector(3.0f * Metre, 2.0f * LaneApart, 0.0f));
	if (!TestTrue(TEXT("set-up: the contact control's shot ran"),
			UseAndFly(ContactUser, ContactUser.Skill(ECataclysmAbilitySlot::Special,
				TEXT("Range=10; Radius=2.8; Speed=2000; Bounces=1"), AttackTags))))
	{
		return false;
	}
	const float OneContact = Pool - ContactEnemy.Health();

	FLane Control(World, 0.0f);
	if (!TestTrue(TEXT("set-up: the control's shot ran"),
			UseAndFly(Control.User, Control.User.Skill(ECataclysmAbilitySlot::Special, Bolt, AttackTags))))
	{
		return false;
	}
	const TArray<float> Once = LostBy(Control.Enemies);
	const float OneBlast = Once[0];
	if (!TestTrue(TEXT("set-up: a contact and a blast each took health"), OneContact > 0.0f && OneBlast > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("control: the blast at the first contact reaches the second enemy, once"),
			  Once[1], OneBlast, 0.01f);
	TestEqual(TEXT("control: and not the third"), Once[2], 0.0f, 0.01f);
	TestEqual(TEXT("control: nor the fourth, beside the third"), Once[3], 0.0f, 0.01f);
	TestEqual(TEXT("control: nor the fifth"), Once[4], 0.0f, 0.01f);

	FLane Wearing(World, LaneApart);
	Wearing.User.CarryFlatLine(UCataclysmProjectileSkill::ProjectileBouncesStat, 2.0f, TEXT("Type.Projectile"));
	if (!TestTrue(TEXT("the wearer's shot ran"),
			UseAndFly(Wearing.User, Wearing.User.Skill(ECataclysmAbilitySlot::Special, Bolt, AttackTags))))
	{
		return false;
	}
	const TArray<float> Lost = LostBy(Wearing.Enemies);
	TestEqual(TEXT("the first enemy, glanced from and inside the blast, lost exactly one contact"),
			  Lost[0], OneContact, 0.01f);
	TestEqual(TEXT("the second enemy, glanced from and inside the blast, lost exactly one contact"),
			  Lost[1], OneContact, 0.01f);
	TestEqual(TEXT("the third enemy, where the shot stopped, lost exactly one blast"), Lost[2], OneBlast, 0.01f);
	TestEqual(TEXT("the fourth enemy, which only the blast can reach, lost exactly one blast"),
			  Lost[3], OneBlast, 0.01f);
	TestEqual(TEXT("the fifth enemy, outside the blast, lost nothing"), Lost[4], 0.0f, 0.01f);
	const float Most = FMath::Max(OneContact, OneBlast);
	for (int32 Index = 0; Index < Lost.Num(); ++Index)
	{
		TestTrue(*FString::Printf(TEXT("enemy %d lost no more than one hit"), Index + 1),
				 Lost[Index] <= Most + 0.01f);
	}
	return true;
}

/**
 * More projectiles from a worn row. Ruled 2026-10-12 under the owner's delegation, for "Skills get +1-4 to projectile
 * count": `projectile_count` is a whole number of projectiles added to the one a projectile skill fires. They fan 10
 * degrees apart, centred on the aim. Each deals what a lone one deals. One enemy is landed on by at most one projectile
 * of one use. A skill that throws repeatedly on a timer, and one that states no speed, fire what they fired before.
 *
 * EVERY CASE HAS ITS OWN LANE, 60 m from the next, and a user at the lane's start facing along it, as the tests of
 * ricochets above. A skill used with no player controller is aimed its whole range along its user's facing, which is +X.
 * NOTHING WAITS ON A TICK: each projectile is moved by calling its own `Step`, a sixtieth of a second at a time, in
 * the order the use fired them. No enemy stands within 1 m of another or of a user.
 */
namespace CataclysmProjectileCountTest
{
	using namespace CataclysmRicochetPierceTest;

	/** A bolt that pierces, 40 cm to each side of its line, measured to a body's centre. It strikes by contact alone. */
	constexpr const TCHAR* PiercingBolt = TEXT("Range=10; Radius=0.4; Speed=2000; Pierce=99");

	/** A bolt that does not pierce: it stops at the first enemy it touches and goes off in 1 m there. */
	constexpr const TCHAR* BlastingBolt = TEXT("Range=10; Radius=1; Speed=2000");

	/** The Required Tags the row will state, as the ricochet row's. */
	constexpr const TCHAR* RowTags = TEXT("Type.Projectile");

	/** Use a skill and move nothing. False when the skill did not run. */
	bool Use(const FBody& User, UCataclysmProjectileSkill* Skill)
	{
		return Skill && User.AbilitySystem->TryActivateAbility(
			Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
	}

	/** Step one projectile until it says it has finished. */
	void FlyOne(ACataclysmProjectile* Shot)
	{
		for (int32 Steps = 0; Shot && Steps < 600 && !Shot->bFinished; ++Steps)
		{
			Shot->Step(1.0f / 60.0f);
		}
	}

	/**
	 * Step every projectile of the skill's last use, one step each in the order they were fired, until all have
	 * finished. So the first fired is the first to reach anything that stands the same distance along two paths.
	 */
	void FlyAll(const UCataclysmProjectileSkill* Skill)
	{
		for (int32 Steps = 0; Skill && Steps < 600; ++Steps)
		{
			bool bAnyFlew = false;
			for (ACataclysmProjectile* Shot : Skill->FiredThisUse)
			{
				if (Shot && !Shot->bFinished)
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

	/** Degrees between a projectile's travel and +X, the lane and the aim of every user here. */
	float YawDegreesOf(const ACataclysmProjectile* Shot)
	{
		const FVector& Travel = Shot->TravelDirection();
		return FMath::RadiansToDegrees(FMath::Atan2(Travel.Y, Travel.X));
	}

	/** How many projectiles in the world this actor fired. */
	int32 ProjectilesFiredBy(UWorld* World, const AActor* Firer)
	{
		int32 Found = 0;
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			Found += It->GetOwner() == Firer ? 1 : 0;
		}
		return Found;
	}

	/** The mana a character holds. */
	float ManaOf(const FBody& Who)
	{
		return Who.AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileCountAddsTest,
	"Cataclysm.ProjectileCount.ARowsCountIsAddedToTheOneProjectileASkillFiresAndIsRoundedToAWholeNumber",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileCountAddsTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileCountTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// HOW MANY ONE USE FIRES: a user alone in its own lane, carrying this figure on the stat under these tags, or no
	// line at all for a figure of nought. -1 when the skill could not be granted.
	int32 LanesUsed = 0;
	const auto FiredWith = [&](float Count, const TCHAR* LineTags, const TCHAR* SkillTagCell, bool& bOutRan) -> int32
	{
		FBody User(World, FVector(0.0f, LaneApart * LanesUsed++, 0.0f));
		if (Count != 0.0f)
		{
			User.CarryFlatLine(UCataclysmProjectileSkill::ProjectileCountStat, Count, LineTags);
		}
		UCataclysmProjectileSkill* Skill = User.Skill(ECataclysmAbilitySlot::Special, BlastingBolt, SkillTagCell);
		bOutRan = Use(User, Skill);
		const int32 Fired = Skill ? Skill->FiredThisUse.Num() : -1;
		const int32 InTheWorld = ProjectilesFiredBy(World, User.Actor);
		if (Fired != InTheWorld)
		{
			AddError(FString::Printf(TEXT("with %.2f on the stat the skill lists %d projectiles of its use and its "
										  "user fired %d"), Count, Fired, InTheWorld));
		}
		FlyAll(Skill);
		return Fired;
	};

	bool bRan = false;

	// CONTROL: no line. One projectile, as before this stat existed.
	const int32 Alone = FiredWith(0.0f, TEXT(""), AttackTags, bRan);
	if (!TestTrue(TEXT("set-up: the control's use ran"), bRan)
		|| !TestEqual(TEXT("control: a user with no line fires one projectile"), Alone, 1))
	{
		return false;
	}

	// THE ROW'S FOUR WHOLE ROLLS.
	for (int32 Added = 1; Added <= 4; ++Added)
	{
		const int32 Fired = FiredWith(static_cast<float>(Added), RowTags, AttackTags, bRan);
		TestTrue(*FString::Printf(TEXT("the use of a user carrying %d ran"), Added), bRan);
		TestEqual(*FString::Printf(TEXT("%d on the stat: one use fires %d projectiles"), Added, 1 + Added),
				  Fired, 1 + Added);
	}

	// THE LINE'S TAGS SCOPE IT, as they scope `projectile_bounces`. A line that names spells does not reach an attack,
	// and a line that names projectile skills does not reach a skill that does not carry that tag.
	TestEqual(TEXT("a line scoped to spells leaves an attack firing one"),
			  FiredWith(2.0f, TEXT("Type.Spell"), AttackTags, bRan), 1);
	TestTrue(TEXT("and that use ran"), bRan);
	TestEqual(TEXT("a line scoped to projectile skills leaves a skill without that tag firing one"),
			  FiredWith(2.0f, RowTags, TEXT("Type.Ranged"), bRan), 1);
	TestTrue(TEXT("and that use ran"), bRan);

	// ROUNDED TO THE NEAREST WHOLE NUMBER, a half upward, and never below nought.
	TestEqual(TEXT("1.4 on the stat rounds to 1: two projectiles"), FiredWith(1.4f, RowTags, AttackTags, bRan), 2);
	TestEqual(TEXT("1.5 on the stat rounds to 2: three projectiles"), FiredWith(1.5f, RowTags, AttackTags, bRan), 3);
	TestEqual(TEXT("2.6 on the stat rounds to 3: four projectiles"), FiredWith(2.6f, RowTags, AttackTags, bRan), 4);
	TestEqual(TEXT("0.4 on the stat rounds to nought: one projectile"), FiredWith(0.4f, RowTags, AttackTags, bRan), 1);
	TestEqual(TEXT("-3 on the stat takes nothing away: one projectile"),
			  FiredWith(-3.0f, RowTags, AttackTags, bRan), 1);
	TestTrue(TEXT("and that use ran"), bRan);

	// A SKILL NO CHARACTER HOLDS answers one, and raises no ensure for having no actor information.
	UCataclysmProjectileSkill* Loose = NewObject<UCataclysmProjectileSkill>(GetTransientPackage());
	Loose->Params = UCataclysmSkillShapes::ParseParams(BlastingBolt);
	TestEqual(TEXT("with no owner, nothing is added"), Loose->ExtraProjectilesWithRows(), 0);
	TestEqual(TEXT("and one use is one projectile"), Loose->ProjectilesOfOneUse(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileCountFanTest,
	"Cataclysm.ProjectileCount.TheProjectilesOfOneUseFlyTenDegreesApartCentredOnTheAim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileCountFanTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileCountTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// THE DEGREES FROM THE AIM OF EACH PROJECTILE OF ONE USE, lowest first. Each is also checked to start where its
	// user stands, to have the skill's whole 10 m to fly, and to carry the skill's own pierce and damage.
	int32 LanesUsed = 0;
	const auto YawsWith = [&](float Count, bool& bOutRan) -> TArray<float>
	{
		const FVector Start(0.0f, LaneApart * LanesUsed++, 0.0f);
		FBody User(World, Start);
		if (Count != 0.0f)
		{
			User.CarryFlatLine(UCataclysmProjectileSkill::ProjectileCountStat, Count, RowTags);
		}
		UCataclysmProjectileSkill* Skill = User.Skill(ECataclysmAbilitySlot::Special, PiercingBolt, AttackTags);
		bOutRan = Use(User, Skill);
		TArray<float> Yaws;
		if (!Skill)
		{
			return Yaws;
		}
		for (const ACataclysmProjectile* Shot : Skill->FiredThisUse)
		{
			if (!Shot)
			{
				continue;
			}
			Yaws.Add(YawDegreesOf(Shot));
			TestEqual(*FString::Printf(TEXT("%.0f added: each projectile starts where its user stands"), Count),
					  FVector::Dist(Shot->StartedAt, Start), 0.0, 0.01);
			TestEqual(*FString::Printf(TEXT("%.0f added: each has the skill's whole 10 m to fly"), Count),
					  Shot->RemainingRangeCm, 10.0f * Metre, 0.5f);
			TestEqual(*FString::Printf(TEXT("%.0f added: each carries the skill's own pierce"), Count),
					  Shot->PiercesLeft, 99);
			TestEqual(*FString::Printf(TEXT("%.0f added: each deals the skill's own percent of weapon damage"), Count),
					  Shot->DamagePercentOfAHit(), 100.0f, 0.01f);
		}
		Yaws.Sort();
		FlyAll(Skill);
		return Yaws;
	};

	const auto ExpectFan = [&](const TCHAR* What, const TArray<float>& Yaws, const TArray<float>& Wanted)
	{
		if (!TestEqual(*FString::Printf(TEXT("%s: how many are in the air"), What), Yaws.Num(), Wanted.Num()))
		{
			return;
		}
		for (int32 Index = 0; Index < Wanted.Num(); ++Index)
		{
			TestEqual(*FString::Printf(TEXT("%s: projectile %d of %d flies this many degrees from the aim"), What,
									   Index + 1, Wanted.Num()),
					  Yaws[Index], Wanted[Index], 0.01f);
		}
	};

	bool bRan = false;

	// CONTROL: a user with no line. One projectile, along the aim.
	const TArray<float> Alone = YawsWith(0.0f, bRan);
	if (!TestTrue(TEXT("set-up: the control's use ran"), bRan)
		|| !TestEqual(TEXT("set-up: and fired one projectile"), Alone.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("control: a lone projectile flies along the aim"), Alone[0], 0.0f, 0.001f);

	// AN EVEN NUMBER IN THE AIR: none flies along the aim.
	ExpectFan(TEXT("1 added, two in the air"), YawsWith(1.0f, bRan), {-5.0f, 5.0f});
	TestTrue(TEXT("the use of a user carrying 1 ran"), bRan);
	ExpectFan(TEXT("3 added, four in the air"), YawsWith(3.0f, bRan), {-15.0f, -5.0f, 5.0f, 15.0f});
	TestTrue(TEXT("the use of a user carrying 3 ran"), bRan);

	// AN ODD NUMBER IN THE AIR: the middle one flies along the aim.
	ExpectFan(TEXT("2 added, three in the air"), YawsWith(2.0f, bRan), {-10.0f, 0.0f, 10.0f});
	TestTrue(TEXT("the use of a user carrying 2 ran"), bRan);
	ExpectFan(TEXT("4 added, five in the air"), YawsWith(4.0f, bRan), {-20.0f, -10.0f, 0.0f, 10.0f, 20.0f});
	TestTrue(TEXT("the use of a user carrying 4 ran"), bRan);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileCountFullDamageTest,
	"Cataclysm.ProjectileCount.EachProjectileOfAUseDealsWhatALoneProjectileDeals",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileCountFullDamageTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileCountTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// CONTROL: a user with no line, and one enemy 9 m along the aim. The piercing bolt strikes it by contact.
	FBody ControlUser(World, FVector::ZeroVector);
	FBody ControlEnemy(World, FVector(9.0f * Metre, 0.0f, 0.0f));
	UCataclysmProjectileSkill* ControlSkill =
		ControlUser.Skill(ECataclysmAbilitySlot::Special, PiercingBolt, AttackTags);
	if (!TestTrue(TEXT("set-up: the control's use ran"), Use(ControlUser, ControlSkill)))
	{
		return false;
	}
	FlyAll(ControlSkill);
	const float OneHit = Pool - ControlEnemy.Health();
	if (!TestTrue(TEXT("set-up: the control's enemy lost health"), OneHit > 0.0f))
	{
		return false;
	}

	// THE WEARER, carrying 1: two projectiles, 5 degrees to either side of the aim. TWO ENEMIES, each 9 m from the
	// user along one of the two paths: 8.97 m along the lane and 78 cm to either side of it, so 1.57 m from each
	// other. Each stands 1.56 m from the other projectile's path, which reaches 40 cm, so each is touched by one
	// projectile and never by the other.
	const float LaneY = LaneApart;
	const float Along = 9.0f * Metre * FMath::Cos(FMath::DegreesToRadians(5.0f));
	const float Aside = 9.0f * Metre * FMath::Sin(FMath::DegreesToRadians(5.0f));
	FBody Wearer(World, FVector(0.0f, LaneY, 0.0f));
	FBody Left(World, FVector(Along, LaneY - Aside, 0.0f));
	FBody Right(World, FVector(Along, LaneY + Aside, 0.0f));
	Wearer.CarryFlatLine(UCataclysmProjectileSkill::ProjectileCountStat, 1.0f, RowTags);
	UCataclysmProjectileSkill* Skill = Wearer.Skill(ECataclysmAbilitySlot::Special, PiercingBolt, AttackTags);
	if (!TestTrue(TEXT("the wearer's use ran"), Use(Wearer, Skill))
		|| !TestEqual(TEXT("set-up: and fired two projectiles"), Skill->FiredThisUse.Num(), 2))
	{
		return false;
	}
	FlyAll(Skill);

	TestEqual(TEXT("the enemy in one projectile's path lost what a lone projectile takes"),
			  Pool - Left.Health(), OneHit, 0.01f);
	TestEqual(TEXT("and the enemy in the other's path lost the same"), Pool - Right.Health(), OneHit, 0.01f);
	for (const ACataclysmProjectile* Shot : Skill->FiredThisUse)
	{
		if (TestNotNull(TEXT("a projectile of the use"), Shot))
		{
			TestEqual(TEXT("each projectile struck one enemy, so neither enemy's loss came from both"),
					  Shot->EnemiesHit, 1);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileCountOneHitTest,
	"Cataclysm.ProjectileCount.OneEnemyInThePathOfTwoProjectilesOfOneUseTakesOneHitAndTheNextUseHitsItAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileCountOneHitTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileCountTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// THE ENEMY STANDS 2 M ALONG THE AIM. Two projectiles 5 degrees to either side of the aim each pass 17 cm from
	// its centre, inside the 40 cm either reaches.
	const FVector Place(2.0f * Metre, 0.0f, 0.0f);

	// SET-UP, READ FIRST: a lone shot fired by hand along each of the two paths, by no skill, touches an enemy
	// standing there. So in the cases below both projectiles reach the enemy, and one hit is the rule's doing.
	for (const float Degrees : {-5.0f, 5.0f})
	{
		const FVector Lane(0.0f, LaneApart * (Degrees < 0.0f ? 6.0f : 7.0f), 0.0f);
		FBody Firer(World, Lane);
		FBody Target(World, Lane + Place);
		const FVector Aim = Lane + FVector(10.0f * Metre * FMath::Cos(FMath::DegreesToRadians(Degrees)),
										   10.0f * Metre * FMath::Sin(FMath::DegreesToRadians(Degrees)), 0.0f);
		ACataclysmProjectile* Lone = ACataclysmProjectile::Fire(
			Firer.Actor, Lane, Aim, /*InRadiusCm=*/40.0f, /*InSpeed=*/2000.0f, /*InPierce=*/99,
			/*bInReturns=*/false, /*InDamagePercent=*/100.0f,
			UCataclysmSkillShapes::TagsFromCell(AttackTags), /*bInBurns=*/false);
		if (!TestNotNull(TEXT("set-up: a lone shot"), Lone))
		{
			return false;
		}
		FlyOne(Lone);
		if (!TestEqual(*FString::Printf(TEXT("set-up: a lone shot %.0f degrees from the aim touches an enemy 2 m "
											 "along the aim"), Degrees), Lone->EnemiesHit, 1))
		{
			return false;
		}
	}

	// A PIERCING BOLT. Control: a user with no line; its one projectile strikes the enemy once.
	FBody ControlUser(World, FVector::ZeroVector);
	FBody ControlEnemy(World, Place);
	UCataclysmProjectileSkill* ControlSkill =
		ControlUser.Skill(ECataclysmAbilitySlot::Special, PiercingBolt, AttackTags);
	if (!TestTrue(TEXT("set-up: the control's use ran"), Use(ControlUser, ControlSkill)))
	{
		return false;
	}
	FlyAll(ControlSkill);
	const float OneHit = Pool - ControlEnemy.Health();
	if (!TestTrue(TEXT("set-up: the control's enemy lost health"), OneHit > 0.0f))
	{
		return false;
	}

	// THE WEARER, carrying 1, with no cooldown so the same skill can be used twice.
	const FVector WearerLane(0.0f, LaneApart, 0.0f);
	FBody Wearer(World, WearerLane);
	FBody Enemy(World, WearerLane + Place);
	Wearer.CarryFlatLine(UCataclysmProjectileSkill::ProjectileCountStat, 1.0f, RowTags);
	UCataclysmProjectileSkill* Skill = Wearer.Skill(ECataclysmAbilitySlot::Special, PiercingBolt, AttackTags);
	if (!TestNotNull(TEXT("the wearer's skill"), Skill))
	{
		return false;
	}
	Skill->CooldownOverride = 0.0f;
	if (!TestTrue(TEXT("the wearer's first use ran"), Use(Wearer, Skill))
		|| !TestEqual(TEXT("set-up: and fired two projectiles"), Skill->FiredThisUse.Num(), 2))
	{
		return false;
	}
	FlyAll(Skill);
	const float AfterOne = Pool - Enemy.Health();
	TestEqual(TEXT("one enemy in the path of both projectiles of one use lost one hit and not two"),
			  AfterOne, OneHit, 0.01f);
	TestEqual(TEXT("the projectile that reached it first struck it"), Skill->FiredThisUse[0]->EnemiesHit, 1);
	TestEqual(TEXT("and the other struck nothing"), Skill->FiredThisUse[1]->EnemiesHit, 0);
	TestFalse(TEXT("the use is over once both have finished"), Skill->IsActive());

	// THE NEXT USE HITS IT AGAIN: what one use landed on is not kept for the next.
	if (!TestTrue(TEXT("the wearer's second use ran"), Use(Wearer, Skill))
		|| !TestEqual(TEXT("set-up: and fired two projectiles"), Skill->FiredThisUse.Num(), 2))
	{
		return false;
	}
	FlyAll(Skill);
	TestEqual(TEXT("the second use took one more hit from the same enemy, and not two more"),
			  Pool - Enemy.Health() - AfterOne, OneHit, 0.01f);

	// A BOLT THAT DOES NOT PIERCE. Control: with no line it stops at the enemy and goes off there, once.
	const FVector BlastControlLane(0.0f, 2.0f * LaneApart, 0.0f);
	FBody BlastControlUser(World, BlastControlLane);
	FBody BlastControlEnemy(World, BlastControlLane + Place);
	UCataclysmProjectileSkill* BlastControlSkill =
		BlastControlUser.Skill(ECataclysmAbilitySlot::Special, BlastingBolt, AttackTags);
	if (!TestTrue(TEXT("set-up: the blast control's use ran"), Use(BlastControlUser, BlastControlSkill)))
	{
		return false;
	}
	FlyAll(BlastControlSkill);
	const float OneBlast = Pool - BlastControlEnemy.Health();
	if (!TestTrue(TEXT("set-up: the blast control's enemy lost health"), OneBlast > 0.0f))
	{
		return false;
	}

	// THE WEARER OF 1: the first projectile stops at the enemy and goes off. The second passes through that enemy
	// and flies the skill's whole 10 m, where it goes off and reaches nothing.
	const FVector BlastLane(0.0f, 3.0f * LaneApart, 0.0f);
	FBody BlastWearer(World, BlastLane);
	FBody BlastEnemy(World, BlastLane + Place);
	BlastWearer.CarryFlatLine(UCataclysmProjectileSkill::ProjectileCountStat, 1.0f, RowTags);
	UCataclysmProjectileSkill* BlastSkill =
		BlastWearer.Skill(ECataclysmAbilitySlot::Special, BlastingBolt, AttackTags);
	if (!TestTrue(TEXT("the blast wearer's use ran"), Use(BlastWearer, BlastSkill))
		|| !TestEqual(TEXT("set-up: and fired two projectiles"), BlastSkill->FiredThisUse.Num(), 2))
	{
		return false;
	}
	FlyAll(BlastSkill);
	TestEqual(TEXT("one enemy in the path of two projectiles that do not pierce lost one blast and not two"),
			  Pool - BlastEnemy.Health(), OneBlast, 0.01f);
	TestEqual(TEXT("the first projectile stopped at the enemy and struck it"),
			  BlastSkill->FiredThisUse[0]->EnemiesHit, 1);
	TestEqual(TEXT("the second struck nothing"), BlastSkill->FiredThisUse[1]->EnemiesHit, 0);
	TestEqual(TEXT("and was not stopped by the enemy: it flew the skill's whole 10 m"),
			  static_cast<float>(FVector::Dist2D(BlastSkill->FiredThisUse[1]->StartedAt,
												 BlastSkill->FiredThisUse[1]->FurthestReached)),
			  10.0f * Metre, 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileCountLeavesOthersTest,
	"Cataclysm.ProjectileCount.ARackFansEachThrowAndASkillThatStatesNoSpeedFiresWhatItFiredBefore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileCountLeavesOthersTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileCountTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// A RACK OF THREE, one throw each half second, at one enemy 3 m away. The first throw leaves at once; the test
	// asks for the other two by hand, as the rack's own tests do, and the third ends the skill. What is counted is
	// the projectiles the user fired, in the world.
	//
	// EACH THROW OF A RACK IS FANNED AS ONE THROW OF A SKILL THAT THROWS ONCE IS. Issue #3098, ruled by the
	// coordinating session 2026-12-05, replacing for racks the 2026-10-12 ruling that a rack fires one at a time: the
	// projectiles a row adds reach every throw. THE CONTROL, a rack carrying no row, throws exactly what it threw
	// before, one a throw.
	const TCHAR* Rack = TEXT("Range=10; Radius=1; Speed=2000; Count=3; Interval=0.5");
	int32 LanesUsed = 0;
	const auto ThrownByARack = [&](float Count, int32& OutAfterTheFirst, bool& bOutRan) -> int32
	{
		const FVector Lane(0.0f, LaneApart * LanesUsed++, 0.0f);
		FBody User(World, Lane);
		FBody Enemy(World, Lane + FVector(3.0f * Metre, 0.0f, 0.0f));
		if (Count != 0.0f)
		{
			User.CarryFlatLine(UCataclysmProjectileSkill::ProjectileCountStat, Count, RowTags);
		}
		UCataclysmProjectileSkill* Skill = User.Skill(ECataclysmAbilitySlot::Special, Rack, AttackTags);
		bOutRan = Use(User, Skill);
		OutAfterTheFirst = ProjectilesFiredBy(World, User.Actor);
		if (Skill)
		{
			Skill->ThrowOne();
			Skill->ThrowOne();
			TestEqual(*FString::Printf(TEXT("%.0f on the stat: the rack counts three throws"), Count),
					  Skill->ThrowsMade, 3);
			TestEqual(*FString::Printf(TEXT("%.0f on the stat: the rack lists no projectile of a fanned use"), Count),
					  Skill->FiredThisUse.Num(), 0);
			TestEqual(*FString::Printf(TEXT("%.0f on the stat: one use of a rack is still one throw at a time"), Count),
					  Skill->ProjectilesOfOneUse(), 1);
			TestEqual(*FString::Printf(TEXT("%.0f on the stat: and each throw is one projectile and the row's"), Count),
					  Skill->ProjectilesOfOneThrow(), 1 + FMath::RoundToInt(Count));
		}
		return ProjectilesFiredBy(World, User.Actor);
	};

	bool bRan = false;
	int32 ControlFirst = 0;
	const int32 ControlThrown = ThrownByARack(0.0f, ControlFirst, bRan);
	if (!TestTrue(TEXT("set-up: the control's rack ran"), bRan)
		|| !TestEqual(TEXT("control: a rack's first throw is one projectile"), ControlFirst, 1)
		|| !TestEqual(TEXT("control: a rack of three throws three"), ControlThrown, 3))
	{
		return false;
	}
	int32 WearerFirst = 0;
	const int32 WearerThrown = ThrownByARack(4.0f, WearerFirst, bRan);
	TestTrue(TEXT("the wearer's rack ran"), bRan);
	TestEqual(TEXT("carrying 4, a rack's first throw is five projectiles"), WearerFirst, 5);
	TestEqual(TEXT("and a rack of three throws fifteen"), WearerThrown, 15);

	// A BEAM, WHICH STATES NO SPEED, aimed 10 m along its lane with a 2 m radius, and one enemy where it is aimed.
	// It lands once and puts nothing in the air.
	const TCHAR* Beam = TEXT("Range=10; Radius=2; Speed=0");
	const auto LostToABeam = [&](float Count, bool& bOutRan) -> float
	{
		const FVector Lane(0.0f, LaneApart * LanesUsed++, 0.0f);
		FBody User(World, Lane);
		FBody Enemy(World, Lane + FVector(10.0f * Metre, 0.0f, 0.0f));
		if (Count != 0.0f)
		{
			User.CarryFlatLine(UCataclysmProjectileSkill::ProjectileCountStat, Count, RowTags);
		}
		UCataclysmProjectileSkill* Skill = User.Skill(ECataclysmAbilitySlot::Special, Beam, AttackTags);
		bOutRan = Use(User, Skill);
		if (Skill)
		{
			TestEqual(*FString::Printf(TEXT("%.0f on the stat: a beam lands once"), Count), Skill->Landings, 1);
			TestEqual(*FString::Printf(TEXT("%.0f on the stat: a beam lists no projectile"), Count),
					  Skill->FiredThisUse.Num(), 0);
		}
		TestEqual(*FString::Printf(TEXT("%.0f on the stat: a beam puts no projectile in the world"), Count),
				  ProjectilesFiredBy(World, User.Actor), 0);
		return Pool - Enemy.Health();
	};

	const float ControlLost = LostToABeam(0.0f, bRan);
	if (!TestTrue(TEXT("set-up: the control's beam ran"), bRan)
		|| !TestTrue(TEXT("set-up: and the enemy where it was aimed lost health"), ControlLost > 0.0f))
	{
		return false;
	}
	const float WearerLost = LostToABeam(4.0f, bRan);
	TestTrue(TEXT("the wearer's beam ran"), bRan);
	TestEqual(TEXT("carrying 4, a beam takes from the enemy what the control's took, once"),
			  WearerLost, ControlLost, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileCountOneUseTest,
	"Cataclysm.ProjectileCount.AUseOfSeveralProjectilesCostsOnceIsAnnouncedOnceAndEndsWhenTheLastFinishes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileCountOneUseTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileCountTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// EVERY PAID USE IS ANNOUNCED ONCE, by `UCataclysmCombatEvents::NoteSkillUsed`. A player character answers each
	// announcement by raising `attack_use` once on its own rows. The users here are not player characters, so what
	// is counted is the announcement.
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	if (!TestNotNull(TEXT("the world's combat events"), Events))
	{
		return false;
	}
	int32 UsesAnnounced = 0;
	const FDelegateHandle Listening = Events->OnSkillUsed.AddLambda(
		[&UsesAnnounced](const FCataclysmSkillUsedNotice&) { ++UsesAnnounced; });
	ON_SCOPE_EXIT { Events->OnSkillUsed.Remove(Listening); };

	// CONTROL: a user with no line. One use costs some mana, is announced once, and is over when its one projectile
	// finishes.
	FBody ControlUser(World, FVector::ZeroVector);
	UCataclysmProjectileSkill* ControlSkill =
		ControlUser.Skill(ECataclysmAbilitySlot::Special, BlastingBolt, AttackTags);
	if (!TestNotNull(TEXT("the control's skill"), ControlSkill))
	{
		return false;
	}
	ControlSkill->ManaCostOverride = 40.0f;
	const float ControlManaBefore = ManaOf(ControlUser);
	if (!TestTrue(TEXT("set-up: the control's use ran"), Use(ControlUser, ControlSkill)))
	{
		return false;
	}
	const float ControlCost = ControlManaBefore - ManaOf(ControlUser);
	if (!TestTrue(TEXT("set-up: the control's use cost mana"), ControlCost > 0.0f)
		|| !TestEqual(TEXT("control: one use is announced once"), UsesAnnounced, 1)
		|| !TestEqual(TEXT("set-up: the control fired one projectile"), ControlSkill->FiredThisUse.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("control: the skill is running while its projectile flies"), ControlSkill->IsActive());
	FlyAll(ControlSkill);
	TestFalse(TEXT("control: and is over when that projectile has finished"), ControlSkill->IsActive());
	TestEqual(TEXT("control: one projectile finishing is one landing"), ControlSkill->Landings, 1);

	// THE WEARER, carrying 2: three projectiles. The same cost, once; one announcement; and the skill runs until the
	// third of them has finished.
	FBody Wearer(World, FVector(0.0f, LaneApart, 0.0f));
	Wearer.CarryFlatLine(UCataclysmProjectileSkill::ProjectileCountStat, 2.0f, RowTags);
	UCataclysmProjectileSkill* Skill = Wearer.Skill(ECataclysmAbilitySlot::Special, BlastingBolt, AttackTags);
	if (!TestNotNull(TEXT("the wearer's skill"), Skill))
	{
		return false;
	}
	Skill->ManaCostOverride = 40.0f;
	const float ManaBefore = ManaOf(Wearer);
	const int32 AnnouncedBefore = UsesAnnounced;
	if (!TestTrue(TEXT("the wearer's use ran"), Use(Wearer, Skill))
		|| !TestEqual(TEXT("set-up: and fired three projectiles"), Skill->FiredThisUse.Num(), 3))
	{
		return false;
	}
	TestEqual(TEXT("a use of three projectiles costs what a use of one costs"),
			  ManaBefore - ManaOf(Wearer), ControlCost, 0.01f);
	TestEqual(TEXT("and is announced once"), UsesAnnounced - AnnouncedBefore, 1);

	ACataclysmProjectile* First = Skill->FiredThisUse[0];
	ACataclysmProjectile* Second = Skill->FiredThisUse[1];
	ACataclysmProjectile* Third = Skill->FiredThisUse[2];
	TestTrue(TEXT("the first fired is the one the skill names as in flight"), Skill->InFlight.Get() == First);

	FlyOne(First);
	TestTrue(TEXT("set-up: the first projectile has finished"), First->bFinished);
	TestTrue(TEXT("with one of three finished the skill is still running"), Skill->IsActive());
	TestEqual(TEXT("and has counted one landing"), Skill->Landings, 1);
	TestTrue(TEXT("and names the second as in flight"), Skill->InFlight.Get() == Second);
	TestFalse(TEXT("and a hit does not cut it short, as with one shot in the air"), Skill->CanBeInterruptedByAHit());

	// OUT OF ORDER: the third before the second.
	FlyOne(Third);
	TestTrue(TEXT("set-up: the third projectile has finished"), Third->bFinished);
	TestTrue(TEXT("with two of three finished the skill is still running"), Skill->IsActive());
	TestEqual(TEXT("and has counted two landings"), Skill->Landings, 2);
	TestTrue(TEXT("and still names the second as in flight"), Skill->InFlight.Get() == Second);

	FlyOne(Second);
	TestTrue(TEXT("set-up: the second projectile has finished"), Second->bFinished);
	TestFalse(TEXT("when the last of the three has finished the skill is over"), Skill->IsActive());
	TestEqual(TEXT("having counted three landings"), Skill->Landings, 3);
	TestTrue(TEXT("and naming nothing as in flight"), Skill->InFlight.Get() == nullptr);
	return true;
}

// ==========================================================================
// Issue #3098: every projectile a use makes leaves what a finished shot leaves, and lays what its row states
// ==========================================================================

/**
 * WHAT A ROW ADDS REACHES EVERY INSTANCE A USE MAKES. Ruled by the coordinating session 2026-12-05 under the owner's rule
 * that "Things need to be able to be combined": each throw of a rack is fanned as a single throw is, each shot of a rack
 * leaves the ground or row zone a finished shot leaves, a rack that puts nothing in the air lays its row's ailment
 * through the shared blow, a scattered rack throws a point for each projectile, and a flown shot rolls its row's ailment
 * chance and lays its War marks. One enemy is still struck by at most one projectile of one throw.
 */
namespace CataclysmEveryInstanceTest
{
	using namespace CataclysmProjectileCountTest;

	/** A rack of three, one throw each half second, that stops at the first enemy and goes off in 1 m there. */
	constexpr const TCHAR* EveryInstanceRack = TEXT("Range=10; Radius=1; Speed=2000; Count=3; Interval=0.5");

	/** One flat line of a stat, as a row's. */
	struct FEveryInstanceLine
	{
		const TCHAR* Stat;
		float Value;
	};

	/** Replace the stat lines with one flat line of each stat named, as rows scoped by `RowTags`. */
	void EveryInstanceCarry(const FBody& Who, const TArray<FEveryInstanceLine>& Lines)
	{
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const FEveryInstanceLine& Each : Lines)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Each.Value;
			Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(RowTags);
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Each.Stat));
			Line.Base = 0.0f;
			Line.Modifiers = {Row};
		}
		Who.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
	}

	/** Step every projectile this actor fired, a rack's included, until all have finished. */
	void EveryInstanceFlyAllOf(UWorld* World, const AActor* Firer)
	{
		for (int32 Steps = 0; Steps < 600; ++Steps)
		{
			bool bAnyFlew = false;
			for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
			{
				if (It->GetOwner() == Firer && !It->bFinished)
				{
					It->Step(1.0f / 60.0f);
					bAnyFlew = true;
				}
			}
			if (!bAnyFlew)
			{
				return;
			}
		}
	}

	/** How many ground zones stand in the world. */
	int32 EveryInstanceZones(UWorld* World)
	{
		int32 Found = 0;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			Found += IsValid(*It) ? 1 : 0;
		}
		return Found;
	}

	/**
	 * How many zones were laid in the world: each standing zone, and each earlier zone one of them took over. One
	 * skill's zones that land inside one another merge (ruled 2026-12-06), so a count of the standing zones no longer
	 * says how many shots left one.
	 */
	int32 EveryInstanceZonesLaid(UWorld* World)
	{
		int32 Laid = 0;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			Laid += IsValid(*It) ? 1 + It->MergesTaken : 0;
		}
		return Laid;
	}

	/** Whether the creature carries the ailment named. */
	bool EveryInstanceCarries(const AActor* Creature, const TCHAR* Ailment)
	{
		const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindNamed(Ailment);
		return Kind && UCataclysmSkillEffects::HasTag(Creature,
			FGameplayTag::RequestGameplayTag(FName(Kind->TagName), /*ErrorIfNotFound=*/false));
	}

	/** Pins `Cataclysm.SkillAilmentRoll`, the draw a row's `AilmentChance` is compared with, and unpins it after. */
	struct FEveryInstanceAilmentRoll
	{
		explicit FEveryInstanceAilmentRoll(float Roll)
			: Variable(IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.SkillAilmentRoll")))
		{
			if (Variable)
			{
				Variable->Set(Roll, ECVF_SetByConsole);
			}
		}
		~FEveryInstanceAilmentRoll()
		{
			if (Variable)
			{
				Variable->Set(-1.0f, ECVF_SetByConsole);
			}
		}
		IConsoleVariable* Variable = nullptr;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEveryRackShotLeavesItsZoneTest,
	"Cataclysm.ProjectileCount.EachShotOfARackLeavesTheZoneARowGivesItAndTheRowsCombine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEveryRackShotLeavesItsZoneTest::RunTest(const FString&)
{
	using namespace CataclysmEveryInstanceTest;

	// A RACK OF THREE THROWN WHOLE at one enemy 3 m away, every shot flown until it finishes, and the zones counted. The
	// row's zone is `zone_at_impact_seconds`, "Your spells leave a persistent AOE zone at the impact point", which until
	// 2026-12-05 no rack's axe left. THE CONTROL is the same rack carrying no row: no zone. And carrying only the count,
	// no zone: the count adds projectiles and nothing else.
	//
	// THE ZONES LAID ARE COUNTED, NOT THE ZONES STANDING, since one skill's zones that land inside one another merge
	// (ruled 2026-12-06). Each single shot stops at one point before the enemy, so the three axes' zones merge into one.
	// The count's fanned side shots stop at the enemy too: they pass 0.52 m off it at 3 m, and a shot's 0.4 m body
	// reaches the enemy's 0.34 m sphere from 0.74 m off. So all nine zones are laid within about a metre of one another,
	// inside a 1.5 m zone, and stand as one.
	int32 Standing = -1;
	const auto ZonesLeft = [this, &Standing](const TArray<FEveryInstanceLine>& Lines, int32& OutThrown) -> int32
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FBody User(World, FVector::ZeroVector);
		FBody Enemy(World, FVector(3.0f * Metre, 0.0f, 0.0f));
		EveryInstanceCarry(User, Lines);
		UCataclysmProjectileSkill* Skill = User.Skill(ECataclysmAbilitySlot::Special, EveryInstanceRack, AttackTags);
		if (!TestTrue(TEXT("set-up: the rack ran"), Use(User, Skill)))
		{
			return -1;
		}
		Skill->ThrowOne();
		Skill->ThrowOne();
		OutThrown = ProjectilesFiredBy(World, User.Actor);
		EveryInstanceFlyAllOf(World, User.Actor);
		Standing = EveryInstanceZones(World);
		return EveryInstanceZonesLaid(World);
	};

	const TCHAR* Zone = UCataclysmDamageCalculation::ZoneAtImpactSecondsStat;
	const TCHAR* Count = UCataclysmProjectileSkill::ProjectileCountStat;
	int32 Thrown = 0;
	TestEqual(TEXT("control: a rack carrying no row leaves no zone"), ZonesLeft({}, Thrown), 0);
	TestEqual(TEXT("control: and threw three"), Thrown, 3);
	TestEqual(TEXT("carrying the zone row, each of the three axes leaves one"), ZonesLeft({{Zone, 3.0f}}, Thrown), 3);
	TestEqual(TEXT("and it threw three"), Thrown, 3);
	TestEqual(TEXT("and the three, laid at one point, stand as one merged zone"), Standing, 1);
	TestEqual(TEXT("carrying the count alone, no zone"), ZonesLeft({{Count, 2.0f}}, Thrown), 0);
	TestEqual(TEXT("and it threw nine"), Thrown, 9);
	TestEqual(TEXT("carrying both, every one of the nine axes leaves one: the rows combine"),
			  ZonesLeft({{Zone, 3.0f}, {Count, 2.0f}}, Thrown), 9);
	TestEqual(TEXT("and it threw nine"), Thrown, 9);
	TestEqual(TEXT("and the nine, every one stopped at the enemy, stand as one merged zone"), Standing, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmARackWithNoSpeedLaysItsAilmentTest,
	"Cataclysm.ProjectileCount.ARackThatPutsNothingInTheAirLaysItsRowsAilmentThroughTheSharedBlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmARackWithNoSpeedLaysItsAilmentTest::RunTest(const FString&)
{
	using namespace CataclysmEveryInstanceTest;

	// A RACK THAT STATES NO SPEED AND SCATTERS OVER NO AREA strikes its target at once. Until 2026-12-05 it called
	// `ApplyHit` by hand and laid nothing its row states; now it strikes through `HitTargets`, as every other blow a skill
	// deals at once. THE CONTROL is the same rack stating no ailment: the enemy is struck and not poisoned.
	const auto Poisoned = [this](const TCHAR* Row, float& OutLost) -> bool
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
		FBody User(World, FVector::ZeroVector);
		FBody Enemy(World, FVector(3.0f * Metre, 0.0f, 0.0f));
		UCataclysmProjectileSkill* Skill = User.Skill(ECataclysmAbilitySlot::Special, Row, AttackTags);
		if (!TestTrue(TEXT("set-up: the rack ran"), Use(User, Skill)))
		{
			return false;
		}
		TestEqual(TEXT("set-up: its first throw went at once"), Skill->ThrowsMade, 1);
		TestEqual(TEXT("and put nothing in the air"), ProjectilesFiredBy(World, User.Actor), 0);
		OutLost = Pool - Enemy.Health();
		return EveryInstanceCarries(Enemy.Actor, TEXT("Poison"));
	};

	float Lost = 0.0f;
	TestTrue(TEXT("a rack with no speed stating Ailment=Poison poisons what it strikes"),
			 Poisoned(TEXT("Range=10; Radius=1; Speed=0; Count=3; Interval=0.5; Ailment=Poison"), Lost));
	TestTrue(TEXT("and struck it"), Lost > 0.0f);
	TestFalse(TEXT("control: the same rack stating no ailment poisons nothing"),
			  Poisoned(TEXT("Range=10; Radius=1; Speed=0; Count=3; Interval=0.5"), Lost));
	TestTrue(TEXT("control: and struck it"), Lost > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAScatteredRackThrowsAPointPerProjectileTest,
	"Cataclysm.ProjectileCount.AScatteredRackThrowsAPointForEachProjectileAndEachLeavesItsZone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAScatteredRackThrowsAPointPerProjectileTest::RunTest(const FString&)
{
	using namespace CataclysmEveryInstanceTest;

	// A RACK OF THREE SCATTERED OVER A 6 M AREA AT MOST 5 M AWAY, as Artillery Barrage scatters its eighteen, each point
	// striking 15 m round itself, so every point of every throw reaches the one enemy 3 m from the user. Thrown whole and
	// the zones counted, and the enemy's loss after the first throw alone.
	const auto Thrown = [this](const TArray<FEveryInstanceLine>& Lines, int32& OutPerThrow, float& OutLostToOne)
		-> int32
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
		FBody User(World, FVector::ZeroVector);
		FBody Enemy(World, FVector(3.0f * Metre, 0.0f, 0.0f));
		EveryInstanceCarry(User, Lines);
		UCataclysmProjectileSkill* Skill = User.Skill(ECataclysmAbilitySlot::Special,
			TEXT("Range=5; Radius=15; Speed=0; Count=3; Interval=0.5; ScatterRadius=6"), AttackTags);
		if (!TestTrue(TEXT("set-up: the rack ran"), Use(User, Skill)))
		{
			return -1;
		}
		OutPerThrow = Skill->ProjectilesOfOneThrow();
		OutLostToOne = Pool - Enemy.Health();
		Skill->ThrowOne();
		Skill->ThrowOne();
		TestEqual(TEXT("set-up: it threw three"), Skill->ThrowsMade, 3);
		TestEqual(TEXT("and put nothing in the air"), ProjectilesFiredBy(World, User.Actor), 0);
		return EveryInstanceZones(World);
	};

	const TCHAR* Zone = UCataclysmDamageCalculation::ZoneAtImpactSecondsStat;
	const TCHAR* Count = UCataclysmProjectileSkill::ProjectileCountStat;
	int32 PerThrow = 0;
	float ControlLost = 0.0f;
	TestEqual(TEXT("control: a scattered rack carrying no row leaves no zone"), Thrown({}, PerThrow, ControlLost), 0);
	TestEqual(TEXT("control: one point a throw"), PerThrow, 1);
	if (!TestTrue(TEXT("set-up: control: the first throw struck the enemy"), ControlLost > 0.0f))
	{
		return false;
	}
	float Lost = 0.0f;
	TestEqual(TEXT("carrying the zone row, each of the three points leaves one"), Thrown({{Zone, 3.0f}}, PerThrow, Lost), 3);
	TestEqual(TEXT("carrying the zone row and a count of 2, each of the nine points leaves one"),
			  Thrown({{Zone, 3.0f}, {Count, 2.0f}}, PerThrow, Lost), 9);
	TestEqual(TEXT("three points a throw"), PerThrow, 3);
	TestEqual(TEXT("and an enemy every point of the first throw reached was struck once by that throw, not three times"),
			  Lost, ControlLost, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAFlownShotRollsItsChanceAndLaysItsMarksTest,
	"Cataclysm.ProjectileCount.AFlownShotRollsItsRowsAilmentChanceAndLaysItsMarks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAFlownShotRollsItsChanceAndLaysItsMarksTest::RunTest(const FString&)
{
	using namespace CataclysmEveryInstanceTest;

	// ONE SHOT FLOWN INTO ONE ENEMY 3 M AWAY. Until 2026-12-05 a flown shot laid its row's ailment certainly and at one,
	// whatever `AilmentChance` said, and laid none of the War marks: Thrown Axe's "40% chance to begin bleeding" bled
	// every time, and Catapult Stone's "shattering armor ... by 25%" reached nothing it flew into.
	const auto Flown = [this](const TCHAR* Row, float Roll, float& OutArmourRemoved) -> bool
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
		const FEveryInstanceAilmentRoll Pinned(Roll);
		FBody User(World, FVector::ZeroVector);
		FBody Enemy(World, FVector(3.0f * Metre, 0.0f, 0.0f));
		UCataclysmProjectileSkill* Skill = User.Skill(ECataclysmAbilitySlot::Special, Row, AttackTags);
		if (!TestTrue(TEXT("set-up: the shot ran"), Use(User, Skill)))
		{
			return false;
		}
		FlyAll(Skill);
		TestTrue(TEXT("set-up: it struck the enemy"), Pool - Enemy.Health() > 0.0f);
		OutArmourRemoved = Enemy.AbilitySystem->ArmourRemovedPercentNow();
		return EveryInstanceCarries(Enemy.Actor, TEXT("Bleed"));
	};

	float Armour = 0.0f;
	TestFalse(TEXT("AilmentChance=40 with the roll pinned at 50 lays no bleed"),
			  Flown(TEXT("Range=10; Radius=1; Speed=2000; Ailment=Bleed; AilmentChance=40"), 50.0f, Armour));
	TestTrue(TEXT("and with the roll pinned at 30 lays it"),
			 Flown(TEXT("Range=10; Radius=1; Speed=2000; Ailment=Bleed; AilmentChance=40"), 30.0f, Armour));
	TestTrue(TEXT("control: a row stating no chance lays it with the roll pinned at 99"),
			 Flown(TEXT("Range=10; Radius=1; Speed=2000; Ailment=Bleed"), 99.0f, Armour));
	TestEqual(TEXT("control: and removes no armour"), Armour, 0.0f, 0.001f);
	Flown(TEXT("Range=10; Radius=1; Speed=2000; ArmourRemoved=25; ArmourRemovedDuration=8"), -1.0f, Armour);
	TestEqual(TEXT("a row stating ArmourRemoved=25 removes 25% of the armour of what its shot flew into"),
			  Armour, 25.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNShotsGoOffNTimesTest,
	"Cataclysm.ProjectileCount.NShotsThatDoNotPierceGoOffNTimesAndEachLeavesItsZone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNShotsGoOffNTimesTest::RunTest(const FString&)
{
	using namespace CataclysmEveryInstanceTest;

	// A BOLT THAT DOES NOT PIERCE, going off in half a metre where it stops, and three enemies 9 m out on the fan's three
	// paths: ten degrees left of the aim, on it, and ten degrees right. Nine metres out the paths are 1.57 m apart, so no
	// blast reaches a neighbour. THE N=1 CONTROL carries no row: one shot, one blast on the enemy on the aim, one zone
	// when the zone row is carried. With a count of 2 and the zone row: three shots, three blasts, three zones.
	const auto Struck = [this](const TArray<FEveryInstanceLine>& Lines, TArray<float>& OutLost) -> int32
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
		FBody User(World, FVector::ZeroVector);
		TArray<TUniquePtr<FBody>> Enemies;
		for (const float Degrees : {-10.0f, 0.0f, 10.0f})
		{
			const float Radians = FMath::DegreesToRadians(Degrees);
			Enemies.Add(MakeUnique<FBody>(World, FVector(9.0f * Metre * FMath::Cos(Radians),
														 9.0f * Metre * FMath::Sin(Radians), 0.0f)));
		}
		EveryInstanceCarry(User, Lines);
		UCataclysmProjectileSkill* Skill = User.Skill(ECataclysmAbilitySlot::Special,
			TEXT("Range=12; Radius=0.5; Speed=2000"), AttackTags);
		if (!TestTrue(TEXT("set-up: the use ran"), Use(User, Skill)))
		{
			return -1;
		}
		FlyAll(Skill);
		OutLost = LostBy(Enemies);
		// THE ZONES LAID, NOT THE ZONES STANDING, since one skill's zones that land inside one another merge (ruled
		// 2026-12-06). The fanned shots stop about 1.51 m apart against the row zone's 1.5 m, so they stand apart today
		// by about a centimetre; counting what was laid keeps "N shots leave N zones" true whichever way that falls.
		return EveryInstanceZonesLaid(World);
	};

	const TCHAR* Zone = UCataclysmDamageCalculation::ZoneAtImpactSecondsStat;
	const TCHAR* Count = UCataclysmProjectileSkill::ProjectileCountStat;
	TArray<float> Control;
	TestEqual(TEXT("control: one shot carrying the zone row leaves one zone"), Struck({{Zone, 3.0f}}, Control), 1);
	if (!TestEqual(TEXT("set-up: three enemies"), Control.Num(), 3)
		|| !TestTrue(TEXT("control: its blast struck the enemy on the aim"), Control[1] > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("control: and not the one to its left"), Control[0], 0.0f, 0.01f);
	TestEqual(TEXT("control: nor the one to its right"), Control[2], 0.0f, 0.01f);

	TArray<float> Three;
	TestEqual(TEXT("three shots carrying the zone row leave three zones"),
			  Struck({{Zone, 3.0f}, {Count, 2.0f}}, Three), 3);
	if (Three.Num() == 3)
	{
		TestEqual(TEXT("and the enemy left of the aim lost one blast"), Three[0], Control[1], 0.01f);
		TestEqual(TEXT("and the enemy on the aim lost one blast"), Three[1], Control[1], 0.01f);
		TestEqual(TEXT("and the enemy right of the aim lost one blast"), Three[2], Control[1], 0.01f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEveryShotOfAUseReturnsTest,
	"Cataclysm.ProjectileCount.EveryShotOfAUseComesBackWhenARowMakesTheSkillReturn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEveryShotOfAUseReturnsTest::RunTest(const FString&)
{
	using namespace CataclysmEveryInstanceTest;

	// A BOLT THAT PIERCES, flown its whole 10 m with nothing in its way. `shape_returns` makes the skill return; a count
	// of 2 makes three shots. Each shot reports the legs it flew. THE CONTROL carries no row: one shot, one leg.
	const auto LegsOfEach = [this](const TArray<FEveryInstanceLine>& Lines) -> TArray<int32>
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FBody User(World, FVector::ZeroVector);
		EveryInstanceCarry(User, Lines);
		UCataclysmProjectileSkill* Skill = User.Skill(ECataclysmAbilitySlot::Special, PiercingBolt, AttackTags);
		TArray<int32> Legs;
		if (!TestTrue(TEXT("set-up: the use ran"), Use(User, Skill)))
		{
			return Legs;
		}
		FlyAll(Skill);
		for (const ACataclysmProjectile* Shot : Skill->FiredThisUse)
		{
			Legs.Add(Shot && Shot->bFinished ? Shot->LegsFlown() : -1);
		}
		return Legs;
	};

	TestEqual(TEXT("control: one shot that flew one leg"), LegsOfEach({}), TArray<int32>{1});
	TestEqual(TEXT("carrying shape_returns, one shot that flew out and back"),
			  LegsOfEach({{TEXT("shape_returns"), 1.0f}}), TArray<int32>{2});
	TestEqual(TEXT("carrying shape_returns and a count of 2, every one of three shots flew out and back"),
			  LegsOfEach({{TEXT("shape_returns"), 1.0f}, {UCataclysmProjectileSkill::ProjectileCountStat, 2.0f}}),
			  TArray<int32>{2, 2, 2});
	return true;
}

// ---------------------------------------------------------------------------
// WHAT PIERCE COUNTS, the owner's ruling of 2026-12-06 (issue #3206): "Passes through N". A flying shot with `Pierce=N`
// passes through N enemies and strikes the next, N+1 in all, then stops there; `Pierce=0` strikes one. The instant line
// search in `UCataclysmProjectileSkill::Land` already asked for Pierce + 1.
//
// EACH TEST HAS ONE LANE: a user at the origin and four enemies along +X, 2 m, 4 m, 6 m and 8 m out, inside the shot's
// 10 m. The shot has a 0.4 m radius, so a non-piercing shot's blast where it stops reaches only the enemy it stopped in.
// ---------------------------------------------------------------------------

namespace CataclysmPierceCountTest
{
	using namespace CataclysmRicochetPierceTest;

	/** Fire `ParamText` down a lane of four and return which of the four lost health. Empty when set-up failed. */
	TArray<bool> StruckInALane(FAutomationTestBase& Test, const TCHAR* ParamText)
	{
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("set-up: a world"), World))
		{
			return {};
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FBody User(World, FVector::ZeroVector);
		TArray<TUniquePtr<FBody>> Enemies;
		for (const float Metres : {2.0f, 4.0f, 6.0f, 8.0f})
		{
			Enemies.Add(MakeUnique<FBody>(World, FVector(Metres * Metre, 0.0f, 0.0f)));
		}
		UCataclysmProjectileSkill* Skill = User.Skill(ECataclysmAbilitySlot::Special, ParamText, AttackTags);
		if (!Test.TestNotNull(TEXT("set-up: the projectile skill was granted"), Skill)
			|| !Test.TestTrue(TEXT("set-up: the shot was used"),
							  User.AbilitySystem->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(),
																	 /*bAllowRemoteActivation=*/false)))
		{
			return {};
		}
		ACataclysmProjectile* Shot = Skill->InFlight.Get();
		if (!Test.TestNotNull(TEXT("set-up: a shot is in flight"), Shot))
		{
			return {};
		}
		for (int32 Steps = 0; Shot && Steps < 600 && !Shot->bFinished; ++Steps)
		{
			Shot->Step(1.0f / 60.0f);
		}

		TArray<bool> Struck;
		for (const float Lost : LostBy(Enemies))
		{
			Struck.Add(Lost > 0.0f);
		}
		Test.AddInfo(FString::Printf(TEXT("PIERCE COUNT %s: 2 m %d, 4 m %d, 6 m %d, 8 m %d"), ParamText,
									 Struck.IsValidIndex(0) && Struck[0], Struck.IsValidIndex(1) && Struck[1],
									 Struck.IsValidIndex(2) && Struck[2], Struck.IsValidIndex(3) && Struck[3]));
		return Struck;
	}

	/** Whether exactly the first `Count` of the four were struck, each checked by name. */
	void ExpectTheFirst(FAutomationTestBase& Test, const TArray<bool>& Struck, int32 Count)
	{
		if (!Test.TestEqual(TEXT("set-up: all four enemies were measured"), Struck.Num(), 4))
		{
			return;
		}
		const TCHAR* const Names[] = {TEXT("the enemy 2 m out"), TEXT("the enemy 4 m out"), TEXT("the enemy 6 m out"),
									  TEXT("the enemy 8 m out")};
		for (int32 Index = 0; Index < 4; ++Index)
		{
			if (Index < Count)
			{
				Test.TestTrue(*FString::Printf(TEXT("%s is struck"), Names[Index]), Struck[Index]);
			}
			else
			{
				Test.TestFalse(*FString::Printf(TEXT("%s is not struck"), Names[Index]), Struck[Index]);
			}
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPierceNoughtTest,
	"Cataclysm.PierceCount.AShotWithPierceNoughtStrikesOnlyTheFirstEnemy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Pierce=0` is unchanged by #3206: the shot stops in the first enemy and strikes only it. */
bool FCataclysmPierceNoughtTest::RunTest(const FString&)
{
	using namespace CataclysmPierceCountTest;
	ExpectTheFirst(*this, StruckInALane(*this, TEXT("Range=10; Radius=0.4; Speed=2000; Pierce=0")), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPierceOneTest,
	"Cataclysm.PierceCount.AShotWithPierceOnePassesThroughTheFirstAndStrikesTheSecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Pierce=1` passes through the first enemy and stops in the second: two struck, and not the third or fourth. */
bool FCataclysmPierceOneTest::RunTest(const FString&)
{
	using namespace CataclysmPierceCountTest;
	ExpectTheFirst(*this, StruckInALane(*this, TEXT("Range=10; Radius=0.4; Speed=2000; Pierce=1")), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPierceTwoTest,
	"Cataclysm.PierceCount.AShotWithPierceTwoPassesThroughTwoAndStrikesTheThird",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `Pierce=2`, Siege Bolt's: it passes through two and stops in the third, so three are struck and the fourth is not. */
bool FCataclysmPierceTwoTest::RunTest(const FString&)
{
	using namespace CataclysmPierceCountTest;
	ExpectTheFirst(*this, StruckInALane(*this, TEXT("Range=10; Radius=0.4; Speed=2000; Pierce=2")), 3);
	return true;
}

/**
 * A PIERCING SHOT'S BURST WHERE IT STOPS, `projectile_end_burst_metres` and `projectile_end_burst_damage`. Pool row
 * WAR-2HXB-H-4: "Your Siege Bolt bursts where its flight ends, dealing 50% of its damage in 3 metres". `Finish` strikes
 * every enemy within the burst where the shot stopped, at the row's share, but not one the shot already struck on its
 * way unless the skill can shotgun (the owner, 2026-12-05: "anything that sends multiple projectiles/explosions/
 * fissures/etc can only hit the same target once").
 *
 * EACH LANE, 60 m from the next, holds its own user at the lane's start and four enemies: the first 3 m along the lane,
 * the second 6 m along it, the third 2 m to the side of the second, the fourth 5 m to the side of the second. The shot
 * states `Pierce=1` and a 0.5 m radius. Pierce is how many enemies a shot passes through, so it strikes one more than
 * that (the owner's ruling of 2026-12-06, issue #3206): `Pierce=1` passes through the first and stops in the second,
 * about 5.16 m along the lane (the second's 34 cm body and its own 50 cm). These shots stated `Pierce=2` until #3206,
 * when a flying shot struck only as many as its pierce. From there the first is about 2.2 m, the third about 2.2 m and
 * the fourth about 5.1 m. The third and the fourth are never on the shot's line.
 */
namespace CataclysmEndBurstTest
{
	using namespace CataclysmRicochetPierceTest;

	const TCHAR* const EndBurstShot = TEXT("Range=10; Radius=0.5; Speed=2000; Pierce=1");

	/** One lane: its user and its four enemies, in the order the comment above gives. */
	struct FEndBurstLane
	{
		FEndBurstLane(UWorld* World, float Y)
		{
			User = MakeUnique<FBody>(World, FVector(0.0f, Y, 0.0f));
			Enemies.Add(MakeUnique<FBody>(World, FVector(3.0f * Metre, Y, 0.0f)));
			Enemies.Add(MakeUnique<FBody>(World, FVector(6.0f * Metre, Y, 0.0f)));
			Enemies.Add(MakeUnique<FBody>(World, FVector(6.0f * Metre, Y + 2.0f * Metre, 0.0f)));
			Enemies.Add(MakeUnique<FBody>(World, FVector(6.0f * Metre, Y + 5.0f * Metre, 0.0f)));
		}

		/** The user's stat lines: these flat lines, each scoped to `Type.Projectile`, and nothing else. */
		void Carry(const TMap<FName, float>& Flats) const
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			for (const TPair<FName, float>& Flat : Flats)
			{
				FCataclysmStatModifier Row;
				Row.Bucket = ECataclysmStatBucket::Flat;
				Row.Source = ECataclysmModifierSource::Enchantment;
				Row.Value = Flat.Value;
				Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Projectile"));
				FCataclysmStatInputs& Line = Inputs.FindOrAdd(Flat.Key);
				Line.Base = 0.0f;
				Line.Modifiers = {Row};
			}
			User->AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		/** Use the lane's shot, which flies along +X as the user faces, fly it until it stops, and return what each
		 *  enemy lost and the shot. */
		TArray<float> Fire(FAutomationTestBase& Test, const TCHAR* ParamText, ACataclysmProjectile*& OutShot) const
		{
			UCataclysmProjectileSkill* Skill = User->Skill(ECataclysmAbilitySlot::Special, ParamText, AttackTags);
			OutShot = nullptr;
			if (!Test.TestNotNull(TEXT("set-up: the projectile skill was granted"), Skill))
			{
				return {};
			}
			// THE SHOT IS TAKEN BEFORE IT FLIES, since the skill lets go of a shot that has finished.
			if (!Test.TestTrue(TEXT("set-up: the shot was used"),
							   User->AbilitySystem->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(),
																	   /*bAllowRemoteActivation=*/false)))
			{
				return {};
			}
			OutShot = Skill->InFlight.Get();
			for (int32 Steps = 0; OutShot && Steps < 600 && !OutShot->bFinished; ++Steps)
			{
				OutShot->Step(1.0f / 60.0f);
			}
			return LostBy(Enemies);
		}

		TUniquePtr<FBody> User;
		TArray<TUniquePtr<FBody>> Enemies;
	};

	const FName EndBurstMetres(ACataclysmProjectile::EndBurstMetresStat);
	const FName EndBurstDamage(ACataclysmProjectile::EndBurstDamageStat);
	const FName EndBurstShotgun(UCataclysmSkillTemplate::CanShotgunStat);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEndBurstStrikesAroundTheStopTest,
	"Cataclysm.EndBurst.APiercingShotBurstsWhereItStopsAtTheRowsShareAndSparesWhatItStruck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEndBurstStrikesAroundTheStopTest::RunTest(const FString&)
{
	using namespace CataclysmEndBurstTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// THE CONTROL: no row. The shot strikes the first and the second, and nothing else.
	const FEndBurstLane Control(World, 0.0f);
	ACataclysmProjectile* ControlShot = nullptr;
	const TArray<float> Plain = Control.Fire(*this, EndBurstShot, ControlShot);
	if (!TestEqual(TEXT("set-up: four enemies read in the control lane"), Plain.Num(), 4)
		|| !TestTrue(TEXT("set-up: the control shot struck the first"), Plain[0] > 0.0f)
		|| !TestTrue(TEXT("set-up: and the second"), Plain[1] > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: with no row the third, beside where it stopped, is not struck"), Plain[2], 0.0f, 0.01f);
	TestEqual(TEXT("CONTROL: nor the fourth"), Plain[3], 0.0f, 0.01f);

	// THE ROW: a 3 m burst at 50%.
	const FEndBurstLane Burst(World, LaneApart);
	Burst.Carry({{EndBurstMetres, 3.0f}, {EndBurstDamage, 50.0f}});
	ACataclysmProjectile* BurstShot = nullptr;
	const TArray<float> Lost = Burst.Fire(*this, EndBurstShot, BurstShot);
	if (!TestEqual(TEXT("set-up: four enemies read in the burst lane"), Lost.Num(), 4))
	{
		return false;
	}
	if (TestNotNull(TEXT("set-up: the burst lane's shot is still there to read"), BurstShot))
	{
		TestEqual(TEXT("the shot carried a 300 cm burst"), BurstShot->EndBurstRadiusCm, 300.0f, 0.01f);
		TestEqual(TEXT("and the burst landed on one enemy"), BurstShot->EndBurstLandings, 1);
	}
	TestEqual(TEXT("the third, beside where it stopped, takes half what the second took from the shot"), Lost[2],
			  0.5f * Plain[1], 0.5f);
	TestEqual(TEXT("the first, which it pierced and which stands inside the burst, is not struck again"), Lost[0],
			  Plain[0], 0.5f);
	TestEqual(TEXT("the second, where it stopped, is not struck again"), Lost[1], Plain[1], 0.5f);
	TestEqual(TEXT("the fourth, outside the burst, is not struck"), Lost[3], 0.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEndBurstShotgunTest,
	"Cataclysm.EndBurst.ASkillThatCanShotgunBurstsOnWhatItStruckAsWell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEndBurstShotgunTest::RunTest(const FString&)
{
	using namespace CataclysmEndBurstTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FEndBurstLane Control(World, 0.0f);
	ACataclysmProjectile* ControlShot = nullptr;
	const TArray<float> Plain = Control.Fire(*this, EndBurstShot, ControlShot);

	// THE SAME BURST, AND THE SHOTGUN STAT: the first and the second, inside the burst, are struck by it as well.
	const FEndBurstLane Shotgun(World, LaneApart);
	Shotgun.Carry({{EndBurstMetres, 3.0f}, {EndBurstDamage, 50.0f}, {EndBurstShotgun, 1.0f}});
	ACataclysmProjectile* Shot = nullptr;
	const TArray<float> Lost = Shotgun.Fire(*this, EndBurstShot, Shot);
	if (!TestEqual(TEXT("set-up: four enemies read in each lane"), Plain.Num() + Lost.Num(), 8)
		|| !TestTrue(TEXT("set-up: the control shot struck the first and the second"), Plain[0] > 0.0f && Plain[1] > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("the first takes the shot and half again from the burst"), Lost[0], 1.5f * Plain[0], 0.5f);
	TestEqual(TEXT("the second takes the shot and half again from the burst"), Lost[1], 1.5f * Plain[1], 0.5f);
	TestEqual(TEXT("the third takes half"), Lost[2], 0.5f * Plain[1], 0.5f);
	TestEqual(TEXT("the fourth, outside, nothing"), Lost[3], 0.0f, 0.01f);
	if (TestNotNull(TEXT("set-up: the shot is still there to read"), Shot))
	{
		TestEqual(TEXT("and the burst landed on three enemies"), Shot->EndBurstLandings, 3);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEndBurstNotOnANonPiercerTest,
	"Cataclysm.EndBurst.AShotThatDoesNotPierceKeepsItsOwnBlastAndIsGivenNoSecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEndBurstNotOnANonPiercerTest::RunTest(const FString&)
{
	using namespace CataclysmEndBurstTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// A SHOT STATING NO PIERCE stops against the first and goes off there in its own 0.5 m: the burst row is not read.
	const FEndBurstLane Lane(World, 0.0f);
	Lane.Carry({{EndBurstMetres, 3.0f}, {EndBurstDamage, 50.0f}});
	ACataclysmProjectile* Shot = nullptr;
	const TArray<float> Lost = Lane.Fire(*this, TEXT("Range=10; Radius=0.5; Speed=2000"), Shot);
	if (!TestEqual(TEXT("set-up: four enemies read"), Lost.Num(), 4)
		|| !TestTrue(TEXT("set-up: the shot struck the first"), Lost[0] > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("the second, 3 m on and inside a 3 m burst from the first, is not struck"), Lost[1], 0.0f, 0.01f);
	if (TestNotNull(TEXT("set-up: the shot is still there to read"), Shot))
	{
		TestEqual(TEXT("and no burst landed"), Shot->EndBurstLandings, 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEndBurstLaysTheShotsAilmentTest,
	"Cataclysm.EndBurst.TheBurstLaysTheShotsAilmentOnWhatOnlyTheBurstStruck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEndBurstLaysTheShotsAilmentTest::RunTest(const FString&)
{
	using namespace CataclysmEndBurstTest;
	using CataclysmEveryInstanceTest::EveryInstanceCarries;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// THE SHOT STATES `Ailment=Bleed` and no chance, so every blow of it lays a bleed. A blow of the burst is a blow of the
	// shot, so the third enemy, which only the burst strikes, bleeds; the fourth, outside the burst, does not.
	const TCHAR* const BleedingShot = TEXT("Range=10; Radius=0.5; Speed=2000; Pierce=1; Ailment=Bleed");

	// THE CONTROL: no row. The shot lays its bleed on the first and the second, which it strikes, and not on the third.
	const FEndBurstLane Control(World, 0.0f);
	ACataclysmProjectile* ControlShot = nullptr;
	const TArray<float> Plain = Control.Fire(*this, BleedingShot, ControlShot);
	if (!TestEqual(TEXT("set-up: four enemies read in the control lane"), Plain.Num(), 4)
		|| !TestTrue(TEXT("set-up: the control shot bled the second, where it stopped"),
					 EveryInstanceCarries(Control.Enemies[1]->Actor, TEXT("Bleed"))))
	{
		return false;
	}
	TestFalse(TEXT("CONTROL: with no row the third, beside where it stopped, does not bleed"),
			  EveryInstanceCarries(Control.Enemies[2]->Actor, TEXT("Bleed")));

	// THE ROW: a 3 m burst at 50%.
	const FEndBurstLane Burst(World, LaneApart);
	Burst.Carry({{EndBurstMetres, 3.0f}, {EndBurstDamage, 50.0f}});
	ACataclysmProjectile* BurstShot = nullptr;
	const TArray<float> Lost = Burst.Fire(*this, BleedingShot, BurstShot);
	if (!TestEqual(TEXT("set-up: four enemies read in the burst lane"), Lost.Num(), 4)
		|| !TestTrue(TEXT("set-up: the burst struck the third"), Lost[2] > 0.0f))
	{
		return false;
	}
	TestTrue(TEXT("the third, struck only by the burst, bleeds"),
			 EveryInstanceCarries(Burst.Enemies[2]->Actor, TEXT("Bleed")));
	TestFalse(TEXT("the fourth, outside the burst, does not bleed"),
			  EveryInstanceCarries(Burst.Enemies[3]->Actor, TEXT("Bleed")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
