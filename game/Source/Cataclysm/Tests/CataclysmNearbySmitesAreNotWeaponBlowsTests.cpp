// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"

/**
 * THE TWO SMITES SIZED BY THE WEARER ARE NOT THE WEAPON'S OWN BLOW. The coordinating session's judgement under the
 * owner's delegation, 2026-12-05: every blow `ActOnNearby` sends that is not the weapon's own swing carries no weapon
 * sub-type and is never a critical strike (and never a leech, and never retaliated against). Played from the War
 * trees' own rows, read from `PassiveEffects.csv` through the passive allocation:
 *
 * - The Inevitable (`Bulwark_keystone_jg_t3`), `smite_nearby_of_max_health` every second from 10 seconds into a
 *   combat: 1% of the wearer's maximum health on every enemy within 4 metres.
 * - Wrathful Presence (`Bulwark_keystone_tw_t3`), `smite_nearby_of_recent_damage_taken` every second: 5% of the damage
 *   the wearer took in the last 5 seconds on every enemy within 4 metres, or the retaliation radius if larger.
 *
 * The wearer wields a Greataxe, which is Slashing: "Slashing | 10% more damage vs. HP". Each test's control is the same
 * wearer's plain direct blow of 100 on a reference creature, read last because it is a hit dealt.
 *
 * THE CLOCK IS STEPPED BY HAND, as `Cataclysm.Cleanse.*` steps it: the world's time is moved a second at a time, a hit
 * dealt is noted so the combat holds, and the timed rows are stepped. Nothing else ticks.
 *
 * Helper types and functions are named after the subject, so no unity build meets two of one name.
 */
namespace CataclysmNearbySmitesNotWeaponBlowsTest
{
	constexpr float NearbySmitesNotWeaponBlowsMetre = 100.0f;

	/** A creature on the monsters' side at (X, Y) metres, with no defences, no attack and 100,000 health. */
	ACataclysmEnemyCharacter* NearbySmitesNotWeaponBlowsCreatureAt(UWorld* World, float X, float Y)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector(X * NearbySmitesNotWeaponBlowsMetre, Y * NearbySmitesNotWeaponBlowsMetre, 0.0f), FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(100000.0f);
			Made->SetArmour(0.0f);
			Made->SetAttackDamage(0.0f);
			UAbilitySystemComponent* Its = Made->GetAbilitySystemComponent();
			Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
			Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		}
		return Made;
	}

	float NearbySmitesNotWeaponBlowsLost(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? 100000.0f - System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
					  : -1.0f;
	}

	/** What one case measured. */
	struct FNearbySmitesNotWeaponBlowsCase
	{
		bool bUsable = false;
		/** What one pulse took from the creature 2 metres off. */
		float Pulse = 0.0f;
		/** The row's share of what it is sized by, read just before that pulse. */
		float Expected = 0.0f;
		/** What the creature 30 metres off lost over the whole case. */
		float Beyond = 0.0f;
		/** What the wearer's plain direct blow of 100 took from the reference creature. */
		float Reference = 0.0f;
	};

	/**
	 * A possessed level 100 War player wielding a Greataxe, holding one point in `Node`, with the critical strike roll
	 * pinned at `CritRoll`. The combat is held for `PulseAtSeconds` seconds and the pulse of that last second is read.
	 * With `DamageTaken` above nought, that much damage taken is noted at the combat's start.
	 */
	FNearbySmitesNotWeaponBlowsCase NearbySmitesNotWeaponBlowsPlay(FAutomationTestBase& Test, const TCHAR* Node,
		ECataclysmNearbyAction Smite, float Percent, float CritRoll, float PulseAtSeconds, float DamageTaken)
	{
		FNearbySmitesNotWeaponBlowsCase Case;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return Case;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll Pinned(CritRoll);

		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		ACataclysmPlayerCharacter* Character =
			World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!Test.TestTrue(TEXT("set-up: a player, a controller and a character"), State && Controller && Character))
		{
			return Case;
		}
		Controller->SetPlayerState(State);
		Controller->Possess(Character);
		State->SetCreationChoice(FName(TEXT("Greataxe")), FName(TEXT("War")));
		State->SetLevelAndExperience(100, 0);
		UCataclysmAbilitySystemComponent* System = State->GetCataclysmAbilitySystemComponent();
		UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
		if (!Test.TestTrue(TEXT("set-up: an ability system and equipment"), System && Equipment))
		{
			return Case;
		}

		FCataclysmItem Greataxe;
		Greataxe.Base = FName(TEXT("Weapon_Greataxe"));
		Greataxe.GearLevel = 0;
		Greataxe.DamageTypes = {FName(TEXT("War"))};
		FCataclysmItem Removed;
		FCataclysmItem AlsoRemoved;
		const ECataclysmEquipResult Wielded =
			Equipment->EquipInto(Greataxe, ECataclysmGearSlot::Weapon1, Removed, AlsoRemoved);
		if (!Test.TestTrue(TEXT("set-up: the Greataxe goes on"),
						   Wielded == ECataclysmEquipResult::Equipped || Wielded == ECataclysmEquipResult::Swapped))
		{
			return Case;
		}
		FCataclysmPassiveAllocation Allocation;
		Allocation.Add(FName(Node), 1);
		State->SetPassiveAllocation(Allocation, TArray<FName>());
		Equipment->RefreshAttributes(System);

		// THE ROW, AS THE GAME HANDS IT OVER: a timed smite of this kind at this share, reaching 4 metres.
		// A COPY, since a refresh replaces the list.
		TArray<FCataclysmPoolAction> Rows;
		for (const FCataclysmPoolAction& Action : System->GetPoolActions())
		{
			if (Action.Event == FName(UCataclysmAbilitySystemComponent::TimedEvent) && Action.Nearby == Smite
				&& FMath::IsNearlyEqual(Action.Percent, Percent, 0.001f))
			{
				Rows.Add(Action);
			}
		}
		if (!Test.TestEqual(*FString::Printf(TEXT("set-up: %s hands over one timed smite at %.1f%%"), Node, Percent),
							Rows.Num(), 1)
			|| !Test.TestEqual(TEXT("set-up: every second"), Rows[0].EverySeconds, 1.0f, 0.001f)
			|| !Test.TestEqual(TEXT("set-up: within 4 metres"), Rows[0].EventValue, 4.0f, 0.001f))
		{
			return Case;
		}
		// A LARGE MAXIMUM HEALTH, written after the refresh that would set it back, so a tenth of The Inevitable's pulse
		// is many times the tolerance. The expected pulse is read from the wearer just before it, whatever it is then.
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 50000.0f);
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 50000.0f);

		ACataclysmEnemyCharacter* Near = NearbySmitesNotWeaponBlowsCreatureAt(World, 2.0f, 0.0f);
		ACataclysmEnemyCharacter* Beyond = NearbySmitesNotWeaponBlowsCreatureAt(World, 30.0f, 0.0f);
		ACataclysmEnemyCharacter* Reference = NearbySmitesNotWeaponBlowsCreatureAt(World, 0.0f, -50.0f);
		if (!Test.TestTrue(TEXT("set-up: three creatures"), Near && Beyond && Reference))
		{
			return Case;
		}

		// IN COMBAT, held there by a hit dealt every second.
		const float Began = World->TimeSeconds;
		System->NoteHitDealt();
		if (DamageTaken > 0.0f)
		{
			System->NoteDamageTakenAmount(DamageTaken);
		}
		const auto FightUntil = [&](float Seconds)
		{
			while (World->TimeSeconds < Began + Seconds - 0.001f)
			{
				World->TimeSeconds += 1.0f;
				System->NoteHitDealt();
				System->StepTimedGrants();
			}
		};
		FightUntil(PulseAtSeconds - 1.0f);
		const float Before = NearbySmitesNotWeaponBlowsLost(Near);
		const float SizedBy = Smite == ECataclysmNearbyAction::SmiteByMaximumHealth ? System->MaximumHealthNow()
																					: System->DamageTakenRecently();
		Case.Expected = SizedBy * Percent / 100.0f;
		FightUntil(PulseAtSeconds);
		Case.Pulse = NearbySmitesNotWeaponBlowsLost(Near) - Before;
		Case.Beyond = NearbySmitesNotWeaponBlowsLost(Beyond);

		// LAST, because a plain direct blow from the wearer is a hit dealt; nothing is stepped after it.
		UCataclysmSkillEffects::ApplyDirectDamage(Character, Reference, 100.0f);
		Case.Reference = NearbySmitesNotWeaponBlowsLost(Reference);
		Case.bUsable = true;
		return Case;
	}

	/**
	 * The checks every case shares: the pulse landed, it is told apart from the same pulse with the 10% added (a gap of
	 * a tenth of the pulse, at least four times the tolerance), and the creature 30 metres off lost nothing.
	 */
	bool NearbySmitesNotWeaponBlowsPulseIsPlain(FAutomationTestBase& Test, const FNearbySmitesNotWeaponBlowsCase& Case,
		const TCHAR* What)
	{
		constexpr float Tolerance = 0.5f;
		if (!Test.TestTrue(TEXT("set-up: the case ran"), Case.bUsable)
			|| !Test.TestTrue(*FString::Printf(TEXT("set-up: the pulse is sized at %.2f"), Case.Expected),
							  0.1f * Case.Expected >= 4.0f * Tolerance))
		{
			return false;
		}
		Test.TestEqual(What, Case.Pulse, Case.Expected, Tolerance);
		Test.TestEqual(TEXT("control: the creature 30 metres off takes nothing"), Case.Beyond, 0.0f, 0.01f);
		return true;
	}
}

#define CATACLYSM_NEARBY_SMITES_NOT_WEAPON_BLOWS_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_NEARBY_SMITES_NOT_WEAPON_BLOWS_TEST(FCataclysmNearbySmitesInevitableSubTypeTest,
	"Cataclysm.NearbySmitesAreNotWeaponBlows.TheInevitablesPulseFromAGreataxeIsOnePercentOfMaximumHealthWithoutTheSlashingBonus")
{
	using namespace CataclysmNearbySmitesNotWeaponBlowsTest;
	// "After 10 seconds in continuous combat, you emit an aura that deals flat damage per second to all enemies within
	// 4 metres equal to 1% of your Maximum HP." The pulse 15 seconds in, before the 20 second step, is exactly 1% of
	// the wearer's maximum health: sized by the wearer, so the Greataxe's 10% is not met. Nothing is critical. THE
	// CONTROL: the same wearer's plain direct blow of 100 takes 110, so the bonus is live for this wearer.
	const FNearbySmitesNotWeaponBlowsCase Case = NearbySmitesNotWeaponBlowsPlay(*this, TEXT("Bulwark_keystone_jg_t3"),
		ECataclysmNearbyAction::SmiteByMaximumHealth, /*Percent=*/1.0f, /*CritRoll=*/99.0f, /*PulseAtSeconds=*/15.0f,
		/*DamageTaken=*/0.0f);
	if (!NearbySmitesNotWeaponBlowsPulseIsPlain(*this, Case,
			TEXT("the pulse 15 seconds in is 1% of maximum health, the Greataxe's 10% not met")))
	{
		return false;
	}
	TestEqual(TEXT("control: a plain direct blow of 100 from the Slashing wearer takes 110"), Case.Reference, 110.0f,
			  0.5f);
	return true;
}

CATACLYSM_NEARBY_SMITES_NOT_WEAPON_BLOWS_TEST(FCataclysmNearbySmitesInevitableCriticalTest,
	"Cataclysm.NearbySmitesAreNotWeaponBlows.TheInevitablesPulseIsNeverACriticalStrikeWhenEveryOtherBlowIsCritical")
{
	using namespace CataclysmNearbySmitesNotWeaponBlowsTest;
	// THE SAME PULSE WITH THE CRITICAL STRIKE ROLL PINNED AT NOUGHT, so every blow that may be critical is. The pulse is
	// still exactly 1% of maximum health. THE CONTROL: the same wearer's plain direct blow of 100, under the same roll,
	// is critical: it takes more than the 110 a plain one takes.
	const FNearbySmitesNotWeaponBlowsCase Case = NearbySmitesNotWeaponBlowsPlay(*this, TEXT("Bulwark_keystone_jg_t3"),
		ECataclysmNearbyAction::SmiteByMaximumHealth, /*Percent=*/1.0f, /*CritRoll=*/0.0f, /*PulseAtSeconds=*/15.0f,
		/*DamageTaken=*/0.0f);
	if (!NearbySmitesNotWeaponBlowsPulseIsPlain(*this, Case,
			TEXT("under a roll that makes every blow critical, the pulse is still 1% of maximum health")))
	{
		return false;
	}
	TestTrue(*FString::Printf(TEXT("control: the plain direct blow of 100 under the same roll is critical (took %.2f)"),
							  Case.Reference),
			 Case.Reference > 120.0f);
	return true;
}

CATACLYSM_NEARBY_SMITES_NOT_WEAPON_BLOWS_TEST(FCataclysmNearbySmitesWrathfulSubTypeTest,
	"Cataclysm.NearbySmitesAreNotWeaponBlows.WrathfulPresencesPulseFromAGreataxeIsFivePercentOfDamageTakenWithoutTheSlashingBonus")
{
	using namespace CataclysmNearbySmitesNotWeaponBlowsTest;
	// "Your retaliation aura now pulses every second, dealing damage equal to 5% of all damage you have taken in the last
	// 5 seconds to all nearby enemies." 2,000 damage taken is noted at the combat's start; the pulse 3 seconds in is
	// exactly 5% of it: it answers damage taken, so the Greataxe's 10% is not met. Nothing is critical. THE CONTROL: the
	// same wearer's plain direct blow of 100 takes 110.
	const FNearbySmitesNotWeaponBlowsCase Case = NearbySmitesNotWeaponBlowsPlay(*this, TEXT("Bulwark_keystone_tw_t3"),
		ECataclysmNearbyAction::SmiteByRecentDamageTaken, /*Percent=*/5.0f, /*CritRoll=*/99.0f, /*PulseAtSeconds=*/3.0f,
		/*DamageTaken=*/2000.0f);
	if (!NearbySmitesNotWeaponBlowsPulseIsPlain(*this, Case,
			TEXT("the pulse 3 seconds in is 5% of the damage taken, the Greataxe's 10% not met")))
	{
		return false;
	}
	TestEqual(TEXT("set-up: sized by the 2,000 taken"), Case.Expected, 100.0f, 0.01f);
	TestEqual(TEXT("control: a plain direct blow of 100 from the Slashing wearer takes 110"), Case.Reference, 110.0f,
			  0.5f);
	return true;
}

CATACLYSM_NEARBY_SMITES_NOT_WEAPON_BLOWS_TEST(FCataclysmNearbySmitesWrathfulCriticalTest,
	"Cataclysm.NearbySmitesAreNotWeaponBlows.WrathfulPresencesPulseIsNeverACriticalStrikeWhenEveryOtherBlowIsCritical")
{
	using namespace CataclysmNearbySmitesNotWeaponBlowsTest;
	// THE SAME PULSE WITH THE CRITICAL STRIKE ROLL PINNED AT NOUGHT. The pulse is still exactly 5% of the damage taken.
	// THE CONTROL: the same wearer's plain direct blow of 100, under the same roll, is critical.
	const FNearbySmitesNotWeaponBlowsCase Case = NearbySmitesNotWeaponBlowsPlay(*this, TEXT("Bulwark_keystone_tw_t3"),
		ECataclysmNearbyAction::SmiteByRecentDamageTaken, /*Percent=*/5.0f, /*CritRoll=*/0.0f, /*PulseAtSeconds=*/3.0f,
		/*DamageTaken=*/2000.0f);
	if (!NearbySmitesNotWeaponBlowsPulseIsPlain(*this, Case,
			TEXT("under a roll that makes every blow critical, the pulse is still 5% of the damage taken")))
	{
		return false;
	}
	TestTrue(*FString::Printf(TEXT("control: the plain direct blow of 100 under the same roll is critical (took %.2f)"),
							  Case.Reference),
			 Case.Reference > 120.0f);
	return true;
}

#undef CATACLYSM_NEARBY_SMITES_NOT_WEAPON_BLOWS_TEST

#endif // WITH_AUTOMATION_TESTS
