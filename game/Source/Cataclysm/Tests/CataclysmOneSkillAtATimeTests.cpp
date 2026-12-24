// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmVoidSkillFixture.h"

/**
 * One active skill at a time. The owner, 2026-12-12: "all abilities should be prevented from being used while another
 * ability is in use". The owner's two answers of 2026-12-12: "Movement and aura (Recommended)", so a movement skill and
 * an aura are used at once whatever is in use, and a movement press cuts the swing in use short with any blow still
 * waiting for it; and "Save the latest press (Recommended)", so a press made while another skill is in use is kept and
 * fires when that use ends, the latest replacing any earlier one, and nothing is paid until it fires.
 *
 * A KEY IS DRIVEN AS THE PLAYER CONTROLLER DRIVES ONE: `AbilityInputTagPressed` with the slot's tag, as the controller's
 * binding passes it on, and then the controller's own frame, `PostProcessInput`, which calls `ProcessAbilityInput`. As
 * `Cataclysm.DeadPlayer.` drives one.
 *
 * THE PLAYER HOLDS ONLY THE SKILLS A TEST GRANTS. Possession equips a weapon whose skills fill the slots, and pressing a
 * slot's key presses every skill in it; so the fixture takes every ability away before granting its own. Each skill
 * states a cooldown of 30 s, which the world's clock never reaches here, so a slot's cooldown tag says whether its skill
 * has been used. Attack speed is 2 a second, a whole swing of 0.5 s; a test waits 3 s to be past any swing whatever the
 * mannequin's clip adds.
 *
 * THE CUT CLIP IS NOT CHECKED HERE: `UCataclysmAbilitySystemComponent::CancelTheSwingInUse` stops the attack slot's clip
 * on the player's animation instance, and a test world's player draws no clip to stop.
 */
namespace CataclysmOneSkillAtATimeTest
{
	/** Centimetres in a metre. */
	constexpr float M = 100.0f;

	/** One frame, in seconds, for the controller's frame. */
	constexpr float FrameSeconds = 1.0f / 60.0f;

	/** Long enough to be past any swing here: a whole swing is 0.5 s, and a mannequin clip's wind-up is shorter. */
	constexpr float PastTheSwingSeconds = 3.0f;

	/** A plain strike with no burn and no ground. */
	const TCHAR* const StrikeParams = TEXT("Radius=2; Angle=90");

	/** A channelled spin of 3 seconds, the shape `Cataclysm.Channelling.` uses: a use whose whole run blocks. */
	const TCHAR* const SpinParams = TEXT("Radius=3.5; Angle=360; Duration=3; Interval=0.5; FinalHitPercent=300");

	/** The game's own controller possessing a player character on a player state, holding only what a test grants. */
	struct FOneSkillPlayer
	{
		explicit FOneSkillPlayer(UWorld* InWorld) : World(InWorld)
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
			if (!System)
			{
				return;
			}
			System->ClearAllAbilities();
			// AFTER POSSESSION, which equips a weapon that writes its own attack speed.
			Set(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 2.0f);
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 10.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
		}

		bool IsUsable() const { return Controller && Player && System; }

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}

		/** A skill of class `T` in `Slot`, stamped as `GrantSkill` stamps one, with a cooldown of 30 s and no Fervour cost. */
		template <typename T>
		T* Grant(ECataclysmAbilitySlot Slot, const TCHAR* Params, const TCHAR* Name, const TCHAR* Tags) const
		{
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/100,
																				Player);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			T* Instance = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Instance)
			{
				Instance->SkillName = Name;
				Instance->Params = UCataclysmSkillShapes::ParseParams(Params);
				Instance->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
				Instance->CooldownOverride = 30.0f;
				// AND NO FERVOUR, which the player here holds none of: an Ultimate costs 50 by its slot.
				Instance->FervourCostOverride = 0.0f;
			}
			return Instance;
		}

		/** The key of `Slot` goes down, and the controller's frame runs. */
		void Press(ECataclysmAbilitySlot Slot) const
		{
			System->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(Slot));
			Frame();
		}

		/** The key of `Slot` comes up, and the controller's frame runs. */
		void Release(ECataclysmAbilitySlot Slot) const
		{
			System->AbilityInputTagReleased(CataclysmAbilitySlots::Tag(Slot));
			Frame();
		}

		/** A tap: the key goes down and comes up, a frame each. */
		void Tap(ECataclysmAbilitySlot Slot) const
		{
			Press(Slot);
			Release(Slot);
		}

		/** The controller's frame, which acts on what the keys did. */
		void Frame(bool bPaused = false) const
		{
			Controller->PostProcessInput(FrameSeconds, bPaused);
		}

		/**
		 * The world's clock moved on by `Seconds`. NOTHING TICKS: a timer, such as a blow waiting for its swing or a
		 * spin's end, does not fire. Where one must, a test calls `CataclysmTestWorld::RunClock`, which moves the timers
		 * with the clock.
		 */
		void Wait(float Seconds) const
		{
			World->TimeSeconds += Seconds;
		}

		/** Whether `Slot`'s skill has been used: its cooldown runs. */
		bool HasUsed(ECataclysmAbilitySlot Slot) const
		{
			return System->HasMatchingGameplayTag(UCataclysmSkillSlots::CooldownTag(Slot));
		}

		UWorld* World = nullptr;
		ACataclysmPlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** A creature of the monsters' side that cannot die here and deals nothing. */
	ACataclysmEnemyCharacter* OneSkillEnemy(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(1'000'000.0f);
			Made->SetAttackDamage(0.0f);
		}
		return Made;
	}

	/** The handle of a granted skill. */
	FGameplayAbilitySpecHandle HandleOf(const UGameplayAbility* Skill)
	{
		return Skill ? Skill->GetCurrentAbilitySpecHandle() : FGameplayAbilitySpecHandle();
	}
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneSkillSavedPressTest,
	"Cataclysm.OneSkillAtATime.AnotherSkillsPressDuringASwingIsSavedAndFiresWhenTheSwingEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Heavy strike is tapped, and inside its swing a Special strike is tapped: the Special press is saved and not used.
 * Past the swing, the next frame uses it with no key down. The control: the Heavy press is used at once.
 */
bool FCataclysmOneSkillSavedPressTest::RunTest(const FString&)
{
	using namespace CataclysmOneSkillAtATimeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FOneSkillPlayer P(World);
	if (!TestTrue(TEXT("set-up: a possessed player with an ability system"), P.IsUsable()))
	{
		return false;
	}
	UCataclysmStrikeSkill* Heavy = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, StrikeParams,
																   TEXT("Heavy"), TEXT("Element.Demonic, Type.Melee"));
	UCataclysmStrikeSkill* Special = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Special, StrikeParams,
																	 TEXT("Special"), TEXT("Element.Demonic, Type.Melee"));
	if (!TestNotNull(TEXT("set-up: the Heavy strike"), Heavy) || !TestNotNull(TEXT("set-up: the Special"), Special))
	{
		return false;
	}

	P.Tap(ECataclysmAbilitySlot::Heavy);
	TestTrue(TEXT("control: the Heavy press is used at once"), P.HasUsed(ECataclysmAbilitySlot::Heavy));

	P.Tap(ECataclysmAbilitySlot::Special);
	TestFalse(TEXT("**the Special press inside the Heavy's swing is not used**"),
			  P.HasUsed(ECataclysmAbilitySlot::Special));
	TestTrue(TEXT("**it is saved**"), P.System->SavedPressHandle() == HandleOf(Special));

	P.Wait(PastTheSwingSeconds);
	P.Frame();
	TestTrue(TEXT("**past the swing, the next frame uses it with no key down**"),
			 P.HasUsed(ECataclysmAbilitySlot::Special));
	TestFalse(TEXT("and nothing is saved after it"), P.System->HasASavedPress());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneSkillLatestPressTest,
	"Cataclysm.OneSkillAtATime.OnlyTheLatestPressIsSaved",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Inside a Heavy strike's swing the Special key is tapped and then the Ultimate key: the owner's "Save the latest
 * press". Past the swing the Ultimate is used, and the Special never is.
 */
bool FCataclysmOneSkillLatestPressTest::RunTest(const FString&)
{
	using namespace CataclysmOneSkillAtATimeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FOneSkillPlayer P(World);
	if (!TestTrue(TEXT("set-up: a possessed player with an ability system"), P.IsUsable()))
	{
		return false;
	}
	const TCHAR* Melee = TEXT("Element.Demonic, Type.Melee");
	UCataclysmStrikeSkill* Heavy = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, StrikeParams,
																   TEXT("Heavy"), Melee);
	UCataclysmStrikeSkill* Special = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Special, StrikeParams,
																	 TEXT("Special"), Melee);
	UCataclysmStrikeSkill* Ultimate = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Ultimate, StrikeParams,
																	  TEXT("Ultimate"), Melee);
	if (!TestTrue(TEXT("set-up: three strikes"), Heavy && Special && Ultimate))
	{
		return false;
	}

	P.Tap(ECataclysmAbilitySlot::Heavy);
	TestTrue(TEXT("set-up: the Heavy is used"), P.HasUsed(ECataclysmAbilitySlot::Heavy));
	P.Tap(ECataclysmAbilitySlot::Special);
	TestTrue(TEXT("set-up: the Special press is saved"), P.System->SavedPressHandle() == HandleOf(Special));
	P.Tap(ECataclysmAbilitySlot::Ultimate);
	TestTrue(TEXT("**the Ultimate press replaces it**"), P.System->SavedPressHandle() == HandleOf(Ultimate));

	P.Wait(PastTheSwingSeconds);
	P.Frame();
	TestTrue(TEXT("**past the swing the Ultimate is used**"), P.HasUsed(ECataclysmAbilitySlot::Ultimate));
	P.Frame();
	TestFalse(TEXT("**and the Special never is**"), P.HasUsed(ECataclysmAbilitySlot::Special));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneSkillHeldKeyTest,
	"Cataclysm.OneSkillAtATime.AKeyTappedWhileAnotherIsHeldIsUsedNextAndTheHeldOneAfterIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Special key is held, and inside another skill's swing the Ultimate key is tapped. A held key is pressed again on every frame, and is
 * no new press: the owner's "Save the latest press" gives the next use to the tap (2026-12-23, from the owner's own play). Then the held one
 * is used. THE CONTROL: with no tap the held one is next. That a held key goes on repeating is `Cataclysm.HeavyNoCooldown.`'s.
 */
bool FCataclysmOneSkillHeldKeyTest::RunTest(const FString&)
{
	using namespace CataclysmOneSkillAtATimeTest;
	for (const bool bTapped : {false, true})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FOneSkillPlayer P(World);
		if (!TestTrue(TEXT("set-up: a possessed player with an ability system"), P.IsUsable()))
		{
			return false;
		}
		const TCHAR* Melee = TEXT("Element.Demonic, Type.Melee");
		UCataclysmStrikeSkill* Heavy = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, StrikeParams, TEXT("Heavy"), Melee);
		UCataclysmStrikeSkill* Special = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Special, StrikeParams, TEXT("Special"), Melee);
		UCataclysmStrikeSkill* Ultimate = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Ultimate, StrikeParams, TEXT("Ultimate"), Melee);
		if (!TestTrue(TEXT("set-up: three strikes"), Heavy && Special && Ultimate))
		{
			return false;
		}
		const FString What = bTapped ? TEXT("WITH A TAP: ") : TEXT("held alone: ");
		// THE SPECIAL'S KEY IS DOWN FROM HERE ON, in every frame.
		const auto FrameWithTheHeldKey = [&P]() { P.Press(ECataclysmAbilitySlot::Special); };

		P.Tap(ECataclysmAbilitySlot::Heavy);
		FrameWithTheHeldKey();
		FrameWithTheHeldKey();
		TestTrue(*(What + TEXT("the held key is kept while nothing else waits")), P.System->SavedPressHandle() == HandleOf(Special));
		if (bTapped)
		{
			P.System->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Ultimate));
			FrameWithTheHeldKey();
			P.System->AbilityInputTagReleased(CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Ultimate));
			FrameWithTheHeldKey();
			TestTrue(TEXT("**THE TAP TAKES ITS PLACE AND KEEPS IT**"), P.System->SavedPressHandle() == HandleOf(Ultimate));
		}
		P.Wait(PastTheSwingSeconds);
		FrameWithTheHeldKey();
		TestEqual(*(What + TEXT("whether the tapped one is used next")), P.HasUsed(ECataclysmAbilitySlot::Ultimate), bTapped);
		TestEqual(*(What + TEXT("whether the held one is")), P.HasUsed(ECataclysmAbilitySlot::Special), !bTapped);
		P.Wait(PastTheSwingSeconds);
		FrameWithTheHeldKey();
		TestTrue(*(What + TEXT("**AND THEN THE HELD ONE**")), P.HasUsed(ECataclysmAbilitySlot::Special));
	}
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneSkillMovementCancelsTest,
	"Cataclysm.OneSkillAtATime.AMovementPressGoesAtOnceAndCancelsABlowStillWaiting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Heavy strike whose blow waits 1 s for its swing (a worn row's `blow_delay_seconds`) is tapped. Inside the wait the
 * movement key is tapped: the blink is used at once, and the Heavy strike is cancelled with its blow not landed. The swing
 * is over, so a Special tapped straight after is used at once and not saved. The owner's "Movement and aura".
 */
bool FCataclysmOneSkillMovementCancelsTest::RunTest(const FString&)
{
	using namespace CataclysmOneSkillAtATimeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FOneSkillPlayer P(World);
	if (!TestTrue(TEXT("set-up: a possessed player with an ability system"), P.IsUsable()))
	{
		return false;
	}

	// A SECOND'S WAIT FOR EVERY BLOW, as a worn row writes one: no required tags, so it reaches every skill that asks.
	FCataclysmStatModifier Delay;
	Delay.Bucket = ECataclysmStatBucket::Flat;
	Delay.Source = ECataclysmModifierSource::Enchantment;
	Delay.Value = 1.0f;
	TMap<FName, FCataclysmStatInputs> Stats;
	FCataclysmStatInputs& Line = Stats.FindOrAdd(FName(UCataclysmSkillTemplate::BlowDelaySecondsStat));
	Line.Base = 0.0f;
	Line.Modifiers.Add(Delay);
	P.System->SetStatInputs(MoveTemp(Stats));

	const TCHAR* Melee = TEXT("Element.Demonic, Type.Melee");
	UCataclysmStrikeSkill* Heavy = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, StrikeParams,
																   TEXT("Heavy"), Melee);
	UCataclysmStrikeSkill* Special = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Special, StrikeParams,
																	 TEXT("Special"), Melee);
	UCataclysmMovementSkill* Blink = P.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement,
																	   TEXT("Mode=Blink; Range=6"), TEXT("Blink"),
																	   TEXT("Element.Death, Slot.Movement"));
	if (!TestTrue(TEXT("set-up: two strikes and a blink"), Heavy && Special && Blink))
	{
		return false;
	}

	P.Tap(ECataclysmAbilitySlot::Heavy);
	TestTrue(TEXT("set-up: the Heavy is used"), P.HasUsed(ECataclysmAbilitySlot::Heavy));
	if (!TestTrue(TEXT("set-up: and its blow waits for its swing"), Heavy->IsActive()
				  && Heavy->IsWaitingForTheSwingToConnect()))
	{
		return false;
	}

	P.Tap(ECataclysmAbilitySlot::Movement);
	TestTrue(TEXT("**the blink is used at once**"), P.HasUsed(ECataclysmAbilitySlot::Movement));
	TestFalse(TEXT("**the Heavy strike is cancelled**"), Heavy->IsActive());
	TestFalse(TEXT("**with its blow no longer waiting**"), Heavy->IsWaitingForTheSwingToConnect());

	P.Tap(ECataclysmAbilitySlot::Special);
	TestTrue(TEXT("**the swing is over: a Special tapped straight after is used at once**"),
			 P.HasUsed(ECataclysmAbilitySlot::Special));
	TestFalse(TEXT("and is not saved"), P.System->HasASavedPress());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneSkillAuraTest,
	"Cataclysm.OneSkillAtATime.AnAuraPressGoesAtOnceAndKeepsNothingWaiting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Inside a Heavy strike's swing the aura key is tapped: the aura switches on at once. And an aura's press keeps nothing
 * waiting: after the swing, with the aura on, a Special tapped is used at once.
 */
bool FCataclysmOneSkillAuraTest::RunTest(const FString&)
{
	using namespace CataclysmOneSkillAtATimeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FOneSkillPlayer P(World);
	if (!TestTrue(TEXT("set-up: a possessed player with an ability system"), P.IsUsable()))
	{
		return false;
	}
	const TCHAR* Melee = TEXT("Element.Demonic, Type.Melee");
	UCataclysmStrikeSkill* Heavy = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, StrikeParams,
																   TEXT("Heavy"), Melee);
	UCataclysmStrikeSkill* Special = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Special, StrikeParams,
																	 TEXT("Special"), Melee);
	UCataclysmAuraSkill* Aura = P.Grant<UCataclysmAuraSkill>(ECataclysmAbilitySlot::Aura, TEXT("Radius=6"),
															  TEXT("Aura"), TEXT("Element.Demonic, Type.AOE.Aura"));
	if (!TestTrue(TEXT("set-up: two strikes and an aura"), Heavy && Special && Aura))
	{
		return false;
	}

	P.Tap(ECataclysmAbilitySlot::Heavy);
	TestTrue(TEXT("set-up: the Heavy is used"), P.HasUsed(ECataclysmAbilitySlot::Heavy));
	P.Tap(ECataclysmAbilitySlot::Aura);
	TestTrue(TEXT("**the aura switches on inside the Heavy's swing**"), Aura->IsActive());
	TestFalse(TEXT("and is not saved"), P.System->HasASavedPress());

	P.Wait(PastTheSwingSeconds);
	P.Tap(ECataclysmAbilitySlot::Special);
	TestTrue(TEXT("**with the aura on, a Special tapped after the swing is used at once**"),
			 P.HasUsed(ECataclysmAbilitySlot::Special));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneSkillChannelTest,
	"Cataclysm.OneSkillAtATime.AChannelKeepsOthersWaitingForItsWholeRunAndAMovementPressDoesNotEndIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A channelled spin of 3 s is pressed and its key held. 1 s on, past its swing, a Special tap is saved, because the
 * spin's whole run keeps others waiting. A movement tap is used, and the spin goes on running with the Special still
 * saved (the coordinating session, J1: a movement press cuts a swing short and nothing that lasts). When the spin has
 * ended by its own timer, the next frame uses the Special.
 */
bool FCataclysmOneSkillChannelTest::RunTest(const FString&)
{
	using namespace CataclysmOneSkillAtATimeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FOneSkillPlayer P(World);
	if (!TestTrue(TEXT("set-up: a possessed player with an ability system"), P.IsUsable()))
	{
		return false;
	}
	UCataclysmStrikeSkill* Spin = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, SpinParams, TEXT("Spin"),
																  TEXT("Element.Demonic, Type.Melee, Type.Channel"));
	UCataclysmStrikeSkill* Special = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Special, StrikeParams,
																	 TEXT("Special"), TEXT("Element.Demonic, Type.Melee"));
	UCataclysmMovementSkill* Blink = P.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement,
																	   TEXT("Mode=Blink; Range=6"), TEXT("Blink"),
																	   TEXT("Element.Death, Slot.Movement"));
	if (!TestTrue(TEXT("set-up: a spin, a strike and a blink"), Spin && Special && Blink))
	{
		return false;
	}

	P.Press(ECataclysmAbilitySlot::Heavy);
	if (!TestTrue(TEXT("set-up: the spin runs"), Spin->IsActive()))
	{
		return false;
	}
	// THE CLOCK AND THE TIMERS TOGETHER, so the spin's own end at 3 s is reached below.
	CataclysmTestWorld::RunClock(World, 1.0f);
	P.Tap(ECataclysmAbilitySlot::Special);
	TestFalse(TEXT("**1 s on, past its swing, the running spin keeps the Special waiting**"),
			  P.HasUsed(ECataclysmAbilitySlot::Special));
	TestTrue(TEXT("**and the Special is saved**"), P.System->SavedPressHandle() == HandleOf(Special));

	P.Tap(ECataclysmAbilitySlot::Movement);
	TestTrue(TEXT("**the blink is used at once**"), P.HasUsed(ECataclysmAbilitySlot::Movement));
	TestTrue(TEXT("**and the spin goes on running**"), Spin->IsActive());
	TestTrue(TEXT("**with the Special still saved**"), P.System->SavedPressHandle() == HandleOf(Special));

	CataclysmTestWorld::RunClock(World, 2.5f);
	TestFalse(TEXT("set-up: 3.5 s on, the spin has ended by its own timer"), Spin->IsActive());
	P.Frame();
	TestTrue(TEXT("**the next frame uses the saved Special**"), P.HasUsed(ECataclysmAbilitySlot::Special));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneSkillSavedTapTest,
	"Cataclysm.OneSkillAtATime.ATapThatWaitedIsToldItsKeyIsUpAsItStarts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * SHARD RAIN WITH THE ROW THAT GATHERS ITS SHARDS WHILE THE KEY IS HELD, pressed while a spin is in use. TAPPED, the press is saved
 * and the key comes up before the spin is over: as the spin ends the skill starts, looses one shard and is over (corrected
 * 2026-12-23; no release came for it, and it held its shard for ever). THE CONTROL: with the key still down it gathers and looses
 * nothing. Broken off then, it has nothing gathered left for a later use.
 */
bool FCataclysmOneSkillSavedTapTest::RunTest(const FString&)
{
	using namespace CataclysmOneSkillAtATimeTest;
	for (const bool bTapped : {true, false})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FOneSkillPlayer P(World);
		if (!TestTrue(TEXT("set-up: a possessed player with an ability system"), P.IsUsable()))
		{
			return false;
		}
		UCataclysmStrikeSkill* Spin = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, SpinParams, TEXT("Spin"),
																	  TEXT("Element.Demonic, Type.Melee, Type.Channel"));
		UCataclysmProjectileSkill* Rain =
			P.Grant<UCataclysmProjectileSkill>(ECataclysmAbilitySlot::Special, TEXT(""), TEXT("Shard Rain"), TEXT(""));
		FCataclysmWeaponSkill Row;
		if (!TestTrue(TEXT("set-up: both skills"), Spin && Rain)
			|| !TestTrue(TEXT("set-up: Shard Rain's row"), UCataclysmWeaponSkills::SkillOfRow(
				UCataclysmWeaponSkills::LoadGeneratedTable(), FName(TEXT("Void_Staff_Special")), Row)))
		{
			return false;
		}
		UCataclysmWeaponSkills::StampOnto(*Rain, Row);
		// NO CLIPS, so that a shard is loosed in the frame its use starts.
		if (P.Player->GetMesh())
		{
			P.Player->GetMesh()->SetAnimInstanceClass(nullptr);
		}
		TestEqual(TEXT("set-up: the enchantment gives its line"), CataclysmVoidLastSkillsTest::WearVoidRowOn(*P.System,
			TEXT("Positive_Hold_Shard_Rain_and_its_shards_gather_around_you")), 1);

		const auto InTheAir = [World, &P]
		{
			int32 Count = 0;
			for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
			{
				Count += It->GetOwner() == P.Player && !It->IsActorBeingDestroyed() ? 1 : 0;
			}
			return Count;
		};
		P.Press(ECataclysmAbilitySlot::Heavy);
		TestTrue(TEXT("set-up: the spin is in use"), Spin->IsActive());
		P.Press(ECataclysmAbilitySlot::Special);
		if (bTapped)
		{
			P.Release(ECataclysmAbilitySlot::Special);
		}
		TestTrue(TEXT("set-up: the press waits"), P.System->SavedPressHandle() == HandleOf(Rain) && !Rain->IsActive());
		// PAST THE SPIN'S OWN SWING, whose time blocks as any swing's does. No timer runs here, so the spin itself goes on.
		P.Wait(PastTheSwingSeconds);
		P.System->CancelAbilityHandle(HandleOf(Spin));
		P.Frame();
		TestTrue(TEXT("the spin over, it is used"), P.HasUsed(ECataclysmAbilitySlot::Special));
		TestEqual(TEXT("**a tap has loosed one shard, a key still down none**"), InTheAir(), bTapped ? 1 : 0);
		TestEqual(TEXT("**and a tap's use is over**"), Rain->IsActive(), !bTapped);
		if (!bTapped)
		{
			TestEqual(TEXT("control: one is gathered"), Rain->ThrowsGathered, 1);
			P.System->CancelAbilityHandle(HandleOf(Rain));
		}
		TestTrue(TEXT("and nothing gathered is left"), Rain->ThrowsGathered == 0 && !Rain->bGathering);
	}
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneSkillBasicAttackTest,
	"Cataclysm.OneSkillAtATime.TheBasicAttackWaitsForAnotherSkillAndForASavedPress",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The basic attack is asked to swing at a creature 1 m away, through the controller's press path
 * (`TrySwingAtForTest`). Inside a Heavy strike's swing it does not swing. A Special tapped inside that swing is saved;
 * past the swing, with the Special still saved, the basic attack still does not swing, so the saved press goes first
 * (the coordinating session, J4). The next frame uses the Special, and past the Special's swing the basic attack swings.
 */
bool FCataclysmOneSkillBasicAttackTest::RunTest(const FString&)
{
	using namespace CataclysmOneSkillAtATimeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FOneSkillPlayer P(World);
	if (!TestTrue(TEXT("set-up: a possessed player with an ability system"), P.IsUsable()))
	{
		return false;
	}
	const TCHAR* Melee = TEXT("Element.Demonic, Type.Melee");
	UCataclysmStrikeSkill* Basic = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::BasicAttack, StrikeParams,
																   TEXT("Basic"), Melee);
	UCataclysmStrikeSkill* Heavy = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, StrikeParams,
																   TEXT("Heavy"), Melee);
	UCataclysmStrikeSkill* Special = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Special, StrikeParams,
																	 TEXT("Special"), Melee);
	ACataclysmEnemyCharacter* Enemy = OneSkillEnemy(World, FVector(1.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: three strikes and a creature"), Basic && Heavy && Special && Enemy))
	{
		return false;
	}
	if (Basic)
	{
		Basic->CooldownOverride = 0.0f;
	}

	P.Tap(ECataclysmAbilitySlot::Heavy);
	TestTrue(TEXT("set-up: the Heavy is used"), P.HasUsed(ECataclysmAbilitySlot::Heavy));
	TestFalse(TEXT("**inside the Heavy's swing the basic attack does not swing**"),
			  P.Controller->TrySwingAtForTest(Enemy));

	P.Tap(ECataclysmAbilitySlot::Special);
	TestTrue(TEXT("set-up: the Special press is saved"), P.System->SavedPressHandle() == HandleOf(Special));
	P.Wait(PastTheSwingSeconds);
	TestFalse(TEXT("**past the swing, with a press saved, the basic attack still does not swing**"),
			  P.Controller->TrySwingAtForTest(Enemy));

	P.Frame();
	TestTrue(TEXT("the next frame uses the saved Special"), P.HasUsed(ECataclysmAbilitySlot::Special));
	P.Wait(PastTheSwingSeconds);
	TestTrue(TEXT("**past the Special's swing the basic attack swings**"), P.Controller->TrySwingAtForTest(Enemy));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneSkillPauseAndDeathTest,
	"Cataclysm.OneSkillAtATime.APauseKeepsTheSavedPressAndADeathForgetsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Special press saved inside a Heavy strike's swing outlasts a paused frame: the coordinating session's J2. Then
 * `ClearWhatDeathEnds`, which a death calls, forgets it, and past the swing nothing is used.
 */
bool FCataclysmOneSkillPauseAndDeathTest::RunTest(const FString&)
{
	using namespace CataclysmOneSkillAtATimeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FOneSkillPlayer P(World);
	if (!TestTrue(TEXT("set-up: a possessed player with an ability system"), P.IsUsable()))
	{
		return false;
	}
	const TCHAR* Melee = TEXT("Element.Demonic, Type.Melee");
	UCataclysmStrikeSkill* Heavy = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, StrikeParams,
																   TEXT("Heavy"), Melee);
	UCataclysmStrikeSkill* Special = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Special, StrikeParams,
																	 TEXT("Special"), Melee);
	if (!TestTrue(TEXT("set-up: two strikes"), Heavy && Special))
	{
		return false;
	}

	P.Tap(ECataclysmAbilitySlot::Heavy);
	P.Tap(ECataclysmAbilitySlot::Special);
	TestTrue(TEXT("set-up: the Special press is saved"), P.System->SavedPressHandle() == HandleOf(Special));

	P.Frame(/*bPaused=*/true);
	TestTrue(TEXT("**a paused frame keeps it**"), P.System->SavedPressHandle() == HandleOf(Special));

	P.System->ClearWhatDeathEnds();
	TestFalse(TEXT("**what a death ends forgets it**"), P.System->HasASavedPress());
	P.Wait(PastTheSwingSeconds);
	P.Frame();
	TestFalse(TEXT("**and past the swing it is not used**"), P.HasUsed(ECataclysmAbilitySlot::Special));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneSkillUnpossessTest,
	"Cataclysm.OneSkillAtATime.LettingGoOfThePawnForgetsTheSavedPress",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A Special press saved inside a Heavy strike's swing is forgotten when the controller lets go of the pawn. */
bool FCataclysmOneSkillUnpossessTest::RunTest(const FString&)
{
	using namespace CataclysmOneSkillAtATimeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FOneSkillPlayer P(World);
	if (!TestTrue(TEXT("set-up: a possessed player with an ability system"), P.IsUsable()))
	{
		return false;
	}
	const TCHAR* Melee = TEXT("Element.Demonic, Type.Melee");
	UCataclysmStrikeSkill* Heavy = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, StrikeParams,
																   TEXT("Heavy"), Melee);
	UCataclysmStrikeSkill* Special = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Special, StrikeParams,
																	 TEXT("Special"), Melee);
	if (!TestTrue(TEXT("set-up: two strikes"), Heavy && Special))
	{
		return false;
	}

	P.Tap(ECataclysmAbilitySlot::Heavy);
	P.Tap(ECataclysmAbilitySlot::Special);
	TestTrue(TEXT("set-up: the Special press is saved"), P.System->SavedPressHandle() == HandleOf(Special));

	P.Controller->UnPossess();
	TestFalse(TEXT("**letting go of the pawn forgets it**"), P.System->HasASavedPress());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneSkillOwnPressTest,
	"Cataclysm.OneSkillAtATime.ASkillIsNeverKeptWaitingByItsOwnSwing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Heavy key pressed again inside the Heavy strike's own swing is not saved: a skill's own recast is its cooldown's
 * business, and here the cooldown refuses it.
 */
bool FCataclysmOneSkillOwnPressTest::RunTest(const FString&)
{
	using namespace CataclysmOneSkillAtATimeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FOneSkillPlayer P(World);
	if (!TestTrue(TEXT("set-up: a possessed player with an ability system"), P.IsUsable()))
	{
		return false;
	}
	UCataclysmStrikeSkill* Heavy = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, StrikeParams,
																   TEXT("Heavy"), TEXT("Element.Demonic, Type.Melee"));
	if (!TestNotNull(TEXT("set-up: the Heavy strike"), Heavy))
	{
		return false;
	}

	P.Tap(ECataclysmAbilitySlot::Heavy);
	TestTrue(TEXT("set-up: the Heavy is used"), P.HasUsed(ECataclysmAbilitySlot::Heavy));
	P.Tap(ECataclysmAbilitySlot::Heavy);
	TestFalse(TEXT("**its own second press is not saved**"), P.System->HasASavedPress());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneSkillCreatureTest,
	"Cataclysm.OneSkillAtATime.AnAbilitySystemThatIsNotAPlayersKeepsNothingWaiting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The boundary: a bare actor's ability system, owned by no player state, as a creature's is. A Heavy strike and then
 * a Special strike pressed in the same instant are both used, and nothing is saved. The rule is the player's.
 */
bool FCataclysmOneSkillCreatureTest::RunTest(const FString&)
{
	using namespace CataclysmOneSkillAtATimeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	AActor* Actor = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: an actor"), Actor))
	{
		return false;
	}
	USphereComponent* Sphere = NewObject<USphereComponent>(Actor);
	Sphere->InitSphereRadius(34.0f);
	Actor->SetRootComponent(Sphere);
	Sphere->RegisterComponent();
	UCataclysmAbilitySystemComponent* System = NewObject<UCataclysmAbilitySystemComponent>(Actor);
	System->RegisterComponent();
	System->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
	System->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
	System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
	System->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
	System->InitAbilityActorInfo(Actor, Actor);
	System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 2.0f);
	System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
	System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
	System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
	System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);

	auto Grant = [System, Actor](ECataclysmAbilitySlot Slot, const TCHAR* Name)
	{
		const FGameplayAbilitySpecHandle Handle =
			System->GiveAbilityInSlot(UCataclysmStrikeSkill::StaticClass(), Slot, /*Level=*/100, Actor);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmStrikeSkill* Instance = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Instance)
		{
			Instance->SkillName = Name;
			Instance->Params = UCataclysmSkillShapes::ParseParams(StrikeParams);
			Instance->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Element.Demonic, Type.Melee"));
			Instance->CooldownOverride = 30.0f;
		}
		return Instance;
	};
	UCataclysmStrikeSkill* Heavy = Grant(ECataclysmAbilitySlot::Heavy, TEXT("Heavy"));
	UCataclysmStrikeSkill* Special = Grant(ECataclysmAbilitySlot::Special, TEXT("Special"));
	if (!TestTrue(TEXT("set-up: two strikes"), Heavy && Special))
	{
		return false;
	}

	System->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Heavy));
	System->ProcessAbilityInput();
	System->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Special));
	System->ProcessAbilityInput();
	TestTrue(TEXT("control: the Heavy is used"),
			 System->HasMatchingGameplayTag(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Heavy)));
	TestTrue(TEXT("**the Special pressed in the same instant is used too**"),
			 System->HasMatchingGameplayTag(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Special)));
	TestFalse(TEXT("**and nothing is saved**"), System->HasASavedPress());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneSkillSavedPressChargeDelayTest,
	"Cataclysm.OneSkillAtATime.ASavedPressStaysSavedUntilItsOwnChargeDelayIsOver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A saved press of a skill holding charges waits for the delay between two of its uses (0.8 s,
 * `UCataclysmAbilitySystemComponent::SkillChargeUseDelaySeconds`) as well as for the use in progress: tried inside the
 * delay it would be refused and lost.
 *
 * At 0 s a Heavy strike holding two charges is tapped: one charge is spent and its delay runs to 0.8 s. At about
 * 0.6 s (the clock and the timers move together in steps of 0.05 s, so 0.6 or 0.65 s), past the Heavy's swing, a
 * Special strike is tapped and used. 0.02 s later the Heavy is tapped again: saved, the Special's swing is in use.
 * 0.02 s after that a blink is tapped, which ends the Special's swing, so nothing keeps the Heavy waiting but its own
 * delay: it stays saved with its charge unspent. 0.26 s later, past 0.8 s, the next frame uses it.
 */
bool FCataclysmOneSkillSavedPressChargeDelayTest::RunTest(const FString&)
{
	using namespace CataclysmOneSkillAtATimeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FOneSkillPlayer P(World);
	if (!TestTrue(TEXT("set-up: a possessed player with an ability system"), P.IsUsable()))
	{
		return false;
	}

	// ONE EXTRA USE FOR EVERY SKILL, as a row writes one: a flat line with no tags.
	FCataclysmStatModifier Extra;
	Extra.Bucket = ECataclysmStatBucket::Flat;
	Extra.Source = ECataclysmModifierSource::Enchantment;
	Extra.Value = 1.0f;
	TMap<FName, FCataclysmStatInputs> Stats;
	FCataclysmStatInputs& Line = Stats.FindOrAdd(FName(UCataclysmAbilitySystemComponent::SkillChargesBonusStat));
	Line.Base = 0.0f;
	Line.Modifiers.Add(Extra);
	P.System->SetStatInputs(MoveTemp(Stats));

	const TCHAR* Melee = TEXT("Element.Demonic, Type.Melee");
	UCataclysmStrikeSkill* Heavy = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, StrikeParams,
																   TEXT("Heavy"), Melee);
	UCataclysmStrikeSkill* Special = P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Special, StrikeParams,
																	 TEXT("Special"), Melee);
	UCataclysmMovementSkill* Blink = P.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement,
																	   TEXT("Mode=Blink; Range=6"), TEXT("Blink"),
																	   TEXT("Element.Death, Slot.Movement"));
	if (!TestTrue(TEXT("set-up: two strikes and a blink"), Heavy && Special && Blink))
	{
		return false;
	}
	// A USE OF ONE SWING, as every skill's was when this test was written. A Heavy's use takes its slot's 1.5 swings
	// since 2026-12-16 unless it states its own, which would keep it in use past the 0.6 s read below.
	Heavy->UseTimeOverride = 1.0f;
	auto HeavyCharges = [&P, Heavy]()
	{
		return P.System->SkillChargesHeld(ECataclysmAbilitySlot::Heavy, Heavy->SkillTags);
	};
	if (!TestEqual(TEXT("set-up: the Heavy holds two charges"), HeavyCharges(), 2))
	{
		return false;
	}

	P.Tap(ECataclysmAbilitySlot::Heavy);
	TestEqual(TEXT("set-up: at 0 s the Heavy spends one charge"), HeavyCharges(), 1);
	// THE CLOCK AND THE TIMERS TOGETHER, so the Heavy's blow lands and its use ends: a second press of a running
	// ability is passed to it and never tried (`ProcessAbilityInput`).
	CataclysmTestWorld::RunClock(World, 0.6f);
	if (!TestFalse(TEXT("set-up: the Heavy's use has ended"), Heavy->IsActive()))
	{
		return false;
	}
	P.Tap(ECataclysmAbilitySlot::Special);
	if (!TestTrue(TEXT("set-up: at about 0.6 s, past the Heavy's swing, the Special is used"),
				  P.HasUsed(ECataclysmAbilitySlot::Special)))
	{
		return false;
	}
	P.Wait(0.02f);
	P.Tap(ECataclysmAbilitySlot::Heavy);
	TestTrue(TEXT("set-up: 0.02 s later the Heavy press is saved"), P.System->SavedPressHandle() == HandleOf(Heavy));
	P.Wait(0.02f);
	P.Tap(ECataclysmAbilitySlot::Movement);
	TestTrue(TEXT("set-up: 0.02 s later the blink is used, ending the Special's swing"),
			 P.HasUsed(ECataclysmAbilitySlot::Movement));
	TestTrue(TEXT("**inside its own charge delay the Heavy stays saved**"),
			 P.System->SavedPressHandle() == HandleOf(Heavy));
	TestEqual(TEXT("**with its charge unspent**"), HeavyCharges(), 1);

	P.Wait(0.26f);
	P.Frame();
	TestEqual(TEXT("**0.26 s later, past the delay, the next frame uses it**"), HeavyCharges(), 0);
	TestFalse(TEXT("and nothing is saved after it"), P.System->HasASavedPress());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneSkillFollowersTest,
	"Cataclysm.OneSkillAtATime.WhatFollowsAUseStartsOneAfterAnotherOnceItsBlowHasLandedAndAGivenUpBlowTakesItAlong",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Ruled 2026-12-23, "a skill that goes off twice is seen twice". A Heavy strike whose blow waits 1 s (a worn row's
 * `blow_delay_seconds`) is tapped and two repeats of it are asked for. Neither starts before the blow has landed; the first
 * starts then and waits for its own blow a quarter of the first one's time (half, shared by two); the second starts when the
 * first has landed. A blink pressed during a second Heavy's wait takes a repeat along that waits behind it, and the swing
 * breaks off; so does a hit that ends the use (point 6 of the same note).
 */
bool FCataclysmOneSkillFollowersTest::RunTest(const FString&)
{
	using namespace CataclysmOneSkillAtATimeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FOneSkillPlayer P(World);
	if (!TestTrue(TEXT("set-up: a possessed player with an ability system"), P.IsUsable()))
	{
		return false;
	}
	FCataclysmStatModifier Delay;
	Delay.Bucket = ECataclysmStatBucket::Flat;
	Delay.Source = ECataclysmModifierSource::Enchantment;
	Delay.Value = 1.0f;
	TMap<FName, FCataclysmStatInputs> Stats;
	FCataclysmStatInputs& Line = Stats.FindOrAdd(FName(UCataclysmSkillTemplate::BlowDelaySecondsStat));
	Line.Base = 0.0f;
	Line.Modifiers.Add(Delay);
	P.System->SetStatInputs(MoveTemp(Stats));

	const TCHAR* Melee = TEXT("Element.Demonic, Type.Melee");
	UCataclysmStrikeSkill* Heavy =
		P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, StrikeParams, TEXT("Heavy"), Melee);
	UCataclysmStrikeSkill* Special =
		P.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Special, StrikeParams, TEXT("Special"), Melee);
	UCataclysmMovementSkill* Blink = P.Grant<UCataclysmMovementSkill>(
		ECataclysmAbilitySlot::Movement, TEXT("Mode=Blink; Range=6"), TEXT("Blink"), TEXT("Element.Death, Slot.Movement"));
	if (!TestTrue(TEXT("set-up: two strikes and a blink"), Heavy && Special && Blink))
	{
		return false;
	}

	FString Order;
	const auto Follow = [&P, &Order, Melee](const TCHAR* Letter)
	{
		UCataclysmAbilitySystemComponent::FFollowsTheUse Next;
		Next.Skill.Name = TEXT("Heavy");
		Next.Skill.Shape = ECataclysmSkillShape::Strike;
		Next.Skill.Slot = ECataclysmAbilitySlot::Heavy;
		Next.Skill.Params = UCataclysmSkillShapes::ParseParams(StrikeParams);
		Next.Skill.Tags = UCataclysmSkillShapes::TagsFromCell(Melee);
		Next.Aim = P.Player->GetActorLocation() + FVector(200.0f, 0.0f, 0.0f);
		Next.Then = [&Order, Letter](bool bStarted) { Order += bStarted ? Letter : TEXT("-"); };
		return P.System->CastAfterTheUse(MoveTemp(Next));
	};
	const auto RepeatWaiting = [&P, &Delay]() -> float
	{
		for (const FGameplayAbilitySpec& Spec : P.System->GetActivatableAbilities())
		{
			const UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
			if (Skill && Skill->bFreeRepeat && Skill->IsWaitingForTheSwingToConnect())
			{
				// THE BODY'S SWING AND THE ROW'S SECOND, of which a repeat waits its share.
				return P.Player->SecondsUntilTheSwingConnects() + Delay.Value * Skill->FreeRepeatTimeShare;
			}
		}
		return 0.0f;
	};

	P.Tap(ECataclysmAbilitySlot::Heavy);
	if (!TestTrue(TEXT("set-up: the Heavy's blow waits for its swing"), Heavy->IsWaitingForTheSwingToConnect()))
	{
		return false;
	}
	TestTrue(TEXT("the first repeat is taken"), Follow(TEXT("a")));
	TestTrue(TEXT("and the second"), Follow(TEXT("b")));
	const float WholeWait = P.Player->SecondsUntilTheSwingConnects() + Delay.Value;
	CataclysmTestWorld::RunClock(World, WholeWait - 0.2f);
	TestEqual(TEXT("**before the blow has landed neither has started**"), Order, FString());
	TestEqual(TEXT("and both wait"), P.System->WhatFollowsTheUseCount(), 2);

	CataclysmTestWorld::RunClock(World, 0.3f);
	TestFalse(TEXT("control: the Heavy's blow has landed"), Heavy->IsWaitingForTheSwingToConnect());
	TestEqual(TEXT("**then the first starts, and the second waits for it**"), Order, FString(TEXT("a")));
	const float RepeatsWait = RepeatWaiting();
	TestTrue(FString::Printf(TEXT("**its own blow waits, and no longer than half the time (%.3f of %.3f s)**"), RepeatsWait,
							 WholeWait),
			 RepeatsWait > 0.0f && RepeatsWait <= 0.5f * WholeWait);

	CataclysmTestWorld::RunClock(World, RepeatsWait + 0.1f);
	TestEqual(TEXT("**the second starts when the first has landed**"), Order, FString(TEXT("ab")));
	TestEqual(TEXT("and nothing waits any more"), P.System->WhatFollowsTheUseCount(), 0);
	CataclysmTestWorld::RunClock(World, PastTheSwingSeconds);

	// A BLOW GIVEN UP.
	Order.Reset();
	const int32 BrokenOff = P.Player->SwingsBrokenOff;
	P.Tap(ECataclysmAbilitySlot::Special);
	if (!TestTrue(TEXT("set-up: the Special's blow waits for its swing"), Special->IsWaitingForTheSwingToConnect()))
	{
		return false;
	}
	Follow(TEXT("c"));
	P.Tap(ECataclysmAbilitySlot::Movement);
	TestFalse(TEXT("control: the blink ends the Special"), Special->IsActive());
	TestEqual(TEXT("**what waited behind its blow is let go**"), Order, FString(TEXT("-")));
	TestTrue(TEXT("**and the swing breaks off**"), P.Player->SwingsBrokenOff > BrokenOff);

	// AND A HIT THAT ENDS THE USE, which cancels the skill itself and nothing else.
	CataclysmTestWorld::RunClock(World, PastTheSwingSeconds);
	Heavy->CooldownOverride = 0.0f;
	P.System->RemoveActiveEffectsWithGrantedTags(
		FGameplayTagContainer(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Heavy)));
	P.Tap(ECataclysmAbilitySlot::Heavy);
	if (!TestTrue(TEXT("set-up: the Heavy's blow waits again"), Heavy->IsWaitingForTheSwingToConnect()))
	{
		return false;
	}
	const int32 BeforeTheHit = P.Player->SwingsBrokenOff;
	P.System->CancelAbilityHandle(Heavy->GetCurrentAbilitySpecHandle());
	TestEqual(TEXT("**a use a hit ends breaks its swing off as well**"), P.Player->SwingsBrokenOff, BeforeTheHit + 1);

	// AND A SKILL TAKEN AWAY DURING ITS SWING, as a change of weapon does: its blow never lands (issue #3215).
	CataclysmTestWorld::RunClock(World, PastTheSwingSeconds);
	Order.Reset();
	P.System->RemoveActiveEffectsWithGrantedTags(
		FGameplayTagContainer(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Heavy)));
	P.Tap(ECataclysmAbilitySlot::Heavy);
	if (!TestTrue(TEXT("set-up: the Heavy's blow waits a third time"), Heavy->IsWaitingForTheSwingToConnect()))
	{
		return false;
	}
	Follow(TEXT("d"));
	P.System->ClearAbility(Heavy->GetCurrentAbilitySpecHandle());
	CataclysmTestWorld::RunClock(World, PastTheSwingSeconds);
	TestEqual(TEXT("**what waited behind the skill that was taken away is let go**"), Order, FString(TEXT("-")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
