// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "Tests/CataclysmKeyedPlayer.h"

/**
 * AN AURA GOES ON OR OFF ONLY BY A KEY THAT HAS JUST GONE DOWN, on every key, and so does a buff a row holds as an aura. The
 * owner, 2026-12-24: "you can't toggle the auras on/off. They're permanently on unless you unequip the weapon." The binding
 * presses on every frame a key is held, so the press that ended an aura started it again one frame later; the tests that
 * pressed for one frame could not see it. `UCataclysmSkillTemplate::AnswersOnlyAFreshPress`.
 */
namespace CataclysmAuraKeyTest
{
	using namespace CataclysmKeyedPlayer;

	/** How long a finger stays on a key here. */
	constexpr int32 PressFrames = 5;

	const TCHAR* const RingCell = TEXT("Radius=10; Interval=1");
	const TCHAR* const LeapCell = TEXT("Mode=Leap; Range=9; Radius=3");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuraKeySwitchTest,
	"Cataclysm.AuraKey.AKeyHeldForFiveFramesSwitchesItOnThenOffThenOnAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** An aura on the Aura key and on a mouse button, and a buff held as an aura: three presses, and one held for two seconds. */
bool FCataclysmAuraKeySwitchTest::RunTest(const FString&)
{
	using namespace CataclysmAuraKeyTest;
	struct FCase
	{
		const TCHAR* What;
		ECataclysmAbilitySlot Slot;
		bool bABuff;
	};
	for (const FCase& Each : {FCase{TEXT("an aura on its own key"), ECataclysmAbilitySlot::Aura, false},
							  FCase{TEXT("an aura on the Heavy's key"), ECataclysmAbilitySlot::Heavy, false},
							  FCase{TEXT("a buff held as an aura"), ECataclysmAbilitySlot::Support, true}})
	{
		const FString Of = FString(Each.What) + TEXT(": ");
		const FKeyedPlayer P;
		if (!TestTrue(*(Of + TEXT("set-up: a player with keys: ") + P.Describe()), P.IsUsable()))
		{
			return false;
		}
		UCataclysmSkillTemplate* Skill = nullptr;
		if (Each.bABuff)
		{
			P.Wears(UCataclysmSelfBuffSkill::BuffHeldAsAuraStat, 1.0f);
			Skill = P.Grant<UCataclysmSelfBuffSkill>(Each.Slot, TEXT("Duration=10; Radius=15"));
		}
		else
		{
			Skill = P.Grant<UCataclysmAuraSkill>(Each.Slot, RingCell);
		}
		if (!TestNotNull(*(Of + TEXT("set-up: the skill")), Skill)
			|| !TestTrue(*(Of + TEXT("set-up: its slot has a key")), P.KeyOf(Each.Slot).IsValid()))
		{
			return false;
		}

		P.Down(Each.Slot);
		P.Frames(PressFrames);
		TestTrue(*(Of + TEXT("the first press switches it on")), Skill->IsActive());
		TestEqual(*(Of + TEXT("once")), P.StartsOf(Skill), 1);
		P.Up(Each.Slot);
		P.Frames(PressFrames);
		TestTrue(*(Of + TEXT("letting go changes nothing")), Skill->IsActive());

		P.Down(Each.Slot);
		P.Frames(1);
		TestFalse(*(Of + TEXT("the second press switches it off")), Skill->IsActive());
		P.Frames(PressFrames - 1);
		TestFalse(*(Of + TEXT("AND THE KEY STILL HELD DOES NOT SWITCH IT ON AGAIN")), Skill->IsActive());
		P.Up(Each.Slot);
		P.Frames(PressFrames);
		TestFalse(*(Of + TEXT("nor does letting go")), Skill->IsActive());
		TestEqual(*(Of + TEXT("it was started once so far")), P.StartsOf(Skill), 1);

		P.Down(Each.Slot);
		P.Seconds(2.0f);
		TestTrue(*(Of + TEXT("the third press switches it on, however long it is held")), Skill->IsActive());
		TestEqual(*(Of + TEXT("and starts it once more only")), P.StartsOf(Skill), 2);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuraKeyTimedTest,
	"Cataclysm.AuraKey.OneWithADurationIsCastAgainByAHeldKeyAndRunsItsWholeTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Living Pyre's kind, one second long and with no cooldown here: the key held for two and a half seconds casts it three times. */
bool FCataclysmAuraKeyTimedTest::RunTest(const FString&)
{
	using namespace CataclysmAuraKeyTest;
	const FKeyedPlayer P;
	if (!TestTrue(*(TEXT("set-up: a player with keys: ") + P.Describe()), P.IsUsable()))
	{
		return false;
	}
	UCataclysmAuraSkill* Pyre = P.Grant<UCataclysmAuraSkill>(ECataclysmAbilitySlot::Special, TEXT("Radius=5; Interval=0.5; Duration=1"));
	if (!TestNotNull(TEXT("set-up: the timed aura"), Pyre))
	{
		return false;
	}
	P.Down(ECataclysmAbilitySlot::Special);
	P.Seconds(0.8f);
	TestTrue(TEXT("a held key does not end it before its time"), Pyre->IsActive());
	TestEqual(TEXT("it was cast once"), P.StartsOf(Pyre), 1);
	P.Seconds(1.7f);
	TestEqual(TEXT("and again each time it has run out"), P.StartsOf(Pyre), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuraKeyLeapTest,
	"Cataclysm.AuraKey.APressInTheAirOfALeapSwitchesItOnceAsTheLeapLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The key goes down in the air and stays down long past the landing, or is tapped: the aura that was off is on, or the other way round. */
bool FCataclysmAuraKeyLeapTest::RunTest(const FString&)
{
	using namespace CataclysmAuraKeyTest;
	for (const bool bWasOn : {false, true})
	{
		for (const bool bHeldPastTheLanding : {false, true})
		{
			const FString Of = FString::Printf(TEXT("%s, %s: "), bWasOn ? TEXT("on before") : TEXT("off before"),
											   bHeldPastTheLanding ? TEXT("held") : TEXT("tapped"));
			const FKeyedPlayer P;
			if (!TestTrue(*(Of + TEXT("set-up: a player with keys: ") + P.Describe()), P.IsUsable()))
			{
				return false;
			}
			UCataclysmAuraSkill* Aura = P.Grant<UCataclysmAuraSkill>(ECataclysmAbilitySlot::Aura, RingCell);
			UCataclysmMovementSkill* Leap = P.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement, LeapCell);
			if (!TestTrue(*(Of + TEXT("set-up: an aura and a leap")), Aura && Leap))
			{
				return false;
			}
			// SO THAT ITS HELD KEY MAKES NO SECOND ONE.
			Leap->CooldownOverride = 30.0f;
			if (bWasOn)
			{
				P.Press(ECataclysmAbilitySlot::Aura, PressFrames);
			}
			const int32 StartsBefore = P.StartsOf(Aura);
			TestEqual(*(Of + TEXT("set-up: whether it is on")), Aura->IsActive(), bWasOn);

			P.Press(ECataclysmAbilitySlot::Movement, 1);
			TestTrue(*(Of + TEXT("set-up: the leap is in the air")), Leap->bInTheAir);
			P.Down(ECataclysmAbilitySlot::Aura);
			P.Frames(2);
			if (!bHeldPastTheLanding)
			{
				P.Up(ECataclysmAbilitySlot::Aura);
			}
			P.Frames(1);
			TestTrue(*(Of + TEXT("set-up: it is in the air still")), Leap->bInTheAir);
			TestEqual(*(Of + TEXT("nothing is switched in the air")), Aura->IsActive(), bWasOn);

			P.Seconds(1.0f);
			TestFalse(*(Of + TEXT("set-up: it has landed")), Leap->bInTheAir);
			TestEqual(*(Of + TEXT("AS IT LANDS THE AURA IS SWITCHED, AND ONCE")), Aura->IsActive(), !bWasOn);
			TestEqual(*(Of + TEXT("how often it was started")), P.StartsOf(Aura) - StartsBefore, bWasOn ? 0 : 1);
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
