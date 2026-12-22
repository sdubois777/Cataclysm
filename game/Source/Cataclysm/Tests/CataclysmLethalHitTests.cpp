// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "CataclysmTestWorld.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmReadyUltimate.h"

/**
 * Nothing Stops It, the Ravager's third choice at 200 points: the hit. Issue #1515, and the owner's text of 2026-12-21.
 *
 * "If your Ultimate is ready and you can pay for it, a single hit that would kill you uses it at once instead: you are left
 * at 1 health and take no damage for 3 seconds."
 *
 * RULED 2026-09-23 UNDER THE OWNER'S DELEGATION: a damage over time tick is not "a single hit", so only a hit is stopped,
 * and the window after it stops all damage, ticks included.
 *
 * THE STATS ARE GIVEN BY HAND, `lethal_hit_uses_ultimate` as a flag and `damage_immunity_after_lethal_hit_seconds` as the 3.
 * A bare actor has no controller to use the Ultimate on the next frame, so these tests call `UseTheUltimateOwed`; that the
 * player's controller does is `Cataclysm.RavagerCapstones.NothingStopsItUsesTheUltimateOnThePlayersNextFrame`.
 */
namespace CataclysmLethalHitTest
{
	using Vital = UCataclysmVitalAttributeSet;

	constexpr float Pool = 1000.0f;

	/** A character carrying the attribute sets a blow needs at both ends. */
	struct FScopedFighter
	{
		explicit FScopedFighter(UWorld* World)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);

			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();

			// Raw pointers on purpose: AddAttributeSetSubobject is a template and
			// a TObjectPtr deduces the wrapper rather than the set.
			UCataclysmVitalAttributeSet* NewVitals =
				NewObject<UCataclysmVitalAttributeSet>(Actor);
			UCataclysmCombatAttributeSet* NewCombat =
				NewObject<UCataclysmCombatAttributeSet>(Actor);
			UCataclysmResistanceAttributeSet* NewResist =
				NewObject<UCataclysmResistanceAttributeSet>(Actor);
			UCataclysmAllResistanceAttributeSet* NewAllResist =
				NewObject<UCataclysmAllResistanceAttributeSet>(Actor);
			AbilitySystem->AddAttributeSetSubobject(NewVitals);
			AbilitySystem->AddAttributeSetSubobject(NewCombat);
			AbilitySystem->AddAttributeSetSubobject(NewResist);
			AbilitySystem->AddAttributeSetSubobject(NewAllResist);
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);

			AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), Pool);
			AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), Pool);
		}

		~FScopedFighter()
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

		/** Give this character flat figures, as passive rows would. */
		void Hold(const TMap<FName, float>& Stats)
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			for (const TPair<FName, float>& Stat : Stats)
			{
				FCataclysmStatModifier Flat;
				Flat.Bucket = ECataclysmStatBucket::Flat;
				Flat.Source = ECataclysmModifierSource::PassiveKeystone;
				Flat.Value = Stat.Value;
				FCataclysmStatInputs& Line = Inputs.FindOrAdd(Stat.Key);
				Line.Base = 0.0f;
				Line.Modifiers = {Flat};
			}
			AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		/** Hold the whole option and an Ultimate that is ready. */
		void HoldNothingStopsIt()
		{
			Hold({{FName(UCataclysmAbilitySystemComponent::LethalHitUsesUltimateStat), 1.0f},
				  {FName(UCataclysmAbilitySystemComponent::ImmuneAfterLethalHitSecondsStat), 3.0f}});
			Ultimate = CataclysmReadyUltimate::Give(AbilitySystem, Actor);
		}

		/** Whether a lethal hit was stopped and its Ultimate is still to be used. */
		bool OwesTheUltimate() const
		{
			return AbilitySystem->UltimateOwedForALethalHit() == ECataclysmAbilitySlot::Ultimate;
		}

		float Fervour() const
		{
			return AbilitySystem->GetNumericAttribute(
				UCataclysmClassResourceAttributeSet::GetClassResourceAttribute());
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
		UCataclysmSelfBuffSkill* Ultimate = nullptr;
	};

	/** A blow worth `Damage` from `From` to `To`. */
	void Strike(const FScopedFighter& From, const FScopedFighter& To, float Damage)
	{
		UCataclysmSkillEffects::ApplyDirectDamage(From.Actor, To.Actor, Damage);
	}

	/** A damage over time tick worth `Damage`. */
	void TickOf(const FScopedFighter& From, const FScopedFighter& To, float Damage)
	{
		FCataclysmHitDelivery AsATick;
		AsATick.bIsDamageOverTime = true;
		UCataclysmSkillEffects::ApplyDirectDamage(From.Actor, To.Actor, Damage, AsATick);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLethalHitSavedTest,
	"Cataclysm.LethalHit.ALethalHitLeavesOneHealthAndTheNextThreeSecondsTakeNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A blow worth five times the pool leaves one health and owes the Ultimate; a blow
 * two seconds later takes nothing; a blow after the three seconds hurts again.
 */
bool FCataclysmLethalHitSavedTest::RunTest(const FString&)
{
	using namespace CataclysmLethalHitTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FScopedFighter Attacker(World);
	FScopedFighter Ravager(World);
	Ravager.HoldNothingStopsIt();

	Strike(Attacker, Ravager, Pool * 5.0f);
	TestEqual(TEXT("a blow worth five times the pool leaves one health"),
			  Ravager.Health(), 1.0f, 0.001f);
	TestTrue(TEXT("and the Ultimate is still to be used"), Ravager.OwesTheUltimate());

	World->TimeSeconds += 2.0f;
	Strike(Attacker, Ravager, 300.0f);
	TestEqual(TEXT("two seconds later a blow of 300 takes nothing"),
			  Ravager.Health(), 1.0f, 0.001f);

	World->TimeSeconds += 1.1f;
	Strike(Attacker, Ravager, 0.5f);
	TestEqual(TEXT("and after the three seconds a blow hurts again"),
			  Ravager.Health(), 0.5f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLethalHitUnheldTest,
	"Cataclysm.LethalHit.WithoutTheChoiceOrAReadyUltimateALethalHitKills",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A character with a ready Ultimate and not the choice dies to the blow. So does one with the choice and no Ultimate, one
 * whose Ultimate is on cooldown, and one that cannot pay its Fervour. THE CONTROL is one with the choice and all of it.
 */
bool FCataclysmLethalHitUnheldTest::RunTest(const FString&)
{
	using namespace CataclysmLethalHitTest;
	using Resource = UCataclysmClassResourceAttributeSet;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FScopedFighter Attacker(World);
	const auto LeftAfterALethalBlow = [&](TFunctionRef<void(FScopedFighter&)> Prepare)
	{
		FScopedFighter Struck(World);
		Struck.HoldNothingStopsIt();
		Prepare(Struck);
		Strike(Attacker, Struck, Pool * 5.0f);
		return Struck.Health();
	};

	TestEqual(TEXT("control: with the choice and a ready Ultimate one health is left"),
			  LeftAfterALethalBlow([](FScopedFighter&) {}), 1.0f, 0.001f);
	TestEqual(TEXT("without the choice the blow kills"), LeftAfterALethalBlow([](FScopedFighter& Who)
			  { Who.Hold({{FName(UCataclysmAbilitySystemComponent::ImmuneAfterLethalHitSecondsStat), 3.0f}}); }),
			  0.0f, 0.001f);
	TestEqual(TEXT("and without an Ultimate"), LeftAfterALethalBlow([](FScopedFighter& Who)
			  { Who.AbilitySystem->ClearAbility(Who.Ultimate->GetCurrentAbilitySpecHandle()); }), 0.0f, 0.001f);
	TestEqual(TEXT("and while the Ultimate is on cooldown"), LeftAfterALethalBlow([](FScopedFighter& Who)
			  {
				  UCataclysmGameplayAbility::ApplyCooldownEffect(
					  Who.AbilitySystem, UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Ultimate), 5.0f);
			  }), 0.0f, 0.001f);
	TestEqual(TEXT("and with one Fervour less than it costs"), LeftAfterALethalBlow([](FScopedFighter& Who)
			  { Who.AbilitySystem->SetNumericAttributeBase(Resource::GetClassResourceAttribute(),
														   Who.Ultimate->FervourCostFor(Who.AbilitySystem) - 1.0f); }),
			  0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLethalHitTickTest,
	"Cataclysm.LethalHit.ATickIsNotASingleHitButTheWindowStopsTicksToo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A lethal damage over time tick is not saved, and a tick inside the window
 * after a saved hit takes nothing. Both halves of the 2026-09-23 ruling.
 */
bool FCataclysmLethalHitTickTest::RunTest(const FString&)
{
	using namespace CataclysmLethalHitTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FScopedFighter Attacker(World);
	FScopedFighter Ticked(World);
	FScopedFighter Struck(World);
	Ticked.HoldNothingStopsIt();
	Struck.HoldNothingStopsIt();

	TickOf(Attacker, Ticked, Pool * 5.0f);
	TestEqual(TEXT("a lethal tick is not a single hit, so it kills"),
			  Ticked.Health(), 0.0f, 0.001f);

	Strike(Attacker, Struck, Pool * 5.0f);
	World->TimeSeconds += 1.0f;
	TickOf(Attacker, Struck, 0.5f);
	TestEqual(TEXT("but a tick inside the window after a saved hit takes nothing"),
			  Struck.Health(), 1.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLethalHitUseTest,
	"Cataclysm.LethalHit.TheUltimateIsUsedAndPaidForAndTheNextLethalHitKills",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owed Ultimate starts, although a skill is in use and the character is stunned, and it costs its Fervour and starts
 * its cooldown as any use does. A lethal hit after the three seconds then kills, because the Ultimate is not ready. And a
 * blow that would not kill owes nothing.
 */
bool FCataclysmLethalHitUseTest::RunTest(const FString&)
{
	using namespace CataclysmLethalHitTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FScopedFighter Attacker(World);
	FScopedFighter Ravager(World);
	Ravager.HoldNothingStopsIt();
	if (!TestNotNull(TEXT("an Ultimate"), Ravager.Ultimate))
	{
		return false;
	}
	const float Cost = Ravager.Ultimate->FervourCostFor(Ravager.AbilitySystem);
	const float Held = Ravager.Fervour();

	Strike(Attacker, Ravager, 400.0f);
	TestEqual(TEXT("a blow that would not kill lands in full"), Ravager.Health(), Pool - 400.0f, 0.001f);
	TestFalse(TEXT("and owes nothing"), Ravager.OwesTheUltimate());
	TestFalse(TEXT("so nothing is used"), Ravager.AbilitySystem->UseTheUltimateOwed());

	UCataclysmSkillEffects::ApplyStun(Attacker.Actor, Ravager.Actor, 2.0f, /*DamageDealt=*/0.0f,
									  /*bStunIsDesigned=*/true);
	TestTrue(TEXT("set-up: it is stunned"), UCataclysmSkillEffects::IsStunned(Ravager.Actor));
	Strike(Attacker, Ravager, Pool * 5.0f);
	TestEqual(TEXT("set-up: the lethal blow leaves one health"), Ravager.Health(), 1.0f, 0.001f);
	TestTrue(TEXT("the owed Ultimate is pressed"), Ravager.AbilitySystem->UseTheUltimateOwed());
	TestTrue(TEXT("and it runs, stunned or not"), Ravager.Ultimate->IsActive());
	TestFalse(TEXT("nothing is owed any more"), Ravager.OwesTheUltimate());
	TestTrue(TEXT("control: it costs Fervour"), Cost > 0.0f);
	TestEqual(TEXT("and its Fervour is paid"), Held - Ravager.Fervour(), Cost, 0.001f);
	TestTrue(TEXT("and its cooldown has begun"), CataclysmReadyUltimate::CooldownLeft(Ravager.AbilitySystem) > 3.1f);

	World->TimeSeconds += 3.1f;
	Strike(Attacker, Ravager, 5.0f);
	TestEqual(TEXT("after the three seconds a lethal hit kills"), Ravager.Health(), 0.0f, 0.001f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
