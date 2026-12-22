// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmMinion.h"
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

		/** One flat stat the character holds, for skills carrying `RequiredTag` if one is named. */
		struct FHeld
		{
			const TCHAR* Stat = nullptr;
			float Value = 0.0f;
			const TCHAR* RequiredTag = nullptr;
		};

		/** The character holds these stats, and nothing else from gear. */
		void Holds(const TArray<FHeld>& Rows) const
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			for (const FHeld& Each : Rows)
			{
				FCataclysmStatModifier Flat;
				Flat.Bucket = ECataclysmStatBucket::Flat;
				Flat.Source = ECataclysmModifierSource::GearAffix;
				Flat.Value = Each.Value;
				if (Each.RequiredTag)
				{
					Flat.RequiredTags.AddTag(
						FGameplayTag::RequestGameplayTag(FName(Each.RequiredTag), /*ErrorIfNotFound=*/false));
				}
				FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Each.Stat));
				Line.Base = 0.0f;
				Line.Modifiers.Add(Flat);
			}
			System->SetStatInputs(MoveTemp(Inputs));
		}

		/** The character holds `Stat` at flat `Value`, and nothing else from gear. */
		void Holds(const TCHAR* Stat, float Value) const
		{
			Holds(TArray<FHeld>{{Stat, Value, nullptr}});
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

		/** What the ready test's parts say of `Slot`, for a failure's log: each check `IsReadyToUse` asks. */
		FString Describe(ECataclysmAbilitySlot Slot) const
		{
			const FGameplayTag Key = CataclysmAbilitySlots::Tag(Slot);
			const FGameplayAbilityActorInfo* Info = System->AbilityActorInfo.Get();
			for (const FGameplayAbilitySpec& Spec : System->GetActivatableAbilities())
			{
				if (!Spec.Ability || !Spec.GetDynamicSpecSourceTags().HasTagExact(Key))
				{
					continue;
				}
				const UGameplayAbility* Instance =
					Spec.GetPrimaryInstance() ? Spec.GetPrimaryInstance() : Spec.Ability.Get();
				const UCataclysmGameplayAbility* Cataclysm = Cast<UCataclysmGameplayAbility>(Instance);
				return FString::Printf(
					TEXT("%s: mana %.1f, mana cost %.1f, active %d, cooldown tag %d, blocked by a skill in use %d, "
						 "cooldown check %d, cost check %d, may activate %d, ready %d"),
					*Instance->GetName(), Get(UCataclysmVitalAttributeSet::GetManaAttribute()),
					Cataclysm ? Cataclysm->ManaCostFor(System, /*bForAUse=*/false) : -1.0f, Spec.IsActive() ? 1 : 0,
					System->HasMatchingGameplayTag(UCataclysmSkillSlots::CooldownTag(Slot)) ? 1 : 0,
					System->ASkillInUseBlocks(Spec.Handle) ? 1 : 0,
					Info && Instance->CheckCooldown(Spec.Handle, Info, nullptr) ? 1 : 0,
					Info && Instance->CheckCost(Spec.Handle, Info, nullptr) ? 1 : 0,
					Info && Instance->CanActivateAbility(Spec.Handle, Info) ? 1 : 0,
					System->IsReadyToUse(Slot) ? 1 : 0);
			}
			return TEXT("no skill in that slot");
		}

		/** Each skill slot, described. */
		FString DescribeAll() const
		{
			FString All;
			for (const ECataclysmAbilitySlot Slot : {ECataclysmAbilitySlot::Heavy, ECataclysmAbilitySlot::Special,
					 ECataclysmAbilitySlot::Support, ECataclysmAbilitySlot::Aura, ECataclysmAbilitySlot::Ultimate,
					 ECataclysmAbilitySlot::Movement})
			{
				All += Describe(Slot) + TEXT(" | ");
			}
			return All;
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

	// THE COST. The War Greatsword's Heavy states its own cost, 14 mana (`WeaponSkills.csv`).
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

	// A DEMONIC WHIP at 0 Fervour. What this character pays (`ManaCostFor`, measured in the first window and printed by
	// `Describe` below) is less than the costs `WeaponSkills.csv` states: Heavy 2.3 mana, Special 2.8, Support 7.6,
	// Movement 4.3, Ultimate 52.2 and 50 Fervour. Demonic's aura, Conflagration, reserves mana and is ready while it is
	// off. So at full mana five are ready, all but the ultimate; at 5 mana four, the Support too short.
	// Health 10000, so 1% is 100.
	FReadyPlayer Rig(World, TEXT("Demonic"), TEXT("Whip"));
	if (!TestTrue(TEXT("set-up: a possessed player holding a Demonic Whip"), Rig.IsUsable()))
	{
		return false;
	}
	const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
	const FGameplayAttribute Mana = UCataclysmVitalAttributeSet::GetManaAttribute();
	if (!TestEqual(TEXT("set-up: five skills are ready"), Rig.System->CountSkillsReady(), 5))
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
	TestEqual(TEXT("for each ready skill, with five ready, five seconds take 500"), 10000.0f - Rig.Get(Health), 500.0f,
		0.01f);

	Rig.Set(Health, 10000.0f);
	Rig.Set(Mana, 5.0f);
	AddInfo(TEXT("at 5 mana: ") + Rig.DescribeAll());
	if (TestEqual(TEXT("set-up: at 5 mana four skills are ready"), Rig.System->CountSkillsReady(), 4))
	{
		FiveSeconds();
		TestEqual(TEXT("and the next five seconds take 400"), 10000.0f - Rig.Get(Health), 400.0f, 0.01f);
	}

	// IT CANNOT KILL: a row's own health loss stops at 1.
	Rig.Set(Health, 150.0f);
	FiveSeconds();
	TestEqual(TEXT("from 150 health a loss of 400 leaves 1"), Rig.Get(Health), 1.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTrapSlotReadyTest,
	"Cataclysm.ReadyAndAutoUse.ATrapSlotIsReadyWhenAPressWouldPlaceATrapAndNotOnceItsCooldownRuns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTrapSlotReadyTest::RunTest(const FString&)
{
	using namespace CataclysmReadyAndAutoUseTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// "READY" MEANS A PRESS WOULD START A USE OF THE SKILL, and placing a trap is a use (ruled by the coordinating
	// session, 2026-12-18). The Demonic Whip's Special (Tether, 2.8 mana for this character, measured) made a trap
	// slot, as `Cataclysm.Traps.` makes it.
	FReadyPlayer Rig(World, TEXT("Demonic"), TEXT("Whip"));
	if (!TestTrue(TEXT("set-up: a possessed player holding a Demonic Whip"), Rig.IsUsable()))
	{
		return false;
	}
	const FGameplayAttribute Mana = UCataclysmVitalAttributeSet::GetManaAttribute();
	Rig.Holds({{UCataclysmAbilitySystemComponent::SkillSlotIsATrapStat, 1.0f, TEXT("Slot.Special")}});
	if (!TestTrue(TEXT("set-up: the Special slot is a trap slot"),
			Rig.System->SlotIsASkillTrap(ECataclysmAbilitySlot::Special)))
	{
		return false;
	}

	TestTrue(TEXT("with mana for it, the trap slot is ready"), Rig.System->IsReadyToUse(ECataclysmAbilitySlot::Special));
	Rig.Set(Mana, 2.0f);
	AddInfo(TEXT("at 2 mana: ") + Rig.Describe(ECataclysmAbilitySlot::Special));
	TestFalse(TEXT("with 2 mana, short of the Special's 2.8, it is not"),
		Rig.System->IsReadyToUse(ECataclysmAbilitySlot::Special));
	Rig.Set(Mana, 1000.0f);

	// THE PRESS AND THE READY TEST AGREE: the press places a trap, after which the slot is not ready.
	Rig.Presses(ECataclysmAbilitySlot::Special);
	Rig.Frame();
	Rig.Releases(ECataclysmAbilitySlot::Special);
	if (!TestEqual(TEXT("set-up: the press placed one trap. If none, DT_MinionTypes may be older than "
						"game/Data/MinionTypes.csv: run tools/generate_datatable_assets.py"),
			ACataclysmMinion::SkillTrapsOf(Rig.Player).Num(), 1))
	{
		return false;
	}
	TestFalse(TEXT("while the trap's cooldown runs the slot is not ready"),
		Rig.System->IsReadyToUse(ECataclysmAbilitySlot::Special));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGadgetSlotReadyTest,
	"Cataclysm.ReadyAndAutoUse.AGadgetSlotIsReadyWhenThereIsRoomToPlaceAGadgetAndNotWhenAPressWouldOnlyMoveOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGadgetSlotReadyTest::RunTest(const FString&)
{
	using namespace CataclysmReadyAndAutoUseTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// PLACING A GADGET IS A USE; MOVING ONE ALREADY PLACED IS NOT (ruled 2026-12-18). A gadget reserves 15 of the
	// maximum Fervour (`ACataclysmMinion::SkillGadgetFervourReserve`), so a maximum of 15 is room for one gadget and a
	// maximum of 0 is room for none. The Demonic Whip's Heavy made a gadget slot, as `Cataclysm.SkillGadgets.` makes it.
	FReadyPlayer Rig(World, TEXT("Demonic"), TEXT("Whip"));
	if (!TestTrue(TEXT("set-up: a possessed player holding a Demonic Whip"), Rig.IsUsable()))
	{
		return false;
	}
	const FGameplayAttribute MaxFervour = UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute();
	Rig.Holds({{UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat, 1.0f, TEXT("Slot.Heavy")}});
	if (!TestTrue(TEXT("set-up: the Heavy slot is a gadget slot"),
			Rig.System->SlotIsASkillGadget(ECataclysmAbilitySlot::Heavy)))
	{
		return false;
	}

	Rig.Set(MaxFervour, 0.0f);
	TestFalse(TEXT("with no room for a gadget, the gadget slot is not ready"),
		Rig.System->IsReadyToUse(ECataclysmAbilitySlot::Heavy));
	Rig.Set(MaxFervour, 15.0f);
	TestTrue(TEXT("with room for one, it is ready"), Rig.System->IsReadyToUse(ECataclysmAbilitySlot::Heavy));

	// ONCE THE ONE GADGET STANDS, A PRESS WOULD ONLY MOVE IT, so the slot is not ready.
	Rig.Presses(ECataclysmAbilitySlot::Heavy);
	Rig.Frame();
	Rig.Releases(ECataclysmAbilitySlot::Heavy);
	if (!TestNotNull(TEXT("set-up: the press placed a gadget. If none, DT_MinionTypes may be older than "
						  "game/Data/MinionTypes.csv: run tools/generate_datatable_assets.py"),
			Rig.System->SkillGadgetIn(ECataclysmAbilitySlot::Heavy)))
	{
		return false;
	}
	TestFalse(TEXT("with its gadget placed and no room for another, the slot is not ready"),
		Rig.System->IsReadyToUse(ECataclysmAbilitySlot::Heavy));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReadyRespectsTheRepeatRefusalTest,
	"Cataclysm.ReadyAndAutoUse.ASkillRefusedAsTheSameSkillTwiceIsNotReady",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmReadyRespectsTheRepeatRefusalTest::RunTest(const FString&)
{
	using namespace CataclysmReadyAndAutoUseTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// "YOU CANNOT USE THE SAME SKILL TWICE IN A ROW" (D1-2, slice 1). The ready test, and so an automatic use and the
	// count of ready skills, must see that refusal. The Heavy has no cooldown. A Heavy still in its use is not ready
	// either (`ASkillInUseBlocks`, a swing's end time against the world's clock), so after the press its use is
	// cancelled and the clock moved ten seconds on; the record of the skill used last is written when the use begins
	// and stays. Then only the refusal can tell the two players apart: the control without the row, and one holding
	// it. A press that used nothing would leave both ready, so the second assertion would fail. The two players are
	// made one after the other in one world, each after the last one's clock move.
	const auto HeavyReadyAfterItsUse = [this, World](bool bHeld, const FVector& Where)
	{
		FReadyPlayer Rig(World, TEXT("Demonic"), TEXT("Whip"));
		if (!TestTrue(TEXT("set-up: a possessed player holding a Demonic Whip"), Rig.IsUsable()))
		{
			return true;
		}
		Rig.Player->SetActorLocation(Where);
		if (bHeld)
		{
			Rig.Holds(UCataclysmAbilitySystemComponent::SameSkillTwiceRefusedStat, 1.0f);
		}
		TestTrue(TEXT("set-up: the Heavy is ready at first"), Rig.System->IsReadyToUse(ECataclysmAbilitySlot::Heavy));
		Rig.Presses(ECataclysmAbilitySlot::Heavy);
		Rig.Frame();
		Rig.Releases(ECataclysmAbilitySlot::Heavy);
		const bool bInUse = Rig.HasUsed(ECataclysmAbilitySlot::Heavy);
		Rig.System->CancelAbilities();
		World->TimeSeconds += 10.0f;
		AddInfo(TEXT("after the cancel: ") + Rig.Describe(ECataclysmAbilitySlot::Heavy));
		AddInfo(FString::Printf(TEXT("%s: the Heavy was %s when its use was ended"),
			bHeld ? TEXT("with the row") : TEXT("control"), bInUse ? TEXT("in use") : TEXT("not in use")));
		return Rig.System->IsReadyToUse(ECataclysmAbilitySlot::Heavy);
	};

	TestTrue(TEXT("control: without the row the Heavy is ready again once its use has ended"),
		HeavyReadyAfterItsUse(false, FVector::ZeroVector));
	TestFalse(TEXT("with the row it is not, though its use has ended"),
		HeavyReadyAfterItsUse(true, FVector(0.0f, 2000.0f, 0.0f)));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
