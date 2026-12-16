// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * A skill holding charges waits a delay between two uses, and a held key keeps casting. The owner, 2026-12-12: "I think
 * I have two charges on my movement skill, and whenever i use it I end up across the entire room. I think it's using
 * both charges back to back with one key press", and then: "it's fine if the player wants to hold down an ability to
 * cast it off cooldown. But there should be some kind of internal delay between presses for things with multiple
 * charges". And a refused press says why once, not on every frame its key is held.
 *
 * A HELD KEY IS DRIVEN AS THE PLAYER CONTROLLER DRIVES ONE: `ACataclysmPlayerController::Input_AbilitySlotPressed` is
 * bound to `ETriggerEvent::Triggered`, which fires every frame the key is down, and passes the slot's tag to
 * `AbilityInputTagPressed`; the controller then calls `ProcessAbilityInput` once a frame. The handler is private to the
 * controller and its refusals (a press on an open screen, a stunned pawn) do not apply to a bare caster, so these tests
 * make the two calls it makes. A release is `AbilityInputTagReleased`, which the controller binds to `Completed` and
 * `Canceled`.
 *
 * THE CASTER IS A BARE ACTOR, as `Cataclysm.ManaWeaverTenPiece.`'s is: an ability system with the vital, combat, class
 * resource and resistance sets, and mana to spare. Its skill is the plain self buff, granted at level 100 and stating
 * NO DURATION, so every use is paid and ends inside its own activation, as Grapple's pull ends in the frame it starts:
 * nothing running holds the next frame back. The world is never ticked, so a cooldown started here runs until a test
 * ends it.
 */
namespace CataclysmChargeDelayTest
{
	/** The world for one test, destroyed when the test ends. */
	struct FPressWorld
	{
		FPressWorld() : World(CataclysmTestWorld::MakeWorldThatHasBegunPlay()) {}
		~FPressWorld()
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}
		UWorld* World = nullptr;
	};

	/** A bare caster holding one skill, whose keys are pressed and released frame by frame. */
	struct FPresser
	{
		FPresser(UWorld* InWorld, ECataclysmAbilitySlot InSlot, int32 ExtraCharges, float BorrowFervour = 0.0f)
			: Slot(InSlot), World(InWorld)
		{
			Actor = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
			check(Actor);

			USphereComponent* Sphere = NewObject<USphereComponent>(Actor);
			Sphere->InitSphereRadius(34.0f);
			Actor->SetRootComponent(Sphere);
			Sphere->RegisterComponent();

			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);

			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 100000.0f);
			Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 1000.0f);
			Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 1000.0f);

			// THE EXTRA USES AND THE FERVOUR A USE ON COOLDOWN BORROWS, AS ROWS WRITE THEM: flat lines with no tags, so
			// they reach this skill whatever its tags. The whole stat line, since `SetStatInputs` replaces it.
			TMap<FName, FCataclysmStatInputs> Stats;
			auto Flat = [&Stats](const TCHAR* Stat, float Value)
			{
				FCataclysmStatModifier Row;
				Row.Bucket = ECataclysmStatBucket::Flat;
				Row.Source = ECataclysmModifierSource::Enchantment;
				Row.Value = Value;
				FCataclysmStatInputs& Line = Stats.FindOrAdd(FName(Stat));
				Line.Base = 0.0f;
				Line.Modifiers.Add(Row);
			};
			if (ExtraCharges > 0)
			{
				Flat(UCataclysmAbilitySystemComponent::SkillChargesBonusStat, static_cast<float>(ExtraCharges));
			}
			if (BorrowFervour > 0.0f)
			{
				Flat(UCataclysmGameplayAbility::MovementOnCooldownFervourCostStat, BorrowFervour);
			}
			AbilitySystem->SetStatInputs(MoveTemp(Stats));

			const FGameplayAbilitySpecHandle Handle = AbilitySystem->GiveAbilityInSlot(
				UCataclysmSelfBuffSkill::StaticClass(), Slot, /*Level=*/100, Actor);
			const FGameplayAbilitySpec* Spec = AbilitySystem->FindAbilitySpecFromHandle(Handle);
			Skill = Spec ? Cast<UCataclysmSelfBuffSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				Skill->SkillName = TEXT("Test Skill");
			}
		}

		~FPresser()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			AbilitySystem->SetNumericAttributeBase(Attribute, Value);
		}

		float Fervour() const
		{
			return AbilitySystem->GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute());
		}

		/** The world's clock moved on by `Seconds`, as the frames between two presses move it. Nothing else runs. */
		void Wait(float Seconds) const
		{
			World->TimeSeconds += Seconds;
		}

		float Mana() const
		{
			return AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute());
		}

		/** The uses the skill holds now, out of its maximum. */
		int32 Charges() const
		{
			return Skill ? AbilitySystem->SkillChargesHeld(Slot, Skill->SkillTags) : -1;
		}

		/** The most uses the skill holds. */
		int32 MostCharges() const
		{
			return Skill ? AbilitySystem->SkillChargesMaximum(Skill->SkillTags) : -1;
		}

		bool OnCooldown() const
		{
			return AbilitySystem->HasMatchingGameplayTag(UCataclysmSkillSlots::CooldownTag(Slot));
		}

		/** `Frames` frames of the key held down: the press recorded and the frame's input processed, each frame. */
		void Hold(int32 Frames) const
		{
			for (int32 Frame = 0; Frame < Frames; ++Frame)
			{
				AbilitySystem->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(Slot));
				AbilitySystem->ProcessAbilityInput();
			}
		}

		/** The key comes up, and a frame runs. */
		void Release() const
		{
			AbilitySystem->AbilityInputTagReleased(CataclysmAbilitySlots::Tag(Slot));
			AbilitySystem->ProcessAbilityInput();
		}

		/** End the slot's cooldown as a reset row ends one: every spent use returned, then the effect removed. */
		void EndCooldown() const
		{
			const FGameplayTagContainer Tags(UCataclysmSkillSlots::CooldownTag(Slot));
			AbilitySystem->RefillSkillCharges(Tags);
			AbilitySystem->RemoveActiveEffectsWithGrantedTags(Tags);
		}

		ECataclysmAbilitySlot Slot;
		UWorld* World = nullptr;
		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
		UCataclysmSelfBuffSkill* Skill = nullptr;
	};

	/** How many frames a "held" key is held for at one moment of the clock: a short tap at 144 frames a second is about three. */
	constexpr int32 HeldFrames = 10;

	/** The delay between two uses of a skill with charges, as the component states it. */
	const float Delay = UCataclysmAbilitySystemComponent::SkillChargeUseDelaySeconds;

	/** A little, against the delay: far more than a float's error at these figures, far less than a frame. */
	constexpr float Margin = 0.01f;
}

// THE OWNER'S CASE. A skill holding three uses in the Movement slot, as Grapple held: a held key spends one use, then
// nothing until the delay has passed, then the next, one delay apart. THE CONTROL is the later uses: the key held on
// was not held back by anything but the delay.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHeldChargesSpacedTest,
	"Cataclysm.ChargeDelay.AHeldKeySpendsChargesOneDelayApartNotOnConsecutiveFrames",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHeldChargesSpacedTest::RunTest(const FString&)
{
	using namespace CataclysmChargeDelayTest;

	FPressWorld Scope;
	if (!TestNotNull(TEXT("set-up: a world"), Scope.World))
	{
		return false;
	}
	const FPresser Mover(Scope.World, ECataclysmAbilitySlot::Movement, /*ExtraCharges=*/2);
	if (!TestNotNull(TEXT("set-up: the Movement skill is granted"), Mover.Skill)
		|| !TestEqual(TEXT("set-up: it holds three uses"), Mover.MostCharges(), 3)
		|| !TestEqual(TEXT("set-up: all three are held"), Mover.Charges(), 3)
		|| !TestTrue(FString::Printf(TEXT("set-up: the delay is above a frame (%.3f s)"), Delay), Delay > 0.05f))
	{
		return false;
	}

	Mover.Hold(HeldFrames);
	TestEqual(TEXT("ten frames of a held key at one moment spend one use, not three"), Mover.Charges(), 2);

	Mover.Wait(Delay - Margin);
	Mover.Hold(HeldFrames);
	TestEqual(TEXT("and the key held on to just short of the delay spends nothing more"), Mover.Charges(), 2);

	Mover.Wait(2.0f * Margin);
	Mover.Hold(HeldFrames);
	TestEqual(TEXT("control: just past the delay, the key held on spends the second use"), Mover.Charges(), 1);

	Mover.Wait(Delay + Margin);
	Mover.Hold(HeldFrames);
	TestEqual(TEXT("control: and one delay later the third"), Mover.Charges(), 0);
	return true;
}

// A FRESH PRESS INSIDE THE DELAY IS REFUSED, AS A HELD KEY'S FRAME IS: the delay is between uses, not between frames of
// one press. THE CONTROL: the same press after the delay is used.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFreshPressInsideDelayTest,
	"Cataclysm.ChargeDelay.AFreshPressInsideTheDelayIsRefusedAndOneAfterItIsUsed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFreshPressInsideDelayTest::RunTest(const FString&)
{
	using namespace CataclysmChargeDelayTest;

	FPressWorld Scope;
	if (!TestNotNull(TEXT("set-up: a world"), Scope.World))
	{
		return false;
	}
	const FPresser Mover(Scope.World, ECataclysmAbilitySlot::Movement, /*ExtraCharges=*/1);
	if (!TestNotNull(TEXT("set-up: the Movement skill is granted"), Mover.Skill)
		|| !TestEqual(TEXT("set-up: it holds two uses"), Mover.Charges(), 2))
	{
		return false;
	}

	Mover.Hold(1);
	Mover.Release();
	TestEqual(TEXT("set-up: a press spends one use"), Mover.Charges(), 1);

	Mover.Wait(Delay * 0.5f);
	Mover.Hold(1);
	TestEqual(TEXT("a fresh press inside the delay is refused"), Mover.Charges(), 1);
	Mover.Release();

	Mover.Wait(Delay * 0.5f + Margin);
	Mover.Hold(1);
	TestEqual(TEXT("control: a fresh press after the delay spends the second use"), Mover.Charges(), 0);
	return true;
}

// A HELD KEY STILL CASTS A SKILL OF ONE CHARGE AGAIN WHEN ITS COOLDOWN ENDS, at once and at the same moment of the clock:
// the delay is for skills with charges, and a skill of one is spaced by its cooldown (issue #1016's choice, which the
// owner kept). THE CONTROL is the cooldown itself: before it is ended, the held key casts nothing.
//
// A HEAVY SKILL UNTIL 2026-12-16, as this test's old name said (`AHeldHeavyStillRecastsWhenItsCooldownEnds`): that day
// Heavy skills lost their cooldowns, and a held Heavy repeats once per its use time instead
// (`Cataclysm.HeavyNoCooldown.AHeldHeavyRepeatsOncePerUseTimeAndNotSooner`). A Special keeps a cooldown of one use.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHeldSpecialRecastsTest,
	"Cataclysm.ChargeDelay.AHeldSpecialStillRecastsWhenItsCooldownEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHeldSpecialRecastsTest::RunTest(const FString&)
{
	using namespace CataclysmChargeDelayTest;

	FPressWorld Scope;
	if (!TestNotNull(TEXT("set-up: a world"), Scope.World))
	{
		return false;
	}
	const FPresser Special(Scope.World, ECataclysmAbilitySlot::Special, /*ExtraCharges=*/0);
	if (!TestNotNull(TEXT("set-up: the Special skill is granted"), Special.Skill)
		|| !TestEqual(TEXT("set-up: it holds one use"), Special.MostCharges(), 1))
	{
		return false;
	}

	const float ManaBefore = Special.Mana();
	Special.Hold(HeldFrames);
	const float OneCost = ManaBefore - Special.Mana();
	if (!TestTrue(FString::Printf(TEXT("set-up: the held key used the skill once (%.2f mana)"), OneCost), OneCost > 0.0f)
		|| !TestTrue(TEXT("set-up: and started its cooldown"), Special.OnCooldown()))
	{
		return false;
	}
	TestEqual(TEXT("control: while the cooldown runs, the held key casts nothing more"), ManaBefore - Special.Mana(),
			  OneCost, 0.01f);

	Special.EndCooldown();
	Special.Hold(1);
	TestEqual(TEXT("the same held key casts again the frame its cooldown has ended"), ManaBefore - Special.Mana(),
			  OneCost * 2.0f, 0.01f);
	TestTrue(TEXT("and starts its cooldown again"), Special.OnCooldown());
	return true;
}

// A USE BORROWED ON FERVOUR WITH NO CHARGE LEFT (the Death trees' borrowed step) WAITS THE DELAY AS A CHARGE DOES, so a
// held key cannot borrow on every frame. A Movement skill of one use and a borrowing cost: the use spends the charge,
// the next frames borrow nothing until the delay has passed, then one use is borrowed. THE CONTROL is that borrowed
// use: it takes the Fervour.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBorrowedUseSpacedTest,
	"Cataclysm.ChargeDelay.AUseBorrowedOnFervourWaitsTheDelay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBorrowedUseSpacedTest::RunTest(const FString&)
{
	using namespace CataclysmChargeDelayTest;

	FPressWorld Scope;
	if (!TestNotNull(TEXT("set-up: a world"), Scope.World))
	{
		return false;
	}
	constexpr float Borrow = 10.0f;
	const FPresser Mover(Scope.World, ECataclysmAbilitySlot::Movement, /*ExtraCharges=*/0, Borrow);
	if (!TestNotNull(TEXT("set-up: the Movement skill is granted"), Mover.Skill))
	{
		return false;
	}

	const float FervourBefore = Mover.Fervour();
	Mover.Hold(HeldFrames);
	TestEqual(TEXT("set-up: the held key spent the one use"), Mover.Charges(), 0);
	const float FervourAfterFirst = Mover.Fervour();
	TestEqual(TEXT("and ten frames of it at one moment borrowed nothing"), FervourAfterFirst, FervourBefore, 0.01f);

	Mover.Wait(Delay + Margin);
	Mover.Hold(HeldFrames);
	TestEqual(TEXT("control: past the delay, the held key borrows one use's Fervour"),
			  FervourAfterFirst - Mover.Fervour(), Borrow, 0.01f);
	return true;
}

// A REFUSED PRESS SAYS WHY ONCE, NOT ON EVERY FRAME ITS KEY IS HELD: the owner's logs of 2026-12-12 held one
// "PRESS REFUSED" line a frame for Grapple and for Bolt Turret. A Special skill cooling down, its key held ten frames:
// one line. (A Heavy skill until 2026-12-16, when Heavy skills lost their cooldowns.) THE CONTROL: a release and a
// second press say why once more.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRefusalSaidOnceTest,
	"Cataclysm.ChargeDelay.ARefusedPressSaysWhyOncePerPress",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRefusalSaidOnceTest::RunTest(const FString&)
{
	using namespace CataclysmChargeDelayTest;

	FPressWorld Scope;
	if (!TestNotNull(TEXT("set-up: a world"), Scope.World))
	{
		return false;
	}
	const FPresser Special(Scope.World, ECataclysmAbilitySlot::Special, /*ExtraCharges=*/0);
	if (!TestNotNull(TEXT("set-up: the Special skill is granted"), Special.Skill))
	{
		return false;
	}

	Special.Hold(1);
	Special.Release();
	if (!TestTrue(TEXT("set-up: a first press used the skill and started its cooldown"), Special.OnCooldown()))
	{
		return false;
	}

	const int32 SaidBefore = Special.AbilitySystem->PressRefusalsSaidCount();
	Special.Hold(HeldFrames);
	TestEqual(TEXT("ten frames of a refused press say why once"),
			  Special.AbilitySystem->PressRefusalsSaidCount() - SaidBefore, 1);

	// A PAUSED FRAME, WHICH THE CONTROLLER MAKES ON EVERY ONE, AND THE KEY STILL DOWN: still the same press.
	Special.AbilitySystem->ClearAbilityInput();
	Special.Hold(HeldFrames);
	TestEqual(TEXT("and the same press held across a paused frame says nothing more"),
			  Special.AbilitySystem->PressRefusalsSaidCount() - SaidBefore, 1);

	Special.Release();
	Special.Hold(HeldFrames);
	TestEqual(TEXT("control: a release and a second refused press say why once more"),
			  Special.AbilitySystem->PressRefusalsSaidCount() - SaidBefore, 2);

	// THE PAWN LET GO WITH THE KEY STILL DOWN, so no release comes; its next refused frame says why again.
	Special.AbilitySystem->ForgetHeldSlotKeys();
	Special.Hold(1);
	TestEqual(TEXT("and after the held keys are forgotten, the next refused frame says why"),
			  Special.AbilitySystem->PressRefusalsSaidCount() - SaidBefore, 3);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
