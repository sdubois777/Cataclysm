// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmItem.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"

/**
 * FLAYING LASH'S SECOND CRACK, WAR-WHP-H-4, ruled by the coordinating session on 2026-12-10: "Your Flaying Lash cracks a
 * second time 0.4 seconds later for 50%-70% of its damage". `echo_hit_later` stores, when the hit is announced as
 * `hit_dealt`, the row's per cent of what that hit sent before defences (`HitBeingAnnouncedSent`), and
 * `UCataclysmAbilitySystemComponent::StrikeDueEchoes` strikes it as a direct blow when its delay has passed.
 *
 * Each test announces Flaying Lash's crack the way the player character does, by setting what the hit sent and raising
 * `hit_dealt` with the skill's tags (`CataclysmWarVowsV5aTests.cpp` tests Crossfire, which reads the same figure, this
 * way), so the first crack itself deals nothing and every loss measured is an echo's.
 *
 * AND PHANTOM BLADES' ECHO, `echo_strike_later`, which had no Unreal test until this file. Its blow is struck by the
 * same function this change edits, so the last test pins it as a per cent of weapon damage.
 *
 * Helper types and functions are named after the subject, so no unity build meets two of one name.
 */
namespace CataclysmEchoHitLaterTest
{
	/** Flaying Lash's tags, from `game/Data/WeaponSkills.csv`, Slot.Heavy among them. */
	const TCHAR* const EchoHitLaterSkillTags[] = {
		TEXT("Item.Weapon.Whip"), TEXT("Element.War"), TEXT("Type.Strike"), TEXT("Type.Melee"), TEXT("Slot.Heavy")};

	FGameplayTagContainer EchoHitLaterTags(std::initializer_list<const TCHAR*> Names)
	{
		FGameplayTagContainer Tags;
		for (const TCHAR* Name : Names)
		{
			const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(Name), /*ErrorIfNotFound=*/false);
			if (Tag.IsValid())
			{
				Tags.AddTag(Tag);
			}
		}
		return Tags;
	}

	FGameplayTagContainer FlayingLashTags()
	{
		FGameplayTagContainer Tags;
		for (const TCHAR* Name : EchoHitLaterSkillTags)
		{
			Tags.AppendTags(EchoHitLaterTags({Name}));
		}
		return Tags;
	}

	/** The row as the generator writes it: 60 per cent of what the hit sent, 0.4 seconds later, scoped to the skill. */
	FCataclysmPoolAction EchoHitLaterRow(const FGameplayTagContainer& Scope)
	{
		FCataclysmPoolAction Row;
		Row.Event = FName(TEXT("hit_dealt"));
		Row.Percent = 60.0f;
		Row.EventValue = 0.4f;
		Row.RequiredTags = Scope;
		Row.bEchoHitLater = true;
		Row.TriggerKey = FName(TEXT("EchoHitLater:flaying-lash"));
		return Row;
	}

	/** A possessed player at the origin. */
	struct FEchoHitLaterPlayer
	{
		explicit FEchoHitLaterPlayer(UWorld* World)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Character)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			System = State->GetCataclysmAbilitySystemComponent();
			if (System)
			{
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
			}
		}
		bool IsUsable() const { return Character && System; }

		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** A creature on the monsters' side at `Where`, with 100,000 health and no armour. */
	ACataclysmEnemyCharacter* EchoHitLaterCreatureAt(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(100000.0f);
			Made->SetArmour(0.0f);
		}
		return Made;
	}

	float EchoHitLaterHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	/** Pins the critical strike roll for one test (100: never critical) and puts it back. */
	struct FEchoHitLaterPinnedCritRoll
	{
		explicit FEchoHitLaterPinnedCritRoll(float Roll)
			: Variable(IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.CritRoll")))
		{
			if (Variable)
			{
				Variable->Set(Roll, ECVF_SetByConsole);
			}
		}
		~FEchoHitLaterPinnedCritRoll()
		{
			if (Variable)
			{
				Variable->Set(-1.0f, ECVF_SetByConsole);
			}
		}
		IConsoleVariable* Variable = nullptr;
	};

	/**
	 * One fight: a world that has begun play, the player, the creature the crack is struck at 3 m north, and a second
	 * creature 10 m south for the reference blows. The world's clock is moved by `Step`, which runs the timed grants as
	 * the game's tick does.
	 */
	struct FEchoHitLaterFight
	{
		FEchoHitLaterFight()
			: World(CataclysmTestWorld::MakeWorldThatHasBegunPlay())
		{
			if (!World)
			{
				return;
			}
			Player = MakeUnique<FEchoHitLaterPlayer>(World);
			Struck = EchoHitLaterCreatureAt(World, FVector(0.0f, 300.0f, 0.0f));
			Reference = EchoHitLaterCreatureAt(World, FVector(0.0f, -1000.0f, 0.0f));
			Began = World->TimeSeconds;
			Tags = FlayingLashTags();
		}
		~FEchoHitLaterFight()
		{
			Player.Reset();
			if (World)
			{
				World->DestroyWorld(false);
			}
		}
		bool IsUsable() const
		{
			return World && Player && Player->IsUsable() && Struck && Reference && Tags.Num() == 5;
		}

		/** Flaying Lash's crack, announced as the player character announces a hit that sent `Sent`. */
		void Crack(float Sent, int32 Critical = 0) const
		{
			const float WasSent = Player->System->SetHitBeingAnnouncedSent(Sent);
			const int32 WasCritical = Player->System->SetHitBeingAnnouncedCritical(Critical);
			Player->System->ActOnEvent(FName(TEXT("hit_dealt")), &Tags, /*EventAmount=*/Sent, /*bLanded=*/true, Struck);
			Player->System->SetHitBeingAnnouncedCritical(WasCritical);
			Player->System->SetHitBeingAnnouncedSent(WasSent);
		}

		/** The clock moved to `Seconds` after the fight began, and the timed grants run. */
		void Step(float Seconds) const
		{
			World->TimeSeconds = Began + Seconds;
			Player->System->StepTimedGrants();
		}

		/** What the struck creature has lost so far. */
		float Lost() const { return 100000.0f - EchoHitLaterHealthOf(Struck); }

		/**
		 * What the reference creature loses to a direct blow of `Sent` carrying the echo's own delivery, struck with
		 * no row held, so it starts no echo of its own.
		 */
		float ReferenceDirectBlow(float Sent) const
		{
			Player->System->SetPoolActions({});
			FCataclysmHitDelivery Delivery;
			Delivery.bIsARowsAnswerToAnEvent = true;
			Delivery.bCannotLeech = true;
			Delivery.bCannotBeRetaliatedAgainst = true;
			const float Before = EchoHitLaterHealthOf(Reference);
			UCataclysmSkillEffects::ApplyDirectDamage(Player->Character, Reference, Sent, Delivery);
			return Before - EchoHitLaterHealthOf(Reference);
		}

		UWorld* World = nullptr;
		TUniquePtr<FEchoHitLaterPlayer> Player;
		ACataclysmEnemyCharacter* Struck = nullptr;
		ACataclysmEnemyCharacter* Reference = nullptr;
		double Began = 0.0;
		FGameplayTagContainer Tags;
	};
}

#define CATACLYSM_ECHO_HIT_LATER_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_ECHO_HIT_LATER_TEST(FCataclysmEchoHitLaterShareTest,
	"Cataclysm.EchoHitLater.ItStrikesAgainForItsShareOfWhatTheHitSent")
{
	using namespace CataclysmEchoHitLaterTest;
	// A CRACK THAT SENT 1,000, with the row at 60: after the delay the creature loses what a direct blow of 600 with the
	// echo's delivery loses, measured on a second creature. THE CONTROLS: with no row, and with the row scoped to the
	// whip's special slot, the same crack strikes nothing again.
	FEchoHitLaterFight Fight;
	if (!TestTrue(TEXT("set-up: a world, a player, two creatures and Flaying Lash's five tags"), Fight.IsUsable()))
	{
		return false;
	}
	const FEchoHitLaterPinnedCritRoll NeverCritical(100.0f);

	Fight.Player->System->SetPoolActions({});
	Fight.Crack(1000.0f);
	Fight.Step(1.0f);
	TestEqual(TEXT("control: with no row, nothing is struck again"), Fight.Lost(), 0.0f, 0.01f);

	Fight.Player->System->SetPoolActions({EchoHitLaterRow(EchoHitLaterTags(
		{TEXT("Item.Weapon.Whip"), TEXT("Element.War"), TEXT("Slot.Special")}))});
	Fight.Crack(1000.0f);
	Fight.Step(2.0f);
	TestEqual(TEXT("control: with the row scoped to the whip's special slot, nothing is struck again"), Fight.Lost(),
			  0.0f, 0.01f);

	Fight.Player->System->SetPoolActions({EchoHitLaterRow(EchoHitLaterTags(
		{TEXT("Item.Weapon.Whip"), TEXT("Element.War"), TEXT("Slot.Heavy")}))});
	Fight.Crack(1000.0f);
	Fight.Step(3.0f);
	const float Echo = Fight.Lost();
	const float Expected = Fight.ReferenceDirectBlow(600.0f);
	TestTrue(TEXT("set-up: a direct blow of 600 takes health"), Expected > 0.0f);
	TestEqual(TEXT("the echo takes what a direct blow of 60% of the 1,000 sent takes"), Echo, Expected, 0.5f);
	return true;
}

CATACLYSM_ECHO_HIT_LATER_TEST(FCataclysmEchoHitLaterCriticalTest,
	"Cataclysm.EchoHitLater.ItCopiesItsHitsCriticalStrike")
{
	using namespace CataclysmEchoHitLaterTest;
	// RULED 2026-12-10 (J1c): the echo of a critical crack is a certain critical strike, and the echo of a plain crack
	// cannot be one. With the roll pinned NEVER to crit, the echo of a critical crack still takes what a direct blow of
	// 600 that the roll made critical takes. With the roll pinned ALWAYS to crit, the echo of a plain crack takes only
	// what a plain direct blow of 600 takes. THE SET-UP CHECK: a critical blow takes more than a plain one, so the two
	// halves can be told apart. The player is given a critical strike chance of 50, because a direct blow names no
	// skill and the attribute starts at nought (`InitCritChance(0.0f)`): at nought no roll crits, and the second half
	// could not fail.
	FEchoHitLaterFight Fight;
	if (!TestTrue(TEXT("set-up: a world, a player, two creatures and Flaying Lash's five tags"), Fight.IsUsable()))
	{
		return false;
	}
	Fight.Player->System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 50.0f);
	float CriticalEcho = 0.0f;
	{
		const FEchoHitLaterPinnedCritRoll NeverCritical(100.0f);
		Fight.Player->System->SetPoolActions({EchoHitLaterRow(EchoHitLaterTags({TEXT("Slot.Heavy")}))});
		Fight.Crack(1000.0f, /*Critical=*/1);
		Fight.Step(1.0f);
		CriticalEcho = Fight.Lost();
	}
	float PlainEcho = 0.0f;
	{
		const FEchoHitLaterPinnedCritRoll AlwaysCritical(0.0f);
		Fight.Player->System->SetPoolActions({EchoHitLaterRow(EchoHitLaterTags({TEXT("Slot.Heavy")}))});
		Fight.Crack(1000.0f, /*Critical=*/0);
		Fight.Step(2.0f);
		PlainEcho = Fight.Lost() - CriticalEcho;
	}
	float RolledCritical = 0.0f;
	{
		const FEchoHitLaterPinnedCritRoll AlwaysCritical(0.0f);
		RolledCritical = Fight.ReferenceDirectBlow(600.0f);
	}
	float Plain = 0.0f;
	{
		const FEchoHitLaterPinnedCritRoll NeverCritical(100.0f);
		Plain = Fight.ReferenceDirectBlow(600.0f);
	}
	if (!TestTrue(TEXT("set-up: a direct blow of 600 the roll made critical takes more than a plain one"),
				  Plain > 0.0f && RolledCritical > Plain + 1.0f))
	{
		return false;
	}
	TestEqual(TEXT("the echo of a critical crack is critical, though the roll never crits"), CriticalEcho,
			  RolledCritical, 0.5f);
	TestEqual(TEXT("the echo of a plain crack is plain, though the roll always crits"), PlainEcho, Plain, 0.5f);
	return true;
}

CATACLYSM_ECHO_HIT_LATER_TEST(FCataclysmEchoHitLaterChargeTest,
	"Cataclysm.EchoHitLater.AnEchoSpendsNoHeldCriticalStrike")
{
	using namespace CataclysmEchoHitLaterTest;
	// A HELD CHAIN EXECUTION CHARGE, "your next hit is a critical strike" (`next_hit_critical`, granted here by a dodge
	// with no time limit), is not the echo's to spend: the echo of a critical crack is critical by its own delivery, and
	// the echo of a plain crack cannot be critical. After both echoes the player still holds the charge. THE CONTROL: a
	// direct blow of the player's own then spends it.
	FEchoHitLaterFight Fight;
	if (!TestTrue(TEXT("set-up: a world, a player, two creatures and Flaying Lash's five tags"), Fight.IsUsable()))
	{
		return false;
	}
	const FEchoHitLaterPinnedCritRoll NeverCritical(100.0f);
	FCataclysmPoolAction Chain;
	Chain.Event = FName(TEXT("dodge"));
	Chain.Percent = 0.0f;
	Chain.bNextHitCritical = true;
	Chain.TriggerKey = FName(TEXT("EchoHitLater:chain-execution"));
	Fight.Player->System->SetPoolActions({EchoHitLaterRow(EchoHitLaterTags({TEXT("Slot.Heavy")})), Chain});
	Fight.Player->System->ActOnEvent(FName(TEXT("dodge")));
	if (!TestEqual(TEXT("set-up: the dodge gives one charge"), Fight.Player->System->NextHitCriticalChargesHeld(), 1))
	{
		return false;
	}
	Fight.Crack(1000.0f, /*Critical=*/1);
	Fight.Step(1.0f);
	TestTrue(TEXT("set-up: the critical crack's echo is struck"), Fight.Lost() > 0.0f);
	TestEqual(TEXT("the echo of a critical crack leaves the charge held"),
			  Fight.Player->System->NextHitCriticalChargesHeld(), 1);
	Fight.Crack(1000.0f, /*Critical=*/0);
	Fight.Step(2.0f);
	TestEqual(TEXT("the echo of a plain crack leaves the charge held"),
			  Fight.Player->System->NextHitCriticalChargesHeld(), 1);
	Fight.ReferenceDirectBlow(600.0f);
	TestEqual(TEXT("control: a direct blow of the player's spends it"),
			  Fight.Player->System->NextHitCriticalChargesHeld(), 0);
	return true;
}

CATACLYSM_ECHO_HIT_LATER_TEST(FCataclysmEchoHitLaterDelayTest,
	"Cataclysm.EchoHitLater.ItWaitsItsDelay")
{
	using namespace CataclysmEchoHitLaterTest;
	// THE ROW'S 0.4 SECONDS: nothing at 0.39 seconds after the crack, the echo by 0.401.
	FEchoHitLaterFight Fight;
	if (!TestTrue(TEXT("set-up: a world, a player, two creatures and Flaying Lash's five tags"), Fight.IsUsable()))
	{
		return false;
	}
	const FEchoHitLaterPinnedCritRoll NeverCritical(100.0f);
	Fight.Player->System->SetPoolActions({EchoHitLaterRow(EchoHitLaterTags({TEXT("Slot.Heavy")}))});
	Fight.Step(0.0f);
	Fight.Crack(1000.0f);
	Fight.Step(0.0f);
	TestEqual(TEXT("nothing is struck at once"), Fight.Lost(), 0.0f, 0.01f);
	Fight.Step(0.39f);
	TestEqual(TEXT("nothing is struck 0.39 seconds later"), Fight.Lost(), 0.0f, 0.01f);
	Fight.Step(0.401f);
	TestTrue(TEXT("the echo is struck by 0.401 seconds later"), Fight.Lost() > 0.0f);
	return true;
}

CATACLYSM_ECHO_HIT_LATER_TEST(FCataclysmEchoHitLaterOnceTest,
	"Cataclysm.EchoHitLater.TheEchoIsStruckOnceAndMakesNoEchoOfItsOwn")
{
	using namespace CataclysmEchoHitLaterTest;
	// ONE CRACK, ONE ECHO. The echo is a blow of the player's, and a blow of the player's is announced as `hit_dealt`;
	// it is struck at depth one and marked, so it raises no row and makes no echo. After it, five more seconds of steps
	// take nothing more.
	FEchoHitLaterFight Fight;
	if (!TestTrue(TEXT("set-up: a world, a player, two creatures and Flaying Lash's five tags"), Fight.IsUsable()))
	{
		return false;
	}
	const FEchoHitLaterPinnedCritRoll NeverCritical(100.0f);
	Fight.Player->System->SetPoolActions({EchoHitLaterRow(EchoHitLaterTags({TEXT("Slot.Heavy")}))});
	Fight.Crack(1000.0f);
	Fight.Step(0.5f);
	const float AfterTheEcho = Fight.Lost();
	TestTrue(TEXT("set-up: the echo is struck"), AfterTheEcho > 0.0f);
	for (float Seconds = 1.0f; Seconds <= 6.0f; Seconds += 0.5f)
	{
		Fight.Step(Seconds);
	}
	TestEqual(TEXT("nothing more is struck after the echo"), Fight.Lost(), AfterTheEcho, 0.01f);
	return true;
}

CATACLYSM_ECHO_HIT_LATER_TEST(FCataclysmEchoHitLaterNothingSentTest,
	"Cataclysm.EchoHitLater.AHitThatSentNothingMakesNoEcho")
{
	using namespace CataclysmEchoHitLaterTest;
	// WHAT THE PLAYER CHARACTER ANNOUNCES FOR A DAMAGE OVER TIME TICK, A RETALIATION PAYMENT AND A MINION'S OWN BLOW:
	// a hit that sent nought (`ACataclysmPlayerCharacter`, `bAHitThatMayBeRepeated`). So Flaying Lash's bleed ticks make
	// no echo. THE CONTROL: the same row echoes a crack that sent 1,000.
	FEchoHitLaterFight Fight;
	if (!TestTrue(TEXT("set-up: a world, a player, two creatures and Flaying Lash's five tags"), Fight.IsUsable()))
	{
		return false;
	}
	const FEchoHitLaterPinnedCritRoll NeverCritical(100.0f);
	Fight.Player->System->SetPoolActions({EchoHitLaterRow(EchoHitLaterTags({TEXT("Slot.Heavy")}))});
	Fight.Crack(0.0f);
	Fight.Step(1.0f);
	TestEqual(TEXT("a hit that sent nothing is not struck again"), Fight.Lost(), 0.0f, 0.01f);
	Fight.Crack(1000.0f);
	Fight.Step(2.0f);
	TestTrue(TEXT("control: a crack that sent 1,000 is"), Fight.Lost() > 0.0f);
	return true;
}

CATACLYSM_ECHO_HIT_LATER_TEST(FCataclysmEchoHitLaterDeadTest,
	"Cataclysm.EchoHitLater.ADeadTargetIsNotStruck")
{
	using namespace CataclysmEchoHitLaterTest;
	// THE CREATURE MARKED DEAD BEFORE THE DELAY ENDS, with its health left as it was, so a blow would still show: the
	// echo is not struck (`StrikeDueEchoes` passes over a dead target, as it does for Phantom Blades' echo). THE CONTROL:
	// with the mark taken off, the next crack's echo is.
	FEchoHitLaterFight Fight;
	if (!TestTrue(TEXT("set-up: a world, a player, two creatures and Flaying Lash's five tags"), Fight.IsUsable()))
	{
		return false;
	}
	UAbilitySystemComponent* Creature = UCataclysmTargeting::AbilitySystemOf(Fight.Struck);
	const FGameplayTag Dead = UCataclysmSkillEffects::DeadTag();
	if (!TestTrue(TEXT("set-up: the creature has an ability system and the dead tag is known"),
				  Creature && Dead.IsValid()))
	{
		return false;
	}
	const FEchoHitLaterPinnedCritRoll NeverCritical(100.0f);
	Fight.Player->System->SetPoolActions({EchoHitLaterRow(EchoHitLaterTags({TEXT("Slot.Heavy")}))});
	Fight.Crack(1000.0f);
	Creature->AddLooseGameplayTag(Dead);
	Fight.Step(1.0f);
	TestEqual(TEXT("a target dead when the echo comes due is not struck"), Fight.Lost(), 0.0f, 0.01f);
	Creature->RemoveLooseGameplayTag(Dead);
	Fight.Crack(1000.0f);
	Fight.Step(2.0f);
	TestTrue(TEXT("control: the same creature alive is struck"), Fight.Lost() > 0.0f);
	return true;
}

CATACLYSM_ECHO_HIT_LATER_TEST(FCataclysmEchoHitLaterPhantomBladesTest,
	"Cataclysm.EchoHitLater.PhantomBladesEchoIsStillAPerCentOfWeaponDamage")
{
	using namespace CataclysmEchoHitLaterTest;
	// PHANTOM BLADES' `echo_strike_later` AT 50: the crack sent 1,000, and the echo takes what a hit at 50% of weapon
	// damage with the skill's tags takes, measured on the second creature. Not 50% of the 1,000, which is what the new
	// kind of echo would strike: THE CONTROL, a direct blow of 500, takes a different amount.
	FEchoHitLaterFight Fight;
	if (!TestTrue(TEXT("set-up: a world, a player, two creatures and Flaying Lash's five tags"), Fight.IsUsable()))
	{
		return false;
	}
	const FEchoHitLaterPinnedCritRoll NeverCritical(100.0f);
	FCataclysmPoolAction PhantomBlades;
	PhantomBlades.Event = FName(TEXT("hit_dealt"));
	PhantomBlades.Percent = 50.0f;
	PhantomBlades.EventValue = 0.4f;
	PhantomBlades.RequiredTags = EchoHitLaterTags({TEXT("Type.Melee")});
	PhantomBlades.bEchoStrikeLater = true;
	PhantomBlades.TriggerKey = FName(TEXT("EchoHitLater:phantom-blades"));
	Fight.Player->System->SetPoolActions({PhantomBlades});
	Fight.Crack(1000.0f);
	Fight.Step(1.0f);
	const float Echo = Fight.Lost();
	TestTrue(TEXT("set-up: the echo is struck"), Echo > 0.0f);

	Fight.Player->System->SetPoolActions({});
	FCataclysmHitDelivery Delivery;
	Delivery.bIsARowsAnswerToAnEvent = true;
	const float Before = EchoHitLaterHealthOf(Fight.Reference);
	UCataclysmSkillEffects::ApplyHit(Fight.Player->Character, Fight.Reference, 50.0f, Fight.Tags, Delivery);
	const float WeaponHit = Before - EchoHitLaterHealthOf(Fight.Reference);
	TestEqual(TEXT("the echo takes what a hit at 50% of weapon damage takes"), Echo, WeaponHit, 0.5f);
	TestTrue(TEXT("control: and not what a direct blow of 50% of the 1,000 sent takes"),
			 FMath::Abs(Echo - Fight.ReferenceDirectBlow(500.0f)) > 1.0f);
	return true;
}

CATACLYSM_ECHO_HIT_LATER_TEST(FCataclysmEchoHitLaterWornRowTest,
	"Cataclysm.EchoHitLater.TheWornRowStrikesTheCrackAgainAtSeventyPerCent")
{
	using namespace CataclysmEchoHitLaterTest;
	// THE REAL ROW, WORN: a helm carrying "Your Flaying Lash cracks a second time 0.4 seconds later for 50%-70% of its
	// damage" (WAR-WHP-H-4), its actions taken by the walk equipping an item takes, from the generated tables, so at the
	// top of its range. A crack that sent 1,000 strikes nothing at 0.3 seconds, and then what a direct blow of 700 takes.
	// THIS IS NOT A DROP ROLL: it puts the row on the item by name, so the random pick of a rolled item, which reads the
	// positive table by weight for every row alike, is not exercised here.
	FEchoHitLaterFight Fight;
	if (!TestTrue(TEXT("set-up: a world, a player, two creatures and Flaying Lash's five tags"), Fight.IsUsable()))
	{
		return false;
	}
	const FEchoHitLaterPinnedCritRoll NeverCritical(100.0f);

	FCataclysmItem Helm;
	Helm.Base = FName(TEXT("Head_Helm"));
	FCataclysmRolledEnchantment Rolled;
	Rolled.Positive = FName(TEXT("Positive_Your_Flaying_Lash_cracks_a_second_time_0_4_secon"));
	Rolled.Negative = FName(TEXT("Negative_Can_t_use_a_basic_attack"));
	Helm.Enchantments.Add(Rolled);
	Helm.EnchantmentCount = 1;
	TMap<FName, TArray<FCataclysmStatModifier>> Totals;
	TArray<FCataclysmPoolAction> Actions;
	UCataclysmItemModifiers::AccumulateEnchantmentsInto(Totals, {Helm}, UCataclysmItemModifiers::LoadEnchantmentEffectTable(),
		UCataclysmDropRoll::LoadPositiveEnchantmentTable(), UCataclysmDropRoll::LoadNegativeEnchantmentTable(), &Actions);
	if (!TestEqual(TEXT("set-up: the worn row gives one action"), Actions.Num(), 1))
	{
		return false;
	}
	Fight.Player->System->SetPoolActions(TArray<FCataclysmPoolAction>(Actions));

	Fight.Crack(1000.0f);
	Fight.Step(0.3f);
	TestEqual(TEXT("nothing is struck again 0.3 seconds later"), Fight.Lost(), 0.0f, 0.01f);
	Fight.Step(1.0f);
	const float Expected = Fight.ReferenceDirectBlow(700.0f);
	TestTrue(TEXT("set-up: a direct blow of 700 takes health"), Expected > 0.0f);
	TestEqual(TEXT("the echo takes what a direct blow of 70% of the 1,000 sent takes"), Fight.Lost(), Expected, 0.5f);
	return true;
}

/**
 * Issue #3258, ruled by the coordinating session 2026-12-11 (Option 2): a critical crack's echo is struck at the
 * multiplier the crack was dealt at, carried to it, and not asked again for the echo's direct blow. A direct blow is
 * not marked melee, so asking again misses every `crit_multiplier` row scoped to `Type.Melee`: the Berserker's
 * trunk_005, crit_001, crit_003 and twoh_015.
 *
 * The player is given a critical strike chance of 50 and a multiplier of 150, plus `Bonus` flat scoped to `Type.Melee`
 * when above nought, the shape of those four rows.
 */
namespace CataclysmEchoHitLaterTest
{
	void GiveEchoHitLaterCriticalLines(UCataclysmAbilitySystemComponent* System, float Bonus)
	{
		System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 50.0f);
		TMap<FName, FCataclysmStatInputs> Lines;
		Lines.FindOrAdd(FName(TEXT("crit_chance"))).Base = 50.0f;
		FCataclysmStatInputs& Multiplier = Lines.FindOrAdd(FName(TEXT("crit_multiplier")));
		Multiplier.Base = 150.0f;
		if (Bonus > 0.0f)
		{
			FCataclysmStatModifier Melee;
			Melee.Bucket = ECataclysmStatBucket::Flat;
			Melee.Source = ECataclysmModifierSource::Enchantment;
			Melee.Value = Bonus;
			Melee.RequiredTags = EchoHitLaterTags({TEXT("Type.Melee")});
			Multiplier.Modifiers = {Melee};
		}
		System->SetStatInputs(MoveTemp(Lines));
	}

	/**
	 * A real Flaying Lash crack at the struck creature, at 100% of weapon damage, announced by the game as any hit is,
	 * so the echo is queued from the hit's own notice. Returns what the crack took; `OutEcho` is what its echo took.
	 *
	 * THE DELIVERY NAMES FLAYING LASH'S TAGS, because no skill object is handed in: with none, the hit notice names no
	 * tags (`UCataclysmCombatEvents`, `Notice.SkillTags`), and the echo row, scoped to `Slot.Heavy`, matches nothing.
	 * The first window of #3258 measured exactly that: both tests built on this found the crack landed and no echo.
	 * `SkillTagsWithNoSkill` is how a projectile whose firing skill has gone names its tags on the same notice.
	 */
	float EchoHitLaterRealCrack(const FEchoHitLaterFight& Fight, float StepTo, float& OutEcho)
	{
		const float Before = Fight.Lost();
		FCataclysmHitDelivery Delivery;
		Delivery.SkillTagsWithNoSkill = &Fight.Tags;
		UCataclysmSkillEffects::ApplyHit(Fight.Player->Character, Fight.Struck, 100.0f, Fight.Tags, Delivery);
		const float Crack = Fight.Lost() - Before;
		Fight.Step(StepTo);
		OutEcho = Fight.Lost() - Before - Crack;
		return Crack;
	}
}

CATACLYSM_ECHO_HIT_LATER_TEST(FCataclysmEchoHitLaterCarriedMultiplierTest,
	"Cataclysm.EchoHitLater.ACriticalCracksEchoIsStruckAtTheCracksWholeMultiplier")
{
	using namespace CataclysmEchoHitLaterTest;
	// THE PLAYER HOLDS 60 FLAT CRITICAL MULTIPLIER SCOPED TO MELEE, the shape of the Berserker's melee rows, and every
	// roll crits. A real crack is dealt at 210, which the row reaches, and its echo at 60% of what it sent: so the echo
	// takes 60% of what the crack took. Asked again for the echo's direct blow, the multiplier would be 150 and the echo
	// 60% x 150 / 210, about 43%, of the crack. THE SET-UP: the row reaches the crack, which takes more than the same
	// crack without it.
	FEchoHitLaterFight Fight;
	if (!TestTrue(TEXT("set-up: a world, a player, two creatures and Flaying Lash's five tags"), Fight.IsUsable()))
	{
		return false;
	}
	const FEchoHitLaterPinnedCritRoll AlwaysCritical(0.0f);

	GiveEchoHitLaterCriticalLines(Fight.Player->System, 0.0f);
	Fight.Player->System->SetPoolActions({EchoHitLaterRow(EchoHitLaterTags({TEXT("Slot.Heavy")}))});
	float PlainEcho = 0.0f;
	const float PlainCrack = EchoHitLaterRealCrack(Fight, 1.0f, PlainEcho);

	GiveEchoHitLaterCriticalLines(Fight.Player->System, 60.0f);
	Fight.Player->System->SetPoolActions({EchoHitLaterRow(EchoHitLaterTags({TEXT("Slot.Heavy")}))});
	float MeleeEcho = 0.0f;
	const float MeleeCrack = EchoHitLaterRealCrack(Fight, 2.0f, MeleeEcho);

	if (!TestTrue(*FString::Printf(TEXT("set-up: the melee row reaches the crack: %.2f against %.2f without it"),
								   MeleeCrack, PlainCrack),
				  PlainCrack > 0.0f && MeleeCrack > PlainCrack * 1.3f))
	{
		return false;
	}
	TestEqual(*FString::Printf(TEXT("**the echo takes 60%% of what the critical crack took, the melee row included: "
									"%.2f of %.2f**"),
							   MeleeEcho, MeleeCrack),
			  MeleeEcho, MeleeCrack * 0.6f, 0.5f);
	return true;
}

CATACLYSM_ECHO_HIT_LATER_TEST(FCataclysmEchoHitLaterCarriedMultiplierControlTest,
	"Cataclysm.EchoHitLater.WithNoMeleeRowTheEchoAndTheCrackShareTheBaseMultiplier")
{
	using namespace CataclysmEchoHitLaterTest;
	// THE CONTROL FOR THE TEST ABOVE: with no melee row, a critical crack and its echo are both dealt at 150, so the
	// echo takes 60% of what the crack took before and after #3258 alike. It shows the crack and the echo meet the same
	// defences on this creature, so the 60% above is the multiplier's doing. AND A PLAIN CRACK'S ECHO, with the roll
	// pinned never to crit, takes 60% of the plain crack: it carries no multiplier.
	FEchoHitLaterFight Fight;
	if (!TestTrue(TEXT("set-up: a world, a player, two creatures and Flaying Lash's five tags"), Fight.IsUsable()))
	{
		return false;
	}
	GiveEchoHitLaterCriticalLines(Fight.Player->System, 0.0f);
	Fight.Player->System->SetPoolActions({EchoHitLaterRow(EchoHitLaterTags({TEXT("Slot.Heavy")}))});
	float CriticalEcho = 0.0f;
	float CriticalCrack = 0.0f;
	{
		const FEchoHitLaterPinnedCritRoll AlwaysCritical(0.0f);
		CriticalCrack = EchoHitLaterRealCrack(Fight, 1.0f, CriticalEcho);
	}
	float PlainEcho = 0.0f;
	float PlainCrack = 0.0f;
	{
		const FEchoHitLaterPinnedCritRoll NeverCritical(100.0f);
		PlainCrack = EchoHitLaterRealCrack(Fight, 2.0f, PlainEcho);
	}
	if (!TestTrue(TEXT("set-up: the critical crack takes more than the plain one"),
				  PlainCrack > 0.0f && CriticalCrack > PlainCrack * 1.3f))
	{
		return false;
	}
	TestEqual(TEXT("with no melee row, a critical crack's echo takes 60% of it"), CriticalEcho, CriticalCrack * 0.6f,
			  0.5f);
	TestEqual(TEXT("and a plain crack's echo takes 60% of it"), PlainEcho, PlainCrack * 0.6f, 0.5f);
	return true;
}

CATACLYSM_ECHO_HIT_LATER_TEST(FCataclysmEchoHitLaterNotMeleeTest,
	"Cataclysm.EchoHitLater.TheEchoIsNotAMeleeHitOnTheCreatureItStrikes")
{
	using namespace CataclysmEchoHitLaterTest;
	// #3258 WAS RULED SO THE ECHO STAYS UNMARKED (Option 2): of the readers of the melee mark, the creature's record of
	// a melee hit taken is the one checked here. A critical crack announced with no blow of its own, so only the echo
	// strikes, leaves the creature with no melee hit taken. THE CONTROL: a real melee hit of the player's records one.
	FEchoHitLaterFight Fight;
	if (!TestTrue(TEXT("set-up: a world, a player, two creatures and Flaying Lash's five tags"), Fight.IsUsable()))
	{
		return false;
	}
	const UCataclysmAbilitySystemComponent* Creature =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Fight.Struck));
	if (!TestNotNull(TEXT("set-up: the creature has the game's ability system"), Creature))
	{
		return false;
	}
	const FEchoHitLaterPinnedCritRoll NeverCritical(100.0f);
	Fight.Player->System->SetPoolActions({EchoHitLaterRow(EchoHitLaterTags({TEXT("Slot.Heavy")}))});
	Fight.Crack(1000.0f, /*Critical=*/1);
	Fight.Step(1.0f);
	TestTrue(TEXT("set-up: the echo is struck"), Fight.Lost() > 0.0f);
	TestEqual(TEXT("the echo is not recorded as a melee hit taken"), Creature->SecondsSinceMeleeHitTaken(), -1.0f);

	Fight.Player->System->SetPoolActions({});
	FCataclysmHitDelivery Delivery;
	UCataclysmSkillEffects::ApplyHit(Fight.Player->Character, Fight.Struck, 100.0f, Fight.Tags, Delivery);
	TestTrue(TEXT("control: a real melee hit is"), Creature->SecondsSinceMeleeHitTaken() >= 0.0f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
