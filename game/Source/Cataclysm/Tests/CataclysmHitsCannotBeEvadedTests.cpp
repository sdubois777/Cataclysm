// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * "Your hits cannot be evaded", the enchantment for weapons and gloves. Ruled by the coordinating session 2026-12-16
 * on the owner's "Let's do an enchantment for it that drops on weapons and gloves. Something like, your hits can't be
 * evaded".
 *
 * THE STAT IS `hit_evasion_suppressed` (`UCataclysmDamageCalculation::HitEvasionSuppressedStat`), read off a hit's
 * INSTIGATOR by `UCataclysmDamageCalculation::HitsCannotBeEvadedFor` for every hit that is not a tick, which sets
 * `FCataclysmIncomingHit::bCannotBeEvaded`. Granted here as a flat row of 1 on the stat line, as the enchantment's
 * effect row gives it.
 *
 * WHAT IS RULED AND THEREFORE TESTED: every hit the wearer deals itself, melee or not, spell or projectile; a gadget's
 * copy of the wearer's skill too, whose instigator is the wearer; NOT a minion's blow, whose instigator is the minion;
 * and the Ravager keystone's melee-only stat left as it was.
 *
 * EVASION IS DECIDED BY A PINNED ROLL, `Cataclysm.EvasionRoll` 0, against a defender at 60 evasion. A roll of 0 is
 * below every chance above 0, so the defender evades every hit the evasion step rolls for, and a hit that lands did so
 * because the step was skipped. NOT BY 100 EVASION FORCING IT: evasion is hard capped at 60% for every character
 * (branch fix/evasion-cap, which also adds the pin), so a defender at 100 evades only 60 draws in 100. 60 is the cap
 * itself, the figure the coordinating session asked for. The pin is put back to what it held when each test ends,
 * a failing one included, by `FPinned`'s destructor.
 */
namespace CataclysmHitsCannotBeEvadedTest
{
	using Combat = UCataclysmCombatAttributeSet;
	using Vital = UCataclysmVitalAttributeSet;
	using Effects = UCataclysmSkillEffects;

	/** Health large enough that nothing here approaches the floor at zero. */
	constexpr float PlentyOfHealth = 1'000'000.0f;

	/** Weapon damage, without which `ApplyHit` answers zero for the caster and nothing could land. */
	constexpr float WeaponDamage = 1'000.0f;

	/** One whole swing, as a share of that weapon damage. */
	constexpr float FullSwing = 100.0f;

	/** An evasion chance at the 60% cap, which the pinned roll of 0 is below on every hit. */
	constexpr float SomeEvasion = 60.0f;

	/** The console variable that pins the evasion roll, and the value that evades every chance above nought. */
	const TCHAR* const EvasionRollName = TEXT("Cataclysm.EvasionRoll");
	constexpr float EvadesEveryChance = 0.0f;

	struct FScopedFighter
	{
		explicit FScopedFighter(UWorld* World, const FVector& Where = FVector::ZeroVector)
		{
			Actor = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
			check(Actor);

			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();

			// Raw pointers on purpose: AddAttributeSetSubobject is a template and a TObjectPtr deduces the wrapper.
			UCataclysmVitalAttributeSet* NewVitals = NewObject<UCataclysmVitalAttributeSet>(Actor);
			UCataclysmCombatAttributeSet* NewCombat = NewObject<UCataclysmCombatAttributeSet>(Actor);
			UCataclysmResistanceAttributeSet* NewResist = NewObject<UCataclysmResistanceAttributeSet>(Actor);
			UCataclysmAllResistanceAttributeSet* NewAll = NewObject<UCataclysmAllResistanceAttributeSet>(Actor);
			AbilitySystem->AddAttributeSetSubobject(NewVitals);
			AbilitySystem->AddAttributeSetSubobject(NewCombat);
			AbilitySystem->AddAttributeSetSubobject(NewResist);
			AbilitySystem->AddAttributeSetSubobject(NewAll);
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);

			Write(Vital::GetMaxHealthAttribute(), PlentyOfHealth);
			Write(Vital::GetHealthAttribute(), PlentyOfHealth);
			Write(Combat::GetAttackDamageAttribute(), WeaponDamage);
		}

		~FScopedFighter()
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}

		void Write(const FGameplayAttribute& Attribute, float Value) const
		{
			AbilitySystem->SetNumericAttributeBase(Attribute, Value);
		}

		/** Health back to full, so the next blow is measured on its own. */
		void Heal() const
		{
			Write(Vital::GetHealthAttribute(), PlentyOfHealth);
		}

		/** How much has been taken off since the last heal. */
		float HealthLost() const
		{
			return PlentyOfHealth - AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute());
		}

		/**
		 * The enchantment's effect row on this fighter's stat line: `hit_evasion_suppressed` flat `Value`, with no
		 * required tags. 0 clears it. The whole stat line is replaced, which is all these fighters carry.
		 */
		void HoldTheRow(float Value) const
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			if (Value != 0.0f)
			{
				FCataclysmStatModifier Flat;
				Flat.Bucket = ECataclysmStatBucket::Flat;
				Flat.Source = ECataclysmModifierSource::Enchantment;
				Flat.Value = Value;
				FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(UCataclysmDamageCalculation::HitEvasionSuppressedStat));
				Line.Base = 0.0f;
				Line.Modifiers = {Flat};
			}
			AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		TObjectPtr<AActor> Actor = nullptr;
		TObjectPtr<UCataclysmAbilitySystemComponent> AbilitySystem = nullptr;
	};

	/** Pins a console variable for one scope and puts back what it held. */
	struct FPinned
	{
		FPinned(const TCHAR* Name, float Value)
			: Variable(IConsoleManager::Get().FindConsoleVariable(Name))
		{
			if (Variable)
			{
				Previous = Variable->GetFloat();
				Variable->Set(Value, ECVF_SetByConsole);
			}
		}
		~FPinned()
		{
			if (Variable)
			{
				Variable->Set(Previous, ECVF_SetByConsole);
			}
		}
		IConsoleVariable* Variable = nullptr;
		float Previous = -1.0f;
	};

	/** A container of one tag requested by name, or empty if the vocabulary has lost it (the caller checks). */
	FGameplayTagContainer TagsOf(const FGameplayTag& Tag)
	{
		FGameplayTagContainer Tags;
		if (Tag.IsValid())
		{
			Tags.AddTag(Tag);
		}
		return Tags;
	}

	FGameplayTagContainer MeleeTags() { return TagsOf(UCataclysmDamageCalculation::MeleeTag()); }
	FGameplayTagContainer SpellTags() { return TagsOf(Effects::SpellTag()); }
	FGameplayTagContainer ProjectileTags()
	{
		return TagsOf(FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Projectile")), /*ErrorIfNotFound=*/false));
	}

	/** One full swing of `Attacker`'s with `Tags` on `Defender`, healed first; whether the evasion step evaded it. */
	bool Evaded(const FScopedFighter& Attacker, const FScopedFighter& Defender, const FGameplayTagContainer& Tags)
	{
		Defender.Heal();
		FCataclysmDamageResult Result;
		Effects::ApplyHit(Attacker.Actor, Defender.Actor, FullSwing, Tags, FCataclysmHitDelivery(), &Result);
		return Result.bEvaded;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHitsCannotBeEvadedLandsTest,
	"Cataclysm.HitsCannotBeEvaded.ItLandsAHitTheSameDefenderEvadesWithoutIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The row's whole point, with its control on each side: without it the defender evades the hit, with it the same hit
 * from the same attacker lands, and taking it away puts the evasion back.
 */
bool FCataclysmHitsCannotBeEvadedLandsTest::RunTest(const FString&)
{
	using namespace CataclysmHitsCannotBeEvadedTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world to spawn in"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FPinned Roll(EvasionRollName, EvadesEveryChance);
	if (!TestNotNull(TEXT("the evasion roll can be pinned, so evasion is decided by the rule and not by luck"),
					 Roll.Variable))
	{
		return false;
	}

	const FScopedFighter Wearer(World);
	const FScopedFighter Defender(World, FVector(200.0f, 0.0f, 0.0f));
	Defender.Write(Combat::GetEvasionAttribute(), SomeEvasion);

	TestTrue(TEXT("without the row, the defender evades the hit"), Evaded(Wearer, Defender, FGameplayTagContainer()));
	TestEqual(TEXT("and loses nothing"), Defender.HealthLost(), 0.0f, 0.01f);

	Wearer.HoldTheRow(1.0f);
	TestFalse(TEXT("with the row, the same hit is not evaded"), Evaded(Wearer, Defender, FGameplayTagContainer()));
	TestTrue(TEXT("and lands"), Defender.HealthLost() > 0.0f);

	Wearer.HoldTheRow(0.0f);
	TestTrue(TEXT("with the row taken away, the hit is evaded again"),
			 Evaded(Wearer, Defender, FGameplayTagContainer()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHitsCannotBeEvadedEveryKindTest,
	"Cataclysm.HitsCannotBeEvaded.ItReachesSpellAndProjectileHitsNotOnlyMelee",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Your hits", not "your melee attacks": a melee, a spell and a projectile hit all land. Each kind is first shown to
 * be evaded without the row, so a kind the evasion step never rolls for could not pass here for that reason.
 */
bool FCataclysmHitsCannotBeEvadedEveryKindTest::RunTest(const FString&)
{
	using namespace CataclysmHitsCannotBeEvadedTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world to spawn in"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FPinned Roll(EvasionRollName, EvadesEveryChance);
	if (!TestNotNull(TEXT("the evasion roll can be pinned"), Roll.Variable))
	{
		return false;
	}

	const TPair<const TCHAR*, FGameplayTagContainer> Kinds[] = {
		{TEXT("melee"), MeleeTags()},
		{TEXT("spell"), SpellTags()},
		{TEXT("projectile"), ProjectileTags()},
	};
	for (const TPair<const TCHAR*, FGameplayTagContainer>& Kind : Kinds)
	{
		if (!TestFalse(FString::Printf(TEXT("the vocabulary still has the %s tag"), Kind.Key), Kind.Value.IsEmpty()))
		{
			return false;
		}
	}

	const FScopedFighter Wearer(World);
	const FScopedFighter Defender(World, FVector(200.0f, 0.0f, 0.0f));
	Defender.Write(Combat::GetEvasionAttribute(), SomeEvasion);

	for (const TPair<const TCHAR*, FGameplayTagContainer>& Kind : Kinds)
	{
		TestTrue(FString::Printf(TEXT("without the row, a %s hit is evaded"), Kind.Key),
				 Evaded(Wearer, Defender, Kind.Value));
	}

	Wearer.HoldTheRow(1.0f);
	for (const TPair<const TCHAR*, FGameplayTagContainer>& Kind : Kinds)
	{
		TestFalse(FString::Printf(TEXT("with the row, a %s hit is not evaded"), Kind.Key),
				  Evaded(Wearer, Defender, Kind.Value));
		TestTrue(FString::Printf(TEXT("and the %s hit lands"), Kind.Key), Defender.HealthLost() > 0.0f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHitsCannotBeEvadedNotMinionsTest,
	"Cataclysm.HitsCannotBeEvaded.AMinionsBlowIsStillEvadedWhileItsSummonerHoldsTheRow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Your hits", so not your minions'. A minion is the instigator of its own blow (issue #1515), and the row is read
 * off the instigator, so a real summoned imp's blow is still evaded. Its control: the imp's blow lands on a defender
 * with no evasion, so a minion that dealt nothing could not pass for the rule holding.
 */
bool FCataclysmHitsCannotBeEvadedNotMinionsTest::RunTest(const FString&)
{
	using namespace CataclysmHitsCannotBeEvadedTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world to spawn in"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FPinned Roll(EvasionRollName, EvadesEveryChance);
	if (!TestNotNull(TEXT("the evasion roll can be pinned"), Roll.Variable))
	{
		return false;
	}

	const FScopedFighter Summoner(World);
	const FScopedFighter Defender(World, FVector(200.0f, 0.0f, 0.0f));
	const FScopedFighter Unready(World, FVector(0.0f, 200.0f, 0.0f));
	Defender.Write(Combat::GetEvasionAttribute(), SomeEvasion);
	Summoner.HoldTheRow(1.0f);

	if (!TestFalse(TEXT("the summoner's own hit is not evaded, so the row is on"),
				   Evaded(Summoner, Defender, FGameplayTagContainer())))
	{
		return false;
	}

	ACataclysmMinion* Imp = ACataclysmMinion::Spawn(
		Summoner.Actor, FVector(100.0f, 100.0f, 0.0f), /*Lifetime=*/20.0f, /*bBurns=*/false, /*TypeName=*/TEXT("Imp"));
	if (!TestNotNull(TEXT("a minion of the summoner's"), Imp))
	{
		return false;
	}
	ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };

	Unready.Heal();
	Imp->AttackTarget(Unready.Actor);
	if (!TestTrue(TEXT("the imp's blow lands on a defender with no evasion"), Unready.HealthLost() > 0.0f))
	{
		return false;
	}

	Defender.Heal();
	Imp->AttackTarget(Defender.Actor);
	TestEqual(TEXT("the imp's blow is evaded by the defender with evasion, although its summoner holds the row"),
			  Defender.HealthLost(), 0.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHitsCannotBeEvadedGadgetCopyTest,
	"Cataclysm.HitsCannotBeEvaded.AHitStruckFromAGadgetsPlaceInTheWearersNameLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A gadget's copy of the wearer's skill is the wearer's hit: ruled 2026-12-16, because the skill is the wearer's and
 * every attacker-side stat follows the instigator (one rule; the same ruling covers Mercy Stroke dealt by a minion).
 * The blow is sent the way `UCataclysmAbilitySystemComponent::RepeatFromDevices` sends one, in the wearer's name and
 * struck from the device's place (`FCataclysmHitDelivery::bStruckFromAPoint`). Evaded without the row, so the
 * delivery is one the evasion step rolls for; landed with it.
 */
bool FCataclysmHitsCannotBeEvadedGadgetCopyTest::RunTest(const FString&)
{
	using namespace CataclysmHitsCannotBeEvadedTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world to spawn in"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FPinned Roll(EvasionRollName, EvadesEveryChance);
	if (!TestNotNull(TEXT("the evasion roll can be pinned"), Roll.Variable))
	{
		return false;
	}

	const FScopedFighter Wearer(World);
	const FScopedFighter Defender(World, FVector(200.0f, 0.0f, 0.0f));
	Defender.Write(Combat::GetEvasionAttribute(), SomeEvasion);

	FCataclysmHitDelivery FromTheDevice;
	FromTheDevice.bStruckFromAPoint = true;
	FromTheDevice.StruckFromPoint = FVector(200.0f, 500.0f, 0.0f);

	FCataclysmDamageResult Without;
	Defender.Heal();
	Effects::ApplyDirectDamage(Wearer.Actor, Defender.Actor, WeaponDamage, FromTheDevice, &Without);
	TestTrue(TEXT("without the row, a blow struck from the device's place is evaded"), Without.bEvaded);

	Wearer.HoldTheRow(1.0f);
	FCataclysmDamageResult With;
	Defender.Heal();
	Effects::ApplyDirectDamage(Wearer.Actor, Defender.Actor, WeaponDamage, FromTheDevice, &With);
	TestFalse(TEXT("with the row, the same blow is not evaded"), With.bEvaded);
	TestTrue(TEXT("and lands"), Defender.HealthLost() > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHitsCannotBeEvadedKeystoneUnchangedTest,
	"Cataclysm.HitsCannotBeEvaded.EverySwingLandsStaysMeleeOnlyBesideIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Ravager keystone Every Swing Lands keeps its own meaning: "Your melee attacks cannot be evaded". Its stat is a
 * separate one, `melee_evasion_suppressed`, and the row's stat did not widen it. A wearer of the keystone alone: the
 * melee hit lands and the spell hit is evaded. Then both: the spell hit lands too.
 */
bool FCataclysmHitsCannotBeEvadedKeystoneUnchangedTest::RunTest(const FString&)
{
	using namespace CataclysmHitsCannotBeEvadedTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world to spawn in"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FPinned Roll(EvasionRollName, EvadesEveryChance);
	if (!TestNotNull(TEXT("the evasion roll can be pinned"), Roll.Variable))
	{
		return false;
	}

	const FScopedFighter Ravager(World);
	const FScopedFighter Defender(World, FVector(200.0f, 0.0f, 0.0f));
	Defender.Write(Combat::GetEvasionAttribute(), SomeEvasion);
	Ravager.Write(Combat::GetMeleeEvasionSuppressedAttribute(), 1.0f);

	TestFalse(TEXT("the keystone alone: a melee hit is not evaded"), Evaded(Ravager, Defender, MeleeTags()));
	TestTrue(TEXT("the keystone alone: a spell hit is still evaded"), Evaded(Ravager, Defender, SpellTags()));

	Ravager.HoldTheRow(1.0f);
	TestFalse(TEXT("the keystone and the row: a melee hit is not evaded"), Evaded(Ravager, Defender, MeleeTags()));
	TestFalse(TEXT("the keystone and the row: a spell hit is not evaded"), Evaded(Ravager, Defender, SpellTags()));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
