// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Issue #3216. In the owner's packaged game the player's Emberpierce was started 50 ms after the player died, and its
 * blow killed a creature. The skill keys are bound on the player controller, and a death turns off only the
 * character's own input, so a press still reached `TryActivateAbility`. The controller now drops a dead player's
 * presses each frame, as it drops a stunned player's (`ACataclysmPlayerController::PostProcessInput`).
 *
 * THE DEATH IS `UCataclysmSkillEffects::MarkDead`, the call `ACataclysmPlayerCharacter::HandleDeath` makes to record
 * it, and the tag both refusals read. Not `HandleDeath` itself: it also notes a death to the world's save writer, and
 * a test world has one. Its own turning off of input is what did not stop the press, so it would add nothing here.
 *
 * NOTHING HERE WAITS ON A TICK. The controller's frame is called by hand, as `CataclysmPauseTests.cpp` calls it, and
 * the world's clock is moved by hand.
 */
namespace CataclysmDeadPlayerPressTest
{
	/** Centimetres in a metre. */
	constexpr float M = 100.0f;

	/** One frame, in seconds, for the controller's frame. */
	constexpr float FrameSeconds = 1.0f / 60.0f;

	/**
	 * The game's own controller possessing a player character on a player state, holding the Demonic whip, with
	 * health, mana and attack damage set by hand. As `FPausePlayer` in `CataclysmPauseTests.cpp` and `FGadgetTestRig`
	 * in `CataclysmSkillGadgetTests.cpp` make one; a name of its own, because a unity build joins test files.
	 */
	struct FDeadPressPlayer
	{
		FDeadPressPlayer(UWorld* World, const FVector& Where)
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
			Slots = Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
			if (!System || !Slots)
			{
				return;
			}
			Slots->SetDamageType(TEXT("Demonic"));
			Slots->EquipWeaponType(TEXT("Whip"));
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
		}

		bool IsUsable() const { return Controller && Player && System && Slots; }

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}

		float Mana() const { return System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute()); }

		/** The key of `Slot` goes down, as the controller's binding passes it on, and nothing more this frame. */
		void Presses(ECataclysmAbilitySlot Slot) const
		{
			System->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(Slot));
		}

		/** The controller's frame, which acts on what the keys did. */
		void Frame() const
		{
			Controller->PostProcessInput(FrameSeconds, /*bGamePaused=*/false);
		}

		/** The key of `Slot` comes up, and a frame runs. */
		void Releases(ECataclysmAbilitySlot Slot) const
		{
			System->AbilityInputTagReleased(CataclysmAbilitySlots::Tag(Slot));
			Frame();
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

	/** A creature of the monsters' side holding `Health`, with no armour, evasion, block or resistance. It deals nothing. */
	ACataclysmEnemyCharacter* DeadPressEnemy(UWorld* World, const FVector& Where, float Health)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		UAbilitySystemComponent* Its = Made ? Made->GetAbilitySystemComponent() : nullptr;
		if (!Its)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Made->SetHealth(Health * 2.0f);
		Made->SetArmour(0.0f);
		Made->SetAttackDamage(0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Health);
		return Made;
	}

	/** What `Who` holds of health now. */
	float DeadPressHealthOf(const AActor* Who)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Who);
		return Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeadPlayersSkillPressTest,
	"Cataclysm.DeadPlayer.ADeadPlayersSkillPressStartsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A dead player's skill key starts nothing, whether the key went down before the death or after it.
 *
 * THE CONTROL COMES FIRST: a living player's Heavy press, through the controller's frame, uses the Heavy skill, which
 * pays mana and starts its cooldown.
 *
 * THEN A SECOND PLAYER, 40 m along X. Its Heavy key goes down, and before the controller's frame runs it dies: that is
 * a press queued across the death, and a key held through it reaches the controller the same way. The frame runs and
 * nothing is used and nothing is paid. Then the key comes up and goes down again, a new press after the death: still
 * nothing. Then the player is alive again (`UCataclysmSkillEffects::ClearDead`, as standing up does) and the same press
 * uses the skill, so it was the death that refused it.
 *
 * Prints "DEAD PLAYER PRESS".
 */
bool FCataclysmDeadPlayersSkillPressTest::RunTest(const FString&)
{
	using namespace CataclysmDeadPlayerPressTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FDeadPressPlayer Living(World, FVector::ZeroVector);
	const FDeadPressPlayer Dying(World, FVector(40.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: two possessed players holding the Demonic whip"), Living.IsUsable() && Dying.IsUsable()))
	{
		return false;
	}
	const ECataclysmAbilitySlot Heavy = ECataclysmAbilitySlot::Heavy;

	// THE CONTROL.
	Living.Presses(Heavy);
	Living.Frame();
	const bool bLivingUsed = Living.HasUsed(Heavy);
	const float LivingMana = Living.Mana();
	TestTrue(TEXT("control: a living player's Heavy press uses the Heavy skill"), bLivingUsed);
	TestTrue(TEXT("control: and pays mana"), LivingMana < 1000.0f);
	Living.Releases(Heavy);

	// A PRESS QUEUED ACROSS THE DEATH.
	Dying.Presses(Heavy);
	UCataclysmSkillEffects::MarkDead(Dying.Player);
	if (!TestTrue(TEXT("set-up: the second player is dead"), UCataclysmSkillEffects::IsDead(Dying.Player)))
	{
		return false;
	}
	Dying.Frame();
	const bool bQueuedUsed = Dying.HasUsed(Heavy);
	const float QueuedMana = Dying.Mana();
	TestFalse(TEXT("a press that went down before the death uses nothing once the player is dead"), bQueuedUsed);
	TestEqual(TEXT("and pays nothing"), QueuedMana, 1000.0f, 0.001f);
	Dying.Releases(Heavy);

	// A NEW PRESS AFTER THE DEATH.
	Dying.Presses(Heavy);
	Dying.Frame();
	const bool bNewUsed = Dying.HasUsed(Heavy);
	const float NewMana = Dying.Mana();
	TestFalse(TEXT("a press after the death uses nothing"), bNewUsed);
	TestEqual(TEXT("and pays nothing"), NewMana, 1000.0f, 0.001f);
	Dying.Releases(Heavy);

	// ALIVE AGAIN, THE SAME PRESS USES THE SKILL.
	UCataclysmSkillEffects::ClearDead(Dying.Player);
	Dying.Presses(Heavy);
	Dying.Frame();
	const bool bStoodUsed = Dying.HasUsed(Heavy);
	TestTrue(TEXT("alive again, the same press uses the Heavy skill"), bStoodUsed);
	Dying.Releases(Heavy);

	AddInfo(FString::Printf(TEXT("DEAD PLAYER PRESS: living used %s, mana %.1f; dead with the press queued used %s, mana "
								 "%.1f; dead with a new press used %s, mana %.1f; alive again used %s"),
							bLivingUsed ? TEXT("yes") : TEXT("no"), LivingMana, bQueuedUsed ? TEXT("yes") : TEXT("no"),
							QueuedMana, bNewUsed ? TEXT("yes") : TEXT("no"), NewMana,
							bStoodUsed ? TEXT("yes") : TEXT("no")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeadPlayersWaitingBlowTest,
	"Cataclysm.DeadPlayer.APlayersBlowWaitingAtItsDeathStillLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A player's blow that was already waiting for its swing when the player died still lands. The owner's answer to
 * issue #1549 (2026-09-11): "not important", because a death in a dungeon ends that dungeon, and no change was made.
 * NO TEST HELD THAT RULING BEFORE THIS ONE; `UCataclysmSkillTemplate::WhenTheSwingConnects` says it in a comment.
 * It is the control for issue #3216, whose refusal of a dead player's presses must leave this alone.
 *
 * THE WAIT IS MADE BY A ROW, NOT AN ATTACK CLIP, so it does not depend on the art: `blow_delay_seconds` at 1 second,
 * requiring `Type.AOE.PointBlank`, on a strike all round the player reaching 3 m, as
 * `ProbeBlowDelaySeconds` in `CataclysmStatExemptionTests.cpp` makes one. The strike is started by its handle, not a
 * key, because what is tested is the waiting blow and not the press.
 *
 * STANDING: the player at the origin, the creature 2 m along X. Prints "DEAD PLAYER WAITING BLOW".
 */
bool FCataclysmDeadPlayersWaitingBlowTest::RunTest(const FString&)
{
	using namespace CataclysmDeadPlayerPressTest;

	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FDeadPressPlayer Striker(World, FVector::ZeroVector);
	constexpr float Pool = 50000.0f;
	ACataclysmEnemyCharacter* Target = DeadPressEnemy(World, FVector(2.0f * M, 0.0f, 0.0f), Pool);
	if (!TestTrue(TEXT("set-up: a possessed player"), Striker.IsUsable())
		|| !TestNotNull(TEXT("set-up: a creature 2 m away"), Target))
	{
		return false;
	}

	// THE ROW THAT MAKES THE BLOW WAIT, AND NOTHING ELSE ON THE STAT LINE.
	FCataclysmStatModifier Delay;
	Delay.Bucket = ECataclysmStatBucket::Flat;
	Delay.Source = ECataclysmModifierSource::Enchantment;
	Delay.Value = 1.0f;
	Delay.RequiredTags.AddTag(
		FGameplayTag::RequestGameplayTag(TEXT("Type.AOE.PointBlank"), /*ErrorIfNotFound=*/false));
	TMap<FName, FCataclysmStatInputs> Stats;
	FCataclysmStatInputs& Line = Stats.FindOrAdd(FName(UCataclysmSkillTemplate::BlowDelaySecondsStat));
	Line.Base = 0.0f;
	Line.Modifiers.Add(Delay);
	Striker.System->SetStatInputs(MoveTemp(Stats));

	// THE STRIKE, IN THE SPECIAL SLOT, WHICH THE WHIP'S OWN SKILLS DO NOT SHARE WITH IT BY HANDLE.
	const FGameplayAbilitySpecHandle Handle = Striker.System->GiveAbilityInSlot(
		UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Special, /*Level=*/1, Striker.Player);
	FGameplayAbilitySpec* Spec = Striker.System->FindAbilitySpecFromHandle(Handle);
	UCataclysmStrikeSkill* Strike = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a strike was granted"), Strike))
	{
		return false;
	}
	Strike->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=360"));
	Strike->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Element.Demonic, Type.Melee, Type.AOE.PointBlank"));
	if (!TestTrue(TEXT("set-up: the strike is used"),
				  Striker.System->TryActivateAbility(Handle, /*bAllowRemoteActivation=*/false)))
	{
		return false;
	}

	// IT WAITS, AND NOTHING HAS LANDED.
	const bool bWaited = Strike->IsWaitingForTheSwingToConnect();
	const float BeforeTheDeath = DeadPressHealthOf(Target);
	if (!TestTrue(TEXT("set-up: the strike's blow waits for its swing"), bWaited)
		|| !TestEqual(TEXT("set-up: and the creature has lost nothing yet"), BeforeTheDeath, Pool, 0.001f))
	{
		return false;
	}

	// THE PLAYER DIES IN THE WAIT, AND THE CLOCK RUNS PAST THE SWING'S MOMENT.
	UCataclysmSkillEffects::MarkDead(Striker.Player);
	const bool bDied = UCataclysmSkillEffects::IsDead(Striker.Player);
	// THE CLOCK IS MOVED BY HAND, A TWENTIETH AT A TIME FOR AT MOST FIVE SECONDS, until the strike no longer waits.
	// Not `CataclysmTestSwings::FinishTheSwingsOf`, which is for a creature's copy and asks that its AI be taken away
	// first. A player has no AI, and this test leaves the player possessed by its own controller, as in play.
	for (int32 Step = 0; Step < 100 && Strike->IsWaitingForTheSwingToConnect(); ++Step)
	{
		CataclysmTestWorld::RunClock(World, 0.05f);
	}
	const bool bConnected = !Strike->IsWaitingForTheSwingToConnect();
	const float AfterTheDeath = DeadPressHealthOf(Target);
	TestTrue(TEXT("set-up: the player died during the wait"), bDied);
	TestTrue(TEXT("the waiting swing connected"), bConnected);
	TestTrue(TEXT("and its blow landed on the creature, as the owner answered #1549"), AfterTheDeath < Pool);
	TestTrue(TEXT("and the player is still dead"), UCataclysmSkillEffects::IsDead(Striker.Player));

	AddInfo(FString::Printf(TEXT("DEAD PLAYER WAITING BLOW: waited %s; the player died %s; the swing connected %s; the "
								 "creature lost %.1f after the death"),
							bWaited ? TEXT("yes") : TEXT("no"), bDied ? TEXT("yes") : TEXT("no"),
							bConnected ? TEXT("yes") : TEXT("no"), Pool - AfterTheDeath));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
