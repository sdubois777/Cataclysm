// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"

/**
 * Issue #2929, the owner, 2026-11-25, verbatim: "Correction, bleeds still tick, their magnitude increases against moving
 * targets though". So a bleed ticks on a target that stands still, and each tick deals double while the target moves. The
 * doubling is in `UCataclysmVitalAttributeSet`, where a tick lands. Until 2026-12-23 a bleed ticked only while its target
 * moved and stopped after four seconds of it (issue #918).
 *
 * THE BLEEDS ARE REAL AND SO ARE THEIR TICKS. Each is laid by `UCataclysmSkillEffects::ApplyDamageOverTime`, and the
 * world's clock is moved in steps of 0.05 s by `CataclysmTestWorld::RunClock`, which fires the engine's own period
 * timers and the creatures' own movement samples (`UCataclysmMovement::SampleStep`, every 0.25 s).
 *
 * A CREATURE IS MOVED BY BOTH MEANS THE GAME AND ITS TESTS USE, on every step, as
 * `CataclysmDotOnAMovingTargetTests.cpp` moves them: it is put 10 cm further along +Y, which the sampler reads as
 * walking (its threshold is 5 cm a sample), and it is told so with `NoteMovedMetres`. A creature standing is told
 * `NoteDidNotMove` on every step and is not moved. So the reading at a tick is the one the step set, whether or not a
 * sample falls inside the step. EACH TEST ASSERTS THE READING IT SET, as a set-up check.
 *
 * THE BLEEDS ARE LAID 1.1 S AFTER THE WORLD BEGINS, after every creature's first movement sample, which records
 * "standing" whatever it sees.
 *
 * THE APPLIER STANDS 20 M FROM EVERY CREATURE, so nothing depends on what a creature or the player's automatic attack
 * does at close range. Creatures stand 5 m apart.
 *
 * NO FIGURE ASSUMES A CREATURE'S DEFENCES. A figure is compared with another creature's, or with another tick on the
 * same creature, or is a count of hit notices.
 */
namespace CataclysmBleedMovementTest
{
	constexpr float M = 100.0f;

	/** One step of the clock, and how far a walking creature goes in it. */
	constexpr float StepSeconds = 0.05f;
	constexpr float StepCm = 10.0f;

	/** What every bleed and burn here states: ten a tick. */
	constexpr float PerTick = 10.0f;

	/** A player character on a player state at the origin: whoever lays the bleeds. */
	struct FBleedApplier
	{
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;

		explicit FBleedApplier(UWorld* World)
		{
			ACataclysmPlayerState* PlayerState = World->SpawnActor<ACataclysmPlayerState>();
			AbilitySystem = PlayerState ? PlayerState->GetCataclysmAbilitySystemComponent() : nullptr;
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (Character && PlayerState && AbilitySystem)
			{
				Character->SetPlayerState(PlayerState);
				Character->OnRep_PlayerState();
				AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(),
													   100000.0f);
				AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
			}
		}

		bool IsComplete() const { return Character && AbilitySystem; }
	};

	/** The ability system of this project's that a creature holds. */
	UCataclysmAbilitySystemComponent* BleedSystemOf(const AActor* Who)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Who));
	}

	/** A creature of the monsters' team standing here, with a thousand health, no regeneration and no shield. */
	ACataclysmEnemyCharacter* BleedCreatureAt(UWorld* World, const FVector& At)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(At, FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(1000.0f);
			// ONLY ONCE ITS ATTRIBUTE SETS ARE REGISTERED: writing before raises an engine ensure (see `SetHealth`).
			UCataclysmAbilitySystemComponent* System = BleedSystemOf(Made);
			if (System && System->HasAttributeSetForAttribute(UCataclysmVitalAttributeSet::GetHealthRegenAttribute()))
			{
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthRegenAttribute(), 0.0f);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), 0.0f);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(), 0.0f);
			}
		}
		return Made;
	}

	/** The health an actor holds, or nought for one that is gone. */
	float BleedHealthOf(const AActor* Who)
	{
		const UAbilitySystemComponent* System = IsValid(Who) ? UCataclysmTargeting::AbilitySystemOf(Who) : nullptr;
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : 0.0f;
	}

	/** Whether this actor carries this tag now. */
	bool CarriesTag(const AActor* Who, const FGameplayTag& Tag)
	{
		const UCataclysmAbilitySystemComponent* System = BleedSystemOf(Who);
		return System && System->HasMatchingGameplayTag(Tag);
	}

	/** Whether a creature reads as moving now. */
	bool BleedReadsAsMoving(const AActor* Who)
	{
		const UCataclysmAbilitySystemComponent* System = BleedSystemOf(Who);
		return System && System->IsMoving();
	}

	/**
	 * Runs `Seconds` of the clock in steps of 0.05 s: each of `Walking` is put 10 cm further along +Y and told it
	 * moved before each step, and each of `Standing` is told it did not. Answers what each creature lost, `Walking`
	 * first and then `Standing`, in the order given.
	 */
	TArray<float> PaceTheBled(UWorld* World, const TArray<ACataclysmEnemyCharacter*>& Walking,
							  const TArray<ACataclysmEnemyCharacter*>& Standing, float Seconds)
	{
		TArray<float> Before;
		for (const ACataclysmEnemyCharacter* One : Walking)
		{
			Before.Add(BleedHealthOf(One));
		}
		for (const ACataclysmEnemyCharacter* One : Standing)
		{
			Before.Add(BleedHealthOf(One));
		}
		const int32 Steps = FMath::RoundToInt(Seconds / StepSeconds);
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			for (ACataclysmEnemyCharacter* One : Walking)
			{
				if (UCataclysmAbilitySystemComponent* System = IsValid(One) ? BleedSystemOf(One) : nullptr)
				{
					One->SetActorLocation(One->GetActorLocation() + FVector(0.0f, StepCm, 0.0f));
					System->NoteMovedMetres(StepCm / M);
				}
			}
			for (ACataclysmEnemyCharacter* One : Standing)
			{
				if (UCataclysmAbilitySystemComponent* System = IsValid(One) ? BleedSystemOf(One) : nullptr)
				{
					System->NoteDidNotMove();
				}
			}
			CataclysmTestWorld::RunClock(World, StepSeconds, StepSeconds);
		}
		TArray<float> Lost;
		int32 Index = 0;
		for (const ACataclysmEnemyCharacter* One : Walking)
		{
			Lost.Add(Before[Index++] - BleedHealthOf(One));
		}
		for (const ACataclysmEnemyCharacter* One : Standing)
		{
			Lost.Add(Before[Index++] - BleedHealthOf(One));
		}
		return Lost;
	}

	/**
	 * The hit notices `UCataclysmCombatEvents` sends, counted by the character struck and by whether the blow granted
	 * a tag: a tick of a bleed grants the bleed's, a tick of a burn the burn's. A notice is what every listener for a
	 * blow taken hears, the combat log and the worn rows' events among them.
	 */
	struct FBleedNoticeCount
	{
		struct FOne
		{
			const AActor* Target = nullptr;
			FGameplayTagContainer Granted;
		};
		TArray<FOne> Heard;
		FDelegateHandle Handle;
		UCataclysmCombatEvents* Events = nullptr;

		explicit FBleedNoticeCount(UWorld* World)
		{
			Events = UCataclysmCombatEvents::In(World);
			if (Events)
			{
				Handle = Events->OnHit.AddLambda([this](const FCataclysmHitNotice& Notice)
				{
					FOne One;
					One.Target = Notice.Target;
					if (Notice.GrantedTags)
					{
						One.Granted = *Notice.GrantedTags;
					}
					Heard.Add(MoveTemp(One));
				});
			}
		}

		~FBleedNoticeCount()
		{
			if (Events)
			{
				Events->OnHit.Remove(Handle);
			}
		}

		/** How many notices said a blow granting `Tag` landed on `Target`. */
		int32 On(const AActor* Target, const FGameplayTag& Tag) const
		{
			int32 Count = 0;
			for (const FOne& One : Heard)
			{
				if (One.Target == Target && One.Granted.HasTag(Tag))
				{
					++Count;
				}
			}
			return Count;
		}
	};

	/** Where the creatures stand. The applier is at the origin. */
	const FVector BleedFirstAt(20.0f * M, 0.0f, 0.0f);
	const FVector BleedSecondAt(25.0f * M, 0.0f, 0.0f);
}

#define CATACLYSM_BLEED_MOVEMENT_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

/**
 * A CREATURE THAT STANDS STILL TAKES THE WHOLE OF ITS BLEED: ten a tick for 5 s, five ticks, each the same and more than
 * nothing, each announced; then the bleed is gone and takes no more. THE CONTROL: a second creature beside it, carrying no
 * bleed, loses nothing.
 */
CATACLYSM_BLEED_MOVEMENT_TEST(FCataclysmBleedStandingStillTest,
	"Cataclysm.Ailments.ABleedTicksForItsWholeTimeOnATargetStandingStill")
{
	using namespace CataclysmBleedMovementTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);

	const FGameplayTag Bleed = UCataclysmDebuffs::BleedTag();
	FBleedApplier Applier(World);
	ACataclysmEnemyCharacter* Bled = BleedCreatureAt(World, BleedFirstAt);
	ACataclysmEnemyCharacter* Control = BleedCreatureAt(World, BleedSecondAt);
	if (!TestTrue(TEXT("set-up: the bleed tag"), Bleed.IsValid())
		|| !TestTrue(TEXT("set-up: the applier"), Applier.IsComplete())
		|| !TestNotNull(TEXT("set-up: the bleeding creature"), Bled)
		|| !TestNotNull(TEXT("set-up: the control"), Control))
	{
		return false;
	}
	PaceTheBled(World, {}, {Bled, Control}, 1.1f);

	FBleedNoticeCount Notices(World);
	if (!TestNotNull(TEXT("set-up: the hit notices"), Notices.Events)
		|| !TestTrue(TEXT("set-up: the bleed is laid"),
			UCataclysmSkillEffects::ApplyDamageOverTime(Applier.Character, Bled, PerTick, 5.0f, Bleed,
														/*bScalesWithInstigator=*/false)))
	{
		return false;
	}

	// HALF A SECOND WITH NO TICK IN IT, then five windows of a second each holding one tick, and one more with none.
	PaceTheBled(World, {}, {Bled, Control}, 0.5f);
	TArray<float> Windows;
	for (int32 Window = 0; Window < 6; ++Window)
	{
		const TArray<float> Lost = PaceTheBled(World, {}, {Bled, Control}, 1.0f);
		Windows.Add(Lost[0]);
		TestEqual(FString::Printf(TEXT("control: the creature with no bleed lost nothing in window %d"), Window + 1),
				  Lost[1], 0.0f, 0.001f);
	}
	TestFalse(TEXT("set-up: the creature reads as standing at the end"), BleedReadsAsMoving(Bled));
	TestTrue(FString::Printf(TEXT("the first tick took health from the standing creature: %.3f"), Windows[0]),
			 Windows[0] > 0.0f);
	for (int32 Window = 1; Window < 5; ++Window)
	{
		TestEqual(FString::Printf(TEXT("tick %d took what the first did"), Window + 1), Windows[Window], Windows[0],
				  0.001f);
	}
	TestEqual(TEXT("and once its 5 s have run it takes no more"), Windows[5], 0.0f, 0.001f);
	TestEqual(TEXT("five of its ticks were announced"), Notices.On(Bled, Bleed), 5);
	TestFalse(TEXT("and it is gone"), CarriesTag(Bled, Bleed));
	return true;
}

/**
 * EACH TICK DEALS DOUBLE WHILE ITS TARGET MOVES, ASKED TICK BY TICK, AND MOVING NEVER STOPS IT. Two creatures each carry a
 * bleed of ten a tick for 8 s. The one stands throughout: it is the measure of a single tick. The other walks for five
 * ticks, stands for one and walks for two. It loses twice the measure in every window it walks, the fifth, seventh and
 * eighth among them, which the four seconds of movement stopped until 2026-12-23, and exactly the measure in the one it
 * stands.
 */
CATACLYSM_BLEED_MOVEMENT_TEST(FCataclysmBleedDoublesWhileMovingTest,
	"Cataclysm.Ailments.ABleedDealsDoubleAtEachTickItsTargetIsMovingAndDoesNotStop")
{
	using namespace CataclysmBleedMovementTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);

	const FGameplayTag Bleed = UCataclysmDebuffs::BleedTag();
	FBleedApplier Applier(World);
	ACataclysmEnemyCharacter* Walker = BleedCreatureAt(World, BleedFirstAt);
	ACataclysmEnemyCharacter* Stander = BleedCreatureAt(World, BleedSecondAt);
	if (!TestTrue(TEXT("set-up: the bleed tag"), Bleed.IsValid())
		|| !TestTrue(TEXT("set-up: the applier"), Applier.IsComplete())
		|| !TestNotNull(TEXT("set-up: the walker"), Walker)
		|| !TestNotNull(TEXT("set-up: the stander"), Stander))
	{
		return false;
	}
	PaceTheBled(World, {}, {Walker, Stander}, 1.1f);

	FBleedNoticeCount Notices(World);
	for (ACataclysmEnemyCharacter* One : {Walker, Stander})
	{
		if (!TestTrue(TEXT("set-up: the bleed is laid"),
				UCataclysmSkillEffects::ApplyDamageOverTime(Applier.Character, One, PerTick, 8.0f, Bleed,
															/*bScalesWithInstigator=*/false)))
		{
			return false;
		}
	}

	// HALF A SECOND WITH NO TICK IN IT, then eight windows of a second each holding one tick on each creature.
	PaceTheBled(World, {Walker}, {Stander}, 0.5f);
	for (int32 Window = 0; Window < 8; ++Window)
	{
		const bool bWalks = Window != 5;
		// `PaceTheBled` ANSWERS THE WALKING FIRST, and the walker is first of the standing too.
		const TArray<float> Lost = bWalks ? PaceTheBled(World, {Walker}, {Stander}, 1.0f)
										  : PaceTheBled(World, {}, {Walker, Stander}, 1.0f);
		TestEqual(FString::Printf(TEXT("set-up: the walker reads as it was told in window %d"), Window + 1),
				  BleedReadsAsMoving(Walker), bWalks);
		if (!TestTrue(FString::Printf(TEXT("control: tick %d took %.3f from the standing creature"), Window + 1, Lost[1]),
					  Lost[1] > 0.0f))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("tick %d took %.3f from the walker, %s"), Window + 1, Lost[0],
								  bWalks ? TEXT("double while it walks") : TEXT("the single figure while it stands")),
				  Lost[0], Lost[1] * (bWalks ? UCataclysmDebuffs::BleedDamageMultiplierWhileMoving : 1.0f), 0.01f);
	}
	TestEqual(TEXT("eight of the walker's ticks were announced"), Notices.On(Walker, Bleed), 8);
	TestFalse(TEXT("and once its 8 s have run, the bleed is gone"), CarriesTag(Walker, Bleed));
	return true;
}

#undef CATACLYSM_BLEED_MOVEMENT_TEST

#endif // WITH_DEV_AUTOMATION_TESTS
