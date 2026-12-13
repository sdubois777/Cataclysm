// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * One press of a skill key uses its skill at most once. The owner, 2026-12-12: "I think I have two charges on my
 * movement skill, and whenever i use it I end up across the entire room. I think it's using both charges back to back
 * with one key press." Ruled by the coordinating session the same day.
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
namespace CataclysmOnePressOneUseTest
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
		FPresser(UWorld* World, ECataclysmAbilitySlot InSlot, int32 ExtraCharges)
			: Slot(InSlot)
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

			// THE EXTRA USES, AS A ROW WRITES THEM: a flat line on the skill-charges stat with no tags, so it reaches
			// this skill whatever its tags. The whole stat line, since `SetStatInputs` replaces it.
			if (ExtraCharges > 0)
			{
				TMap<FName, FCataclysmStatInputs> Stats;
				FCataclysmStatModifier Row;
				Row.Bucket = ECataclysmStatBucket::Flat;
				Row.Source = ECataclysmModifierSource::Enchantment;
				Row.Value = static_cast<float>(ExtraCharges);
				FCataclysmStatInputs& Line =
					Stats.FindOrAdd(FName(UCataclysmAbilitySystemComponent::SkillChargesBonusStat));
				Line.Base = 0.0f;
				Line.Modifiers.Add(Row);
				AbilitySystem->SetStatInputs(MoveTemp(Stats));
			}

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
		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
		UCataclysmSelfBuffSkill* Skill = nullptr;
	};

	/** How many frames a "held" key is held for: a short tap at 144 frames a second is about three. */
	constexpr int32 HeldFrames = 10;
}

// THE OWNER'S CASE. A skill holding two uses in the Movement slot: ten frames of one held key spend one use and pay one
// cost, and a second press after a release spends the second. THE CONTROL is the second press, which shows the skill
// could still be used and that the first press was held back by nothing but being one press.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOnePressOneChargeTest,
	"Cataclysm.OnePressOneUse.AHeldKeySpendsOneChargeAndASecondPressSpendsTheNext",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmOnePressOneChargeTest::RunTest(const FString&)
{
	using namespace CataclysmOnePressOneUseTest;

	FPressWorld Scope;
	if (!TestNotNull(TEXT("set-up: a world"), Scope.World))
	{
		return false;
	}
	const FPresser Mover(Scope.World, ECataclysmAbilitySlot::Movement, /*ExtraCharges=*/1);
	if (!TestNotNull(TEXT("set-up: the Movement skill is granted"), Mover.Skill)
		|| !TestEqual(TEXT("set-up: it holds two uses"), Mover.MostCharges(), 2)
		|| !TestEqual(TEXT("set-up: both are held"), Mover.Charges(), 2))
	{
		return false;
	}

	const float ManaBefore = Mover.Mana();
	Mover.Hold(HeldFrames);
	const float OneCost = ManaBefore - Mover.Mana();
	TestTrue(FString::Printf(TEXT("set-up: a use costs mana (%.2f)"), OneCost), OneCost > 0.0f);
	TestEqual(TEXT("ten frames of one held key spend one use"), Mover.Charges(), 1);

	Mover.Hold(HeldFrames);
	TestEqual(TEXT("and ten more frames of the same press spend nothing"), Mover.Charges(), 1);
	TestEqual(TEXT("and pay nothing more"), ManaBefore - Mover.Mana(), OneCost, 0.01f);

	Mover.Release();
	Mover.Hold(HeldFrames);
	TestEqual(TEXT("control: a second press after a release spends the second use"), Mover.Charges(), 0);
	TestEqual(TEXT("control: and pays a second cost"), ManaBefore - Mover.Mana(), OneCost * 2.0f, 0.01f);
	return true;
}

// HOLDING A KEY DOES NOT USE THE SKILL AGAIN WHEN ITS COOLDOWN ENDS. A Heavy skill of one use: a held key uses it, its
// cooldown is ended while the key stays down, and ten more frames use nothing. THE CONTROL: a release and a press use
// it again, so the skill was ready.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHeldKeyNoRecastTest,
	"Cataclysm.OnePressOneUse.AHeldKeyDoesNotUseTheSkillAgainWhenItsCooldownEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHeldKeyNoRecastTest::RunTest(const FString&)
{
	using namespace CataclysmOnePressOneUseTest;

	FPressWorld Scope;
	if (!TestNotNull(TEXT("set-up: a world"), Scope.World))
	{
		return false;
	}
	const FPresser Heavy(Scope.World, ECataclysmAbilitySlot::Heavy, /*ExtraCharges=*/0);
	if (!TestNotNull(TEXT("set-up: the Heavy skill is granted"), Heavy.Skill))
	{
		return false;
	}

	const float ManaBefore = Heavy.Mana();
	Heavy.Hold(1);
	const float OneCost = ManaBefore - Heavy.Mana();
	if (!TestTrue(FString::Printf(TEXT("set-up: the first frame of the press uses the skill (%.2f mana)"), OneCost),
				  OneCost > 0.0f)
		|| !TestTrue(TEXT("set-up: and starts its cooldown"), Heavy.OnCooldown()))
	{
		return false;
	}

	Heavy.EndCooldown();
	TestFalse(TEXT("set-up: the cooldown is ended with the key still down"), Heavy.OnCooldown());
	Heavy.Hold(HeldFrames);
	TestEqual(TEXT("ten more frames of the same press pay nothing"), ManaBefore - Heavy.Mana(), OneCost, 0.01f);
	TestFalse(TEXT("and start no cooldown"), Heavy.OnCooldown());

	Heavy.Release();
	Heavy.Hold(1);
	TestEqual(TEXT("control: a release and a press use it again"), ManaBefore - Heavy.Mana(), OneCost * 2.0f, 0.01f);
	TestTrue(TEXT("control: and start its cooldown"), Heavy.OnCooldown());
	return true;
}

// A PRESS REFUSED ON ITS FIRST FRAME IS REFUSED, AND ITS LATER FRAMES DO NOT TRY AGAIN: the press of a key whose skill
// is cooling down uses nothing when the cooldown ends with the key still down. As a trap slot's and a gadget slot's
// press already behave. THE CONTROL: the next press uses it.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRefusedPressStaysRefusedTest,
	"Cataclysm.OnePressOneUse.APressRefusedOnItsFirstFrameUsesNothingWhenTheSkillBecomesReady",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRefusedPressStaysRefusedTest::RunTest(const FString&)
{
	using namespace CataclysmOnePressOneUseTest;

	FPressWorld Scope;
	if (!TestNotNull(TEXT("set-up: a world"), Scope.World))
	{
		return false;
	}
	const FPresser Heavy(Scope.World, ECataclysmAbilitySlot::Heavy, /*ExtraCharges=*/0);
	if (!TestNotNull(TEXT("set-up: the Heavy skill is granted"), Heavy.Skill))
	{
		return false;
	}

	const float ManaBefore = Heavy.Mana();
	Heavy.Hold(1);
	Heavy.Release();
	const float OneCost = ManaBefore - Heavy.Mana();
	if (!TestTrue(TEXT("set-up: a first press used the skill and started its cooldown"),
				  OneCost > 0.0f && Heavy.OnCooldown()))
	{
		return false;
	}

	// THE SECOND PRESS ARRIVES WHILE THE COOLDOWN RUNS, and the cooldown ends with its key still down.
	Heavy.Hold(1);
	TestEqual(TEXT("a press during the cooldown pays nothing"), ManaBefore - Heavy.Mana(), OneCost, 0.01f);
	Heavy.EndCooldown();
	Heavy.Hold(HeldFrames);
	TestEqual(TEXT("and its later frames, with the skill ready, pay nothing"), ManaBefore - Heavy.Mana(), OneCost,
			  0.01f);
	TestFalse(TEXT("and start no cooldown"), Heavy.OnCooldown());

	Heavy.Release();
	Heavy.Hold(1);
	TestEqual(TEXT("control: the next press uses it"), ManaBefore - Heavy.Mana(), OneCost * 2.0f, 0.01f);
	return true;
}

// A KEY HELD ACROSS A PAUSED OR STUNNED FRAME IS STILL THE SAME PRESS. The player controller calls
// `ClearAbilityInput` on every such frame; a key held through it uses nothing on the far side. And when the pawn is
// let go, `ForgetHeldSlotKeys` forgets the key, so its next press uses the skill: that release will never come.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHeldAcrossClearTest,
	"Cataclysm.OnePressOneUse.AKeyHeldAcrossAPauseIsTheSamePressAndLettingThePawnGoForgetsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHeldAcrossClearTest::RunTest(const FString&)
{
	using namespace CataclysmOnePressOneUseTest;

	FPressWorld Scope;
	if (!TestNotNull(TEXT("set-up: a world"), Scope.World))
	{
		return false;
	}
	const FPresser Heavy(Scope.World, ECataclysmAbilitySlot::Heavy, /*ExtraCharges=*/0);
	if (!TestNotNull(TEXT("set-up: the Heavy skill is granted"), Heavy.Skill))
	{
		return false;
	}

	const float ManaBefore = Heavy.Mana();
	Heavy.Hold(1);
	const float OneCost = ManaBefore - Heavy.Mana();
	if (!TestTrue(TEXT("set-up: the press used the skill"), OneCost > 0.0f))
	{
		return false;
	}
	Heavy.EndCooldown();

	// A PAUSED FRAME, then the key still down.
	Heavy.AbilitySystem->ClearAbilityInput();
	Heavy.Hold(HeldFrames);
	TestEqual(TEXT("a key held across a paused frame uses nothing on the far side"), ManaBefore - Heavy.Mana(),
			  OneCost, 0.01f);

	// THE PAWN LET GO WITH THE KEY STILL DOWN, so no release comes; the next frame of the key is a new press.
	Heavy.AbilitySystem->ForgetHeldSlotKeys();
	Heavy.Hold(1);
	TestEqual(TEXT("after the held keys are forgotten, the key's next frame uses the skill"),
			  ManaBefore - Heavy.Mana(), OneCost * 2.0f, 0.01f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
