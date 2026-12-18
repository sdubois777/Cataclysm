// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

// The new-code drawbacks' slice 3 (2026-12-18): one test of "ready to use" (`IsReadyToUse`), the movement skill and the
// ultimate using themselves when ready (D1-4, D2-1), and a timed pool action "for each of your skills that is ready to
// use" (D2-6). No workbook rows yet: each test gives the character the stat or the action by hand.

namespace CataclysmReadyAndAutoUseTest
{
	constexpr float FrameSeconds = 1.0f / 60.0f;

	/** A possessed player of the game's own controller, holding the skills of `DamageType` `WeaponType`. */
	struct FReadyPlayer
	{
		FReadyPlayer(UWorld* World, const TCHAR* DamageType, const TCHAR* WeaponType)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			Controller = World->SpawnActor<ACataclysmPlayerController>();
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Player)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
			System = State->GetCataclysmAbilitySystemComponent();
			Slots = Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
			if (!System || !Slots)
			{
				return;
			}
			Slots->SetDamageType(DamageType);
			Slots->EquipWeaponType(WeaponType);
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
			Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 0.0f);
		}

		bool IsUsable() const { return Controller && Player && System && Slots; }

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}

		float Get(const FGameplayAttribute& Attribute) const
		{
			return System->GetNumericAttribute(Attribute);
		}

		/** The character holds `Stat` at flat `Value`, and nothing else from gear. */
		void Holds(const TCHAR* Stat, float Value) const
		{
			FCataclysmStatModifier Flat;
			Flat.Bucket = ECataclysmStatBucket::Flat;
			Flat.Source = ECataclysmModifierSource::GearAffix;
			Flat.Value = Value;
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
			Line.Base = 0.0f;
			Line.Modifiers = {Flat};
			System->SetStatInputs(MoveTemp(Inputs));
		}

		/** The key of `Slot` goes down, as the controller's binding passes it on. */
		void Presses(ECataclysmAbilitySlot Slot) const
		{
			System->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(Slot));
		}

		/** The key of `Slot` comes up, and a frame runs. */
		void Releases(ECataclysmAbilitySlot Slot) const
		{
			System->AbilityInputTagReleased(CataclysmAbilitySlots::Tag(Slot));
			Frame();
		}

		/** The controller's frame, which acts on what the keys did. */
		void Frame() const
		{
			Controller->PostProcessInput(FrameSeconds, /*bGamePaused=*/false);
		}

		/** Whether `Slot`'s skill has been used: its cooldown runs, or it is running. */
		bool HasUsed(ECataclysmAbilitySlot Slot) const
		{
			if (System->HasMatchingGameplayTag(UCataclysmSkillSlots::CooldownTag(Slot)))
			{
				return true;
			}
			const FGameplayTag Key = CataclysmAbilitySlots::Tag(Slot);
			for (const FGameplayAbilitySpec& Spec : System->GetActivatableAbilities())
			{
				if (Spec.IsActive() && Spec.GetDynamicSpecSourceTags().HasTagExact(Key))
				{
					return true;
				}
			}
			return false;
		}

		ACataclysmPlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmWeaponSlotsComponent* Slots = nullptr;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmIsReadyToUseTest,
	"Cataclysm.ReadyAndAutoUse.ASkillIsReadyWhenAPressWouldUseItNowAndTheBasicAttackNeverIs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmIsReadyToUseTest::RunTest(const FString&)
{
	using namespace CataclysmReadyAndAutoUseTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// A WAR GREATSWORD: a Heavy, a Support with a cooldown, and War's aura, Blood and Iron.
	FReadyPlayer Rig(World, TEXT("War"), TEXT("Greatsword"));
	if (!TestTrue(TEXT("set-up: a possessed player holding a War Greatsword"), Rig.IsUsable()))
	{
		return false;
	}
	const FGameplayAttribute Mana = UCataclysmVitalAttributeSet::GetManaAttribute();

	TestFalse(TEXT("the basic attack is never ready: it is not one of your skills (Q1)"),
		Rig.System->IsReadyToUse(ECataclysmAbilitySlot::BasicAttack));

	// THE COST. The Heavy costs 12 mana.
	TestTrue(TEXT("control: the Heavy is ready with mana for it"), Rig.System->IsReadyToUse(ECataclysmAbilitySlot::Heavy));
	Rig.Set(Mana, 0.0f);
	TestFalse(TEXT("and not with none"), Rig.System->IsReadyToUse(ECataclysmAbilitySlot::Heavy));
	Rig.Set(Mana, 1000.0f);

	// THE COOLDOWN. War Shout, a self buff, has one.
	if (!TestTrue(TEXT("control: the Support is ready before it is used"),
			Rig.System->IsReadyToUse(ECataclysmAbilitySlot::Support)))
	{
		return false;
	}
	Rig.Presses(ECataclysmAbilitySlot::Support);
	Rig.Frame();
	if (TestTrue(TEXT("set-up: a press used the Support"), Rig.HasUsed(ECataclysmAbilitySlot::Support)))
	{
		TestFalse(TEXT("and while its cooldown runs it is not ready"),
			Rig.System->IsReadyToUse(ECataclysmAbilitySlot::Support));
	}
	Rig.Releases(ECataclysmAbilitySlot::Support);

	// THE AURA: ready while off, not while on, because a press would switch it off (Q3).
	if (!TestTrue(TEXT("control: the aura is ready while it is off"),
			Rig.System->IsReadyToUse(ECataclysmAbilitySlot::Aura)))
	{
		return false;
	}
	Rig.Presses(ECataclysmAbilitySlot::Aura);
	Rig.Frame();
	Rig.Releases(ECataclysmAbilitySlot::Aura);
	if (TestTrue(TEXT("set-up: a press switched the aura on"), Rig.HasUsed(ECataclysmAbilitySlot::Aura)))
	{
		TestFalse(TEXT("and a switched-on aura is not ready"), Rig.System->IsReadyToUse(ECataclysmAbilitySlot::Aura));
	}
	Rig.Presses(ECataclysmAbilitySlot::Aura);
	Rig.Frame();
	Rig.Releases(ECataclysmAbilitySlot::Aura);
	if (TestFalse(TEXT("set-up: a second press switched the aura off"), Rig.HasUsed(ECataclysmAbilitySlot::Aura)))
	{
		TestTrue(TEXT("and it is ready again"), Rig.System->IsReadyToUse(ECataclysmAbilitySlot::Aura));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAutomaticUseGateTest,
	"Cataclysm.ReadyAndAutoUse.ASkillMayUseItselfOnlyInADungeonUnpausedWithNoScreenOpenAliveAndNotStunned",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAutomaticUseGateTest::RunTest(const FString&)
{
	// THE RULE ALONE (Q2), with no world, as `PauseIsWanted` is tested. The one combination that allows, and each of the
	// five facts changed on its own.
	TestTrue(TEXT("in a dungeon, not paused, no screen open, alive, not stunned: allowed"),
		ACataclysmPlayerController::AutomaticUseIsAllowed(true, false, false, false, false));
	TestFalse(TEXT("outside a dungeon: not"),
		ACataclysmPlayerController::AutomaticUseIsAllowed(false, false, false, false, false));
	TestFalse(TEXT("paused: not"), ACataclysmPlayerController::AutomaticUseIsAllowed(true, true, false, false, false));
	TestFalse(TEXT("a full screen open: not"),
		ACataclysmPlayerController::AutomaticUseIsAllowed(true, false, true, false, false));
	TestFalse(TEXT("dead: not"), ACataclysmPlayerController::AutomaticUseIsAllowed(true, false, false, true, false));
	TestFalse(TEXT("stunned: not"), ACataclysmPlayerController::AutomaticUseIsAllowed(true, false, false, false, true));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMovementUsesItselfTest,
	"Cataclysm.ReadyAndAutoUse.TheMovementSkillUsesItselfWhenReadyOnlyWithItsRowAndOnlyWhenAllowed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMovementUsesItselfTest::RunTest(const FString&)
{
	using namespace CataclysmReadyAndAutoUseTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// A DEMONIC WHIP: its movement skill is Reel. The automatic use is driven by calling the controller's function with
	// the gate's answer in hand, then one frame, which is what `PlayerTick` does in a dungeon.
	FReadyPlayer Rig(World, TEXT("Demonic"), TEXT("Whip"));
	if (!TestTrue(TEXT("set-up: a possessed player holding a Demonic Whip"), Rig.IsUsable())
		|| !TestTrue(TEXT("set-up: Reel is ready"), Rig.System->IsReadyToUse(ECataclysmAbilitySlot::Movement)))
	{
		return false;
	}

	// CONTROL: without the row, nothing is pressed.
	TestEqual(TEXT("control: without the row nothing uses itself"), Rig.Controller->UseWhatUsesItselfWhenReady(true), 0);
	Rig.Frame();
	TestFalse(TEXT("and Reel is not used"), Rig.HasUsed(ECataclysmAbilitySlot::Movement));

	Rig.Holds(UCataclysmAbilitySystemComponent::MovementSkillUsesItselfStat, 1.0f);
	TestEqual(TEXT("with the row, when the gate refuses, nothing is pressed"),
		Rig.Controller->UseWhatUsesItselfWhenReady(false), 0);
	Rig.Frame();
	TestFalse(TEXT("and Reel is not used"), Rig.HasUsed(ECataclysmAbilitySlot::Movement));

	TestEqual(TEXT("with the row and the gate allowing, the movement key alone is pressed"),
		Rig.Controller->UseWhatUsesItselfWhenReady(true), 1);
	Rig.Frame();
	TestTrue(TEXT("and Reel is used"), Rig.HasUsed(ECataclysmAbilitySlot::Movement));
	TestEqual(TEXT("while its cooldown runs it is not pressed again"), Rig.Controller->UseWhatUsesItselfWhenReady(true), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmUltimateUsesItselfTest,
	"Cataclysm.ReadyAndAutoUse.TheUltimateUsesItselfAtFiftyFervourAndNotAtFortyNine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmUltimateUsesItselfTest::RunTest(const FString&)
{
	using namespace CataclysmReadyAndAutoUseTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// THE ULTIMATE COSTS 50 FERVOUR (`SkillSlots.csv`) as well as its mana. The Demonic Whip's is The Gathering.
	FReadyPlayer Rig(World, TEXT("Demonic"), TEXT("Whip"));
	if (!TestTrue(TEXT("set-up: a possessed player holding a Demonic Whip"), Rig.IsUsable()))
	{
		return false;
	}
	const FGameplayAttribute Fervour = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();

	// CONTROL: at 50 Fervour without the row, nothing is pressed.
	Rig.Set(Fervour, 50.0f);
	TestTrue(TEXT("set-up: at 50 Fervour the ultimate is ready"), Rig.System->IsReadyToUse(ECataclysmAbilitySlot::Ultimate));
	TestEqual(TEXT("control: without the row nothing uses itself"), Rig.Controller->UseWhatUsesItselfWhenReady(true), 0);
	Rig.Frame();
	TestFalse(TEXT("and the ultimate is not used"), Rig.HasUsed(ECataclysmAbilitySlot::Ultimate));

	Rig.Holds(UCataclysmAbilitySystemComponent::UltimateUsesItselfStat, 1.0f);
	Rig.Set(Fervour, 49.0f);
	TestEqual(TEXT("with the row at 49 Fervour, nothing is pressed"), Rig.Controller->UseWhatUsesItselfWhenReady(true), 0);
	Rig.Frame();
	TestFalse(TEXT("and the ultimate is not used"), Rig.HasUsed(ECataclysmAbilitySlot::Ultimate));

	Rig.Set(Fervour, 50.0f);
	TestEqual(TEXT("with the row at 50 Fervour, the ultimate's key alone is pressed"),
		Rig.Controller->UseWhatUsesItselfWhenReady(true), 1);
	Rig.Frame();
	TestTrue(TEXT("and the ultimate is used"), Rig.HasUsed(ECataclysmAbilitySlot::Ultimate));
	TestTrue(*FString::Printf(TEXT("and paid its Fervour: %.1f left"), Rig.Get(Fervour)), Rig.Get(Fervour) < 50.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHealthLostPerSkillReadyTest,
	"Cataclysm.ReadyAndAutoUse.ATimedHealthLossForEachReadySkillTakesItsShareTimesTheSkillsReadyAndCannotKill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHealthLostPerSkillReadyTest::RunTest(const FString&)
{
	using namespace CataclysmReadyAndAutoUseTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// A DEMONIC WHIP at 0 Fervour: its Heavy (12 mana), Special (40), Support (25) and Movement (20) are ready, its
	// ultimate is not. At 30 mana the Special is not ready either. Health 10000, so 1% is 100.
	FReadyPlayer Rig(World, TEXT("Demonic"), TEXT("Whip"));
	if (!TestTrue(TEXT("set-up: a possessed player holding a Demonic Whip"), Rig.IsUsable()))
	{
		return false;
	}
	const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
	const FGameplayAttribute Mana = UCataclysmVitalAttributeSet::GetManaAttribute();
	if (!TestEqual(TEXT("set-up: four skills are ready"), Rig.System->CountSkillsReady(), 4))
	{
		return false;
	}

	// "EVERY 5 SECONDS YOU LOSE 1% OF YOUR MAXIMUM HEALTH FOR EACH OF YOUR SKILLS THAT IS READY TO USE", built by hand.
	const auto Every5Seconds = [](ECataclysmStatScale Scale)
	{
		FCataclysmPoolAction Loss;
		Loss.Event = FName(TEXT("every_seconds"));
		Loss.EverySeconds = 5.0f;
		Loss.Pool = FName(TEXT("health"));
		Loss.Base = ECataclysmPoolActionBase::Maximum;
		Loss.Percent = -1.0f;
		Loss.Scale = Scale;
		Loss.ScaleStep = Scale == ECataclysmStatScale::Fixed ? 0.0f : 1.0f;
		return Loss;
	};
	// FIVE MORE SECONDS OF ONE FIGHT, a second at a time, as `Cataclysm.Enchantments.` steps a timed row. The rows below
	// share one timed key (the pool and the period), so swapping one for another mid-fight pays no period twice.
	Rig.System->NoteHitDealt();
	const auto FiveSeconds = [&]()
	{
		const float Until = World->TimeSeconds + 5.0f;
		while (World->TimeSeconds < Until - 0.001f)
		{
			World->TimeSeconds += 1.0f;
			Rig.System->NoteHitDealt();
			Rig.System->StepTimedGrants();
		}
	};

	// CONTROL: the same loss with no scale takes 1%, whatever is ready.
	Rig.System->SetPoolActions({Every5Seconds(ECataclysmStatScale::Fixed)});
	FiveSeconds();
	TestEqual(TEXT("control: with no scale five seconds take 100"), 10000.0f - Rig.Get(Health), 100.0f, 0.01f);

	Rig.Set(Health, 10000.0f);
	Rig.System->SetPoolActions({Every5Seconds(ECataclysmStatScale::PerSkillReady)});
	FiveSeconds();
	TestEqual(TEXT("for each ready skill, with four ready, five seconds take 400"), 10000.0f - Rig.Get(Health), 400.0f,
		0.01f);

	Rig.Set(Health, 10000.0f);
	Rig.Set(Mana, 30.0f);
	if (TestEqual(TEXT("set-up: at 30 mana three skills are ready"), Rig.System->CountSkillsReady(), 3))
	{
		FiveSeconds();
		TestEqual(TEXT("and the next five seconds take 300"), 10000.0f - Rig.Get(Health), 300.0f, 0.01f);
	}

	// IT CANNOT KILL: a row's own health loss stops at 1.
	Rig.Set(Health, 150.0f);
	FiveSeconds();
	TestEqual(TEXT("from 150 health a loss of 300 leaves 1"), Rig.Get(Health), 1.0f, 0.01f);
	return true;
}
