// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTaunt.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The fourth batch of skill enchantments that change how a skill is delivered, accepted by the coordinating session on
 * 2026-12-12:
 *
 * - WAR-HAM-P-2, "Your Warcry carries 20 meters in a 60 degree cone toward your aim, instead of 10 meters all round".
 *   `taunt_cone_metres` and `taunt_cone_degrees`, and the area the cry searched drawn for half a second, the round one
 *   too: `Cataclysm.WarcryCone.`.
 * - DTH-WHP-S-7, "Your Gallows Chain hooks the farthest enemy within 14 meters instead of the first, passing over the
 *   others". `projectile_hooks_furthest`: `Cataclysm.GallowsHook.`.
 * - DEM-AXE-H-3, "Your Carom glances back and forth between the first two enemies it strikes instead of seeking new
 *   ones". `projectile_glances_between_first_two`: `Cataclysm.CaromBetweenTwo.`.
 *
 * EVERY TEST HAS ITS OWN WORLD and a user at the origin facing along +X. A skill used with no player controller is aimed
 * along its user's facing. Each skill is its Weapon Skills cell, verbatim, with its tag cell, so a row scoped as the
 * workbook's row is reaches it as the worn row will. Where two users share a world, each stands in its own lane 100 m
 * along Y, beyond every reach here. NO BLOW CRITS: the roll is pinned after each world is made. A projectile is stepped a
 * sixtieth of a second at a time and the world clock is not run, so a burn lands but does not tick.
 */
namespace CataclysmWarcryGallowsCaromTest
{
	constexpr float Metre = 100.0f;
	constexpr float Pool = 100000.0f;
	constexpr float Sixtieth = 1.0f / 60.0f;
	constexpr float Lane = 100.0f * Metre;

	/** Warcry, the War Warhammer's support, verbatim from the Weapon Skills sheet. */
	constexpr const TCHAR* WarcryCell = TEXT("Radius=10; Taunts=5; Duration=5; "
											 "Grants=damage_taken:more:-20,damage:increased:25");
	constexpr const TCHAR* WarcryTags = TEXT("Item.Weapon.Warhammer, Element.War, Stat.Defense.Global, "
											 "Stat.Offense.Global, Type.Buff, Slot.Support");
	constexpr const TCHAR* WarcryRowTags = TEXT("Item.Weapon.Warhammer, Element.War, Slot.Support");

	/** Gallows Chain, the Death Whip's special, verbatim. */
	constexpr const TCHAR* GallowsCell = TEXT("Range=14; Radius=0.5; Pierce=0; Speed=2400; ForcedMovement=Pull; "
											  "ForcedMovementDistance=12; Effect=Cripple; EffectMagnitude=30; "
											  "EffectDuration=3");
	constexpr const TCHAR* GallowsTags = TEXT("Item.Weapon.Whip, Element.Death, Type.Projectile, Keyword.CC, "
											  "Type.Debuff, Type.Ranged, Slot.Special");
	constexpr const TCHAR* GallowsRowTags = TEXT("Item.Weapon.Whip, Element.Death, Slot.Special");

	/** Carom, the Demonic Axe's heavy, verbatim. */
	constexpr const TCHAR* CaromCell = TEXT("Range=11; Radius=1.2; Bounces=3; Returns=1; Speed=2000; Burn=1; "
											"IncreasedDamagePer=20; ScalingSource=Bounce");
	constexpr const TCHAR* CaromTags = TEXT("Item.Weapon.Axe, Element.Demonic, Type.Projectile, Keyword.DoT.Burn, "
											"Stat.Offense.Global, Type.Ranged, Slot.Heavy");
	constexpr const TCHAR* CaromRowTags = TEXT("Item.Weapon.Axe, Element.Demonic, Slot.Heavy");

	/** A point on the floor, in metres, in the lane `LaneIndex` lanes along Y. */
	FVector At(float XMetres, float YMetres, int32 LaneIndex = 0)
	{
		return FVector(XMetres * Metre, YMetres * Metre + LaneIndex * Lane, 0.0f);
	}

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
			Actor->SetActorLocationAndRotation(Where, FRotator::ZeroRotator);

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

		float Lost() const
		{
			return Pool - AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		}

		/** One more flat stat line, as a worn row's, scoped by `Tags`. No base. Every line carried so far is kept. */
		void Carry(const TCHAR* Stat, float Value, const TCHAR* Tags)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Value;
			Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			FCataclysmStatInputs& Line = Carried.FindOrAdd(FName(Stat));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Row);
			TMap<FName, FCataclysmStatInputs> Inputs = Carried;
			AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		/** A skill of class `T` in `Slot`, given this cell, these tags and this name, or null. */
		template <typename T>
		T* Grant(const TCHAR* Cell, const TCHAR* Tags, const TCHAR* Name, ECataclysmAbilitySlot Slot) const
		{
			const FGameplayAbilitySpecHandle Handle =
				AbilitySystem->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			T* Granted = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Granted)
			{
				Granted->SkillName = Name;
				Granted->Params = UCataclysmSkillShapes::ParseParams(Cell);
				Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
				Granted->DamagePercentOverride = 100.0f;
			}
			return Granted;
		}

		bool Use(UGameplayAbility* Skill) const
		{
			return Skill && AbilitySystem->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(),
															  /*bAllowRemoteActivation=*/false);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
		TMap<FName, FCataclysmStatInputs> Carried;
	};

	/** A monster at `Where`, on the monsters' team, with health enough never to die here. A taunt lands on one. */
	ACataclysmEnemyCharacter* MonsterAt(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(Pool);
		}
		return Made;
	}

	/** Whether `Monster` is taunted toward `Crier`. */
	bool TauntedBy(const ACataclysmEnemyCharacter* Monster, const FBody& Crier)
	{
		return Monster && UCataclysmTaunt::TaunterOf(Monster) == Crier.Actor;
	}

	/** Step `Shots` a sixtieth at a time until each has finished, calling `Each` after every step. */
	void FlyOut(const TArray<ACataclysmProjectile*>& Shots, TFunctionRef<void()> Each = [] {})
	{
		for (int32 Steps = 0; Steps < 1200; ++Steps)
		{
			bool bAnyFlew = false;
			for (ACataclysmProjectile* Shot : Shots)
			{
				if (IsValid(Shot) && !Shot->bFinished)
				{
					Shot->Step(Sixtieth);
					bAnyFlew = true;
				}
			}
			Each();
			if (!bAnyFlew)
			{
				return;
			}
		}
	}
}

// ---------------------------------------------------------------------------
// Warcry (WAR-HAM-P-2)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarcryConeTest,
	"Cataclysm.WarcryCone.TheCryTauntsDownTheConeAndNothingOutsideIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With both rows, Warcry taunts the monster 18 m along the aim, inside the 20 m cone. It does not taunt the monster 18 m
 * away at 45 degrees from the aim, outside the cone's 30 each side; nor the one 5 m to the side or the one 5 m behind,
 * which the round 10 m would have taunted. Nothing is drawn (the owner, 2026-12-14).
 */
bool FCataclysmWarcryConeTest::RunTest(const FString&)
{
	using namespace CataclysmWarcryGallowsCaromTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FBody Crier(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Aimed = MonsterAt(World, At(18.0f, 0.0f));
	ACataclysmEnemyCharacter* Wide = MonsterAt(World, At(12.73f, 12.73f));
	ACataclysmEnemyCharacter* Beside = MonsterAt(World, At(0.0f, 5.0f));
	ACataclysmEnemyCharacter* Behind = MonsterAt(World, At(-5.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: four monsters"), Aimed && Wide && Beside && Behind))
	{
		return false;
	}
	Crier.Carry(UCataclysmSelfBuffSkill::TauntConeMetresStat, 20.0f, WarcryRowTags);
	Crier.Carry(UCataclysmSelfBuffSkill::TauntConeDegreesStat, 60.0f, WarcryRowTags);
	UCataclysmSelfBuffSkill* Cry =
		Crier.Grant<UCataclysmSelfBuffSkill>(WarcryCell, WarcryTags, TEXT("Warcry"), ECataclysmAbilitySlot::Support);
	if (!TestTrue(TEXT("set-up: Warcry is cast with both rows"), Crier.Use(Cry)))
	{
		return false;
	}

	TestTrue(TEXT("THE MONSTER 18 M ALONG THE AIM, INSIDE THE 20 M CONE, IS TAUNTED"), TauntedBy(Aimed, Crier));
	TestFalse(TEXT("the monster 18 m away at 45 degrees, outside the cone, is not"), TauntedBy(Wide, Crier));
	TestFalse(TEXT("the monster 5 m to the side, inside the round 10 m, is not"), TauntedBy(Beside, Crier));
	TestFalse(TEXT("the monster 5 m behind, inside the round 10 m, is not"), TauntedBy(Behind, Crier));
	TestEqual(TEXT("one taunt landed"), Cry->TauntsLandedAtCast, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarcryRoundControlTest,
	"Cataclysm.WarcryCone.WithoutTheRowsTheCryIsTheRoundTenMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL. Without the rows Warcry taunts the monsters 5 m to the side and 5 m behind, inside its round 10 m, and not
 * the one 18 m along the aim. And with the
 * length alone and no angle, in a lane of its own, the cry is still the round one: the game takes the cone only with
 * both.
 */
bool FCataclysmWarcryRoundControlTest::RunTest(const FString&)
{
	using namespace CataclysmWarcryGallowsCaromTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FBody Crier(World, At(0.0f, 0.0f));
	ACataclysmEnemyCharacter* Aimed = MonsterAt(World, At(18.0f, 0.0f));
	ACataclysmEnemyCharacter* Beside = MonsterAt(World, At(0.0f, 5.0f));
	ACataclysmEnemyCharacter* Behind = MonsterAt(World, At(-5.0f, 0.0f));
	FBody LengthAlone(World, At(0.0f, 0.0f, 1));
	ACataclysmEnemyCharacter* AimedOfIt = MonsterAt(World, At(18.0f, 0.0f, 1));
	ACataclysmEnemyCharacter* BehindIt = MonsterAt(World, At(-5.0f, 0.0f, 1));
	if (!TestTrue(TEXT("set-up: five monsters"), Aimed && Beside && Behind && AimedOfIt && BehindIt))
	{
		return false;
	}
	UCataclysmSelfBuffSkill* Cry =
		Crier.Grant<UCataclysmSelfBuffSkill>(WarcryCell, WarcryTags, TEXT("Warcry"), ECataclysmAbilitySlot::Support);
	if (!TestTrue(TEXT("set-up: Warcry is cast without the rows"), Crier.Use(Cry)))
	{
		return false;
	}
	TestTrue(TEXT("control: the monster 5 m to the side is taunted"), TauntedBy(Beside, Crier));
	TestTrue(TEXT("control: the monster 5 m behind is taunted"), TauntedBy(Behind, Crier));
	TestFalse(TEXT("control: the monster 18 m along the aim, beyond the 10 m, is not"), TauntedBy(Aimed, Crier));

	LengthAlone.Carry(UCataclysmSelfBuffSkill::TauntConeMetresStat, 20.0f, WarcryRowTags);
	UCataclysmSelfBuffSkill* ItsCry = LengthAlone.Grant<UCataclysmSelfBuffSkill>(
		WarcryCell, WarcryTags, TEXT("Warcry"), ECataclysmAbilitySlot::Support);
	if (!TestTrue(TEXT("set-up: Warcry is cast with the length alone"), LengthAlone.Use(ItsCry)))
	{
		return false;
	}
	TestTrue(TEXT("with the length and no angle, the monster behind is still taunted"), TauntedBy(BehindIt, LengthAlone));
	TestFalse(TEXT("and the one 18 m along the aim still is not"), TauntedBy(AimedOfIt, LengthAlone));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRowAreasConeTest,
	"Cataclysm.RowAreas.WarcrysConeAndItsCircleReachTwiceAsFarAndTheConeIsNoWider",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With twice the area of effect Warcry's 20 m cone taunts 30 m along the aim, and still not at 45 degrees from it; and
 * without the rows the round 10 m taunts 15 m away and not 25 m. Ruled 2026-12-23; see `FCataclysmRowAreas`.
 */
bool FCataclysmRowAreasConeTest::RunTest(const FString&)
{
	using namespace CataclysmWarcryGallowsCaromTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FBody Coned(World, At(0.0f, 0.0f));
	ACataclysmEnemyCharacter* Aimed = MonsterAt(World, At(30.0f, 0.0f));
	ACataclysmEnemyCharacter* Wide = MonsterAt(World, At(12.73f, 12.73f));
	FBody Round(World, At(0.0f, 0.0f, 1));
	ACataclysmEnemyCharacter* Behind = MonsterAt(World, At(-15.0f, 0.0f, 1));
	ACataclysmEnemyCharacter* Beyond = MonsterAt(World, At(-25.0f, 0.0f, 1));
	if (!TestTrue(TEXT("set-up: four monsters"), Aimed && Wide && Behind && Beyond))
	{
		return false;
	}
	Coned.Carry(UCataclysmSelfBuffSkill::TauntConeMetresStat, 20.0f, WarcryRowTags);
	Coned.Carry(UCataclysmSelfBuffSkill::TauntConeDegreesStat, 60.0f, WarcryRowTags);
	for (const FBody* Each : {&Coned, &Round})
	{
		Each->AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAreaOfEffectAttribute(), 200.0f);
		if (!TestTrue(TEXT("set-up: Warcry is cast"), Each->Use(Each->Grant<UCataclysmSelfBuffSkill>(
				WarcryCell, WarcryTags, TEXT("Warcry"), ECataclysmAbilitySlot::Support))))
		{
			return false;
		}
	}
	TestTrue(TEXT("**the cone taunts the monster 30 m along the aim**"), TauntedBy(Aimed, Coned));
	TestFalse(TEXT("and not the one 18 m away at 45 degrees"), TauntedBy(Wide, Coned));
	TestTrue(TEXT("**the circle taunts the monster 15 m away**"), TauntedBy(Behind, Round));
	TestFalse(TEXT("and not the one 25 m away"), TauntedBy(Beyond, Round));
	return true;
}

// ---------------------------------------------------------------------------
// Gallows Chain (DTH-WHP-S-7)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGallowsHookTest,
	"Cataclysm.GallowsHook.TheChainPassesOverTheNearerEnemiesAndStrikesTheFarthest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, enemies on the aim at 4, 8 and 12 m, and one at 16 m beyond the chain's 14 m: the chain strikes the one
 * at 12 m alone. The 4 m and 8 m ones it passes over, and the 16 m one is beyond its range.
 */
bool FCataclysmGallowsHookTest::RunTest(const FString&)
{
	using namespace CataclysmWarcryGallowsCaromTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody Near(World, At(4.0f, 0.0f));
	FBody Middle(World, At(8.0f, 0.0f));
	FBody Far(World, At(12.0f, 0.0f));
	FBody Beyond(World, At(16.0f, 0.0f));
	User.Carry(UCataclysmProjectileSkill::ProjectileHooksFurthestStat, 1.0f, GallowsRowTags);
	UCataclysmProjectileSkill* Chain = User.Grant<UCataclysmProjectileSkill>(
		GallowsCell, GallowsTags, TEXT("Gallows Chain"), ECataclysmAbilitySlot::Special);
	if (!TestTrue(TEXT("set-up: Gallows Chain is thrown with the row"), User.Use(Chain))
		|| !TestNotNull(TEXT("set-up: a chain in flight"), Chain->InFlight.Get()))
	{
		return false;
	}
	ACataclysmProjectile* Shot = Chain->InFlight;
	TestTrue(TEXT("it is given the enemy at 12 m to strike"), Shot->StrikesOnly() == Far.Actor);
	FlyOut({Shot});

	TestTrue(TEXT("THE ENEMY AT 12 M, THE FARTHEST WITHIN 14 M, IS STRUCK"), Far.Lost() > 0.0f);
	TestEqual(TEXT("the enemy at 4 m is passed over"), Near.Lost(), 0.0f);
	TestEqual(TEXT("and the enemy at 8 m"), Middle.Lost(), 0.0f);
	TestEqual(TEXT("and the enemy at 16 m, beyond the 14 m, is not struck"), Beyond.Lost(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGallowsSteersTest,
	"Cataclysm.GallowsHook.TheChainTurnsTowardItsEnemyWhenItMoves",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, the enemy at 12 m steps 2 m to the side once the chain has flown a third of a second. The chain, half a
 * metre wide, flying straight on would pass it by; it turns toward it and strikes it. The enemy at 4 m is still passed
 * over.
 */
bool FCataclysmGallowsSteersTest::RunTest(const FString&)
{
	using namespace CataclysmWarcryGallowsCaromTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody Near(World, At(4.0f, 0.0f));
	FBody Far(World, At(12.0f, 0.0f));
	User.Carry(UCataclysmProjectileSkill::ProjectileHooksFurthestStat, 1.0f, GallowsRowTags);
	UCataclysmProjectileSkill* Chain = User.Grant<UCataclysmProjectileSkill>(
		GallowsCell, GallowsTags, TEXT("Gallows Chain"), ECataclysmAbilitySlot::Special);
	if (!TestTrue(TEXT("set-up: Gallows Chain is thrown with the row"), User.Use(Chain))
		|| !TestNotNull(TEXT("set-up: a chain in flight"), Chain->InFlight.Get()))
	{
		return false;
	}
	ACataclysmProjectile* Shot = Chain->InFlight;
	int32 Steps = 0;
	FlyOut({Shot}, [&]()
	{
		if (++Steps == 20)
		{
			Far.Actor->SetActorLocation(At(12.0f, 2.0f));
		}
	});

	TestTrue(TEXT("set-up: the enemy stepped aside while the chain flew"), Steps >= 20);
	TestTrue(TEXT("THE ENEMY THAT STEPPED 2 M ASIDE IS STRUCK: THE CHAIN TURNED TOWARD IT"), Far.Lost() > 0.0f);
	TestEqual(TEXT("and the enemy at 4 m is passed over"), Near.Lost(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGallowsFirstControlTest,
	"Cataclysm.GallowsHook.WithoutTheRowTheChainStrikesTheFirst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL. Without the row the chain strikes the enemy at 4 m and stops there; 8 m and 12 m are not struck. And with the
 * row, in a lane of its own, a user whose only enemy stands 8 m away at 45 degrees from the aim, outside the 30 degree
 * cone, is given no enemy to strike, and the chain flies as it always did.
 */
bool FCataclysmGallowsFirstControlTest::RunTest(const FString&)
{
	using namespace CataclysmWarcryGallowsCaromTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, At(0.0f, 0.0f));
	FBody Near(World, At(4.0f, 0.0f));
	FBody Middle(World, At(8.0f, 0.0f));
	FBody Far(World, At(12.0f, 0.0f));
	UCataclysmProjectileSkill* Chain = User.Grant<UCataclysmProjectileSkill>(
		GallowsCell, GallowsTags, TEXT("Gallows Chain"), ECataclysmAbilitySlot::Special);
	if (!TestTrue(TEXT("set-up: Gallows Chain is thrown without the row"), User.Use(Chain))
		|| !TestNotNull(TEXT("set-up: a chain in flight"), Chain->InFlight.Get()))
	{
		return false;
	}
	ACataclysmProjectile* Shot = Chain->InFlight;
	TestNull(TEXT("control: it is given no one enemy"), Shot->StrikesOnly());
	FlyOut({Shot});
	TestTrue(TEXT("control: the enemy at 4 m is struck"), Near.Lost() > 0.0f);
	TestEqual(TEXT("control: the enemy at 8 m is not"), Middle.Lost(), 0.0f);
	TestEqual(TEXT("control: nor the enemy at 12 m"), Far.Lost(), 0.0f);

	FBody Other(World, At(0.0f, 0.0f, 1));
	FBody Aside(World, At(5.66f, 5.66f, 1));
	Other.Carry(UCataclysmProjectileSkill::ProjectileHooksFurthestStat, 1.0f, GallowsRowTags);
	UCataclysmProjectileSkill* ItsChain = Other.Grant<UCataclysmProjectileSkill>(
		GallowsCell, GallowsTags, TEXT("Gallows Chain"), ECataclysmAbilitySlot::Special);
	if (!TestTrue(TEXT("set-up: the other chain is thrown with the row"), Other.Use(ItsChain))
		|| !TestNotNull(TEXT("set-up: the other chain in flight"), ItsChain->InFlight.Get()))
	{
		return false;
	}
	TestNull(TEXT("with no enemy in the cone it is given none"), ItsChain->InFlight->StrikesOnly());
	return true;
}

// ---------------------------------------------------------------------------
// Carom (DEM-AXE-H-3)
// ---------------------------------------------------------------------------

namespace CataclysmWarcryGallowsCaromTest
{
	/**
	 * Carom thrown along +X in lane `LaneIndex` at A 4 m along the aim, with B 4 m to A's side and C 4 m beyond B: each
	 * within its 11 m glance reach of the last, and off the lines the axe comes home along, so the return strikes none of
	 * them. `Moved` is called after every step with the three.
	 */
	struct FCaromLane
	{
		FCaromLane(UWorld* World, int32 LaneIndex)
			: User(World, At(0.0f, 0.0f, LaneIndex))
			, A(World, At(4.0f, 0.0f, LaneIndex))
			, B(World, At(4.0f, 4.0f, LaneIndex))
			, C(World, At(4.0f, 8.0f, LaneIndex))
		{
		}

		ACataclysmProjectile* Throw(bool bWithTheRow)
		{
			if (bWithTheRow)
			{
				User.Carry(UCataclysmProjectileSkill::ProjectileGlancesBetweenFirstTwoStat, 1.0f, CaromRowTags);
			}
			UCataclysmProjectileSkill* Carom = User.Grant<UCataclysmProjectileSkill>(
				CaromCell, CaromTags, TEXT("Carom"), ECataclysmAbilitySlot::Heavy);
			return User.Use(Carom) ? Carom->InFlight.Get() : nullptr;
		}

		FBody User;
		FBody A;
		FBody B;
		FBody C;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCaromBetweenTwoTest,
	"Cataclysm.CaromBetweenTwo.TheAxeStrikesTheFirstTwoTwiceEachAndTheThirdNever",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two lanes. Without the row Carom strikes A, B and C once each, each glance 20% harder than the last: 100%, 120% and
 * 140%. With the row it strikes A, B, A, B, at 100%, 120%, 140% and 160%, and never C: so A loses 2.4 times what the
 * control's A did and B 2.33 times. Asked as more than 1.9 times, which a second strike at any figure passes and a single
 * one cannot.
 */
bool FCaromBetweenTwoTest::RunTest(const FString&)
{
	using namespace CataclysmWarcryGallowsCaromTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FCaromLane Plain(World, 0);
	FCaromLane Worn(World, 1);
	ACataclysmProjectile* PlainShot = Plain.Throw(false);
	ACataclysmProjectile* WornShot = Worn.Throw(true);
	if (!TestTrue(TEXT("set-up: both axes are thrown"), PlainShot && WornShot))
	{
		return false;
	}
	TestFalse(TEXT("set-up: the control's axe does not glance between two"), PlainShot->bGlancesBetweenFirstTwo);
	TestTrue(TEXT("set-up: the worn one does"), WornShot->bGlancesBetweenFirstTwo);
	FlyOut({PlainShot, WornShot});

	if (!TestTrue(TEXT("control: A, B and C are each struck"),
				  Plain.A.Lost() > 0.0f && Plain.B.Lost() > 0.0f && Plain.C.Lost() > 0.0f))
	{
		return false;
	}
	TestTrue(*FString::Printf(TEXT("A IS STRUCK TWICE: it lost %.2f times the control's"),
							  Worn.A.Lost() / Plain.A.Lost()), Worn.A.Lost() > 1.9f * Plain.A.Lost());
	TestTrue(*FString::Printf(TEXT("B IS STRUCK TWICE: it lost %.2f times the control's"),
							  Worn.B.Lost() / Plain.B.Lost()), Worn.B.Lost() > 1.9f * Plain.B.Lost());
	TestEqual(TEXT("C, THE THIRD, IS NEVER STRUCK"), Worn.C.Lost(), 0.0f);
	TestEqual(TEXT("it glanced three times, as the control did"), WornShot->BouncesMade, 3);
	TestEqual(TEXT("control: three glances"), PlainShot->BouncesMade, 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCaromOtherOutOfReachTest,
	"Cataclysm.CaromBetweenTwo.WhenTheOtherIsOutOfReachTheGlancesEndAndNoNewOneIsSought",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, B steps 50 m away once it has been struck. The axe strikes A a second time, finds B beyond its 11 m, and
 * does not glance to C, 8 m from A and within reach: the glances end. So A is struck twice, B once and C never. Measured
 * against a control lane without the row, where each is struck once.
 */
bool FCaromOtherOutOfReachTest::RunTest(const FString&)
{
	using namespace CataclysmWarcryGallowsCaromTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FCaromLane Plain(World, 0);
	FCaromLane Worn(World, 1);
	ACataclysmProjectile* PlainShot = Plain.Throw(false);
	ACataclysmProjectile* WornShot = Worn.Throw(true);
	if (!TestTrue(TEXT("set-up: both axes are thrown"), PlainShot && WornShot))
	{
		return false;
	}
	bool bStepped = false;
	FlyOut({PlainShot, WornShot}, [&]()
	{
		if (!bStepped && Worn.B.Lost() > 0.0f)
		{
			Worn.B.Actor->SetActorLocation(At(4.0f, 54.0f, 1));
			bStepped = true;
		}
	});

	if (!TestTrue(TEXT("set-up: B was struck and stepped away"), bStepped)
		|| !TestTrue(TEXT("control: A, B and C are each struck"),
					 Plain.A.Lost() > 0.0f && Plain.B.Lost() > 0.0f && Plain.C.Lost() > 0.0f))
	{
		return false;
	}
	TestTrue(*FString::Printf(TEXT("A IS STRUCK TWICE: it lost %.2f times the control's"),
							  Worn.A.Lost() / Plain.A.Lost()), Worn.A.Lost() > 1.9f * Plain.A.Lost());
	TestEqual(TEXT("B IS STRUCK ONCE, as in the control"), Worn.B.Lost(), Plain.B.Lost(), 0.01f * Plain.B.Lost());
	TestEqual(TEXT("C, WITHIN REACH OF A, IS NEVER SOUGHT"), Worn.C.Lost(), 0.0f);
	TestEqual(TEXT("it struck three times with glances left (A, B, A) before the glances ended"), WornShot->BouncesMade,
			  3);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
