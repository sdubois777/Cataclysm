// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmFollowThrough.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * HEAVY SKILLS HAVE NO COOLDOWN SINCE 2026-12-16. The owner: "No cooldown, slower swing (Recommended)", "Keep one speed
 * (Recommended)" (no cast speed), "Make sure not every heavy attack has the same speed please", and of the table of use
 * times, "the heavy speed table looks fine, go ahead". A Heavy's use takes its row's Use Time in swings, 1.2 to 2.2, so
 * attack speed shortens it as it shortens a swing; a held Heavy key repeats once per use and not sooner; a long Heavy's
 * clip may play slower than authored, down to a floor; and Mercy Stroke, whose kill returned its cooldown, returns its
 * mana instead. docs/DECISIONS.md, "Heavy skills have no cooldown".
 *
 * Tests 9, 10, 11, 13 and 14 of the group sit beside the fixtures they use: `CataclysmSkillTrapTests.cpp`,
 * `CataclysmSkillGadgetBasicTests.cpp`, `CataclysmEnchantmentEffectTests.cpp`, `CataclysmStalkerKitMechanismTests.cpp`
 * and `CataclysmSkillTagChangeTests.cpp`.
 *
 * A KEY IS DRIVEN AS THE PLAYER CONTROLLER DRIVES ONE, as `Cataclysm.OneSkillAtATime.` drives one: `AbilityInputTagPressed`
 * with the slot's tag, then the controller's frame. The world's clock is moved with `CataclysmTestWorld::RunClock`, so a
 * blow waiting for its swing lands. A USE IS COUNTED BY `skill_use`, which a press of the player's raises once.
 */
namespace CataclysmHeavyNoCooldownTest
{
	/** Centimetres in a metre. */
	constexpr float M = 100.0f;

	/** One frame, in seconds. */
	constexpr float FrameSeconds = 1.0f / 60.0f;

	/** A plain strike all around, 2 m. */
	const TCHAR* const StrikeParams = TEXT("Radius=2; Angle=360");

	/** The game's own controller possessing a player character on a player state, holding only what a test grants. */
	struct FHeavyPlayer
	{
		FHeavyPlayer(UWorld* InWorld, const FVector& Where) : World(InWorld)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			Controller = World->SpawnActor<ACataclysmPlayerController>();
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(Where, FRotator::ZeroRotator);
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
			// AFTER POSSESSION, which equips a weapon that writes its own attack speed: a swing of 0.5 s.
			Set(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 2.0f);
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 10.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaRegenAttribute(), 0.0f);
			Set(UCataclysmVitalAttributeSet::GetManaLeechAttribute(), 0.0f);
			UseHandle = System->OnActionEvent.AddLambda([this](FName Raised)
			{
				Uses += Raised == FName(TEXT("skill_use")) ? 1 : 0;
			});
		}

		~FHeavyPlayer()
		{
			if (System)
			{
				System->OnActionEvent.Remove(UseHandle);
			}
		}

		bool IsUsable() const { return Controller && Player && System; }

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}

		float Mana() const
		{
			return System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute());
		}

		/**
		 * A strike in `Slot` with `UseTime` (negative: its slot's) and `Cooldown` (negative: its slot's), costing 10 mana
		 * at level 100 and no Fervour.
		 */
		UCataclysmStrikeSkill* Grant(ECataclysmAbilitySlot Slot, float UseTime, float Cooldown = -1.0f) const
		{
			const FGameplayAbilitySpecHandle Handle =
				System->GiveAbilityInSlot(UCataclysmStrikeSkill::StaticClass(), Slot, /*Level=*/100, Player);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmStrikeSkill* Instance = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Instance)
			{
				Instance->SkillName = TEXT("Test Strike");
				Instance->Params = UCataclysmSkillShapes::ParseParams(StrikeParams);
				Instance->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Element.Demonic, Type.Melee"));
				Instance->UseTimeOverride = UseTime;
				Instance->CooldownOverride = Cooldown;
				Instance->ManaCostOverride = 10.0f;
				Instance->FervourCostOverride = 0.0f;
			}
			return Instance;
		}

		/**
		 * The key of `Slot` goes down, and the controller's frame runs. It stays down until `Release`: `Hold` presses
		 * it again on every frame, as the player controller's `Input_AbilitySlotPressed` does, which is bound to
		 * `ETriggerEvent::Triggered` and so fires on every frame a key is down (`Cataclysm.ChargeDelay.` drives a held
		 * key the same way). The ability system forgets a press at the end of each frame.
		 */
		void Press(ECataclysmAbilitySlot Slot) const
		{
			Held.AddUnique(Slot);
			System->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(Slot));
			Frame();
		}

		void Release(ECataclysmAbilitySlot Slot) const
		{
			Held.Remove(Slot);
			System->AbilityInputTagReleased(CataclysmAbilitySlots::Tag(Slot));
			Frame();
		}

		void Tap(ECataclysmAbilitySlot Slot) const
		{
			Press(Slot);
			Release(Slot);
		}

		void Frame() const
		{
			Controller->PostProcessInput(FrameSeconds, /*bGamePaused=*/false);
		}

		/**
		 * The world's clock, and its timers, moved on by `Seconds`, a frame at a time, the controller's frame run each,
		 * with every key still down (`Press` without its `Release`) pressed again before it.
		 */
		void Hold(float Seconds) const
		{
			const int32 Frames = FMath::CeilToInt(Seconds / FrameSeconds);
			for (int32 Each = 0; Each < Frames; ++Each)
			{
				CataclysmTestWorld::RunClock(World, FrameSeconds, FrameSeconds);
				for (const ECataclysmAbilitySlot Down : Held)
				{
					System->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(Down));
				}
				Frame();
			}
		}

		UWorld* World = nullptr;
		ACataclysmPlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		FDelegateHandle UseHandle;
		/** Uses counted by `skill_use`. Mutable: the count's lambda writes it, and a test holds the player as const. */
		mutable int32 Uses = 0;
		/** The keys down, pressed by `Press` and not yet released. Mutable for the same reason. */
		mutable TArray<ECataclysmAbilitySlot> Held;
	};

	/** A creature of the monsters' side with `Health`, no armour, evasion, block or resistance, dealing nothing. */
	ACataclysmEnemyCharacter* HeavyEnemy(UWorld* World, const FVector& Where, float Health)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		UAbilitySystemComponent* Its = Made ? Made->GetAbilitySystemComponent() : nullptr;
		if (!Its)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Made->SetHealth(FMath::Max(Health, 1.0f));
		Made->SetArmour(0.0f);
		Made->SetAttackDamage(0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Health);
		return Made;
	}

	/** The designed skill of the weapon skill table's row `RowName`, or false. */
	bool RowSkill(const TCHAR* RowName, FCataclysmWeaponSkill& Out)
	{
		return UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(RowName), Out);
	}

	/** A template of `Skill`'s shape, stamped from it as a grant stamps one, belonging to nobody. */
	UCataclysmSkillTemplate* Stamped(const FCataclysmWeaponSkill& Skill)
	{
		const TSubclassOf<UCataclysmGameplayAbility> Shape = UCataclysmWeaponSkills::TemplateFor(Skill.Shape);
		UCataclysmSkillTemplate* Made =
			Shape ? NewObject<UCataclysmSkillTemplate>(GetTransientPackage(), Shape.Get()) : nullptr;
		if (Made)
		{
			UCataclysmWeaponSkills::StampOnto(*Made, Skill);
		}
		return Made;
	}
}

#define CATACLYSM_HEAVY_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// --------------------------------------------------------------------------
// 1. A Heavy lays no cooldown
// --------------------------------------------------------------------------

/**
 * The skill slot table's Heavy row states no cooldown, and a War Sword's Rending Strike, stamped as a grant stamps it,
 * has none: a use of a Heavy strike starts nothing on the Heavy key's cooldown tag. THE CONTROL: a Special strike on the
 * same player starts its key's.
 */
CATACLYSM_HEAVY_TEST(FCataclysmHeavyNoCooldownLaysNoneTest, "Cataclysm.HeavyNoCooldown.AHeavySkillLaysNoCooldown")
{
	using namespace CataclysmHeavyNoCooldownTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FCataclysmSkillSlotNumbers Slot =
		UCataclysmSkillSlots::NumbersFor(UCataclysmSkillSlots::LoadGeneratedTable(), ECataclysmAbilitySlot::Heavy);
	FCataclysmWeaponSkill Rending;
	if (!TestTrue(TEXT("set-up: the skill slot table has a Heavy row"), Slot.bFound)
		|| !TestTrue(TEXT("set-up: the weapon skill table has War_Sword_Heavy"), RowSkill(TEXT("War_Sword_Heavy"), Rending)))
	{
		return false;
	}
	TestEqual(TEXT("the Heavy slot's cooldown is nought"), Slot.Cooldown, 0.0f);
	const UCataclysmSkillTemplate* RendingTemplate = Stamped(Rending);
	if (TestNotNull(TEXT("set-up: Rending Strike stamped"), RendingTemplate))
	{
		TestEqual(TEXT("Rending Strike's cooldown is nought"), RendingTemplate->GetBaseCooldown(), 0.0f);
	}

	const FHeavyPlayer P(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player"), P.IsUsable()))
	{
		return false;
	}
	UCataclysmStrikeSkill* Heavy = P.Grant(ECataclysmAbilitySlot::Heavy, /*UseTime=*/-1.0f);
	UCataclysmStrikeSkill* Special = P.Grant(ECataclysmAbilitySlot::Special, /*UseTime=*/-1.0f);
	if (!TestNotNull(TEXT("set-up: a Heavy strike"), Heavy) || !TestNotNull(TEXT("set-up: a Special strike"), Special))
	{
		return false;
	}
	P.Tap(ECataclysmAbilitySlot::Heavy);
	TestEqual(TEXT("set-up: the Heavy was used"), P.Uses, 1);
	TestFalse(TEXT("**the Heavy's use starts no cooldown on its key**"),
		P.System->HasMatchingGameplayTag(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Heavy)));

	P.Hold(3.0f);
	P.Tap(ECataclysmAbilitySlot::Special);
	TestEqual(TEXT("set-up: the Special was used"), P.Uses, 2);
	TestTrue(TEXT("control: the Special's use starts its key's cooldown"),
		P.System->HasMatchingGameplayTag(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Special)));
	return true;
}

// --------------------------------------------------------------------------
// 2. A Heavy's use time is its swing times its use time
// --------------------------------------------------------------------------

/**
 * At an attack speed of 2, a swing of 0.5 s: a Heavy strike with a use time of 1.6 takes 0.8 s, and one taking its slot's
 * takes the slot's 1.5 swings, 0.75 s. THE CONTROL: a Special strike takes one swing, 0.5 s.
 */
CATACLYSM_HEAVY_TEST(FCataclysmHeavyNoCooldownUseTimeTest, "Cataclysm.HeavyNoCooldown.AHeavysUseTimeIsItsSwingTimesItsUseTime")
{
	using namespace CataclysmHeavyNoCooldownTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FHeavyPlayer P(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player"), P.IsUsable()))
	{
		return false;
	}
	const UCataclysmStrikeSkill* Own = P.Grant(ECataclysmAbilitySlot::Heavy, /*UseTime=*/1.6f);
	const UCataclysmStrikeSkill* Slots = P.Grant(ECataclysmAbilitySlot::Heavy, /*UseTime=*/-1.0f);
	const UCataclysmStrikeSkill* Special = P.Grant(ECataclysmAbilitySlot::Special, /*UseTime=*/-1.0f);
	if (!TestTrue(TEXT("set-up: three strikes"), Own && Slots && Special))
	{
		return false;
	}
	TestEqual(TEXT("set-up: a swing at an attack speed of 2 is 0.5 s"),
		UCataclysmBasicAttack::SecondsBetweenSwingsForTags(P.System, Own->SkillTagsForStats()), 0.5f, 0.001f);
	TestEqual(TEXT("**a Heavy with a use time of 1.6 takes 0.8 s**"), Own->SecondsOfTheWholeSwing(), 0.8f, 0.001f);
	TestEqual(TEXT("**a Heavy taking its slot's 1.5 takes 0.75 s**"), Slots->SecondsOfTheWholeSwing(), 0.75f, 0.001f);
	TestEqual(TEXT("control: a Special takes one swing, 0.5 s"), Special->SecondsOfTheWholeSwing(), 0.5f, 0.001f);
	return true;
}

// --------------------------------------------------------------------------
// 3. Attack speed shortens a Heavy's use time
// --------------------------------------------------------------------------

/**
 * The same Heavy, use time 1.6, at an attack speed of 2 and then of 4: 0.8 s, then 0.4 s. Halved, as the swing is.
 */
CATACLYSM_HEAVY_TEST(FCataclysmHeavyNoCooldownAttackSpeedTest, "Cataclysm.HeavyNoCooldown.AttackSpeedShortensAHeavysUseTime")
{
	using namespace CataclysmHeavyNoCooldownTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FHeavyPlayer P(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player"), P.IsUsable()))
	{
		return false;
	}
	const UCataclysmStrikeSkill* Heavy = P.Grant(ECataclysmAbilitySlot::Heavy, /*UseTime=*/1.6f);
	if (!TestNotNull(TEXT("set-up: a Heavy strike"), Heavy))
	{
		return false;
	}
	const float AtTwo = Heavy->SecondsOfTheWholeSwing();
	P.Set(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 4.0f);
	const float AtFour = Heavy->SecondsOfTheWholeSwing();
	TestEqual(TEXT("at an attack speed of 2, 0.8 s"), AtTwo, 0.8f, 0.001f);
	TestEqual(TEXT("**at an attack speed of 4, 0.4 s**"), AtFour, 0.4f, 0.001f);
	return true;
}

// --------------------------------------------------------------------------
// 4. A held Heavy repeats once per use time and not sooner
// --------------------------------------------------------------------------

/**
 * A Heavy strike, use time 1.5 at a swing of 0.5 s: a use of 0.75 s. Its key held down from the first frame: one use
 * by 0.6 s, though the key is pressed again on every frame and the blow has long landed; two by 0.9 s, three by 1.6 s.
 * With no cooldown, nothing but its own swing keeps it waiting.
 */
CATACLYSM_HEAVY_TEST(FCataclysmHeavyNoCooldownHeldTest, "Cataclysm.HeavyNoCooldown.AHeldHeavyRepeatsOncePerUseTimeAndNotSooner")
{
	using namespace CataclysmHeavyNoCooldownTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FHeavyPlayer P(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player"), P.IsUsable()))
	{
		return false;
	}
	const UCataclysmStrikeSkill* Heavy = P.Grant(ECataclysmAbilitySlot::Heavy, /*UseTime=*/1.5f);
	if (!TestNotNull(TEXT("set-up: a Heavy strike"), Heavy)
		|| !TestEqual(TEXT("set-up: it has no cooldown"), Heavy->GetBaseCooldown(), 0.0f)
		|| !TestEqual(TEXT("set-up: its use takes 0.75 s"), Heavy->SecondsOfTheWholeSwing(), 0.75f, 0.001f))
	{
		return false;
	}

	P.Press(ECataclysmAbilitySlot::Heavy);
	TestEqual(TEXT("set-up: the first frame uses it"), P.Uses, 1);
	P.Hold(0.6f);
	TestEqual(*FString::Printf(TEXT("**held for 0.6 s, inside its 0.75 s use: one use, not %d**"), P.Uses), P.Uses, 1);
	P.Hold(0.3f);
	TestEqual(TEXT("held for 0.9 s: the second, once its use was over"), P.Uses, 2);
	P.Hold(0.7f);
	TestEqual(TEXT("held for 1.6 s: the third"), P.Uses, 3);
	P.Release(ECataclysmAbilitySlot::Heavy);
	return true;
}

// --------------------------------------------------------------------------
// 5. A skill with a cooldown is not blocked by its own swing
// --------------------------------------------------------------------------

/**
 * The same-skill wait is for a skill with no cooldown. A Heavy strike that keeps a cooldown, 0.2 s, shorter than its
 * 0.75 s use, as a converted trap's Heavy does: tapped again at 0.3 s, past its cooldown and inside its swing, it is used
 * again and nothing is saved. Its cooldown is what spaces it, as before 2026-12-16.
 */
CATACLYSM_HEAVY_TEST(FCataclysmHeavyNoCooldownCooldownSkillTest,
	"Cataclysm.HeavyNoCooldown.ASkillWithACooldownIsNotBlockedByItsOwnSwing")
{
	using namespace CataclysmHeavyNoCooldownTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FHeavyPlayer P(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player"), P.IsUsable()))
	{
		return false;
	}
	const UCataclysmStrikeSkill* Heavy = P.Grant(ECataclysmAbilitySlot::Heavy, /*UseTime=*/1.5f, /*Cooldown=*/0.2f);
	if (!TestNotNull(TEXT("set-up: a Heavy strike with a cooldown"), Heavy)
		|| !TestEqual(TEXT("set-up: its cooldown is 0.2 s"), Heavy->GetBaseCooldown(), 0.2f, 0.001f))
	{
		return false;
	}
	P.Tap(ECataclysmAbilitySlot::Heavy);
	P.Hold(0.3f);
	P.Tap(ECataclysmAbilitySlot::Heavy);
	TestEqual(TEXT("**tapped again past its cooldown and inside its swing, it is used again**"), P.Uses, 2);
	TestFalse(TEXT("and nothing is saved"), P.System->HasASavedPress());
	return true;
}

// --------------------------------------------------------------------------
// 6. A long Heavy's clip plays below 1 but never below the floor
// --------------------------------------------------------------------------

/**
 * `ACataclysmPlayerCharacter::AttackClipPlayRate`, which `PlayTheMannequinsSwing` plays at. A swing of 0.5 s and a use
 * time of 2, a use of 1 s: a clip of 0.9 s plays at 0.9, slower than authored, so the Heavy is seen to swing slower; a
 * clip of 0.5 s would play at 0.5 and stops at the floor, 0.75; a clip of 2 s plays at 2.
 */
CATACLYSM_HEAVY_TEST(FCataclysmHeavyNoCooldownClipFloorTest,
	"Cataclysm.HeavyNoCooldown.ALongHeavysClipPlaysBelowOneButNeverBelowTheFloor")
{
	using Character = ACataclysmPlayerCharacter;
	TestEqual(TEXT("the floor is 0.75"), Character::MinimumSkillPlayRate, 0.75f);
	TestEqual(TEXT("**a 0.9 s clip over a 1 s use plays at 0.9**"), Character::AttackClipPlayRate(0.9f, 0.5f, 2.0f), 0.9f,
		0.001f);
	TestEqual(TEXT("**a 0.5 s clip over a 1 s use stops at 0.75**"), Character::AttackClipPlayRate(0.5f, 0.5f, 2.0f),
		0.75f, 0.001f);
	TestEqual(TEXT("a 2 s clip over a 1 s use plays at 2"), Character::AttackClipPlayRate(2.0f, 0.5f, 2.0f), 2.0f, 0.001f);
	return true;
}

// --------------------------------------------------------------------------
// 7. A basic attack's clip keeps a floor of one
// --------------------------------------------------------------------------

/**
 * A use of one swing, the basic attack's and every skill's but a Heavy's, keeps the floor of 1 it had: a 0.3 s clip
 * over a 0.5 s swing plays at 1, not 0.6; a 1 s clip at 2; a 2 s clip stops at the ceiling, 2.5. A use time below one
 * keeps the floor of 1 too. Nothing driving a rate, a swing of nought, plays at 1.
 */
CATACLYSM_HEAVY_TEST(FCataclysmHeavyNoCooldownClipOneTest, "Cataclysm.HeavyNoCooldown.ABasicAttacksClipKeepsAFloorOfOne")
{
	using Character = ACataclysmPlayerCharacter;
	TestEqual(TEXT("**a 0.3 s clip over a 0.5 s swing plays at 1**"), Character::AttackClipPlayRate(0.3f, 0.5f, 1.0f),
		1.0f, 0.001f);
	TestEqual(TEXT("a 1 s clip at 2"), Character::AttackClipPlayRate(1.0f, 0.5f, 1.0f), 2.0f, 0.001f);
	TestEqual(TEXT("a 2 s clip stops at the ceiling, 2.5"), Character::AttackClipPlayRate(2.0f, 0.5f, 1.0f),
		Character::MaximumAttackPlayRate, 0.001f);
	TestEqual(TEXT("a use time below one keeps the floor of 1"), Character::AttackClipPlayRate(0.3f, 0.5f, 0.8f), 1.0f,
		0.001f);
	TestEqual(TEXT("a swing of nought plays at 1"), Character::AttackClipPlayRate(1.0f, 0.0f, 1.5f), 1.0f, 0.001f);
	return true;
}

// --------------------------------------------------------------------------
// 8. A Heavy that places a trap is placed once per use time
// --------------------------------------------------------------------------

/**
 * The War Dagger's Gut Wire, which places a trap, follows every Heavy's rule since the owner's "Players shouldn't have
 * to test and figure out every little thing" (2026-12-16): no cooldown, and a second use waits the first's use time.
 * Its trap is placed by a press of the skill, which keeps the next use waiting for the whole swing as every Heavy's
 * does (`NoteSkillUseBegan`, `WaitsOutItsOwnSwing`). Granted from its row at an attack speed of 2, a swing of 0.5 s.
 * A tap places one trap and lays no Heavy cooldown; a tap at half the use time places nothing then, nor by nine tenths
 * of it, which is after one whole swing, and is held until the use ends; THE CONTROL: past the use time the second trap
 * stands.
 */
CATACLYSM_HEAVY_TEST(FCataclysmHeavyNoCooldownTrapSkillTest,
	"Cataclysm.HeavyNoCooldown.AHeavyTrapSkillIsPlacedOncePerUseTime")
{
	using namespace CataclysmHeavyNoCooldownTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FCataclysmWeaponSkill GutWire;
	if (!TestTrue(TEXT("set-up: the weapon skill table has War_Dagger_Heavy"), RowSkill(TEXT("War_Dagger_Heavy"), GutWire))
		|| !TestTrue(TEXT("set-up: its row places a trap"), GutWire.Params.bPlacesTrap)
		|| !TestTrue(*FString::Printf(TEXT("set-up: it states a cooldown of 0 (%.2f) and a use time above one swing "
										   "(%.2f)"), GutWire.Cooldown, GutWire.UseTime),
					 GutWire.Cooldown == 0.0f && GutWire.UseTime > 1.0f))
	{
		return false;
	}
	const FHeavyPlayer P(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player"), P.IsUsable()))
	{
		return false;
	}
	// ROOM FOR TWO TRAPS' FERVOUR: each reserves 5 while it stands.
	P.Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
	P.Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 100.0f);
	const FGameplayAbilitySpecHandle Handle = P.System->GiveAbilityInSlot(
		UCataclysmWeaponSkills::TemplateFor(GutWire.Shape), ECataclysmAbilitySlot::Heavy, /*Level=*/100, P.Player);
	FGameplayAbilitySpec* Spec = Handle.IsValid() ? P.System->FindAbilitySpecFromHandle(Handle) : nullptr;
	UCataclysmSkillTemplate* Instance = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the player holds Gut Wire"), Instance))
	{
		return false;
	}
	UCataclysmWeaponSkills::StampOnto(*Instance, GutWire);
	const float UseSeconds =
		UCataclysmBasicAttack::SecondsBetweenSwingsForTags(P.System, Instance->SkillTagsForStats()) * GutWire.UseTime;
	if (!TestEqual(TEXT("set-up: Gut Wire lays no cooldown of its own"), Instance->GetBaseCooldown(), 0.0f)
		|| !TestTrue(*FString::Printf(TEXT("set-up: a use time above 0 (%.3f s)"), UseSeconds), UseSeconds > 0.0f))
	{
		return false;
	}

	P.Tap(ECataclysmAbilitySlot::Heavy);
	if (!TestEqual(TEXT("set-up: a tap places one trap (DT_MinionTypes needs the SkillTrap row)"),
				   ACataclysmMinion::SkillTrapsOf(P.Player).Num(), 1))
	{
		return false;
	}
	TestFalse(TEXT("**the tap lays no Heavy cooldown**"),
		P.System->HasMatchingGameplayTag(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Heavy)));

	P.Player->SetActorLocation(FVector(0.0f, 5.0f * M, 0.0f));
	P.Hold(UseSeconds * 0.5f);
	P.Tap(ECataclysmAbilitySlot::Heavy);
	TestEqual(TEXT("**a tap at half the use time places nothing then**"),
		ACataclysmMinion::SkillTrapsOf(P.Player).Num(), 1);
	// NINE TENTHS, AFTER ONE SWING: a use of one swing, 0.5 s, would have placed the second by now, so this tells Gut
	// Wire's own use time, 1.2 swings, from one.
	P.Hold(UseSeconds * 0.4f);
	TestEqual(*FString::Printf(TEXT("**nor by nine tenths of the %.3f s use time, after one whole swing**"), UseSeconds),
		ACataclysmMinion::SkillTrapsOf(P.Player).Num(), 1);
	P.Hold(UseSeconds * 0.3f);
	TestEqual(TEXT("control: past the use time the held tap has placed the second"),
		ACataclysmMinion::SkillTrapsOf(P.Player).Num(), 2);
	TestEqual(TEXT("control: two uses"), P.Uses, 2);
	return true;
}

// --------------------------------------------------------------------------
// 12. Mercy Stroke refunds its mana on a kill
// --------------------------------------------------------------------------

/**
 * The Death Sword's Mercy Stroke, "If the stroke kills, its mana cost is refunded" (2026-12-16, with `RefundsMana=1` in
 * place of the cooldown it returned). Two players 50 m apart, each granted it in the Heavy slot from its row, with no
 * mana regeneration: the first strikes an enemy of 1 health, which dies, and has all its mana; THE CONTROL strikes an
 * enemy it cannot kill and has paid its cost.
 */
CATACLYSM_HEAVY_TEST(FCataclysmHeavyNoCooldownMercyStrokeTest, "Cataclysm.HeavyNoCooldown.MercyStrokeRefundsItsManaOnAKill")
{
	using namespace CataclysmHeavyNoCooldownTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FCataclysmWeaponSkill Mercy;
	if (!TestTrue(TEXT("set-up: the weapon skill table has Death_Sword_Heavy"), RowSkill(TEXT("Death_Sword_Heavy"), Mercy))
		|| !TestTrue(TEXT("set-up: its row states RefundsMana"), Mercy.Params.bRefundsMana)
		|| !TestTrue(TEXT("set-up: and returns no cooldown"), Mercy.Params.RefundsCooldown.IsEmpty()))
	{
		return false;
	}
	const FVector ControlHome(50.0f * M, 0.0f, 0.0f);
	const FHeavyPlayer Killer(World, FVector::ZeroVector);
	const FHeavyPlayer Control(World, ControlHome);
	if (!TestTrue(TEXT("set-up: two possessed players"), Killer.IsUsable() && Control.IsUsable()))
	{
		return false;
	}
	const auto GrantMercy = [&Mercy](const FHeavyPlayer& P)
	{
		const FGameplayAbilitySpecHandle Handle = P.System->GiveAbilityInSlot(
			UCataclysmWeaponSkills::TemplateFor(Mercy.Shape), ECataclysmAbilitySlot::Heavy, /*Level=*/100, P.Player);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? P.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmSkillTemplate* Instance = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
		if (Instance)
		{
			UCataclysmWeaponSkills::StampOnto(*Instance, Mercy);
		}
		return Instance;
	};
	if (!TestNotNull(TEXT("set-up: the killer holds Mercy Stroke"), GrantMercy(Killer))
		|| !TestNotNull(TEXT("set-up: the control holds Mercy Stroke"), GrantMercy(Control)))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Doomed = HeavyEnemy(World, FVector(1.0f * M, 0.0f, 0.0f), /*Health=*/1.0f);
	ACataclysmEnemyCharacter* Sturdy = HeavyEnemy(World, ControlHome + FVector(1.0f * M, 0.0f, 0.0f), 1'000'000.0f);
	if (!TestNotNull(TEXT("set-up: an enemy of 1 health"), Doomed) || !TestNotNull(TEXT("set-up: a sturdy enemy"), Sturdy))
	{
		return false;
	}

	Control.Tap(ECataclysmAbilitySlot::Heavy);
	Killer.Tap(ECataclysmAbilitySlot::Heavy);
	Killer.Hold(1.0f);
	const float Paid = 10000.0f - Control.Mana();
	TestTrue(*FString::Printf(TEXT("control: the stroke that kills nothing paid its cost, %.2f mana"), Paid), Paid > 0.0f);
	TestTrue(TEXT("set-up: the control's enemy still stands"), !UCataclysmSkillEffects::IsDead(Sturdy));
	TestTrue(TEXT("set-up: the killer's enemy died"), !IsValid(Doomed) || UCataclysmSkillEffects::IsDead(Doomed));
	TestEqual(TEXT("set-up: each used it once"), Killer.Uses + Control.Uses, 2);
	TestEqual(*FString::Printf(TEXT("**the stroke that kills has its mana back: %.2f**"), Killer.Mana()), Killer.Mana(),
		10000.0f, 0.01f);
	return true;
}

// --------------------------------------------------------------------------
// 15. A Follow Through repeat and a triggered copy of a Heavy are made while its own swing runs
// --------------------------------------------------------------------------

/**
 * What a player meets on a melee kill with a Heavy. A Heavy's use, a use time of 1.5 at a swing of 0.5 s, keeps its own
 * key waiting 0.75 s (`ASkillInUseBlocks`, through `WaitsOutItsOwnSwing`), long after its blow has landed. Only a key
 * press asks that: a Follow Through repeat (`UCataclysmFollowThrough::MakePendingRepeat`) and a triggered copy
 * (`UCataclysmTriggeredSkill::Trigger`, the path a gadget's copy takes) call `TryActivateAbility` directly. Asked by the
 * coordinating session on 2026-12-16, because until this test only reading the code showed they are not kept waiting.
 *
 * LANE 1, FOLLOW THROUGH, worn at an interval of 3 s, through the game's own kill hook. A Heavy strike all around, 2 m,
 * tapped beside an enemy of 1 health 1 m along X and one of 10,000 health 1.5 m along Y. The press kills the first and
 * strikes the second. At the kill, a press of the Heavy key would wait for its swing: the control. Then the repeat
 * strikes the second enemy again, before the 0.75 s use is over, and raises no second `skill_use`.
 *
 * LANE 2, A TRIGGERED COPY, 100 m along Y. The same Heavy, tapped beside an enemy of 10,000 health 1 m along X, and at
 * once, while a press of the Heavy key would still wait, a copy of a Heavy row is triggered at that enemy. THE CONTROL,
 * 200 m along Y: the same tap and no copy. A second later the copier's enemy has lost more than the control's.
 */
CATACLYSM_HEAVY_TEST(FCataclysmHeavyNoCooldownRepeatDuringSwingTest,
	"Cataclysm.HeavyNoCooldown.AFollowThroughRepeatAndATriggeredCopyAreMadeWhileTheHeavysOwnSwingRuns")
{
	using namespace CataclysmHeavyNoCooldownTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const auto HealthOf = [](const ACataclysmEnemyCharacter* Enemy)
	{
		const UAbilitySystemComponent* Its = IsValid(Enemy) ? Enemy->GetAbilitySystemComponent() : nullptr;
		return Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	};
	const auto HandleOf = [](const FHeavyPlayer& Who, const UCataclysmGameplayAbility* Skill)
	{
		for (const FGameplayAbilitySpec& Spec : Who.System->GetActivatableAbilities())
		{
			if (Spec.GetPrimaryInstance() == Skill)
			{
				return Spec.Handle;
			}
		}
		return FGameplayAbilitySpecHandle();
	};

	// LANE 1.
	const FHeavyPlayer Follower(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player"), Follower.IsUsable()))
	{
		return false;
	}
	UCataclysmStrikeSkill* Heavy = Follower.Grant(ECataclysmAbilitySlot::Heavy, /*UseTime=*/1.5f);
	if (!TestNotNull(TEXT("set-up: a Heavy strike"), Heavy)
		|| !TestEqual(TEXT("set-up: it has no cooldown"), Heavy->GetBaseCooldown(), 0.0f)
		|| !TestEqual(TEXT("set-up: its use takes 0.75 s"), Heavy->SecondsOfTheWholeSwing(), 0.75f, 0.001f))
	{
		return false;
	}
	const float UseSeconds = Heavy->SecondsOfTheWholeSwing();
	const FGameplayAbilitySpecHandle HeavyHandle = HandleOf(Follower, Heavy);
	{
		FCataclysmStatModifier Interval;
		Interval.Bucket = ECataclysmStatBucket::Flat;
		Interval.Source = ECataclysmModifierSource::PassiveKeystone;
		Interval.Value = 3.0f;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(UCataclysmFollowThrough::EverySecondsStat));
		Line.Base = 0.0f;
		Line.Modifiers = {Interval};
		Follower.System->SetStatInputs(MoveTemp(Inputs));
	}
	ACataclysmEnemyCharacter* Doomed = HeavyEnemy(World, FVector(1.0f * M, 0.0f, 0.0f), 1.0f);
	ACataclysmEnemyCharacter* Beside = HeavyEnemy(World, FVector(0.0f, 1.5f * M, 0.0f), 10000.0f);
	if (!TestTrue(TEXT("set-up: two enemies, and the Heavy's handle"), Doomed && Beside && HeavyHandle.IsValid()))
	{
		return false;
	}

	// ONE FRAME AT A TIME, so the frame of the kill and the frame of the repeat are told apart.
	float Clock = 0.0f;
	float KilledAt = -1.0f;
	float RepeatedAt = -1.0f;
	float BesideAtTheKill = -1.0f;
	bool bKeyWaitedAtTheKill = false;
	const auto Look = [&]()
	{
		if (KilledAt < 0.0f)
		{
			if (!IsValid(Doomed) || UCataclysmSkillEffects::IsDead(Doomed))
			{
				KilledAt = Clock;
				BesideAtTheKill = HealthOf(Beside);
				bKeyWaitedAtTheKill = Follower.System->ASkillInUseBlocks(HeavyHandle);
			}
		}
		else if (RepeatedAt < 0.0f && HealthOf(Beside) < BesideAtTheKill - 0.01f)
		{
			RepeatedAt = Clock;
		}
	};
	Follower.Tap(ECataclysmAbilitySlot::Heavy);
	Look();
	while (Clock < UseSeconds + 0.5f && RepeatedAt < 0.0f)
	{
		Follower.Hold(FrameSeconds);
		Clock += FrameSeconds;
		Look();
	}
	if (!TestTrue(*FString::Printf(TEXT("set-up: the press killed the enemy of 1 health, at %.3f s"), KilledAt),
			KilledAt >= 0.0f)
		|| !TestTrue(*FString::Printf(TEXT("set-up: and struck the other, to %.2f"), BesideAtTheKill),
			BesideAtTheKill > 0.0f && BesideAtTheKill < 10000.0f))
	{
		return false;
	}
	TestTrue(TEXT("control: at the kill, a press of the Heavy key would wait for its own swing"), bKeyWaitedAtTheKill);
	TestTrue(*FString::Printf(TEXT("**the Follow Through repeat struck the other enemy at %.3f s, inside the %.2f s use**"),
							  RepeatedAt, UseSeconds),
		RepeatedAt >= 0.0f && RepeatedAt < UseSeconds);
	TestEqual(TEXT("and raised no second skill_use"), Follower.Uses, 1);

	// LANE 2, AND ITS CONTROL.
	const FHeavyPlayer Copier(World, FVector(0.0f, 100.0f * M, 0.0f));
	const FHeavyPlayer Plain(World, FVector(0.0f, 200.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: two more possessed players"), Copier.IsUsable() && Plain.IsUsable()))
	{
		return false;
	}
	UCataclysmStrikeSkill* CopiersHeavy = Copier.Grant(ECataclysmAbilitySlot::Heavy, /*UseTime=*/1.5f);
	UCataclysmStrikeSkill* PlainHeavy = Plain.Grant(ECataclysmAbilitySlot::Heavy, /*UseTime=*/1.5f);
	ACataclysmEnemyCharacter* CopiersEnemy = HeavyEnemy(World, FVector(1.0f * M, 100.0f * M, 0.0f), 10000.0f);
	ACataclysmEnemyCharacter* PlainEnemy = HeavyEnemy(World, FVector(1.0f * M, 200.0f * M, 0.0f), 10000.0f);
	const FGameplayAbilitySpecHandle CopiersHandle = HandleOf(Copier, CopiersHeavy);
	if (!TestTrue(TEXT("set-up: two Heavy strikes, two enemies and the copier's handle"),
			CopiersHeavy && PlainHeavy && CopiersEnemy && PlainEnemy && CopiersHandle.IsValid()))
	{
		return false;
	}
	FCataclysmWeaponSkill Row;
	Row.Slot = ECataclysmAbilitySlot::Heavy;
	Row.Name = TEXT("Copied Heavy");
	Row.Shape = ECataclysmSkillShape::Strike;
	Row.Params = UCataclysmSkillShapes::ParseParams(StrikeParams);
	Row.Tags = UCataclysmSkillShapes::TagsFromCell(TEXT("Element.Demonic, Type.Melee"));

	Plain.Tap(ECataclysmAbilitySlot::Heavy);
	Copier.Tap(ECataclysmAbilitySlot::Heavy);
	const bool bCopierWaits = Copier.System->ASkillInUseBlocks(CopiersHandle);
	const bool bCopied = UCataclysmTriggeredSkill::Trigger(Copier.Player, Row, CopiersEnemy->GetActorLocation());
	CataclysmTestWorld::RunClock(World, 1.0f, FrameSeconds);
	const float CopierTook = 10000.0f - HealthOf(CopiersEnemy);
	const float PlainTook = 10000.0f - HealthOf(PlainEnemy);
	if (!TestTrue(*FString::Printf(TEXT("control: the plain tap struck its enemy for %.2f"), PlainTook), PlainTook > 0.0f))
	{
		return false;
	}
	TestTrue(TEXT("control: when the copy was triggered, a press of the copier's Heavy key would wait for its swing"),
		bCopierWaits);
	TestTrue(TEXT("**the triggered copy of a Heavy starts during the Heavy's own swing**"), bCopied);
	TestTrue(*FString::Printf(TEXT("**and strikes: the copier's enemy lost %.2f, the control's %.2f**"), CopierTook,
							  PlainTook),
		CopierTook > PlainTook + 0.01f);
	TestEqual(TEXT("and the copy raised no second skill_use"), Copier.Uses, 1);
	return true;
}

#undef CATACLYSM_HEAVY_TEST

#endif // WITH_AUTOMATION_TESTS
