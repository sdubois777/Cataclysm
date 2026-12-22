// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmNova.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "CataclysmTestWorld.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/ScopeExit.h"

/**
 * Unstable Aura, the Low Life limb's nova, as the project owner approved it on
 * 2026-11-24 and again on 2026-12-21: "While you are at or below 50% health, you
 * release a nova every 3 seconds dealing 10% of your weapon damage per point to
 * enemies within 6 metres. It is not a hit: it cannot critically strike, leech,
 * apply ailments or provoke retaliation."
 *
 * WHAT IS HERE IS WHEN ONE COMES, WHAT IT IS WORTH AND WHOM IT REACHES. That it
 * is not a hit is `Cataclysm.MasochistTreeEdit.*`, which needs a real player.
 *
 * THE ROW IS BUILT THE WAY `UCataclysmPlayerClassStats::ApplyTo` LEAVES IT, a flat
 * figure under `health_at_or_below` 50 in the stat line, because the stat has no
 * gameplay attribute at all.
 */
namespace CataclysmUnstableAuraTest
{
	using Vital = UCataclysmVitalAttributeSet;
	using Combat = UCataclysmCombatAttributeSet;

	constexpr float AuraMetre = 100.0f;

	/** A combatant with collision, so the nova's sphere search finds it. */
	struct FUnstableAuraCombatant
	{
		explicit FUnstableAuraCombatant(UWorld* World, const FVector& Where = FVector::ZeroVector)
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
			UCataclysmVitalAttributeSet* NewVitals = NewObject<UCataclysmVitalAttributeSet>(Actor);
			UCataclysmCombatAttributeSet* NewCombat = NewObject<UCataclysmCombatAttributeSet>(Actor);
			AbilitySystem->AddAttributeSetSubobject(NewVitals);
			AbilitySystem->AddAttributeSetSubobject(NewCombat);
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmAllResistanceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), 1000.0f);
		}

		~FUnstableAuraCombatant()
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}

		float Health() const
		{
			return AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute());
		}

		void SetHealth(float Value) const
		{
			AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), Value);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** Unstable Aura at eight points: 80% of weapon damage, at or below half health, on a weapon damage of 200. */
	void GiveTheAura(FUnstableAuraCombatant& Who)
	{
		Who.AbilitySystem->SetNumericAttributeBase(Combat::GetAttackDamageAttribute(), 200.0f);

		FCataclysmStatModifier Weapon;
		Weapon.Bucket = ECataclysmStatBucket::Flat;
		Weapon.Source = ECataclysmModifierSource::PassiveKeystone;
		Weapon.Value = 80.0f;
		Weapon.Condition = ECataclysmStatCondition::HealthAtOrBelowPercent;
		Weapon.ConditionValue = 50.0f;

		TMap<FName, FCataclysmStatInputs> Inputs;
		Inputs.FindOrAdd(FName(UCataclysmNova::WeaponDamageStat)).Modifiers = {Weapon};
		Who.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmUnstableAuraArithmeticTest,
	"Cataclysm.UnstableAura.ANovaIsAShareOfWeaponDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmUnstableAuraArithmeticTest::RunTest(const FString&)
{
	TestEqual(TEXT("eighty per cent of 200 is 160"), UCataclysmNova::AmountFromWeaponDamage(80.0f, 200.0f), 160.0f,
			  0.001f);
	TestEqual(TEXT("no share is no nova"), UCataclysmNova::AmountFromWeaponDamage(0.0f, 200.0f), 0.0f, 0.001f);
	TestEqual(TEXT("no weapon damage is no nova"), UCataclysmNova::AmountFromWeaponDamage(80.0f, 0.0f), 0.0f, 0.001f);
	TestEqual(TEXT("and nothing negative"), UCataclysmNova::AmountFromWeaponDamage(-10.0f, 200.0f), 0.0f, 0.001f);
	TestEqual(TEXT("one comes every three seconds"), UCataclysmNova::IntervalSeconds, 3.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmUnstableAuraReleasesTest,
	"Cataclysm.UnstableAura.AtOrBelowHalfHealthANovaOfWeaponDamageComesEveryThreeSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Above half health nothing comes; at two fifths a nova worth 160 reaches enemies
 * two and five metres off and spares one nine metres off and the character itself,
 * and the next is due three seconds later.
 */
bool FCataclysmUnstableAuraReleasesTest::RunTest(const FString&)
{
	using namespace CataclysmUnstableAuraTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FUnstableAuraCombatant Masochist(World, FVector::ZeroVector);
	FUnstableAuraCombatant Near(World, FVector(2 * AuraMetre, 0.0f, 0.0f));
	FUnstableAuraCombatant Edge(World, FVector(5 * AuraMetre, 0.0f, 0.0f));
	FUnstableAuraCombatant Far(World, FVector(9 * AuraMetre, 0.0f, 0.0f));
	GiveTheAura(Masochist);

	Masochist.SetHealth(600.0f);
	TestEqual(TEXT("at three fifths of its health no nova comes"), UCataclysmNova::Step(Masochist.Actor), 0.0f, 0.001f);

	Masochist.SetHealth(400.0f);
	TestEqual(TEXT("at two fifths a nova of 80% of the 200 weapon damage comes: 160"),
			  UCataclysmNova::Step(Masochist.Actor), 160.0f, 0.01f);
	TestEqual(TEXT("the enemy two metres off loses it"), Near.Health(), 840.0f, 0.01f);
	TestEqual(TEXT("and so does the one five metres off"), Edge.Health(), 840.0f, 0.01f);
	TestEqual(TEXT("and the one nine metres off does not"), Far.Health(), 1000.0f, 0.001f);
	TestEqual(TEXT("nor does the character that released it"), Masochist.Health(), 400.0f, 0.001f);

	const float SecondsUntilTheNext =
		Masochist.AbilitySystem->NovaAllowedAt() - static_cast<float>(World->GetTimeSeconds());
	TestEqual(TEXT("and the next is due three seconds after it"), SecondsUntilTheNext, 3.0f, 0.01f);
	TestEqual(TEXT("so a second on the same frame is refused"), UCataclysmNova::Step(Masochist.Actor), 0.0f, 0.001f);
	TestEqual(TEXT("and reaches nobody"), Near.Health(), 840.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmUnstableAuraNobodyNearTest,
	"Cataclysm.UnstableAura.ItIsReleasedWithNobodyStandingInIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "You release a nova every 3 seconds" does not make the release depend on there
 * being a target, so one goes out with nobody near and the interval restarts. The
 * other reading would let a character save novas up while alone.
 */
bool FCataclysmUnstableAuraNobodyNearTest::RunTest(const FString&)
{
	using namespace CataclysmUnstableAuraTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FUnstableAuraCombatant Alone(World, FVector::ZeroVector);
	GiveTheAura(Alone);
	Alone.SetHealth(400.0f);
	TestEqual(TEXT("a nova is released with nobody near"), UCataclysmNova::Step(Alone.Actor), 160.0f, 0.01f);
	TestTrue(TEXT("and the interval started, so the next is not due yet"),
			 Alone.AbilitySystem->NovaAllowedAt() > World->GetTimeSeconds());
	TestEqual(TEXT("and a second on the same frame is refused"), UCataclysmNova::Step(Alone.Actor), 0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmUnstableAuraWitheredTouchTest,
	"Cataclysm.UnstableAura.ACursedCharactersNovaIsAFifthSmallerAndSoIsWhatItTakes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * #2541, ruled 2026-10-26: Withered Touch cuts a share of one of the cursed player's
 * own stats, and the nova is a share of its weapon damage. TWO CHARACTERS ALIKE, ONE
 * CURSED, 20 m apart, each with an enemy 2 m off, so each 6 m nova reaches its own
 * enemy alone. THE CURSE IS THE TAG ALONE, laid by `ApplyTagForDuration` from the
 * cursed one's enemy: the tag is all `KeptUnderWitheredTouch` asks for, and the 20 is
 * the status table's row. The uncursed one is the control.
 */
bool FCataclysmUnstableAuraWitheredTouchTest::RunTest(const FString&)
{
	using namespace CataclysmUnstableAuraTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FGameplayTag Withered = UCataclysmSkillShapes::StatusTagFor(TEXT("Withered Touch"));
	if (!TestTrue(TEXT("set-up: the Withered Touch tag exists"), Withered.IsValid()))
	{
		return false;
	}
	FUnstableAuraCombatant Uncursed(World, FVector::ZeroVector);
	FUnstableAuraCombatant UncursedsEnemy(World, FVector(2 * AuraMetre, 0.0f, 0.0f));
	FUnstableAuraCombatant Cursed(World, FVector(0.0f, 20 * AuraMetre, 0.0f));
	FUnstableAuraCombatant CursedsEnemy(World, FVector(2 * AuraMetre, 20 * AuraMetre, 0.0f));
	GiveTheAura(Uncursed);
	GiveTheAura(Cursed);
	Uncursed.SetHealth(400.0f);
	Cursed.SetHealth(400.0f);
	if (!TestTrue(TEXT("set-up: the curse is on the cursed character and not on the other"),
			UCataclysmSkillEffects::ApplyTagForDuration(CursedsEnemy.Actor, Cursed.Actor, Withered, 60.0f)
				&& UCataclysmSkillEffects::HasTag(Cursed.Actor, Withered)
				&& !UCataclysmSkillEffects::HasTag(Uncursed.Actor, Withered)))
	{
		return false;
	}

	TestEqual(TEXT("control: the uncursed character's nova is 80% of the 200 weapon damage, 160"),
			  UCataclysmNova::Step(Uncursed.Actor), 160.0f, 0.01f);
	TestEqual(TEXT("the cursed character's is 80% of that, 128"), UCataclysmNova::Step(Cursed.Actor), 128.0f, 0.01f);
	TestEqual(TEXT("control: the uncursed character's enemy loses the 160"), UncursedsEnemy.Health(), 840.0f, 0.01f);
	TestEqual(TEXT("and the cursed character's enemy loses the 128"), CursedsEnemy.Health(), 872.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmUnstableAuraControlTest,
	"Cataclysm.UnstableAura.WithoutItAHurtCharacterReleasesNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** THE CONTROL: the same character at two fifths with its weapon and no row. */
bool FCataclysmUnstableAuraControlTest::RunTest(const FString&)
{
	using namespace CataclysmUnstableAuraTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FUnstableAuraCombatant Masochist(World, FVector::ZeroVector);
	FUnstableAuraCombatant Near(World, FVector(2 * AuraMetre, 0.0f, 0.0f));
	Masochist.AbilitySystem->SetNumericAttributeBase(Combat::GetAttackDamageAttribute(), 200.0f);
	Masochist.SetHealth(400.0f);
	const float NearBefore = Near.Health();
	TestEqual(TEXT("no nova"), UCataclysmNova::Step(Masochist.Actor), 0.0f, 0.001f);
	TestEqual(TEXT("and the enemy is unhurt"), Near.Health(), NearBefore, 0.001f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
