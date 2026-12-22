// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * THE ULTIMATES THAT KEEP THEIR USER FROM ATTACKING. The owner, 2026-12-21, "Yes, all four", to the page on Ultimates that
 * strike many times; `docs/DECISIONS.md`, 2026-12-22. Group `Cataclysm.ManyHitUltimates.`.
 *
 * What each row deals and costs is held by `tools/tests/test_many_hit_ultimates.py` and measured by
 * `Cataclysm.AuraDamage.`. This file holds what the skills DO since that day: every Ultimate waits for a running skill; a
 * flicker with nobody left to strike lets the other skills go and ends at the first one used; its cooldown starts at its
 * end; an enemy its first arrival kills lengthens Danse Macabre; burning ground does not reach a character nothing can
 * touch; and a copy that a trap, a gadget or an enchantment makes deals the Ultimate slot's 400% in all.
 *
 * A KEY IS DRIVEN AS `Cataclysm.OneSkillAtATime.` DRIVES ONE: the slot's tag goes to `AbilityInputTagPressed` and then the
 * controller's own frame runs. THE CLOCK IS MOVED WITH ITS TIMERS (`CataclysmTestWorld::RunClock`), and no frame runs
 * unless a test asks for one, so a saved press fires only where the test says.
 */
namespace CataclysmManyHitUltimatesTest
{
	using ESlot = ECataclysmAbilitySlot;

	constexpr float M = 100.0f;

	/** Everywhere at Once's cell and Danse Macabre's from `game/Data/WeaponSkills.csv`, without the first one's burn. */
	const TCHAR* const FlickerCell = TEXT("Mode=Flicker; Range=10; Duration=4; Interval=0.33; RearHits=1; Untargetable=1");
	const TCHAR* const DanceCell = TEXT("Mode=Flicker; Range=10; Duration=4; Interval=0.33; RearHits=1; Untargetable=1; "
										"DurationPer=0.5; ScalingSource=Kill; MaxDuration=8; KillFervour=5");
	const TCHAR* const SpinCell = TEXT("Radius=3.5; Angle=360; Duration=3; Interval=0.5");
	const TCHAR* const StrikeCell = TEXT("Radius=2; Angle=90");
	const TCHAR* const MeleeTags = TEXT("Element.Demonic, Type.Melee");

	/** The game's own controller possessing a player character on a player state, holding only what a test grants. */
	struct FManyHitPlayer
	{
		explicit FManyHitPlayer(UWorld* InWorld) : World(InWorld)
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
			// POSSESSION EQUIPS A WEAPON, whose skills would answer the keys too.
			System->ClearAllAbilities();
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
		}

		bool IsUsable() const { return Controller && Player && System; }

		void Set(const FGameplayAttribute& Attribute, float Value) const { System->SetNumericAttributeBase(Attribute, Value); }

		float Health() const { return System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()); }

		/** A skill of class `T` in `Slot` with a cooldown of 30 s, 195% damage and no Fervour cost, or null. */
		template <typename T>
		T* Grant(ESlot Slot, const TCHAR* Cell, const TCHAR* Name) const
		{
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, Player);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			T* Instance = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Instance)
			{
				Instance->SkillName = Name;
				Instance->Params = UCataclysmSkillShapes::ParseParams(Cell);
				Instance->SkillTags = UCataclysmSkillShapes::TagsFromCell(MeleeTags);
				Instance->DamagePercentOverride = 195.0f;
				Instance->CooldownOverride = 30.0f;
				Instance->FervourCostOverride = 0.0f;
			}
			return Instance;
		}

		/** The key of `Slot` goes down and comes up, a controller's frame each. */
		void Tap(ESlot Slot) const
		{
			System->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(Slot));
			Frame();
			System->AbilityInputTagReleased(CataclysmAbilitySlots::Tag(Slot));
			Frame();
		}

		void Frame() const { Controller->PostProcessInput(1.0f / 60.0f, /*bGamePaused=*/false); }

		/** Whether `Slot`'s cooldown runs. */
		bool WaitsFor(ESlot Slot) const { return System->HasMatchingGameplayTag(UCataclysmSkillSlots::CooldownTag(Slot)); }

		UWorld* World = nullptr;
		ACataclysmPlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** A creature of the monsters' side with `Health`, no armour and no brain, which neither walks nor strikes. */
	ACataclysmEnemyCharacter* CreatureAt(UWorld* World, const FVector& Where, float Health = 1'000'000.0f)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(Health);
			Made->SetArmour(0.0f);
			Made->SetAttackDamage(0.0f);
			if (UAbilitySystemComponent* System = Made->GetAbilitySystemComponent())
			{
				System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
				System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			}
			Made->DetachFromControllerPendingDestroy();
		}
		return Made;
	}

	float HealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmManyHitUltimatesWaitTest,
	"Cataclysm.ManyHitUltimates.AnUltimateWaitsForARunningSkillThoughItIsAMovementSkillOrAnAuraByItsShape",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Heavy spin of 3 s runs, and the Ultimate's key is tapped: a flicker in one world, an aura in another. Neither starts;
 * the press is saved, and starts it once the spin has ended. THE CONTROL, a third world: the same flicker in the Movement
 * slot starts at once.
 */
bool FCataclysmManyHitUltimatesWaitTest::RunTest(const FString&)
{
	using namespace CataclysmManyHitUltimatesTest;
	for (int32 Case = 0; Case < 3; ++Case)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FManyHitPlayer P(World);
		if (!TestTrue(TEXT("set-up: a possessed player"), P.IsUsable()))
		{
			return false;
		}
		CreatureAt(World, FVector(3.0f * M, 0.0f, 0.0f));
		const ESlot Slot = Case == 2 ? ESlot::Movement : ESlot::Ultimate;
		const FString What = Case == 0 ? TEXT("a flicker") : Case == 1 ? TEXT("an aura") : TEXT("a Movement-slot flicker");
		UCataclysmStrikeSkill* Spin = P.Grant<UCataclysmStrikeSkill>(ESlot::Heavy, SpinCell, TEXT("Spin"));
		UCataclysmSkillTemplate* Late = Case == 1
			? static_cast<UCataclysmSkillTemplate*>(P.Grant<UCataclysmAuraSkill>(
				  Slot, TEXT("Radius=6; Duration=6; Interval=1"), TEXT("Late")))
			: static_cast<UCataclysmSkillTemplate*>(P.Grant<UCataclysmMovementSkill>(Slot, FlickerCell, TEXT("Late")));
		if (!TestTrue(TEXT("set-up: both skills"), Spin && Late))
		{
			return false;
		}
		P.Tap(ESlot::Heavy);
		if (!TestTrue(TEXT("set-up: the spin runs"), Spin->IsActive()))
		{
			return false;
		}
		P.Tap(Slot);
		if (Case == 2)
		{
			TestTrue(TEXT("CONTROL: a movement skill starts at once"), Late->IsActive());
			continue;
		}
		TestFalse(FString::Printf(TEXT("**%s does not start during the spin**"), *What), Late->IsActive());
		TestTrue(TEXT("the spin goes on"), Spin->IsActive());
		CataclysmTestWorld::RunClock(World, 3.5f);
		TestFalse(TEXT("set-up: the spin has ended"), Spin->IsActive());
		P.Frame();
		TestTrue(FString::Printf(TEXT("**and %s starts then, from the saved press**"), *What), Late->IsActive());
	}
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmManyHitUltimatesNobodyLeftTest,
	"Cataclysm.ManyHitUltimates.AFlickerWithNobodyLeftLetsOtherSkillsGoAndTheFirstOneUsedEndsItAndItsSafety",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A flicker runs among one creature, and a Special tapped meanwhile waits: THE CONTROL. The creature dies. At the next
 * arrival nobody is left within 10 m, so at the next frame the saved Special is used, the flicker has ended, its user can be
 * struck again, and the flicker's cooldown runs.
 */
bool FCataclysmManyHitUltimatesNobodyLeftTest::RunTest(const FString&)
{
	using namespace CataclysmManyHitUltimatesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FManyHitPlayer P(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), P.IsUsable()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Only = CreatureAt(World, FVector(3.0f * M, 0.0f, 0.0f));
	UCataclysmMovementSkill* Flicker = P.Grant<UCataclysmMovementSkill>(ESlot::Ultimate, FlickerCell, TEXT("Flicker"));
	UCataclysmStrikeSkill* Special = P.Grant<UCataclysmStrikeSkill>(ESlot::Special, StrikeCell, TEXT("Special"));
	if (!TestTrue(TEXT("set-up: a creature and two skills"), Only && Flicker && Special))
	{
		return false;
	}
	P.Tap(ESlot::Ultimate);
	if (!TestTrue(TEXT("set-up: the flicker runs"), Flicker->IsActive())
		|| !TestEqual(TEXT("set-up: and arrived once"), Flicker->Arrivals, 1))
	{
		return false;
	}
	P.Tap(ESlot::Special);
	CataclysmTestWorld::RunClock(World, 0.4f);
	P.Frame();
	TestFalse(TEXT("CONTROL: with an enemy in reach the Special waits"), P.WaitsFor(ESlot::Special));
	TestTrue(TEXT("CONTROL: and nothing can touch the player"), UCataclysmSkillEffects::IsUntargetable(P.Player));

	UCataclysmSkillEffects::MarkDead(Only);
	CataclysmTestWorld::RunClock(World, 0.4f);
	TestTrue(TEXT("nobody left, and until a skill is used the flicker goes on"), Flicker->IsActive());
	TestTrue(TEXT("with its safety"), UCataclysmSkillEffects::IsUntargetable(P.Player));
	P.Frame();
	TestTrue(TEXT("**the Special is used**"), P.WaitsFor(ESlot::Special));
	TestFalse(TEXT("**which ends the flicker**"), Flicker->IsActive());
	TestFalse(TEXT("**and its safety**"), UCataclysmSkillEffects::IsUntargetable(P.Player));
	TestTrue(TEXT("and its cooldown runs"), P.WaitsFor(ESlot::Ultimate));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmManyHitUltimatesNewEnemiesTest,
	"Cataclysm.ManyHitUltimates.EverywhereAtOnceGoesOnToNewEnemiesAndKeepsTheOtherSkillsWaitingAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A flicker whose deaths do not lengthen it has nobody left once its one creature dies. A new creature comes within 10 m:
 * the next arrival is at it, and a Special tapped then waits. The new one stands 4 m from the player.
 */
bool FCataclysmManyHitUltimatesNewEnemiesTest::RunTest(const FString&)
{
	using namespace CataclysmManyHitUltimatesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FManyHitPlayer P(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), P.IsUsable()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* First = CreatureAt(World, FVector(3.0f * M, 0.0f, 0.0f));
	UCataclysmMovementSkill* Flicker = P.Grant<UCataclysmMovementSkill>(ESlot::Ultimate, FlickerCell, TEXT("Flicker"));
	UCataclysmStrikeSkill* Special = P.Grant<UCataclysmStrikeSkill>(ESlot::Special, StrikeCell, TEXT("Special"));
	if (!TestTrue(TEXT("set-up: a creature and two skills"), First && Flicker && Special))
	{
		return false;
	}
	P.Tap(ESlot::Ultimate);
	UCataclysmSkillEffects::MarkDead(First);
	CataclysmTestWorld::RunClock(World, 0.4f);
	if (!TestEqual(TEXT("set-up: with nobody left it makes no arrival after its first"), Flicker->Arrivals, 1))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Second = CreatureAt(World, P.Player->GetActorLocation() + FVector(0.0f, 4.0f * M, 0.0f));
	const float Before = HealthOf(Second);
	CataclysmTestWorld::RunClock(World, 0.4f);
	TestTrue(TEXT("**it goes on to the new creature**"), Flicker->Arrivals >= 2);
	TestTrue(TEXT("and strikes it"), HealthOf(Second) < Before);
	P.Tap(ESlot::Special);
	TestFalse(TEXT("**and the other skills wait again**"), P.WaitsFor(ESlot::Special));
	TestTrue(TEXT("with the flicker going on"), Flicker->IsActive());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmManyHitUltimatesCooldownTest,
	"Cataclysm.ManyHitUltimates.AFlickersCooldownStartsWhenItEndsAndNotAtThePress",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A flicker of 4 s: 3.5 s in, no cooldown runs and a second press starts nothing; past its end the cooldown runs, with more
 * than 29 of its 30 s left. THE CONTROL: a spin's cooldown runs from its press.
 */
bool FCataclysmManyHitUltimatesCooldownTest::RunTest(const FString&)
{
	using namespace CataclysmManyHitUltimatesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FManyHitPlayer P(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), P.IsUsable()))
	{
		return false;
	}
	CreatureAt(World, FVector(3.0f * M, 0.0f, 0.0f));
	UCataclysmMovementSkill* Flicker = P.Grant<UCataclysmMovementSkill>(ESlot::Ultimate, FlickerCell, TEXT("Flicker"));
	UCataclysmStrikeSkill* Spin = P.Grant<UCataclysmStrikeSkill>(ESlot::Heavy, SpinCell, TEXT("Spin"));
	if (!TestTrue(TEXT("set-up: two skills"), Flicker && Spin))
	{
		return false;
	}
	P.Tap(ESlot::Ultimate);
	CataclysmTestWorld::RunClock(World, 3.5f);
	TestTrue(TEXT("set-up: 3.5 s in, the flicker runs"), Flicker->IsActive());
	TestFalse(TEXT("**and no cooldown runs**"), P.WaitsFor(ESlot::Ultimate));
	TestFalse(TEXT("but the key is not ready"), P.System->IsReadyToUse(ESlot::Ultimate));
	CataclysmTestWorld::RunClock(World, 0.7f);
	TestFalse(TEXT("set-up: past 4 s it has ended"), Flicker->IsActive());
	TestTrue(TEXT("**and its cooldown runs**"), P.WaitsFor(ESlot::Ultimate));
	float Left = 0.0f;
	for (const TPair<float, float>& Wait : P.System->GetActiveEffectsTimeRemainingAndDuration(
			 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(
				 FGameplayTagContainer(UCataclysmSkillSlots::CooldownTag(ESlot::Ultimate)))))
	{
		Left = FMath::Max(Left, Wait.Key);
	}
	TestTrue(FString::Printf(TEXT("**with more than 29 of its 30 s left: %.2f**"), Left), Left > 29.0f);

	P.Tap(ESlot::Heavy);
	TestTrue(TEXT("CONTROL: the spin runs"), Spin->IsActive());
	TestTrue(TEXT("CONTROL: and its cooldown with it"), P.WaitsFor(ESlot::Heavy));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmManyHitUltimatesFirstKillTest,
	"Cataclysm.ManyHitUltimates.AnEnemyDanseMacabresFirstArrivalKillsAddsItsHalfSecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A creature with 1 health dies to the first arrival, at the press: the dance runs 4.5 s. THE CONTROL: a sturdy one, 4 s. */
bool FCataclysmManyHitUltimatesFirstKillTest::RunTest(const FString&)
{
	using namespace CataclysmManyHitUltimatesTest;
	for (const bool bDies : {true, false})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FManyHitPlayer P(World);
		if (!TestTrue(TEXT("set-up: a possessed player"), P.IsUsable()))
		{
			return false;
		}
		ACataclysmEnemyCharacter* Creature =
			CreatureAt(World, FVector(3.0f * M, 0.0f, 0.0f), bDies ? 1.0f : 1'000'000.0f);
		UCataclysmMovementSkill* Dance = P.Grant<UCataclysmMovementSkill>(ESlot::Ultimate, DanceCell, TEXT("Dance"));
		if (!TestTrue(TEXT("set-up: a creature and the dance"), Creature && Dance))
		{
			return false;
		}
		P.Tap(ESlot::Ultimate);
		TestEqual(TEXT("set-up: it arrived once"), Dance->Arrivals, 1);
		TestEqual(TEXT("set-up: and the creature is dead, or not"), UCataclysmSkillEffects::IsDead(Creature), bDies);
		TestEqual(bDies ? TEXT("**the kill adds half a second**") : TEXT("CONTROL: no kill, 4 s"),
				  Dance->FlickerSecondsInAll, bDies ? 4.5f : 4.0f, 0.001f);
	}
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmManyHitUltimatesGroundTest,
	"Cataclysm.ManyHitUltimates.BurningGroundDoesNotReachAPlayerNothingCanTouch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A creature's burning ground of 20 m lies under a flickering player. Through 3.5 s of the flicker it takes nothing. THE
 * CONTROL: the same ground, once the flicker has ended, does.
 */
bool FCataclysmManyHitUltimatesGroundTest::RunTest(const FString&)
{
	using namespace CataclysmManyHitUltimatesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FManyHitPlayer P(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), P.IsUsable()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Creature = CreatureAt(World, FVector(3.0f * M, 0.0f, 0.0f));
	UCataclysmMovementSkill* Flicker = P.Grant<UCataclysmMovementSkill>(ESlot::Ultimate, FlickerCell, TEXT("Flicker"));
	if (!TestTrue(TEXT("set-up: a creature and the flicker"), Creature && Flicker))
	{
		return false;
	}
	P.Tap(ESlot::Ultimate);
	ACataclysmGroundZone* Ground = ACataclysmGroundZone::Spawn(Creature, FVector::ZeroVector, 20.0f * M,
															   /*Duration=*/30.0f, /*DamagePerTick=*/50.0f);
	if (!TestNotNull(TEXT("set-up: the ground"), Ground))
	{
		return false;
	}
	const float Before = P.Health();
	CataclysmTestWorld::RunClock(World, 3.5f);
	Ground->Sweep();
	TestTrue(TEXT("set-up: nothing can touch the player"), UCataclysmSkillEffects::IsUntargetable(P.Player));
	TestEqual(TEXT("**the ground takes nothing**"), P.Health(), Before, 0.001f);
	CataclysmTestWorld::RunClock(World, 3.0f);
	TestFalse(TEXT("set-up: the flicker's safety has ended"), UCataclysmSkillEffects::IsUntargetable(P.Player));
	TestTrue(FString::Printf(TEXT("CONTROL: and then the ground does: %.1f of %.1f left"), P.Health(), Before),
			 P.Health() < Before);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmManyHitUltimatesCopiesTest,
	"Cataclysm.ManyHitUltimates.ACopyOfAnUltimateThatWouldKeepItsUserBusyDealsFourHundredPercentInAll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * EVERY SUCH ROW OF THE GAME'S OWN TABLE: what one enemy takes in all, by the row, times the share a copy deals is 400.
 * THE CONTROL: None Spared leaves its user free, and a copy of it deals its whole damage.
 *
 * AND ONE COPY RUN: a spin of seven strikes at 195%, 1,365% in all, used as a free start (`bFreeRepeat`, which a trap, a
 * gadget and Follow Through set) takes 400 / 1,365 of what the same spin takes when its key is pressed.
 */
bool FCataclysmManyHitUltimatesCopiesTest::RunTest(const FString&)
{
	using namespace CataclysmManyHitUltimatesTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FManyHitPlayer P(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), P.IsUsable()))
	{
		return false;
	}

	struct FRow
	{
		const TCHAR* Name;
		TSubclassOf<UCataclysmSkillTemplate> Class;
		float InAll;
	};
	const FRow Rows[] = {
		{TEXT("Demonic_Dagger_Ultimate"), UCataclysmMovementSkill::StaticClass(), 1820.0f},
		{TEXT("Death_Sword_Ultimate"), UCataclysmMovementSkill::StaticClass(), 1820.0f},
		{TEXT("War_Sword_Ultimate"), UCataclysmStrikeSkill::StaticClass(), 1365.0f},
		{TEXT("War_Greataxe_Ultimate"), UCataclysmStrikeSkill::StaticClass(), 1350.0f},
		{TEXT("Demonic_Greataxe_Ultimate"), UCataclysmStrikeSkill::StaticClass(), 1350.0f},
		{TEXT("War_Whip_Ultimate"), UCataclysmStrikeSkill::StaticClass(), 1800.0f},
		{TEXT("Pestilence_Fist_Ultimate"), UCataclysmStrikeSkill::StaticClass(), 1350.0f},
		{TEXT("Void_Whip_Ultimate"), UCataclysmStrikeSkill::StaticClass(), 1800.0f},
		{TEXT("Demonic_Greatsword_Ultimate"), UCataclysmStrikeSkill::StaticClass(), 1350.0f},
		{TEXT("War_Warhammer_Ultimate"), UCataclysmProjectileSkill::StaticClass(), 675.0f},
		{TEXT("Death_Spear_Ultimate"), UCataclysmMovementSkill::StaticClass(), 675.0f},
	};
	const auto GrantRow = [&](const FRow& Row) -> UCataclysmSkillTemplate*
	{
		FCataclysmWeaponSkill Entry;
		if (!UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(Row.Name), Entry))
		{
			return nullptr;
		}
		const FGameplayAbilitySpecHandle Handle =
			P.System->GiveAbilityInSlot(Row.Class, ESlot::Ultimate, /*Level=*/1, P.Player);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? P.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmSkillTemplate* Skill = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
		if (Skill)
		{
			UCataclysmWeaponSkills::StampOnto(*Skill, Entry);
		}
		return Skill;
	};
	for (const FRow& Row : Rows)
	{
		const UCataclysmSkillTemplate* Skill = GrantRow(Row);
		if (!TestNotNull(FString::Printf(TEXT("set-up: %s is granted"), Row.Name), Skill))
		{
			continue;
		}
		TestEqual(FString::Printf(TEXT("%s deals one enemy its figure in all. If not, DT_WeaponSkills is older than the CSV"),
								  Row.Name), Skill->PercentOneEnemyTakesInAll(), Row.InAll, 0.01f);
		TestEqual(FString::Printf(TEXT("**and a copy of %s deals 400**"), Row.Name),
				  Skill->PercentOneEnemyTakesInAll() * Skill->ShareWhenMadeForItsUser(), 400.0f, 0.01f);
	}
	const UCataclysmSkillTemplate* Free =
		GrantRow({TEXT("Death_Crossbow_Ultimate"), UCataclysmProjectileSkill::StaticClass(), 0.0f});
	if (TestNotNull(TEXT("set-up: None Spared is granted"), Free))
	{
		TestEqual(TEXT("CONTROL: a copy of None Spared deals all of its damage"), Free->ShareWhenMadeForItsUser(), 1.0f,
				  0.0001f);
	}

	// ONE COPY RUN, AND THE SAME SKILL PRESSED.
	P.System->ClearAllAbilities();
	ACataclysmEnemyCharacter* Creature = CreatureAt(World, FVector(2.0f * M, 0.0f, 0.0f));
	UCataclysmStrikeSkill* Spin = P.Grant<UCataclysmStrikeSkill>(ESlot::Ultimate, SpinCell, TEXT("Spin"));
	if (!TestTrue(TEXT("set-up: a creature and the spin"), Creature && Spin))
	{
		return false;
	}
	float Lost[2] = {0.0f, 0.0f};
	for (const bool bCopy : {true, false})
	{
		Spin->bFreeRepeat = bCopy;
		const float Before = HealthOf(Creature);
		if (!TestTrue(TEXT("set-up: the spin starts"),
					  P.System->TryActivateAbility(Spin->GetCurrentAbilitySpecHandle())))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(World, 3.5f);
		TestFalse(TEXT("set-up: and has ended"), Spin->IsActive());
		Lost[bCopy ? 0 : 1] = Before - HealthOf(Creature);
	}
	if (TestTrue(TEXT("set-up: the pressed spin hurt it"), Lost[1] > 0.0f))
	{
		TestEqual(TEXT("**the copy takes 400 / 1,365 of what the pressed one takes**"), Lost[0] / Lost[1], 400.0f / 1365.0f,
				  0.002f);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
