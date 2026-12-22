// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
// For the first quarter-second steps, which a test world keeps together. See `KeepFirstStepsTogether`.
#include "Character/CataclysmCharacterBase.h"
#include "Character/CataclysmTimerSpread.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
// For moving a test world's clock. See `RunClock` below.
#include "TimerManager.h"
// For the worlds `GiveTestWorldAContext` registered. See there.
#include "UObject/ObjectKey.h"

/**
 * The world every automation test runs in, in one place.
 *
 * WHY THIS FILE EXISTS AT ALL. Thirty test files each carried their own private
 * copy of a world helper, and the copies drifted into three shapes under two
 * names. Twenty of them called theirs `MakeWorldThatHasBegunPlay` and it did not
 * begin play, one carried the identical body under the honest name `MakeWorld`,
 * and two files stated in comments that "actors spawned after this point get
 * their BeginPlay called as they spawn", which was false. Issue #654.
 *
 * WHAT WAS ACTUALLY WRONG. `UWorld::BeginPlay` does nothing unless the world has
 * an authority game mode: it is one call to `GetAuthGameMode()->StartPlay()`, and
 * `AWorldSettings::NotifyBeginPlay` is the only thing that ever sets the world's
 * begun-play flag. A world built by `UWorld::CreateWorld` has no game instance
 * and therefore no game mode, so the flag stayed false. Every actor spawned into
 * it then skipped `BeginPlay` silently, because `AActor::PostActorConstruction`
 * dispatches only when `UWorld::HasBegunPlay()` is true.
 *
 * IT LOOKED FINE, WHICH IS WHY IT LASTED. `InitializeActorsForPlay` does real
 * work -- it is what makes `PreInitializeComponents`, `InitializeComponents` and
 * `PostInitializeComponents` run on a spawn -- so components were registered and
 * actors looked alive. Only `BeginPlay` was missing, and what starts there is a
 * character's regeneration timer, the player's automatic basic attack, an enemy's
 * attribute application, two creatures' real art, and a ground zone's damage
 * timer. All of that was untested and nothing said so.
 *
 * WHY THE FLAG IS SET RATHER THAN A GAME MODE BEING BUILT. Giving the test world
 * a real game mode is the other way to fix this and it was rejected deliberately:
 * `ACataclysmGameMode` is what supplies the difficulty tier, and
 * `ACataclysmGameMode::DifficultyTierIn` answers tier 1 for a world without one.
 * Tests rely on that -- the tier decides what armour is worth, since armour
 * removes `armor / (armor + 800 x tier)` -- so introducing a game mode would
 * change armour arithmetic across the suite as a side effect of a harness fix.
 * Setting the flag changes exactly the one thing that was wrong.
 */
namespace CataclysmTestWorld
{
	/**
	 * Turn the critical strike roll off for the rest of the run.
	 *
	 * WHY A WORLD HELPER TOUCHES A CONSOLE VARIABLE. A critical strike is the
	 * only random roll in the project that fires on an ordinary hit -- a
	 * defender's evasion and block chance are zero unless something sets them,
	 * so those rolls never fire by accident, while an attacker's critical strike
	 * chance is 5% for a player holding any weapon and 5% to 15% for every enemy
	 * archetype. Any test that asserts an exact damage figure is therefore a
	 * coin toss.
	 *
	 * IT GOT WORSE WHEN THE TEST WORLD STARTED BEGINNING PLAY, under issue #654.
	 * An enemy's archetype attributes are applied in `BeginPlay`, so creatures
	 * that used to sit at a chance of zero in a test world now carry their real
	 * one, and tests that had never been at risk became intermittent.
	 *
	 * AND THE WORST KIND CANNOT BE FOUND BY SWEEPING. Running the whole suite
	 * with the roll forced on, and again forced off, finds every test that
	 * asserts one damage figure -- and finds none of the tests that compare two,
	 * because forcing the roll makes both hits agree. `ASandboxEnemysArmour`
	 * `ActuallyReducesAHit` is exactly that: it passed both sweeps and failed a
	 * plain run. There is no sweep that finds those, so they are not hunted; the
	 * randomness is switched off instead.
	 *
	 * A TEST THAT WANTS A CRITICAL STRIKE ASKS FOR ONE, with FScopedCritRoll
	 * below. `Cataclysm.Crit.*` and `Cataclysm.Overlay.*` do exactly that, so the
	 * roll itself is still covered.
	 *
	 * SET AT THE CONSOLE'S OWN PRIORITY. Unreal remembers who set a console
	 * variable and silently discards a write from code once the command line has
	 * set one. A plain `Set(100.0f)` looked present in the source and was absent
	 * from the run.
	 */
	inline void SilenceCriticalStrikes()
	{
		if (IConsoleVariable* Variable =
				IConsoleManager::Get().FindConsoleVariable(
					TEXT("Cataclysm.CritRoll")))
		{
			// 100 never critically strikes, because the roll is compared with
			// strictly less than and a chance is capped at 100.
			Variable->Set(100.0f, ECVF_SetByConsole);
		}
	}

	/**
	 * Pins the critical strike roll for as long as it is in scope.
	 *
	 * 0 always critically strikes, because every chance above zero beats it.
	 * 100 never does. For a test whose subject IS the roll.
	 */
	struct FScopedCritRoll
	{
		explicit FScopedCritRoll(float Roll)
		{
			Variable = IConsoleManager::Get().FindConsoleVariable(
				TEXT("Cataclysm.CritRoll"));
			if (Variable)
			{
				Previous = Variable->GetFloat();
				Variable->Set(Roll, ECVF_SetByConsole);
			}
		}

		~FScopedCritRoll()
		{
			if (Variable)
			{
				Variable->Set(Previous, ECVF_SetByConsole);
			}
		}

		IConsoleVariable* Variable = nullptr;
		float Previous = -1.0f;
	};

	/**
	 * Pins the evasion roll for as long as it is in scope, `Cataclysm.EvasionRoll`.
	 *
	 * THE SAME SHAPE AS `FScopedCritRoll` ABOVE, and it restores what it found when it
	 * goes out of scope, a failed or returning test included. 0 evades every
	 * evadable blow whose chance is above nought; 100 never evades.
	 *
	 * WHY IT EXISTS. Evasion's cap became hard on 2026-12-16: no blow meets a chance
	 * above 60. Before that a test made an evade certain by giving the defender 100
	 * or 1000 evasion and leaving the roll to chance; after it that evades about 60%
	 * of the time, so a test that needs an evade pins this as well.
	 */
	/**
	 * Pins the draw of a use's aim offset for as long as it is in scope, `Cataclysm.AimOffsetRoll`: "Your skills fire up
	 * to 15-30 degrees away from where you aim, at random" (D3-4, the new-code drawbacks' slice 1, 2026-12-18). The same
	 * shape as `FScopedCritRoll`. 0 turns the aim by the whole angle one way, 100 the other, 50 not at all.
	 */
	struct FScopedAimOffsetRoll
	{
		explicit FScopedAimOffsetRoll(float Roll)
		{
			Variable = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.AimOffsetRoll"));
			if (Variable)
			{
				Previous = Variable->GetFloat();
				Variable->Set(Roll, ECVF_SetByConsole);
			}
		}

		~FScopedAimOffsetRoll()
		{
			if (Variable)
			{
				Variable->Set(Previous, ECVF_SetByConsole);
			}
		}

		IConsoleVariable* Variable = nullptr;
		float Previous = -1.0f;
	};

	struct FScopedEvasionRoll
	{
		explicit FScopedEvasionRoll(float Roll)
		{
			Variable = IConsoleManager::Get().FindConsoleVariable(
				TEXT("Cataclysm.EvasionRoll"));
			if (Variable)
			{
				Previous = Variable->GetFloat();
				Variable->Set(Roll, ECVF_SetByConsole);
			}
		}

		~FScopedEvasionRoll()
		{
			if (Variable)
			{
				Variable->Set(Previous, ECVF_SetByConsole);
			}
		}

		IConsoleVariable* Variable = nullptr;
		float Previous = -1.0f;
	};

	/**
	 * Pins the roll deciding whether a skill skips its cooldown. Issue #973.
	 *
	 * THE SAME SHAPE AS `FScopedCritRoll` ABOVE, and for the same reason: a test
	 * asserting that a skill did or did not go on cooldown would otherwise pass
	 * most of the time and fail the rest.
	 *
	 * 0 always skips for a character with any chance at all, because every
	 * chance above zero beats it. 100 never skips.
	 *
	 * IT IS NOT SILENCED SUITE-WIDE, unlike the critical strike roll, and does
	 * not need to be: the chance is zero for every character that has not spent
	 * a point on one Masochist node, and no roll is made for a chance of zero.
	 */
	struct FScopedCooldownSkipRoll
	{
		explicit FScopedCooldownSkipRoll(float Roll)
		{
			Variable = IConsoleManager::Get().FindConsoleVariable(
				TEXT("Cataclysm.CooldownSkipRoll"));
			if (Variable)
			{
				Previous = Variable->GetFloat();
				Variable->Set(Roll, ECVF_SetByConsole);
			}
		}

		~FScopedCooldownSkipRoll()
		{
			if (Variable)
			{
				Variable->Set(Previous, ECVF_SetByConsole);
			}
		}

		IConsoleVariable* Variable = nullptr;
		float Previous = -1.0f;
	};

	/**
	 * Pins the roll for every chance to apply an ailment. Issue #899.
	 *
	 * THE SAME SHAPE AS `FScopedCritRoll` ABOVE. 0 applies every ailment a blow
	 * carries any chance of, because every chance above zero beats it; 100
	 * applies no ailment whose chance is below 100, and a chance of 100 or more
	 * is not compared with the roll at all (issue #2201). A blunt weapon's own
	 * chance to stun is rolled against it too, since it shares one pool with the
	 * chance to stun from gear.
	 *
	 * NOT SILENCED SUITE-WIDE, for the reason the cooldown skip roll is not: the
	 * chances are zero for every character wearing no ailment affix, and no roll
	 * is made for a chance of zero. A blunt weapon's own 10% was rolled on every
	 * blunt blow before this helper existed, and still is.
	 */
	struct FScopedAilmentRoll
	{
		explicit FScopedAilmentRoll(float Roll)
		{
			Variable = IConsoleManager::Get().FindConsoleVariable(
				TEXT("Cataclysm.AilmentRoll"));
			if (Variable)
			{
				Previous = Variable->GetFloat();
				Variable->Set(Roll, ECVF_SetByConsole);
			}
		}

		~FScopedAilmentRoll()
		{
			if (Variable)
			{
				Variable->Set(Previous, ECVF_SetByConsole);
			}
		}

		IConsoleVariable* Variable = nullptr;
		float Previous = -1.0f;
	};

	/**
	 * Pins the difficulty tier for as long as it is in scope. Issue #1444.
	 *
	 * THE SAME SHAPE AS `FScopedCritRoll` ABOVE, AND FOR A SHARPER REASON. The
	 * tier is read through `ACataclysmGameMode::DifficultyTierFor`, which takes
	 * the `Cataclysm.DifficultyTier` console variable when it is above zero, and
	 * that variable is what a test has to move to say which tier the game is
	 * being played at. A test world has no authority game mode and cannot be
	 * given one, so this is the only way to say it.
	 *
	 * **AT THE CONSOLE'S OWN PRIORITY, WHICH IS NOT OPTIONAL.** Unreal remembers
	 * which source last set a console variable and silently discards a write
	 * from a lower-priority one. `ECVF_SetByConsole` is the highest priority
	 * there is, and `CataclysmDroppedItemTests.cpp` uses it on this variable, so
	 * from the moment `Cataclysm.Drop.*` has run, a plain `Set` on this variable
	 * does nothing at all.
	 *
	 * THAT FAILS IN THE WORST WAY: the group passes when it is run on its own
	 * with `--prefix` and fails in a full suite run, because the groups run in
	 * name order and `Cataclysm.Drop` comes before `Cataclysm.EmpireRunTier`.
	 * Measured, not reasoned: five tests passed alone and the same five failed
	 * in the full run, every one of them reading tier 1.
	 *
	 * `Found` IS WHY THIS IS NOT SILENT. A missing console variable would
	 * otherwise leave every tier reading 1 and the test failing for a reason it
	 * does not name.
	 *
	 * EVERY TEST NOW WRITES EVERY CONSOLE VARIABLE AT CONSOLE PRIORITY. Issue
	 * #1470: `CataclysmDifficultyTierTests.cpp` and `CataclysmDamageCalculationTests.cpp`
	 * wrote this one at code priority and passed only because their group names
	 * sort before `Cataclysm.Drop`. `tools/tests/test_console_variables_in_tests_are_written_at_console_priority.py`
	 * fails on any console variable a test writes below it.
	 */
	struct FScopedDifficultyTier
	{
		explicit FScopedDifficultyTier(int32 Tier)
		{
			Variable = IConsoleManager::Get().FindConsoleVariable(
				TEXT("Cataclysm.DifficultyTier"));
			if (Variable)
			{
				Previous = Variable->GetInt();
				Variable->Set(Tier, ECVF_SetByConsole);
			}
		}

		~FScopedDifficultyTier()
		{
			if (Variable)
			{
				Variable->Set(Previous, ECVF_SetByConsole);
			}
		}

		/** Change the tier without leaving the scope. Same priority. */
		void Set(int32 Tier) const
		{
			if (Variable)
			{
				Variable->Set(Tier, ECVF_SetByConsole);
			}
		}

		/** Whether the console variable exists at all. */
		bool Found() const { return Variable != nullptr; }

		IConsoleVariable* Variable = nullptr;
		int32 Previous = 0;
	};

	/**
	 * Every character made in this world takes its first quarter-second step one whole step later, as every character did
	 * before 2026-12-21, so a test can count steps from the moment it made one. In the game each has a first delay of its
	 * own (`FCataclysmTimerSpread`), and only the first delay differs.
	 *
	 * EVERY WORLD BELOW THAT BEGINS PLAY SAYS THIS, for the reason the critical strike roll is off in it: what a test
	 * reads should not depend on how many characters it made before the one it reads. A test of the first delays
	 * themselves passes false.
	 */
	inline void KeepFirstStepsTogether(const UWorld* World, bool bTogether = true)
	{
		ACataclysmCharacterBase::FirstSteps().KeepTogetherForTests(World, bTogether);
	}

	/**
	 * Give a test world a world context, and take it away when the world is
	 * cleaned up.
	 *
	 * WHY. `UWorld::DestroyActor` asks the engine for the world's context so it
	 * can tell the network drivers an actor has gone, and when there is none it
	 * logs "UWorld::DestroyActor: World has no context!". `UWorld::CreateWorld`
	 * with `bInformEngineOfWorld` false makes no context, so every creature a
	 * test destroyed logged it: 915,493 warnings in one whole-suite run, each
	 * echoed again by the automation controller, about 378 MB of a 917 MB engine
	 * log (issue #2488). The warning fires while a test runs, whenever it
	 * destroys an actor, so ending worlds differently could not stop it.
	 *
	 * WHAT A CONTEXT CHANGES, BY READING THE ENGINE. The engine reads a world's
	 * context for its network drivers, its game viewport and its level
	 * collection; a test world has no network driver and no viewport. The world's
	 * game instance is the world's own `OwningGameInstance`, not the context's,
	 * so a test world still has none. The editor's frame updates level streaming
	 * for a game world with a context, and ticks nothing.
	 *
	 * ONLY ITS OWN. The removal runs for every world the engine cleans up, the
	 * editor's included, so it removes a context only for a world this function
	 * registered. A world that already has a context is left alone, which is what
	 * keeps `BeginPlayIn` on a world from `MakeWorldThatHasNotBegunPlay` from
	 * registering it twice.
	 *
	 * AFTER CLEAN-UP RATHER THAN DURING IT, on `OnPostWorldCleanup`, so the
	 * context is there for anything the clean-up itself destroys. No call site
	 * that ends a world has to change: there are thousands of them.
	 *
	 * `Cataclysm.TestWorld.ATestWorldHasAWorldContextUntilItIsDestroyed` is the
	 * test for both halves.
	 */
	inline void GiveTestWorldAContext(UWorld* World)
	{
		if (!World || !GEngine || GEngine->GetWorldContextFromWorld(World))
		{
			return;
		}

		static TSet<TObjectKey<UWorld>> Registered;
		static const FDelegateHandle Removal =
			FWorldDelegates::OnPostWorldCleanup.AddLambda(
				[](UWorld* Cleaned, bool /*bSessionEnded*/, bool /*bCleanupResources*/)
				{
					if (Registered.Remove(TObjectKey<UWorld>(Cleaned)) > 0 && GEngine)
					{
						GEngine->DestroyWorldContext(Cleaned);
					}
				});
		(void)Removal;

		FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
		Context.SetCurrentWorld(World);
		Registered.Add(TObjectKey<UWorld>(World));
	}

	/**
	 * A world in which an actor spawned later actually receives `BeginPlay`.
	 *
	 * USE THIS BY DEFAULT. It is the one that behaves like the running game, and
	 * a test that does not care is not harmed by it.
	 *
	 * `Cataclysm.TestWorld.AnActorSpawnedIntoABegunWorldReceivesBeginPlay` is the
	 * test that proves the claim in this comment, and it exists because the same
	 * claim was written in two test files for weeks while being false.
	 */
	inline UWorld* MakeWorldThatHasBegunPlay()
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game,
										   /*bInformEngineOfWorld=*/false);
		if (!World)
		{
			return nullptr;
		}
		GiveTestWorldAContext(World);

		FURL URL;
		World->InitializeActorsForPlay(URL);

		// THE CALL THAT USED TO BE HERE DID NOTHING. `World->BeginPlay()` needs a
		// game mode and there is none, so this sets the flag that call would have
		// set. From then on every spawn dispatches `BeginPlay` by itself, through
		// `AActor::PostActorConstruction`, in the same order the running game
		// uses.
		//
		// `UWorld::HasBegunPlay` ALSO REQUIRES THE PERSISTENT LEVEL TO HOLD AN
		// ACTOR, which is why this is not simply a flag. A brand new world's
		// persistent level is not empty -- `InitializeActorsForPlay` leaves the
		// world settings actor in it -- but that is a property of the engine
		// rather than of this code, so the test named above spawns an actor and
		// asks it, instead of trusting the reasoning.
		World->SetBegunPlay(true);
		SilenceCriticalStrikes();
		KeepFirstStepsTogether(World);

		return World;
	}

	/**
	 * Make an existing world begin play, for a test that created its own.
	 *
	 * FOR THE FEW PLACES THAT BUILD A WORLD INLINE rather than calling the
	 * helper above. It is the same two steps, so the rule stays in one file even
	 * where the creation does not.
	 */
	inline void BeginPlayIn(UWorld* World)
	{
		if (!World)
		{
			return;
		}
		GiveTestWorldAContext(World);

		FURL URL;
		World->InitializeActorsForPlay(URL);
		World->SetBegunPlay(true);
		SilenceCriticalStrikes();
		KeepFirstStepsTogether(World);
	}

	/**
	 * A world in which nothing receives `BeginPlay`, said out loud.
	 *
	 * FOR A TEST THAT WOULD BE DISTURBED BY IT rather than for one that does not
	 * care. A creature whose `BeginPlay` loads its real art, or a character that
	 * starts a repeating timer, is doing work a test about something else may not
	 * want. Say so here rather than by using a helper whose name is silent.
	 */
	inline UWorld* MakeWorldThatHasNotBegunPlay()
	{
		SilenceCriticalStrikes();
		UWorld* World = UWorld::CreateWorld(EWorldType::Game,
										   /*bInformEngineOfWorld=*/false);
		GiveTestWorldAContext(World);
		return World;
	}

	/**
	 * Move this world's clock forward and fire every timer that falls due in
	 * that time, including the ticks of a periodic gameplay effect.
	 *
	 * WHY THE FRAME COUNTER IS MOVED BY HAND. `FTimerManager::Tick` returns at
	 * once if it has already run in the current engine frame: it compares
	 * `LastTickedFrame` with `GFrameCounter`. The engine's frame loop does not
	 * run inside a synchronous automation test body, which
	 * `CataclysmSaveWriterTests.cpp` records for the same counter. So each step
	 * advances the counter first, or only the first step would do anything.
	 *
	 * THE CLOCK AND THE TIMERS TOGETHER. The ability system works out how long
	 * an effect has left from `UWorld::GetTimeSeconds`, and its ticks come from
	 * the timer manager, which keeps a time of its own. Moving one without the
	 * other would expire an effect that had never ticked, or tick one that had
	 * run out.
	 *
	 * IN SMALL STEPS, so that no step covers more than one tick interval and
	 * events arrive in the order a real run would see them.
	 *
	 * MOVED HERE FROM `CataclysmDebuffTests.cpp` for issue #915, because the
	 * Void Splinter tests measure ticks too.
	 */
	inline void RunClock(UWorld* World, float Seconds, float Step = 0.05f)
	{
		const int32 Steps = FMath::CeilToInt(Seconds / Step);
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			++GFrameCounter;
			World->TimeSeconds += Step;
			World->GetTimerManager().Tick(Step);
		}
	}
}
